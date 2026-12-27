#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include "kernel.h"
#include "handoff.h"
#include "exec.h"
#include "process.h"
int create_tables(uint64_t,uint64_t,uint64_t,uint64_t);
extern const uint8_t demo64[141];
static unsigned char pool[150][4096] __attribute__((aligned(4096)));
static int live[150],budget=-1;
U64 allocated_pages;
volatile U64 timer_ticks;
void *alloc_page(void){
    if(!budget)return NULL;
    if(budget>0)--budget;
    for(unsigned i=0;i<150;i++)if(!live[i]){
        ++allocated_pages;live[i]=1;memset(pool[i],0,4096);return pool[i];
    }
    return NULL;
}
int free_page(void *v){
    unsigned i=((uintptr_t)v-(uintptr_t)pool)/4096;
    assert(i<150 && pool[i]==v && live[i]);live[i]=0;--allocated_pages;return 1;
}
int main(void){
    nx_mask=1ULL<<63;
    uint64_t pa;
    assert(create_tables(0x145678000ULL,1920*1080*4,0x210000,0x250000));
    assert(!pte(0)&&!pte(UBASE)&&pte(0x200000)==0x200001);
    assert(pte(0x220000)==(nx_mask|0x220001));
    assert(translate(0x100001329ULL,&pa)&&pa==0x145679329ULL);
    assert(translate(0x1212123,&pa)&&pa==0x1212123);
    /* Simulate a full-width R11 image, down to the last 4 KiB page. */
    assert(create_tables(0x145678009ULL,32*1024*1024,0x504000,IMAGE_LIMIT));
    assert(pte(0x503000)==0x503001);
    assert(pte(IMAGE_LIMIT-1)==(nx_mask|0x5ff001));
    assert(pte(TABLE_BASE)==(nx_mask|TABLE_BASE|3));
    assert(pte(INFO_ADDR)==(nx_mask|INFO_ADDR|3));
    assert(pte(KERNEL_BSS)==(nx_mask|KERNEL_BSS|3));
    assert(pte(BOOT_LIMIT-1)==(nx_mask|(BOOT_LIMIT-4096)|3));
    assert(pte(BOOT_LIMIT)==(nx_mask|BOOT_LIMIT|0x83));
    assert(translate(0x102000008ULL,&pa)&&pa==0x147678008ULL);
    assert(!pte(UBASE)&&!pte(0x60000000));
    struct uproc a={0},b={0};
    for(int j=0;j<11;j++){
        budget=j;assert(!elf_load(demo64,141,&a));assert(!allocated_pages);
    }
    budget=-1;
    for(unsigned i=0;i<1024;i++){
        assert(elf_load(demo64,141,&a)&&a.native64);
        assert(*uptr(&a,0x40000000,0)==0x48);
        assert(!uptr(&a,UBASE,1));
        assert(*page_leaf(a.p[0],UBASE+0x3ff000)&nx_mask);
        assert(elf_load(demo64,141,&b)&&a.p[0]!=b.p[0]);
        assert(uptr(&a,UBASE,0)!=uptr(&b,UBASE,0));
        assert(!( ((uint64_t*)a.walk[0])[0]&4 ));
        assert(umap(&b,511,7)&&umap(&b,512,7));
        uint8_t data[]={1,2};
        assert(ucopy(&b,UBASE+2097151,data,2,1)&&*uptr(&b,UBASE+2097152,0)==2);
        ufree(&a);ufree(&b);assert(!allocated_pages);
    }
    uint8_t bad[141];memcpy(bad,demo64,141);bad[84]=1;
    assert(!elf_load(bad,141,&a)&&!allocated_pages);
    return 0;
}
