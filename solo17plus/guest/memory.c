#include "kernel.h"
#include "handoff.h"
/* R12 software translation tables. The hardware host mapping is owned by
   Windows. This page walk models the R12 guest and its ELF user mappings. */
static uint64_t table_pool[96][512] __attribute__((aligned(4096)));
uint64_t *const pd=table_pool[0];
#define TABLE_LIMIT ((uintptr_t)(table_pool+96))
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
    for(unsigned p=4096;p<0x400000;p+=4096){
        uint64_t flags=(p>=0x200000&&p<roend)?0:2;
        if(p<0x200000||p>=rostart)flags|=nx_mask;
        if(!map(p,p,flags))return 0;
    }
    for(unsigned p=0x400000;p<DIRECT_LIMIT;p+=0x200000)
        if(!map(p,p,0x82|nx_mask))return 0;
    if(length && (screen<BOOT_LIMIT||length>32u*1024*1024||screen>MASK-length))return 0;
    for(uint64_t off=0;off<length+(screen&4095);off+=4096)
        if(!map(0x100000000ULL+off,(screen&MASK)+off,0x12|nx_mask))return 0;
    return 1;
}
static uint32_t virtual_cr0;
static uint64_t *current_root;
uint32_t read_cr0(void){return virtual_cr0;}
uint64_t read_cr3(void){return current_root==pd?0x310000u:0;}
int activate_tables(uint64_t screen,uint64_t length){
    extern char __ro_start[];
    nx_mask=1ULL<<63;
    if(!create_tables(screen,length,0x270000,0x2f0000))return 0;
    /* Mirror only the embedded kernel's code and constant data, for R12
       self-inspection. ELF address checking stays in the 4 MiB aperture. */
    uintptr_t first=(uintptr_t)__text_start&~4095ULL,end=(uintptr_t)__ro_end;
    if(end<first||end-first>(16u<<20))return 0;
    for(uintptr_t a=first;a<end;a+=4096){
        if(!map(a,a,a>=(uintptr_t)__ro_start?nx_mask:0))return 0;
    }
    current_root=pd;virtual_cr0=0x80010033u;
    return 1;
}
