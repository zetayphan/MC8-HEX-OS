#!/usr/bin/env python3
"""Rebuild Solo as an x64 Windows GUI program. No downloads or emulator."""
from pathlib import Path
import sys,os,subprocess as sp, hashlib, concurrent.futures,struct
sys.dont_write_bytecode=True
from toolchain.build import emit, CFLAGS
os.chdir(Path(__file__).resolve().parent)
P=Path
P('obj').mkdir(exist_ok=True)
P('out').mkdir(exist_ok=True)
group={'lattice','lite','nexus','omni'}
P('obj/apps').mkdir(exist_ok=True)
def target_for(file):
    return P('obj/apps' if file.stem in group else 'obj')/(file.stem+'.o')
def compile_unit(file):
    out=target_for(file)
    if file.suffix=='.c':cmd=['gcc',*CFLAGS,'-Iguest','-c',file,'-o',out]
    else:cmd=['as','--64',file,'-o',out]
    sp.run(cmd,check=True)
    return out
def objects():
    files=[*sorted(P('guest').glob('*.c')),P("cpu.c"),P("nic13.c"),P("audio14_win.c"),P("probes.S"),P("weights.S")]
    if '--reuse' not in sys.argv:
        with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
            binding=pool.submit(sp.run,[sys.executable,'-B','transport/bind.py','obj'],check=True)
            mp3=pool.submit(sp.run,[sys.executable,'-B','guest/mp314/bind.py','obj'],check=True)
            list(pool.map(compile_unit,files))
            mp3.result()
            binding.result()
        # The transport library uses the SysV ABI internally. Its functions
        # exported to the MC-8 board declare the Win64 calling convention.
        sp.run(['gcc','-m64','-mabi=sysv','-ffreestanding','-fpie','-fno-builtin',
                '-ffunction-sections','-fdata-sections','-fno-stack-protector',
                '-mno-red-zone','-fno-asynchronous-unwind-tables','-Os','-DMC8_SOLO13',
                '-Iguest','-c','transport/port.c','-o','obj/mt_port.o'],check=True)
    apps=[target_for(f) for f in files if f.stem in group]
    sp.run(['ld','-r','-T','guest/maps.ld','-z','noexecstack',*apps,'-o','obj/workspaces.o'],check=True)
    return [target_for(f) for f in files if f.stem not in group]+[P('obj/workspaces.o'),P('obj/mt_port.o'),P('obj/mt.o'),P('obj/mpbind14.o')]
def verify(exe):
    b=exe.read_bytes()
    h=struct.unpack_from('<I',b,60)[0]
    assert b[:2]==b'MZ' and b[h:h+6]==b'PE\0\0\x64\x86' and struct.unpack_from('<H',b,h+24)[0]==523
    assert struct.unpack_from('<H',b,h+24+68)[0]==2
    assert b'asInvoker' in b and P('guest/weights.bin').read_bytes() in b
    report=sp.check_output(['objdump','-p',exe],text=True)
    dlls={line.strip().split()[-1].lower() for line in report.splitlines() if 'DLL Name:' in line}
    assert dlls=={'kernel32.dll','shell32.dll','user32.dll','gdi32.dll','bcrypt.dll','ws2_32.dll','iphlpapi.dll','winmm.dll','comdlg32.dll','winhttp.dll','crypt32.dll','d2d1.dll'},dlls
    assert P('transport/roots.derlist').read_bytes() in b
    print("Imports",sorted(dlls))
    for item in (b'qemu-system',b'whvcreatepartition',b'loadlibrary',b'shellexecute'):
        assert item not in b.lower(),item
    assert all(s in report for s in ['DYNAMIC_BASE','NX_COMPAT','HIGH_ENTROPY_VA','Windows GUI'])
    print('SHA256',hashlib.sha256(b).hexdigest())
if __name__=='__main__':
    parts=objects()
    if '--objects-only' not in sys.argv:
        target=P('out/MC8_R17_Plus_Solo.exe')
        emit(P('main.c'),target,objects=parts)
        verify(target)
