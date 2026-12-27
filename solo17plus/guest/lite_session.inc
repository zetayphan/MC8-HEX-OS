/* User-controlled checkpoints for the desktop. No process state, terminal
   transcripts, commands, clipboard contents, or PINs are part of this file.
   The encoding is ASCII for compatibility with Lite's text-only backups. */
#include "wm_layout.h"
static struct layout_record session_layout12;
typedef struct {
    uint32_t magic,year,month,style,pen,paper,ink[10],tab;
    uint8_t paint[2048],wall[2048];
    QCircuit circuit;
    unsigned layout[768];
    struct {
        char name[MC_NAME],text[MC_DATA],base[MC_DATA];
        unsigned dirty,exists,top;
    } doc[16];
} DesktopState;
static DesktopState saved_ui;
/* Version 9 stores an optional RGB editor and wallpaper after the R8
   desktop prefix. Reuse the idle image decoder's buffers while dispatching
   a session command. Both planes and the UI share one zlib checksum. */
typedef struct {
    uint32_t width,height,wall_w,wall_h,mode,brush,tool,eraser,ellipse;
} SessionPaint;
enum { SESSION_LIMIT=MC_DATA*1000, SESSION_RAW=sizeof(DesktopState)+sizeof(SessionPaint)+6*HD_PIXELS+sizeof(struct layout_record) };
_Static_assert(sizeof pic.file>=SESSION_LIMIT/2 && sizeof pic.pixels>=SESSION_LIMIT &&
               sizeof pic.pixels>=SESSION_RAW,"desktop staging");
static int session_prefix(const char *p){
    return lx_prefix(p,"MC8DS8-")||lx_prefix(p,"MC8DS9-")||lx_prefix(p,"MC8DSA-")||lx_prefix(p,"MC8DSB-");
}
static int session_write(const char *name,unsigned n){
    /* Validate replace and capacity before retiring any old records. */
    int old=mc_blob_size(name);
    char p[MC_NAME];
    if(old>=0){
        int id=ram_index(name);
        if(old<8||!session_prefix(ramfiles[id].data))return 0;
    }
    unsigned used=old>0?(old+MC_DATA-1)/MC_DATA:0,parts=(n+MC_DATA-1)/MC_DATA;
    unsigned free=used;
    for(unsigned i=0;i<MC_FILES;i++)free+=!ramfiles[i].used;
    if(parts>free)return 0;
    for(unsigned j=used;j<parts+!(n%MC_DATA);j++)
        if(!mc_blob_name(p,name,j)||ram_index(p)>=0)return 0;
    for(unsigned j=0;j<used;j++){
        mc_blob_name(p,name,j);int i=ram_index(p);
        if(i>=0)memset(ramfiles+i,0,sizeof *ramfiles);
    }
    return mc_blob_write(name,pic.pixels,n)==(int)n;
}
static int session_capture(void){
    DesktopState *s=&saved_ui;
    memset(s,0,sizeof *s);s->magic=0x3853444d;
    s->year=year;s->month=month;s->style=theme;s->pen=pen;s->paper=backdrop.enabled;s->tab=lx_doc;
    memcpy(s->paint,canvas,2048);memcpy(s->wall,backdrop.art,2048);memcpy(s->ink,inks,sizeof inks);
    s->circuit=qcode;
    struct layout_record *layout=&session_layout12;
    if(!wm_layout(layout,sizeof *layout,0))return 0;
    int wide=layout->count>12;
    for(unsigned i=0;i<layout->count;i++){
        const struct layout_args *a=layout->args+i;
        if(a->imported&&(a->origin!=layout->desk||a->fresh||*a->date||*a->path||*a->draft))wide=1;
    }
    if(!wide)memcpy(s->layout,layout,8+layout->count*sizeof layout->row[0]);
    for(unsigned i=0;i<16;i++){
        Document *d=lx_docs+i;
        if(!*d->path)continue;
        memcpy(s->doc[i].name,d->path,lx_len(d->path)+1);
        memcpy(s->doc[i].text,d->text,lx_len(d->text)+1);
        memcpy(s->doc[i].base,d->base,lx_len(d->base)+1);
        s->doc[i].dirty=d->dirty;s->doc[i].exists=d->exists;s->doc[i].top=d->top;
    }
    int rgb=hd.width||hd.wall_w;
    unsigned used=sizeof *s;
    memcpy(pic.pixels,s,sizeof *s);
    if(rgb){
        SessionPaint meta={hd.width,hd.height,hd.wall_w,hd.wall_h,hd.mode,hd.brush,
                           art.tool,hd.erasing,hd.ellipse};
        memcpy(pic.pixels+used,&meta,sizeof meta);used+=sizeof meta;
        memcpy(pic.pixels+used,hd_pixels(),3*hd_area());used+=3*hd_area();
        memcpy(pic.pixels+used,hd.wall,3*hd.wall_w*hd.wall_h);used+=3*hd.wall_w*hd.wall_h;
    }
    if(wide){memcpy(pic.pixels+used,layout,sizeof *layout);used+=sizeof *layout;}
    int len=mc_deflate(pic.pixels,used,pic.file,(SESSION_LIMIT-8)/2,MC_ZLIB);
    if(len<=0)return 0;
    const char *hex="0123456789abcdef";
    memcpy(pic.pixels,wide?(rgb?"MC8DSB-":"MC8DSA-"):(rgb?"MC8DS9-":"MC8DS8-"),7);
    for(int j=0;j<len;j++){
        pic.pixels[7+2*j]=hex[pic.file[j]>>4];pic.pixels[8+2*j]=hex[pic.file[j]&15];
    }
    return session_write("desktop.session",7+2*len);
}
static int session_digit(unsigned char c){return c>='0'&&c<='9'?c-'0':c>='a'&&c<='f'?c-'a'+10:-1;}
static int session_restore(int safe){
    if(lp_dirty()){print("Save pending drafts before restoring\n");return 0;}
    int n=mc_blob_read("desktop.session",pic.pixels,SESSION_LIMIT);
    if(n<9||!(n&1)||!session_prefix((const char*)pic.pixels))return 0;
    int wide=pic.pixels[5]=='A'||pic.pixels[5]=='B';
    int rgb=pic.pixels[5]=='9'||pic.pixels[5]=='B';
    for(int j=7;j<n;j+=2){
        int a=session_digit(pic.pixels[j]),b=session_digit(pic.pixels[j+1]);
        if(a<0||b<0)return 0;
        pic.file[(j-7)/2]=a*16+b;
    }
    DesktopState *s=&saved_ui;
    SessionPaint meta={0};
    int bytes=mc_inflate(pic.file,(n-7)/2,pic.pixels,SESSION_RAW,MC_ZLIB);
    struct layout_record *layout=&session_layout12;
    if(bytes<(int)sizeof *s)return 0;
    if(wide){
        if((unsigned)bytes<sizeof *s+sizeof *layout)return 0;
        bytes-=sizeof *layout;memcpy(layout,pic.pixels+bytes,sizeof *layout);
    }
    if(rgb){
        if((unsigned)bytes<sizeof *s+sizeof meta)return 0;
        memcpy(&meta,pic.pixels+sizeof *s,sizeof meta);
        if(meta.width>HD_W||meta.height>HD_H||meta.wall_w>HD_W||meta.wall_h>HD_H||
           (!meta.width)!=(!meta.height)||(!meta.wall_w)!=(!meta.wall_h)||
           (!meta.width&&meta.mode)||meta.mode>PHOTO_EDIT||meta.brush>48||
           meta.eraser>1||meta.ellipse>1||meta.tool>P_PICK||
           (unsigned)bytes!=sizeof *s+sizeof meta+3*(meta.width*meta.height+meta.wall_w*meta.wall_h))return 0;
    }else if(bytes!=sizeof *s)return 0;
    memcpy(s,pic.pixels,sizeof *s);
    if(s->magic!=0x3853444d||s->tab>=16||s->style>2||s->pen>9||s->paper>1||
       s->year<1||s->year>9999||s->month<1||s->month>12||
       !s->circuit.width||s->circuit.width>8||s->circuit.length>100)return 0;
    for(unsigned i=0;i<s->circuit.length;i++){
        QGate g=s->circuit.gate[i];
        if((g.op!='x'&&g.op!='y'&&g.op!='z'&&g.op!='s'&&g.op!='h'&&g.op!='t'&&g.op!='c')||
           g.target>=s->circuit.width||g.control>=s->circuit.width||(g.op=='c'&&g.target==g.control))return 0;
    }
    for(int j=0;j<2048;j++)if(s->wall[j]>9||s->paint[j]>9)return 0;
    for(unsigned j=0;j<10;j++)if(s->ink[j]>0xffffff)return 0;
    for(unsigned i=0;i<16;i++)if(*s->doc[i].name){
        if(s->doc[i].name[MC_NAME-1]||!zname(s->doc[i].name)||s->doc[i].text[MC_DATA-1]||
           s->doc[i].base[MC_DATA-1]||s->doc[i].top>=MC_DATA||s->doc[i].dirty>1||s->doc[i].exists>1)return 0;
        for(unsigned j=0;j<i;j++)if(str_eq(s->doc[i].name,s->doc[j].name))return 0;
    }
    if(!wide){
        if(s->layout[0]>12)return 0;
        memset(layout,0,sizeof *layout);
        memcpy(layout,s->layout,8+s->layout[0]*sizeof layout->row[0]);
    }
    if(!safe&&!wm_layout(layout,sizeof *layout,1))return 0;
    memset(lx_docs,0,sizeof lx_docs);
    for(int i=0;i<16;i++)if(*s->doc[i].name){
        Document *d=lx_docs+i;
        memcpy(d->path,s->doc[i].name,MC_NAME);memcpy(d->text,s->doc[i].text,MC_DATA);
        memcpy(d->base,s->doc[i].base,MC_DATA);
        d->top=s->doc[i].top;d->dirty=s->doc[i].dirty;d->exists=s->doc[i].exists;
    }
    lx_doc=s->tab;year=s->year;month=s->month;theme=s->style;pen=s->pen;backdrop.enabled=s->paper;
    memcpy(inks,s->ink,sizeof inks);memcpy(canvas,s->paint,sizeof canvas);memcpy(backdrop.art,s->wall,sizeof backdrop.art);
    memset(&art,0,sizeof art);memcpy(back,canvas,sizeof canvas);
#ifdef HAVE_PAINT_PREVIEW
    paint_preview_clear();
    if(rgb){
        const uint8_t *p=pic.pixels+sizeof *s+sizeof meta;
        hd.width=meta.width;hd.height=meta.height;hd.wall_w=meta.wall_w;hd.wall_h=meta.wall_h;
        hd.mode=meta.mode;hd.brush=meta.brush;art.tool=meta.tool;hd.ellipse=meta.ellipse;hd.erasing=meta.eraser;
        memcpy(hd_pixels(),p,3*hd_area());memcpy(hd.wall,p+3*hd_area(),3*hd.wall_w*hd.wall_h);
    }
#endif
    qcode=s->circuit;qsimulate();panel=HOME;
    if(!safe)wm_layout(layout,sizeof *layout,2);
    return 1;
}
static int session_enabled(void){
    int i=ram_index("desktop.resume");
    return i>=0&&!ramfiles[i].binary&&str_eq(ramfiles[i].data,"enabled");
}
int lite_session_save(void){APP11_SCOPE(A_LITE,0) 
    if(!session_enabled()||session_capture())return 1;
    print("Session capture failed. Check free space or use session off\n");return 0;
}
void lite_session_start(void){APP11_VOID(A_LITE) 
    if(session_enabled()&&!session_restore(0))print("Session unavailable. Use session safe to recover drafts.\n");
}
static int session_command(const char *s){
    const char *arg=take(s,"session");if(!arg)return 0;
    if(str_eq(arg,"on")||str_eq(arg,"save")){
        int ok=session_capture();
        if(ok&&*arg=='o')ok=lx_new("desktop.resume","enabled",1);
        print(ok?"Session captured. Use !save for disk persistence.\n":"Check desktop.session and free space\n");
    }else if(str_eq(arg,"off"))lx_result(lx_new("desktop.resume","off",1));
    else if(str_eq(arg,"restore")||str_eq(arg,"safe")){
        print(session_restore(*arg=='s')?"Session restored\n":"Restore cancelled. Check drafts, live tasks and session file\n");
    }else{
        print(session_enabled()?"Restore on boot enabled\n":"Manual restore\n");
        print("session save / restore / safe / on / off\n");
    }
    return 1;
}
/* Application-scoped settings and dirty state for the desktop controls. */
int resume18(int toggle){APP11_SCOPE(A_LITE,-1)
    int prev=session_enabled();
    if(toggle){
        if(prev){if(!lx_new("desktop.resume","off",1))return -1;}
        else if(!session_capture()||!lx_new("desktop.resume","enabled",1))return -1;
    }
    return session_enabled();
}
int guest_file_change18(void){APP11_SCOPE(A_LITE,0)
    for(unsigned i=0;i<16;i++)if(lx_docs[i].dirty)return 1;
    return 0;
}
