/* Six private native workspaces, demand backed by a shared physical page
 * allocator. The desktop dispatches on one CPU. Interrupts do not dispatch
 * applications. All changes to PDP[1] are followed by a non-global TLB flush.
 * No user bit at any level. No physical alias remains in the direct map. */
#include "kernel.h"
#include "interrupts.h"
#include "handoff.h"
#include "appspace.h"
#ifdef MC8_R11
#define PAGE 4096u
#define BLOCK 0x200000u
#define BASE11 0x60000000u
#define PROBE11 0x7e000000u
#define PHYS11 0x000ffffffffff000ULL
#define PAGE_LIMIT (BOOT_LIMIT/PAGE)
#define ALIGN_PAGE(a) (((uintptr_t)(a)+PAGE-1)&~(uintptr_t)(PAGE-1))
#define SYMBOL(name) extern unsigned char __##name##11[],__##name##_end11[]
SYMBOL(studio);SYMBOL(lab);SYMBOL(terminal);SYMBOL(lattice);
SYMBOL(nexus);SYMBOL(omni);SYMBOL(lite);SYMBOL(temp);
extern unsigned char __projects11[],__bss_end[];
extern unsigned app11_project_size(void);
typedef struct { unsigned begin,end,owner; } Span11;
static Span11 ranges[24];
static unsigned nr,active11=A_SYSTEM,ready11,pool,next,limit,reserved;
static unsigned blocked,failures,quarantine,self_probe,probe_target,pages,peak,reused;
static unsigned rec_count,accesses[A_SHARED+1],owned[A_SHARED+1],depth[A_SHARED+1];
static uint32_t recycled[PAGE_LIMIT];
static uint8_t marks[PAGE_LIMIT];
static uint64_t dir11[A_BROKER+1][512] __attribute__((aligned(4096)));
static uint64_t tables11[256][512] __attribute__((aligned(4096)));
static struct app_call *caller;
static unsigned temp_dirty;
static uint64_t *pdp11;
static const char *const labels[]={"Studio","Terminal","Lab","Nexus","Omniverse","Lite","Kernel","Broker","Lattice services"};
static uint64_t *slot11(unsigned va){return &tables11[(va-BASE11)>>21][(va>>12)&511];}
static int permits(unsigned who,unsigned owner){
    if(who==A_SYSTEM)return 0;
    if(owner==A_SHARED)return who<=A_LAB||who==A_BROKER;
    if(who==A_BROKER)return owner<=A_LAB;
    return who==owner;
}
static inline void flush11(void){
    __asm__ volatile("mov %0,%%cr3"::"a"((uint64_t)(uintptr_t)pd):"memory");
}
static inline void invalidate11(uintptr_t address){
    __asm__ volatile("invlpg (%%rax)"::"a"(address):"memory");
}
static void select11(unsigned id){
    if(id==active11)return;
    active11=id;
    pdp11[1]=id==A_SYSTEM?0:((uintptr_t)dir11[id]|3);
    flush11();
}
static int add_range(uintptr_t a,uintptr_t b,unsigned owner){
    if(a<BASE11||b<=a||b>0x80000000ULL||(a&(BLOCK-1))||(b&(PAGE-1))||nr>=24)return 0;
    for(unsigned i=0;i<nr;i++)if(a<ranges[i].end&&b>ranges[i].begin)return 0;
    ranges[nr++]=(Span11){a,b,owner};reserved+=(b-a)/PAGE;
    for(uintptr_t v=a;v<b;v+=BLOCK){
        unsigned table=(v-BASE11)/BLOCK;
        for(unsigned d=0;d<=A_BROKER;d++)if(permits(d,owner))
            dir11[d][v/BLOCK-512]=(uintptr_t)tables11[table]|3;
    }
    return 1;
}
int app11_start(void){
    if(ready11||!(pd[0]&1))return 0;
    pdp11=(uint64_t *)(uintptr_t)(pd[0]&PHYS11);
    if(pdp11[1])return 0;
    for(unsigned i=0;i<3;i++){
        uintptr_t a=(uintptr_t)__projects11+i*BLOCK;
        if(!add_range(a,a+ALIGN_PAGE(app11_project_size()),i))return 0;
    }
#define ADD_RANGE(name,owner) if(!add_range((uintptr_t)__##name##11,(uintptr_t)__##name##_end11,owner))return 0
    ADD_RANGE(studio,A_STUDIO);ADD_RANGE(terminal,A_TERM);ADD_RANGE(lab,A_LAB);
    ADD_RANGE(lattice,A_SHARED);ADD_RANGE(nexus,A_NEXUS);ADD_RANGE(omni,A_OMNI);
    ADD_RANGE(lite,A_LITE);ADD_RANGE(temp,A_LITE);
#undef ADD_RANGE
    for(unsigned i=0;i<6;i++){
        unsigned v=PROBE11+i*BLOCK;
        if(!add_range(v,v+PAGE,i))return 0;
    }
    pool=next=ALIGN_PAGE(__bss_end);limit=BOOT_LIMIT;
    /* Admission is all-or-nothing. Even every logical page touched together
       must fit without taking memory from the process or framebuffer pools. */
    if(pool>=limit||reserved>(limit-pool)/PAGE)return 0;
    for(unsigned p=pool;p<limit;p+=PAGE){
        uint64_t *e=page_leaf(pd,p);
        if(!e||(*e&129)!=1||(*e&PHYS11)!=p)return 0;
        *e=0;
    }
    flush11();ready11=1;
    serial_text("APP MEMORY / 6 PRIVATE MAPS / DEMAND PAGES\n");
    return 1;
}
static int which11(unsigned va){
    for(unsigned i=0;i<nr;i++)if(va>=ranges[i].begin&&va<ranges[i].end)return ranges[i].owner;
    return -1;
}
static int map11(unsigned va,unsigned owner){
    uint64_t *pte=slot11(va);
    if(*pte)return 0;
    unsigned phys;
    if(rec_count){phys=recycled[--rec_count];reused++;}
    else if(next<=limit-PAGE){phys=next;next+=PAGE;}
    else return 0;
    *pte=(uint64_t)phys|nx_mask|3;invalidate11(va);
    /* Interrupts are disabled by the interrupt gate. Zero before retrying
       the faulting instruction, including frames reused across owners. */
    volatile uint64_t *p=(void *)(uintptr_t)va;
    for(unsigned i=0;i<PAGE/8;i++)p[i]=0;
    pages++;owned[owner]++;accesses[owner]++;
    if(pages>peak)peak=pages;
    if(va>=(uintptr_t)__temp11&&va<(uintptr_t)__temp_end11)temp_dirty=1;
    return 1;
}
/* A denied access unwinds the innermost native API call via its checkpoint.
   IF and general/FPU state are first restored by the ordinary trap return. */
__attribute__((noreturn,noinline,force_align_arg_pointer))
static void abort11(void){__builtin_longjmp(caller->jump,1);}
int app11_fault(uint64_t address,uint64_t error,uint64_t *frame){
    if(!ready11||!caller||active11==A_SYSTEM||address<BASE11||address>=0x80000000u)return 0;
    unsigned va=(unsigned)address&~(PAGE-1);
    int owner=which11(va);
    if(owner>=0&&permits(active11,(unsigned)owner)&&!(error&~2ULL)){
        if(map11(va,owner))return 1;
        failures++;
    }
    if(!frame)return 0;
    blocked++;
    if(!self_probe||va!=probe_target){
        if(active11<6)quarantine|=1u<<active11;
        else quarantine|=7;
        serial_text("MC-8 APP PRIVATE PAGE FAULT / CALL CANCELLED\n");
    }
    frame[22]=(uintptr_t)abort11;
    return 1;
}
static void drop11(unsigned va,unsigned owner){
    uint64_t *e=slot11(va);
    if(!*e)return;
    recycled[rec_count++]=(unsigned)(*e&PHYS11);
    *e=0;pages--;owned[owner]--;
}
int app11_enter(struct app_call *c,unsigned to){
    if(!ready11)return 1; /* Partial host fixture without a firmware handoff. */
    if(to>A_BROKER||to==A_SYSTEM||(to<6&&(quarantine&(1u<<to)))||
       (to==A_BROKER&&(quarantine&7)))return 0;
    c->parent=caller;c->from=active11;c->to=to;caller=c;
    depth[to]++;select11(to);
    return 1;
}
void app11_leave(struct app_call *c){
    if(!ready11||caller!=c)return;
    unsigned id=c->to;
    if(!--depth[id]&&id==A_LITE&&temp_dirty){
        for(unsigned p=(uintptr_t)__temp11;p<(uintptr_t)__temp_end11;p+=PAGE)drop11(p,A_LITE);
        temp_dirty=0;
    }
    caller=c->parent;select11(c->from);
}
void app11_denied(unsigned id){
    if(!self_probe){
        print("APP MEMORY FAULT  ");print(labels[id]);print("  Restart required\n");
    }
}
int mc8_memory_check(void){
    if(!ready11||active11!=A_SYSTEM||pdp11[1]||caller||failures||quarantine)return 0;
    if(next<pool||next>limit||(next-pool)/PAGE!=rec_count+pages)return 0;
    unsigned counts[A_SHARED+1]={0},seen=0;
    for(unsigned i=0;i<(next-pool)/PAGE;i++)marks[i]=0;
    for(unsigned i=0;i<rec_count;i++){
        unsigned p=recycled[i];
        if(p<pool||p>=next||(p&4095)||marks[(p-pool)/PAGE]++)return 0;
    }
    /* Check directory permissions including holes, guard pages and the
       unused half of this PDPT slot. A stale translation must fail audit. */
    for(unsigned j=0;j<512;j++){
        unsigned v=0x40000000u+j*BLOCK;
        int owner=which11(v);
        for(unsigned id=0;id<=A_BROKER;id++){
            uint64_t expected=owner>=0&&permits(id,(unsigned)owner)?
                (uintptr_t)tables11[(v-BASE11)>>21]|3:0;
            if((dir11[id][j]&~0x20ULL)!=expected)return 0;
        }
        if(v>=BASE11){
            for(unsigned k=0;k<512;k++)
                if(tables11[j-256][k]&&which11(v+k*PAGE)<0)return 0;
        }
    }
    for(unsigned p=pool;p<limit;p+=PAGE)if(pte(p))return 0;
    for(unsigned j=0;j<nr;j++){
        Span11 r=ranges[j];
        for(unsigned v=r.begin;v<r.end;v+=PAGE){
            uint64_t e=*slot11(v);
            if(!e)continue;
            unsigned p=e&PHYS11;
            if((e&~(PHYS11|0x60ULL))!=(nx_mask|3)||p<pool||p>=next||
               marks[(p-pool)/PAGE]++)return 0;
            counts[r.owner]++;seen++;
        }
    }
    for(unsigned i=0;i<=A_SHARED;i++)if(depth[i]||counts[i]!=owned[i])return 0;
    return seen==pages;
}
static int probe11(unsigned id,unsigned peer,unsigned op){
    struct app_call scope __attribute__((cleanup(app11_leave)))={0};
    if(!app11_enter(&scope,id))return 0;
    if(__builtin_setjmp(scope.jump))return op==2||op==3;
    volatile unsigned *p=(void*)(uintptr_t)(PROBE11+id*BLOCK);
    if(!op){if(*p)return 0;*p=0xab000000|id;return 1;}
    if(op==1)return *p==(0xab000000|id);
    if(op==2||op==3){
        volatile unsigned *other=(void*)(uintptr_t)(PROBE11+peer*BLOCK);
        probe_target=(uintptr_t)other;
        if(op==2){volatile unsigned value=*other;(void)value;}else *other=0xf00d;
        return 0;
    }
    return 0;
}
static int test11(void){
    if(!mc8_memory_check())return 0;
    unsigned before=pages,denied=blocked;int ok=1;
    self_probe=1;
    for(unsigned i=0;i<6;i++)ok&=probe11(i,i,0);
    for(unsigned i=0;i<6;i++)for(unsigned j=0;j<6;j++)if(i!=j){
        ok&=probe11(i,j,2);ok&=probe11(i,j,3);
    }
    for(unsigned i=0;i<6;i++){
        ok&=probe11(i,i,1);drop11(PROBE11+i*BLOCK,i);
    }
    self_probe=0;
    return ok&&blocked-denied==60&&pages==before&&mc8_memory_check();
}
static void reclaim11(void){
    /* Called only when no app is running. Preserve every nonzero page. */
    for(unsigned i=0;i<nr;i++){
        Span11 r=ranges[i];
        unsigned domain=r.owner==A_SHARED?A_BROKER:r.owner;
        select11(domain);
        for(unsigned v=r.begin;v<r.end;v+=PAGE){
            if(!*slot11(v))continue;
            const uint64_t *p=(void*)(uintptr_t)v;
            unsigned j=0;while(j<PAGE/8&&!p[j])j++;
            if(j==PAGE/8)drop11(v,r.owner);
        }
        select11(A_SYSTEM);
    }
}
void app11_command(const char *s){
    if(!ready11||caller){print("Use !appmem from the running kernel\n");return;}
    if(str_eq(s,"check")){print(mc8_memory_check()?"APP MAPS OK\n":"APP MAP CHECK FAILED\n");return;}
    if(str_eq(s,"test")){
        print(test11()?"APP ISOLATION PASS 60 DENIALS\n":"APP ISOLATION FAILED\n");return;
    }
    if(str_eq(s,"trim")){
        unsigned before=pages;
        if(!mc8_memory_check()){print("Check failed. Pages retained\n");return;}
        reclaim11();print("Released KiB ");print_num((before-pages)*4);putc('\n');
    }
    print("Private app memory KiB / 4 KiB pages\n");
    for(unsigned i=0;i<=A_SHARED;i++)if(i!=A_SYSTEM&&i!=A_BROKER){
        print(labels[i]);print("  ");print_num(owned[i]*4);print("  faults ");print_num(accesses[i]);putc('\n');
    }
    print("Total KiB ");print_num(pages*4);print("  peak ");print_num(peak*4);
    print("  pool ");print_num((limit-pool)>>10);print("\nRecycled pages ");print_num(reused);
    print("  denied ");print_num(blocked);print("  quarantine ");print_num(quarantine);putc('\n');
}
#endif
