"""Drive Home with PS/2 events and inspect a disposable X8 disk and cold boot."""
from pathlib import Path
from tempfile import TemporaryDirectory
import os
import subprocess
import sys
from host import compile_host
from accept import read_first_slot


def drag(x, y, u, v):
    return f':m {x} {y} 1\n:m {u} {v} 1\n:m {u} {v} 0\n'


def click(x, y):
    return f':m {x} {y} 1\n:m {x} {y} 0\n'


def test(root, host):
    if host is None:
        host = root / 'host'
        compile_host(host)

    def run(keys):
        subprocess.run([host], cwd=root, input=keys, text=True, check=True,
                       env=dict(os.environ, LOCALAPPDATA=str(root)), timeout=90)

    # Change the first desktop, then use an independent accent on desk 2.
    actions = click(589,149) + drag(830,545,830,520)
    actions += drag(721,402,721,620) + drag(678,530,631,530)
    actions += drag(95,440,240,440) + click(201,360)
    actions += click(679,149) + click(162,360)
    run(actions + ':g s\n')
    blob = read_first_slot(root/'MC8-R17-Plus'/'MC8_HEX_Data.img')
    dock = blob('sys17/dock.bin')
    assert dock[:5] == b'DOCK\x11' and dock[8:10] == bytes([1,0]), dock
    layout = blob('sys18/widgets19.bin')
    assert layout[:10] == b'HXW\x13' + bytes([1,4,0,1,0,0]), layout
    assert layout[10:] == bytes([50,0,0,35,0,0,0,0,0]), layout
    run(':f1\n' + click(201,360) + ':f2\n')

    def check(frame, color, points):
        data = (root/f'screen{frame}.bgra').read_bytes()
        for x,y in points:
            pos = (1024*y+x)*4
            assert data[pos:pos+3] == color.to_bytes(3,'little'), (frame,x,y)

    # Accent on the primary button and two independent handles. Status grip
    # below the seam confirms card order and dimensions after a cold start.
    check(1,0xc5adff,[(58,210),(637,511),(808,521),(660,537)])
    check(2,0xffa9af,[(58,210),(677,511),(829,545),(700,401)])
    print('PASS Home accents, drag, resizing, per-desktop layouts, dock compatibility and cold start')


if __name__ == '__main__':
    with TemporaryDirectory() as root:
        test(Path(root),Path(sys.argv[1]).resolve() if len(sys.argv)>1 else None)
