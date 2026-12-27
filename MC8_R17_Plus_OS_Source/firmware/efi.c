/* Standalone PE32+ UEFI application. Use the firmware ABI only until ExitBootServices. */
#include <stdint.h>
#include <stddef.h>
#include "handoff.h"
#define EFI __attribute__((ms_abi))
typedef uint64_t U;
typedef uint32_t I;
typedef struct {U type,base,virtual_base,pages,flags;} descriptor;
typedef struct {I version,w,h,format,masks[4],stride;} gfx_info;
typedef struct {I max,current;gfx_info *info;U bytes,address,size;} gfx_mode;
typedef struct gop {
    U (EFI *query)(struct gop *,I,U *,gfx_info **);
    U (EFI *set)(struct gop *,I);
    void *blt;
    gfx_mode *mode;
} gop;
typedef struct {
    uint8_t header[24];void *tpl[2];
    U (EFI *allocate)(I,I,U,U *);
    U (EFI *release)(U,U);
    U (EFI *map)(U *,void *,U *,U *,I *);
    void *allocate_pool;
    U (EFI *free_pool)(void *);
    void *other[19];
    U (EFI *exit_boot)(void *,U);
    void *timing[2];
    U (EFI *watchdog)(U,U,U,void *);
    void *protocol[7];
    U (EFI *locate)(void *,void *,void **);
} services;
struct console {void *reset;U (EFI *write)(struct console *,const uint16_t *);};
typedef struct {
    uint8_t prefix[64];struct console *out;void *stderr_handle,*err,*runtime;
    services *boot;
} system_table;
_Static_assert(offsetof(system_table,boot)==96 && offsetof(services,map)==56 &&
    offsetof(services,exit_boot)==232 && offsetof(services,locate)==320,"UEFI x64 layout");
static uint8_t guid[]={0xde,0xa9,0x42,0x90,0xdc,0x23,0x38,0x4a,0x96,0xfb,0x7a,0xde,0xd0,0x80,0x51,0x6a};
static uint8_t memory_map[128*1024] __attribute__((aligned(16)));
extern const uint8_t payload[],payload_end[];
/* Emit a DIR64 relocation for loaders that require a relocation directory. */
static const uint8_t *volatile source=payload;
static unsigned score(const gfx_info *i){
    if(!i||i->format>1||i->w<800||i->h<600||i->w>1920||i->h>1200||
        i->stride<i->w||i->stride>4096)return 0;
    return i->w==1024&&i->h==768?4000000:i->w*i->h;
}
static void choose(services *b,struct info64 *out){
    gop *g=0;
    if(b->locate(guid,0,(void **)&g)||!g||!g->mode)return;
    I best=g->mode->current;unsigned value=score(g->mode->info);
    for(I n=0;n<g->mode->max&&n<512;n++){
        gfx_info *i=0;U size=0;
        if(!g->query(g,n,&size,&i)&&i){
            if(size>=sizeof(*i)&&score(i)>value){best=n;value=score(i);}
            b->free_pool(i);
        }
    }
    if(value && best!=g->mode->current)g->set(g,best);
    gfx_info *i=g->mode->info;
    if(!score(i)||!g->mode->address||g->mode->size<(U)i->stride*i->h*4)return;
    out->screen=g->mode->address;
    out->width=i->w;out->height=i->h;out->pitch=i->stride*4;out->bits=32;
    out->shift[0]=i->format?16:0;out->shift[1]=8;out->shift[2]=i->format?0:16;
    out->size[0]=out->size[1]=out->size[2]=8;
}
static int regions(struct info64 *out,U length,U step){
    out->count=0;
    if(step<sizeof(descriptor)||(step&7)||length>sizeof memory_map||length%step)return 0;
    for(U n=0;n<length;n+=step){
        descriptor *d=(void *)(memory_map+n);
        if((uint32_t)d->type!=7||d->base>=0x40000000||d->pages==0)continue;
        if((d->base&4095)||d->pages>(UINT64_MAX-d->base)/4096)return 0;
        unsigned k=out->count;
        if(k==192)return 0;
        out->region[k].base=d->base;out->region[k].bytes=d->pages*4096;
        out->count++;
    }
    return !!out->count;
}
/* Only CR4 access and the final protected jump require ring zero.
   Keep protocol calls, copy bounds and map retries in a testable unit. */
static U prepare_image(void *handle,system_table *table,U cr4,const uint8_t *kernel,U bytes,U *base){
    services *b=table->boot;
    b->watchdog(0,0,0,0);
    *base=IMAGE_BASE;
    if((cr4&(1<<12))||bytes<=0x100||bytes>IMAGE_LIMIT-IMAGE_BASE||
       b->allocate(2,1,(BOOT_LIMIT-IMAGE_BASE)/4096,base)){
        table->out->write(table->out,(const uint16_t *)L"MC-8 R11 requires 2-384 MiB free and four-level paging.\r\n");
        return 0x8000000000000009ULL;
    }
    struct info64 *out=(void *)(*base+(INFO_ADDR-IMAGE_BASE));
    for(unsigned i=0;i<sizeof *out;i++)((uint8_t *)out)[i]=0;
    out->magic=EFI_MAGIC;
    choose(b,out);
    for(U i=0;i<bytes;i++)((uint8_t *)*base)[i]=kernel[i];
    for(int tries=0;tries<4;tries++){
        U len=sizeof memory_map,key=0,step=0;I version;
        if(b->map(&len,memory_map,&key,&step,&version)||!regions(out,len,step))break;
        if(!b->exit_boot(handle,key))return 0;
    }
    return 0x8000000000000002ULL;
}
U EFI efi_main(void *handle,system_table *table){
    U base,cr4;__asm__ volatile("mov %%cr4,%0":"=r"(cr4));
    U result=prepare_image(handle,table,cr4,source,(U)(payload_end-payload),&base);
    if(result)return result;
    __asm__ volatile("cli; jmp *%0"::"r"(base+0x100):"memory");
    __builtin_unreachable();
}
