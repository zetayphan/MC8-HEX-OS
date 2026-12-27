"""PS/2 based tests of R19 session controls with isolated profiles."""
import os,sys,subprocess as sp,shutil
from tempfile import TemporaryDirectory
from pathlib import Path
from host import compile_host,base
from accept import read_first_slot,x8_slot
from provider17 import ask,click

def test(tmp,vm):
    def run(script,case='profile',**kw):
        env=dict(os.environ,LOCALAPPDATA=str(tmp/case),**kw)
        p=sp.run([vm],input=script,cwd=tmp,env=env,text=True,capture_output=True,timeout=90)
        assert p.returncode==0,(p.returncode,p.stdout[-1000:],p.stderr[-500:])
        return p.stdout,p.stderr
    sec=':g r\n'+click(700,420)
    export=':k10\n'+click(342,203)+'!cat log-1.txt\n'
    toggles=''.join(click(x,392) for x in (168,386,635,837))
    source=tmp/'note.txt'
    source.write_text('fixture')
    script=sec+toggles+':k9\n'+click(162,649)+':k2\n'+click(790,208)+':g i\n'+ask('ollama demo:1b check')+click(120,201)+click(855,650)+'!cat vxi-1.txt\n:w 10\n:g h\n'+export+'!ls\n'
    out,err=run(script,'gates',MC8_OPEN17=str(source),MC8_OLLAMA_TEST='200')
    assert 'Ollama explicit request' not in err and 'imports/note.txt' not in out,(out,err)
    for msg in ('AI requests blocked','Host clipboard blocked','Windows file transfers blocked','Network paused in Security Center','Security Center has disabled provider requests'):
        assert msg in out,(msg,out[-1500:])
    print('PASS session permission switches, blocked file picker, blocked guest adapter and denied provider request')
    out,err=run(':g n\none.txt\n:t secret draft\n:c a\n:pc\n'+sec+click(633,388)+':g n\ntwo.txt\n:pv\n:g s\n:g h\n!cat two.txt\n','clipboard')
    assert '!cat two.txt' in out and 'secret draft' not in out.split('!cat two.txt')[-1],out
    print('PASS clipboard denial on a previously populated host clipboard')
    out,err=run(sec+toggles+':k10\n'+click(147,237)+':t clipboard\n'+click(348,204)+'!cat log-1.txt\n','search')
    assert 'Host clipboard blocked' in out and 'AI requests blocked' not in out,out
    print('PASS F10 substring search and filtered log export')
    profile=tmp/'profile'/'MC8-R17-Plus'
    disk=profile/'MC8_HEX_Data.img'
    out,err=run(':g n\nkept.txt\n:t Personal data\n:g s\n:g h\n'+sec+click(891,207)+click(509,652)+export+':g h\n:k11\n'+click(493,207))
    assert 'Verified current save, app packages and memory maps' in out,(out,err)
    assert disk.stat().st_size==320<<20,(err,disk.stat().st_size)
    commit=x8_slot(disk)
    out,err=run('!cat kept.txt\n'+sec+click(491,279))
    assert 'Personal data' in out and (profile/'active.profile').read_bytes()==b'\1',(out,err)
    out,err=run('!ls\n'+sec+click(166,279))
    assert 'kept.txt' not in out and (profile/'active.profile').read_bytes()==b'\0',(out,err)
    out,err=run('!cat kept.txt\n'+sec+click(826,279))
    assert 'Personal data' in out and (profile/'active.profile').read_bytes()==b'\0' and x8_slot(disk)==commit
    print('PASS integrity check, 256 to 320 MiB expansion, independent Workshop disk, switch back and refusal of Vault without DPAPI')
    users=sec+click(591,205)
    out,err=run(users+click(710,207)+'switcher\n'+click(181,383))
    assert (profile/'User01.name').read_bytes().rstrip(b'\0')==b'switcher',(out,err)
    assert (profile/'active.profile').read_bytes()==b'\3',(out,err)
    out,err=run('!touch separate.txt\n!save\n!ls\n'+sec+click(144,276))
    assert 'kept.txt' not in out and (profile/'active.profile').read_bytes()==b'\0',(out,err)
    assert read_first_slot(profile/'User01'/'MC8_HEX_Data.img')('separate.txt')==b''
    out,err=run('!ls\n')
    assert 'kept.txt' in out and 'separate.txt' not in out and x8_slot(disk)==commit,out
    print('PASS named local account creation, separate X8 file tree, returning to original account')
    out,err=run(sec+click(296,650)+'4821\n4821\n:w 5\n:g s\n','pin')
    assert 'Profile PIN set.' in out and 'SAVED TO MC8 DISK' in out,out
    out,err=run('0000\n:w 5\nvmprobe\n4821\n:w 5\n!vmprobe\n','pin')
    assert out.count('vm  PASS 17  FAIL 0  SKIP 0')==1,out
    print('PASS persistent PIN creation, failed unlock, successful unlock and VM probes')
    out,err=run(':k1\n:m 82 750 0\n:w 36\n:f0\n:m 513 373 0\n:w 3\n:f1\n','thumb')
    def changed(n):
        data=(tmp/f'screen{n}.bgra').read_bytes()
        return sum(data[4*(y*1024+x):4*(y*1024+x)+3]==b'\xbf\xe8\x4c' for x in range(220) for y in range(586,733))
    assert changed(0)>changed(1)+500,(changed(0),changed(1))
    print('PASS delayed dock thumbnail and dismissal on mouse leave')
    filename=tmp/'transfer.bin'
    script=':k8\n'+click(581,654)+click(900,212)+click(700,296)+':k2\n'+click(120,270)+click(120,270)+click(120,272)+click(902,207)+':g s\n!ls\n'
    out,err=run(script,'transfer',MC8_SAVE17=str(filename))
    assert filename.exists(),(out,err)
    assert len(filename.read_bytes())==131856 and filename.read_bytes()==read_first_slot(tmp/'transfer'/'MC8-R17-Plus'/'MC8_HEX_Data.img')('m14/run1.bin')
    print('PASS F8 binary run exported through F2 with all 131856 bytes intact')
    if shutil.which('node'):
        sp.run([sys.executable,'-B',base/'companion'/'test_companion.py','--node','--run-file',filename],check=True)
if __name__=='__main__':
    with TemporaryDirectory(prefix='mc19-') as f:
        root=Path(f)
        if len(sys.argv)==1:
            host=root/'adapter'
            compile_host(host)
        else:host=Path(sys.argv[1]).resolve()
        test(root,host)
