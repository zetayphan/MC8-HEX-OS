"""Exercise VXi11's explicit provider consent and real request parser.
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
    def run(script,status='200',echo=False):
        profile=root/f'p{status}-{len(list(root.glob("p*")))}'
        env=dict(os.environ,LOCALAPPDATA=str(profile))
        env.pop('MC8_OLLAMA_TEST',None)
        if echo:env["MC8_PROVIDER_REDACT"]="1"
        else:env.pop("MC8_PROVIDER_REDACT",None)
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
    def setup(x,model,key='demo_test_secret',prompt='My test prompt'):
        return (':g i\n'+click(200,160)+click(x,201)+':c u\n:t '+model+'\n'+click(300,360)+':t '+key+'\n'
                +click(220,430)+':t '+prompt+'\n'+click(855,650))
    confirm=click(120,201)+':w 5\n'+click(855,650)+'!ls\n'
    for service,x,model,reply in [(1,512,'dev-model','OpenAI test reply'),(2,810,'demo/local-test','HF test reply')]:
        out,err=run(setup(x,model)+click(240,201)+'!win list\n')
        assert 'explicit request' not in err and 'demo_test_secret' not in out+err
        out,err=run(setup(x,model)+confirm+'!cat vxi-1.txt\n:g s\n')
        data=json.loads(next(l[14:] for l in err.splitlines() if l.startswith('[Ollama body] ')))
        assert data['model']==model and data['messages']==[{'role':'user','content':'My test prompt'}],data
        assert not data['stream'] and reply in out and 'demo_test_secret' not in out+err,(out,err)
        assert err.count('explicit request')==1
        for saved in root.glob('p200-*/MC8-*/*'):
            if saved.suffix in ('.x7','.x8','.img'):assert b'demo_test_secret' not in saved.read_bytes()
        print('PASS provider',service,'HTTPS path, masked key, consent, no disk secret and response.')
    out,err=run(setup(512,'test')+confirm+'!cat vxi-1.txt\n','401')
    assert 'Access denied' in out and 'demo_test_secret' not in out+err
    out,err=run(setup(512,'test')+confirm+'!cat vxi-1.txt\n',echo=True)
    assert 'credential and was discarded' in out and 'demo_test_secret' not in out+err
    print('PASS credential refusal and response redaction')
if __name__=='__main__':
    with TemporaryDirectory() as d:
        root=Path(d)
        if len(sys.argv)==1:
            host=root/'guest'
            compile_host(host)
        else:host=Path(sys.argv[1]).resolve()
        test(root,host)
