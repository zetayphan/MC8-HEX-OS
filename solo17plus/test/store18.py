"""Exercise the R19 App Center with PS/2, simulated dialogs and fresh X8 profiles."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import subprocess as sp
import sys

from host import compile_host

def click(x,y):
    return f':m {x} {y} 1\n:m {x} {y} 0\n'

def test(tmp,host):
    def run(script,profile='p1',package=None):
        env=dict(os.environ,LOCALAPPDATA=str(tmp/profile))
        if package is not None:
            source=tmp/'custom.mca'
            source.write_text(package)
            env['MC8_OPEN17']=str(source)
            script=':k2\n'+click(792,206)+script
        p=sp.run([host],cwd=tmp,env=env,text=True,capture_output=True,input=script,timeout=75)
        assert p.returncode==0,(p.returncode,p.stdout[-1000:],p.stderr)
        return p.stdout
    center=':k7\n'+click(870,249)
    permission=click(450,371)
    read=click(450,408)
    ok=click(812,651)
    report=click(840,651)
    installed=click(258,250)
    remove=click(516,650)
    back=click(860,207)
    add10=click(665,603)
    # Installation requires no new Windows file or executable.
    out=run(center+permission+ok+ok+add10+report+'!ls\n!cat report-1.txt\n:g s\n')
    assert 'apps18/temperature.app' in out and 'Celsius 10   /   Fahrenheit 50.000' in out and 'SAVED TO MC8 DISK' in out,out
    out=run(center+installed+ok+report+back+remove+remove+'!ls\n!cat report-2.txt\n:g s\n')
    assert 'apps18/temperature.app' in out and 'Celsius 0   /   Fahrenheit 32.000' in out,out
    print('PASS App Center, converter, optional report grant, cold reopen and removal cancellation')
    upgraded='MCA1|temperature|2|Temperature|scale|report|Fahrenheit|Rankine rounded|1|1|460\r\n'
    out=run(center+click(145,497)+permission+ok+ok+add10+report+'!cat report-3.txt\n:g s\n',package=upgraded)
    assert 'Temperature   /   v2' in out and 'Rankine rounded 470.000' in out,out
    out=run(center+installed+remove+ok+'!ls\n:g s\n')
    assert 'apps18/temperature.app' not in out and 'report-3.txt' in out and 'custom.mca' in out,out
    print('PASS F2 package import, ID-preserving update and removal keeping reports and the source package')
    out=run(center+click(146,397)+permission+ok+ok+report+'!ls\n','p2')
    assert 'apps18/scope.app' in out and 'report-1.txt' not in out,out
    out=run(center+click(146,397)+permission+read+ok+ok+report+'!cat report-1.txt\n','p3')
    assert 'Channel scope' in out and 'Node 0' in out and 'Tick' in out,out
    print('PASS M14 read permission enforced separately from writing reports')
    out=run(center+click(145,497)+ok+'!ls\n','p4',package='MCA1|test|1|Bad|scale|report|x|y|1|0|0')
    assert 'custom.mca' in out and 'apps18/' not in out,out
    print('PASS invalid zero-divisor package rejected')

if __name__=='__main__':
    with TemporaryDirectory() as d:
        root=Path(d)
        if len(sys.argv)==1:
            host=root/'guest'
            compile_host(host)
        else:host=Path(sys.argv[1]).resolve()
        test(root,host)
