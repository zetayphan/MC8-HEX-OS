from pathlib import Path
import os,sys,subprocess as sp,tempfile
base=Path(__file__).resolve().parent.parent
sys.path.insert(0,str(base))
from build import CFLAGS
def run(*args):
    sp.run(args,cwd=base,check=True)
def compile_host(to,roots=None):
    with tempfile.TemporaryDirectory() as d:
        objs=sorted(Path('obj').glob('*.o'))
        assert (Path('obj')/'cpu.o') in objs
        d=Path(d)
        if roots is not None:
            run(sys.executable,'-B','transport/bind.py',d,Path(roots).resolve())
            objs=[d/'mt.o' if o.name=='mt.o' else o for o in objs]
        run('gcc',*CFLAGS,'-DSOLO_HOST_TEST','-c','main.c','-o',d/'main.o')
        run('ld','-r','-z','noexecstack',d/'main.o',*objs,'-o',d/'full.o')
        syms=[v for s in ['putc','memcpy','memset'] for v in ('--redefine-sym',s+'=mc8_'+s)]
        run('objcopy',*syms,d/'full.o',d/'guest.o')
        run('gcc','-std=gnu11','-O2','-fPIE','-pie','-Wl,--gc-sections',
            '-Wl,--defsym=__text_start=__executable_start,--defsym=__ro_start=etext,--defsym=__ro_end=edata',
            'test/os.c','test/input.c','test/nic13_winshim.c','test/audio14_winshim.c','test/provider17shim.c',d/'guest.o','-lcrypto','-o',to)
if __name__=='__main__':compile_host(Path(sys.argv[1]).absolute(),sys.argv[2] if len(sys.argv)>2 else None)
