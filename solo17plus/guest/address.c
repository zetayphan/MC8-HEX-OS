#include "kernel.h"
#include "process.h"
/* One private PML4 + PDPT + PD and two contiguous virtual (independent
 * physical) leaf tables form the 4 MiB application window at 1 GiB. */
#define PHYS 0x000ffffffffff000ULL
struct uproc *active_proc;
uint32_t uphys(void *p){return (uint32_t)(uintptr_t)p;}
static uint64_t *leaf(struct uproc *p,unsigned slot){
    return slot<512?p->p[1]:p->walk[2];
}
void ufree(struct uproc *p){
    for(unsigned i=0;i<1024;i++){
        uint64_t *t=leaf(p,i);
        if(t && (t[i&511]&1)) free_page((void *)(uintptr_t)(t[i&511]&PHYS));
    }
    if(p->p[1])free_page(p->p[1]);
    for(unsigned i=0;i<3;i++){
        if(p->walk[i])free_page(p->walk[i]);
        p->walk[i]=0;
    }
    if(p->p[0])free_page(p->p[0]);
    for(unsigned i=0;i<5;i++)p->p[i]=0;
}
int uinit(struct uproc *p){
    *p=(struct uproc){0};
    /* Initial FXSAVE64 image. Empty FTW, default x87 control and MXCSR. */
    p->fpu[0]=0x7f;p->fpu[1]=3;
    p->fpu[24]=0x80;p->fpu[25]=0x1f;
    p->wake=(uint32_t)timer_ticks;
    p->p[0]=alloc_page();p->p[1]=alloc_page();
    for(unsigned i=0;i<3;i++)p->walk[i]=alloc_page();
    if(!p->p[0]||!p->p[1]||!p->walk[0]||!p->walk[1]||!p->walk[2]){ufree(p);return 0;}
    uint64_t *root=p->p[0],*next=p->walk[0],*dir=p->walk[1];
    const uint64_t *system=(void *)(uintptr_t)(pd[0]&PHYS);
    for(unsigned i=0;i<512;i++){root[i]=pd[i];next[i]=system[i];}
    root[0]=(uintptr_t)next|7;
    if(next[1]){ufree(p);return 0;}
    next[1]=(uintptr_t)dir|7;
    dir[0]=(uintptr_t)p->p[1]|7;
    dir[1]=(uintptr_t)p->walk[2]|7;
    return 1;
}
int umap(struct uproc *p,unsigned i,unsigned flags){
    if(i>=1024 || (flags!=5 && flags!=7 && flags!=4))return 0;
    uint64_t *t=leaf(p,i);
    if(!t||t[i&511])return 0;
    void *v=alloc_page();if(!v)return 0;
    t[i&511]=(uintptr_t)v|5|(flags&2)|(flags==5?0:nx_mask);
    return 1;
}
uint8_t *uptr(struct uproc *p,uint32_t v,int wr){
    if(!p||v<UBASE||v-UBASE>=0x400000)return 0;
    unsigned i=(v-UBASE)>>12;
    uint64_t *t=leaf(p,i);
    if(!t)return 0;
    uint64_t e=t[i&511];
    if((e&5)!=5||(wr&&!(e&2)))return 0;
    return (uint8_t *)(uintptr_t)((e&PHYS)+(v&4095));
}
int ucopy(struct uproc *p,uint32_t v,uint8_t *b,unsigned n,int to){if(n>4096||v<UBASE||v-UBASE>0x400000||n>0x400000-(v-UBASE))return 0;for(unsigned i=0;i<n;i++)if(!uptr(p,v+i,to))return 0;for(unsigned i=0;i<n;i++){uint8_t *q=uptr(p,v+i,to);if(to)*q=b[i];else b[i]=*q;}return 1;}
int umake(struct uproc *p,const uint8_t *code,unsigned n){if(!code||!n||n>4096||!uinit(p))return 0;for(unsigned i=0;i<3;i++)if(!umap(p,i,i?7:5)){ufree(p);return 0;}for(unsigned i=0;i<3;i++)p->p[i+2]=uptr(p,UBASE+i*4096,0);for(unsigned i=0;i<n;i++)((uint8_t*)p->p[2])[i]=code[i];p->entry=UBASE;p->sp=UBASE+0x3000;return 1;}
