/* MC-8 Solo virtual board.
   One guest thread owns all R19 state. Host events cross a bounded SPSC ring.
   The keyboard and auxiliary device share the emulated controller byte. */
extern volatile uint64_t timer_ticks;
extern volatile int mx,my;
extern volatile U mb;
extern void mouse_irq(void);
#ifdef SOLO_HOST_TEST
extern OSABI void test_put_byte(B c);
extern OSABI void test_step(void);
#endif
#define LOW_LIMIT 0x18000000u
#define RAM_TOP 0x40000000u
#define PIXELS MAX_PIX18
static B *pages;
static H wake;
static Q start_ms,lastInput19;
static U stopping,backup_request,restarting,paused19;
static Q paused_time19;
int vm_suspend19(void){
    U on=__atomic_xor_fetch(&paused19,1,__ATOMIC_ACQ_REL);
    SetEvent(wake);return on;
}
static U output_pixels[PIXELS],frames[3][PIXELS];
static unsigned display18=(VM_W<<16)|VM_H;
static unsigned dims18[3]={(VM_W<<16)|VM_H,(VM_W<<16)|VM_H,(VM_W<<16)|VM_H};
void vm_size18(unsigned w,unsigned h){if(w&&h&&w<=1920&&h<=1080)display18=(w<<16)|h;}

static U frame_read=0,frame_exchange=1,frame_write=2,sequence,dirty_frame;
unsigned vm_dims18(void){return dims18[frame_read];}
static int clock_reg,ctl_mode;
static B ctl_status,ctl_byte,uart_mode;
typedef struct {int x,y,buttons,scan;} Input;
#define INPUT_SIZE 4096
static Input ring[INPUT_SIZE];
static U consumer,producer;
static B held_buttons;
static int inputs_waiting(void){
    return consumer!=__atomic_load_n(&producer,__ATOMIC_ACQUIRE);
}
static void submit(Input e){
    if(__atomic_load_n(&paused19,__ATOMIC_ACQUIRE))return;
    U i=__atomic_load_n(&producer,__ATOMIC_RELAXED);
    U n=(i+1)&(INPUT_SIZE-1);
    if(n==__atomic_load_n(&consumer,__ATOMIC_ACQUIRE))return;
    ring[i]=e;
    __atomic_store_n(&producer,n,__ATOMIC_RELEASE);
    SetEvent(wake);
}
void vm_key(B scan){submit((Input){.scan=scan});}
void vm_mouse(int x,int y,int buttons){
    if(x<0||y<0||x>=1920||y>=1080)return;
    submit((Input){x,y,buttons&7,0});
}
void vm_request_stop(void){__atomic_store_n(&stopping,1,__ATOMIC_RELEASE);SetEvent(wake);}
void vm_backup(void){__atomic_store_n(&backup_request,1,__ATOMIC_RELEASE);SetEvent(wake);}
void vm_restart(void){
    if(MessageBoxW(0,L"Restart MC-8? Any changes since your last disk save will be lost.",caption,0x10131)==1){
        restarting=1;vm_request_stop();
    }
}
void vm_fatal(void){
    stop_error(L"R17 Plus stopped during startup or hit a kernel fault. Your last committed disk is preserved.",disk_path);
}
void *vm_ram(void){return pages;}
void *vm_page(uint64_t physical){
    if(physical<LOW_LIMIT+PIXELS*4||physical>=RAM_TOP||physical&4095)return 0;
    B *addr=pages+(physical-LOW_LIMIT);
    return VirtualAlloc(addr,4096,0x1000,4)==addr?addr:0;
}
void *vm_scanout(void){return output_pixels;}
void vm_dirty(void){dirty_frame=1;}
/* The consumer and producer never own the same frame. The high bit of
   the shared slot tags a completed frame that the UI has yet to claim. */
void vm_publish(void){
    if(!dirty_frame)return;
    dirty_frame=0;
    U *dst=frames[frame_write],*src=output_pixels;
    dims18[frame_write]=display18;
    U n=(display18>>16)*(display18&65535);
    __asm__ volatile("rep movsl":"+D"(dst),"+S"(src),"+c"(n)::"memory");
    frame_write=__atomic_exchange_n(&frame_exchange,frame_write|4,__ATOMIC_ACQ_REL)&3;
    __atomic_add_fetch(&sequence,1,__ATOMIC_RELEASE);
}
U *vm_pixels(void){
    if(__atomic_load_n(&frame_exchange,__ATOMIC_ACQUIRE)&4)
        frame_read=__atomic_exchange_n(&frame_exchange,frame_read,__ATOMIC_ACQ_REL)&3;
    return frames[frame_read];
}
U vm_frame(void){return __atomic_load_n(&sequence,__ATOMIC_ACQUIRE);}
static B rtc_value(void){
    W t[8];GetSystemTime(t);
    switch(clock_reg){
    case 0:return (B)t[6];case 2:return (B)t[5];case 4:return (B)t[4];
    case 6:return (B)(t[2]+1);case 7:return (B)t[3];
    case 8:return (B)t[1];case 9:return (B)(t[0]%100);
    case 11:return 6; /* binary, 24 hour */
    default:return 0;
    }
}
B inb(W port){
    switch(port){
    case 0x60:ctl_status=0;return ctl_byte;
    case 0x64:return ctl_status;
    case 0x21:return 0xe8;
    case 0x71:return rtc_value();
    case 0x3fd:return 0x60;
    case 0x2fd:return 0xff; /* COM2 disconnected. */
    default:return 0;
    }
}
void outb(W port,B value){
    switch(port){
    case 0x64:
        if(value==0x20){ctl_status=1;ctl_byte=0x43;}
        if(value==0x60||value==0xd4)ctl_mode=value;
        break;
    case 0x60:
        if(ctl_mode==0xd4){ctl_status=33;ctl_byte=0xfa;}
        ctl_mode=0;break;
    case 0x70:clock_reg=value&127;break;
    case 0x3fb:uart_mode=value;break;
    case 0x3f8:
        /* No guest text is persisted outside X8. The host acceptance test
           collects the guest's serial output in its disposable process. */
#ifdef SOLO_HOST_TEST
        if(!(uart_mode&128))test_put_byte(value);
#endif
        break;
    }
}
static void auxiliary(B b){ctl_byte=b;ctl_status=33;mouse_irq();}
static int byte_step(int d){return d>127?127:d< -127?-127:d;}
static void send_mouse(Input e){
    if(e.x>=(int)(display18>>16))e.x=(display18>>16)-1;
    if(e.y>=(int)(display18&65535))e.y=(display18&65535)-1;
    /* Avoid pressing at intermediate coordinates when the pointer crosses
       the whole desktop between two Windows messages. */
    for(U i=0;i<17;i++){
        int dx=byte_step(e.x-mx),dy=byte_step(my-e.y);
        int last=(mx+dx==e.x&&my-dy==e.y);
        U flags=(last?(U)e.buttons:held_buttons)|8|(dx<0?16:0)|(dy<0?32:0);
        auxiliary((B)flags);auxiliary((B)dx);auxiliary((B)dy);
        if(last){held_buttons=e.buttons;return;}
    }
}
static void sync_clock(void){timer_ticks=(GetTickCount64()-start_ms)/10;}
int vm_poll(void){
    if(__atomic_exchange_n(&backup_request,0,__ATOMIC_ACQ_REL))save_backup();
    if(__atomic_load_n(&stopping,__ATOMIC_ACQUIRE))return 0;
    if(__atomic_load_n(&paused19,__ATOMIC_ACQUIRE)){
        paused_time19=GetTickCount64();
        vm_publish();
        while(__atomic_load_n(&paused19,__ATOMIC_ACQUIRE)){
            if(__atomic_load_n(&stopping,__ATOMIC_ACQUIRE))return 0;
            WaitForSingleObject(wake,100);
        }
        start_ms+=GetTickCount64()-paused_time19;
    }
    sync_clock();
    /* Coalesce movement while preserving every button transition and key. */
    if(!ctl_status&&inputs_waiting()){
        lastInput19=timer_ticks;
        U i=__atomic_load_n(&consumer,__ATOMIC_RELAXED);
        Input e=ring[i];i=(i+1)&(INPUT_SIZE-1);
        if(e.scan){ctl_status=1;ctl_byte=e.scan;}
        else{
            U last=__atomic_load_n(&producer,__ATOMIC_ACQUIRE);
            while(i!=last&&!ring[i].scan&&ring[i].buttons==e.buttons&&e.buttons==held_buttons){
                e=ring[i];i=(i+1)&(INPUT_SIZE-1);
            }
            send_mouse(e);
        }
        __atomic_store_n(&consumer,i,__ATOMIC_RELEASE);
    }
    return 1;
}
void vm_idle(void){
    vm_publish();
    U wait_ms=10;
#ifndef SOLO_HOST_TEST
    /* Mouse, keyboard and window commands explicitly signal wake. */
    extern unsigned resident_count(void),m12_hz17(void);extern uint64_t net_metric17(unsigned);
    if(inputs_waiting()||mb)lastInput19=timer_ticks;
    if(timer_ticks-lastInput19>150&&!resident_count()&&!m12_hz17()&&!net_metric17(0))
        wait_ms=24;
#endif
#ifdef SOLO_HOST_TEST
    test_step();
#endif
    if(!inputs_waiting()&&!__atomic_load_n(&stopping,__ATOMIC_ACQUIRE))
        WaitForSingleObject(wake,wait_ms);
    sync_clock();
}
/* A foreground ELF sleep is separate from a desktop idle. Input must stay
   queued until the task returns. Even with pending keys the clock must run. */
void vm_task_wait(void){
    WaitForSingleObject(wake,10);
    sync_clock();
}
/* The hosted guest changes permissions only inside its own aligned BSS.
   Read back Win32's effective page access independently of the domain table. */
struct vm_range_info {H base,allocation; U original,alignment; Q length; U state,access,type,padding;};
_Static_assert(sizeof(struct vm_range_info)==48,"Win64 MEMORY_BASIC_INFORMATION");
int vm_protect(void *start,uint64_t length,int open){
    U previous=0;
    return VirtualProtect(start,length,open?4u:1u,&previous)!=0;
}
int vm_perms(const void *ptr,uint64_t length,int open){
    uintptr_t from=(uintptr_t)ptr,end=from+length;
    if(end<=from)return 0;
    while(from<end){
        struct vm_range_info info={0};
        if(VirtualQuery((void *)from,&info,sizeof info)<sizeof info||info.state!=0x1000)return 0;
        if(open?(info.access!=4&&info.access!=8):info.access!=1)return 0;
        uintptr_t b=(uintptr_t)info.base,next=b+info.length;
        if(b>from||next<=from)return 0;
        from=next;
    }
    return 1;
}
int vm_trim(void){
#ifdef SOLO_HOST_TEST
    return 0;
#else
    return SetProcessWorkingSetSize((H)(uintptr_t)-1,(Q)-1,(Q)-1);
#endif
}
void *vm_trace_alloc19(unsigned bytes){return VirtualAlloc(0,bytes,0x3000,4);}
void vm_trace_free19(void *p){if(p)VirtualFree(p,0,0x8000);}
static unsigned policy19,graphics19,render19;
int provider_allowed19(void){return !(policy19&1);}
unsigned vm_policy19(unsigned n){if(n<4)policy19^=1u<<n;return policy19;}
unsigned vm_graphics19(unsigned n){
    if(n<2)__atomic_store_n(&graphics19,n,__ATOMIC_RELEASE);
    return __atomic_load_n(&graphics19,__ATOMIC_ACQUIRE)|(__atomic_load_n(&render19,__ATOMIC_ACQUIRE)<<1);
}
