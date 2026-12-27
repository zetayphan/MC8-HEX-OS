#include "kernel.h"
#include "handoff.h"
/* 6 MiB holds temporary BIOS tables. The next pool leaves the UEFI
   handoff and stack alone and provides 4 KiB leaves below BOOT_LIMIT. */
#define PT_PAGES ((INFO_ADDR-TABLE_BASE)/4096)
#ifndef MC8_TEST_TABLES
uint64_t *const pd=(void *)TABLE_BASE;
#define TABLE_LIMIT INFO_ADDR
#else
static uint64_t table_pool[PT_PAGES][512] __attribute__((aligned(4096)));
uint64_t *const pd=table_pool[0];
#define TABLE_LIMIT ((uintptr_t)(table_pool+PT_PAGES))
#endif
uint64_t nx_mask;
static uintptr_t table_ptr;
#define MASK 0x000ffffffffff000ULL
static uint64_t *descend(uint64_t *parent,unsigned index){
    if(!(parent[index]&1)){
        if(table_ptr>=TABLE_LIMIT)return 0;
        uint64_t *child=(void *)table_ptr;
        for(unsigned j=0;j<512;j++)child[j]=0;
        parent[index]=table_ptr|3;
        table_ptr+=4096;
    }
    if(parent[index]&128)return 0;
    return (void *)(uintptr_t)(parent[index]&MASK);
}
static int map(uint64_t v,uint64_t p,uint64_t flags){
    uint64_t *l=pd;
    for(unsigned s=39;s>=21;s-=9){
        if(s==21 && (flags&128))break;
        l=descend(l,(v>>s)&511);
        if(!l)return 0;
    }
    unsigned idx=(v>>((flags&128)?21:12))&511;
    if(l[idx])return 0;
    l[idx]=p|flags|1;
    return 1;
}
uint64_t *page_leaf(uint64_t *root,uint64_t va){
    for(unsigned shift=39;shift>12;shift-=9){
        uint64_t *e=&root[(va>>shift)&511];
        if(!(*e&1))return 0;
        if(*e&128)return e;
        root=(void *)(uintptr_t)(*e&MASK);
    }
    return &root[(va>>12)&511];
}
uint64_t pte(uint64_t v){uint64_t *e=page_leaf(pd,v);return e?*e:0;}
int translate(uint64_t v,uint64_t *p){
    uint64_t e=pte(v);
    if(!(e&1))return 0;
    *p=(e&MASK)+(v&((e&128)?0x1fffff:4095));
    return 1;
}
int create_tables(uint64_t screen,uint64_t length,uint64_t rostart,uint64_t roend){
    for(unsigned j=0;j<512;j++)pd[j]=0;
    table_ptr=(uintptr_t)pd+4096;
    for(unsigned p=4096;p<BOOT_LIMIT;p+=4096){
        uint64_t flags=(p>=IMAGE_BASE&&p<roend)?0:2;
        if(p<IMAGE_BASE||p>=rostart)flags|=nx_mask;
        if(!map(p,p,flags))return 0;
    }
    for(unsigned p=BOOT_LIMIT;p<DIRECT_LIMIT;p+=0x200000)
        if(!map(p,p,0x82|nx_mask))return 0;
    if(length && (screen<BOOT_LIMIT||length>32u*1024*1024||screen>MASK-length))return 0;
    for(uint64_t off=0;off<length+(screen&4095);off+=4096)
        if(!map(0x100000000ULL+off,(screen&MASK)+off,0x12|nx_mask))return 0;
    return 1;
}
#ifndef MC8_TEST_TABLES
uint32_t read_cr0(void){uint64_t x;__asm__ volatile("mov %%cr0,%0":"=r"(x));return x;}
uint64_t read_cr3(void){uint64_t x;__asm__ volatile("mov %%cr3,%0":"=r"(x));return x;}
int activate_tables(uint64_t screen,uint64_t length){
    extern char __ro_start[];
    uint32_t a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x80000001u),"c"(0));
    if(d&(1<<20)){
        __asm__ volatile("rdmsr":"=a"(a),"=d"(d):"c"(0xc0000080u));
        __asm__ volatile("wrmsr"::"a"(a|0x800u),"d"(d),"c"(0xc0000080u):"memory");
        nx_mask=1ULL<<63;
    }
    if(!create_tables(screen,length,(uintptr_t)__ro_start,(uintptr_t)__ro_end))return 0;
    __asm__ volatile("mov %0,%%cr3"::"r"(pd):"memory");
    return 1;
}
#endif

/* A fixed, kernel-only PCI aperture above the framebuffer for the Intel
   HDA BAR. No private application data or direct RAM aliases at this VA.
   Rebinding the window is allowed only with the previous controller idle.
   The system owns one CPU and all mappings are non-global. */
void *audio_hda_map14(uint64_t phys){
    const uint64_t va=0x110000000ULL,bytes=16384;
    if(phys<DIRECT_LIMIT||(phys&(bytes-1))||phys>MASK-(bytes-4096))return 0;
    uint64_t *leaf=pd;
    for(unsigned shift=39;shift>12;shift-=9){
        leaf=descend(leaf,(va>>shift)&511);
        if(!leaf)return 0;
    }
    for(unsigned i=0;i<bytes/4096;i++){
        /* PCD+PWT select UC in the boot PAT. */
        leaf[i]=(phys+4096*i)|nx_mask|0x1b;
#ifndef MC8_TEST_TABLES
        __asm__ volatile("invlpg (%0)"::"r"(va+4096*i):"memory");
#endif
    }
    return (void *)(uintptr_t)va;
}
