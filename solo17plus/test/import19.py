"""Optional R19 Personal import. Requires R17 Plus and original R19 adapters."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os,subprocess,sys
from x8_19 import digest,DISK
from accept import x8_files,x8_slot

def saved_run(disk):
    files=x8_files(x8_slot(disk,1))
    name='m14/run1.bin'
    return files[name]+b''.join(files[f'{name}.{i:03d}'] for i in range(1,17))
from provider17 import click

def exercise(d,host,old):
    source=d/'MC8-R19-Solo'/DISK
    target=d/'MC8-R17-Plus'/DISK
    def run(program,script,choice='Y'):
        env=dict(os.environ,LOCALAPPDATA=str(d),MC8_TEST_IMPORT=choice)
        env.pop('MC8_TEST_TOOLS',None)
        a=subprocess.run([program],cwd=d,input=script,text=True,capture_output=True,env=env,timeout=100)
        assert not a.returncode,(a.stdout[-500:],a.stderr[-500:])
        return a.stdout
    keys=':g n\nr19.txt\n:t older file\n:g s\n:k8\n'
    keys+=click(538,464)+click(867,590)+click(440,654)+click(900,212)+click(700,296)+':g s\n'
    assert run(old,keys).count('SAVED TO MC8 DISK')==2 and source.exists() and not target.exists()
    before=digest(source)
    run(host,'','C')
    assert not target.exists() and digest(source)==before
    out=run(host,'!cat r19.txt\n!diskstat\n')
    assert 'older file' in out and 'SAVED GENERATION: 2' in out,out
    assert digest(target)==before
    saved=saved_run(target)
    assert len(saved)==131856 and saved==saved_run(source)
    assert 'SAVED TO MC8 DISK' in run(host,':g n\nnew.txt\n:t separate\n:g s\n')
    assert digest(target)!=before and digest(source)==before
    assert 'separate' in run(host,'!cat new.txt\n')
    print('PASS R19 X8 Personal disk import, cancellation, byte-identical M14 run, independent cold save')

if __name__=='__main__':
    with TemporaryDirectory() as d:
        exercise(Path(d),*(Path(p).resolve() for p in sys.argv[1:]))
