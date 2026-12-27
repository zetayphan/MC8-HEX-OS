/* MC-8 ISO integration fixture for a Linux AMD64 host. Execute the kernel's
 * C entry with synthetic UEFI handoff data. This process stays unprivileged.
 * The only simulated privileged operations are the small startup subset
 * below. No real ports, descriptor tables, timers or page tables are used. */
#define _GNU_SOURCE
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <setjmp.h>
#include <signal.h>
#include <unistd.h>
#include <sys/mman.h>
#include <ucontext.h>
#include "../handoff.h"
#include "private_fixture.h"
static sigjmp_buf done;
static char record[32768];
static volatile sig_atomic_t used,started,bad,key;
#define TENS "1234567890"
#define HUNDRED TENS TENS TENS TENS TENS TENS TENS TENS TENS TENS
static const char *commands="!echo " HUNDRED HUNDRED HUNDRED "complete\n"
    "ecxo r9tokn{e[}}~h]\n!info\n!m12 test\n!m12 step 12\n!ai ask m14 node 511\n"
    "suite list\ncalc 3*32\nsuite studio\nstep\nsend lab\nsuite lab\nverify\nsend terminal\nsuite terminal\ncompute 12 + 9\nsuite nexus\nrun\neditor on\n<a>print(41);<s><\n>@console\nsuite omniverse\npause\nstep\nsuite lite\nq r h0 c01\ntemplate\ndoc script\nedit typed12\ndoc type\nprint(37)<a><c><s>@doc show\nsuite terminal\nv8 new demo\nv8 create hello\neditor type\n<v><\n>@editor show\n!appmem check\n!appmem test\n!appmem test\n!appmem trim\n!appmem check\n!appmem\n";
static unsigned pos;
static const char letters[]="1234567890-=qwertyuiopasdfghjklzxcvbnm \n+*!()";
static const unsigned char scans[]={2,3,4,5,6,7,8,9,10,11,12,13,
        16,17,18,19,20,21,22,23,24,25,30,31,32,33,34,35,36,37,38,
        44,45,46,47,48,49,50,0x39,0x1c,13,9,2,10,11};
static void nextkey(void){
    static int shift;
    if(shift==2){shift=0;key=0xaa;return;}
    if(!commands[pos])siglongjmp(done,1);
    /* Ctrl press and release, Escape and a semicolon for direct Nexus editing. */
    if(commands[pos]=='<'||commands[pos]=='>'||commands[pos]=='@'||commands[pos]==';'){
        char c=commands[pos++];key=c=='<'?0x1d:c=='>'?0x9d:c=='@'?1:39;return;
    }
    static int prefix;
    const char *markers="{}[]~";
    const unsigned char arrows[]={0x4b,0x4d,0x47,0x4f,0x53};
    for(unsigned j=0;markers[j];j++)if(markers[j]==commands[pos]){
        if(!prefix){prefix=1;key=0xe0;}
        else{prefix=0;key=arrows[j];pos++;}
        return;
    }
    unsigned i=0;
    while(letters[i]&&letters[i]!=commands[pos])i++;
    if(!letters[i])_exit(10);
    if(i>=sizeof scans-5&&!shift){shift=1;key=0x2a;return;}
    if(shift==1)shift=2;
    key=scans[i];pos++;
}
static volatile sig_atomic_t rtc;
/* Only a private memory buffer backs these ports. Exercise the actual
   16-bit data instructions in the kernel and route one sector at a time. */
static uint16_t media[72*1024*1024/2];
static unsigned drive_on,cmd,lba,index16,barrier;
static uint8_t ide[8];
static unsigned input(unsigned port){
    if(drive_on&&(port==0x1f7||port==0x3f6))return cmd?0x48:0x40;
    if(port==0x71){
        static const uint8_t v[12]={[0]=10,[2]=35,[4]=16,[7]=25,[8]=12,[9]=26,[11]=6};
        return rtc<12?v[rtc]:0;
    }
    if(port==0x3fd)return 0x20;
    if(port==0x21)return 0xe8;
    if(port==0x64)return key?1:0;
    if(port==0x60){int k=key;key=0;return k;}
    return 0;
}
static void output(unsigned port,unsigned c){
    if(drive_on&&port>=0x1f2&&port<=0x1f7){
        ide[port-0x1f0]=c;
        if(port==0x1f7){
            if(cmd)_exit(21);
            if(c==0xe7){barrier++;return;}
            if((c!=0x20&&c!=0x30)||ide[2]!=1||(ide[6]&240)!=224)_exit(22);
            lba=ide[3]|(ide[4]<<8)|(ide[5]<<16)|((ide[6]&15)<<24);
            if(lba>=sizeof media/512)_exit(23);
            cmd=c;index16=0;
        }
    }
    if(port==0x70)rtc=c&127;
    if(port==0x3f8&&used+1<(int)sizeof record&&((c>=32&&c<127)||c==10)){
        record[used]=c;used++;
    }
}
static void event(int sig,siginfo_t *si,void *context){
    (void)sig;(void)si;
    greg_t *r=((ucontext_t*)context)->uc_mcontext.gregs;
    uint8_t *p=(void*)r[REG_RIP];
    if((uintptr_t)p<0x200000||(uintptr_t)p>=RO_START)_exit(11);
    if(handle11(si,r))return;
    unsigned n=1,port=r[REG_RDX]&65535;
    switch(p[0]){
    case 0xfb:case 0xfa:break;
    case 0xf4:started=1;nextkey();break;
    case 0x66:
        if(!drive_on||port!=0x1f0||!cmd||index16>=256)goto fail;
        n=2;
        if(p[1]==0xed&&cmd==0x20)
            r[REG_RAX]=(r[REG_RAX]&~65535L)|media[256*lba+index16];
        else if(p[1]==0xef&&cmd==0x30)
            media[256*lba+index16]=(uint16_t)r[REG_RAX];
        else goto fail;
        if(++index16==256)cmd=0;
        break;
    case 0xe4:case 0xec:
        if(p[0]==0xe4){n=2;port=p[1];}
        r[REG_RAX]=(r[REG_RAX]&~255L)|input(port);break;
    case 0xe6:case 0xee:
        if(p[0]==0xe6){n=2;port=p[1];}
        output(port,r[REG_RAX]&255);break;
    case 0x0f:
        if(p[1]==1&&(p[2]==0x54||p[2]==0x5c)&&p[3]==0x24)n=5; /* fixture GDT/IDT */
        else if(p[1]==0&&p[2]==0xd8)n=3; /* task register */
        else if(p[1]==0x32){n=2;r[REG_RAX]=0x500;r[REG_RDX]=0;} /* simulated EFER */
        else if(p[1]==0x30)n=2;
        else goto fail;
        break;
    default:goto fail;
    }
    r[REG_RIP]+=n;return;
fail:
    bad=r[REG_RIP];siglongjmp(done,1);
}
static void *region(uintptr_t addr,size_t len){
    void *v=mmap((void*)addr,len,PROT_READ|PROT_WRITE,
                 MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0);
    assert(v==(void*)addr);return v;
}
static void run_entry(unsigned pass){
    pos=used=started=bad=key=0;memset(record,0,sizeof record);
    if(pass==1)commands="open calendar\nwin left\nopen calculator\nwin right\npaint hd\nbrush 1\nline 0 0 100 100\nwallphoto\nedit journal\ndoc add recovered r9 draft\nsession on\n!save\n";
    if(pass==2)commands="session\ndoc show\neditphoto\ndoc add second change\n!save\n";
    if(pass==3)commands="session\ndoc show\neditphoto\nwin list\n";

    alarm(150);
    init11(TRAP11,BSS_END);
    void *p=region(0x200000,0x2fe00000);
    uint32_t *graphics=region(0x100000000ULL,1024*768*4);
    FILE *iso=fopen("build/MC8_HEX_OS.iso","rb");
    assert(iso&&fseek(iso,25*2048,SEEK_SET)==0&&fread(p,LEN,1,iso)==1);
    fclose(iso);
    assert(!mprotect(p,RO_START-0x200000,PROT_READ|PROT_EXEC));
    assert(!mprotect((void*)RO_START,RO_END-RO_START,PROT_READ));
    struct info64 *mode=(void*)(uintptr_t)INFO_ADDR;
    *mode=(struct info64){.magic=EFI_MAGIC,.screen=0xe0000000,.width=1024,.height=768,.bits=32,
          .pitch=4096,.shift={16,8,0},.size={8,8,8},.count=1,.region={{0x18000000,0x18000000}}};
    struct sigaction act={0};
    act.sa_flags=SA_SIGINFO|SA_NODEFER;act.sa_sigaction=event;
    assert(!sigaction(SIGSEGV,&act,0));
    if(!sigsetjmp(done,1))((void(*)(unsigned))ENTRY)(1);
    signal(SIGSEGV,SIG_DFL);
    if(bad)fprintf(stderr,"Unhandled instruction or fault at %x\n",bad);
    if(getenv("SHOW_MC8"))puts(record);
    assert(!bad&&started&&graphics[0]&&graphics[99239]);
    if(pass){
        if(pass<=2&&(!strstr(record,"SAVED TO MC8 DISK")||barrier!=2*pass)){
            fprintf(stderr,"Missing commit in pass %u\n%s",pass,record);exit(25);
        }
        if(pass>=2&&(!strstr(record,"Restore on boot enabled")||!strstr(record,"recovered r9 draft")||!strstr(record,"RGB editing enabled"))){
            fprintf(stderr,"Missing restored draft in pass %u\n%s",pass,record);exit(26);
        }
        if(pass==3)assert(!strstr(record,"second change")&&strstr(record,"WINDOWS   5"));
    }else{
    const char *checks[]={"MC-8 HEX OS R17 / X86-64 LONG MODE / UEFI","\n" HUNDRED HUNDRED HUNDRED "complete\n","\nr9token\n","FOUR LEVEL PAGING","MC-8 NATIVE DESKTOP",
        "System Center / VXi11 / M14","PASS M14 REFERENCE VECTORS","VXi11 / M14 node","M14 node 511","C63   ","96\n","Hex Studio Pro X","Sent 512 cells to lab","Hex Lab X","PASS sums","Hex Terminal Pro X",
        "HEX Nexus X","Average: 5.5","Project file saved","Command mode","\n41\n","Omniverse X","Particles 256","HEX OS Lite","State 3  50.00%","2026-12-25 16:35:10 RTC","Completed 6","75.398","Script ready. Use editor type","Editing. Ctrl+S save","Editing. Ctrl+Enter run","print(37)","37  0x00000025","APP ISOLATION PASS 60 DENIALS","APP MAPS OK","denied 120  quarantine 0"};
    for(unsigned i=0;i<sizeof checks/sizeof *checks;i++){
        if(!strstr(record,checks[i])){fprintf(stderr,"%s\nMissing %s\n",record,checks[i]);exit(1);}
    }
    assert(!strstr(record,"HALTED")&&!strstr(record,"FAIL ")&&!strstr(record,"UNKNOWN COMMAND"));
    puts("PASS optical R17 M14 vectors, 12-step input and VXi11 inspection of node 511 channel 63");
    puts("PASS ISO kernel C entry, simulated UEFI handoff, framebuffer, polled PS/2 command sequence and COM1 output for all six applications");
    puts("PASS PS/2 Nexus Ctrl+A, source entry, Ctrl+S, Ctrl+Enter, Escape and output 41");
    puts("PASS PS/2 Lite direct input, Ctrl+A/C/S, Terminal script creation, Ctrl+V, Ctrl+Enter, result 37");
    puts("PASS long PS/2 input, Home, Left, Right, Delete, insertion and End");
    puts("PASS HXS survey, simulated real-time clock, evaluated HEX and report output");
    }
    assert(pages11&&denials11==(pass?0:120));finish11();
    assert(!munmap(p,0x2fe00000));
    assert(!munmap(graphics,1024*768*4));
}
int main(void){
    run_entry(0);
    drive_on=1;
    memcpy(media,"MC8-DATA-X7",12);
    run_entry(1);run_entry(2);
    /* Break the newer snapshot's checksum. After a fresh mapping the first
       generation and its five windows must be recovered. */
    media[66146*256+4]^=1;
    run_entry(3);
    puts("PASS ISO kernel IDE PIO, two commits, fresh memory, RGB canvas, draft and five-window auto-resume, damaged newer slot fallback");
    puts("Privileged instructions and device registers were simulated. No firmware or guest boot.");
    return 0;
}
