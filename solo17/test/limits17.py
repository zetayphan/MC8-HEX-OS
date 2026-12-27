"""File dialog size boundaries, name sanitization and existing output protection."""
from files17_flow import click
from host import compile_host
import os, subprocess, sys
from pathlib import Path
from tempfile import TemporaryDirectory

def run(root,exe):
    if exe is None:
        exe=root/'vm'
        compile_host(exe)
    payload=bytes(range(256))*32000
    samples=[b'',b'plain text',b'\xc3\x89tude\n',payload,payload+b'X',b'test']
    for i,data in enumerate(samples):
        source=root/f'My File {i}.bin'
        target=root/'out.bin'
        source.write_bytes(data)
        if i==5:target.write_bytes(b'keep')
        env=dict(os.environ,LOCALAPPDATA=str(root/f'p{i}'),
                 MC8_OPEN17=str(source),MC8_SAVE17=str(target))
        result=subprocess.run([exe],input=':k2\n'+click(790,208)+click(896,208)+'!ls\n',
                              text=True,env=env,cwd=root,check=True,timeout=100,capture_output=True)
        assert data==source.read_bytes()
        if i==4:
            assert not target.exists() and 'imports/' not in result.stdout,result.stdout[-300:]
        else:
            assert f'imports/my_file_{i}.bin' in result.stdout, result.stdout[-350:]
            assert target.read_bytes()==(data if i!=5 else b'keep')
            target.unlink()
        print('PASS transfer test',i,'bytes',len(data))
if __name__=='__main__':
    with TemporaryDirectory() as d:run(Path(d),Path(sys.argv[1]).resolve() if len(sys.argv)>1 else None)
