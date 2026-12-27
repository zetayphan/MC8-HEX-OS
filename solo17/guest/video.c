#include "kernel.h"
#include "../machine.h"
#include "video.h"
#include "desktop.h"
static struct framebuffer canvas;
static struct info64 mode;
static uint8_t *target;
unsigned screen_bits;
int boot_efi;
static int cursor_x=-1,cursor_y=-1;
int video_valid(const struct info64 *m){
    if(!m->screen||m->width<800||m->height<600||m->width>1920||m->height>1200)return 0;
    if(m->bits!=16 && m->bits!=24 && m->bits!=32)return 0;
    if(m->pitch<m->width*(m->bits/8)||m->pitch>16384)return 0;
    unsigned mask=0;
    for(unsigned i=0;i<3;i++){
        if(!m->size[i]||m->size[i]>8||m->shift[i]+m->size[i]>m->bits)return 0;
        unsigned c=((1u<<m->size[i])-1)<<m->shift[i];
        if(c&mask)return 0;
        mask|=c;
    }
    return 1;
}
void video_attach(struct info64 *m,void *buffer,void *mmio){
    target=mmio;mode=*m;screen_bits=m->bits;
    cursor_x=cursor_y=-1;
    canvas=(struct framebuffer){.address=buffer,.width=m->width,.height=m->height,
        .pitch=m->width*4,.bpp=32,.red_mask_size=8,.red_mask_shift=16,
        .green_mask_size=8,.green_mask_shift=8,.blue_mask_size=8};
    fb=&canvas;
}
static inline void dot(unsigned x,unsigned y,uint32_t c){
    uint8_t *p=target+mode.pitch*y+(mode.bits/8)*x;
    uint32_t v=0;
    for(unsigned i=0;i<3;i++)
        v|=(((c>>(16-8*i))&255)>>(8-mode.size[i]))<<mode.shift[i];
    p[0]=v;p[1]=v>>8;
    if(mode.bits>=24)p[2]=v>>16;
    if(mode.bits==32)p[3]=v>>24;
}
static void span(unsigned x,unsigned y,unsigned w){
    uint32_t *s=(uint32_t *)canvas.address+mode.width*y+x;
    if(mode.bits==32&&mode.shift[0]==16&&mode.shift[1]==8&&!mode.shift[2]&&
       mode.size[0]==8&&mode.size[1]==8&&mode.size[2]==8){
        uint8_t *d=target+mode.pitch*y+x*4;
        __asm__ volatile("rep movsl":"+D"(d),"+S"(s),"+c"(w)::"memory");
    }else for(unsigned j=0;j<w;j++)dot(x+j,y,s[j]);
}
void video_cursor(int x,int y){
    if(!target||!mouse_ready||(x==cursor_x&&y==cursor_y))return;
    if(cursor_x>=0){
        unsigned w=mode.width-cursor_x;if(w>10)w=10;
        for(unsigned i=0;i<15&&cursor_y+i<mode.height;i++)span(cursor_x,cursor_y+i,w);
    }
    vm_dirty();cursor_x=x;cursor_y=y;
    for(unsigned i=0;i<15&&y+i<mode.height;i++)
        for(unsigned j=0;j<=i*2/3 && x+j<mode.width;j++)
            dot(x+j,y+i,!j||j==i*2/3||i==14?0x102336:0xffffff);
}
void video_present(void){
    vm_dirty();
    if(!target)return;
    for(unsigned y=0;y<mode.height;y++)span(0,y,mode.width);
    cursor_x=-1;video_cursor(mx,my);
}
void video_emergency(unsigned x,unsigned y,int white){
    if(target && x<mode.width && y<mode.height){
        volatile uint8_t *p=target+y*mode.pitch+x*(mode.bits/8);
        for(unsigned i=0;i<mode.bits/8;i++)p[i]=white?255:0;
    }
}
