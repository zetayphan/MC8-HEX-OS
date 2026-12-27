"""Inspect the final Windows image without executing it or loading any DLLs."""
import hashlib, subprocess as sp, struct, re, sys
from pathlib import Path
base = Path(__file__).resolve().parent.parent
app = base / 'out' / 'MC8_R17_Plus_Solo.exe'
b = app.read_bytes()
def r(off, fmt='I'):
    fields=struct.unpack_from('<'+fmt,b,off)
    return fields if len(fields)>1 else fields[0]
hdr=r(60)
opt=hdr+24
assert r(hdr,'4sH')==(b'PE\0\0',0x8664) and r(opt,'H')==0x20b
assert r(opt+68,'H')==2 and r(opt+70,'H')&0x160==0x160
assert r(opt+72,'Q')==32*1024*1024
vbase=r(opt+24,'Q')
sections={}
for i in range(r(hdr+6,'H')):
    pos=opt+240+i*40
    name,size,addr,span,raw=r(pos,'8sIIII')
    assert raw%512==0 and addr%4096==0
    assert raw+span<=len(b) and addr+size<=r(opt+56)
    assert r(pos+36)&0xa0000000!=0xa0000000
    sections[name.rstrip(b'\0')]=(addr,size,raw,span)
def raw(rva):
    matching=[a for a in sections.values() if a[0]<=rva<a[0]+a[1]]
    assert len(matching)==1
    va,sz,ptr,span=matching[0]
    assert rva-va<span
    return ptr+rva-va
def text(rva):return b[raw(rva):].split(b'\0',1)[0].decode('ascii')
def directory(n):return r(opt+112+n*8,'II')
assert max(a+b for _,_,a,b in sections.values())==len(b)
assert b'level="asInvoker"' in b
assert b'MC8.R17Plus.Solo' in b and b'version="17.19.0.0"' in b
assert b'MC-8 HEX OS R17 PLUS / SOLO X86-64 / DIRECT BOOT' in b
assert 'MC8-R17-Plus'.encode('utf-16-le') in b
assert b'BOOT: SOLO DIRECT / R8' not in b and b'R8 / SOLO X86' not in b
assert sections[b'.bss'][1] > 350*1024*1024
check=0
for j in range(0,len(b),2):
    if opt+64<=j<opt+68:continue
    check+=r(j,'H')
    check=(check&0xffff)+(check>>16)
assert check+len(b)==r(opt+64)
rel,sz=directory(5)
fix=set()
pos=raw(rel)
last=pos+sz
while pos<last:
    page,n=r(pos,'II')
    assert n>=12 and n%4==0 and page%4096==0 and pos+n<=last
    for k in range(pos+8,pos+n,2):
        x=r(k,'H')
        if not x:continue
        assert x>>12==10
        loc=page+(x&4095)
        assert loc not in fix
        addr=r(raw(loc),'Q')-vbase
        assert 0<=addr<r(opt+56)
        fix.add(loc)
    pos+=n
assert len(fix)>100 and pos==last
iat,size=directory(12)
desc,length=directory(1)
libs=set()
calls=set()
by_dll={}
for i in range(0,length-20,20):
    a,_,_,name,slot=r(raw(desc)+i,'5I')
    lib=text(name)
    libs.add(lib)
    by_dll[lib]=set()
    while r(raw(a),'Q'):
        assert iat<=slot<iat+size and r(raw(a),'Q')==r(raw(slot),'Q')
        name=text(r(raw(a),'Q')+2)
        assert name not in calls
        calls.add(name)
        by_dll[lib].add(name)
        a+=8;slot+=8
assert libs=={'kernel32.dll','shell32.dll','user32.dll','gdi32.dll','bcrypt.dll','ws2_32.dll','iphlpapi.dll','winmm.dll','comdlg32.dll','winhttp.dll','crypt32.dll','d2d1.dll'}
assert by_dll['winhttp.dll']==set('WinHttpOpen WinHttpConnect WinHttpOpenRequest WinHttpSetTimeouts WinHttpSetOption WinHttpSendRequest WinHttpReceiveResponse WinHttpQueryHeaders WinHttpReadData WinHttpCloseHandle'.split())
assert {'GetThreadTimes','QueueUserWorkItem','GetTickCount'}<=by_dll['kernel32.dll']
assert by_dll['comdlg32.dll']=={'GetOpenFileNameW','GetSaveFileNameW','CommDlgExtendedError'}
assert by_dll['winmm.dll']==set('waveOutOpen waveOutPrepareHeader waveOutWrite waveOutReset waveOutUnprepareHeader waveOutClose waveInOpen waveInPrepareHeader waveInAddBuffer waveInStart waveInReset waveInUnprepareHeader waveInClose'.split())
assert by_dll['iphlpapi.dll']=={'GetNetworkParams'}
assert by_dll['ws2_32.dll']==set('WSAStartup WSACleanup WSAGetLastError WSASocketW WSAConnect WSARecv WSASend WSAPoll ioctlsocket closesocket'.split())
assert by_dll['crypt32.dll']=={'CryptProtectData','CryptUnprotectData'}
assert by_dll['d2d1.dll']=={'D2D1CreateFactory'}
assert {'BCryptGenRandom','BCryptHash'}<=by_dll['bcrypt.dll']
assert b.count((base/'transport/roots.derlist').read_bytes())==1
assert {'GetSystemTime','VirtualQuery','VirtualProtect','CreateThread','StretchDIBits'}<=calls
assert not calls.intersection(['LoadLibraryA','LoadLibraryW','GetProcAddress','ShellExecuteW'])
# bind.py retains the original relative offsets through the start of .data.
# Decode actual instructions, skipping embedded ELF metadata and constant
# tables between the libraries' executable sections. Check all MC-8 code.
start,n,ptr,_=sections[b'.text']
cursor=ptr
extents=[]
pinned=[(folder,line.split()) for folder in (base/'transport',base/'guest/mp314')
        for line in (folder/'PINNED').read_text().splitlines()]
for folder,(sha,name) in pinned:
    lib=(folder/name).read_bytes()
    assert hashlib.sha256(lib).hexdigest()==sha
    off=b.index(lib[:64],cursor,ptr+n)
    assert (off-ptr)%4096==0
    extents.append((cursor,off))
    shoff=struct.unpack_from('<Q',lib,40)[0]
    stride,count,tidx=struct.unpack_from('<HHH',lib,58)
    names=struct.unpack_from('<Q',lib,shoff+stride*tidx+24)[0]
    end=None
    for i in range(count):
        tag,_,flags,addr,rawaddr,size=struct.unpack_from('<IIQQQQ',lib,shoff+i*stride)
        if flags&4 and size:
            assert addr==rawaddr
            extents.append((off+addr,off+addr+size))
        if lib[names+tag:names+tag+6]==b'.data\0':end=off+addr
    assert end and extents[-1][1]<=end<=ptr+n
    cursor=end
extents.append((cursor,ptr+n))
ops=set()
for lo,hi in extents:
    if lo>=hi:continue
    items=sp.check_output(['objdump','-d','--no-show-raw-insn','-j','.text',
        '--start-address='+hex(vbase+start+lo-ptr),'--stop-address='+hex(vbase+start+hi-ptr),app],text=True)
    ops.update(re.findall(r'^\s*[a-f0-9]+:\s+(\w+)',items,re.M))
assert not ops.intersection('cli sti hlt out in outw inw lidt lgdt swapgs iretq ltr rdmsr wrmsr'.split())
assert b.count((base/'guest/weights.bin').read_bytes())==1
print('PASS release Windows x64 GUI, ASLR, NX, checksum, no overlay, 32 MiB stack, manifest and VXi11 checkpoint')
print('PASS',len(fix),'relocations,',len(calls),'Windows imports across twelve DLLs, no privileged board I/O instructions detected')
print('SHA-256',hashlib.sha256(b).hexdigest())
