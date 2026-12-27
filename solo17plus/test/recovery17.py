"""R19 Home, recovery, integrity and autosave. All volumes are disposable."""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib, os, subprocess, sys
from host import compile_host
from accept import read_first_slot, x8_slot
from files17_flow import click,drag


def digest(path):
    h=hashlib.sha256()
    with path.open('rb') as f:
        while block:=f.read(1024*1024):h.update(block)
    return h.digest()


def exercise(root,host):
    if host is None:
        host=root/'vm'
        compile_host(host)
    def run(settings,script,**opts):
        env=dict(os.environ,LOCALAPPDATA=str(root/settings),**opts)
        r=subprocess.run([host],cwd=root,env=env,text=True,capture_output=True,input=script,timeout=100)
        assert r.returncode==0,(r.returncode,r.stdout[-500:],r.stderr[-500:])
        return r.stdout
    def home(profile):return root/profile/'MC8-R17-Plus'
    def img(profile):return home(profile)/'MC8_HEX_Data.img'
    def point(profile,i):return home(profile)/f'MC8_Auto_{i:02}.x8'
    save=':g s\n'
    volume=home('snapshots')
    disk=img('snapshots')
    out=run('snapshots',''.join(f'!touch log{i}.txt\n!write log{i}.txt Entry {i}\n!save\n' for i in range(1,23)))
    assert out.count('SAVED TO MC8 DISK')==22,out
    points=sorted(volume.glob('MC8_Auto_*.x8'))
    assert [int.from_bytes(p.read_bytes()[4:8],'little') for p in points]==[21,22,*range(3,21)]
    before=digest(disk)
    start=':k12\n'+click(890,415)
    out=run('snapshots',start+click(904,415)+click(776,415))
    assert 'RECOVERY COMPLETE' not in out and digest(disk)==before and not list(volume.glob('MC8_PreRestore*'))
    # The last row on page seven is the oldest surviving generation.
    out=run('snapshots',':k12\n'+click(758,207)*6+click(895,415)+click(780,415))
    assert 'RECOVERY COMPLETE' in out,out
    backups=list(volume.glob('MC8_PreRestore_*.img'))
    assert len(backups)==1 and digest(backups[0])==before and digest(disk)!=before
    out=run('snapshots','!ls\n!cat log3.txt\n!diskstat\n')
    assert all(k in out for k in ['log1.txt','log2.txt','log3.txt','Entry 3','SAVED GENERATION: 23']),out
    assert 'log4.txt' not in out and 'log22.txt' not in out,out
    print('PASS 22 saves, 20 rotating checkpoints, cancel, page 7 restore, exact safety image and generation 23')
    before=digest(disk)
    broken=bytearray(points[0].read_bytes());broken[24]^=1
    points[0].write_bytes(broken)
    points[1].write_bytes(b'corrupt')
    for p in points[2:]:p.unlink()
    for b in backups:b.unlink()
    out=run('snapshots',':k12\n'+click(890,306)+click(780,306)+'!diskstat\n')
    assert 'RECOVERY COMPLETE' not in out and 'SAVED GENERATION: 23' in out and digest(disk)==before
    assert not list(volume.glob('MC8_PreRestore*'))
    # F6 reconstructs the checkpoint from a valid disk and must not alter the disk.
    run('snapshots',':k6\n'+click(320,207))
    repaired=points[2].read_bytes()
    assert digest(disk)==before and int.from_bytes(repaired[4:8],'little')==23
    baseline=x8_slot(volume/'MC8_Base_05.x8',2)
    assert x8_slot(points[2],2,baseline)==x8_slot(disk,0)
    points[2].write_bytes(repaired[:90])
    run('snapshots',':k6\n'+click(320,207))
    assert points[2].read_bytes()==repaired and digest(disk)==before
    print('PASS rejected invalid checkpoints and F6 recreated a missing or damaged point without changing the disk')
    # Corrupt only the newest commit of a disposable X8. Opening the VM
    # must select the earlier valid generation and leave every byte alone.
    with disk.open('r+b') as f:
        f.seek(512+24);b=f.read(1);f.seek(-1,1);f.write(bytes([b[0]^1]))
    damaged=digest(disk)
    out=run('snapshots','!diskstat\n!cat log22.txt\n')
    assert damaged!=before and digest(disk)==damaged
    assert 'SAVED GENERATION: 22' in out and 'Entry 22' in out,out
    print('PASS cold boot checked both commits, recovered generation 22 and left the damaged image untouched')

    compare=':k12\n'+click(765,415)+click(898,273)
    out=run('compare','!touch one.txt\n!write one.txt old\n'+save+'!write one.txt new\n'+save+
            ':g h\n'+compare+save+'!cat one.txt\n!cat recovered/0001-one.txt\n')
    assert '\nnew\n' in out and '\nold\n' in out,out
    out=run('compare','!cat one.txt\n!cat recovered/0001-one.txt\n')
    assert '\nnew\n' in out and '\nold\n' in out and not list(home('compare').glob('MC8_PreRestore*')),out
    # Restore a missing, chained file from history, twice. No reboots or overwrites.
    payload=bytes(range(256))*246
    src=root/'sample.bin';src.write_bytes(payload)
    old1=root/'copy1.bin';old2=root/'copy2.bin'
    out=run('binary',':k2\n'+click(800,207)+save+click(751,610)+'\n'+save+
            compare+click(895,208)+save,MC8_OPEN17=str(src),MC8_SAVE17=str(old1))
    assert old1.exists() and old1.read_bytes()==payload,out
    out=run('binary',':k12\n'+click(765,522)+click(898,273)+click(895,208)+save+'!ls\n',
            MC8_SAVE17=str(old2))
    assert old2.exists() and old2.read_bytes()==payload,out
    assert 'recovered/0001-sample.bin.007' in out and 'recovered/0002-sample.bin.007' in out,out
    print('PASS F12 compared changed and missing files, kept both text versions, copied a split binary twice byte-for-byte')

    # The host advances the simulated clock in milliseconds without real sleeps.
    auto=':k12\n'+click(885,207)
    wait=':s 31500\n:w 3\n'
    out=run('auto',auto+':g n\ntimer.txt\n:t timed draft\n'+wait*2)
    assert out.count('SAVED TO MC8 DISK')==1 and point('auto',1).exists(),out
    before=digest(img('auto'))
    out=run('auto','!cat timer.txt\n'+wait+'!diskstat\n')
    assert 'timed draft' in out and 'SAVED GENERATION: 1' in out and digest(img('auto'))==before,out
    out=run('auto',':g n\nsecond.txt\n:t after restart\n'+wait)
    assert out.count('SAVED TO MC8 DISK')==1 and point('auto',2).exists(),out
    out=run('auto',':k12\n'+click(885,207)*3+save+':g n\ndiscard.txt\n:t volatile draft\n:s 400000\n:w 3\n')
    assert out.count('SAVED TO MC8 DISK')==1,out
    out=run('auto','!ls\n!cat second.txt\n!diskstat\n')
    assert 'after restart' in out and 'discard.txt' not in out and 'SAVED GENERATION: 3' in out,out
    print('PASS timed save of dirty drafts, skipped idle intervals, restart retained autosave, disabled autosave left a new draft unsaved')

    for i,ms in [(2,120000),(3,300000)]:
        # An edit seven seconds before the deadline belongs to the first save.
        # A shorter actual interval would commit before this edit.
        profile=f'period{i}'
        out=run(profile,':k12\n'+click(882,207)*i+f':g n\nperiod.txt\n:t first\n:s {ms-7000}\n:w 2\n:t  second\n:s 8400\n:w 2\n')
        assert out.count('SAVED TO MC8 DISK')==1,out
        assert read_first_slot(img(profile))('period.txt')==b'first second'
    print('PASS 2-minute and 5-minute intervals included late edits on the first save')
    run('session',':g i\n:k4\n'+click(680,540)+save)
    out=run('session','!win list\n!cat desktop.resume\n')
    assert 'WINDOWS   4' in out and 'VXi11   OPEN' in out and '\nenabled\n' in out,out
    print('PASS F4 session restore reopened VXi11 and all four windows')

    out=run('home',drag(95,440,270,440)+click(920,145)+click(201,360)+click(243,360)+click(162,360)+save)
    assert 'Desktop 2' in out and 'Desktop 3' in out and 'SAVED TO MC8 DISK' in out,out
    dock=read_first_slot(img('home'))('sys17/dock.bin')
    assert dock[:10]==b'DOCK\x11\x01\x01\x02\x01\x00' and dock[24:26]==bytes([12,13]),dock
    out=run('home',click(95,440)+'!win list\n')
    assert 'Notes' in out or 'NOTES' in out,out
    print('PASS Home drag and drop, scene change, three desks, per-desk layout and cold launch of newly pinned Notes')
    out=run('display',':k4\n'+click(255,265)+'Workbench\n'+click(650,265)+'imports\n'+click(255,355)+
            click(650,355)+click(255,450)+click(650,450)+click(255,540)+':f2\n'+save)
    data=read_first_slot(img('display'))('sys18/options.bin')
    assert data.startswith(b'HX18Workbench\0') and data[55:].startswith(b'imports\0'),data
    assert data[-8:]==bytes([1,1,1,1,1,0,0,0]),data[-8:]
    before=digest(img('display'))
    run('display',':f3\n')
    assert all((root/f'screen{i}.bgra').stat().st_size==1280*800*4 for i in (2,3))
    assert digest(img('display'))==before
    print('PASS F4 desktop name, folder shortcut, theme, scene pause, widget size, taskbar and 1280 x 800 across cold restart')


if __name__=='__main__':
    with TemporaryDirectory() as d:exercise(Path(d),Path(sys.argv[1]).resolve() if len(sys.argv)>1 else None)
