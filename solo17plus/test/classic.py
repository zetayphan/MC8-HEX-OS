#!/usr/bin/env python3
"""Drive the R17 Plus classic screens with its PS/2 queues and disposable X8 storage.
Run python3 -B test/classic.py after build.py, or pass an existing test host
as the sole argument. Only the board's Windows calls are simulated.
"""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib
import os
import re
import struct
import subprocess
import sys

from host import compile_host
from accept import read_first_slot


def click(x,y):
    return f':m {x} {y} 1\n:m {x} {y} 0\n'


def ask(s):
    return click(510,649)+s+'\n'


def test(root,host):
    if host is None:
        host=root/'host'
        compile_host(host)
    profile=root/'profile'
    def run(script):
        p=subprocess.run([host],input=script,cwd=root,text=True,capture_output=True,
                         env=dict(os.environ,LOCALAPPDATA=str(profile)),timeout=115)
        assert p.returncode==0,(p.returncode,p.stdout[-1500:],p.stderr[-500:])
        assert 'UNKNOWN COMMAND' not in p.stdout,p.stdout
        return p.stdout

    # Query the window list only after cycling through every tab. The launch
    # shortcuts operate on graphical views and must not reopen a command draft.
    s=''.join(f':k{i}\n:f{i}\n' for i in range(1,13))
    s+=''.join(click(94+76*i,156)+f':f{i+13}\n' for i in range(12))
    s+='!win list\n:k8\n'
    # Select the final node and channel. These are beyond the R16 limits.
    s+=click(516,456)+click(771,589)
    s+=click(581,654)+click(440,654)+click(285,654)
    s+=click(900,212)+click(700,296)+click(790,207)+click(907,207)
    s+=':g i\n'+ask('What is the M12 status?')+click(145,649)+click(845,649)
    s+=ask('7*(3+2)')+ask('ans*2')
    # Opt in to a saved chat, including the separate confirmation.
    s+=click(677,200)+click(810,200)+':g s\n!win list\n'
    s+=':g c\n!win list\n:g i\n!win list\n:g h\n!win list\n'
    out=run(s)
    # Check the actual selected fill at each tab position in all 24 captures.
    # Only inspect the top row of each tab to exclude labels and the mouse.
    bodies=set()
    for i in range(24):
        file=root/f'screen{i+1}.bgra'
        raw=file.read_bytes()
        assert len(raw)==1024*768*4
        row=raw[136*4096:137*4096]
        tabs=[row[4*x:4*x+3] for x in range(60,968,76)]
        assert len(set(tabs))==2 and tabs.count(tabs[i%12])==1,(i,tabs)
        if i<12:bodies.add(hashlib.sha256(raw[210*4096:540*4096]).digest())
        file.unlink()
    assert len(bodies)==12
    assert re.findall(r'WINDOWS   (\d+)',out)==['3','4','4','4','4'],out
    assert re.findall(r'^(\d+) \* (.+?)   OPEN$',out,re.M)==[
        ('3','System Center'),('4','VXi9'),('3','System Center'),
        ('4','VXi9'),('1','HEX OS Lite')],out
    print('PASS all twelve System Center tabs via PS/2 F1-F12 and mouse, distinct views, one window and VXi9 reuse')

    assert 'SAVED TO MC8 DISK' in out,out
    disk=profile/'MC8-R17-Plus'/'MC8_HEX_Data.img'
    blob=read_first_slot(disk)
    saved=blob('m12/run1.bin')
    assert len(saved)==4112 and saved[:8]==b'M12\x01\x40\x10\x3f\x0f',saved[:16]
    tick,*words=struct.unpack_from('<I1024i',saved,8)
    assert words[1023]!=0
    csv=blob('m12/live1.csv')
    assert len(csv)>8192
    lines=csv.decode('ascii').splitlines()
    assert lines[0]=='tick,node,channel,raw_q16_16' and len(lines)==1025
    assert lines[1:]==[f'{tick},{i//16},{i%16},{val}' for i,val in enumerate(words)]
    print('PASS M12 node 63 channel 15, 4112-byte run and all 1024 CSV rows across chained X8 records')

    assert 'VXi11 / M12 snapshot' in out and f'M12 is at tick {tick}.' in out,out
    assert 'VXi11 / M12 changes' in out and 'Largest changes' in out,out
    assert re.search(r'[1-9]\d* words differ from the marked state',out),out
    changes=blob('vxi-1.txt').decode('ascii')
    assert 'Largest changes' in changes and f'Current tick {tick}' in changes,changes
    rows=re.findall(r'Node (\d+)  C(\d+)    (-?\d+) -> (-?\d+)    delta ([+-]\d+)',changes)
    assert len(rows)==3 and any(int(n)==63 for n,*_ in rows),changes
    previous=2**32
    for n,k,before,after,delta in rows:
        assert words[int(n)*16+int(k)]==int(after)
        assert int(after)-int(before)==int(delta) and abs(int(delta))<=previous
        previous=abs(int(delta))
    assert '\n35\n' in out and '\n70\n' in out,out
    archive=blob('vxi9/chat-000001.vx9')
    assert archive[:5]==b'VX9\x01\x04' and b'ans*2' in archive
    print('PASS VXi11 live M12 readings and signed channel changes, calculator follow-up, Save Q&A and explicit chat archive')

    # Run a new process. Restore Run 1 through the confirmation button, ask
    # VXi9 to read its tick, and resume the chat from persistent storage.
    r=':k8\n'+click(900,212)+click(900,296)+click(800,296)
    r+=':g i\n'+ask('What is the M12 status?')
    r+=click(872,200)+click(810,200)+click(845,649)
    r+=ask('6*(8+1)')+ask('ans-7')+'!cat vxi-2.txt\n'
    cold=run(r)
    assert f'M12 is at tick {tick}.' in cold,cold
    assert 'Saved chat' in cold and 'QUESTION\nans*2\n\nANSWER\n70' in cold,cold
    assert '\n54\n' in cold and '\n47\n' in cold,cold
    # Same hardware, two coordinate systems. Final visible M12 node
    # 63 maps to M14 node 231, with identical values in channels 0-15.
    both=run(':k8\n'+click(900,212)+click(900,296)+click(800,296)+':g i\n'+ask('M12 node 63')+ask('M14 node 231')+ask('M12 node 64'))
    assert 'Choose a node from 0 to 63' in both,both
    for label in ('M12 node 63   /','M14 node 231   /'):
        assert label in both and f'C15   {words[-1]} (' in both.split(label)[-1].split('mc8>')[0],both
    print('PASS M12 and M14 node mapping, shared channels, and bounds')
    report=run('!studio m12\n!studio m14\n')
    assert 'M12 snapshot   4096 BYTES' in report and 'M14 snapshot   131072 BYTES' in report,report
    print('PASS Studio reads the original 4096-byte subset and full 131072-byte grid')
    print('PASS cold restart, confirmed M12 restore, VXi9 verification, chat resume and new arithmetic')


if __name__=='__main__':
    if len(sys.argv)>2 or not __debug__:raise SystemExit('python3 -B test/classic.py [test-host]')
    with TemporaryDirectory(prefix='SoloFlow-') as d:
        test(Path(d),Path(sys.argv[1]).resolve() if len(sys.argv)==2 else None)
