"""Test the guest UI transition and shared state through PS/2 input alone."""
from pathlib import Path
import os,subprocess,sys,tempfile
from host import compile_host
from provider17 import click,ask

def check(root,host):
    def run(script):
        env=dict(os.environ,LOCALAPPDATA=str(root))
        env.pop('MC8_TEST_TOOLS',None)
        p=subprocess.run([host],input=script,cwd=root,text=True,capture_output=True,env=env,timeout=135)
        assert p.returncode==0,(p.returncode,p.stdout[-1500:],p.stderr[-500:])
        return p.stdout
    def region(frame,left,top,right,bottom):
        data=(root/f'screen{frame}.bgra').read_bytes()
        return b''.join(data[4*(1024*y+left):4*(1024*y+right)] for y in range(top,bottom))
    tools=':g r\n'
    classic=tools+click(494,313)
    park=':m 110 100 0\n:w 5\n'
    run(':w 65\n'+park+':f10\n'+click(212,18)+':f11\n:e\n'+click(243,168)+':f12\n:e\n'+tools+':f13\n:e\n:g k\nr19 tools\n:f14\n:e\n'+
        ':k8\n'+park+':f15\n'+tools+click(309,367)+park+':f16\n'+classic+park+':f17\n:g h\n'+tools+click(702,315)+park+':f18\n'+classic+park+':f19\n')
    dialogs=[region(i,228,230,821,535) for i in range(11,15)]
    assert len(set(dialogs))==1, 'Badge, keyboard and Quick Find must open the same sheet'
    assert dialogs[0]!=region(10,228,230,821,535)
    assert region(15,58,144,966,675)==region(17,58,144,966,675)!=region(16,58,144,966,675)
    assert region(10,20,130,992,331)==region(19,20,130,992,331)!=region(18,20,130,992,331)
    assert region(15,242,4,343,37)==region(16,242,4,343,37)
    print('PASS both badges, Ctrl+Alt+R, Quick Find, shared top bar, widget opt-in and exact F8 and Home return')
    # The source-state readback is through a second process on the same volume.
    home=':g i\n'
    confirm=click(120,202)
    cancel=click(245,202)
    save=':g s\n'
    out=run(home+ask("remember temporary token")+cancel+ask("recall")+'!ls\n')
    assert 'No pinned memories' in out and 'sys19/pins.bin' not in out,out
    out=run(home+ask('remember Run Copper 42')+confirm+save)
    assert 'SAVED TO MC8 DISK' in out,out
    out=run(home+ask('recall'))
    assert '1 of 8 slots' in out and 'Run Copper 42' in out,out
    out=run(home+ask('recall copper')+ask('forget pins')+cancel+ask('recall')+ask('forget pins')+confirm+save)
    assert 'Run Copper 42' in out and 'SAVED TO MC8 DISK' in out,out
    assert 'No pinned memories' in run(home+ask('recall'))
    print('PASS classic VXi pin confirmation, restore, cancellation and forget')
    gen=ask('generate asm studio node 511 channel 63 steps 7')
    out=run(home+ask('generate asm node 512')+ask('generate asm steps 0')+gen+cancel+'!ls\n')
    assert out.count('Template help')==2 and 'workbench/generated-' not in out,out
    out=run(home+gen+confirm+home+ask('debug workbench')+':k7\n'+click(685,250)+'!cat workbench/generated-1.asm\n'+save)
    assert 'Workbench source assembled' in out and 'M14 ticks   8' in out and 'WORKBENCH COMPLETE   TICKS 8' in out,out
    assert 'PULSE 511, 63, R1' in out and 'STEP 7' in out and 'SAVED TO MC8 DISK' in out,out
    out=run(home+ask('generate asm')+confirm+'!ls\n')
    assert 'workbench/generated-2.asm' in out and 'workbench/generated-1.asm' in out,out
    print('PASS classic VXi Generate ASM to advanced F7, 8 M14 ticks, no overwrite')

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)
        if len(sys.argv)==1:
            host=root/'host'
            compile_host(host)
        else:host=Path(sys.argv[1]).resolve()
        check(root,host)
