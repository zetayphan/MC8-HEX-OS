#include "lab.h"
#include "m11.h"
#include "exec.h"
#include "kernel.h"
#include "process.h"

/* Bounded multi-page ELF32/i386 and ELF64/x86-64 ET_EXEC loader. */
static uint32_t e32(const uint8_t *p){return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;}
static unsigned e16(const uint8_t *p){return p[0]|(unsigned)p[1]<<8;}
static uint64_t e64(const uint8_t *p){return e32(p)|((uint64_t)e32(p+4)<<32);}
int elf_load(const uint8_t *b,unsigned n,struct uproc *p){
    if(n<52||e32(b)!=0x464c457f||(b[4]!=1&&b[4]!=2)||b[5]!=1||b[6]!=1||
       e16(b+16)!=2||e32(b+20)!=1)return 0;
    int wide=b[4]==2;
    unsigned hs=wide?64:52,ps=wide?56:32;
    if(n<hs||e16(b+18)!=(wide?62:3)||e16(b+hs-12)!=hs||e16(b+hs-10)!=ps)return 0;
    unsigned cnt=e16(b+hs-8);
    uint64_t entry=wide?e64(b+24):e32(b+24),off=wide?e64(b+32):e32(b+28);
    if(!cnt||cnt>16||off<hs||off>n||cnt>(n-off)/ps||!uinit(p))return 0;
    unsigned total=0,valid=0;
    for(unsigned i=0;i<cnt;i++){
        const uint8_t *h=b+off+i*ps;
        uint64_t f=wide?e64(h+8):e32(h+4),v=wide?e64(h+16):e32(h+8);
        uint64_t sz=wide?e64(h+32):e32(h+16),mem=wide?e64(h+40):e32(h+20);
        unsigned flags=e32(h+(wide?4:24));
        uint64_t align=wide?e64(h+48):e32(h+28);
        if(e32(h)!=1||f>n||sz>n-f||sz>mem||!mem||v<UBASE||v-UBASE>=0x3fc000||
           mem>0x3fc000-(v-UBASE)||(flags!=5&&flags!=6&&flags!=4)||
           (align>1&&((align&(align-1))||((v^f)&(align-1)))))goto fail;
        unsigned first=(v-UBASE)>>12,last=(v-UBASE+mem-1)>>12;
        for(unsigned j=first;j<=last;j++)
            if(++total>64||!umap(p,j,flags==6?7:flags))goto fail;
        for(unsigned j=0;j<sz;j++)*uptr(p,v+j,0)=b[f+j];
        if(flags==5&&entry>=v&&entry-v<sz)valid=1;
    }
    if(!valid)goto fail;
    if(!uptr(p,UBASE+4096,0)&&!umap(p,1,7))goto fail;
    for(unsigned j=1020;j<1024;j++)if(!umap(p,j,7))goto fail;
    p->entry=entry;p->sp=UBASE+0x400000;p->native64=wide;return 1;
fail:
    ufree(p);return 0;
}
/* One RX segment. A 64-bit shift is used to derive the exit status. */
const uint8_t demo64[]={
    [0]=127,69,76,70,2,1,1,[16]=2,0,62,0,1,[27]=64,[32]=64,
    [52]=64,0,56,0,1,[64]=1,0,0,0,5,[72]=120,[83]=64,[91]=64,
    [96]=21,[104]=21,[112]=1,
    [120]=0x48,0xbb,0,0,0,0,64,0,0,0,0x48,0xc1,0xeb,32,
    0xb8,2,0,0,0,0xcd,0x80
};
void install64(void){
    if(ram_binary("apps/long.elf",demo64,sizeof demo64))print("ELF64 DEMO INSTALLED\n");
}
int native_probe(void){
    unsigned before=allocated_pages;
    struct uproc p={0};unsigned ok=0;
    if(elf_load(demo64,sizeof demo64,&p)){
        ok=p.native64&&urun(&p)==1&&p.exit_code==64;
        ufree(&p);
    }
    return ok&&before==allocated_pages;
}
void native_test(void){
    check(APPS,native_probe(),"ELF64 LONG MODE EXIT 64");
}
void elf_test(void){
 static const uint8_t image[]={
127,69,76,70,1,1,1,0,0,0,0,0,0,0,0,0,2,0,3,0,1,0,0,0,0,0,0,64,52,0,0,0,0,0,0,0,0,0,0,0,52,0,32,0,1,0,0,0,0,0,0,0,1,0,0,0,84,0,0,0,0,0,0,64,0,0,0,64,12,0,0,0,12,0,0,0,5,0,0,0,1,0,0,0,187,21,0,0,0,184,2,0,0,0,205,128};
 struct uproc p={0};unsigned before=allocated_pages;unsigned ok=0;
 if(elf_load(image,sizeof image,&p)){if(urun(&p)==1 && p.exit_code==21)ok++;ufree(&p);}
 if(!elf_load(image,83,&p))ok++;
 uint8_t bad[sizeof image];for(unsigned i=0;i<sizeof image;i++)bad[i]=image[i];bad[76]=7;
 if(!elf_load(bad,sizeof bad,&p))ok++;
 check(APPS,ok==3&&before==allocated_pages,"ELF32 LOAD REJECT CLEANUP");
}

void extended_test(void){unsigned before=allocated_pages;struct uproc p={0};int ok=0;if(uinit(&p)){if(umap(&p,10,7)&&umap(&p,11,7)&&umap(&p,12,5)){uint8_t a[2]={42,43},b[2]={0,0};ok=ucopy(&p,UBASE+11*4096-1,a,2,1)&&ucopy(&p,UBASE+11*4096-1,b,2,0)&&b[0]==42&&b[1]==43&&!ucopy(&p,UBASE+12*4096-1,a,2,1)&&!ucopy(&p,0x200000,a,2,0)&&!ucopy(&p,UBASE+13*4096,a,2,0);}ufree(&p);}check(APPS,ok&&before==allocated_pages,"CROSS PAGE BUFFER AND PERMISSIONS");}



/* Fixed-address flat applications; bounded synchronous execution. */
static unsigned exec_count17,exec_result17,exec_code17;
int hex17(char c){if(c>='0'&&c<='9')return c-'0';if(c>='a'&&c<='f')return c-'a'+10;if(c>='A'&&c<='F')return c-'A'+10;return -1;}
static unsigned launch17(const uint8_t *code,unsigned n){
 struct uproc p={0};if(!n||n>4096||!umake(&p,code,n)){print("EXEC LOAD FAILED\n");return 0;}
 unsigned r=urun(&p);exec_code17=p.exit_code;ufree(&p);exec_count17++;exec_result17=r;return r;
}
static void print_result(unsigned r) {
    if (r==1) { print("EXEC EXIT: "); print_num(exec_code17); print("\n"); }
    else if (r==3) print("EXEC TIMEOUT\n");
    else if (r) print("EXEC FAULT\n");
}
void exec17(const char *name) {
    static uint8_t code[4096];
    if (ram_index(name)<0) { print("EXEC FILE NOT FOUND\n"); return; }
    int n=ram_bytes(name,code,sizeof code);
    if (n<=0) { print("INVALID EXEC DATA OR OVER 4096 BYTES\n"); return; }
    print_result(launch17(code,(unsigned)n));
}
void apptest17(void){
 /* Calculate 7*3 in Ring 3, exit via scalar syscall. */
 static const uint8_t calc[]={0xbb,7,0,0,0,0x6b,0xdb,3,0xb8,2,0,0,0,0xcd,0x80};
 static const uint8_t query[]={0xb8,1,0,0,0,0xcd,0x80,0x89,0xc3,0xb8,2,0,0,0,0xcd,0x80};
 unsigned before=allocated_pages;int a=launch17(calc,sizeof calc)==1 && exec_code17==21;
 int b=launch17(query,sizeof query)==1 && exec_code17==21;
 check(APPS,a==1&&b==1&&allocated_pages==before,"USER APPLICATIONS AND CLEANUP");
}
void execstat17(void) {
    print("EXEC RUNS: "); print_num(exec_count17); print("\n");
    if (exec_count17) print_result(exec_result17);
}
