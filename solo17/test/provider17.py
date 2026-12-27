"""Exercise VXi9's explicit provider consent and real request parser.
The WinHTTP fixture never opens a connection. Supply a host path or build first."""
import json,os,sys,subprocess as sp
from tempfile import TemporaryDirectory
from pathlib import Path
from host import compile_host

def click(x,y):
    return f':m {x} {y} 1\n:m {x} {y} 0\n'
def ask(s):
    return click(510,649)+s+'\n'

def test(root,host):
    def run(script,status='200'):
        profile=root/f'p{status}'
        env=dict(os.environ,LOCALAPPDATA=str(profile))
        env.pop('MC8_OLLAMA_TEST',None)
        if status:env['MC8_OLLAMA_TEST']=status
        p=sp.run([host],cwd=root,input=script,env=env,capture_output=True,text=True,timeout=60)
        assert p.returncode==0,(p.stdout[-500:],p.stderr)
        return p.stdout,p.stderr
    offer=ask('ollama demo:1b Say "hello" to my file')
    s=':g i\n'+ask('hi')+ask('ollama')+ask('ollama model:cloud hello')+offer+click(240,201)
    out,err=run(s)
    assert 'Ollama explicit request' not in err and 'Ollama preview' in out and 'Ollama guide' in out,(out,err)
    print('PASS no provider contact at startup, during ordinary chat, on help, invalid model, or cancellation')
    s=':g i\n'+ask('private text not for the server')+offer+click(120,201)+':w 4\n'+click(855,650)+'!cat vxi-1.txt\n!win list\n'
    out,err=run(s)
    assert err.count('Ollama explicit request')==1 and 'private text' not in err,err
    data=json.loads(next(l[14:] for l in err.splitlines() if l.startswith('[Ollama body] ')))
    assert data=={'model':'demo:1b','prompt':'Say "hello" to my file','stream':False,'options':{'num_predict':160}},data
    assert 'Ollama reply' in out and 'Open Paint\nReply & "quoted" text' in out and 'Paint   64 x 32' not in out,(out,err)
    print('PASS one approved local request, escaped prompt only, split reply parsing and no action from returned text')
    for status,expected in [('', 'Ollama did not respond'),('302','Redirects are disabled.'),('404','could not find that model')]:
        out,err=run(s,status)
        assert expected in out and err.count('Ollama explicit request')==1,(out,err)
    print('PASS server unavailable, redirect rejection and missing model recovery')
if __name__=='__main__':
    with TemporaryDirectory() as d:
        root=Path(d)
        if len(sys.argv)==1:
            host=root/'guest'
            compile_host(host)
        else:host=Path(sys.argv[1]).resolve()
        test(root,host)
