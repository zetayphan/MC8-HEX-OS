"""R19 Explorer integration checks. Uses a disposable X8 and picker shim.
After build.py run this script directly or pass a prelinked Solo host."""
from pathlib import Path
from tempfile import TemporaryDirectory
from zipfile import ZipFile, ZIP_DEFLATED, ZIP_STORED
import os, subprocess, sys
from host import compile_host
from files17_flow import click, drag

def exercise(root,host):
    if host is None:
        host=root/'host'
        compile_host(host)
    def run(script,source='',target='',profile='main'):
        env=dict(os.environ,LOCALAPPDATA=str(root/profile),MC8_OPEN17=str(source),MC8_SAVE17=str(target))
        p=subprocess.run([host],input=':k2\n'+script+'!ls\n',env=env,capture_output=True,text=True,cwd=root,timeout=115)
        assert p.returncode==0,(p.returncode,p.stdout[-500:],p.stderr[-500:])
        return p.stdout
    take=click(790,208)
    send=click(896,208)
    first,second=click(142,272),click(142,302)
    find,select,zip_it,extract,choose,split=[click(x,240) for x in (124,243,364,487,604,726)]
    home=click(89,208)
    save=':g s\n'
    src={'readme.txt':b'package notes', 'palette.bin':b'x'*8189+b'TargetWord'+bytes(range(256))*170}
    for name,content in src.items():(root/name).write_bytes(content)
    packed=root/'bundle.zip'
    out=run(take+select+first+second+send+zip_it+'copy\n'+save,'|'.join([str(root),*src]),packed)
    assert 'imports/copy.zip' in out and 'imports/palette.bin.006' in out,out[-850:]
    with ZipFile(packed) as f:
        assert f.testzip() is None and set(f.namelist())==set(src),f.namelist()
        assert all(f.read(name)==data for name,data in src.items())
        assert f.getinfo('palette.bin').compress_type==ZIP_DEFLATED
        assert f.getinfo('readme.txt').compress_type==ZIP_STORED
    print('PASS Windows multi-file picker, Select, guest ZIP creation and Windows export with verified Store and DEFLATE contents')
    path=root/'found.bin'
    out=run(find+'targetword\n'+first+send,'',path)
    assert path.read_bytes()==src['palette.bin']
    print('PASS content search across an 8 KiB boundary after cold restart')
    # Open the archive in imports/ and extract into a new child folder.
    out=run(take+extract+'unpacked\n'+save,packed)
    assert 'imports/unpacked/readme.txt' in out and 'imports/unpacked/palette.bin.006' in out,out[-800:]
    # Exercise dual panes by copying the extracted folder to guest root.
    out=run(find+'readme.txt\n'+first+choose+click(515,395)+click(464,440)+click(715,515)+save)
    assert 'sys18/open-txt' in out,out[-650:]
    print('PASS R19 ZIP extraction, file type preference via Open with and Save disk')
    temp=root/'outside.zip'
    with ZipFile(temp,'w',ZIP_DEFLATED) as z:
        z.writestr('Tests/',b'')
        z.writestr('Tests/First File.txt',b'hello again'*5000)
    out=run(take+extract+'project\n'+split+drag(155,272,690,315)+save,temp,profile='other')
    assert 'imports/project/tests/first_file.txt' in out and '\nproject/tests/first_file.txt' in out,out[-800:]
    print('PASS Python ZIP import, directory and name normalization, split pane drag-to-copy')
    for i,name in enumerate(['../escape.txt','/absolute.txt','Dir/../../outside.txt','item.001']):
        with ZipFile(temp,'w',ZIP_DEFLATED) as z:
            z.writestr('good.txt',b'never partially extracted')
            z.writestr(name,b'malformed path')
        out=run(take+extract+'refused\n:e\n',temp,profile=f'bad{i}')
        assert 'imports/outside.zip' in out and 'refused/' not in out and 'escape.txt' not in out,out
    print('PASS invalid archive names and traversal rejected without partial writes')
if __name__=='__main__':
    with TemporaryDirectory() as folder:exercise(Path(folder),Path(sys.argv[1]).absolute() if len(sys.argv)>1 else None)
