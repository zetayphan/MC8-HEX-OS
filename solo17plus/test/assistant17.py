"""Drive the native VXi11 panel with PS/2 and restart on an isolated disk.
Use after build.py, or supply a prelinked Solo Win32 test adapter."""
import os
import subprocess as sp
import tempfile
from pathlib import Path
import sys
from host import compile_host


def click(x,y):
    return f':m {x} {y} 1\n:m {x} {y} 0\n'


def ask(s):
    return click(510,649)+s+'\n'


def test(tmp,exe):
    def run(s):
        p=sp.run([exe],cwd=tmp,input=s,text=True,capture_output=True,timeout=110,
                 env=dict(os.environ,LOCALAPPDATA=str(tmp)))
        assert p.returncode==0,(p.stderr,p.stdout[-1000:])
        return p.stdout
    s=':g o\n'+click(250,682)+'The report is ready. The report covers wave analysis. Results should be saved.\n'
    s+=':g i\n'+ask('find text wave')+ask('summarize notes.txt')+ask('explain diagnostics')
    s+=ask('open bogus widgets')+ask('open calculator and paint')+ask('please open Paint')
    s+=click(240,201)+ask('bring up the calendar')+click(130,201)+'!win list\n'
    out=run(s)
    for key in ('notes.txt   [text]','Key passages','The report covers wave analysis.',
                'VXi11 / Diagnostics','I could not match','one destination','Open Paint?',
                'Open Calendar?','* Calendar'):
        assert key in out,(key,out[-2100:])
    assert 'Paint   64 x 32' not in out
    print('PASS VXi11 file content search, local summary, diagnostic help, unknown and multi-target rejection, preview cancel and confirm.')
    s=':g i\n'+ask('M14 node 511')+ask('M14 node 512')+ask('M14 peak')
    s+=ask('factorial 1000')*4+ask('35*2')
    s+=click(676,201)+click(809,201)+':g s\n!ls\n'
    out=run(s)
    for key in ('M14 node 511   /   Tick','C63   ','Choose a node from 0 to 511','Largest channel change',
                'vxi9/chat-000001.vx9','chat-000001.vx9.001','SAVED TO MC8 DISK'):
        assert key in out,(key,out[-1300:])
    print('PASS VXi11 node 511, channel 63, invalid-node rejection, peak analysis and multi-record chat serialization.')
    s=':g i\n'+click(850,201)+click(810,201)+ask('what was my last question')
    s+=ask('6*8')+click(674,201)+click(810,201)+':g s\n!ls\n'
    out=run(s)
    assert 'VXi11 / Session history\n35*2' in out and 'chat-000002.vx9' in out,out
    s=':g i\n'+click(850,201)+click(94,201)+click(810,201)+ask('what did I ask')
    out=run(s)
    assert 'VXi11 / Session history\n35*2' in out,out
    print('PASS VXi11 multi-record cold restart, two non-overwriting archives and selection of prior saved conversation.')


    s=':g i\n'+click(320,160)+':t 35*2\n'+click(860,242)+click(120,650)+click(830,650)+click(810,201)+ask('what did I ask')
    out=run(s)
    assert 'VXi11 / Session history' in out and '35*2' in out,out
    print('PASS search saved chats, choose a matching archive and confirm resume')
    s=':g n\nreview.txt\n:t def experiment(\n:g i\n'+ask('workspace context')+ask('review tab 1')
    s+=ask('Tips for M14')+ask('Guide Calendar')+ask('Analyze M14')+ask('open Paint then Calendar then Files')
    s+=click(240,201)+ask('open Paint then Calendar then Files')+click(120,201)+'!win list\n'
    out=run(s)
    for key in ('Current workspace','review.txt','Function markers','Check delimiter pairing at line 1',
                'Press F8, choose Snapshot','Calendar provides a date view','Words that moved','of 32768',
                '1.  Paint','2.  Calendar','3.  File manager','* System Center'):
        assert key in out,(key,out[-2200:])
    assert out.count('Paint   64 x 32')==1
    print('PASS draft scan, workspace context, guide inference, M14 analysis and confirmed three-view plan')


if __name__=='__main__':
    with tempfile.TemporaryDirectory() as d:
        root=Path(d)
        if len(sys.argv)==1:
            exe=root/'guest'
            compile_host(exe)
        else:exe=Path(sys.argv[1]).resolve()
        test(root,exe)
