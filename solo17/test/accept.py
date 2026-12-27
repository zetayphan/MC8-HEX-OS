#!/usr/bin/env python3
"""Exercise release guest .o files on Linux via a synthetic Win32 host."""
from pathlib import Path
import json, hashlib, subprocess as sp, tempfile, os, sys, shutil, fcntl, struct
from host import compile_host,base
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
disk_name='MC8_HEX_Data.img'
def read_first_slot(disk):
    """Inspect records on a disposable, freshly committed X7 volume."""
    files={}
    with disk.open('rb') as f:
        assert f.read(12)==b'MC8-DATA-X7\0'
        f.seek(512)
        magic,gen,_,flags=struct.unpack('<4I',f.read(16))
        count=flags>>8
        assert (magic,gen,flags&255)==(0x4d433846,1,7) and 0<count<=4096
        for _ in range(count):
            name,data,used,n,raw=struct.unpack('<64s8192s3I',f.read(8268))
            if used:
                name=name.partition(b'\0')[0].decode('ascii')
                assert name and name not in files and n<=8192 and raw<=1
                files[name]=data[:n]
    def blob(name):
        content=files[name]
        for i in range(1,1000):
            more=files.get(f'{name}.{i:03d}')
            if more is None:break
            assert len(content)==8192*i
            content+=more
        return content
    return blob

def desktop_actions(run,require,disk):
    """Drive the guest with the same Ctrl+Alt sequences as the Windows menus."""
    profile='Desktop actions'
    # Click Cancel in the first dialog. Save the second document directly
    # from typing mode, without a separate Ctrl+S. A duplicate must leave
    # the dialog open, so Save disk is blocked until Escape dismisses it.
    report=run(''':g n
:t cancelled.txt
:m 580 458 1
:m 580 458 0
:g n
draft.txt
:t Hello MC-8
:g s
:g n
draft.txt
:g s
:e
:g h
:g o
:m 255 683 1
:m 255 683 0
Reminder from Add note
:g s
''',profile)
    require(report,'SAVED TO MC8 DISK','Native workspace','Added to notes.txt')
    assert report.count('SAVED TO MC8 DISK')==2 and 'UNKNOWN COMMAND' not in report
    assert read_first_slot(disk(profile))('draft.txt')==b'Hello MC-8'
    # On cold boot, inspect the file list and Notes. Click Starred under
    # All apps, then exercise the remaining shortcuts. Use read-only
    # diagnostics at the end to check exact file text and disk generation.
    restored=run(''':g f
!ls
:g o
:g a
:m 575 683 1
:m 575 683 0
:g b
:g p
:g u
:g g
!cat draft.txt
!diskstat
''',profile)
    require(restored,'RAM FILES:','draft.txt  TEXT  10 BYTES','notes.txt  TEXT',
            'Reminder from Add note','> favorites','Select the address bar','Paint   64 x 32',
            'Solo WinMM stereo','theme / wallpaper','\nHello MC-8\n','SAVED GENERATION: 2')
    assert 'cancelled.txt' not in restored and 'UNKNOWN COMMAND' not in restored
    print('PASS desktop menu shortcuts, dialog cancel, duplicate prevention, typing, Add note and X7 cold restart')

def main(tmp):
    exe=tmp/'test'
    compile_host(exe)
    def run(script,profile='New PC',rc=0,answers='Y'):
        proc=sp.run([exe],cwd=tmp,input=script,env=dict(os.environ,LOCALAPPDATA=str(tmp/profile),MC8_TEST_IMPORT=answers),encoding='utf8',
                    capture_output=True,timeout=130)
        if proc.returncode!=rc:
            print(proc.stdout[-2200:],proc.stderr);raise AssertionError((proc.returncode,rc))
        return proc.stdout+proc.stderr
    def require(report,*expected):
        for token in expected:
            if token not in report:
                print(report[-8000:]);raise AssertionError('Missing '+token)
    def disk(profile='New PC'):return tmp/profile/'MC8-R17-Solo'/disk_name
    report=run(':f1\n!services\n!diskstat\n')
    require(report,'MC-8 HEX OS R17 / SOLO X86-64','BOOT: SOLO DIRECT','STORAGE: MC8 SNAPSHOT DISK READY','SAVED GENERATION: 0')
    assert sha(disk())=='8bc0264621b25f43723472144e1885ecdfdcbb65c6368d762fa3e8957a3edb6d'
    shot=tmp/'screen1.bgra'
    assert shot.stat().st_size==1024*768*4 and len(set(shot.read_bytes()))>130
    if '--frame' in sys.argv:shutil.copyfile(shot,base/'obj/desktop.bgra')
    print('PASS direct boot, real 1024 x 768 guest framebuffer, original X7 blank hash')
    desktop_actions(run,require,disk)
    full=run('''!appmem guard on
!appmem check
suite list
calc 3*32
suite studio
step
send lab
suite lab
verify
send terminal
suite terminal
compute 12 + 9
suite nexus
run
suite omniverse
pause
step
suite lite
q r h0 c01
template
doc script
!ai ask hello
!appmem test
!appmem check
!appmem guard off
:f2
''')
    require(full,'MC-8 NATIVE DESKTOP','96\n','Hex Studio Pro X','Sent 512 cells to lab','Hex Lab X',
            'PASS sums, flux, trace, replay','Sent 512 cells to terminal','Hex Terminal Pro X','21  0x00000015',
            'HEX Nexus X','Average: 5.5','Omniverse X','Particles 256','Paused  Tick 1','HEX OS Lite','State 3  50.00%',
            'Completed 6 commands','2026-12-25 16:35:10 RTC','75.398','VXi8 / local generation','Hello!')
    assert 'UNKNOWN COMMAND' not in full and sha(shot)!=sha(tmp/'screen2.bgra')
    assert full.count('APP MAPS OK')==2
    require(full,'SOLO GUARD PASS 30 PEER CHECKS')
    print('PASS guest app maps before and after the guarded workflow and 30 peer checks')
    print('PASS six desktop applications, transfer of 512 cells, calculations, HXS, RTC, VXi8 inference')
    report=run('''edit typed12.hex
doc type
:t print(42)
:c acs
:e
doc show
clip show
clip clear
doc paste
clip copy typed12.hex
edit proof12.hex
doc paste
doc save
doc copy
suite terminal
v8 new demo
v8 create script
editor type
:c vzys
:c ENTER
:e
editor show
v8 rename renamed
v8 draft draft12.json
v8 cache cache12.json
v8 new second
v8 recover draft12.json
editor show
v8 restore cache12.json
suite studio
dim 8
step 3
samples
samples csv plot12.csv
studioframe snap12
suite lab
protocol reset
protocol clear
protocol advance 2
protocol measure
protocol write 17 ff3123
protocol advance 1
pipeline run bond 0 50 100
pipeline pump 20
pipeline json runs12.json
pipeline csv runs12.csv
suite nexus
editor on
:c av
:t ;
:c s
:c ENTER
:e
console
new
add func twice(n){return n*2;}
add let x=3;
add print(twice(x));
live start
live step_over
live step_into
live save inspect12.json
live resume
console
prefs export prefs12.json
suite omniverse
universe mode sandbox
pause
dimension set 6
dimension plane xw
dimension second yz 0.008
dimension slice w 0.4
step 12
view analytics
study report12.json
suite lite
!save
''','Six apps')
    require(report,'Editing. Ctrl+S save','Clipboard empty','Text copied','Pasted','Document copied',
            'Script ready','42  0x0000002A','Renamed script','Script collection restored',
            'Studio samples 3/500','complete 3/3','Project file saved','\n42\n',
            'Paused L2','Paused L3','Paused L1','Finished','\n6\n','Study saved','SAVED TO MC8 DISK')
    assert 'UNKNOWN COMMAND' not in report
    blob=read_first_slot(disk('Six apps'))
    def obj(name):return json.loads(blob(name))
    assert blob('typed12.hex')==blob('proof12.hex')==b'print(42)'
    assert obj('draft12.json')['project']==obj('cache12.json')['project']=={
        'current':'renamed.hex','files':{'renamed.hex':'print(42)'}}
    assert len(blob('plot12.csv').splitlines())==4 and len(obj('snap12')['extras']['history'])==3
    batch=obj('runs12.json')
    assert batch['state']=='complete' and batch['axis']=='bond' and batch['values']==[0,50,100]
    assert len(batch['rows'])==3 and len(blob('runs12.csv').splitlines())>=4
    pause=obj('inspect12.json')
    assert pause['scope']=='twice' and pause['variables']['n']=='3' and obj('prefs12.json')['format']=='HEX-SETTINGS-12'
    study=obj('report12.json')
    assert study['dimension']['dimension']==6 and study['dimension']['vertex_count']==32 and study['trends']['samples']>=8
    print('PASS R17 PS/2 direct editing, selection, clipboard across Lite/Terminal/Nexus, undo, redo, save, run and debugger')
    print('PASS R17 X7 files for draft/cache, Studio history, Lab sweep, Nexus pauses/settings and Omniverse 6D study')
    # Start with three default windows. Save and reload a full-size desktop.
    report=run('open calendar\n'*37+'!win list\nedit journal\ndoc add large desktop draft\nsession on\n!save\n','Wide')
    require(report,'WINDOWS   40','SAVED TO MC8 DISK')
    require(run('doc show\n!win list\n!diskstat\n','Wide'),'large desktop draft','WINDOWS   40','SAVED GENERATION: 1')
    print('PASS 40-window R17 desktop and unsaved document restored from an X7 session across a cold restart')
    report=run(':m 775 470 0\n!vmprobe\n!selftest\n!installdemo\n!elf apps/long.elf\n')
    require(report,'vm  PASS 17  FAIL 0  SKIP 0','all  PASS 30  FAIL 0  SKIP 0','TASKS RAN: 32/32',
            'PASS FIVE GUEST DESKTOP REPORTS','PASS M12 SYSCALL AND ADDRESS BOUNDS','ELF EXIT: 64')
    print('PASS vmprobe 17/17, selftest 30/30, 32 jobs, ELF64 demo')
    report=run(':m 160 51 1\n:m 160 51 0\n!mouse\n:a4\n:a3\n:a5\n:a6\npause\n:a1\n!win list\n')
    require(report,'CLICKS 1 PRESSES 1 DROPPED 0','WINDOWS   7','Hex Studio Pro X','Hex Lab X',
            'Hex Terminal Pro X','HEX Nexus X','Omniverse X','HEX OS Lite')
    print('PASS mouse travel, press, release, PS/2 scan codes, Alt shortcuts, independent windows')
    report=run('note saved from solo\nsession on\n!save\n:b\n')
    require(report,'SAVED TO MC8 DISK','Backup of the last saved state verified.')
    original=sha(disk())
    files=list(disk().parent.glob('MC8_Backup_*.img'))
    assert len(files)==1 and sha(files[0])==original
    report=run('notes\n!diskstat\nnote second copy\n!save\n')
    require(report,'saved from solo','SAVED GENERATION: 1','SAVED TO MC8 DISK')
    require(run('notes\n!diskstat\n'),'saved from solo','second copy','SAVED GENERATION: 2')
    assert sha(files[0])==original
    print('PASS verified backup, persistent saved state and two cold restarts')
    # Tamper only with the second snapshot on this disposable test disk.
    with disk().open('r+b') as f:
        f.seek(66146*512+8);v=f.read(1)[0];f.seek(-1,1);f.write(bytes([v^1]))
    report=run('notes\n!diskstat\n')
    require(report,'saved from solo','SAVED GENERATION: 1')
    assert 'second copy' not in report
    print('PASS R17 snapshot fallback after damage to newer test record')
    with disk().open('rb') as h:
        fcntl.flock(h,fcntl.LOCK_EX|fcntl.LOCK_NB)
        require(run('',rc=1),'could not lock')
    damaged=disk('bad')
    damaged.parent.mkdir(parents=True)
    damaged.write_bytes(b'preserve this unrelated file')
    require(run('','bad',1),'72 MiB')
    assert damaged.read_bytes()==b'preserve this unrelated file'
    print('PASS disk lock and preservation of wrong-size files')
    old=tmp/'Previous'/'MC8-R8'/disk_name
    old.parent.mkdir(parents=True);shutil.copyfile(files[0],old)
    require(run('notes\nnote new in solo\n!save\n','Previous'),'saved from solo','SAVED TO MC8 DISK')
    assert sha(old)==original and sha(disk('Previous'))!=original
    beside=tmp/disk_name;shutil.copyfile(files[0],beside)
    require(run('notes\n','Adjacent'),'saved from solo')
    assert sha(disk('Adjacent'))==original and sha(beside)==original
    # A recognized prior Solo disk is copied only with consent. No decision
    # can modify the source. A pending import can be declined or cancelled.
    sixteen=tmp/'From16'/'MC8-R16-Solo'/disk_name
    sixteen.parent.mkdir(parents=True);shutil.copyfile(files[0],sixteen)
    require(run('notes\nnote r17 only\n!save\n','From16',answers='NY'),'MC8-R16-Solo','saved from solo','SAVED TO MC8 DISK')
    assert sha(sixteen)==original and sha(disk('From16'))!=original
    require(run('notes\n','From16'),'r17 only')
    print('PASS copy R16 disk into independent R17 profile, save, cold restart, original intact')
    fourteen=tmp/'From14'/'MC8-R14-Solo'/disk_name
    fourteen.parent.mkdir(parents=True);shutil.copyfile(files[0],fourteen)
    require(run('notes\nnote r16 only\n!save\n','From14',answers='NY'),'MC8-R14-Solo','saved from solo','SAVED TO MC8 DISK')
    assert sha(fourteen)==original and sha(disk('From14'))!=original
    require(run('notes\n','From14'),'r16 only')
    print('PASS copy R14 disk into independent R17 profile, save, cold restart, original intact')
    previous_solo=tmp/'Upgrade'/'MC8-R13-Solo'/disk_name
    previous_solo.parent.mkdir(parents=True);shutil.copyfile(files[0],previous_solo)
    twelve=tmp/'Upgrade'/'MC8-R12-Solo'/disk_name
    twelve.parent.mkdir(parents=True);shutil.copyfile(files[0],twelve)
    older_solo=tmp/'Upgrade'/'MC8-R8-Solo'/disk_name
    older_solo.parent.mkdir(parents=True);shutil.copyfile(files[0],older_solo)
    require(run('','Upgrade',answers='C'),'Start R17 Solo')
    assert not disk('Upgrade').exists()
    prompt=run('notes\nnote new solo fifteen\n!save\n','Upgrade',answers='NY')
    require(prompt,'MC8-R13-Solo','saved from solo','SAVED TO MC8 DISK')
    assert 'MC8-R8-Solo' not in prompt and 'MC8-R12-Solo' not in prompt
    assert sha(previous_solo)==sha(older_solo)==sha(beside)==original and sha(disk('Upgrade'))!=original
    require(run('notes\n','Upgrade'),'new solo fifteen')
    from12=tmp/'Twelve'/'MC8-R12-Solo'/disk_name
    from12.parent.mkdir(parents=True);shutil.copyfile(files[0],from12)
    require(run('notes\n','Twelve',answers='NY'),'MC8-R12-Solo','saved from solo')
    assert sha(from12)==sha(twelve)==sha(disk('Twelve'))==original
    earlier=tmp/'Old Solo'/'MC8-R8-Solo'/disk_name
    earlier.parent.mkdir(parents=True);shutil.copyfile(files[0],earlier)
    require(run('notes\n','Old Solo',answers='NY'),'MC8-R8-Solo','saved from solo')
    assert sha(earlier)==sha(disk('Old Solo'))==original
    require(run('!diskstat\n','Decline',answers='N'),'SAVED GENERATION: 0')
    assert sha(disk('Decline'))=='8bc0264621b25f43723472144e1885ecdfdcbb65c6368d762fa3e8957a3edb6d'
    print('PASS import from adjacent, R13 Solo, R12 Solo, R8 Solo and legacy profiles, cancel/decline and source preservation')
    report=run('!soak start 60\n'+':s 10000\n'*361+'!soak status\n')
    require(report,'SOAK PASS','SAMPLES 361')
    print('PASS guest soak routine, 361 samples across one simulated hour, synthetic clock')
if __name__=='__main__':
    if not __debug__:raise RuntimeError('Run this test with assertions enabled')
    with tempfile.TemporaryDirectory(prefix='Solo-É ') as d:main(Path(d))
