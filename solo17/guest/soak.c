/* Guest-local regression workload. The event loop, never an IRQ, dispatches
 * each bounded sample. The extended path does not touch the live workspace,
 * ATA ports or app histories. A report is created only by an explicit save. */
#include "soak.h"
#include "kernel.h"
#include "exec.h"
#include "process.h"
#include "codec.h"
#include "m11.h"
#include "studio.h"
#include "vxi.h"
#include "calc.h"

enum {IDLE,RUNNING,FINISHED,HALTED,FAILED};
enum {SECOND=100,INTERVAL=10*SECOND,STALL=30*SECOND,PROBE_BYTES=4096};
/* The kernel provides this audit. Minimal service-only host harnesses
 * can omit it and will report zero completed audits. */
extern int mc8_memory_check(void) __attribute__((visibility("hidden")));
static struct soak_run {
    U64 audit_at;
    unsigned audits;
    U64 start,duration,next,finish,longest,prior,slowest;
    U64 bytes,packed,ambient,transient;
    unsigned samples,phase,extended,pairs,streams,checks,retained;
    const char *reason;
} run;
const char *soak_state(void){
    static const char *states[]={"IDLE","RUNNING","PASS","STOPPED","FAILED"};
    return states[run.phase];
}

/* Validate the previous sample's bytes before replacing them. This check
 * spans the idle interval as well as unrelated foreground activity. */
static volatile uint8_t sentinel[PROBE_BYTES];
static uint8_t pattern(unsigned seq,unsigned pos){
    uint32_t u=seq*0x9e3779b9u+pos*0x85ebca6bu;
    return (uint8_t)(u^(u>>11)^(u>>20));
}
static int intact(void){
    if(!run.retained)return 1;
    for(unsigned i=0;i<sizeof sentinel;i++)
        if(sentinel[i]!=pattern(run.retained,i))return 0;
    return 1;
}
static void retain(void){
    run.retained=run.samples;
    for(unsigned i=0;i<sizeof sentinel;i++)sentinel[i]=pattern(run.retained,i);
}

/* Build two independent user maps, touching both sides of the leaf table
 * boundary in both. No page is kept beyond the current sample. */
static const char *probe_maps(void){
    struct uproc proc[2]={0};
    unsigned count=0;
    const char *fail="PRIVATE MAP ALLOCATION";
    U64 base=allocated_pages;
    for(unsigned i=0;i<2;i++){
        if(!uinit(proc+i))goto cleanup;
        count++;
        for(unsigned j=511;j<=513;j++){
            if(!umap(proc+i,j,j==513?5:7))goto cleanup;
            uint8_t *data=uptr(proc+i,UBASE+j*4096,0);
            fail="PAGE ALIAS OR PERMISSIONS";
            if(!data||!!uptr(proc+i,UBASE+j*4096,1)!=(j!=513))goto cleanup;
            if(i&&data==uptr(proc,UBASE+j*4096,0))goto cleanup;
            fail="PAGE NOT CLEARED";
            for(unsigned k=0;k<4096;k++)if(data[k])goto cleanup;
            fail="PRIVATE MAP ALLOCATION";
        }
    }
    if(allocated_pages>=base&&allocated_pages-base>run.transient)
        run.transient=allocated_pages-base;
    fail="PAGE ALIAS OR PERMISSIONS";
    if(proc[0].p[0]==proc[1].p[0])goto cleanup;
    uint8_t data[128];
    unsigned boundary=UBASE+512*4096-64,protected=boundary+4096;
    for(unsigned i=0;i<2;i++){
        for(unsigned k=0;k<sizeof data;k++)data[k]=pattern(run.samples,k)^(i?255:0);
        if(!ucopy(proc+i,boundary,data,sizeof data,1))goto cleanup;
        if(ucopy(proc+i,protected,data,sizeof data,1))goto cleanup;
        /* A rejected copy must not have written its first half. */
        if(!ucopy(proc+i,protected,data,sizeof data,0))goto cleanup;
        for(unsigned k=0;k<sizeof data;k++)if(data[k])goto cleanup;
    }
    for(unsigned i=0;i<2;i++){
        if(!ucopy(proc+i,boundary,data,sizeof data,0))goto cleanup;
        for(unsigned k=0;k<sizeof data;k++)
            if(data[k]!=(pattern(run.samples,k)^(i?255:0)))goto cleanup;
    }
    fail=0;
cleanup:
    while(count)ufree(proc+--count);
    if(allocated_pages!=base)return "PRIVATE MAP PAGE IMBALANCE";
    if(!fail)run.pairs++;
    return fail;
}

static const char *probe_codec(void){
    static uint8_t src[PROBE_BYTES],compressed[PROBE_BYTES+640],decoded[PROBE_BYTES];
    unsigned size=run.samples%4?1+(run.samples*197u)%PROBE_BYTES:PROBE_BYTES;
    unsigned format=(run.samples-1)%3;
    for(unsigned i=0;i<size;i++)
        src[i]=run.samples&1?pattern(run.samples,i):(uint8_t)(i/64);
    int n=mc_deflate(src,size,compressed,sizeof compressed,format);
    if(n<=0||mc_inflate(compressed,n,decoded,size,format)!=(int)size)return "CODEC LENGTH";
    for(unsigned i=0;i<size;i++)if(src[i]!=decoded[i])return "CODEC DATA";
    if(format!=MC_RAW){
        compressed[n-(format==MC_GZIP?8:1)]^=1;
        if(mc_inflate(compressed,n,decoded,size,format)>=0)return "CODEC CHECKSUM";
        run.checks++;
    }
    run.streams++;run.bytes+=size;run.packed+=n;
    return 0;
}
void soak_step(void){
    if(run.phase!=RUNNING)return;
    U64 now=timer_ticks,elapsed=now-run.start;
    U64 gap=now-run.prior;
    if(elapsed<run.next&&gap<=STALL)return;
    U64 pages=allocated_pages;
    if(pages>run.ambient)run.ambient=pages;
    if(gap>run.longest)run.longest=gap;
    run.prior=now;
    run.samples++;
    /* Compare page counts within a sample. Other tasks may legitimately
       hold or release pages between samples. */
    const char *reason=gap>STALL?"GAP OVER 30 SECONDS":
        run.extended&&!intact()?"RETAINED DATA":
        !native_probe()?"ELF64":allocated_pages!=pages?"PAGE IMBALANCE":
        !vxi_test()?"VXI8":!studio_test()?"STUDIO":!m11_test()?"M11":
        !calc_test()?"PROCEDURES":0;
    if(!reason&&run.extended)reason=probe_maps();
    if(!reason&&run.extended)reason=probe_codec();
    if(!reason&&run.extended&&mc8_memory_check&&
       (elapsed>=run.audit_at||elapsed>=run.duration)){
        if(!mc8_memory_check())reason="APPLICATION MEMORY AUDIT";
        else{run.audits++;run.audit_at=elapsed+60*SECOND;}
    }
    if(!reason&&run.extended)retain();
    if(!reason&&allocated_pages!=pages)reason="PAGE IMBALANCE";
    run.finish=timer_ticks;
    U64 took=run.finish-now;
    if(took>run.slowest)run.slowest=took;
    if(!reason&&took>STALL)reason="PROBE OVER 30 SECONDS";
    if(reason){run.phase=FAILED;run.reason=reason;return;}
    if(elapsed>=run.duration){run.phase=FINISHED;return;}
    run.next=elapsed+INTERVAL;
    if(run.next>run.duration)run.next=run.duration;
}

static char report[768];
static unsigned n;
static void append(const char *s){
    while(*s && n+1<sizeof report)report[n++]=*s++;
    report[n]=0;
}
static void number(U64 x){
    char b[22];unsigned i=21;b[i]=0;
    do{b[--i]='0'+x%10;x/=10;}while(x);
    append(b+i);
}
static void status(void){
    n=0;
    append("SOAK ");append(soak_state());append("\n");
    if(!run.phase)return;
    U64 end=run.phase==RUNNING?timer_ticks:run.finish;
    append("GUEST SECONDS ");number((end-run.start)/SECOND);
    append(" / ");number(run.duration/SECOND);
    append("\nSAMPLES ");number(run.samples);
    append("   LONGEST GAP (TICKS) ");number(run.longest);
    append("\nELF64  PAGES  VXI8  STUDIO  M12  MATH\n");
    if(run.extended){
        append("EXTENDED  MAP PAIRS ");number(run.pairs);
        append("   STREAMS ");number(run.streams);
        append("   BAD CHECKSUMS REJECTED ");number(run.checks);
        append("\nSOURCE BYTES ");number(run.bytes);
        append("   ENCODED BYTES ");number(run.packed);
        append("\nMAX PAGES AT ENTRY ");number(run.ambient);
        append("   MAP PAGES AT PEAK ");number(run.transient);
        append("\nLONGEST PROBE (TICKS) ");number(run.slowest);
        append("   MEMORY AUDITS ");number(run.audits);
        append("   PATTERN BYTES ");number(sizeof sentinel);append("\n");
    }
    if(run.reason){append("FIRST FAILURE  ");append(run.reason);append("\n");}
}
static int prefix(const char *s,const char *key){
    while(*key)if(*s++!=*key++)return 0;
    return 1;
}
void soak_command(const char *s){
    int extended=prefix(s,"extended ");
    if(extended||prefix(s,"start ")){
        if(run.phase==RUNNING){print("SOAK ALREADY RUNNING\n");return;}
        unsigned minutes=0,limit=extended?10080:1440;
        for(s+=extended?9:6;*s;s++){
            if(*s<'0'||*s>'9'||minutes>limit/10)goto usage;
            minutes=minutes*10+(*s-'0');
        }
        if(!minutes||minutes>limit)goto usage;
        run=(struct soak_run){0};
        run.extended=extended;run.start=run.prior=timer_ticks;
        run.duration=6000ULL*minutes;run.phase=RUNNING;
        soak_step();
    }else if(str_eq(s,"stop")){
        if(run.phase==RUNNING){
            run.finish=timer_ticks;run.phase=HALTED;
            if(run.extended&&!intact()){run.reason="RETAINED DATA";run.phase=FAILED;}
        }
    }else if(prefix(s,"save ")){
        const char *name=s+5;
        if(!run.phase){print("NO SOAK REPORT\n");return;}
        if(!ram_path(name)||ram_index(name)>=0){print("USE A NEW VALID FILENAME\n");return;}
        status();
        if(!ram_binary(name,(const uint8_t *)report,n)){print("RAM FS FULL\n");return;}
        struct mc_ramfile *f=&ramfiles[ram_index(name)];
        f->data[n]=0;f->binary=0;
        print("SOAK REPORT IN RAM. USE SAVE TO COMMIT.\n");return;
    }else if(*s&&!str_eq(s,"status"))goto usage;
    status();print(report);return;
usage:
    print("soak start MINUTES (1-1440)   soak extended MINUTES (1-10080)\n"
          "soak status   soak stop   soak save FILE\n");
}
