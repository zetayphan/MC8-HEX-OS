"""End-to-end Solo media tests. Serve synthetic calibration signals through
loopback and inspect the samples the MC-8 guest actually gave to WinMM."""
from array import array
from pathlib import Path
import io,math,os,socketserver,ssl,subprocess as sp,sys,tempfile,wave
from accept import read_first_slot
from host import compile_host
from nic13_browser import credentials,Resolver,service
from audio14_media import listen

class Site(socketserver.BaseRequestHandler):
    def handle(self):
        conn=self.request
        conn.settimeout(5)
        try:
            if self.server.context:conn=self.server.context.wrap_socket(conn,server_side=True)
            req=b''
            while b'\r\n\r\n' not in req:
                data=conn.recv(2048)
                if not data or len(req)>16384:raise ValueError('request')
                req+=data
            assert req.startswith(b'GET ') and b'\r\nHost: mc8.test\r\n' in req
            path=req.split(b' ')[1].decode()
            self.server.requests.append(path)
            mime,payload=self.server.resources[path]
            headers=b'HTTP/1.1 200 OK\r\nContent-Type: '+mime+b'\r\nConnection: close\r\n'
            if path.endswith('.wav'):
                parts=[payload[i:i+4093] for i in range(0,len(payload),4093)]
                body=b''.join(b'%x\r\n'%len(part)+part+b'\r\n' for part in parts)+b'0\r\n\r\n'
                headers+=b'Transfer-Encoding: chunked\r\n'
            else:
                body=payload;headers+=b'Content-Length: %d\r\n'%len(body)
            conn.sendall(headers+b'\r\n'+body)
        except Exception as e:self.server.errors.append(str(e))
        finally:conn.close()

def run_case(td,profile,exe,script,paths,resources,tls=None):
    with service(socketserver.UDPServer,Resolver) as dns,service(socketserver.TCPServer,Site,tls) as web:
        web.resources=resources
        env=dict(os.environ,LOCALAPPDATA=str(td/profile),MC8_TEST_WAVE_TRACE='1',MC8_TEST_CLOCK='1',
                 MC8_TEST_DNS_PORT=str(dns.server_address[1]),MC8_TEST_NET_DELAY='1',
                 MC8_TEST_HTTP_PORT='',MC8_TEST_HTTPS_PORT='')
        env['MC8_TEST_HTTPS_PORT' if tls else 'MC8_TEST_HTTP_PORT']=str(web.server_address[1])
        proc=sp.run([exe],input=':w 70\naudio alerts off\n'+script,cwd=td,env=env,text=True,capture_output=True,timeout=45)
        log=proc.stdout+proc.stderr
    assert proc.returncode==0 and 'input opens 0' in log,log[-1300:]
    assert web.requests==paths and not dns.errors and not web.errors,(web.requests,dns.errors,web.errors,log[-1300:])
    assert set(dns.names)==({'mc8.test'} if paths else set()),dns.names
    disk=td/profile/'MC8-R17-Plus'/'MC8_HEX_Data.img'
    return array('h',(td/'speaker.raw').read_bytes()),log,disk

def main(td):
    buf=io.BytesIO()
    # 1.5 seconds of uncompressed PCM, larger than the HTML size limit.
    samples=array('h',(int(12500*math.sin(2*math.pi*i*hz/48000)) for i in range(72000) for hz in (457,1267)))
    with wave.open(buf,'wb') as w:
        w.setparams((2,2,48000,0,'NONE','raw'));w.writeframes(samples.tobytes())
    data=buf.getvalue()
    pages={'/probe.wav':(b'audio/wav',data),
           '/doc':(b'text/html',b'<title>Listen</title><audio autoplay controls><source src="probe.wav" type="audio/wav"></audio>'),
           '/inline':(b'text/html',b'<audio autoplay src="/probe.wav"></audio>')}
    exe=td/'guest'
    compile_host(exe)
    def browse(url):return 'browse http://mc8.test/'+url+'\n:w 550\nweb status\n'
    cold,_,_=run_case(td,'start',exe,'',[],pages)
    assert max(cold)>0
    direct,log,_=run_case(td,'direct',exe,browse('probe.wav'),['/probe.wav'],pages)
    assert 'WAV audio' in log and 'bytes / Stopped' in log and direct==cold,log
    for path in ('doc','inline'):
        pcm,log,_=run_case(td,path,exe,browse(path)+'web links\n',['/'+path],pages)
        assert 'probe.wav' in log and '1 links' in log and pcm==cold,log
    print('PASS direct WAV, audio src and nested source links, no automatic fetch or playback')
    script=browse('doc')+'web go 1\n:w 550\nweb status\nweb play\n:w 35\nweb pause\n:w 25\nweb play\n:w 190\nweb status\nweb save web.wav\n!save\n'
    pcm,log,disk=run_case(td,'play',exe,script,['/doc','/probe.wav'],pages)
    assert all(k in log for k in ('WAV audio','Paused','bytes / Finished','Audio saved','SAVED TO MC8 DISK')),log
    assert read_first_slot(disk)('web.wav')==data
    assert pcm[:len(cold)]==cold and len(pcm)==len(cold)+len(samples),(len(pcm),len(cold),len(samples))
    assert all(y==int(x*.52) or abs(y-int(x*.52))==1 for x,y in zip(samples,pcm[len(cold):]))
    print('PASS chunked 288044-byte WAV, web go 1, explicit play, pause and resume, mixed PCM and exact X8 save')
    restored,log,_=run_case(td,'play',exe,'web open web.wav\nweb status\nweb play\n:w 180\n',[],pages)
    assert 'Local audio' in log and restored==pcm,log
    print('PASS offline browser reopen and sample-identical WAV replay after restart')
    if '--mp3' not in sys.argv:return
    mp3=td/'signal.mp3'
    sp.run(['ffmpeg','-nostdin','-v','error','-f','lavfi','-i',
            'aevalsrc=0.22*sin(2*PI*457*t)|0.18*sin(2*PI*1267*t):s=44100:d=0.75',
            '-c:a','libmp3lame','-b:a','160k',mp3],check=True,timeout=20)
    pages['/probe.mp3']=b'audio/mpeg',mp3.read_bytes()
    pages['/inline']=b'text/html',b'<audio controls src="probe.mp3"></audio>'
    trusted=td/'trusted'
    compile_host(trusted,credentials(td))
    tls=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    tls.minimum_version=tls.maximum_version=ssl.TLSVersion.TLSv1_3
    tls.load_cert_chain(td/'server.pem',td/'server.key')
    script=browse('inline').replace('http://','https://')+'web go 1\n:w 400\nweb status\nweb play\n:w 150\nweb status\nweb save web.mp3\n!save\n'
    pcm,log,disk=run_case(td,'mp3',trusted,script,['/inline','/probe.mp3'],pages,tls)
    assert all(k in log for k in ('TLSv1.3','MP3 audio','bytes / Stopped','bytes / Finished','Audio saved')),log
    assert read_first_slot(disk)('web.mp3')==mp3.read_bytes()
    listen(pcm)
    print('PASS loopback HTTPS with test CA, HTML audio src, MP3 download, stereo decode, rate conversion and exact X8 save')

if __name__=='__main__':
    if not __debug__:raise RuntimeError('Run tests with assertions enabled')
    with tempfile.TemporaryDirectory(prefix='mc8-browser-audio-') as d:main(Path(d))
