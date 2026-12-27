"""R19 VXi11 PS/2 guest checks with separate disposable profiles."""
import os,sys,subprocess as sp
from pathlib import Path
from tempfile import TemporaryDirectory
from host import compile_host
from assistant17 import click,ask

def test(root,host):
    def run(script,profile="test"):
        p=sp.run([host],cwd=root,input=script,text=True,capture_output=True,timeout=100,
                 env=dict(os.environ,LOCALAPPDATA=str(root/profile)))
        assert p.returncode==0,(p.returncode,p.stdout[-800:],p.stderr[-500:])
        assert 'explicit request' not in p.stderr,p.stderr
        return p.stdout

    home=':g i\n'
    confirm=click(120,202)
    cancel=click(245,202)
    save=':g s\n'
    out=run(home+ask('remember private demo')+cancel+ask('recall')+'!ls\n')
    assert 'No pinned memories' in out and 'sys19/pins.bin' not in out,out
    out=run(home+ask('remember Run Copper 42')+confirm+ask('23*4')+click(502,202)+confirm+save)
    assert 'SAVED TO MC8 DISK' in out,out
    out=run(home+ask('recall'))
    assert '2 of 8 slots' in out and 'Run Copper 42' in out and '23*4\n92' in out,out
    out=run(home+ask('recall copper')+ask('forget pins')+cancel+ask('recall')+ask('forget pins')+confirm+save)
    assert 'Run Copper 42' in out and 'SAVED TO MC8 DISK' in out,out
    assert 'No pinned memories' in run(home+ask('recall'))
    print('PASS optional memory, cancelled request, pin question and answer, cold start, keyword recall and clearing pins')

    gen=ask('generate asm studio node 511 channel 63 steps 7')
    out=run(home+ask('generate asm node 512')+ask('generate asm steps 0')+gen+cancel+'!ls\n','code')
    assert out.count('Template help')==2 and 'workbench/generated-' not in out,out
    out=run(home+gen+confirm+home+ask('debug workbench')+':k7\n'+click(685,250)+'!cat workbench/generated-1.asm\n'+save,'code')
    assert 'Workbench source assembled' in out and 'M14 ticks   8' in out and 'WORKBENCH COMPLETE   TICKS 8' in out,out
    assert 'PULSE 511, 63, R1' in out and 'STEP 7' in out and 'SAVED TO MC8 DISK' in out,out
    out=run(home+ask('generate asm')+confirm+'!ls\n','code')
    assert 'workbench/generated-2.asm' in out and 'workbench/generated-1.asm' in out,out
    print('PASS bounded ASM generation with review, cancellation, no overwrite, Studio cell input, M14 address 32767 and F7 execution')
    out=run(':g n\ntrial.asm\n:t READ R1, 512, 3\n:g s\n:k7\n'+click(152,250)+home+ask('debug workbench'),'debug')
    assert 'Assembly stopped on line 1' in out and 'Address or tick count' in out and 'WORKBENCH COMPLETE' not in out,out
    out=run(home+ask('plan experiment')+ask('troubleshoot sound')+ask('guide asm')+ask('open workbench then m14 then files')+confirm+'!win list\n')
    for phrase in ('Proposed experiment','Windows output device','Workbench register language','1.  Development Studio','2.  M14','3.  File manager','* System Center'):
        assert phrase in out,(phrase,out)
    print('PASS invalid operand diagnosis, cross-app experiment advice, offline troubleshooting and confirmed 3-destination plan')
if __name__=='__main__':
    with TemporaryDirectory() as d:
        root=Path(d)
        if len(sys.argv)==1:
            host=root/'host'
            compile_host(host)
        else:host=Path(sys.argv[1]).resolve()
        test(root,host)
