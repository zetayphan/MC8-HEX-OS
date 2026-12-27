"""WinMM board fixture. Only the platform boundary is simulated."""
from pathlib import Path
import subprocess as sp, tempfile, sys
base=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(base))
from toolchain.build import CFLAGS
with tempfile.TemporaryDirectory(prefix='mc8-wave14-') as folder:
    td=Path(folder)
    flags=['-fsanitize=address,undefined','-fno-omit-frame-pointer'] if '--sanitize' in sys.argv else []
    # GCC cannot instrument an entire -mabi=ms translation unit. Use SysV
    # for the guest-side test entry points only in this optional mode.
    if flags:
        flags+=['-DMC8_BOARD_SYSV']
        CFLAGS=[flag for flag in CFLAGS if flag!='-mabi=ms']
    sp.run(['gcc',*CFLAGS,*flags,'-Wall','-Wextra','-Werror','-c','audio14_win.c','-o',td/'board.o'],cwd=base,check=True)
    sp.run(['gcc','-std=gnu11','-O2','-DMC8_AUDIO14_UNIT','-Wall','-Wextra','-Werror',*flags,
            'test/audio14_winshim.c',td/'board.o','-o',td/'fixture'],cwd=base,check=True)
    sp.run([td/'fixture'],cwd=td,check=True)
