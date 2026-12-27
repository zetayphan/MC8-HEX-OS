#ifdef MC8_AUDIO14
#include "audio14.h"
#endif
/* MC-8 framebuffer console and live service views. No host GUI required. */
#include "display.h"
#include "interrupts.h"
#include "native.h"
#include "controls18.h"
#include "kernel.h"
#include "storage.h"
#include "studio.h"
#include "m11.h"
#include "lab.h"

enum { BASE=0x09111d, PANE=0x101f30, EDGE=0x243850, MUTE=0x97aec5,
       PAPER=0xe1ecf5, ICE=0x6cc8ff, MINT=0x4ce8bf, AMBER=0xffc279, PINK=0xff8599,
       TOP=189, FOOT=31, BAR=130, BTN=29, GAP=12, CW=12, CH=18 };
static const uint8_t font[95][7]={
    {0,0,0,0,0,0,0} /*   */,
    {4,4,4,4,4,0,4} /* ! */,
    {10,10,10,0,0,0,0} /* " */,
    {10,10,31,10,31,10,10} /* # */,
    {4,15,20,14,5,30,4} /* $ */,
    {24,25,2,4,8,19,3} /* % */,
    {12,18,20,8,21,18,13} /* & */,
    {4,4,8,0,0,0,0} /* ' */,
    {2,4,8,8,8,4,2} /* ( */,
    {8,4,2,2,2,4,8} /* ) */,
    {0,21,14,31,14,21,0} /* * */,
    {0,4,4,31,4,4,0} /* + */,
    {0,0,0,0,0,4,8} /* , */,
    {0,0,0,31,0,0,0} /* - */,
    {0,0,0,0,0,12,12} /* . */,
    {1,2,4,8,16,0,0} /* / */,
    {14,17,19,21,25,17,14} /* 0 */,
    {4,12,4,4,4,4,14} /* 1 */,
    {14,17,1,2,4,8,31} /* 2 */,
    {30,1,1,14,1,1,30} /* 3 */,
    {2,6,10,18,31,2,2} /* 4 */,
    {31,16,16,30,1,1,30} /* 5 */,
    {14,16,16,30,17,17,14} /* 6 */,
    {31,1,2,4,8,8,8} /* 7 */,
    {14,17,17,14,17,17,14} /* 8 */,
    {14,17,17,15,1,1,14} /* 9 */,
    {0,4,4,0,4,4,0} /* : */,
    {0,4,0,0,4,4,8} /* ; */,
    {1,2,4,8,4,2,1} /* < */,
    {0,0,31,0,31,0,0} /* = */,
    {16,8,4,2,4,8,16} /* > */,
    {14,17,1,2,4,0,4} /* ? */,
    {14,17,23,21,23,16,14} /* @ */,
    {14,17,17,31,17,17,17} /* A */,
    {30,17,17,30,17,17,30} /* B */,
    {14,17,16,16,16,17,14} /* C */,
    {30,17,17,17,17,17,30} /* D */,
    {31,16,16,30,16,16,31} /* E */,
    {31,16,16,30,16,16,16} /* F */,
    {14,17,16,23,17,17,15} /* G */,
    {17,17,17,31,17,17,17} /* H */,
    {31,4,4,4,4,4,31} /* I */,
    {7,2,2,2,18,18,12} /* J */,
    {17,18,20,24,20,18,17} /* K */,
    {16,16,16,16,16,16,31} /* L */,
    {17,27,21,21,17,17,17} /* M */,
    {17,25,21,19,17,17,17} /* N */,
    {14,17,17,17,17,17,14} /* O */,
    {30,17,17,30,16,16,16} /* P */,
    {14,17,17,17,21,18,13} /* Q */,
    {30,17,17,30,20,18,17} /* R */,
    {15,16,16,14,1,1,30} /* S */,
    {31,4,4,4,4,4,4} /* T */,
    {17,17,17,17,17,17,14} /* U */,
    {17,17,17,17,17,10,4} /* V */,
    {17,17,17,21,21,21,10} /* W */,
    {17,17,10,4,10,17,17} /* X */,
    {17,17,10,4,4,4,4} /* Y */,
    {31,1,2,4,8,16,31} /* Z */,
    {14,8,8,8,8,8,14} /* [ */,
    {16,16,8,4,2,1,1} /* \ */,
    {14,2,2,2,2,2,14} /* ] */,
    {4,10,17,0,0,0,0} /* ^ */,
    {0,0,0,0,0,0,31} /* _ */,
    {8,4,0,0,0,0,0} /* ` */,
    {0,0,14,1,15,17,15} /* a */,
    {16,16,22,25,17,17,30} /* b */,
    {0,0,14,16,16,17,14} /* c */,
    {1,1,13,19,17,17,15} /* d */,
    {0,0,14,17,31,16,14} /* e */,
    {6,9,8,30,8,8,8} /* f */,
    {0,0,15,17,15,1,14} /* g */,
    {16,16,22,25,17,17,17} /* h */,
    {4,0,12,4,4,4,14} /* i */,
    {2,0,6,2,2,18,12} /* j */,
    {16,16,18,20,24,20,18} /* k */,
    {12,4,4,4,4,4,14} /* l */,
    {0,0,26,21,21,17,17} /* m */,
    {0,0,22,25,17,17,17} /* n */,
    {0,0,14,17,17,17,14} /* o */,
    {0,0,30,17,30,16,16} /* p */,
    {0,0,15,17,15,1,1} /* q */,
    {0,0,22,25,16,16,16} /* r */,
    {0,0,15,16,14,1,30} /* s */,
    {8,8,30,8,8,9,6} /* t */,
    {0,0,17,17,17,19,13} /* u */,
    {0,0,17,17,17,10,4} /* v */,
    {0,0,17,17,21,21,10} /* w */,
    {0,0,17,10,4,10,17} /* x */,
    {0,0,17,17,15,1,14} /* y */,
    {0,0,31,2,4,8,31} /* z */,
    {2,4,4,8,4,4,2} /* { */,
    {4,4,4,4,4,4,4} /* | */,
    {8,4,4,2,4,4,8} /* } */,
    {0,0,8,21,2,0,0} /* ~ */
};
static uint32_t packed_color(uint32_t rgb){static uint32_t last=~0u,value;if(last!=rgb){last=rgb;value=(((rgb>>16)&255)>>(8-fb->red_mask_size))<<fb->red_mask_shift | (((rgb>>8)&255)>>(8-fb->green_mask_size))<<fb->green_mask_shift | ((rgb&255)>>(8-fb->blue_mask_size))<<fb->blue_mask_shift;}return value;}
void pixel(unsigned x,unsigned y,uint32_t rgb){if(!fb||x>=fb->width||y>=fb->height||fb->bpp!=32)return;volatile uint32_t *p=(volatile uint32_t*)((uint8_t*)fb->address+y*fb->pitch+x*4);*p=packed_color(rgb);}
void rect(unsigned x,unsigned y,unsigned w,unsigned h,uint32_t color){
    if(!fb||!w||!h||x>=fb->width||y>=fb->height)return;
    if(w>fb->width-x)w=fb->width-x;
    if(h>fb->height-y)h=fb->height-y;
    uint32_t c=packed_color(color);
    /* Clip once per rectangle. Short spans are common in the bitmap font. */
    if(x==0&&4*w==fb->pitch){w*=h;h=1;}
    for(unsigned row=0;row<h;row++){
        volatile uint32_t *p=(volatile uint32_t*)((uint8_t*)fb->address+(row+y)*fb->pitch)+x;
        if(w<24){for(unsigned j=0;j<w;j++)p[j]=c;}
        else{
            unsigned n=w;
            __asm__ volatile("rep stosl":"+D"(p),"+c"(n):"a"(c):"memory");
        }
    }
}

static void glyph(unsigned px,unsigned py,char c,unsigned scale,uint32_t color) {
    if (c<32 || c>126) c='?';
    const uint8_t *g=font[c-32];
    for(unsigned y=0;y<7;y++) for(unsigned x=0;x<5;x++)
        if(g[y]&(16u>>x)) rect(px+x*scale,py+y*scale,scale,scale,color);
}
static void text(unsigned x,unsigned y,const char *s,unsigned scale,uint32_t color) {
    for(;*s && x+5*scale<=fb->width;s++,x+=6*scale) glyph(x,y,*s,scale,color);
}
static void number(unsigned x,unsigned y,unsigned n,unsigned sc,uint32_t color) {
    char buf[12]; unsigned i=sizeof buf-1; buf[i]=0;
    do { buf[--i]='0'+n%10; n/=10; } while(n);
    text(x,y,buf+i,sc,color);
}
#include "video.h"
#include "windows.h"
#include "soak.h"
#include "desktop.h"
#include "process.h"
/* One retained terminal per window. Logical lines are wrapped on paint so
 * resizing never discards text. Only the shell thread mutates geometry. */
enum { TOPBAR=85, BOTTOM=36, MINW=254, MINH=146, HLINES=HISTORY_LINES, COLS=HISTORY_COLS,
       TERMINAL=8, ASSISTANT=9, RUNNING=10, NTABS=10 };
#include "wm_layout.h"
struct window {
    struct box b,restore;
    int visible,used,maximized;
    unsigned kind;
    struct editor edit;
    unsigned line,count,scroll,plot;
    struct row { char s[COLS]; uint8_t color[COLS],len; } rows[HLINES];
};
static struct window win[WINDOWS];
static unsigned z[WINDOWS],nz,active,sink,initialized,dirty,drag,dragid;
static int dx,dy;
static struct layout places[3][WINDOWS];
static struct layout_args arguments12[WINDOWS];
static struct recall {unsigned offset,next,size;char entries[48][WM_INPUT],draft[WM_INPUT];} recalled[WINDOWS];
static unsigned present;
static uint64_t desktop_frames15;
static const char *const labels[]={"Monitor","Files","Memory","Graphics","Jobs","Tests",
    "Studio 6.2","System Center","Console","VXi11","Process","Hex Studio Pro X","Hex Terminal Pro X",
    "Hex Lab X","HEX Nexus X","Omniverse X","HEX OS Lite"};
static const char *const ids[]={"monitor","files","memory","graphics","jobs","tests","studio","m11","terminal","ai"};
static const uint32_t hues[]={0x5ddbc0,0x9dc0ff,0xf6c57c,0x9ce8ec,0x9daaff,0x65e4ae,0x72bcff,0xffba76,0x54e2cc,0xd3a5ff,0xe4b4e8,0xb396ff,0x60e2ba,0x78d7ff,0xd6a5ff,0xff98a6,0xa497ff};
static int clamp(int v,int low,int high){return v<low?low:v>high?high:v;}
static void fit(struct box *b){
    b->w=clamp(b->w,MINW,fb->width-12);
    b->h=clamp(b->h,MINH,fb->height-TOPBAR-BOTTOM);
    b->x=clamp(b->x,6,fb->width-b->w-6);
    b->y=clamp(b->y,TOPBAR,fb->height-BOTTOM-b->h);
}
enum { FIRST=11, LAST=16, WORKSPACE=16 };
static unsigned views[WINDOWS];
static unsigned tool_output[WINDOWS];
/* System and assistant panels can be reopened with an unfinished command.
   Keep the draft until the user opens Output or resumes typing. */
static struct editor parked15[WINDOWS];
static void restore_draft15(struct window *w){
    unsigned id=w-win;
    if(!w->edit.used&&parked15[id].used){
        w->edit=parked15[id];parked15[id]=(struct editor){0};tool_output[id]=1;
    }
}
#include "events17.inc"
unsigned home_stats17(unsigned which){return which?log_count17:present;}
extern int home_drop17(int,int);
static void resetpoint18(void);
static int store_open18,securityOpen19,accountsOpen19;
static int log_key19(unsigned,unsigned,char);
static void tick_hover19(void);
static uint32_t thumb19[WINDOWS][96][160];
static unsigned char cached19[WINDOWS];
static uint64_t lastShot19[WINDOWS];
static void folder_action18(void),keep18(void);
/* Presentation choices are per session. Always start with the R17 shell.
   A single set of services owns files, experiments and chat in both views. */
static int extra17,widgets17;
static void classic_switch17(int);
static void classic_reset17(void);
static void classic_m12_panel(int,int,int,int,int,int);
static void classic_vxi_panel(int,int,int,int,int,int);
int r17_extra(void){return extra17;}
int r17_widgets(void){return widgets17;}
void r17_setextra(int on){
    on=!!on;
    if(on==extra17)return;
    classic_switch17(on);
    if(!on){
        classic_reset17();
        securityOpen19=accountsOpen19=store_open18=widgets17=0;
        resetpoint18();
    }
    extra17=on;
    dirty=1;
}
static void go_store18(void){system_center15(6);store_open18=1;dirty=1;}
static void center_report15(void);
static void draw_field(int,int,int,int);
static int gui_window14(const struct window *v){
    return (v->kind>=FIRST&&v->kind!=FIRST+1)||v->kind==7||v->kind==ASSISTANT;
}
static int gui_visible14(const struct window *v){
    return gui_window14(v)&&!v->scroll&&!v->edit.used&&!tool_output[v-win];
}
static void gui_tools14(void);
static void gui_event14(unsigned action);
static void gui_button14(int,int,int,int,const char *,unsigned,unsigned);
static void sync_view(void){
    if(win[active].used&&win[active].kind==WORKSPACE)views[active]=lite_view();
}
static const char *window_name(unsigned id){
    if(win[id].kind==ASSISTANT&&!r17_extra())return "VXi9";
    return win[id].kind==WORKSPACE?lite_view_title(id==active?lite_view():views[id]):labels[win[id].kind];
}
static void bring(unsigned i){
    if(i>=WINDOWS||!win[i].used)return;
    unsigned k=0;while(k<nz&&z[k]!=i)k++;
    if(k==nz)return;
    if(i!=active){
        sync_view();
        if(win[i].kind==WORKSPACE)lite_select_view(views[i]);
    }
    for(;k+1<nz;k++)z[k]=z[k+1];
    z[nz-1]=active=i;win[i].visible=1;dirty=1;
}
static int create(unsigned kind,struct box b){
    if(nz==WINDOWS)return -1;
    unsigned i=0;while(win[i].used)i++;
    fit(&b);
    for(int d=0;d<3;d++)places[d][i].known=0;
    arguments12[i]=(struct layout_args){0};
    recalled[i]=(struct recall){0};
    cached19[i]=0;win[i]=(struct window){.used=1,.visible=1,.b=b,.kind=kind,.count=1};
    parked15[i]=(struct editor){0};tool_output[i]=0;views[i]=0;z[nz++]=i;bring(i);return (int)i;
}
unsigned wm_focused(void){return active+1;}
int wm_private_output(void){return sink!=0;}
unsigned wm_output(unsigned id){
    unsigned old=sink;sink=id&&id<=WINDOWS&&win[id-1].used?id:0;return old;
}
static struct window *current(void){return &win[sink?sink-1:active];}
struct editor *active_editor(void){return &win[active].edit;}
int wm_snapshot(unsigned id,int *out){
    if(!id||id>WINDOWS||!win[id-1].used)return 0;
    struct window *w=&win[id-1];
    out[0]=w->b.x;out[1]=w->b.y;out[2]=w->b.w;out[3]=w->b.h;
    out[4]=w->visible;out[5]=w->maximized;out[6]=w->kind;out[7]=w->edit.used;return 1;
}
static void maximize(unsigned i){
    bring(i);
    struct window *w=&win[i];
    if(w->maximized)w->b=w->restore;
    else {w->restore=w->b;w->b=(struct box){6,TOPBAR,fb->width-12,fb->height-TOPBAR-BOTTOM};}
    w->maximized=!w->maximized;dirty=1;
}
void wm_max(void){maximize(active);}
static void hide(unsigned i,int close){
    if(!win[i].used)return;
    if(close&&nz==1){print("Keep one window open.\n");return;}
    win[i].visible=0;drag=0;dirty=1;
    if(close){
        wm_close_job(i+1);
        win[i].used=0;
        unsigned k=0;while(k<nz && z[k]!=i)k++;
        for(;k+1<nz;k++)z[k]=z[k+1];
        nz--;
    }
    for(unsigned k=nz;k;k--)if(win[z[k-1]].visible){bring(z[k-1]);return;}
    bring(z[nz-1]);
}
void wm_cycle(void){if(nz)bring(z[0]);}
static void tile(void){
    unsigned cols=nz<=1?1:nz<=4?2:nz<=9?3:4;
    if(cols>fb->width/(MINW+5))cols=fb->width/(MINW+5);
    unsigned rows=(nz+cols-1)/cols;
    int w=(fb->width-12)/cols,h=(fb->height-TOPBAR-BOTTOM)/rows;
    if(w<MINW+4||h<MINH+4){print("Too many windows to tile. Close a window first.\n");return;}
    for(unsigned i=0;i<nz;i++){
        struct window *v=&win[z[i]];
        v->visible=1;v->maximized=0;
        v->b=(struct box){8+(int)(i%cols)*w,TOPBAR+2+(int)(i/cols)*h,w-4,h-4};
    }
    dirty=1;
}
static void newline(struct window *w){
    w->line=(w->line+1)%HLINES;w->rows[w->line].len=0;
    if(w->count<HLINES)w->count++;
}
void display_write(char c,uint32_t color){
    if(!initialized)return;
    struct window *w=current();dirty=1;w->scroll=0;
    if(w->plot==1 && c!='\n')w->plot=0;
    if(c=='\n'){newline(w);return;}
    int continuation=w->rows[w->line].len==COLS;
    if(continuation)newline(w);
    struct row *r=&w->rows[w->line];unsigned k=r->len++;
    r->s[k]=c;
    /* A storage boundary is not a visual line break. This bit is set only
       on the first byte of the next chunk. Keep the R14 row ABI intact. */
    r->color[k]=(continuation?128:0)|(color==MINT?1:color==ICE?2:color==AMBER?3:color==PINK?4:0);
}
/* The editor owns an unsubmitted line. No input or prompt lives in the
   output ring until Enter. Finish unterminated output before the next job. */
void wm_prompt(void){
    struct window *w=current();
    if(w->rows[w->line].len)newline(w);
    dirty=1;
}
void display_plot(void){current()->plot=2;dirty=1;graphics_runs++;}
#include "console14.inc"
void gui_text14(int x,int y,const char *s,unsigned fg,unsigned bg){
    console_text14(x,y,s,fg,bg);
}
#include "cover.inc"
#include "workspace.inc"
#include "wm_keys.inc"
#include "wm_session.inc"
static void intro(unsigned kind){
    if(kind>=FIRST&&kind<=LAST){app_command(kind-FIRST,"status");return;}
    if(kind<5)app_launch(desktop_apps[kind]);
    else if(kind==5)app_launch("tests");
    else if(kind==6)app_launch("studio");
    else if(kind==7)m11_command("status");
    else if(kind==ASSISTANT)ai_command("");
    else if(kind==TERMINAL)color_print("MC-8 Console   /   Type help for commands.\n",ICE);
}
static int spawn(unsigned kind){
    int width=fb->width,height=fb->height;
    int w=width*7/10,h=height*62/100;
    int i=create(kind,(struct box){(width-w)/3+20*(int)(nz%5),TOPBAR+22*(int)(nz%5),w,h});
    if(i<0)print("WINDOW LIMIT 40. Close one first.\n");
    return i;
}
static struct box service_box15(void){
    int width=(int)fb->width,height=(int)fb->height-TOPBAR-BOTTOM;
    int gap=width>=960?46:16;
    return (struct box){gap,TOPBAR+14,width-2*gap,height-28};
}
static int service_open15(unsigned kind){
    unsigned i=0;
    while(i<WINDOWS&&(!win[i].used||win[i].kind!=kind))i++;
    if(i==WINDOWS){
        int id=create(kind,service_box15());
        if(id<0){print("Close a window first.\n");return 0;}
        i=(unsigned)id;
    }
    bring(i);
    struct window *v=win+i;
    if(v->edit.used){parked15[i]=v->edit;v->edit=(struct editor){0};}
    if(!v->maximized&&(v->b.w<460||v->b.h<348))v->b=service_box15();
    v->scroll=v->plot=tool_output[i]=0;drag=0;dirty=1;
    return 1;
}
unsigned system_tab15(void){
    for(unsigned i=0;i<WINDOWS;i++)if(win[i].used&&win[i].kind==7)
        return views[i]>=1&&views[i]<=12?views[i]-1:0;
    return 0;
}
void system_center15(unsigned tab){
    if(!initialized||wm_locked()||tab>11)return;
    if(!service_open15(7))return;
    request17=-1;
    securityOpen19=accountsOpen19=store_open18=0;resetpoint18();if(tab==11)scan_points17();
    if(tab!=9&&views[active]!=tab+1){
        static const char *labels17[]={"Opened Monitor","Opened Files","Opened Memory","Opened Graphics","Opened Jobs","Opened Tests","Opened Studio map","Opened M14","Opened Network","Opened System log","Opened Storage","Opened Recovery"};
        event17(tab==7&&!r17_extra()?"Opened M12":labels17[tab],1);
    }
    views[active]=tab+1;
    wm_prompt();
}
void wm_open(unsigned kind){
    if(kind<=7){system_center15(kind);return;}
    if(kind==ASSISTANT){if(service_open15(kind)){event17(r17_extra()?"Opened VXi11":"Opened VXi9",1);wm_prompt();}return;}
    if(kind>=FIRST&&kind<=LAST){native_open(kind-FIRST,"");return;}
    if(kind>=NTABS||spawn(kind)<0)return;
    display_flush();intro(kind);dirty=1;
}
static int bar_order18(int i){
    static const unsigned orders[3][10]={{0,1,2,3,4,5,6,7,8,9},{0,6,8,7,1,3,4,5,2,9},{7,1,3,4,2,8,6,0,5,9}};
    return r17_extra()?orders[ui18.bar%3][i]:i;
}
static int tab_x(int i){return 12+(fb->width-24)*i/NTABS;}
int display_action(int x,int y){
    if(y<44||y>=76)return -1;
    for(int i=0;i<NTABS;i++)if(x>=tab_x(i)&&x<tab_x(i+1)-3)return menu[bar_order18(i)];
    return -1;
}
static int tray_x(int i){return 10+(fb->width-20)*i/(int)(nz<6?6:nz);}
static int files_key17(unsigned,unsigned,char);
static void files_reveal17(const char *);
#include "desktop14.inc"
#include "m11panel15.inc"
#include "vxipanel15.inc"
#include "transfer17.inc"
#include "files17.inc"
#include "center15.inc"
#include "legacy17.inc"
#include "classic17.inc"
void wm_drag(int x,int y){
    if(!drag)return;
    struct window *w=&win[dragid];struct box *b=&w->b;
    if(drag==4||drag==5){
        struct box a=app_area(w);
        if(a.h>0){
            int u=x-a.x,v=y-a.y;
            if(drag==4)omni_drag(u,v,a.w,a.h);
            else {lattice_rotate(w->kind-FIRST,u-dx,v-dy);dx=u;dy=v;}
            dirty=1;
        }
        return;
    }
    if(drag==3){
        struct box a=app_area(w);
        if(a.h&&w->kind==WORKSPACE)lite_stroke(x-a.x,y-a.y,a.w,a.h);
        return;
    }
    if(drag==1){b->x=x-dx;b->y=y-dy;}
    else{
        b->w=clamp(x-b->x+dx,MINW,(int)fb->width-6-b->x);
        b->h=clamp(y-b->y+dy,MINH,(int)fb->height-BOTTOM-b->y);
    }
    fit(b);dirty=1;
}
void wm_pointer(int x,int y,unsigned down){
    if(wm_locked())return;
    if(!down){
        if(files_drop17(x,y))return;
        if(win[active].kind==WORKSPACE&&gui_visible14(win+active)&&lite_mode()==0){
            struct box area=app_area(win+active);
            if(home_drop17(x-area.x,y-area.y)){drag=0;dirty=1;return;}
        }
        wm_drag(x,y);if(drag==3)paint_end();
        if(drag==1&&dragid==active){
            if((x<5||x>(int)fb->width-6)&&(y<18||y>(int)fb->height-19))corner(x>=5,y>=18);
            else if(x<5||x>(int)fb->width-6)wm_snap(x>=5);
            else if(y<5)maximize(active);
        }
        drag=0;return;
    }
    drag=0;
    if(gui_input14(x,y))return;
    notice14=0;
#ifdef MC8_AUDIO14
    int ax=fb->width>=980?(int)fb->width-555:203;
    if(x>=ax&&x<ax+82&&y>=8&&y<=32){
        gui_launch14(9);dashboard();return;
    }
#endif
    int action=display_action(x,y);
    if(action==7){gui_launch14(70);return;}
    if(action==1||action==WORKSPACE){gui_launch14(action==1?2:0);return;}
    if(action>=0){wm_open(action);wm_prompt();return;}
    if(y>=(int)fb->height-BOTTOM){
        int k=0;
        for(unsigned i=0;i<WINDOWS;i++)if(win[i].used){
            if(x>=tray_x(k)&&x<tray_x(k+1)){bring(i);return;}k++;
        }
        return;
    }
    for(unsigned k=nz;k;k--){
        unsigned i=z[k-1];struct window *w=&win[i];struct box b=w->b;
        int px=x-b.x,py=y-b.y;
        if(!w->visible||px<0||px>=b.w||py<0||py>=b.h)continue;
        bring(i);dragid=i;
        if(py<30){
            if(px>=b.w-28)hide(i,1);
            else if(px>=b.w-54)maximize(i);
            else if(px>=b.w-80)hide(i,0);
            else if(px>=b.w-106){
                if(gui_window14(w)){gui_toggle14(w);}
                else if(w->kind!=RUNNING){wm_prompt();intro(w->kind);wm_prompt();}
            }
            else {
                static unsigned title_id=WINDOWS;static int old_x,old_y;static uint64_t when;
                if(title_id==i&&timer_ticks-when<=35&&x-old_x<5&&old_x-x<5&&y-old_y<5&&old_y-y<5){
                    maximize(i);title_id=WINDOWS;
                }else{
                    title_id=i;when=timer_ticks;old_x=x;old_y=y;
                    if(!w->maximized){drag=1;dx=px;dy=py;}
                }
            }
        }else if(!w->maximized&&px>b.w-20&&py>b.h-20){
            drag=2;dx=b.w-px;dy=b.h-py;
        }else if(w->plot){w->plot=0;dirty=1;}
        else if(gui_visible14(w)&&py>=b.h-CMD_H)gui_footer14(w,px);
        else if(py>=b.h-CMD_H)command_click14(w,px);
        else if(gui_visible14(w)&&(w->kind==7||w->kind==ASSISTANT))service_panel15(w,x,y);
        else if(gui_visible14(w)&&w->kind>=FIRST&&app_area(w).h==0)maximize(i);
        else if(!w->scroll&&w->kind>=FIRST)hit_app(w,x,y);
        return;
    }
}
static int coordinate(const char **s){
    int n=0;
    if(**s<'0'||**s>'9')return -1;
    while(**s>='0' && **s<='9'){if(n>999)return -1;n=n*10+*(*s)++-'0';}
    if(**s&&**s!=' ')return -1;
    while(**s==' ')(*s)++;
    return n;
}
void wm_command(const char *s){
    if(str_eq(s,"system")){system_center15(0);return;}
    if(!*s||str_eq(s,"list")){
        print("WINDOWS   ");print_num(nz);print("\n");
        for(unsigned i=0;i<WINDOWS;i++)if(win[i].used){
            print_num(i+1);print(i==active?" * ":"   ");print(window_name(i));
            print(win[i].visible?"   OPEN\n":"   MINIMIZED\n");
        }
        return;
    }
    if(str_eq(s,"m12")||str_eq(s,"m13")||str_eq(s,"m14")){wm_open(7);return;}
    for(unsigned i=0;i<NTABS;i++)if(str_eq(s,ids[i])){wm_open(i);return;}
    if(str_eq(s,"left")||str_eq(s,"right")){wm_snap(*s=='r');return;}
    if(str_eq(s,"desk 1")||str_eq(s,"desk 2")||str_eq(s,"desk 3")){wm_desk(s[5]-'1');return;}
    if(str_eq(s,"desktop")){desk_show();return;}
    if(str_eq(s,"tile")){tile();return;}
    if(str_eq(s,"next")){wm_cycle();return;}
    
    char op[12];unsigned n=0;
    while(*s&&*s!=' '&&n+1<sizeof op)op[n++]=*s++;
    op[n]=0;while(*s==' ')s++;
    if(str_eq(op,"run")&&*s){
        if(spawn(RUNNING)>=0)resident_window(s,active+1);
        return;
    }
    int id=*s?coordinate(&s):(int)active+1;
    if(id<1||id>WINDOWS||!win[id-1].used)goto usage;
    unsigned i=id-1;
    if(str_eq(op,"move")||str_eq(op,"resize")){
        int x=coordinate(&s),y=coordinate(&s);
        if(x<0||y<0||*s)goto usage;
        if(win[i].maximized)maximize(i);
        struct box *b=&win[i].b;
        if(*op=='m'){b->x=x;b->y=y;}else{b->w=x;b->h=y;}
        fit(b);bring(i);return;
    }
    if(*s)goto usage;
    if(str_eq(op,"focus"))bring(i);
    else if(str_eq(op,"min"))hide(i,0);
    else if(str_eq(op,"max"))maximize(i);
    else if(str_eq(op,"close"))hide(i,1);
    else goto usage;
    return;
usage:
    print("win list   win terminal   win ai   win studio   win m11\n"
          "win focus ID   win min ID   win max ID   win close ID\n"
          "win desk 1..3   win left   win right\n" 
          "win move ID X Y   win resize ID W H   win tile   win run FILE\n");
}
/* Composite back to front into an RGB shadow. The scanout adapter converts
 * the finished frame to the pitch and channel layout supplied by firmware. */
static void wallpaper(void){
    unsigned theme11=lite_theme();
    int w=fb->width,h=fb->height;
    for(int y=0;y<h;y++){
        unsigned v=16*y/h;rect(0,y,w,1,(theme11==1?0x092835:theme11==2?0x331c30:0x14152c)+v*0x010101);
    }
    for(int x=15;x<w;x+=28)for(int y=92;y<h;y+=28)pixel(x,y,0x384058);
    lite_wall(w,h);
    rect(0,0,w,40,0x091523);
    for(int i=-10;i<=10;i++){
        int d=12-(i<0?-i:i)/2;
        if(i<=-8||i>=8)rect(26-d,20+i,2*d,1,MINT);
        else {rect(26-d,20+i,3,1,MINT);rect(23+d,20+i,3,1,MINT);}
    }
    rect(24,18,4,4,ICE);
    text(52,13,"MC-8",2,PAPER);text(112,13,"HEX OS",2,MINT);
    if(w>=980){
        text(202,16,"R17",1,ICE);
        lite_clock(245,17);
        const char *state=soak_state();
        if(*state!='I')text(w-622,17,state,1,*state=='F'?PINK:MINT);
    }
#ifdef MC8_AUDIO14
    audio14_badge(w>=980?w-555:203,9);
#endif
    gui_bar14(-1,-1);
    for(int i=0;i<NTABS;i++){
        unsigned x=tab_x(i),tw=tab_x(i+1)-x-3;
        unsigned slot=bar_order18(i),k=menu[slot];
        rect(x,44,tw,32,win[active].kind==k?(r17_extra()&&ui18.light?0xc2faf0:0x443b73):(r17_extra()&&ui18.light?0xe6ecf6:0x242941));
        rect(x,74,tw,2,hues[k]);
        const char *label=k==ASSISTANT&&!r17_extra()?"VXi9":tabname[slot];
        int n=0;while(label[n])n++;
        if(tw>=n*6+32)native_icon(art[slot],x+(tw-n*6-28)/2,47,1);
        text(x+(tw-n*6+(tw>=n*6+32?28:0))/2,56,label,1,r17_extra()&&ui18.light?0x183353:PAPER);
    }
    rect(0,h-BOTTOM,w,BOTTOM,BASE);
    int k=0;
    for(unsigned i=0;i<WINDOWS;i++)if(win[i].used){
        int x=tray_x(k),tw=tray_x(k+1)-x-4;
        rect(x,h-31,tw,26,i==active?0x1b3b4c:PANE);
        if(i==active)rect(x,h-31,tw,2,MINT);
        number(x+(tw<24?1:6),h-21,i+1,1,hues[win[i].kind]);
        const char *s=window_name(i);
        for(int j=0;s[j]&&25+j*6<tw;j++)glyph(x+20+j*6,h-21,s[j],1,win[i].visible?PAPER:MUTE);
        k++;
    }
}
static void draw_field(int x,int y,int w,int h){
    int n=studio_cell_count(),nx=studio_columns();
    if(!nx||!n)return;
    if(nx>16||nx<1||(n+nx-1)/nx>16)nx=16;
    unsigned ny=(n+nx-1)/nx;
    for(int i=0;i<n;i++){
        int xx=x+(i%nx)*w/nx,yy=y+(i/nx)*h/ny;
        int bw=x+(i%nx+1)*w/nx-xx-1,bh=y+(i/nx+1)*h/ny-yy-1;
        for(int j=0;j<8;j++){
            unsigned v=studio_byte(i,j);
            uint32_t color=((18+v/4)<<16)|((35+v*201/255)<<8)|(75+v*143/255);
            rect(xx+j*bw/8,yy,(j+1)*bw/8-j*bw/8,bh,color);
        }
    }
}
static void metric(int x,int y,const char *label,unsigned value,uint32_t hue){
    text(x,y,label,1,MUTE);number(x+106,y,value,1,hue);
}
static void draw_status(unsigned kind,int x,int y,int w){
    rect(x,y,w,76,0x112439);
    x+=12;y+=12;
    if(kind==0){
        metric(x,y,"UPTIME (SEC)",timer_ticks/100,MINT);
        metric(x,y+21,"USABLE KiB",usable_kib,ICE);
        metric(x,y+42,"RESIDENT JOBS",resident_count(),PAPER);
    }else if(kind==7){
        text(x,y,"M14  /  TICK",1,AMBER);number(x,y+20,m11_ticks(),(m11_ticks()<10000000)?2:1,PAPER);
        text(x,y+45,"512 NODES",1,MUTE);
        for(unsigned j=0;j<M11_NODES;j++){
            int v=m11_read(M11_COMPONENTS*j);
            unsigned m=v<0?0u-v:v;
            unsigned a=0;while(m){a++;m>>=1;}
            if(a>16)a=16;
            rect(x+w-119+(j%32)*3,y+(j/32)*4,2,3,a?(v<0?0x264178+a*0x020506:0x5a342a+a*0x090704):0x273d54);
        }
    }else if(kind==5 || kind==ASSISTANT){
        metric(x,y,"PASSED",lab_count(PASSED),MINT);
        metric(x,y+21,"FAILED",lab_count(FAILED),PINK);
        metric(x,y+42,"SKIPPED",lab_count(SKIPPED),AMBER);
    }else if(kind==4||kind==RUNNING){
        metric(x,y,"RESIDENT JOBS",resident_count(),MINT);
        metric(x,y+21,"ACTIVE SLICES",resident_slices(),ICE);
        metric(x,y+42,"SYSTEM CALLS",ucalls,PAPER);
    }else if(kind==2){
        metric(x,y,"USABLE KiB",usable_kib,MINT);metric(x,y+21,"ALLOCATED PAGES",allocated_pages,ICE);
        metric(x,y+42,"PAGE SIZE",4096,PAPER);
    }else{
        unsigned used=0,total=0;
        for(int i=0;i<MC_FILES;i++)if(ramfiles[i].used){used++;total+=ramfiles[i].length;}
        metric(x,y,"FILES IN RAM",used,MINT);
        metric(x,y+21,"BYTES IN USE",total,ICE);
        metric(x,y+42,"GENERATION",diskgen,PAPER);
    }
}
static void draw_window(unsigned id){
    struct window *v=&win[id];
    int x=v->b.x,y=v->b.y,w=v->b.w,h=v->b.h;
    uint32_t color=hues[v->kind];
    rect(x+4,y+5,w,h,0x050d17);
    rect(x,y,w,h,id==active?color:0x39516a);
    rect(x+1,y+1,w-2,h-2,0x091421);
    rect(x+1,y+1,w-2,29,id==active?0x20394c:0x192c40);
    rect(x+11,y+10,9,9,color);
    int pos=0;const char *title=window_name(id);
    for(;title[pos]&&pos*6+140<w;pos++)glyph(x+30+pos*6,y+11,title[pos],1,PAPER);
    if(6*pos+170<w)number(x+42+pos*6,y+11,id+1,1,MUTE);
    for(int j=0;j<4;j++){
        int a=x+w-26-j*26;
        rect(a,y+5,22,20,j==0?0x563342:0x2b4359);
        if(j==1){
            rect(a+6,y+10,10,9,PAPER);rect(a+7,y+12,8,6,0x2b4359);
        }else text(a+8,y+11,j==0?"X":j==2?"-":gui_window14(v)?(gui_visible14(v)?">":"<"):"R",1,j==0?0xffb6c3:PAPER);
    }
    int top=y+38,bottom=y+h-CMD_H-5;
    if(gui_visible14(v)&&(v->kind==7||v->kind==ASSISTANT)&&!v->plot){
        service_panel15(v,-1,-1);
    }else if(v->plot&&studio_cell_count()){
        draw_field(x+13,top,w-26,bottom-top-15);
        text(x+13,bottom-10,"PUBLIC BYTES    /    CLICK TO RETURN",1,ICE);
    }else{
        if(!v->scroll){
            if(v->kind>=FIRST)top=draw_app(v);
            else if(v->kind!=TERMINAL && bottom-top>=88+2*CMD_LINE){
                if((v->kind==3||v->kind==6)&&studio_cell_count())draw_field(x+11,top,w-22,76);
                else draw_status(v->kind,x+11,top,w-22);
                top+=88;
            }
        }
        if(!gui_visible14(v)||v->kind<FIRST)console_draw14(v,top,bottom);
    }
    if(gui_visible14(v))gui_footer14(v,-1);
    else command_draw14(v,id==active);
    for(int j=0;j<3;j++)rect(x+w-6-4*j,y+h-6,2+4*j,1,MUTE);
}
#include "previews19.inc"
void display_flush(void){
    if(!initialized||!dirty)return;
    if(wm_locked()){wm_cover_draw();video_present();dirty=0;return;}
    desktop_frames15++;
    sync_view();
    unsigned original=lite_view();
    wallpaper();
    for(unsigned j=0;j<nz;j++)if(win[z[j]].visible){
        unsigned id=z[j];
        if(win[id].kind==WORKSPACE)lite_select_view(views[id]);
        draw_window(id);if(r17_extra())capture19(id);
    }
    lite_select_view(original);
    if(r17_extra())preview19();
    gui_overlay14();
    if(current()->plot==2)current()->plot=1;
    video_present();dirty=0;
}
void dashboard(void){dirty=1;}
void boot_banner(void){
    if(initialized){
        struct window *w=current();w->line=w->scroll=w->plot=w->rows[0].len=0;w->count=1;dirty=1;
        return;
    }
    initialized=1;
    int a=fb->width,b=fb->height,side=clamp(a/3,270,420),height=b-TOPBAR-BOTTOM-20;
    lattice_init();
    int main=create(WORKSPACE,(struct box){16,TOPBAR+8,a-side-44,height});
    create(FIRST,(struct box){a-side-16,TOPBAR+8,side,height/2-6});
    color_print("Select a cell or type help.\n",ICE);wm_prompt();
    create(7,service_box15());
    event17("R17 desktop ready",1);
    color_print("System Center   /   F1 to F12\n",AMBER);
    print("Select a tab, then Report for the detailed view.\n");wm_prompt();
    /* Keep the two original workspaces ready in the taskbar. */
    win[1].visible=win[2].visible=0;
    maximize(main);
}
void welcome(void){
    if(diskready)wm_pin_profile(ACCESS,pin_current());
    color_print("HEX OS Lite   /   Type tools for commands.\n",ICE);
    if(diskready)print("Data disk ready. Select Save disk to commit.\n");
    else color_print("RAM only. Files clear on reboot.\n",AMBER);
    wm_prompt();serial_text("mc8> ");display_flush();
}
/* Last-resort panic display. Bypass history, colors, dashboard, clipping
 * helpers, memory allocation and the normal rendering path entirely. */
void panic_screen(const char *details) {
    if (!fb || !fb->address || fb->bpp!=32 || fb->width<480 ||
        fb->height<180 || fb->pitch<4*fb->width || fb->pitch%4) return;
    unsigned stride=(unsigned)fb->pitch/4;
    volatile uint32_t *pixels=fb->address;
    for(unsigned y=8;y<176;y++)for(unsigned x=8;x<470;x++)
        {int bright=y<14||y>=170;
        pixels[y*stride+x]=bright?0x00ffffff:0;video_emergency(x,y,bright);}
    const char *parts[]={"MC-8 KERNEL PANIC\n",details,"\nCPU HALTED"};
    unsigned x=26,y=28;
    for(unsigned i=0;i<3;i++)for(const char *p=parts[i];*p;p++) {
        if(*p=='\n'){x=26;y+=20;continue;}
        if(x>448 || y>150 || *p<32 || *p>126)continue;
        const uint8_t *g=font[*p-32];
        for(unsigned dy=0;dy<14;dy++)for(unsigned dx=0;dx<10;dx++)
            if(g[dy/2]&(16u>>(dx/2))){pixels[(y+dy)*stride+x+dx]=0x00ffffff;video_emergency(x+dx,y+dy,1);}
        x+=12;
    }
}
