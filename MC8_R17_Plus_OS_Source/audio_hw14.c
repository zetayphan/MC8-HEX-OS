/* Native MC-8 R14 PCI audio. Single owner in the desktop loop, no audio
   interrupts. The low kernel BSS is identity mapped and physically contiguous.
   Both hardware engines use the same pair of stereo S16 DMA rings. */
#include "audio_hw14.h"
#include <stddef.h>
extern volatile uint64_t timer_ticks;
extern void *audio_hda_map14(uint64_t);
enum { HDA=1, AC97=2, OUT=0, IN=1, PERIOD=480, H_SLOTS=64, A_SLOTS=32,
       FRAME_BYTES=4, BLOCK=FRAME_BYTES*PERIOD, LOOKAHEAD=PERIOD*8 };
typedef struct {uint64_t address;uint32_t length,flags;} Hbd;
typedef struct {uint32_t address,words;} Abd;
_Static_assert(sizeof(Hbd)==16 && sizeof(Abd)==8 && !(BLOCK%128),"DMA packing");
static struct {
    volatile int16_t samples[2][H_SLOTS*PERIOD][2];
    Hbd h[2][H_SLOTS];
    Abd a[2][A_SLOTS];
} ring __attribute__((aligned(4096)));
typedef struct {
    unsigned descriptor; /* stream descriptor offset in HDA or box in AC97 */
    unsigned cursor; /* last hardware frame index, modulo ring length */
    unsigned queued; /* output queued or input ready in frames */
    uint64_t polled,progress;
    int started,failed;
} Stream;
static struct {
    unsigned kind,pci,previous,size;
    unsigned mixer,bus;
    volatile uint8_t *mmio;
    unsigned codec,group;
    int capture,capture_possible;
    Stream s[2];
} hw;
static const char *name="Audio off", *mic="Input off";
#ifndef AUDIO14_FAKE
static int privileged(void){
    uint16_t cs;__asm__ volatile("mov %%cs,%0":"=r"(cs));return !(cs&3);
}
#define PIO(bits,type,op) \
static inline type pin##bits(uint16_t port){type v; \
 __asm__ volatile("in" op " %1,%0":"=a"(v):"d"(port):"memory");return v;} \
static inline void pout##bits(uint16_t port,type v){ \
 __asm__ volatile("out" op " %0,%1"::"a"(v),"d"(port):"memory");}
PIO(8,uint8_t,"b")
PIO(16,uint16_t,"w")
PIO(32,uint32_t,"l")
#undef PIO
#define MMIO(bits,type) \
static inline type mread##bits(unsigned off){return *(volatile type*)(hw.mmio+off);} \
static inline void mwrite##bits(unsigned off,type v){*(volatile type*)(hw.mmio+off)=v;}
MMIO(8,uint8_t)
MMIO(16,uint16_t)
MMIO(32,uint32_t)
#undef MMIO
/* A bounded delay for link reset. Prefer the architectural TSC calibration;
   otherwise a conservative estimate, with a hard instruction bound. */
static uint64_t clock14(void){
    unsigned lo,hi;
    __asm__ volatile("lfence; rdtsc":"=a"(lo),"=d"(hi)::"memory");
    return (uint64_t)hi<<32|lo;
}
static void settle(unsigned us){
    unsigned a,b,c,d;uint64_t mhz=6000;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0u),"c"(0u));
    if(a>=0x15){
        __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(0x15u),"c"(0u));
        if(a&&b&&c)mhz=((uint64_t)c*b/a+999999)/1000000;
    }
    uint64_t first=clock14();
    for(unsigned i=0;i<us*512u&&clock14()-first<us*mhz;i++)__asm__ volatile("pause");
}
#endif
static void fence(void){__asm__ volatile("mfence":::"memory");}
static uint32_t cfg(unsigned id,unsigned off){pout32(0xcf8,id|off);return pin32(0xcfc);}
static void command(unsigned bits){pout32(0xcf8,hw.pci|4);pout16(0xcfc,bits);}
static void silence(unsigned dir,unsigned from,unsigned count){
    while(count--){
        ring.samples[dir][from][0]=0;ring.samples[dir][from][1]=0;
        if(++from==hw.size)from=0;
    }
}
static void descriptors(void){
    for(unsigned d=0;d<2;d++){
        silence(d,0,hw.size);
        for(unsigned i=0;i<H_SLOTS;i++){
            uintptr_t p=(uintptr_t)&ring.samples[d][PERIOD*i][0];
            ring.h[d][i]=(Hbd){p,BLOCK,0};
            if(i<A_SLOTS)ring.a[d][i]=(Abd){(uint32_t)p,PERIOD*2};
        }
    }
    fence();
}
#include "audio_hw14_ac97.inc"
#include "audio_hw14_hda.inc"

static void shutdown_board(void){
    if(hw.kind==HDA&&hw.mmio)h_stop();
    if(hw.kind==AC97&&hw.bus)a_stop();
    /* Revoke bus mastering before releasing or reassigning shared rings. */
    if(hw.pci)command(hw.previous&~4u);
    if(hw.capture)silence(IN,0,hw.size);
    hw=(__typeof__(hw)){0};
}
void ah14_close(void){
    shutdown_board();
    mic="Input off";name="Audio off";
}
static int try_card(unsigned id,unsigned kind){
    uint32_t bar=cfg(id,0x10),bar1=cfg(id,0x14);
    unsigned bits=kind==HDA?6:5;
    uint64_t address=bar&~15u;
    if(kind==HDA){
        if((bar&7)==4)address|=(uint64_t)bar1<<32;
        else if(bar&7)return 0;
        if(!address||(address&16383))return 0;
    }else{
        if((bar&0xff)!=1||(bar1&0x3f)!=1||bar<0x101||bar>0xff01||bar1<0x101||bar1>0xffc1)return 0;
    }
    hw.pci=id;hw.previous=cfg(id,4)&65535;
    command(hw.previous|bits);
    if((cfg(id,4)&bits)!=bits){command(hw.previous);hw.pci=0;return 0;}
    hw.kind=kind;hw.size=PERIOD*(kind==HDA?H_SLOTS:A_SLOTS);
    if(kind==HDA){
        hw.mmio=audio_hda_map14(address);
        if(!hw.mmio||!h_init()){shutdown_board();name="HDA codec or BAR unavailable";return 0;}
        name="Intel HD Audio / 48 kHz";
    }else{
        hw.mixer=bar&~3u;hw.bus=bar1&~3u;
        if(!a_init()){shutdown_board();name="AC97 codec unavailable";return 0;}
        name="Intel ICH AC97 / 48 kHz";
    }
    mic=hw.capture_possible?"Input off":"No input route";return 1;
}
static int enumerate(unsigned want){
    unsigned char queue[256]={0},seen[256]={1};
    for(unsigned front=0,n=1;front<n;front++){
        unsigned bus=0x80000000u|((unsigned)queue[front]<<16);
        for(unsigned slot=0;slot<32;slot++){
            unsigned base=bus|(slot<<11),functions=1;
            for(unsigned f=0;f<functions;f++){
                unsigned id=base|(f<<8),dev=cfg(id,0);
                if((dev&65535)==65535)continue;
                if(!f&&(cfg(id,12)&0x800000))functions=8;
                unsigned klass=cfg(id,8)>>16;
                if(klass==0x604){
                    unsigned route=cfg(id,0x18),child=(route>>8)&255;
                    if(!seen[child]&&child<=((route>>16)&255)&&n<256){
                        queue[n++]=child;seen[child]=1;
                    }
                }else if((dev&65535)==0x8086){
                    unsigned device=dev>>16;
                    if(want==HDA&&klass==0x403&&try_card(id,HDA))return 1;
                    if(want==AC97&&klass==0x401&&
                       (device==0x2415||device==0x2425||device==0x2445||device==0x2485||
                        device==0x24c5||device==0x24d5||device==0x266e)&&try_card(id,AC97))return 1;
                }
            }
        }
    }
    return 0;
}
int ah14_open(int choice){
    if(choice<0||choice>2)return 0;
    if(hw.kind&&(!choice||choice==(int)hw.kind)&&!hw.s[OUT].failed)return 1;
    ah14_close();name="No supported PCI audio";
    if(!privileged()||(uintptr_t)(&ring+1)>UINT32_MAX)return 0;
    if(choice!=AC97&&enumerate(HDA))return 1;
    return choice!=HDA&&enumerate(AC97);
}
const char *ah14_name(void){return name;}
const char *ah14_input(void){return mic;}

static void reset_stream(unsigned dir){
    Stream *s=hw.s+dir;
    *s=(Stream){.descriptor=s->descriptor,.progress=timer_ticks,.polled=timer_ticks};
}
static int start(unsigned dir){
    fence();
    int ok=hw.kind==HDA?h_run(dir):a_run(dir);
    if(ok){
        Stream *s=hw.s+dir;
        s->started=1;s->polled=s->progress=timer_ticks;
    }
    return ok;
}
static void fault(unsigned dir){
    Stream *s=hw.s+dir;
    if(hw.kind==HDA)h_halt(dir);else a_halt(dir);
    s->started=0;s->failed=1;
    if(dir==IN)mic="Capture stream stalled or overrun";
    else name="Playback DMA stalled";
}
int ah14_capture(int on){
    if(!on&&!hw.capture)return 1;
    if(!hw.kind||!hw.capture_possible){
        mic=hw.kind?"No input route":"No audio board";return 0;
    }
    if(on&&hw.capture)return !hw.s[IN].failed;
    if(on){
        reset_stream(IN);
        silence(IN,0,hw.size);
        int ok=hw.kind==HDA?h_prepare(IN):a_capture(1);
        if(ok&&start(IN)){
            hw.capture=1;
            mic=hw.kind==HDA?"HDA capture / mono":"AC97 microphone / mono";
            return 1;
        }
    }
    int halted;
    if(hw.kind==HDA){halted=h_halt(IN);h_bind(IN,0);}
    else halted=a_capture(0);
    if(!halted){
        /* Inability to stop input revokes bus mastering for the whole device. */
        shutdown_board();name="Audio DMA stopped";mic="Input shutdown error";return 0;
    }
    hw.capture=0;reset_stream(IN);
    silence(IN,0,hw.size);
    mic=on?"Input startup failed":"Input off";return !on;
}
static void pump(unsigned dir){
    Stream *s=hw.s+dir;
    if(!s->started||s->failed)return;
    int pos=hw.kind==HDA?h_position(dir):a_position(dir);
    if(pos<0){fault(dir);return;}
    uint64_t now=timer_ticks;
    unsigned delta=((unsigned)pos+hw.size-s->cursor)%hw.size;
    if(dir==IN){
        /* Never pass ambiguous samples to the caller after a full revolution. */
        if((hw.kind==HDA&&now-s->polled>=H_SLOTS)||delta+s->queued>hw.size-2*PERIOD){
            fault(dir);return;
        }
        s->queued+=delta;
    }else{
        if(hw.kind==HDA&&now-s->polled>=H_SLOTS){
            silence(OUT,0,hw.size);s->queued=0;
        }else{
            silence(OUT,s->cursor,delta);
            s->queued=delta>=s->queued?0:s->queued-delta;
        }
    }
    s->cursor=(unsigned)pos;s->polled=now;
    if(delta)s->progress=now;
    else if(now-s->progress>100)fault(dir);
}
void ah14_pump(void){
    if(!hw.kind)return;
    pump(OUT);if(hw.capture)pump(IN);
}
int ah14_write(const int16_t *data,unsigned frames){
    Stream *s=hw.s+OUT;
    if(!hw.kind||s->failed||frames>PERIOD||(!data&&frames))return -1;
    if(!frames)return 0;
    /* Never fill the current or immediately following hardware period.
       Maintain modest queue depth so controls take effect promptly. */
    if(s->queued<2*PERIOD)s->queued=2*PERIOD;
    if(frames>LOOKAHEAD-s->queued)frames=LOOKAHEAD-s->queued;
    unsigned i=(s->cursor+s->queued)%hw.size;
    for(unsigned j=0;j<frames;j++){
        ring.samples[OUT][i][0]=data[2*j];ring.samples[OUT][i][1]=data[2*j+1];
        if(++i==hw.size)i=0;
    }
    s->queued+=frames;
    if(!s->started&&!start(OUT)){fault(OUT);return -1;}
    return (int)frames;
}
int ah14_read(int16_t *data,unsigned frames){
    Stream *s=hw.s+IN;
    if(!hw.capture||s->failed||frames>PERIOD||(!data&&frames))return -1;
    if(frames>s->queued)frames=s->queued;
    unsigned i=(s->cursor+hw.size-s->queued)%hw.size;
    fence();
    for(unsigned j=0;j<frames;j++){
        int left=ring.samples[IN][i][0],right=ring.samples[IN][i][1];
        data[j]=(int16_t)((left+right)/2);
        ring.samples[IN][i][0]=ring.samples[IN][i][1]=0;
        if(++i==hw.size)i=0;
    }
    s->queued-=frames;
    return (int)frames;
}
