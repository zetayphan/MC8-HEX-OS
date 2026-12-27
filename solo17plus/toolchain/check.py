#!/usr/bin/env python3
"""Run small ABI checks and inspect a deterministic test build. Linux x86-64 only."""
import struct, subprocess, tempfile
from pathlib import Path
import build
from xml.etree import ElementTree

EXAMPLE = r"""
#include <stddef.h>
#include <stdint.h>
#include "declarations.inc"
static const wchar_t *const labels[]={L"MC-8",L"HEX"};
static wchar_t hello[1000];
static int id=1;
void entry(void){
    volatile unsigned char stack_check[9001];
    stack_check[8500]=7;
    hello[0]=L'O';hello[1]=L'K';hello[2]=0;
    if (MessageBoxW(NULL,hello,labels[id],0)) id=0;
    if (ExtraCheck(1,2,3,4,5,6,stack_check[8500])!=28) id=2;
    ExitProcess(id);
}
"""
DECL = r"""
// dll: application-test.dll ExtraCheck
extern int MessageBoxW(void*,const wchar_t*,const wchar_t*,unsigned);
extern int ExtraCheck(unsigned,unsigned,unsigned,unsigned,unsigned,unsigned,unsigned);
extern void ExitProcess(unsigned);
"""

# Verify Microsoft x64 call semantics with Linux compiler ABI adapters.
HOST = r"""
#include <stdint.h>
#include <stdlib.h>
#define WIN __attribute__((ms_abi))
WIN void entry(void);
WIN int MessageBoxW(void *parent,const uint16_t *message,const uint16_t *title,unsigned style){
    return !parent && !style && message[0]=='O' && message[1]=='K' && !message[2] &&
        title[0]=='H' && title[1]=='E' && title[2]=='X' && !title[3];
}
WIN int ExtraCheck(unsigned a,unsigned b,unsigned c,unsigned d,unsigned e,unsigned f,unsigned g){
    if(a!=1||b!=2||c!=3||d!=4||e!=5||f!=6||g!=7) abort();
    return a+b+c+d+e+f+g;
}
WIN void ExitProcess(unsigned code){exit(code);}
int main(void){entry();abort();}
"""
def check(path):
    data=path.read_bytes()
    def get(pos,fmt='I'):
        vals=struct.unpack_from('<'+fmt,data,pos)
        return vals[0] if len(vals)==1 else vals
    hdr=get(60)
    assert get(hdr,'4sH')==(b'PE\0\0',0x8664)
    assert get(hdr+24,'H')==0x20b
    assert (get(hdr+24+70,'H')&0x160)==0x160
    assert get(hdr+24+68,'H')==2
    # Independent 16-bit checksum.
    acc=0
    for i in range(0,len(data),2):
        if hdr+24+64<=i<hdr+24+68:continue
        acc+=int.from_bytes(data[i:i+2],'little')
        acc=(acc&65535)+(acc>>16)
    assert get(hdr+24+64)==acc+len(data)
    base=get(hdr+24+24,'Q')
    sections={}
    for i in range(get(hdr+6,'H')):
        h=hdr+24+240+i*40
        name,size,rva,rawlen,offset=get(h,'8s4I')
        assert rva%4096==0 and offset%512==0 and rawlen%512==0
        assert get(h+36)&0xa0000000!=0xa0000000
        assert rva+size<=get(hdr+24+56)
        sections[name.rstrip(b'\0').decode()]=(rva,size,offset)
    def section_of(rva):
        candidates=[name for name,(lo,n,raw) in sections.items() if lo<=rva<lo+n]
        assert len(candidates)==1
        return candidates[0]
    def raw(rva):
        lo,sz,offset=sections[section_of(rva)]
        assert offset
        return offset+rva-lo
    def directory(n):return get(hdr+24+112+8*n,'II')
    def string(rva):return data[raw(rva):].split(b'\0',1)[0].decode('ascii')
    assert section_of(get(hdr+24+16))=='.text'
    # Test PE fixups without executing a PE or changing host memory.
    rva,size=directory(5)
    pos,end=raw(rva),raw(rva)+size
    newbase=0x25710000000
    seen=[]
    while pos<end:
        page,length=get(pos,'II')
        assert page%4096==0 and length>=12 and length%4==0
        for i in range(pos+8,pos+length,2):
            word=get(i,'H')
            if word==0:continue
            assert word>>12==10
            offset=raw(page+(word&4095))
            address=get(offset,'Q')+newbase-base
            assert section_of(address-newbase) in ['.text','.rdata']
            if section_of(address-newbase)=='.rdata':
                s=raw(address-newbase)
                seen.append(data[s:s+10].decode('utf-16le').split('\0')[0])
        pos+=length
    assert pos==end and seen==['MC-8','HEX']
    iat,iat_size=directory(12)
    desc,length=directory(1)
    assert get(raw(desc)+length-20,'20s')==bytes(20)
    thunks={}
    for i in range(0,length-20,20):
        lookup,_,_,lib,slot=get(raw(desc)+i,'5I')
        while get(raw(lookup),'Q')!=0:
            assert iat<=slot<iat+iat_size
            assert get(raw(slot),'Q')==get(raw(lookup),'Q')
            fname=string(get(raw(slot),'Q')+2)
            thunks[fname]=(string(lib),slot)
            lookup+=8
            slot+=8
    assert {k:v[0] for k,v in thunks.items()}==dict(MessageBoxW='user32.dll',ExitProcess='kernel32.dll',ExtraCheck='application-test.dll')
    for _,slot in thunks.values():
        text,n,off=sections['.text']
        hits=[i for i in range(n-5) if data[off+i:off+i+2]==b'\xff\x25' and text+i+6+get(off+i+2,'i')==slot]
        assert len(hits)==1
    root=raw(directory(2)[0])
    def find(path):
        pos=root
        for target in path:
            n=get(pos+14,'H')
            match=[get(pos+16+i*8+4) for i in range(n) if get(pos+16+i*8)==target]
            assert len(match)==1
            pos=root+(match[0]&0x7fffffff)
        addr,n=get(pos,'II')
        return data[raw(addr):raw(addr)+n]
    manifest=find([24,1,1033])
    ElementTree.fromstring(manifest)
    assert b'level="asInvoker"' in manifest
    assert find([14,1,1033])[:6]==bytes.fromhex('000001000400')
    for i in range(1,5):assert find([3,i,1033])[:4]==bytes.fromhex('28000000')

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        d=Path(tmp)
        (d/'app.c').write_text(EXAMPLE)
        (d/'declarations.inc').write_text(DECL)
        (d/'stubs.c').write_text(HOST)
        subprocess.run(['gcc',*build.CFLAGS,'-c',d/'app.c','-o',d/'app.o'],check=True)
        subprocess.run(['gcc','-O2',d/'stubs.c',d/'app.o','-o',d/'host'],check=True)
        subprocess.run([d/'host'],check=True)
        print('PASS Microsoft x64 ABI via Linux GCC call adapters, UTF-16 and seven-argument calls')
        build.emit(d/'app.c',d/'app.exe',b'odd-byte-tail')
        check(d/'app.exe')
        report=subprocess.check_output(['objdump','-p',d/'app.exe'],text=True)
        for line in ['DLL Name: user32.dll','DIR64','NX_COMPAT','DYNAMIC_BASE','HIGH_ENTROPY_VA','Windows GUI']:
            assert line in report
        print('PASS GUI PE, checksum with odd-length data, imports, IAT thunks, resources and relocation simulation')

MULTI_HOST = r"""
#include "api.h"
extern unsigned KernelTask(unsigned);
extern unsigned kernel_index;
void entry(void){
    ExitProcess(KernelTask(kernel_index));
}
"""
MULTI_HEADER = r"""
extern void ExitProcess(unsigned);
// dll: test-draw.dll SurfaceDraw
extern int SurfaceDraw(const unsigned char *,const unsigned char *);
"""
MULTI_C = r"""
#include "api.h"
#include <stdint.h>
#define HALF_GIB (512u*1024*1024)
extern unsigned char probe[],__bss_start[],__bss_end[],__ro_start[],__ro_end[],__text_start[];
extern unsigned MissingNeverCalled(void);
unsigned kernel_index=15;
unsigned char pages[HALF_GIB] __attribute__((aligned(4096)));
const unsigned char *const rows[4096]={[0 ... 4095]=pages+HALF_GIB-4};
unsigned KernelTask(unsigned i){
    if(i>=4096)return 9;
    if((uintptr_t)__bss_end-(uintptr_t)__bss_start<HALF_GIB)return 8;
    if((uintptr_t)__text_start >= (uintptr_t)__ro_start)return 7;
    if((uintptr_t)__ro_end<=(uintptr_t)__ro_start)return 6;
    return SurfaceDraw(probe,rows[i]);
}
/* This unreachable import must disappear. */
unsigned Uncalled(void){return MissingNeverCalled();}
"""
MULTI_ASM = r"""
.section .rodata.test,"a",@progbits
.globl probe
probe:
 .byte 0x31,0x32,0x33
.section .note.GNU-stack,"",@progbits
"""

def multi_check(d):
    for name,text in [('host.c',MULTI_HOST),('api.h',MULTI_HEADER),('kernel.c',MULTI_C),
                      ('table.S',MULTI_ASM)]:
        (d/name).write_text(text)
    subprocess.run(['gcc',*build.CFLAGS,'-c',d/'kernel.c','-o',d/'kernel.o'],check=True)
    subprocess.run(['as','--64',d/'table.S','-o',d/'table.o'],check=True)
    out=d/'out/app.exe'
    build.emit(d/'host.c',out,objects=[d/'kernel.o',d/'table.o'])
    data=out.read_bytes()
    assert len(data)<1024*1024 and b'KernelTask\0' not in data
    assert b'MissingNeverCalled' not in data and b'test-draw.dll' in data
    pe=struct.unpack_from('<I',data,60)[0]
    assert struct.unpack_from('<Q',data,pe+24+72)[0]==32*1024*1024
    assert struct.unpack_from('<I',data,pe+24+56)[0]>512*1024*1024
    sections={}
    for i in range(struct.unpack_from('<H',data,pe+6)[0]):
        name,n,rva,length,off=struct.unpack_from('<8s4I',data,pe+24+240+40*i)
        sections[name.rstrip(b'\0')]=(n,rva,length,off)
    assert sections[b'.bss'][0]>=512*1024*1024 and sections[b'.bss'][2:]==(0,0)
    n,_,_,pos=sections[b'.reloc']
    end=pos+n
    n,lo,_,off=sections[b'.rdata']
    count=0
    while pos<end:
        page,sz=struct.unpack_from('<II',data,pos)
        assert sz%4==0 and sz>=12
        for k in range(pos+8,pos+sz,2):
            fix=struct.unpack_from('<H',data,k)[0]
            if not fix:continue
            assert fix>>12==10
            rva=page+(fix&4095)
            if lo<=rva<lo+n:
                ptr=struct.unpack_from('<Q',data,off+rva-lo)[0]-build.IMAGE
                assert sections[b'.bss'][1]<=ptr<sum(sections[b'.bss'][:2])
                count+=1
        pos+=sz
    assert pos==end and count==4096
    print('PASS mixed objects, dead imports, 4096 relocated table entries, 512 MiB BSS, 32 MiB stack')

if __name__=='__main__':
    with tempfile.TemporaryDirectory() as tmp:
        multi_check(Path(tmp))
