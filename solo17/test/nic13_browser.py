"""Exercise the Solo browser through the simulated keyboard, guest and TCP.
All listeners bind to loopback and the test-only Winsock adapter maps every
connection to them. No test key or extra trust root enters the Windows image.
"""
from pathlib import Path
import os
import socket
import socketserver
import ssl
import struct
import subprocess
import tempfile
import threading
from contextlib import contextmanager
from host import compile_host,base


def credentials(folder,rsa=False):
    def openssl(*args):
        subprocess.run(['openssl',*args],cwd=folder,stdout=subprocess.DEVNULL,
                       stderr=subprocess.PIPE,check=True,timeout=20)
    generate=['req','-new','-nodes','-newkey','ec','-pkeyopt','ec_paramgen_curve:prime256v1']
    openssl(*generate,'-x509','-days','1','-subj','/CN=Temporary Solo test CA',
            '-addext','basicConstraints=critical,CA:TRUE','-addext','keyUsage=critical,keyCertSign,cRLSign',
            '-keyout','ca.key','-out','ca.pem')
    if rsa:generate=['req','-new','-nodes','-newkey','rsa:2048']
    openssl(*generate,'-subj','/CN=mc8.test','-keyout','server.key','-out','server.csr')
    (folder/'extensions').write_text('subjectAltName=DNS:mc8.test\n'
        'basicConstraints=critical,CA:FALSE\nkeyUsage=critical,digitalSignature\n'
        'extendedKeyUsage=serverAuth\n')
    openssl('x509','-req','-days','1','-in','server.csr','-CA','ca.pem','-CAkey','ca.key',
            '-set_serial','7701','-extfile','extensions','-out','server.pem')
    der=ssl.PEM_cert_to_DER_cert((folder/'ca.pem').read_text())
    bundle=folder/'fixture.derlist'
    release=(base/'transport/roots.derlist').read_bytes()
    assert der not in release
    bundle.write_bytes(release+struct.pack('<I',len(der))+der)
    return bundle


class Resolver(socketserver.BaseRequestHandler):
    def handle(self):
        packet,sender=self.request
        name={b'\x03mc8\x04test\x00':'mc8.test',b'\x05wrong\x04test\x00':'wrong.test'}.get(packet[12:-4])
        if not name or packet[-4:]!=b'\x00\x01\x00\x01':
            self.server.errors.append(('unexpected DNS query',packet))
            return
        self.server.names.append(name)
        ans=packet[:2]+struct.pack('!HHHHH',0x8180,1,1,0,0)+packet[12:]
        ans+=struct.pack('!HHHIH',0xc00c,1,1,120,4)+socket.inet_aton('192.0.2.81')
        sender.sendto(ans,self.client_address)


class Site(socketserver.BaseRequestHandler):
    def handle(self):
        conn=self.request
        conn.settimeout(4)
        try:
            if self.server.context:
                conn=self.server.context.wrap_socket(conn,server_side=True)
            request=b''
            while b'\r\n\r\n' not in request:
                data=conn.recv(2048)
                if not data or len(request)>16384:
                    raise ConnectionError('no complete request')
                request+=data
            self.server.requests.append(request)
            target=request.split(b' ')[1]
            if target==b'/a/move':
                conn.sendall(b'HTTP/1.1 302 Found\r\nLocation: ../next?x=7#here\r\nContent-Length: 0\r\n\r\n')
                return
            if target==b'/downgrade':
                conn.sendall(b'HTTP/1.1 301 Moved\r\nLocation: http://mc8.test/\r\nContent-Length: 0\r\n\r\n')
                return
            title=b'Solo start page' if target==b'/' else b'Solo linked page'
            html=(b'<!doctype html><html><head><title>'+title+
                  b'</title></head><body><h1>Hello Solo</h1><a href="/next">Next</a></body></html>')
            if target==b'/':
                parts=[html[:21],html[21:85],html[85:]]
                body=b''.join(b'%x\r\n'%len(p)+p+b'\r\n' for p in parts)+b'0\r\n\r\n'
                header=b'Transfer-Encoding: chunked\r\n'
            else:
                body=html
                header=b'Content-Length: %d\r\n'%len(body)
            conn.sendall(b'HTTP/1.1 200 OK\r\nContent-Type: text/html; charset=utf-8\r\n'+
                         header+b'Connection: close\r\n\r\n')
            conn.sendall(body)
        except (ssl.SSLError,ConnectionError,TimeoutError) as error:
            self.server.errors.append(str(error))
        finally:
            conn.close()


@contextmanager
def service(cls,handler,tls=None):
    with cls(('127.0.0.1',0),handler) as server:
        server.names=[]
        server.requests=[]
        server.errors=[]
        server.context=tls
        thread=threading.Thread(target=server.serve_forever,args=(0.02,),daemon=True)
        thread.start()
        try:
            yield server
        finally:
            server.shutdown()
            thread.join(timeout=6)
            assert not thread.is_alive()


def browse(folder,exe,version=None,expect_error=None,host='mc8.test',follow=False,rsa=False):
    context=None
    scheme='http'
    sni=[]
    if version:
        scheme='https'
        context=ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
        context.minimum_version=context.maximum_version=version
        context.load_cert_chain(folder/'server.pem',folder/'server.key')
        context.set_servername_callback(lambda sock,name,ctx:sni.append(name))
    with service(socketserver.UDPServer,Resolver) as dns, service(socketserver.TCPServer,Site,context) as site:
        env=dict(os.environ,LOCALAPPDATA=str(folder/'profile'),MC8_TEST_DNS_PORT=str(dns.server_address[1]),
                 MC8_TEST_NET_DELAY='1',MC8_TEST_CLOCK='1',MC8_TEST_HTTP_PORT='',MC8_TEST_HTTPS_PORT='')
        env['MC8_TEST_HTTPS_PORT' if version else 'MC8_TEST_HTTP_PORT']=str(site.server_address[1])
        script=f'browse {scheme}://{host}/\n:w 300\nweb status\n'
        if follow:
            script+=('web links\nweb find Hello\nweb go 1\n:w 300\nweb status\n'
                     'web save saved.html\nnet off\nweb home\nweb open saved.html\nweb status\n')
            if version:
                script+=('browse https://mc8.test/a/move\n:w 300\nweb status\nweb follow\n:w 300\nweb status\n'
                         'browse https://mc8.test/downgrade\n:w 300\nweb status\n')
        result=subprocess.run([exe],cwd=folder,env=env,input=script,text=True,capture_output=True,timeout=30)
        report=result.stdout+result.stderr
    try:
        assert result.returncode==0,result.returncode
        assert dns.names and set(dns.names)=={host} and not dns.errors
        if version:assert sni and set(sni)=={host}
        if expect_error:
            assert expect_error in report
            assert not site.requests and 'Solo start page' not in report
            print('PASS TLS rejected before HTTP request,',expect_error,flush=True)
            return
        if rsa and site.errors:
            # With the nonblocking transport the first, incompatible handshake
            # closes before the queued alert is necessarily transmitted. There
            # must still be exactly two ClientHellos and just one HTTP GET.
            assert len(site.errors)==1 and sni==[host,host],(site.errors,sni)
            assert any(k in site.errors[0] for k in ('ILLEGAL_PARAMETER','UNEXPECTED_EOF_WHILE_READING')), site.errors
        else:assert not site.errors,site.errors
        paths=[b'/']+([b'/next'] if follow else [])
        if follow and version:
            paths.extend([b'/a/move',b'/next?x=7',b'/downgrade'])
            assert 'web follow to continue' in report and 'Blocked invalid or insecure redirect' in report
            print('PASS explicit relative redirect, fragment removal and HTTPS downgrade refusal',flush=True)
        assert len(site.requests)==len(paths)
        for req,path in zip(site.requests,paths):
            assert req.startswith(b'GET '+path+b' HTTP/1.1\r\n')
            assert b'\r\nhost: mc8.test\r\n' in req.lower()
        assert 'Solo start page' in report and 'HTTP 200' in report
        if follow:
            assert '1  /next' in report and 'Found' in report
            assert report.count('Solo linked page')>=2 and 'Page saved' in report and 'Local file' in report
        if version:assert version.name.replace('_','.') in report
        print('PASS', 'RSA' if rsa else '',version.name.replace('_','.') if version else 'HTTP',
              'guest DNS, GET, chunked HTML and title'+(', find, link, save and offline reopen' if follow else ''),flush=True)
    except AssertionError:
        print('DNS',dns.names,dns.errors,'SNI',sni,'web',site.errors,site.requests)
        print(report[-2400:])
        raise


def main():
    if not __debug__:raise RuntimeError('Run tests with assertions enabled')
    with tempfile.TemporaryDirectory(prefix='MC8-net-') as temp:
        folder=Path(temp)
        roots=credentials(folder)
        release=folder/'release'
        trusted=folder/'trusted'
        compile_host(release)
        browse(folder,release,follow=True)
        browse(folder,release,ssl.TLSVersion.TLSv1_3,'Untrusted certificate')
        compile_host(trusted,roots)
        browse(folder,trusted,ssl.TLSVersion.TLSv1_3,follow=True)
        browse(folder,trusted,ssl.TLSVersion.TLSv1_2)
        browse(folder,trusted,ssl.TLSVersion.TLSv1_3,'Certificate name mismatch','wrong.test')
        compile_host(trusted,credentials(folder,rsa=True))
        browse(folder,trusted,ssl.TLSVersion.TLSv1_2,rsa=True)


if __name__=='__main__':
    main()
