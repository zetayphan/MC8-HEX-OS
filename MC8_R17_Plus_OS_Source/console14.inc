/* Console for all guest windows. Coordinates are relative to the frame for
   input and absolute for painting. No heap, host fonts or display drivers. */
#include "assets/term_font.inc"
enum { CMD_H=34, CMD_LINE=18, CMD_CELL=8, CMD_X=60, CMD_BG=0x091421,
       CMD_SOFT=128, CMD_TEXT=0xc6d5e5 };

static void console_char14(int x,int y,char c,uint32_t fg,uint32_t bg){
    if(c==' ')return;
    if(c<32||c>126)c='?';
    /* Four bits of coverage per pixel. Reuse the palette until ink changes. */
    static uint32_t shades[16],last_fg=~0u,last_bg;
    if(fg!=last_fg||bg!=last_bg){
        last_fg=fg;last_bg=bg;
        for(unsigned i=1;i<16;i++){
            unsigned a=i+(i>>3),b=16-a;
            unsigned rb=((fg&0xff00ff)*a+(bg&0xff00ff)*b)>>4;
            unsigned g=((fg&0x00ff00)*a+(bg&0x00ff00)*b)>>4;
            shades[i]=(rb&0xff00ff)|(g&0x00ff00);
        }
    }
    for(unsigned row=0;row<14;row++){
        uint32_t bits=term_font[c-32][row];
        for(int j=0;bits;j++,bits>>=4)
            if(bits&15)pixel(x+j,y+row,shades[bits&15]);
    }
}
static void console_text14(int x,int y,const char *s,uint32_t fg,uint32_t bg){
    for(;*s;s++,x+=CMD_CELL)console_char14(x,y,*s,fg,bg);
}
static int console_len14(const char *s){
    int n=0;while(s[n])n++;return n;
}

/* Reflow all retained chunks into spans. A visual row uses at least half
   the available columns unless it ends a logical line. With MINW=254 the
   minimum is 13 bytes. Include one short or empty tail per history slot. */
enum { CMD_MIN_COLS=(MINW-28)/CMD_CELL, CMD_SPANS=HLINES*(2+COLS/(CMD_MIN_COLS/2)) };
struct cmd_span14 { unsigned short start,len; };
static struct cmd_span14 spans14[CMD_SPANS];
static char console_byte14(struct window *v,unsigned at){
    return v->rows[(at/COLS)%HLINES].s[at%COLS];
}
static unsigned console_layout14(struct window *v){
    unsigned width=(v->b.w-28)/CMD_CELL;
    unsigned first=(v->line+HLINES+1-v->count)%HLINES;
    unsigned n=0,begin=first*COLS;
    for(unsigned i=0;i<v->count;i++){
        unsigned slot=first+i;
        struct row *r=&v->rows[slot%HLINES];
        if(i+1==v->count&&!r->len)break; /* empty output insertion row */
        struct row *next=&v->rows[(slot+1)%HLINES];
        if(i+1<v->count&&next->len&&(next->color[0]&CMD_SOFT))continue;
        unsigned end=slot*COLS+r->len;
        do {
            unsigned size=end-begin;
            if(size>width){
                size=width;
                /* Prefer word boundaries, but always split long hex runs. */
                while(size>width/2 && console_byte14(v,begin+size-1)!=' ')size--;
                if(size==width/2)size=width;
            }
            if(n==CMD_SPANS)return n;
            spans14[n++]=(struct cmd_span14){begin,size};
            begin+=size;
        }while(begin<end);
        begin=(slot+1)*COLS;
    }
    return n;
}
static int console_rows14(struct window *v){
    return (v->b.h-CMD_H-5-38)/CMD_LINE;
}
/* Zero is live. In scrollback, hide panels and count wrapped rows from the
   bottom, plus one. Moving by a page leaves one line of shared context. */
void scroll_page(int direction){
    struct window *v=current();
    int total=console_layout14(v),rows=console_rows14(v),step=rows-1;
    v->plot=0;dirty=1;
    if(!total){v->scroll=0;return;}
    if(direction>0){
        int limit=1+(total>rows?total-rows:0);
        int next=v->scroll?v->scroll+step:1;
        if(!v->scroll&&v->kind==TERMINAL&&total<=rows)return;
        if(!v->scroll&&(v->kind==TERMINAL||(v->kind==FIRST+1&&terminal_panel14()==7)))
            next+=v->kind==TERMINAL?step:clamp((v->b.h-CMD_H-5-73)/CMD_LINE-1,1,step);
        v->scroll=clamp(next,1,limit);
    }else if(v->scroll){
        v->scroll=v->scroll>(unsigned)step?v->scroll-step:0;
        if((v->kind==TERMINAL||(v->kind==FIRST+1&&terminal_panel14()==7))&&v->scroll==1)v->scroll=0;
    }
}
static int console_match14(struct row *r,const char *s){
    for(unsigned k=0;s[k];k++)if(k>=r->len||r->s[k]!=s[k])return 0;
    return 1;
}
static void console_draw14(struct window *v,int top,int bottom){
    static const uint32_t colors[]={CMD_TEXT,MINT,ICE,AMBER,PINK};
    int x=v->b.x+13,w=v->b.w,rows=(bottom-top)/CMD_LINE;
    int total=console_layout14(v);
    if(rows<=0||!total)return;
    int limit=total>rows?total-rows:0;
    if(v->scroll>(unsigned)(limit+1))v->scroll=limit+1;
    int start=limit-(v->scroll?(int)v->scroll-1:0);
    if(total>rows){
        int track=rows*CMD_LINE-3,thumb=clamp(track*rows/total,8,track);
        int tx=v->b.x+w-7;
        rect(tx,top,2,track,0x18293e);
        rect(tx,top+(track-thumb)*start/limit,2,thumb,v->scroll?ICE:0x4c6781);
    }
    for(int row=0;row<rows&&start+row<total;row++){
        struct cmd_span14 span=spans14[start+row];
        unsigned at=span.start;
        struct row *r=&v->rows[(at/COLS)%HLINES];
        int prompt=!(at%COLS)&&r->len&&r->color[0]==1&&
            (console_match14(r,"mc8> ")||console_match14(r,"> "));
        uint32_t tint=0;
        if(!(at%COLS)&&r->len&&!(r->color[0]&CMD_SOFT)){
            if(console_match14(r,"PASS "))tint=MINT;
            if(console_match14(r,"FAIL "))tint=PINK;
            if(console_match14(r,"SKIP "))tint=AMBER;
        }
        int y=top+row*CMD_LINE+1;
        for(unsigned j=0;j<span.len;j++,at++){
            r=&v->rows[(at/COLS)%HLINES];
            unsigned ink=r->color[at%COLS]&7;
            uint32_t fg=tint&&j<4?tint:!ink&&prompt?0xf0f6ff:colors[ink];
            console_char14(x+j*CMD_CELL,y,r->s[at%COLS],fg,CMD_BG);
        }
    }
}
static int console_mode14(struct window *v){
    if(v->edit.used)return 0;
    if(v->kind==FIRST+1)return terminal_typing14();
    if(v->kind==FIRST+3)return nexus_typing14();
    if(v->kind==WORKSPACE)return lite_typing14();
    if(v->kind==FIRST+4&&omni_focus())return 3;
    return 0;
}
/* Keep room for the insertion point, continuation marks, overflow warning
   and the lower-right resize handle. Shared by painting and pointer input. */
static int console_input14(struct window *v,int *left){
    struct editor *e=&v->edit;
    int cells=(v->b.w-CMD_X-(e->overflow?68:30))/CMD_CELL;
    int limit=(int)e->used-cells+1;
    int p=(int)e->cursor;
    *left=limit<=0?0:clamp(p-cells+1+cells/4,0,limit);
    return cells;
}
static void command_click14(struct window *v,int px){
    if(v->scroll){v->scroll=0;dirty=1;return;}
    if(!v->edit.used)return;
    int left,cells=console_input14(v,&left);
    int col=clamp((px-CMD_X+CMD_CELL/2)/CMD_CELL,-1,cells);
    v->edit.cursor=clamp(left+col,0,v->edit.used);dirty=1;
}
static void command_draw14(struct window *v,int focused){
    struct editor *e=&v->edit;
    int x=v->b.x,w=v->b.w,y=v->b.y+v->b.h-CMD_H;
    unsigned bg=focused?0x11283a:0x101e2e,accent=focused?MINT:MUTE;
    rect(x+1,y,w-2,CMD_H-1,bg);
    rect(x+1,y,w-2,1,focused?0x31556a:0x203349);
    if(v->scroll){
        const char *s="History    PgUp / PgDn to scroll    End to return";
        if(32+CMD_CELL*console_len14(s)>w)s="History   PgDn / End to exit";
        console_text14(x+12,y+9,s,ICE,bg);return;
    }
    int mode=console_mode14(v);
    if(mode){
        const char *s=mode==2?"Find   Esc to cancel":
            mode==3?"Orbit   Arrows to rotate   Space to play   Esc to exit":
            "Editor   Ctrl+S save   Ctrl+Enter run   Esc for commands";
        if(32+CMD_CELL*console_len14(s)>w)s=mode==3?"Orbit   Esc for commands":"Editor   Esc for commands";
        if(v->b.h<198&&mode==1)s="Editor   F12 expand   Esc";
        console_text14(x+12,y+9,s,focused?ICE:MUTE,bg);return;
    }
    console_text14(x+13,y+9,"mc8>",accent,bg);
    int left,cells=console_input14(v,&left);
    if(left)console_char14(x+48,y+9,'<',ICE,bg);
    for(int j=0;j<cells&&left+j<(int)e->used;j++)
        console_char14(x+CMD_X+j*CMD_CELL,y+9,e->input[left+j],focused?PAPER:CMD_TEXT,bg);
    if(focused)rect(x+CMD_X+((int)e->cursor-left)*CMD_CELL-1,y+8,2,17,MINT);
    if(e->overflow)console_text14(x+w-54,y+9,"FULL",PINK,bg);
    if((int)e->used>left+cells)console_char14(x+CMD_X+cells*CMD_CELL+1,y+9,'>',ICE,bg);
    if(!focused||e->used)return;
    const char *hint=v->kind==TERMINAL?"Tab complete   PgUp history   Ctrl+L clear":
        v->kind==WORKSPACE?"Esc to hide   Alt+3 terminal":
        (v->kind==7||v->kind==ASSISTANT)?"Esc to return":
        v->kind==FIRST+1?"Tab complete   PgUp history   !help OS":
        v->kind>=FIRST?"Esc to hide   !help OS":"F11 next   F12 maximize";
    int offset=w-21-CMD_CELL*console_len14(hint);
    if(offset>=CMD_X+32)console_text14(x+offset,y+9,hint,MUTE,bg);
}
