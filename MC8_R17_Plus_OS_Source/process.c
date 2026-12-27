#include "windows.h"
#include "appspace.h"
#include "video.h"
#include "lab.h"
#include "m11.h"
#include "kernel.h"
#include "shell.h"
#include "process.h"

#include "desktop.h"
#include "exec.h"
#include "storage.h"

#include "interrupts.h"
extern void timer_irq(void),keyboard_irq(void),mouse_irq(void);
extern unsigned user_syscall(uint32_t *);
static uint64_t ugdt[8] __attribute__((aligned(16)))={
    0,0x00af9b000000ffffULL,0x00cf93000000ffffULL,
    0x00cffb000000ffffULL,0x00cff3000000ffffULL,0x00affb000000ffffULL
};
struct task_state {
    uint32_t reserved;
    uint64_t rsp[3],reserved1,ist[7],reserved2;
    uint16_t pad,iomap;
} __attribute__((packed));
_Static_assert(sizeof(struct task_state)==104,"TSS64");
_Static_assert(sizeof(struct idt_entry)==16 && sizeof(struct idtr)==10,"IDT64");
static struct task_state tss;
static uint8_t trap_stack[32768] __attribute__((aligned(16)));
static uint8_t irq_stack13[65536] __attribute__((aligned(16)));
static uint8_t double_stack[16384] __attribute__((aligned(16)));
volatile unsigned user_active;
unsigned uresult,ucalls,urejected;
enum { FRAME_WORDS=27, FOREGROUND_TICKS=50, PAUSED=7 };
uint64_t *user_frame;
uint8_t *user_fpu;
static unsigned timesliced,foreground_start,voluntary;
void user_init(void){
    uint64_t b=(uintptr_t)&tss;
    ugdt[6]=103ULL|((b&0xffffff)<<16)|(0x89ULL<<40)|(((b>>24)&255)<<56);
    ugdt[7]=b>>32;
    tss.rsp[0]=(uintptr_t)(trap_stack+sizeof trap_stack);
    tss.ist[0]=(uintptr_t)(double_stack+sizeof double_stack);
    tss.ist[1]=(uintptr_t)(irq_stack13+sizeof irq_stack13);
    tss.iomap=sizeof tss;
    struct idtr g={sizeof ugdt-1,(uintptr_t)ugdt};
    __asm__ volatile("lgdt %0; mov $0x30,%%ax; ltr %%ax"::"m"(g):"rax","memory");
    idt[8].zero=1;
    set_gate(0x80,user_syscall_trap);idt[0x80].flags=0xee;
}
static void start_frame(const struct uproc *p,uint64_t *f){
    for(unsigned i=0;i<FRAME_WORDS;i++)f[i]=i<4?0x23:0;
    f[22]=p->entry;f[23]=p->native64?0x2b:0x1b;
    f[24]=0x202;f[25]=p->sp;f[26]=0x23;
}
static unsigned dispatch(struct uproc *p,uint64_t *frame,unsigned one_tick){
    uint64_t flags;
    __asm__ volatile("pushfq; popq %0; cli":"=r"(flags)::"memory");
    active_proc=p;timesliced=one_tick;user_frame=frame;user_fpu=p->fpu;
    uresult=voluntary=0;user_active=1;
    user_enter(uphys(p->p[0]));
    user_active=0;active_proc=0;user_frame=0;user_fpu=0;
    __asm__ volatile("pushq %0; popfq"::"r"(flags):"memory","cc");
    return uresult;
}
static unsigned pause_for(unsigned delay){
    active_proc->wake=(uint32_t)timer_ticks+delay;
    uresult=PAUSED;return 1;
}
unsigned user_pause(uint32_t *r,unsigned delay){
    unsigned elapsed=(uint32_t)timer_ticks-foreground_start;
    if(delay>6000||(!timesliced && elapsed+delay>=FOREGROUND_TICKS)){
        r[7]=~0u;return 0;
    }
    r[7]=0;voluntary=1;
    return pause_for(delay);
}
/* Interrupts run with IF clear. A ring 0 failure never looks like a user exit. */
unsigned trap_handle(uint64_t *f,uint64_t addr){
    const struct fault_frame *err=(void *)&f[20];
    int user=(f[23]&3)==3 && user_active;
#ifdef MC8_R11
    if(!user&&f[20]==14&&(f[23]&3)==0&&app11_fault(addr,f[21],f))return 0;
#endif
    switch(f[20]){
    case 33:keyboard_irq();return 0;
    case 36:serial_irq();return 0;
    case 39:pic_irq7();return 0;
    case 44:mouse_irq();return 0;
    case 47:pic_irq15();return 0;
    case 32:
        timer_irq();
        if(!user)return 0;
        if(!timesliced){
            if((uint32_t)timer_ticks-foreground_start<FOREGROUND_TICKS)return 0;
            uresult=3;return 1;
        }
        pause_for(0);break;
    case 128:{
        if(!user)kernel_panic(err,addr);
        /* MC-8 app buffers stay inside the low 4 MiB user aperture. */
        uint32_t r[8];for(unsigned i=0;i<8;i++)r[i]=(uint32_t)f[i+4];
        unsigned op=r[7];
        if((op==11 && (f[8]>>32 || f[10]>>32)) ||
           ((op==5 || op==6) && (f[8]>>32))){f[11]=0xffffffff;return 0;}
        unsigned leave=user_syscall(r);
        f[11]=r[7];
        if(op==7){f[9]=r[5];f[10]=r[6];}
        if(!leave)return 0;
        break;
    }
    default:
        if(!user || f[20]==8 || f[20]==18)kernel_panic(err,addr);
        record_user_fault(err,addr);
        uresult=f[20]==14 && (f[21]&7)==5 && addr==0x200000 ? 2:5;
        return 1;
    }
    if(uresult==PAUSED)for(unsigned i=0;i<FRAME_WORDS;i++)user_frame[i]=f[i];
    return 1;
}

static int sleeping(const struct uproc *p) {
    return (int32_t)((uint32_t)timer_ticks-p->wake)<0;
}

static unsigned foreground(struct uproc *p, int share) {
    uint64_t frame[FRAME_WORDS];
    start_frame(p,frame);
    foreground_start=(uint32_t)timer_ticks;
    for (;;) {
        unsigned result=dispatch(p,frame,0);
        if (result!=PAUSED) return result;
        /* A yielded foreground app releases the CPU to a runnable resident.
           During a sleep, service residents again on subsequent PIT ticks. */
        do {
            if (share) resident_step();
            if ((uint32_t)timer_ticks-foreground_start>=FOREGROUND_TICKS)
                return (uresult=3);
            if (sleeping(p)) __asm__ volatile("sti; hlt":::"memory");
        } while (sleeping(p));
    }
}

unsigned urun(struct uproc *p) { return foreground(p,1); }

extern const uint8_t abi_probe[],abi_end[],yield_probe[],yield_end[],batch_probe[],batch_end[];

/* A genuine INT 80 test. Reuse a file when the table is full. Otherwise
   create a temporary in-memory fixture containing an embedded zero byte. */
static void abi_test(void) {
    struct uproc p={0};
    unsigned before=allocated_pages;
    int ok=0;
    if (umake(&p,abi_probe,(uintptr_t)abi_end-(uintptr_t)abi_probe)) {
        unsigned i=0;
        while (i<MC_FILES && ramfiles[i].used) ++i;
        int temporary=i<MC_FILES && ram_index("abi.test")<0;
        if (!temporary) {
            i=0;
            while (i<MC_FILES && !ramfiles[i].used) ++i;
        }
        struct mc_ramfile *file=&ramfiles[i];
        if (temporary) {
            const char name[]="abi.test";
            for (unsigned j=0;j<sizeof name;++j) file->name[j]=name[j];
            file->used=1; file->binary=1; file->length=4;
            file->data[0]='A'; file->data[1]='B'; file->data[2]=0; file->data[3]='C';
        }
        uint8_t *data=p.p[3];
        uint32_t *out=p.p[3];
        for (unsigned j=0;j<MC_NAME;++j) data[256+j]=file->name[j];
        unsigned n=file->length ? file->length-1 : 0;
        if (n>4) n=4;
        unsigned start=(uint32_t)timer_ticks;
        /* Do not run unrelated apps while the temporary file is visible. */
        unsigned mark=shell_mark_input();
        unsigned result=foreground(&p,0);
        /* A self-test must not eat a key queued for the user's next app. */
        shell_restore_input(mark);
        ok=result==1 && p.exit_code==0x89abcdef &&
            (uint32_t)timer_ticks-start>=2 && (out[0]==~0u || out[0]<128) &&
            out[1]==n && out[2]==~0u && out[3]==~0u && out[4]==0 &&
            out[5]==~0u && out[6]==1;
        for (unsigned j=0;j<n;++j)
            if (data[32+j]!=(uint8_t)file->data[1+j]) ok=0;
        if (temporary) {
            file->used=file->binary=file->length=0;
            for (unsigned j=0;j<sizeof("abi.test");++j) file->name[j]=0;
            for (unsigned j=0;j<4;++j) file->data[j]=0;
        }
        ufree(&p);
    }
    check(APPS,ok && before==allocated_pages,"RING3 APP SYSCALLS");
}

/* Two independent resumable processes load different ST(0) values, yield
   while both are live, then store their own value after resumption. */
static void x87_test(void) {
    struct uproc p[2]={0};
    uint64_t f[2][FRAME_WORDS];
    unsigned before=allocated_pages;
    int ok=1;
    for (unsigned i=0;i<2 && ok;++i) {
        if (!umake(&p[i],yield_probe,(uintptr_t)yield_end-(uintptr_t)yield_probe)) {
            ok=0;
            break;
        }
        start_frame(&p[i],f[i]);
        uint32_t *data=p[i].p[3];
        data[1]=51+100*i;
        data[3]=~0u;
        unsigned r=0;
        for (unsigned tries=0;tries<8;++tries) {
            r=dispatch(&p[i],f[i],1);
            if (r!=PAUSED || voluntary) break;
        }
        ok=(r==PAUSED && voluntary);
    }
    for (unsigned i=0;i<2 && ok;++i) {
        unsigned r=PAUSED;
        for (unsigned tries=0;tries<8 && r==PAUSED;++tries)
            r=dispatch(&p[i],f[i],1);
        uint32_t *data=p[i].p[3];
        ok=(r==1 && p[i].exit_code==42 && data[2]==51+100*i && data[3]==0);
    }
    for (unsigned i=0;i<2;++i) ufree(&p[i]);
    check(VM,ok && before==allocated_pages,"RESIDENT X87 AND YIELD");
}

/* Preempt the batch jobs through the same return path as resident jobs.
   Every job loads a different x87 value only once, then stores ST(0)
   without popping it in a tight loop across four time slices. */
static struct uproc jobs[X1_MAX];
static uint64_t frames[X1_MAX][FRAME_WORDS];
void batch16(unsigned n) {
    if (n<2 || n>X1_MAX) return;
    unsigned before=allocated_pages,made=0,slices=0,ran=0,values=0;
    for (;made<n;++made) {
        struct uproc *p=&jobs[made];
        if (!umake(p,batch_probe,(uintptr_t)batch_end-(uintptr_t)batch_probe)) break;
        ((uint32_t *)p->p[3])[1]=0x2000+made;
        start_frame(p,frames[made]);
    }
    if (made==n) {
        for (;slices<4*n;++slices) {
            unsigned i=slices%n;
            if (dispatch(&jobs[i],frames[i],1)!=PAUSED || voluntary) break;
        }
    }
    for (unsigned i=0;i<made;++i) {
        const uint32_t *data=jobs[i].p[3];
        if (data[0]) ++ran;
        if (data[2]==0x2000+i) ++values;
        ufree(&jobs[i]);
    }
    print("PIT SLICES: "); print_num(slices);
    print("\nTASKS RAN: "); print_num(ran); print("/"); print_num(n); print("\n");
    check(VM,slices==4*n && ran==n,"PREEMPTION");
    check(VM,slices==4*n && values==n,"BATCH X87 ISOLATION");
    check(VM,allocated_pages==before,"SCHEDULER PAGE BALANCE");
}

struct resident {
    struct uproc p;
    uint64_t frame[FRAME_WORDS];
    unsigned live,ticks,pid,window,output,paused;
};
static struct resident residents[RES_MAX];
static unsigned nextpid=1,cursor;
unsigned resident_count(void) {
    unsigned count=0;
    for (unsigned i=0;i<RES_MAX;++i) count+=residents[i].live;
    return count;
}
unsigned resident_slices(void) {
    unsigned total=0;
    for (unsigned i=0;i<RES_MAX;++i) if (residents[i].live) total+=residents[i].ticks;
    return total;
}
/* F5 controls only user-mode residents. The caller and scheduler run
   on the same serialized kernel loop. Commands never target the kernel. */
unsigned job18(unsigned row,unsigned *ticks,int *paused,int op){
    for(unsigned i=0;i<RES_MAX;i++){
        struct resident *r=residents+i;
        if(!r->live||row--)continue;
        if(op==1)r->paused=!r->paused;
        if(op==2){ufree(&r->p);r->live=0;}
        *ticks=r->ticks;*paused=r->paused;return r->pid;
    }
    *ticks=0;*paused=0;return 0;
}
void resident_stop(void) {
    for (unsigned i=0;i<RES_MAX;++i) if (residents[i].live) {
        ufree(&residents[i].p); residents[i].live=0;
    }
    print("ALL RESIDENTS STOPPED\n");
}
void wm_close_job(unsigned id){
    for(unsigned i=0;i<RES_MAX;i++)if(residents[i].live && residents[i].window==id){
        ufree(&residents[i].p);residents[i].live=0;
    }
}
void resident_start(const char *name){resident_window(name,0);}
void resident_window(const char *name,unsigned id) {
    unsigned k=0;
    while (k<RES_MAX && residents[k].live) ++k;
    if (k==RES_MAX) { print("PROCESS TABLE FULL\n"); return; }
    static uint8_t b[MC_DATA];
    int n=ram_bytes(name,b,sizeof b);
    struct resident *job=&residents[k];
    if (n<=0 || !elf_load(b,(unsigned)n,&job->p)) { print("ELF REJECTED\n"); return; }
    start_frame(&job->p,job->frame);
    job->window=id;job->output=0;job->ticks=0; job->pid=nextpid++; job->live=1;job->paused=0;
    m11_event(5,0,M11_Q/4);
    print("RESIDENT PID: "); print_num(job->pid); print("\n");
}
void resident_step(void) {
    static uint32_t last;
    if (last==(uint32_t)timer_ticks) return;
    for (unsigned j=0;j<RES_MAX;j++) {
        unsigned k=cursor++%RES_MAX;
        struct resident *job=&residents[k];
        if (!job->live || job->paused || sleeping(&job->p)) continue;
        unsigned prior=desktop_session, prior_out=desktop_output;
        unsigned sink=wm_output(job->window);
        desktop_session=!!job->window;desktop_output=job->output;
        unsigned r=dispatch(&job->p,job->frame,1);
        job->output=desktop_output;desktop_session=prior;desktop_output=prior_out;
        last=(uint32_t)timer_ticks;
        job->ticks++;
        m11_event(6+(k%18),0,r==PAUSED?1024:-1024);
        if (r!=PAUSED) {
            print("PID: "); print_num(job->pid);
            if (r==1) { print(" EXIT: "); print_num(job->p.exit_code); }
            else print(" FAULT");
            print("\n");
            ufree(&job->p);
            job->live=0;
        }
        wm_output(sink);
        break;
    }
}
void resident_status(void) {
    for (unsigned i=0;i<RES_MAX;i++) if (residents[i].live) {
        print("PID: "); print_num(residents[i].pid);
        print(" SLICES: "); print_num(residents[i].ticks);
        if(residents[i].window){print(" WINDOW: ");print_num(residents[i].window);print(" OUTPUT: ");print_num(residents[i].output);}
        print(residents[i].paused?" PAUSED\n":sleeping(&residents[i].p)?" SLEEPING\n":"\n");
    }
    if (!resident_count()) print("NO RESIDENT JOBS\n");
}
void user_test(void){
 /* Store private value, request scalar syscall, exit with returned value. */
 static const uint8_t good[]={0xc7,0x05,0x00,0x10,0x00,0x40,0x15,0,0,0,0xb8,1,0,0,0,0xcd,0x80,0x89,0xc3,0xb8,2,0,0,0,0xcd,0x80,0xeb,0xfe};
 static const uint8_t bad[]={0xa1,0x00,0x00,0x20,0x00,0xeb,0xfe};
 static const uint8_t loop[]={0xeb,0xfe};
 struct uproc a={0},b={0};unsigned ok=0;
 if(!umake(&a,good,sizeof good)){check(VM,FAILED,"USER ALLOCATION");return;}
 if(!umake(&b,bad,sizeof bad)){ufree(&a);check(VM,FAILED,"USER ALLOCATION");return;}
 ok+=check(VM,urun(&a)==1 && a.exit_code==21,"RING3 SYSCALL EXIT");
 ok+=check(VM,*(uint32_t*)a.p[3]==0x15 && *(uint32_t*)b.p[3]==0 && a.p[3]!=b.p[3],"PRIVATE DATA MAPPING");
 ok+=check(VM,urun(&b)==2,"SUPERVISOR ACCESS FAULT");
 ((uint8_t*)b.p[2])[0]=loop[0];((uint8_t*)b.p[2])[1]=loop[1];
 ok+=check(VM,urun(&b)==3,"TIMER TIMEOUT");
 ufree(&a);ufree(&b);check(VM,ok==4,"USER SUBSYSTEM");print("USER CHECKS PASSED: ");print_num(ok);print("/4\n");
 abi_test();
 x87_test();
}



void resident_pid(const char *s,int kill){unsigned pid=0;if(!*s)return;while(*s){if(*s<'0'||*s>'9'||pid>429496729u)return;unsigned d=*s++-'0';if(pid==429496729u&&d>5)return;pid=pid*10+d;}for(unsigned i=0;i<RES_MAX;i++)if(residents[i].live&&residents[i].pid==pid){if(kill){ufree(&residents[i].p);residents[i].live=0;print("STOPPED\n");}else{for(unsigned j=0;j<1024;j++)if(uptr(&residents[i].p,UBASE+j*4096,0)){print("VA: ");print_num(UBASE+j*4096);print(uptr(&residents[i].p,UBASE+j*4096,1)?" RW\n":" RO\n");}}return;}print("PID NOT FOUND\n");}
void selftest_all(void){unsigned before=allocated_pages;U64 pa=0;print("SELFTEST BEGIN\n");check(CORE,!screen_bits?SKIPPED:(fb&&fb->width&&fb->height?PASSED:FAILED),"DISPLAY");check(CORE,usable_kib&&region_count,"MEMORY MAP");check(VM,(read_cr0()&0x80010000u)==0x80010000u&&!translate(0,&pa)&&(pte((uintptr_t)__text_start)&3)==1,"PAGING");user_test();batch16(32);native_test();apptest17();elf_test();extended_test();desktop_test();hardening_test();check(VM,before==allocated_pages,"PAGE BALANCE");check(DEVICES,mouse_ready?PASSED:SKIPPED,"MOUSE INITIALIZATION");check(DEVICES,mouse_irqs?PASSED:SKIPPED,"IRQ12 - MOVE MOUSE");check(DEVICES,serial_ready?PASSED:SKIPPED,"SERIAL DETECTED");check(DEVICES,diskready?PASSED:SKIPPED,"OPTIONAL DATA DISK");print("KERNEL CHECKS COMPLETE\n");}

void resident_demo(void) {
    extern const uint8_t pulse_image[],pulse_end[];
    if(ram_binary("apps/pulse.elf",pulse_image,(uintptr_t)pulse_end-(uintptr_t)pulse_image))
        print("ELF64 PULSE INSTALLED\n");

    static const uint8_t image[]={
        127,69,76,70,1,1,1,0,0,0,0,0,0,0,0,0,2,0,3,0,1,0,0,0,0,0,0,64,
        52,0,0,0,0,0,0,0,0,0,0,0,52,0,32,0,1,0,0,0,0,0,0,0,
        1,0,0,0,84,0,0,0,0,0,0,64,0,0,0,64,8,0,0,0,8,0,0,0,
        5,0,0,0,1,0,0,0,0xff,0x05,0,0x10,0,0x40,0xeb,0xf8
    };
    if (ram_index("apps/loop.elf")>=0) print("RESIDENT DEMO ALREADY PRESENT\n");
    else print(ram_binary("apps/loop.elf",image,sizeof image)?
        "RESIDENT DEMO INSTALLED\n":"RESIDENT DEMO INSTALL FAILED\n");
}
