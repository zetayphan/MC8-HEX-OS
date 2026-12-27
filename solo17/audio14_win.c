/* R14 Windows board. Waveform I/O runs asynchronously in WinMM. One guest
   thread only. Buffers remain pinned at fixed addresses until unprepared.
   Never open the capture endpoint from initialization or playback. */
#include "guest/audio_hw14.h"
#include "audio14_win.h"

enum { FRAMES=480, OUT_SLOTS=8, IN_SLOTS=16 };
typedef struct {
    MMHeader14 h;
    int16_t samples[FRAMES*2];
    unsigned submitted;
} Slot;
typedef struct {
    void *handle;
    Slot *slots;
    unsigned count,channels,prepared,next,active;
    const char *status;
} Stream;
static Slot playback[OUT_SLOTS],record[IN_SLOTS];
static Stream out={.slots=playback,.count=OUT_SLOTS,.status="Solo playback off"};
static Stream in={.slots=record,.count=IN_SLOTS,.status="Microphone off"};
static unsigned read_pos;

static int completed(const Slot *s){
    /* The system writes the header asynchronously. Read sample data only
       after it has transferred ownership back via WHDR_DONE. */
    uint32_t f=__atomic_load_n(&s->h.flags,__ATOMIC_ACQUIRE);
    return (f&(MM14_DONE|MM14_INQUEUE))==MM14_DONE;
}
static int release(Stream *stream,const char *reason){
    stream->active=0;
    stream->status=reason;
    void *dev=stream->handle;
    if(!dev)return 1;
    int capture=(stream==&in);
    if(capture)waveInReset(dev);else waveOutReset(dev);
    while(stream->prepared){
        Slot *s=&stream->slots[stream->prepared-1];
        MMResult14 e=capture?waveInUnprepareHeader(dev,&s->h,sizeof s->h):
                             waveOutUnprepareHeader(dev,&s->h,sizeof s->h);
        if(e)return 0; /* Leave driver-owned memory intact and retry later. */
        stream->prepared--;
        if(capture){
            volatile int16_t *erase=s->samples;
            for(unsigned i=0;i<FRAMES*2;i++)erase[i]=0;
        }
    }
    if(capture?waveInClose(dev):waveOutClose(dev))return 0;
    stream->handle=0;
    return 1;
}
static int failed(Stream *stream,const char *why){release(stream,why);return 0;}
static MMResult14 acquire(Stream *stream,unsigned channels){
    void *dev=0;
    const MMFormat14 f={1,channels,48000,48000u*2*channels,channels*2,16,0};
    MMResult14 code=stream==&in?waveInOpen(&dev,MM14_MAPPER,&f,0,0,0):
                                waveOutOpen(&dev,MM14_MAPPER,&f,0,0,0);
    if(!code){
        stream->channels=channels;
        stream->handle=dev;
        stream->next=0;
    }
    return code;
}
static int prepare(Stream *stream){
    int capture=stream==&in;
    for(unsigned i=0;i<stream->count;i++){
        Slot *s=&stream->slots[i];
        s->submitted=0;
        s->h=(MMHeader14){.samples=s->samples,.bytes=FRAMES*2u*stream->channels};
        MMResult14 code=capture?waveInPrepareHeader(stream->handle,&s->h,sizeof s->h):
                                waveOutPrepareHeader(stream->handle,&s->h,sizeof s->h);
        if(code)return failed(stream,capture?"Cannot prepare microphone":"Cannot prepare playback");
        stream->prepared++;
        if(capture&&waveInAddBuffer(stream->handle,&s->h,sizeof s->h))
            return failed(stream,"Cannot queue microphone");
    }
    stream->active=1;
    return 1;
}
int ah14_open(int choice){
    if(choice!=0){
        failed(&out,"Solo uses automatic Windows PCM");
        return 0;
    }
    if(out.active)return 1;
    if(out.handle&&!release(&out,"Playback device busy"))return 0;
    MMResult14 e=acquire(&out,2);
    if(e)return failed(&out,e==32?"Windows needs stereo 48 kHz PCM":"Windows audio output unavailable");
    if(!prepare(&out))return 0;
    out.status="Solo WinMM stereo";
    return 1;
}
void ah14_close(void){
    release(&in,"Microphone off");
    release(&out,"Solo playback off");
}
void ah14_pump(void){
    if(!in.active&&in.handle)release(&in,in.status);
    if(!out.active&&out.handle)release(&out,out.status);
    if(out.active){
        Slot *s=&playback[out.next];
        if(s->submitted&&completed(s))s->submitted=0;
    }
}
const char *ah14_name(void){return out.status;}
const char *ah14_input(void){return in.status;}

int ah14_write(const int16_t *samples,unsigned n){
    if(!n)return 0;
    if(!samples||!out.active||n>FRAMES)return -1;
    Slot *s=&playback[out.next];
    if(s->submitted&&!completed(s))return 0;
    for(unsigned i=0;i<n*2;i++)s->samples[i]=samples[i];
    s->h.bytes=n*4;
    if(waveOutWrite(out.handle,&s->h,sizeof s->h)){
        failed(&out,"Windows playback failed");
        return -1;
    }
    s->submitted=1;
    out.next=(out.next+1)%OUT_SLOTS;
    return n;
}
int ah14_capture(int on){
    if(!on){
        if(release(&in,"Microphone off"))return 1;
        in.status="Microphone closing";
        return 0;
    }
    if(in.active)return 1;
    if(in.handle&&!release(&in,"Microphone busy"))return 0;
    MMResult14 e=acquire(&in,1);
    if(e==32)e=acquire(&in,2); /* stereo-only endpoint */
    if(e)return failed(&in,e==32?"Windows needs 48 kHz input":"Check Windows microphone access");
    if(!prepare(&in))return 0;
    read_pos=0;
    if(waveInStart(in.handle))return failed(&in,"Cannot start microphone");
    in.status="Solo microphone recording";
    return 1;
}
int ah14_read(int16_t *to,unsigned maxframes){
    if(!maxframes)return 0;
    if(!in.active||!to||maxframes>FRAMES)return -1;
    Slot *s=&record[in.next];
    if(!completed(s))return 0;
    unsigned bytes=s->h.recorded,alignment=2*in.channels;
    if(bytes>FRAMES*alignment||bytes%alignment||read_pos>bytes/alignment){
        failed(&in,"Invalid microphone frame");
        return -1;
    }
    unsigned frames=bytes/alignment,n=frames-read_pos;
    if(n>maxframes)n=maxframes;
    const int16_t *p=s->samples+read_pos*in.channels;
    if(in.channels==1){
        for(unsigned i=0;i<n;i++)to[i]=p[i];
    }else{
        for(unsigned i=0;i<n;i++)to[i]=((int)p[2*i]+p[2*i+1])/2;
    }
    read_pos+=n;
    if(read_pos==frames){
        read_pos=0;
        s->h.recorded=0;
        if(waveInAddBuffer(in.handle,&s->h,sizeof s->h)){
            failed(&in,"Microphone buffer error");
            return -1;
        }
        in.next=(in.next+1)%IN_SLOTS;
    }
    return n;
}
