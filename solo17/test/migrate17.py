"""R16 to R17 migration via the actual two compiled Solo test hosts.
Run python3 -B test/migrate17.py /path/to/R16-host /path/to/R17-host.
All X7 media, profiles and keyboard input are temporary.
"""
from hashlib import sha256
from pathlib import Path
from tempfile import TemporaryDirectory
import os,struct,subprocess,sys


def click(x,y):
    return f':m {x} {y} 1\n:m {x} {y} 0\n'


def digest(p):
    return sha256(p.read_bytes()).digest()


def records(path,generation):
    records={}
    with path.open('rb') as f:
        assert f.read(12)==b'MC8-DATA-X7\0'
        f.seek((1+(generation-1)*66145)*512)
        magic,g,_,flags=struct.unpack('<4I',f.read(16))
        assert (magic,g,flags&255)==(0x4d433846,generation,7)
        assert 0<(flags>>8)<=4096
        for _ in range(flags>>8):
            name,data,used,n,raw=struct.unpack('<64s8192s3I',f.read(8268))
            if not used:continue
            key=name.partition(b'\0')[0].decode('ascii')
            assert key and key not in records and n<=8192 and raw<=1
            records[key]=data[:n]
    return records


def test(root,old,new):
    def run(exe,script):
        p=subprocess.run([exe],input=script,cwd=root,text=True,capture_output=True,
                         env=dict(os.environ,LOCALAPPDATA=str(root/'profile'),MC8_TEST_IMPORT='Y'),
                         timeout=120)
        assert p.returncode==0,(p.returncode,p.stdout[-1000:],p.stderr[-500:])
        return p.stdout+p.stderr
    src=root/'profile'/'MC8-R16-Solo'/'MC8_HEX_Data.img'
    dest=root/'profile'/'MC8-R17-Solo'/'MC8_HEX_Data.img'
    s=':g n\nlog16.txt\n:t Original R16 document\n:k8\n'
    s+=click(520,460)+click(760,612)+click(440,654)+click(285,654)
    s+=click(900,212)+click(700,311)+':g s\n'
    out=run(old,s)
    assert 'SAVED TO MC8 DISK' in out and src.exists() and not dest.exists(),out
    before=digest(src)
    rec=records(src,1)
    assert rec['log16.txt']==b'Original R16 document'
    saved=rec['m11/run1.bin']
    assert len(saved)==1072 and saved[:8]==b'M11\x01\x18\x0b\x17\x0a',saved[:16]
    tick,*words=struct.unpack_from('<I264i',saved,8)
    assert tick>16 and words[-1]!=0
    print(f'PASS R16 created text and nonzero M11 Run 1 at tick {tick}, node 23, channel 10')
    # Prev wraps page 1 to page 5, the R16 import tab. Restore and confirm,
    # then return to page 1 and save the expanded live state separately.
    s=':k8\n'+click(900,212)+click(575,207)+click(900,311)+click(800,311)
    s+=click(900,212)+click(690,207)+click(700,296)+click(907,207)
    s+=':g i\n'+click(510,649)+'What is the M12 status?\n'
    s+=':g k\nlog16.txt\n:t R17 edit. \n:g s\n'
    out=run(new,s)
    assert 'MC8-R16-Solo' in out and f'M12 is at tick {tick}.' in out and 'SAVED TO MC8 DISK' in out,out
    assert digest(src)==before and digest(dest)!=before
    rec2=records(dest,2)
    assert rec2['m11/run1.bin']==saved
    assert b'Original R16 document' in rec2['log16.txt'] and b'R17 edit.' in rec2['log16.txt']
    converted=rec2['m12/run1.bin']
    assert len(converted)==4112 and converted[:8]==b'M12\x01\x40\x10\x1d\x0a',converted[:16]
    expected=[0]*1024
    for i,value in enumerate(words):
        n,k=divmod(i,11)
        expected[((n//6)*8+n%6)*16+k]=value
    assert struct.unpack_from('<I1024i',converted,8)==(tick,*expected)
    print(f'PASS R17 consent import, F8 restore, VXi9 tick {tick}, every migrated register, zero extensions and separate M12 slot')
    s=':k8\n'+click(900,212)+click(900,296)+click(800,296)
    s+=':g i\n'+click(510,649)+'What is the M12 status?\n!cat log16.txt\n'
    out=run(new,s)
    assert f'M12 is at tick {tick}.' in out and 'R17 edit.' in out and 'Original R16 document' in out,out
    out=run(old,'!cat log16.txt\n')
    assert 'Original R16 document' in out and 'R17 edit.' not in out and digest(src)==before,out
    print('PASS both Solo releases cold restarted. R16 disk SHA-256 unchanged, R17 edits and M12 run persisted separately.')


if __name__=='__main__':
    if len(sys.argv)!=3 or not __debug__:raise SystemExit('python3 -B test/migrate17.py R16-host R17-host')
    with TemporaryDirectory(prefix='SoloMigration-') as d:
        test(Path(d),Path(sys.argv[1]).resolve(),Path(sys.argv[2]).resolve())
