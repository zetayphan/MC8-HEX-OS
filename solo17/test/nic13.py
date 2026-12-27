"""Compile the shared R13 network and Solo adapter and connect to loopback test peers."""
import os,struct,socket,subprocess,sys,tempfile,threading,queue
from pathlib import Path
base=Path(__file__).resolve().parents[1]
guest=Path(sys.argv[1]).resolve() if len(sys.argv)>1 else base/'guest'
def test(exe,short):
    with socket.socket(socket.AF_INET,socket.SOCK_DGRAM) as dns, socket.socket() as web, socket.socket() as secure:
        for s in (dns,web,secure):
            s.bind(('127.0.0.1',0));s.settimeout(6)
        web.listen();secure.listen()
        def resolve():
            p,source=dns.recvfrom(1200)
            assert p[12:]==b'\x04test\x07example\x00\x00\x01\x00\x01'
            data=p[:2]+struct.pack('!HHHHH',0x8180,1,1,0,0)+p[12:]+struct.pack('!HHHIH',0xc00c,1,1,60,4)+socket.inet_aton('192.0.2.101')
            dns.sendto(bytes([data[0]^1])+data[1:],source) # wrong ID is ignored
            dns.sendto(data,source)
        def service(server,requests):
            for total,reply,keep in requests:
                sock,addr=server.accept()
                with sock:
                    sock.settimeout(5)
                    data=bytearray()
                    while len(data)<total:
                        part=sock.recv(1800)
                        assert part
                        data.extend(part)
                    assert data==bytes((i*37+53)&255 for i in range(total))
                    sock.sendall(bytes((i*17+147)&255 for i in range(reply)))
                    if keep:assert sock.recv(1)==b''
        errors=queue.Queue()
        def work(fn,*a):
            try:fn(*a)
            except Exception as err:errors.put(err)
        threads=[threading.Thread(target=work,args=(fn,*args),daemon=True)
                 for fn,args in ((resolve,()),(service,(web,[(130037,220191,0),(918,7125,0)])),(service,(secure,[(32971,751,1)])))]
        for t in threads:t.start()
        env=dict(os.environ,MC8_TEST_DNS_PORT=str(dns.getsockname()[1]),MC8_TEST_HTTP_PORT=str(web.getsockname()[1]),
                 MC8_TEST_HTTPS_PORT=str(secure.getsockname()[1]),MC8_TEST_NET_SLICE=str(short))
        subprocess.run([exe],env=env,check=True,timeout=15)
        for t in threads:t.join(5);assert not t.is_alive()
        if not errors.empty():raise errors.get()
        print('PASS loopback only',('forced short transfers of '+str(short)+' bytes') if short else 'normal transfers',flush=True)
with tempfile.TemporaryDirectory() as d:
    tmp=Path(d)
    opts=['-O2','-g','-Wall','-Wextra','-Werror','-std=gnu11','-fno-strict-aliasing']
    abi=['-mabi=ms']
    if os.getenv('SANITIZE')=='1':
        # Linux sanitizer runtimes need the system ABI. The shim's Winsock
        # calls still use the Win64 ABI explicitly via nic13_win.inc.
        abi=[]
        opts+=['-DNIC13_SANITIZE','-fsanitize=undefined,bounds,address','-fno-sanitize-recover=all','-fno-omit-frame-pointer','-no-pie']
    objects=[]
    for path in [guest/'net13.c',base/'nic13.c']:
        out=tmp/(path.stem+'.o');objects.append(out)
        subprocess.run(['gcc',*opts,'-ffreestanding',*abi,'-maccumulate-outgoing-args','-mno-red-zone','-I',guest,'-c',path,'-o',out],check=True)
    exe=tmp/'check'
    subprocess.run(['gcc',*opts,*objects,base/'test/nic13_driver.c',base/'test/nic13_winshim.c','-o',exe],check=True)
    for size in (0,71):test(exe,size)
