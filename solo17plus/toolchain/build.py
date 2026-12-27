#!/usr/bin/env python3
"""Link freestanding Microsoft-ABI x86-64 C and assembly into a Win32 GUI PE.

    python3 -B toolchain/build.py main.c out/MC8_R17_Plus_Solo.exe --objects obj/*.o
    python3 build.py --checksum app.exe

The host source defines void entry(void) and declares ordinary external Win32
functions. Add // dll: example.dll ExportA ExportB in the host or its includes
to override import lookup. Compile the other units using CFLAGS below. Use a
32-bit int for Win32 LONG. GCC targets Linux and long is 64 bits. No CRT
startup, TLS, C++ exceptions, or SEH. The Windows loader clears the BSS.
"""
from __future__ import annotations
import argparse, collections, math, os, pathlib, re, struct, subprocess, tempfile
from array import array

Path = pathlib.Path
pack, unpack, unpack_from, pack_into = struct.pack, struct.unpack, struct.unpack_from, struct.pack_into
IMAGE = 0x140000000
PAGE = 4096
FILE_ALIGN = 512
FLAGS = {'.text': 0x60000020, '.rdata': 0x40000040, '.data': 0xC0000040,
         '.bss': 0xC0000080, '.idata': 0xC0000040, '.rsrc': 0x40000040,
         '.reloc': 0x42000040, '.got': 0x40000040, '.pdata': 0x40000040, '.xdata': 0x40000040}
CFLAGS = """-m64 -DMC8_R11 -DMC8_NET13 -DMC8_SOLO13 -DMC8_AUDIO14 -mabi=ms -maccumulate-outgoing-args -mno-red-zone -march=x86-64
    -fshort-wchar -ffreestanding -fno-stack-protector -fstack-clash-protection
    -fno-stack-check -fno-builtin -fno-asynchronous-unwind-tables -fno-unwind-tables
    -fpie -ffunction-sections -fdata-sections -fno-strict-aliasing -nostdlib
    -Os -std=gnu11 -Werror=implicit-function-declaration -fcf-protection=none""".split()

LINK = """ENTRY(entry)
SECTIONS {
  . = 0x140001000;
  .text : { PROVIDE(__text_start = .); *(.text .text.*) }
  .rdata ALIGN(4096) : {
    PROVIDE(__ro_start = .);
    *(.rodata .rodata.* .rdata .rdata.* .data.rel.ro .data.rel.ro.*)
    PROVIDE(__ro_end = ALIGN(4096));
  }
  .data ALIGN(4096) : {
    KEEP(*(.imagebase_anchor)) *(.data .data.*)
  }
  .got ALIGN(4096) : { *(.got .got.* .igot .igot.*) }
  .bss ALIGN(4096) (NOLOAD) : {
    PROVIDE(__bss_start = .); *(.bss .bss.*) *(COMMON) PROVIDE(__bss_end = .);
  }
  .idata ALIGN(4096) : { KEEP(*(.idata)) }
  /DISCARD/ : { *(.note* .comment .eh_frame* .gnu.attributes) }
}
"""
MANIFEST = b'''<?xml version="1.0" encoding="UTF-8" standalone="yes"?>
<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
  <assemblyIdentity type="win32" name="MC8.R17Plus.Solo" version="17.19.0.0" processorArchitecture="amd64"/>
  <description>MC-8 HEX OS R17 Plus</description>
  <trustInfo xmlns="urn:schemas-microsoft-com:asm.v3">
    <security><requestedPrivileges>
      <requestedExecutionLevel level="asInvoker" uiAccess="false"/>
    </requestedPrivileges></security>
  </trustInfo>
  <compatibility xmlns="urn:schemas-microsoft-com:compatibility.v1">
    <application><supportedOS Id="{8e0f7a12-bfb3-4fe8-b9a5-48fd50a15a9a}"/></application>
  </compatibility>
</assembly>'''

def align(n, step=PAGE):
    return (n+step-1) & -step

def dll(name):
    if name in ('WSAStartup','WSACleanup','WSAGetLastError','WSASocketW','WSAConnect','WSARecv',
                'WSASend','WSAPoll','ioctlsocket','closesocket'):return "ws2_32.dll"
    if name=="GetNetworkParams":return "iphlpapi.dll"
    if name.startswith("BCrypt"): return "bcrypt.dll"
    if name.startswith("WinHttp"): return "winhttp.dll"
    if name.startswith("URLDownloadToFile"): return "urlmon.dll"
    if name.startswith("Internet"): return "wininet.dll"
    if name.startswith(("MessageBox","LoadIcon","LoadCursor","SendMessage","PostMessage",
                        "GetMessage","PeekMessage","DispatchMessage","PostQuitMessage",
                        "DefWindowProc","RegisterClass","UnregisterClass","CreateWindow",
                        "SetWindow","GetWindow","DrawText","DrawIcon","SetTimer","KillTimer",
                        "ShowWindow","UpdateWindow","DestroyWindow","GetDlgItem","EndDialog",
                        "TranslateMessage","EnableWindow","SetForegroundWindow","IsWindow",
                        "BeginPaint","EndPaint","GetClientRect","GetDC","ReleaseDC","FillRect",
                        "InvalidateRect","GetSystemMetrics","wsprintf","wvsprintf","LoadImage",
                        "GetSysColor","SetCursor","CopyImage","GetDesktopWindow",
                        "SetProcessDPIAware","GetDpiForWindow","SetFocus","SetDlgItem","SystemParametersInfo",
                        "GetFocus","AdjustWindowRect","GetKeyState","GetAsyncKeyState","SetCapture",
                        "ReleaseCapture","GetCapture","ClipCursor","GetCursorPos","SetCursorPos",
                        "ClientToScreen","ScreenToClient","ShowCursor","MapVirtualKey","GetKeyboardState",
                        "TrackMouseEvent","RedrawWindow","WaitMessage","MsgWaitForMultipleObjects",
                        "GetMenu","CreateMenu","CreatePopupMenu","AppendMenu","SetMenu","DestroyMenu",
                        "SetProcessDpiAwarenessContext","GetDpiForSystem","GetMonitorInfo","MonitorFrom",
                        "OpenClipboard","CloseClipboard","GetClipboard","SetClipboard","EmptyClipboard",
                        "IsClipboardFormatAvailable","GetForegroundWindow","SetActiveWindow","IsIconic",
                        "GetRawInputData","RegisterRawInputDevices","ChangeDisplaySettings","ToUnicode")):
        return "user32.dll"
    if name.startswith(("GetOpenFileName","GetSaveFileName","CommDlgExtendedError")): return "comdlg32.dll"
    if name.startswith(("SetTextColor","SetBkMode","CreateFont","SetBkColor","DeleteObject",
                        "CreateSolidBrush","SelectObject","GetStockObject","CreatePen","RoundRect",
                        "MoveToEx","LineTo","TextOut","Rectangle","Polygon","BitBlt","CreateCompatibleDC",
                        "CreateCompatibleBitmap","DeleteDC","GetDeviceCaps","StretchDIBits","SetDIBits",
                        "GetDIBits","CreateDIBSection","SetStretchBltMode","StretchBlt","PatBlt",
                        "SetBrushOrgEx","GdiFlush","SetViewportOrgEx")): return "gdi32.dll"
    if name.startswith(("timeBeginPeriod","timeEndPeriod","timeGetTime","PlaySound","waveOut","waveIn")): return "winmm.dll"
    if name.startswith("Dwm"): return "dwmapi.dll"
    if name.startswith(("ShellExecute","SHGet","SHFile","SHBrowse","SHCreate","SHOpen",
                        "CommandLineToArgv","DragQuery","Shell_NotifyIcon","ExtractIcon")): return "shell32.dll"
    if name.startswith(("PathCombine","PathRemove","PathAppend","PathIs","PathFind",
                        "StrStr","SHDeleteKey")): return "shlwapi.dll"
    if name.startswith(("RegOpen","RegSet","RegQuery","RegGet","RegClose","RegCreate",
                        "CryptAcquire","CryptRelease","CryptHash","CryptDestroy","CryptCreate",
                        "CryptGetHash","CryptGenRandom")): return "advapi32.dll"
    if name.startswith(("CoCreate","CoInitialize","CoUninitialize","CoTaskMem","CLSID")): return "ole32.dll"
    if name.startswith(("CryptString","CryptBinary","CertOpen","CertFree")): return "crypt32.dll"
    if name in ("WinVerifyTrust",): return "wintrust.dll"
    if name in ("GetFileVersionInfoSizeW","GetFileVersionInfoW","VerQueryValueW"): return "version.dll"
    if name in ("TaskDialog","TaskDialogIndirect","InitCommonControls","InitCommonControlsEx"): return "comctl32.dll"
    if name in """malloc calloc realloc free memcpy memmove memset memcmp strlen wcslen
        strcpy strncpy strcmp strncmp strstr strchr strrchr strcat wcscmp wcsncmp wcsstr
        wcscpy wcsncpy wcscat wcschr wcsrchr _wcsicmp _stricmp _snprintf _snwprintf
        sprintf swprintf atoi _wtoi strtoul wcstoul qsort""".split(): return "msvcrt.dll"
    if not re.fullmatch('[A-Z][a-zA-Z0-9_]*|lstr[A-Za-z]+',name):
        raise ValueError('Unknown import '+name+' (use // dll: filename.dll ExportName)')
    return "kernel32.dll"

def unresolved_live_symbols(partial):
    """GNU ld -r can leave dead undefined names in the symbol table. Only
    consider unresolved references from surviving loadable sections."""
    data=partial.read_bytes()
    if data[:6]!=b'\x7fELF\x02\x01':raise ValueError('ELF64 input required')
    shoff=unpack_from('<Q',data,40)[0]
    size,count=unpack_from('<HH',data,58)
    if not count:count=unpack_from('<Q',data,shoff+32)[0]
    headers=[unpack_from('<IIQQQQIIQQ',data,shoff+i*size) for i in range(count)]
    names=set()
    for h in headers:
        if h[1]!=4 or not headers[h[7]][2]&2:continue
        table=headers[h[6]]
        strings=headers[table[6]]
        for pos in range(h[4],h[4]+h[5],h[9]):
            info=unpack_from('<Q',data,pos+8)[0]
            if not (info&0xffffffff):continue
            symbol=table[4]+table[9]*(info>>32)
            name,_,_,index=unpack_from('<IBBH',data,symbol)
            if index or not name:continue
            start=strings[4]+name
            names.add(data[start:data.index(b'\0',start)].decode('ascii'))
    return names

def resolve(source, objects, tmp):
    # Resolve references between units and discard dead paths before deciding
    # which external symbols require an import. Link the original objects in
    # the final pass, retaining their separate per-function and data sections.
    partial=tmp/'reachable.o'
    subprocess.run(['ld','-m','elf_x86_64','-r','--gc-sections','-u','entry',
                    '-z','noexecstack',*objects,'-o',partial],check=True)
    internal={'_GLOBAL_OFFSET_TABLE_','__text_start','__ro_start','__ro_end',
              '__bss_start','__bss_end'}
    names=sorted(unresolved_live_symbols(partial)-internal)
    custom={}
    # Include directives from .inc files as well, honoring conditional compilation.
    annotated=subprocess.check_output(['gcc',*CFLAGS,'-E','-C','-P',source],encoding='utf-8',errors='replace')
    for line in annotated.splitlines():
        match=re.match(r'^\s*//\s*dll:\s*([A-Za-z0-9_.-]+\.dll)\s+(.+?)\s*$',line,re.I)
        if match:
            for n in match[2].replace(',',' ').split(): custom[n]=match[1].lower()
    groups=collections.defaultdict(list)
    for name in names:
        if not re.fullmatch(r'[a-zA-Z_][a-zA-Z0-9_]*',name): raise ValueError('Unsupported symbol '+name)
        lib=custom[name] if name in custom else dll(name)
        groups[lib].append(name)
    return sorted(groups.items())

def imports(groups,base):
    """Calculate descriptors, lookup tables and a contiguous address table."""
    if not groups:return b'',{},(0,0),(0,0)
    descriptor_size=20*(len(groups)+1)
    tab_size=8*sum(1+len(names) for lib,names in groups)
    lookup=align(descriptor_size,8)
    iat=lookup+tab_size
    table=iat+tab_size
    block=bytearray(table)
    offsets={}
    cursor=0
    for i,(lib,names) in enumerate(groups):
        name_rva=base+len(block)
        block.extend(lib.encode('ascii')+b'\0')
        pack_into('<5I',block,20*i,base+lookup+cursor,0,0,name_rva,base+iat+cursor)
        for name in names:
            if len(block)%2:block.append(0)
            rva=base+len(block)
            block.extend(b'\0\0'+name.encode('ascii')+b'\0')
            pack_into('<Q',block,lookup+cursor,rva)
            pack_into('<Q',block,iat+cursor,rva)
            offsets[name]=iat+cursor
            cursor+=8
        cursor+=8
    return block,offsets,(base,descriptor_size),(base+iat,tab_size)

def stubs(groups):
    block,offsets,_,_=imports(groups,0)
    lines=['.section .imagebase_anchor,"aw",@progbits','.quad entry',
           '.section .idata,"aw",@progbits','.Limports:',f'.zero {max(1,len(block))}', '.text']
    for name,off in offsets.items():
        lines.extend([f'.globl {name}',f'.type {name}, @function',f'{name}:',
                      f'jmp *.Limports+{off}(%rip)',f'.size {name}, .-{name}'])
    lines.append('.section .note.GNU-stack,"",@progbits')
    return '\n'.join(lines)+'\n'

def read_elf(path):
    """Keep the final linker-resolved section contents and absolute DIR64 fixups."""
    data=path.read_bytes()
    if data[:6]!=b'\x7fELF\x02\x01': raise ValueError('An ELF64 linker is required')
    start=unpack_from('<Q',data,24)[0]-IMAGE
    shoff=unpack_from('<Q',data,40)[0]
    size,names_count,idx=unpack_from('<HHH',data,58)
    headers=[unpack_from('<IIQQQQIIQQ',data,shoff+i*size) for i in range(names_count)]
    def content(h):return data[h[4]:h[4]+h[5]]
    strings=content(headers[idx])
    sections=[]
    locations=[]
    for h in headers:
        name=strings[h[0]:].split(b'\0',1)[0].decode('ascii')
        if h[1]==4 and headers[h[7]][2]&2: # RELA pointing into an allocated section
            for address,info,addend in struct.iter_unpack('<QQq',content(h)):
                kind=info&0xffffffff
                if kind==1:locations.append(address-IMAGE)
                # PC-relative code and GOT references stay valid across ASLR.
                elif kind not in (0,2,4,9,41,42):raise ValueError(f'Unsupported relocation {kind} near {address:#x}')
        elif h[2]&2 and h[5]:
            if name not in FLAGS or h[3]%PAGE: raise ValueError(f'Unexpected section {name}')
            raw=b'' if h[1]==8 else content(h)
            sections.append((name,h[3]-IMAGE,h[5],raw))
            if name=='.got':
                # Static GNU ld synthesizes these words without corresponding
                # R_X86_64_64 records. Every nonzero slot is an image pointer.
                if len(raw)%8:raise ValueError('Invalid GOT size')
                for slot in range(0,len(raw),8):
                    if unpack_from('<Q',raw,slot)[0]:locations.append(h[3]-IMAGE+slot)
    if not sections or sections[0][0]!='.text' or not (sections[0][1]<=start<sections[0][1]+sections[0][2]):
        raise ValueError('The source must define void entry(void)')
    cursor=PAGE
    for name,va,n,raw in sections:
        if va!=cursor:raise ValueError(f'Unexpected {name} RVA {va:#x}, expected {cursor:#x}')
        cursor+=align(n)
    if cursor>=0x7fff0000:raise ValueError('Image is too large for the x86-64 small code model')
    # An absolute pointer must refer to the linked image. An absolute value
    # supplied as a constant does not need a base relocation.
    for rva in locations:
        region=next(((va,raw) for name,va,n,raw in sections if va<=rva and rva+8<=va+len(raw)),None)
        if not region:raise ValueError(f'Invalid DIR64 location at {rva:#x}')
        va,raw=region
        address=unpack_from('<Q',raw,rva-va)[0]
        if not IMAGE<=address<=IMAGE+cursor:
            raise ValueError(f'Unexpected absolute address {address:#x} at {rva:#x}')
    return sections,start,locations

def relocations(rvas):
    pages=collections.defaultdict(list)
    for rva in sorted(set(rvas)):
        pages[rva&-PAGE].append(0xa000|(rva&(PAGE-1)))
    block=bytearray()
    for page,fix in sorted(pages.items()):
        if len(fix)%2:fix.append(0)
        block.extend(pack('<II'+'H'*len(fix),page,8+2*len(fix),*fix))
    return block

def icon(n):
    """Small original six-sided badge in the palette of the R19 desktop."""
    signal=['111','101','111','101','111']
    raw=bytearray()
    for y in range(n-1,-1,-1):
        for x in range(n):
            c=[0,0,0,0]
            for j in range(4):
                for i in range(4):
                    u=(x+(i+.5)/4)/n*2-1
                    v=(y+(j+.5)/4)/n*2-1
                    d=max(abs(v),abs(u)*math.sqrt(3)/2+abs(v)*.5)
                    if d>.835:continue
                    rgb=(37,224,197) if d>.72 else (10,25,48)
                    if abs(u)<.27 and abs(v)<.45 and signal[int((v+.45)/.18)][int((u+.27)/.18)]=='1':
                        rgb=(228,248,255)
                    for k in range(3):c[k]+=rgb[k]
                    c[3]+=1
            a=c[3] or 1
            raw.extend([c[2]//a,c[1]//a,c[0]//a,round(255*c[3]/16)])
    stride=align(n,32)//8
    mask=bytearray(stride*n)
    for y in range(n):
        for x in range(n):
            if not raw[(y*n+x)*4+3]:mask[y*stride+x//8]|=128>>(x%8)
    return pack('<IiiHHIIiiII',40,n,n*2,1,32,0,len(raw),0,0,0,0)+raw+mask

def resources(base):
    dims=[16,32,48,64]
    icons={i+1:icon(width) for i,width in enumerate(dims)}
    group=pack('<HHH',0,1,len(icons))+b''.join(
        pack('<BBBBHHIH',w,w,0,0,1,32,len(icons[i]),i) for i,w in enumerate(dims,1))
    tree={3:icons,14:{1:group},24:{1:MANIFEST}}
    buf=bytearray()
    def allocate(n):
        offset=len(buf)
        buf.extend(bytes(align(n,4)))
        return offset
    def walk(items):
        start=allocate(16+len(items)*8)
        pack_into('<H',buf,start+14,len(items))
        for i,(name,node) in enumerate(sorted(items.items())):
            if isinstance(node,dict):target=walk(node)
            else:
                target=allocate(24)
                record=allocate(16)
                block=allocate(len(node))
                pack_into('<HII',buf,target+14,1,1033,record)
                pack_into('<IIII',buf,record,base+block,len(node),0,0)
                buf[block:block+len(node)]=node
            pack_into('<II',buf,start+16+8*i,name,0x80000000|target)
        return start
    walk(tree)
    return buf

def checksum(buf):
    """PE checksum, including any appended media."""
    field=unpack_from('<I',buf,60)[0]+24+64
    pack_into('<I',buf,field,0)
    # Sum in chunks to avoid a runtime-sized array of words.
    n=0
    for offset in range(0,len(buf)&~1,2*1024*1024):
        words=array('H')
        words.frombytes(memoryview(buf)[offset:min(len(buf)&~1,offset+2*1024*1024)])
        if os.sys.byteorder!='little':words.byteswap()
        n+=sum(words)
    if len(buf)&1:n+=buf[-1]
    while n>>16:n=(n&65535)+(n>>16)
    pack_into('<I',buf,field,(n+len(buf))&0xffffffff)
    return buf

def make_exe(sections,entry,locations,groups,overlay):
    directories=[(0,0)]*16
    for i,(name,rva,n,data) in enumerate(sections):
        if name=='.idata' and groups:
            block,_,directories[1],directories[12]=imports(groups,rva)
            assert len(block)==n
            sections[i]=(name,rva,n,block)
    tail=align(sections[-1][1]+sections[-1][2])
    for name,index,func in [('.rsrc',2,resources),('.reloc',5,lambda _:relocations(locations))]:
        block=func(tail)
        assert block
        sections.append((name,tail,len(block),block))
        directories[index]=(tail,len(block))
        tail+=align(len(block))
    head=align(128+24+240+40*len(sections),FILE_ALIGN)
    assert head<=PAGE
    exe=bytearray(head)
    # DOS header and conventional tiny DOS message.
    exe[:28]=pack('<14H',0x5a4d,128,1,0,4,0,65535,0,184,0,0,0,64,0)
    pack_into('<I',exe,60,128)
    stub=bytes.fromhex('0e1fba0e00b409cd21b8014ccd21')+b'This program requires Windows.\r\n$'
    exe[64:64+len(stub)]=stub
    pack_into('<4sHHIIIHH',exe,128,b'PE\0\0',0x8664,len(sections),0,0,0,240,0x22)
    totals=[0,0,0]
    for i,(name,va,n,data) in enumerate(sections):
        length=align(len(data),FILE_ALIGN)
        assert len(exe)%FILE_ALIGN==0
        pack_into('<8sIIIIIIHHI',exe,128+24+240+i*40,name.encode('ascii'),n,va,length,
                  len(exe) if data else 0,0,0,0,0,FLAGS[name])
        totals[0 if name=='.text' else 1 if data else 2]+=length if data else n
        if data:exe.extend(data);exe.extend(bytes(length-len(data)))
    pack_into('<HBBIIIIIQIIHHHHHHIIIIHHQQQQII',exe,128+24,0x20b,1,0,*totals,
              entry,PAGE,IMAGE,PAGE,FILE_ALIGN,6,0,1,0,6,0,0,tail,head,0,2,0x8160,
              32*1024*1024,2*1024*1024,1024*1024,4096,0,16)
    for i,item in enumerate(directories):pack_into('<II',exe,128+24+112+8*i,*item)
    exe.extend(overlay)
    return checksum(exe)

def emit(source,target,overlay=b'',objects=()):
    with tempfile.TemporaryDirectory() as folder:
        tmp=Path(folder)
        obj=tmp/'app.o'
        subprocess.run(['gcc',*CFLAGS,'-c',source,'-o',obj],check=True)
        units=[obj,*objects]
        groups=resolve(source,units,tmp)
        for lib,names in groups:print(lib,*names)
        (tmp/'stubs.S').write_text(stubs(groups))
        (tmp/'link.ld').write_text(LINK)
        subprocess.run(['as','--64','-o',tmp/'stubs.o',tmp/'stubs.S'],check=True)
        subprocess.run(['ld','-m','elf_x86_64','--gc-sections','--emit-relocs','--no-relax',
                        '--no-undefined','-z','noexecstack','-T',tmp/'link.ld',*units,tmp/'stubs.o',
                        '-o',tmp/'app.elf'],check=True)
        sections,entry,locations=read_elf(tmp/'app.elf')
        exe=make_exe(sections,entry,locations,groups,overlay)
        target.parent.mkdir(parents=True,exist_ok=True)
        target.write_bytes(exe)
        print(f'{target}   {len(exe)} bytes   entry RVA {entry:#x}   {len(locations)} base relocations')

if __name__=='__main__':
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('source',type=Path,nargs='?')
    parser.add_argument('target',type=Path,nargs='?')
    parser.add_argument('--objects',type=Path,nargs='+',default=[])
    parser.add_argument('--overlay',type=Path)
    parser.add_argument('--checksum',type=Path)
    args=parser.parse_args()
    if args.checksum:
        if args.source or args.target or args.overlay or args.objects:parser.error('--checksum takes an EXE only')
        args.checksum.write_bytes(checksum(bytearray(args.checksum.read_bytes())))
    elif not args.source or not args.target:parser.error('Expected source.c output.exe')
    else:emit(args.source,args.target,args.overlay.read_bytes() if args.overlay else b'',objects=args.objects)
