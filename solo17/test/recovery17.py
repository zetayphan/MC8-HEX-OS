"""Exercise the Home and Recovery views on independent disposable volumes."""
from pathlib import Path
from tempfile import TemporaryDirectory
import hashlib, os, subprocess, sys
from host import compile_host
from accept import read_first_slot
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
    def run(settings,script):
        r=subprocess.run([host],cwd=root,env=dict(os.environ,LOCALAPPDATA=str(root/settings)),
                         text=True,capture_output=True,check=True,input=script,timeout=100)
        return r.stdout
    volume=root/'snapshots'/'MC8-R17-Solo'
    disk=volume/'MC8_HEX_Data.img'
    out=run('snapshots',''.join(f':g n\n{word}.txt\n:t entry {word}\n:g s\n' for word in ['one','two','three','four']))
    assert out.count('SAVED TO MC8 DISK')==4,out
    points=sorted(volume.glob('MC8_Auto_*.x7'))
    assert [int.from_bytes(p.read_bytes()[4:8],'little') for p in points]==[4,2,3]
    before=digest(disk)
    start=':k12\n'+click(890,415)
    out=run('snapshots',start+click(904,415)+click(776,415))
    assert 'RECOVERY COMPLETE' not in out and digest(disk)==before and not list(volume.glob('MC8_PreRestore*'))
    out=run('snapshots',start+click(776,415))
    assert 'RECOVERY COMPLETE' in out,out
    backups=list(volume.glob('MC8_PreRestore_*.img'))
    assert len(backups)==1 and digest(backups[0])==before and digest(disk)!=before
    out=run('snapshots','!ls\n!cat three.txt\n!diskstat\n')
    assert all(k in out for k in ['one.txt','two.txt','three.txt','entry three','SAVED GENERATION: 5']) and 'four.txt' not in out,out
    print('PASS four saves, three rotating checkpoints, cancel, restore, exact safety copy, restart and generation 5')
    before=digest(disk)
    broken=bytearray(points[0].read_bytes());broken[190]^=1
    points[0].write_bytes(broken)
    points[1].write_bytes(b'corrupt')
    points[2].unlink()
    for b in backups:b.unlink()
    out=run('snapshots',':k12\n'+click(890,306)+click(780,306)+'!diskstat\n')
    assert 'RECOVERY COMPLETE' not in out and 'SAVED GENERATION: 5' in out and digest(disk)==before
    assert not list(volume.glob('MC8_PreRestore*'))
    print('PASS damaged, incomplete and absent records excluded, existing volume unchanged')
    out=run('home',drag(95,440,270,440)+click(920,145)+click(201,360)+click(243,360)+click(162,360)+':g s\n')
    assert 'Desktop 2' in out and 'Desktop 3' in out and 'SAVED TO MC8 DISK' in out,out
    dock=read_first_slot(root/'home'/'MC8-R17-Solo'/'MC8_HEX_Data.img')('sys17/dock.bin')
    assert dock[:10]==b'DOCK\x11\x01\x01\x02\x01\x00' and dock[24:26]==bytes([12,13]),dock
    out=run('home',click(95,440)+'!win list\n')
    assert 'Notes' in out or 'NOTES' in out,out
    print('PASS Home drag and drop, scene change, three desks, per-desk layout and cold launch of newly pinned Notes')

if __name__=='__main__':
    with TemporaryDirectory() as d:exercise(Path(d),Path(sys.argv[1]).resolve() if len(sys.argv)>1 else None)
