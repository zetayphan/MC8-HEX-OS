/* MC-8 kernel audio service. Only the serialized desktop thread calls these
 * entry points. PCM is fed to a polled nonblocking device in 10 ms blocks. */
#include "native.h"
#include "windows.h"
#include "blob.h"
#include "audio14.h"
#include "audio_hw14.h"
#include "mp314.h"
enum { RATE=48000, BLOCK=480, MIC_LIMIT=60, FILE_CH=0, WEB_CH=1, UI_CH=2 };
enum { EMPTY, RUNNING14, PAUSED14, ENDED, BAD };
typedef struct {
    const uint8_t *data;
    unsigned size,rate,channels,bits,frame,total,phase,mp3,mode;
    int16_t here[2],next[2];
    unsigned tail;
} Voice;
static Voice voices[2];
static struct {
    int ready,muted,selected,decoder,notices;
    unsigned master,level[3],peak[2],inputPeak,errors;
    unsigned pending,offset,fx,age,life;
    uint32_t angle;
    int16_t block[BLOCK*2],pcm[2304];
    unsigned head,have;
    uint8_t *file,*web,*mic;
    char name[MC_NAME],last[MC_NAME],target[MC_NAME];
    int capturing,unsaved;
    unsigned recorded,targetFrames;
    uint64_t since,redraw;
    const char *info,*micInfo;
} a={.master=65,.level={90,80,65},.decoder=-1,.notices=1,.info="Choose a file or try Test",.micInfo="Microphone off"};
static unsigned len14(const char*s){unsigned n=0;while(s[n])n++;return n;}
static void copy14(char *d,const char*s){unsigned n=0;while(s[n]&&n<MC_NAME-1){d[n]=s[n];n++;}d[n]=0;}
static void wipe14(void *p,unsigned n){volatile uint8_t *q=p;while(n--)*q++=0;}
static void line14(const char *s){print(s);print("\n");}
/* The general page allocator grows upward in a supervisor-only direct map.
   Reserve each of three contiguous arenas only on first use, never from a
   user mapping. The same ranges are reused until shutdown. */
static uint8_t *arena14(uint8_t **ptr,unsigned size){
    if(*ptr)return *ptr;
#ifdef AUDIO14_FIXTURE
    extern void *fixture_arena(unsigned);
    return *ptr=fixture_arena(size);
#else
    extern uint64_t next_page,end_page,hhdm_offset;
    unsigned n=(size+4095u)&~4095u;
    if(!next_page||next_page>=end_page||end_page-next_page<n)return 0;
    uint8_t *base=(uint8_t*)(uintptr_t)(next_page+hhdm_offset);
#ifdef MC8_SOLO13
    extern void *vm_page(uint64_t);
    for(unsigned i=0;i<n;i+=4096)if(vm_page(next_page+i)!=base+i)return 0;
#endif
    next_page+=n;allocated_pages+=n>>12;
    return *ptr=base;
#endif
}
static unsigned rd16(const uint8_t*p){return p[0]+256u*p[1];}
static uint32_t rd32(const uint8_t*p){return rd16(p)|(rd16(p+2)<<16);}
static void put16(uint8_t*p,unsigned x){p[0]=x;p[1]=x>>8;}
static void put32(uint8_t*p,unsigned x){put16(p,x);put16(p+2,x>>16);}
static void wav_header(uint8_t*p,unsigned frames){
    put32(p,0x46464952);put32(p+4,36+frames*2);put32(p+8,0x45564157);
    put32(p+12,0x20746d66);put32(p+16,16);put16(p+20,1);put16(p+22,1);
    put32(p+24,RATE);put32(p+28,RATE*2);put16(p+32,2);put16(p+34,16);
    put32(p+36,0x61746164);put32(p+40,frames*2);
}
/* RIFF integer PCM, including unsigned 8-bit and signed 24/32-bit samples.
   Chunks may have an odd-length pad byte and need not be in canonical order. */
static int wav14(Voice *v,const uint8_t*p,unsigned n){
    if(n<12||rd32(p)!=0x46464952||rd32(p+8)!=0x45564157)return 0;
    unsigned limit=rd32(p+4);
    if(limit<4||limit>n-8)return 0;
    limit+=8;unsigned align=0;
    for(unsigned i=12;i<limit;){
        if(limit-i<8)return 0;
        unsigned tag=rd32(p+i),size=rd32(p+i+4);i+=8;
        if(size>limit-i)return 0;
        if(tag==0x20746d66){
            if(align||size<16||rd16(p+i)!=1)return 0;
            v->channels=rd16(p+i+2);v->rate=rd32(p+i+4);v->bits=rd16(p+i+14);
            align=rd16(p+i+12);
            if(v->channels<1||v->channels>2||v->rate<8000||v->rate>96000||
               !v->bits||v->bits>32||(v->bits&7)||align!=v->channels*(v->bits/8)||
               rd32(p+i+8)!=v->rate*align)return 0;
        }else if(tag==0x61746164){
            if(v->data||!size)return 0;
            v->data=p+i;v->size=size;
        }
        i+=size;if((size&1)&&i<limit)i++;
    }
    if(!align||!v->data||v->size%align)return 0;
    v->total=v->size/align;return v->total!=0;
}
static int sample14(const uint8_t *p,unsigned bytes){
    if(bytes==1)return ((int)p[0]-128)*256;
    return (int16_t)rd16(p+bytes-2);
}
static int fetch14(Voice*v,int16_t *lr){
    if(v->mp3){
        if(a.head==a.have){
            int r=mp314_read(a.pcm,1152);
            if(r<=0||r>1152)return r==0?0:-1;
            a.head=0;a.have=(unsigned)r;
        }
        lr[0]=a.pcm[a.head*2];lr[1]=a.pcm[a.head*2+1];a.head++;
    }else{
        if(v->frame>=v->total)return 0;
        unsigned k=v->bits/8;
        const uint8_t *p=v->data+v->frame*k*v->channels;
        lr[0]=sample14(p,k);lr[1]=v->channels==2?sample14(p+k,k):lr[0];
    }
    v->frame++;return 1;
}
static void end14(unsigned ch,unsigned mode){
    if(a.decoder==(int)ch){mp314_close();a.decoder=-1;a.head=a.have=0;}
    voices[ch].mode=mode;
}
static int open14(void){
    if(!a.ready)a.ready=ah14_open(a.selected);
    if(!a.ready)a.info=ah14_name();
    return a.ready;
}
static int play14(unsigned ch,const uint8_t*p,unsigned n){
    end14(ch,EMPTY);
    Voice *v=voices+ch;*v=(Voice){0};
    if(!p||n<4){a.info="Empty or truncated audio";return 0;}
    if(!open14())return 0;
    if(rd32(p)==0x46464952){
        if(!wav14(v,p,n)){a.info="Invalid or unsupported PCM WAV";return 0;}
    }else{
        if(a.decoder>=0)end14(a.decoder,EMPTY);
        if(!mp314_open(p,n)){mp314_close();a.info="Invalid or unsupported MP3";return 0;}
        a.decoder=ch;v->mp3=1;v->rate=mp314_rate();
        if(v->rate<8000||v->rate>96000){end14(ch,BAD);a.info="Invalid MP3 rate";return 0;}
    }
    if(fetch14(v,v->here)!=1){end14(ch,BAD);a.info="No complete audio frames";return 0;}
    int more=fetch14(v,v->next);
    if(more<0){end14(ch,BAD);a.info="Audio decode failed";return 0;}
    if(!more){v->next[0]=v->here[0];v->next[1]=v->here[1];v->tail=1;}
    v->mode=RUNNING14;a.info=v->mp3?"Playing MP3":"Playing PCM WAV";return 1;
}
static const char *state14(unsigned ch){
    static const char*const names[]={"Stopped","Playing","Paused","Finished","Decode error"};
    return names[voices[ch].mode];
}
static void pause14(unsigned ch){
    Voice *v=voices+ch;
    if(v->mode==RUNNING14)v->mode=PAUSED14;
    else if(v->mode==PAUSED14)v->mode=RUNNING14;
}
unsigned char *audio14_web_buffer(void){
    return arena14(&a.web,AUDIO14_MAX+1);
}
int audio14_web_play(unsigned n){
    if(!n||n>AUDIO14_MAX||!a.web)return 0;
    return play14(WEB_CH,a.web,n);
}
void audio14_web_stop(void){end14(WEB_CH,EMPTY);}
void audio14_web_pause(void){pause14(WEB_CH);}
const char *audio14_web_state(void){return state14(WEB_CH);}
int audio14_recording(void){return a.capturing;}
#include "audio14_mix.inc"
#include "audio14_control.inc"
#include "audio14_panel.inc"
