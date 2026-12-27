"""Static adapter for the three pinned Debian x86-64 Mbed TLS 3.6.6 libraries.
No runtime loader. Retain their position-independent code, public entry points,
read-only constants and protection checks. Resolve all imports at link time.
Use a seeded global stack cookie for this single-threaded freestanding target.
Convert writable data references into ordinary GNU ld PC-relative relocations.
No TLS algorithms are supplied by the adapter. Requires Python and binutils.
"""
import struct,subprocess as sp,hashlib,sys,re,pathlib
P=pathlib.Path
d=P(__file__).resolve().parent
out=P(sys.argv[1]);out.mkdir(exist_ok=True,parents=True)
libs=[];exported={}
for line in (d/'PINNED').read_text().splitlines():
    sha,name=line.split()
    f=d/name;raw=f.read_bytes()
    assert hashlib.sha256(raw).hexdigest()==sha
    run=lambda *args:sp.check_output([*args,f],text=True)
    sec=run('readelf','-SW')
    data=next(l.split() for l in sec.splitlines() if ' .data ' in l)
    bss=next(l.split() for l in sec.splitlines() if ' .bss ' in l)
    cut=int(data[3],16)
    assert cut==int(data[4],16) and cut%4096==0
    end=int(bss[3],16)+int(bss[5],16)
    image=raw[:int(data[3],16)+int(data[5],16)].ljust(end,b'\0')
    index=len(libs)
    def loc(v,i=index,c=cut):
        return f'.Lmb{i}text+{v}' if v<c else f'.Lmb{i}data+{v-c}'
    for l in run('nm','-D','--defined-only').splitlines():
        v,t,s=l.split()
        exported[s]=loc(int(v,16))
    libs.append((index,loc,cut,image,run('objdump','-d','--insn-width=16'),run('readelf','-rW')))
stubs=set();lines=[]
for i,loc,cut,image,ins,rela in libs:
    mods={}
    for l in ins.splitlines():
        q=l.split('\t')
        if len(q)!=3:continue
        addr,hexbytes,op=q
        at=int(addr.strip()[:-1],16);b=bytes.fromhex(hexbytes)
        assert b==image[at:at+len(b)]
        if '%fs:' in op:
            assert len(b)==9 and b[:1]==b'\x64' and b[2] in (0x8b,0x2b) and b[4:]==bytes.fromhex('25 28 00 00 00')
            assert b[3]&0xc7==4
            # Same load/compare of a canary, with PC-relative addressing.
            mods[at]=(9,f'.byte 0x66,0x90,{b[1]},{b[2]},{b[3]+1}\n.long mt_guard - . - 4')
        if '(%rip)' in op:
            m=re.search(r'#\s+([a-f0-9]+)',op);assert m,l
            v=int(m[1],16)
            if v>=cut:
                assert v<=len(image)
                disp=struct.pack('<i',v-at-len(b))
                offset=b.index(disp)
                mods[at+offset]=(4,f'.long {loc(v)} - . - {len(b)-offset}')
    for l in rela.splitlines():
        q=l.split()
        if len(q)<4 or not q[2].startswith('R_X86_64_'):continue
        at=int(q[0],16);kind=q[2]
        if kind=='R_X86_64_RELATIVE':
            target=loc(int(q[3],16))
        else:
            assert kind in ('R_X86_64_GLOB_DAT','R_X86_64_JUMP_SLOT') and q[-1]=='0'
            sym=q[4].split('@')[0]
            if sym in exported:target=exported[sym]
            elif sym.startswith(('_ITM_','__cxa_finalize','__gmon_start__')):target='0'
            else:stubs.add(sym);target='mt_'+sym
        mods[at]=(8,'.quad '+target)
    path=out/f'mt{i}.bin';path.write_bytes(image)
    for sec,start,end,kind in [('text',0,cut,'ax'),('data',cut,len(image),'aw')]:
        lines+= [f'.section .{sec}.mb{i},"{kind}",@progbits','.balign 4096',f'.Lmb{i}{sec}:']
        cursor=start
        for k in sorted(mods):
            if not start<=k<end:continue
            assert cursor<=k
            if k!=cursor:lines.append(f'.incbin "{path}",{cursor},{k-cursor}')
            size,op=mods[k];lines.append(op);cursor=k+size
        if cursor<end:lines.append(f'.incbin "{path}",{cursor},{end-cursor}')
for key in ('mbedtls_ssl_conf_max_version','psa_crypto_init','mbedtls_ssl_init','mbedtls_ssl_free','mbedtls_ssl_config_init','mbedtls_ssl_config_free',
 'mbedtls_ssl_config_defaults','mbedtls_ssl_conf_ca_chain','mbedtls_ssl_conf_authmode','mbedtls_ssl_conf_rng',
 'mbedtls_ssl_setup','mbedtls_ssl_set_hostname','mbedtls_ssl_set_bio','mbedtls_ssl_handshake',
 'mbedtls_ssl_get_verify_result','mbedtls_ssl_get_version','mbedtls_ssl_read','mbedtls_ssl_write',
 'mbedtls_x509_crt_init','mbedtls_x509_crt_parse_der_nocopy','mbedtls_x509_crt_free'):
    lines.extend([f'.globl {key}',f'.set {key},{exported[key]}'])
roots=sys.argv[2] if len(sys.argv)>2 else d/'roots.derlist'
lines+=['.section .rodata.roots,"a",@progbits','.balign 16','.global mt_roots,mt_end','mt_roots:',f'.incbin "{roots}"','mt_end:','.section .note.GNU-stack,"",@progbits']
(out/'mt.S').write_text('\n'.join(lines)+'\n')
(out/'imports.txt').write_text(' '.join(sorted(stubs)))
sp.run(['as','--64','-o',out/'mt.o',out/'mt.S'],check=True)
