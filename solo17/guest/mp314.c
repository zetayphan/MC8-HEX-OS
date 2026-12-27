/* MC-8 R14 MP3 decoder. Fixed working memory, explicit byte input, no files.
   See mp314/NOTICE and MP314.md for mpg123 1.32.10 and rebuild details. */
#include "mp314.h"
#include <stddef.h>
#include <stdint.h>
#include "mp314/port.inc"

extern int MPABI mpg123_init(void);
extern void *MPABI mpg123_new(const char*,int*);
extern void MPABI mpg123_delete(void*);
extern int MPABI mpg123_param(void*,int,long,double);
extern int MPABI mpg123_open_feed(void*);
extern int MPABI mpg123_feed(void*,const unsigned char*,size_t);
extern int MPABI mpg123_read(void*,unsigned char*,size_t,size_t*);
extern int MPABI mpg123_getformat(void*,long*,int*,int*);
extern int MPABI mpg123_format_none(void*);
extern int MPABI mpg123_format(void*,long,int,int);
enum {
    MP_MORE=-10, MP_NEW=-11, MP_DONE=-12, MP_ADD_FLAGS=2,
    MP_STEREO=8, MP_QUIET=32, MP_NO_RESYNC=128, MP_SKIP_ID3=8192,
    MP_NO_FRANKENSTEIN=0x1000000, MP_S16=0xd0
};
static struct {
    void *h;
    const unsigned char *p;
    unsigned n,rate,have,index;
    int end;
    short frame[2*1152];
} track;
static int ready;

/* Check each MPEG Layer III frame boundary before admitting compressed data.
   Skip bounded ID3 headers and trailing ID3v1. Free-format and joined streams
   with sample-rate changes are intentionally unsupported. */
static int inspect(const unsigned char*p,unsigned n){
    if(!p||!n||n>32u*1024*1024)return 0;
    if(n>=128&&!mp14_memcmp(p+n-128,"TAG",3))n-=128;
    while(n>=10&&!mp14_memcmp(p,"ID3",3)){
        if(p[3]<2||p[3]>4||p[4]==255)return 0;
        unsigned k=0;
        for(int i=6;i<10;i++){
            if(p[i]&128)return 0;
            k=128*k+p[i];
        }
        k+=10+(p[3]==4&&(p[5]&16)?10:0);
        if(k>n)return 0;
        p+=k;n-=k;
    }
    static const unsigned kbps[2][16]={
        {0,8,16,24,32,40,48,56,64,80,96,112,128,144,160,0},
        {0,32,40,48,56,64,80,96,112,128,160,192,224,256,320,0}
    };
    static const unsigned rates[]={44100,48000,32000};
    unsigned cursor=0,rate=0;
    while(n-cursor>=4){
        const unsigned char*f=p+cursor;
        if(f[0]!=255||(f[1]&0xe0)!=0xe0||((f[1]>>1)&3)!=1)break;
        unsigned v=(f[1]>>3)&3,ri=(f[2]>>2)&3;
        if(v==1||ri==3)return 0;
        unsigned hz=rates[ri]>>(v==3?0:v==2?1:2);
        unsigned bitrate=kbps[v==3][f[2]>>4];
        if(!bitrate||(rate&&rate!=hz))return 0;
        rate=hz;
        unsigned len=(v==3?144000u:72000u)*bitrate/hz+((f[2]>>1)&1);
        if(len>n-cursor)return 0;
        cursor+=len;
    }
    if(!cursor)return 0;
    for(unsigned i=cursor;i<n;i++)if(p[i])return 0;
    track.p=p;track.n=cursor;track.rate=rate;return 1;
}

void mp314_close(void){
    if(track.h)mpg123_delete(track.h);
    track=(__typeof__(track)){0};
}
unsigned mp314_rate(void){return track.h?track.rate:0;}

/* mpg123 feed mode works in bytes. Keep any unconsumed stereo samples for the
   next mixer callback. Each iteration takes one 2 KiB chunk or one event. */
static int fill(void){
    if(track.end)return track.end<0?-1:0;
    for(unsigned tries=0;tries<16;tries++){
        size_t bytes=0;
        int r=mpg123_read(track.h,(unsigned char*)track.frame,sizeof track.frame,&bytes);
        if(heap_bad||bytes>sizeof track.frame||(bytes&3))break;
        if(r==MP_NEW){
            long hz;int channels,enc;
            if(mpg123_getformat(track.h,&hz,&channels,&enc)||hz!=track.rate||channels!=2||enc!=MP_S16)break;
        }else if(r==MP_DONE)track.end=1;
        else if(r!=0&&r!=MP_MORE)break;
        if(bytes){track.have=bytes/4;track.index=0;return 1;}
        if(track.end)return 0;
        if(r==MP_MORE){
            if(!track.n){track.end=1;return 0;}
            unsigned k=track.n>2048?2048:track.n;
            if(mpg123_feed(track.h,track.p,k)||heap_bad)break;
            track.p+=k;track.n-=k;
        }
    }
    track.end=-1;return -1;
}
int mp314_open(const unsigned char*p,unsigned n){
    mp314_close();
    if(!inspect(p,n))return 0;
    if(!ready){
        mp14_guard=(uintptr_t)arena14^0x95470fe6b22ea900ULL;
        *(Block14*)arena14=(Block14){sizeof arena14-sizeof(Block14),0xa014,0};
        if(mpg123_init())return 0;
        ready=1;
    }
    if(heap_bad)return 0;
    int e;
    track.h=mpg123_new("generic",&e);
    if(!track.h||mpg123_param(track.h,MP_ADD_FLAGS,MP_STEREO|MP_QUIET|MP_NO_RESYNC|MP_SKIP_ID3|MP_NO_FRANKENSTEIN,0.0)
        ||mpg123_format_none(track.h)||mpg123_format(track.h,track.rate,2,MP_S16)
        ||mpg123_open_feed(track.h)||fill()!=1){
        mp314_close();return 0;
    }
    return 1;
}
int mp314_read(short*stereo,unsigned maxframes){
    if(!track.h||(!stereo&&maxframes)||maxframes>0x3fffffffu)return -1;
    unsigned wrote=0;
    while(wrote<maxframes){
        if(track.index==track.have){
            int r=fill();if(r<=0)return wrote?(int)wrote:r;
        }
        unsigned take=track.have-track.index;
        if(take>maxframes-wrote)take=maxframes-wrote;
        mp14_memcpy(stereo+2*wrote,track.frame+2*track.index,4*take);
        track.index+=take;wrote+=take;
    }
    return (int)wrote;
}
