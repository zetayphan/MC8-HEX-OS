/* Mock EFI protocol calls, actual mode selection and physical-memory filters. */
#include <assert.h>
#include <string.h>
#include "firmware/efi.c"
#include "kernel.h"
#include "video.h"
#include "desktop.h"
struct framebuffer *fb;
int mouse_ready;
volatile int mx,my;
static gfx_info choices[]={
 {0,640,480,0,{0},640},{0,1920,1080,1,{0},1920},
 {0,1024,768,0,{0},1056},{0,800,600,3,{0},800}};
static gfx_mode mode={4,0,choices,sizeof(gfx_info),0x120000000,0x800000};
static unsigned released;
static U EFI query(gop *g,I n,U *len,gfx_info **info){
    assert(g->mode==&mode&&n<4);*len=sizeof(gfx_info);*info=&choices[n];return 0;
}
static U EFI set(gop *g,I n){
    assert(n==2);g->mode->info=&choices[n];g->mode->current=n;return 0;
}
static gop testg={query,set,0,&mode};
static U EFI locate(void *id,void *p,void **out){
    assert(!p&&!memcmp(id,guid,16));*out=&testg;return 0;
}
static U EFI free_mock(void *p){assert(p);released++;return 0;}
static uint32_t surface[800*600];
static uint8_t output[600*3216+1];
/* Translate the firmware's physical allocation to a private host buffer.
   All boundaries and offsets remain relative to the requested image base. */
static uint8_t guest[KERNEL_BSS-IMAGE_BASE] __attribute__((aligned(4096)));
static uint8_t sample[IMAGE_LIMIT-IMAGE_BASE];
static unsigned watchdogs,allocations,bad_map,maps,exits,exit_failures,no_ram,warnings;
static U EFI watchdog(U t,U code,U n,void *s){
    assert(!t&&!code&&!n&&!s);watchdogs++;return 0;
}
static U EFI reserve(I kind,I type,U pages,U *base){
    assert(kind==2&&type==1&&*base==IMAGE_BASE&&pages==(BOOT_LIMIT-IMAGE_BASE)/4096);
    allocations++;
    if(no_ram)return 1;
    *base=(uintptr_t)guest;return 0;
}
static U EFI query_memory(U *n,void *buffer,U *key,U *step,I *version){
    assert(*n>=48);
    *step=48; *n=48; *key=++maps; *version=1;
    descriptor d={7,BOOT_LIMIT,0,bad_map?UINT64_MAX:65536,0};
    memcpy(buffer,&d,sizeof d);
    return 0;
}
static U EFI leave(void *handle,U key){
    assert(handle==guest&&key==maps);
    return ++exits<=exit_failures?0x8000000000000002ULL:0;
}
static U EFI warn(struct console *c,const uint16_t *msg){
    assert(c&&msg&&msg[0]=='M');warnings++;return 0;
}
static void full_payload(services *b){
    struct console c={.write=warn};
    system_table table={.out=&c,.boot=b};
    b->map=query_memory;b->watchdog=watchdog;b->allocate=reserve;b->exit_boot=leave;
    U start;
    for(unsigned i=0;i<sizeof sample;i++)sample[i]=(uint8_t)(i*73+i/512+i/32768);
    memset(guest,0x6c,sizeof guest);
    assert(prepare_image(guest,&table,0,sample,sizeof sample+1,&start));
    assert(prepare_image(guest,&table,0,sample,256,&start));
    assert(prepare_image(guest,&table,1<<12,sample,sizeof sample,&start));
    assert(warnings==3&&allocations==0);
    no_ram=1;assert(prepare_image(guest,&table,0,sample,sizeof sample,&start));
    assert(allocations==1&&warnings==4&&!maps&&guest[0]==0x6c);
    no_ram=0;exit_failures=1;
    assert(!prepare_image(guest,&table,0,sample,sizeof sample,&start));
    assert(start==(uintptr_t)guest&&watchdogs==5&&allocations==2&&maps==2&&exits==2);
    assert(!memcmp(guest,sample,sizeof sample));
    for(unsigned n=sizeof sample;n<INFO_ADDR-IMAGE_BASE;n++)assert(guest[n]==0x6c);
    struct info64 *out=(void *)(guest+INFO_ADDR-IMAGE_BASE);
    assert(out->magic==EFI_MAGIC&&out->count==1&&out->region[0].base==BOOT_LIMIT);
    assert(out->region[0].bytes==65536*4096&&out->width==1024&&out->height==768);
    assert(guest[INFO_ADDR-IMAGE_BASE+sizeof *out]==0x6c);
    maps=exits=0;exit_failures=4;
    assert(prepare_image(guest,&table,0,sample,sizeof sample,&start));
    assert(exits==4&&maps==4);
    bad_map=1;assert(prepare_image(guest,&table,0,sample,sizeof sample,&start));
    assert(exits==4&&maps==5);
}
int main(void){
    services b={.locate=locate,.free_pool=free_mock};
    struct info64 inf={0};
    choose(&b,&inf);
    assert(released==4&&inf.screen==0x120000000 && inf.pitch==4224&&inf.shift[2]==16);
    assert(video_valid(&inf));inf.shift[0]=8;assert(!video_valid(&inf));
    descriptor d={7,0x4000000,0,4096,0};
    memcpy(memory_map,&d,sizeof d);d.type=4;memcpy(memory_map+48,&d,sizeof d);
    assert(!regions(&inf,96,0)&&!regions(&inf,96,47));
    assert(regions(&inf,96,48)&&inf.count==1&&inf.region[0].bytes==16777216);
    full_payload(&b);
    for(unsigned i=0;i<800*600;i++)surface[i]=0xff8000;
    for(unsigned bits=16;bits<=32;bits+=8){
        memset(output,0x55,sizeof output);
        struct info64 m={.screen=0xf0000000,.width=800,.height=600,
          .pitch=800*(bits/8)+16,.bits=bits,.shift={16,8,0},.size={8,8,8}};
        if(bits==16){m.shift[0]=11;m.shift[1]=5;m.size[0]=m.size[2]=5;m.size[1]=6;}
        assert(video_valid(&m));
        video_attach(&m,surface,output);video_present();
        for(unsigned y=0;y<600;y++){
            uint8_t *p=output+y*m.pitch;
            if(bits==16)assert(p[0]==0&&p[1]==0xfc);
            else assert(p[0]==0&&p[1]==128&&p[2]==255);
            assert(p[m.pitch-1]==0x55);
        }
        assert(output[m.pitch*600]==0x55);
        video_emergency(60,60,1);
        assert(output[60*m.pitch+60*(bits/8)]==255);
    }
    return 0;
}
