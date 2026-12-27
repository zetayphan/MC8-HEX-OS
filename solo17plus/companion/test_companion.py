"""Run with Python 3. Add --browser for optional Chromium UI verification."""
from pathlib import Path
from http.client import HTTPConnection
from tempfile import TemporaryDirectory
from threading import Thread
from argparse import ArgumentParser
from shutil import which
from subprocess import run
import struct

from companion import serve


def basic(server):
    def request(path='/', method='GET', host=None):
        h = HTTPConnection('127.0.0.1', server.server_port, timeout=4)
        h.request(method, path, headers={'Host': host} if host else {})
        r = h.getresponse()
        data = r.read()
        h.close()
        return r.status, data, r.headers
    status, html, headers = request()
    assert status == 200 and b'MC-8' in html
    assert "default-src 'none'" in headers['Content-Security-Policy']
    for path in ['/app.js','/style.css']:
        assert request(path)[0] == 200
    assert request(method='HEAD')[:2] == (200,b'')
    assert request(host='example.org')[0] == 403
    for path in ['/../companion.py','/%2e%2e/README.md','/companion.py','/app.js?x','/favicon.ico']:
        assert request(path)[0] == 404
    assert request(method='POST')[0] == 501
    print('PASS loopback, three static assets, blocked paths, no uploads, Host and content policies')


def fixture():
    payload = bytearray(131856)
    payload[:8] = b'M14\x01\x20\x40\xff\xbf'
    struct.pack_into('<I',payload,8,765)
    struct.pack_into('<i',payload,12+4*32767,-12345678)
    payload[131084:131090] = bytes([0,0,255,1,17,0])
    tag = 2166136261
    for x in payload[:-4]:
        tag = (tag ^ x)*16777619 & 0xffffffff
    struct.pack_into('<I',payload,len(payload)-4,tag)
    return bytes(payload)


def browser_test(server, folder, payload):
    from playwright.sync_api import sync_playwright
    with sync_playwright() as pw:
        browser = pw.chromium.launch(executable_path=which('chromium'), headless=True)
        page = browser.new_page(viewport={'width':390,'height':840},
                                is_mobile=True,has_touch=True,accept_downloads=True)
        page.set_default_timeout(4500)
        errors=[]
        page.on('pageerror', lambda err: errors.append(str(err)))
        page.on('console',lambda msg: errors.append(msg.text) if msg.type=='error' else None)
        loc=page.locator
        def tap(id):
            loc('#'+id).tap()
        def send(name,data):
            loc('#file').set_input_files({'name':name,'mimeType':'application/octet-stream','buffer':data})
        page.goto(f'http://127.0.0.1:{server.server_port}/')
        loc('#name').fill('Hello World.txt')
        loc('#body').fill('Test note\nsecond line')
        tap('save')
        page.reload()
        tap('shelf'); loc('.open').tap()
        assert loc('#body').input_value()=='Test note\nsecond line'
        with page.expect_download() as dl:
            tap('download')
        assert dl.value.suggested_filename=='hello_world.txt'
        assert dl.value.path().read_bytes()==b'Test note\nsecond line'
        send('test.txt',b'new file')
        page.wait_for_function('document.getElementById("body").value==="new file"')
        tap('chip');tap('example');tap('peak')
        send('run1.bin',payload)
        page.wait_for_function('document.getElementById("runname").textContent==="run1.bin"')
        assert loc('#tick').inner_text()=='Tick '+str(struct.unpack_from('<I',payload,8)[0])
        assert loc('#channels .row').count()==payload[5]
        assert loc('#node').input_value()==str(payload[6]+(payload[7]>>7)*256)
        tap('next');assert loc('#node').input_value()==str((payload[6]+(payload[7]>>7)*256+1)%(payload[5]*8))
        tap('prev');assert loc('#node').input_value()==str(payload[6]+(payload[7]>>7)*256)
        loc('#grid').tap(position={'x':3,'y':3})
        assert loc('#node').input_value()=='0'
        with page.expect_download() as dl:
            tap('csv')
        csv_data = dl.value.path().read_bytes()
        expected=struct.unpack_from('<32768i' if payload[5]==64 else '<8192i',payload,12)
        lines=csv_data.decode().splitlines()
        assert len(lines)==len(expected)+1
        assert all(line==','.join(map(str,[struct.unpack_from('<I',payload,8)[0],i//payload[5],i%payload[5],v]))
                   for i,(line,v) in enumerate(zip(lines[1:],expected)))
        send('reloaded.csv',csv_data)
        page.wait_for_function('document.getElementById("runname").textContent==="reloaded.csv"')
        damaged=bytearray(payload);damaged[10]^=0x10
        send('broken.bin',bytes(damaged))
        page.wait_for_function('document.getElementById("status").classList.contains("warn")')
        assert loc('#runname').inner_text()=='reloaded.csv'
        tap('theme')
        for width in (320,390,720,980):
            page.set_viewport_size({'width':width,'height':800})
            for name in ('notes','shelf','chip'):
                tap(name)
                assert page.evaluate('document.documentElement.scrollWidth<=innerWidth'),(width,name)
        page.set_viewport_size({'width':390,'height':840})
        if folder:
            folder.mkdir(parents=True, exist_ok=True)
            tap('theme')
            page.screenshot(path=str(folder/'companion-lab.png'))
            tap('notes')
            page.screenshot(path=str(folder/'companion-text.png'))
        assert not errors,errors
        browser.close()
        print('PASS Chromium touch, saved text, downloads, exact CSV words, corruption rejection and layouts')


if __name__=='__main__':
    parser=ArgumentParser()
    parser.add_argument('--node',action='store_true')
    parser.add_argument('--browser',action='store_true')
    parser.add_argument('--run-file',type=Path)
    parser.add_argument('--shots',type=Path)
    args=parser.parse_args()
    with serve(0) as server:
        worker=Thread(target=server.serve_forever,daemon=True)
        worker.start()
        try:
            basic(server)
            payload=args.run_file.read_bytes() if args.run_file else fixture()
            if args.node:
                with TemporaryDirectory() as tmp:
                    source=Path(tmp)/'run1.bin'
                    source.write_bytes(payload)
                    run(['node',Path(__file__).resolve().parent/'test_ui.js',source],check=True)
            if args.browser:
                browser_test(server,args.shots,payload)
        finally:
            server.shutdown()
            worker.join()
