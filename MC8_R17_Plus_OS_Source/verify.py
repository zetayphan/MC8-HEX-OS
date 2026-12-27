"""Verify ISO9660 and El Torito structures, EDD layout, ELF loads and AI checkpoint."""
from pathlib import Path
import hashlib
import struct
import subprocess
from weights import pack
from firmware.check import check_esp
if not __debug__:
    raise SystemExit("Run without -O to enable verification")

root = Path(__file__).resolve().parent
base = root / 'build'
b = (base / 'MC8_HEX_OS.iso').read_bytes()
k = (base / 'offline.bin').read_bytes()
boot = (base / 'boot.bin').read_bytes()
elf = (base / 'kernel.elf').read_bytes()
B = 2048
n = (len(k)+B-1)//B
esp=(base/"efi.img").read_bytes()
assert len(esp)%B==0 and len(b)==(25+n)*B+len(esp)
assert 0 < n <= 2048 and 0 < len(boot) <= B
for lba, typ in ((16, 1), (17, 0), (18, 255)):
    assert b[lba*B:lba*B+7] == bytes([typ])+b'CD001\x01'
assert struct.unpack_from('<I', b, 16*B+80)[0] == len(b)//B
assert struct.unpack_from('<I', b, 17*B+71)[0] == 23
c = b[23*B:24*B]
assert sum(struct.unpack('<16H', c[:32])) % 65536 == 0 and c[30:34] == b'\x55\xaa\x88\0'
assert struct.unpack_from('<HHHI', c, 34) == (0x800, 0, 4, 24)
assert b[24*B:24*B+len(boot)] == boot and b[25*B:25*B+len(k)] == k
assert boot[:6] == b'\xfa\xea\x06\x00\x00\x08'
assert struct.pack('<BBHHHQ',16,0,1,0,0x880,25) in boot
first = ((n-1)//256)*256
last = n - first
chunks = [256,last] if first else [last]
for count in chunks:
    assert boot.count(b'\xb9'+struct.pack('<H', count)+b'\xc7\x06') == chunks.count(count)
if first:
    # One protected-mode loop copies as many 512 KiB blocks as needed.
    assert struct.pack('<I',0x200000+first*B)+b'\x0f\x82' in boot
    assert b'\x66\xb9'+struct.pack('<I', 256*512)+b'\x67\x66\xf3\xa5' in boot
assert b'\xbf'+struct.pack('<I',0x200000+first*B)+b'\xb9'+struct.pack('<I',last*512)+b'\xf3\xa5' in boot
assert 0x8800 + max(chunks)*B <= 0x90000
assert 0x200000 + n*B <= 0x600000
assert not any(b[25*B+len(k):(25+n)*B])  # Last CD sector is zero-padded.
assert c[64:68]==bytes([0x91,0xef,1,0]) and c[96]==0x88
assert struct.unpack_from('<HI',c,102)==(len(esp)//512,25+n)
assert b[(25+n)*B:]==esp
efi=(base/'BOOTX64.EFI').read_bytes()
spc=check_esp(esp,efi,k)
assert elf[:6] == b'\x7fELF\x02\x01' and struct.unpack_from('<H',elf,18)[0]==62
entry,ph=struct.unpack_from('<QQ',elf,24)
assert entry==0x200000 and struct.unpack_from('<HH',elf,54)==(56,5)
for i,perm in enumerate([5,4,6,6,6]):
    kind,flags,off,va,pa,fsize,msize,align=struct.unpack_from('<II6Q',elf,ph+i*56)
    assert kind==1 and va==pa and flags==perm and align==4096
    if i==4:
        assert not fsize and 0x60000000<=va<va+msize<=0x80000000
    elif i==3:assert va==0x800000 and not fsize and va+msize<=0x18000000
    else:
        assert va>=entry and va+msize<=0x600000 and fsize==msize
        assert k[va-entry:va-entry+msize]==elf[off:off+fsize]
assert not subprocess.check_output(['nm','-u',str(base/'kernel.elf')]).strip()
symbols = {t[2]: int(t[0],16) for row in subprocess.check_output(
    ['nm', str(base/'kernel.elf')],text=True).splitlines() if len(t:=row.split()) == 3}
assert symbols['efi_entry64']==0x200100 and symbols['__bss_start']==0x800000
assert symbols['__ro_end']<=0x600000 and symbols['__bss_end']<=0x18000000
assert b'\xbf\x00\x00\x60\x00' in k[:256] and b'\xb8\x00\x00\x60\x00\x0f\x22\xd8' in k[:256]
assert b'\x48\xc7\xc4\x00\x00\x80\x00' in k[256:340]
assert b'\x0f\x22\xe0' in k[:256] and b'\x0f\x30' in k[:256]
print('PASS dual BIOS and UEFI boot catalog, FAT12 chain, relocated PE32+ payload and x86-64 ELF sections')
weights = pack(root/'reference/ai/weights.json')
assert len(weights) == 253440
p = symbols['vxi_weights']-entry
assert p >= 0 and k[p:p+len(weights)] == weights and entry+p+len(weights) <= symbols['__ro_end']
print(f'PASS ISO, El Torito, EDD and ELF checks. {len(k)} bytes, {n} CD sectors.')
print('PASS Trained checkpoint and read-only mapping boundaries. No unresolved symbols.')
print('ISO SHA256', hashlib.sha256(b).hexdigest())
