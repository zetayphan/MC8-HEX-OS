/* Linux-only, clock-driven test double for the Windows waveform ABI.
   A deterministic nonmusical probe fills the input endpoint. The optional
   loopback mode feeds the board's real stereo writes to its mono input.
   This fixture never opens a microphone or a speaker. */
#include "../audio14_win.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
typedef struct {
    int opened,running;
    unsigned channels,prepared,head,count,offset;
    MMHeader14 *q[32];
    unsigned long long samples;
} Stub;
static Stub speaker,microphone;
static int loopback;
static unsigned attempts;
static FILE *trace;
static int fail(const char *where){
    const char *s=getenv("MC8_TEST_WAVE_FAIL");
    return s&&!strcmp(s,where);
}
static void final_check(void){
    assert(!speaker.opened&&!microphone.opened);
    assert(!speaker.prepared&&!microphone.prepared);
    fprintf(stderr,"WinMM fixture    input opens %u    mono frames %llu    stereo frames %llu\n",attempts,microphone.samples,speaker.samples);
    if(trace)assert(fclose(trace)==0);
}
static MMResult14 open_device(Stub *d,void **dev,uint32_t id,const MMFormat14 *f,
                              uintptr_t cb,uintptr_t instance,uint32_t flags){
    assert(!d->opened&&dev&&id==MM14_MAPPER&&f&&cb==0&&instance==0&&flags==0);
    assert(f->tag==1&&f->bits==16&&f->rate==48000&&f->extra==0);
    assert(f->bytes_per_sec==f->alignment*48000u&&f->alignment==2*f->channels);
    if(d==&speaker){
        assert(f->channels==2);
        if(fail("speaker"))return 6;
    }else{
        attempts++;
        assert(f->channels==1||f->channels==2);
        if(fail("microphone"))return 4;
        if(fail("stereo")&&f->channels==1)return 32;
    }
    if(getenv("MC8_TEST_WAVE_TRACE")&&!trace){
        trace=fopen("speaker.raw","wb");assert(trace);
        assert(atexit(final_check)==0);
    }
    *d=(Stub){.opened=1,.running=d==&speaker,.channels=f->channels,.samples=d->samples};
    *dev=d;
    return 0;
}
static MMResult14 prepare(Stub *d,void *handle,MMHeader14 *h,uint32_t len){
    assert(handle==d&&d->opened&&len==48);
    assert(h->samples&&h->flags==0&&h->bytes==480u*2*d->channels);
    if(fail(d==&speaker?"prepare_out":"prepare_in")&&d->prepared==3)return 7;
    h->flags=MM14_PREPARED;
    d->prepared++;
    return 0;
}
static MMResult14 unprepare(Stub *d,void *handle,MMHeader14 *h,uint32_t len){
    assert(handle==d&&d->opened&&len==48&&d->prepared);
    assert((h->flags&MM14_PREPARED)&&!(h->flags&MM14_INQUEUE));
    h->flags=0;
    d->prepared--;
    return 0;
}
static MMResult14 submit(Stub *d,void *handle,MMHeader14 *h,uint32_t len){
    assert(handle==d&&d->opened&&len==48&&d->count<32);
    assert((h->flags&MM14_PREPARED)&&!(h->flags&MM14_INQUEUE));
    assert(h->bytes>0&&h->bytes<=480u*d->channels*2&&h->bytes%(d->channels*2)==0);
    if(fail(d==&speaker?"write":"enqueue"))return 1;
    h->flags=MM14_PREPARED|MM14_INQUEUE;
    d->q[(d->head+d->count)%32]=h;
    d->count++;
    return 0;
}
static void complete(Stub *d){
    MMHeader14 *h=d->q[d->head];
    h->flags=MM14_PREPARED|MM14_DONE;
    d->head=(d->head+1)%32;
    d->count--;d->offset=0;
}
static MMResult14 reset(Stub *d,void *handle){
    assert(handle==d&&d->opened);
    d->running=0;
    while(d->count)complete(d);
    return 0;
}
static MMResult14 close_device(Stub *d,void *handle){
    assert(handle==d&&d->opened&&d->count==0&&!d->prepared);
    d->opened=0;
    return 0;
}
#define WRAPPERS(name,d) \
MM14API MMResult14 name##Open(void **p,uint32_t id,const MMFormat14 *f,uintptr_t cb,uintptr_t user,uint32_t flags){return open_device(d,p,id,f,cb,user,flags);} \
MM14API MMResult14 name##PrepareHeader(void *p,MMHeader14 *h,uint32_t size){return prepare(d,p,h,size);} \
MM14API MMResult14 name##UnprepareHeader(void *p,MMHeader14 *h,uint32_t size){return unprepare(d,p,h,size);} \
MM14API MMResult14 name##Reset(void *p){return reset(d,p);} \
MM14API MMResult14 name##Close(void *p){return close_device(d,p);}
WRAPPERS(waveIn,&microphone)
WRAPPERS(waveOut,&speaker)
MM14API MMResult14 waveOutWrite(void *p,MMHeader14 *h,uint32_t size){return submit(&speaker,p,h,size);}
MM14API MMResult14 waveInAddBuffer(void *p,MMHeader14 *h,uint32_t size){return submit(&microphone,p,h,size);}
MM14API MMResult14 waveInStart(void *dev){
    assert(dev==&microphone&&microphone.opened&&microphone.count>1&&!microphone.running);
    if(fail("start"))return 4;
    microphone.running=1;
    return 0;
}
void audio14_test_advance(unsigned ms){
    for(uint64_t n=0;n<48ull*ms&&(speaker.count||microphone.count);n++){
        int16_t left=0,right=0;
        if(speaker.running&&speaker.count){
            MMHeader14 *h=speaker.q[speaker.head];
            left=h->samples[2*speaker.offset];right=h->samples[2*speaker.offset+1];
            if(trace)assert(fwrite(h->samples+2*speaker.offset,4,1,trace)==1);
            speaker.samples++;
            if(++speaker.offset*4==h->bytes)complete(&speaker);
        }
        if(microphone.running&&microphone.count){
            Stub *d=&microphone;
            MMHeader14 *h=d->q[d->head];
            int val=loopback?((int)left+right)/2:((int)((d->samples*10139u)&16383u)-8192);
            if(d->channels==1)h->samples[d->offset]=val;
            else{
                h->samples[d->offset*2]=loopback?left:val-1000;
                h->samples[d->offset*2+1]=loopback?right:val+1000;
            }
            d->samples++;
            h->recorded=++d->offset*2*d->channels;
            if(h->recorded==h->bytes){
                if(fail("invalid"))h->recorded++;
                complete(d);
            }
        }
    }
}

#ifdef MC8_AUDIO14_UNIT
/* Link a production, MS-ABI board object to an independently compiled test. */
#ifdef MC8_BOARD_SYSV
#define BOARD_API
#else
#define BOARD_API MM14API
#endif
extern BOARD_API int ah14_open(int),ah14_capture(int),ah14_write(const int16_t *,unsigned),ah14_read(int16_t *,unsigned);
extern BOARD_API void ah14_close(void),ah14_pump(void);
extern BOARD_API const char *ah14_name(void),*ah14_input(void);
static void failure(const char *k){assert(setenv("MC8_TEST_WAVE_FAIL",k,1)==0);}
static int16_t out[960],in[480];
static void feed(unsigned block){
    for(int j=0;j<480;j++){out[2*j]=(int)(block%30)*1000+j;out[2*j+1]=-j*2;}
    if(block==0){out[0]=-32768;out[1]=32767;}
}
static void check(unsigned block){
    assert(ah14_read(in,157)==157);
    assert(ah14_read(in+157,480-157)==480-157);
    feed(block);
    for(int j=0;j<480;j++)assert(in[j]==((int)out[j*2]+out[j*2+1])/2);
}
int main(void){
    failure("speaker");assert(!ah14_open(0));assert(strstr(ah14_name(),"unavailable"));
    failure("prepare_out");assert(!ah14_open(0)&&!speaker.opened);
    failure("");assert(!ah14_open(1)&&!ah14_open(2)&&ah14_open(0)&&ah14_open(0));
    assert(!microphone.opened&&!attempts);
    assert(!ah14_write(0,0)&&ah14_write(0,1)<0&&ah14_write(out,481)<0);
    for(int i=0;i<8;i++){feed(i);assert(ah14_write(out,480)==480);}
    assert(!ah14_write(out,480)&&!attempts);
    loopback=1;assert(ah14_capture(1)&&ah14_capture(1)&&attempts==1);
    assert(ah14_read(in,480)==0);
    for(unsigned i=0;i<1024;i++){
        audio14_test_advance(9);ah14_pump();
        assert(!ah14_write(out,1)&&!ah14_read(in,480));
        audio14_test_advance(1);ah14_pump();check(i);
        feed(i+8);assert(ah14_write(out,480)==480);
    }
    assert(ah14_capture(0)&&!microphone.opened&&ah14_capture(0));
    assert(ah14_read(in,480)<0);
    ah14_close();ah14_close();assert(!speaker.opened);
    puts("PASS Win64 stereo PCM queue, 1024 buffers with split mono loopback reads, no input before capture, reset and close");
    failure("stereo");assert(ah14_open(0)&&ah14_capture(1)&&microphone.channels==2);
    feed(0);assert(ah14_write(out,480)==480);audio14_test_advance(10);check(0);
    assert(ah14_write(out,17)==17);audio14_test_advance(10);
    assert(ah14_read(in,480)==480);
    for(int j=0;j<480;j++)assert(in[j]==(j<17?((int)out[2*j]+out[2*j+1])/2:0));
    assert(ah14_capture(0));
    puts("PASS stereo-only input fallback, downmix and short output frames without stale tail");
    const char *err[]={"microphone","prepare_in","enqueue","start"};
    for(unsigned i=0;i<4;i++){
        failure(err[i]);assert(!ah14_capture(1)&&!microphone.opened&&speaker.opened);
        assert(*ah14_input());
    }
    failure("invalid");assert(ah14_capture(1));audio14_test_advance(10);
    assert(ah14_read(in,480)==-1&&!microphone.opened);
    failure("");assert(ah14_capture(1));
    failure("enqueue");audio14_test_advance(10);assert(ah14_read(in,480)==-1&&!microphone.opened);
    failure("write");assert(ah14_write(out,1)==-1&&!speaker.opened);
    failure("");assert(ah14_open(0)&&ah14_capture(1));
    ah14_close();assert(!speaker.opened&&!microphone.opened);
    puts("PASS unavailable endpoints, rejected capture, prepare/queue errors, malformed frame, recovery and full-duplex teardown");
}
#endif
