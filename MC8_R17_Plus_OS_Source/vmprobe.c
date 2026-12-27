#include "lab.h"
#include "kernel.h"
#include "process.h"
#include "vmprobe.h"
#include "exec.h"
static unsigned probe(const char *name,int ok){return check(VM,!!ok,name);}
void vmprobe(void){
    U64 pa=0;unsigned before=allocated_pages,ok=0;
    print("X86-64 FOUR-LEVEL PAGING / ISOLATION\nCR3 PHYSICAL BASE: ");print_num(read_cr3());print("\n");
    ok+=probe("PAGING AND WRITE PROTECT",(read_cr0()&0x80010000u)==0x80010000u && read_cr3()==(uintptr_t)pd);
    ok+=probe("KERNEL ENTRY IDENTITY MAP",translate((uintptr_t)&kmain,&pa)&&pa==(uintptr_t)&kmain);
    ok+=probe("NULL PAGE UNMAPPED",!translate(0,&pa));
    ok+=probe("KERNEL TEXT SUPERVISOR RO",(pte((uintptr_t)__text_start)&7)==1 && !(pd[0]&4));
    struct uproc a={0},b={0};static const uint8_t code[]={0xeb,0xfe};
    if(umake(&a,code,sizeof code)&&umake(&b,code,sizeof code)){
        ok+=probe("PRIVATE FOUR-LEVEL ROOTS",a.p[0]!=b.p[0] && a.walk[0]!=b.walk[0] &&
            a.walk[1]!=b.walk[1] && a.p[1]!=b.p[1] && a.walk[2]!=b.walk[2]);
        int valid=1;
        for(unsigned i=0;i<3;i++){
            uint32_t v=UBASE+i*4096;
            uint64_t *x=page_leaf(a.p[0],v),*y=page_leaf(b.p[0],v);
            valid &= x&&y&&*x!=*y&&(*x&7)==(i?7:5)&&(*y&7)==(i?7:5)&&
                    (*x&nx_mask)==(i?nx_mask:0)&&uptr(&a,v,0)==a.p[i+2]&&uptr(&b,v,0)==b.p[i+2];
        }
        ok+=probe("PRIVATE CODE DATA STACK PERMISSIONS",valid);
        ok+=probe("USER RANGE ABSENT FROM KERNEL DIRECTORY",!translate(UBASE,&pa));
        ok+=probe("SHARED KERNEL SUPERVISOR MAPPING",
            page_leaf(a.p[0],0x200000)==page_leaf(pd,0x200000)&&
            page_leaf(b.p[0],0x200000)==page_leaf(pd,0x200000)&&!(pte(0x200000)&4));
    }else check(VM,FAILED,"PROBE ALLOCATION");
    ufree(&b);ufree(&a);
    print("STATIC CHECKS: ");print_num(ok);print("/8\n");
    user_test();extended_test();
    probe("PAGE BALANCE AND KERNEL CR3 RESTORED",before==allocated_pages && read_cr3()==(uintptr_t)pd);
    print("VMPROBE END\n");
}
