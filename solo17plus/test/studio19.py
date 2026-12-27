"""Drive Workbench 2.0 and the MCA2 app builder on a temporary profile."""
import os, sys, subprocess
from pathlib import Path
from tempfile import TemporaryDirectory
from host import compile_host

def c(x,y):
    return f':m {x} {y} 1\n:m {x} {y} 0\n'

def check(base,host):
    def run(s,profile,package=None):
        env=dict(os.environ,LOCALAPPDATA=str(base/profile))
        if package is not None:
            path=base/'instance.mca'
            path.write_text(package)
            env['MC8_OPEN17']=str(path)
            s=':k2\n'+c(792,206)+s
        r=subprocess.run([host],cwd=base,input=s,text=True,capture_output=True,timeout=100,env=env)
        assert r.returncode==0,(r.returncode,r.stderr[-500:],r.stdout[-500:])
        return r.stdout
    f7=':k7\n'
    play=c(650,250)
    out=run(f7+c(700,204)+'wave\n'+c(105,386)+play+play+c(793,650)+'!cat projects/wave/result-1.csv\n:g s\n','project')
    assert 'WORKBENCH BREAK   LINE 3' in out and 'WORKBENCH COMPLETE   TICKS 17' in out and 'R0,73400,73400' in out,out
    print("PASS project creation, breakpoint before line 3, continue, CSV into project and disk save")
    out=run(f7+c(270,282)+c(758,204)+'module\n'+play+c(278,282)+play+'!ls\n','project')
    assert 'projects/wave/module.asm' in out and 'R0 0' in out and 'TICKS 17' in out,out
    print("PASS cold reopen, multiple source tabs and per-folder file creation")
    out=run(f7+c(320,250)+':c a\n:t DIV R0, 0\n:k7\n'+play+'!ls\n','div')
    assert 'WORKBENCH COMPLETE' not in out,out
    out=run(f7+c(320,250)+':c a\n:t OR R0, 42\n:k7\n'+play,'or')
    assert 'TICKS 0   R0 42' in out,out
    print("PASS editor draft, refused zero divisor and bitwise OR")
    center=f7+c(870,249)
    allow=c(450,371)
    read=c(450,408)
    install=c(812,651)
    report=c(840,651)
    build=c(655,205)
    create=c(851,649)
    out=run(center+build+c(174,329)+'doubler\n'+c(210,549)*3+create+allow+install*2+c(665,603)+report*2+
            '!ls\n!cat packages/doubler-v1-1.mca\n!cat report-1.txt\n:g s\n','apps')
    assert ('MCA2|doubler|1|My converter|scale|report|Input|Output|2|1|0|1|51' in out and
            'apps18/doubler.app' in out and 'Input 10   /   Output 20.000' in out and 'report-2.txt' not in out),out
    print("PASS graphical MCA2 package creation, installation, run, report and one-report resource cap")
    out=run(center+c(258,250)+c(523,206)+c(178,458)+'3\n'+create+allow+install*2+c(665,603)+report+
            '!cat report-2.txt\n!ls\n','apps')
    assert 'My converter   /   v2' in out and 'Output 30.000' in out and 'packages/doubler-v1-1.mca' in out,out
    print("PASS Remix updated installed app to version 2, changed scale and preserved original")
    custom=center+c(145,497)
    delta='MCA2|delta|1|Signal delta|diff|m14+report|1|51'
    out=run(custom+allow+install*2+report+'!ls\n','deny',delta)
    assert 'apps18/delta.app' in out and 'report-1.txt' not in out,out
    out=run(custom+allow+read+install*2+report+'!cat report-1.txt\n','grant',delta)
    assert 'Signal delta' in out and 'Delta' in out and 'Channel 0 - 1' in out,out
    out=run(custom+install+'!ls\n','invalid',delta[:-2]+'102')
    assert 'imports/instance.mca' in out and 'apps18/delta.app' not in out,out
    print("PASS M14 delta service gating, adjacent channel read and rejection of invalid plot limit")

if __name__=='__main__':
    with TemporaryDirectory() as d:
        path=Path(d)
        if len(sys.argv)>1:host=Path(sys.argv[1]).resolve()
        else:
            host=path/'guest'
            compile_host(host)
        check(path,host)
