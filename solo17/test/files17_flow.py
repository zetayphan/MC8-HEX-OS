"""Run after build.py. Exercise F2 mouse actions on a disposable X7 image."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import subprocess

from host import compile_host


def click(x, y):
    return f':m {x} {y} 1\n:m {x} {y} 0\n'


def drag(x, y, tx, ty):
    return f':m {x} {y} 1\n:m {tx} {ty} 1\n:m {tx} {ty} 0\n'


def exercise(root):
    host = root/'solo'
    compile_host(host)
    source, target = root/'raw-files.bin', root/'export.bin'
    data = bytes(range(256))*250
    source.write_bytes(data)
    env = dict(os.environ, LOCALAPPDATA=str(root/'profile'),
               MC8_OPEN17=str(source), MC8_SAVE17=str(target))

    def run(script):
        out = subprocess.run([host], input=':k2\n'+script+'!ls\n', cwd=root,
                             env=env, text=True, capture_output=True,
                             timeout=110, check=True)
        return out.stdout

    first = click(140, 272)
    open_first = first+click(130, 610)
    save = ':g s\n'
    filename = 'reports/imports/raw-files.bin'
    # Move the complete imports tree under reports. Delete only its child.
    out = run(click(790, 208)+click(100, 208)+click(896, 610)+'reports\n'
              +drag(140, 272, 140, 302)+open_first+drag(140, 272, 222, 208)+'\n'+save)
    assert 'trash/'+filename+'.007' in out and 'SAVED TO MC8 DISK' in out, out
    # Restore the missing child, without replacing the existing parent.
    out = run(click(222, 208)+open_first+first+click(510, 610)+save)
    assert filename+'.007' in out and 'trash/'+filename not in out, out
    assert 'SAVED TO MC8 DISK' in out, out
    run(open_first+open_first+first+click(895, 208))
    assert target.read_bytes() == data == source.read_bytes()
    print('PASS F2 import, folder drag, Bin, restore and byte-identical 64,000-byte export across two cold restarts')


if __name__ == '__main__':
    with TemporaryDirectory() as directory:
        exercise(Path(directory))
