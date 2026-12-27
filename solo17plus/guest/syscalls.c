#include "kernel.h"
#include "process.h"
#include "lab.h"
#include "m11.h"
extern volatile unsigned user_active;
extern unsigned urejected;

static uint8_t syscall_buffer[4096];
/* File reads preserve text and binary bytes exactly. The loader's optional
   hex decoding is independent of this interface. Validate all pages before
   writing, so a bad page never causes a partial copy into user space. */
static uint32_t file_read(uint32_t address, uint32_t dest,
                          unsigned cap, unsigned offset) {
    if (cap>4096) return ~0u;
    char name[MC_NAME];
    unsigned i=0;
    for (;i<MC_NAME;++i) {
        uint8_t *ch=uptr(active_proc,address+i,0);
        if (!ch) return ~0u;
        if (!(name[i]=*ch)) break;
    }
    if (!i || i==MC_NAME) return ~0u;
    int idx=ram_index(name);
    if (idx<0) return ~0u;
    struct mc_ramfile *file=&ramfiles[idx];
    if (file->length>MC_DATA) return ~0u;
    if (!cap || offset>=file->length) return 0;
    unsigned n=file->length-offset;
    if (n>cap) n=cap;
    return ucopy(active_proc,dest,(uint8_t*)file->data+offset,n,1)?n:~0u;
}

static int printable(unsigned x) {
    return x==10 || (x>=32 && x<=126);
}

static unsigned buffer_op(unsigned address, unsigned n, int zero) {
    if (n>sizeof syscall_buffer) return ~0u;
    if (zero) for (unsigned i=0;i<n;++i) syscall_buffer[i]=0;
    if (!ucopy(active_proc,address,syscall_buffer,n,zero)) return ~0u;
    if (!zero) for (unsigned i=0;i<n;++i)
        if (printable(syscall_buffer[i])) putc(syscall_buffer[i]);
    return n;
}

/* pushal layout: edi esi ebp esp ebx edx ecx eax. Return 1 to leave the
   trap by restoring the supervisor stack, 0 to resume the caller directly. */
unsigned user_syscall(uint32_t *r) {
    if (!user_active || !active_proc) return 1;
    ucalls++;
    switch (r[7]) {
    case 1: r[7]=21; break;
    case 2:
        active_proc->exit_code=r[4];
        uresult=1;
        return 1;
    case 3:
        if (!desktop_session || desktop_output>=2048 || !printable(r[4])) {
            r[7]=~0u; break;
        }
        putc((char)r[4]); desktop_output++; r[7]=0;
        break;
    case 4:
        if (!desktop_session || desktop_output>=2000) { r[7]=~0u; break; }
        print_num(r[4]); desktop_output+=10; r[7]=0;
        break;
    case 5: case 6: r[7]=buffer_op(r[4],r[6],r[7]==6); break;
    case 7: /* Signed M14 word in EAX, tick in EDX, address valid in ECX. */
        r[6]=r[4]<M11_WORDS;
        r[5]=m11_ticks();
        r[7]=(uint32_t)m11_read(r[4]);
        break;
    case 8: return user_pause(r,0);
    case 9: return user_pause(r,r[4]);
    case 10: r[7]=(uint32_t)app_key_read(); break;
    case 11: r[7]=file_read(r[4],r[6],r[5],r[1]); break;
    default: urejected++; r[7]=~0u; break;
    }
    return 0;
}

void chip_abi_test(void) {
    /* Read word zero and then an out-of-range address using a real user job. */
    static const uint8_t code[]={
        0x31,0xdb, 0xb8,7,0,0,0, 0xcd,0x80,
        0xa3,0,0x10,0,0x40, 0x89,0x15,4,0x10,0,0x40, 0x89,0x0d,8,0x10,0,0x40,
        0xbb,(M11_WORDS&255),(M11_WORDS>>8)&255,(M11_WORDS>>16)&255,M11_WORDS>>24, 0xb8,7,0,0,0, 0xcd,0x80,
        0x89,0x0d,12,0x10,0,0x40, 0xa3,16,0x10,0,0x40,
        0xbb,21,0,0,0, 0xb8,2,0,0,0, 0xcd,0x80
    };
    struct uproc p={0};
    unsigned before=allocated_pages;
    int ok=0;
    if (umake(&p,code,sizeof code)) {
        uint32_t *out=p.p[3];
        out[3]=out[4]=1;
        ok=urun(&p)==1 && p.exit_code==21 && out[0]==(uint32_t)m11_read(0) &&
           out[1]==m11_ticks() && out[2]==1 && !out[3] && !out[4];
        ufree(&p);
    }
    check(CHIP,ok && allocated_pages==before,"M14 SYSCALL AND ADDRESS BOUNDS");
}

