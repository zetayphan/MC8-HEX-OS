"""Drive R19 Workbench, Windows clipboard, display and task controls via PS/2."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os, re, subprocess as sp, sys
from host import compile_host
from accept import read_first_slot

def click(x,y):
    return f':m {x} {y} 1\n:m {x} {y} 0\n'

def exercise(root,host):
    def run(script,name):
        p=sp.run([host],cwd=root,env=dict(os.environ,LOCALAPPDATA=str(root/name)),
            text=True,capture_output=True,input=script,timeout=90)
        assert p.returncode==0,(p.returncode,p.stdout[-800:],p.stderr[-500:])
        return p.stdout
    out=run(':g n\none.txt\n:t guest message\n:c a\n:pc\n:g n\ntwo.txt\n:pv\n:g s\n:g h\n!cat two.txt\n','clip')
    assert '!cat two.txt\nguest message\n' in out,out
    print('PASS explicit Ctrl+Shift+C and Ctrl+Shift+V through the Windows clipboard adapter')
    csv=click(788,650)+'!cat workbench/result-1.csv\n'
    go=click(680,250)
    out=run(':k7\n'+go+click(565,650)*2+'!win list\n:k7\n'+click(680,650)+'!win list\n:k7\n'+csv,'cross')
    assert 'WORKBENCH COMPLETE   TICKS 17   R0 73400' in out,out
    assert '* Hex Lab X   OPEN' in out and '* HEX Nexus X   OPEN' in out and '8 plotted' in out,out
    assert len(re.findall(r'^R[0-7],\d+,-?\d+$',out,re.M))==8 and 'R0,73400,73400' in out,out
    print('PASS Studio to M14, Workbench execution, confirmed Lab transfer, Nexus plot and 8-row CSV')
    out=run(':k7\n'+click(320,250)+':c a\n:t MOV R0, 42\n:k7\n'+click(500,250)+csv,'edit')
    assert 'WORKBENCH COMPLETE   TICKS 0   R0 42' in out and 'R0,42,42' in out,out
    out=run(':g n\ntrial.asm\n:t MOV R0, -1\n:g s\n:k7\n'+click(152,250)+go+csv,'load')
    assert 'R0,4294967295,-1' in out,out
    out=run(':g n\nerror.asm\n:t READ R0, 512, 0\n:g s\n:k7\n'+click(152,250)+go+csv,'invalid')
    assert 'WORKBENCH COMPLETE' not in out and 'register,raw_u32' not in out,out
    print('PASS Step on a live editor draft, signed and unsigned output, invalid M14 address refused')
    out=run('!installdemo\n!run apps/loop.elf\n:k5\n'+click(780,285)+':w 35\n!ps\n:k5\n'+click(780,285)+':w 35\n!ps\n:k5\n'+click(888,285)*2+'!ps\n','proc')
    ticks=list(map(int,re.findall('PID: 1 SLICES: (\\d+)',out)))
    assert len(ticks)==2 and ticks[0]==0 and ticks[1]>=30 and 'STOPPED' in out and 'NO RESIDENT JOBS' in out,out
    print('PASS resident guest program pause, resume, confirmed stop and task list')
    out=run(':k4\n'+click(188,530)+':f1\n'+click(175,560)+':f2\n'+click(175,635)+':f3\n'+click(175,820)+':f4\n:k3\n'+click(840,205)+':g s\n!vmprobe\n','screen')
    for n,sz in enumerate((1280*800,1440*900,1920*1080,1024*768),1):
        assert (root/f'screen{n}.bgra').stat().st_size==4*sz
    assert 'vm  PASS 17  FAIL 0  SKIP 0' in out,out
    config=read_first_slot(root/'screen'/'MC8-R17-Plus'/'MC8_HEX_Data.img')('sys18/options.bin')
    assert config[-4:-2]==bytes([0,1]),config[-8:]
    print('PASS all four framebuffer sizes, 128 MiB guest pool selection and 17 VM probes after the change')

if __name__=='__main__':
    with TemporaryDirectory() as d:
        root=Path(d)
        if len(sys.argv)==1:
            host=root/'guest'
            compile_host(host)
        else:host=Path(sys.argv[1]).resolve()
        exercise(root,host)
