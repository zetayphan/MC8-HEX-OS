/* Layout cache. Fragments are ordered by both document offset and Y.
   The fragment list stores complete rows, including wrapped link targets. */
typedef struct {
    unsigned first;
    int x,y,h,align,left;
} Row13;
static void flush_row(Row13 *row,int blank){
    int delta=doc.edge-row->x;
    if(delta<0)delta=0;
    if(row->align&CENTER)delta/=2;
    else if(!(row->align&RIGHT))delta=0;
    for(unsigned j=row->first;j<doc.nfrag;j++){
        Fragment *f=&doc.frag[j];
        f->x+=delta;f->h=row->h;f->y=row->y;
    }
    row->y+=row->h?row->h:blank;
    row->first=doc.nfrag;
    row->x=row->h=row->align=0;
}
static int ceiling(void){return doc.height>doc.view?doc.height-doc.view:0;}
static void clamp(void){
    int max=ceiling();
    if(doc.scroll>max)doc.scroll=max;
    if(doc.scroll<0)doc.scroll=0;
}
static unsigned after(unsigned pos){
    unsigned lo=0,hi=doc.nfrag;
    while(lo<hi){
        unsigned m=(lo+hi)/2;
        Fragment *f=&doc.frag[m];
        if(f->start+f->n<=pos)lo=m+1;else hi=m;
    }
    return lo;
}
static unsigned first_visible(void){
    unsigned lo=0,hi=doc.nfrag;
    while(lo<hi){
        unsigned m=(lo+hi)/2;
        Fragment *f=&doc.frag[m];
        if(f->y+f->h<=doc.scroll)lo=m+1;else hi=m;
    }
    return lo;
}
static void position(unsigned offset){
    unsigned k=after(offset);
    doc.scroll=k<doc.nfrag?doc.frag[k].y-5:ceiling();
    clamp();
}
static void layout(int width,int height){
    if(width<36)width=36;
    if(width>16384)width=16384;
    if(height<1)height=1;
    if(height>16384)height=16384;
    doc.view=height;
    if(doc.width==width){clamp();return;}
    unsigned first=first_visible(),prior=doc.scroll&&first<doc.nfrag?doc.frag[first].start:0;
    doc.width=width;doc.margin=width>=600?21:width>=260?14:width>=120?9:4;
    doc.edge=width-doc.margin-7;
    doc.nfrag=doc.cut=0;
    Row13 row={.y=8};
    for(unsigned r=0;r<doc.nruns&&!doc.cut;r++){
        Run *run=&doc.run[r];Face f=run->face;
        unsigned i=run->start,end=(r+1<doc.nruns?doc.run[r+1].start:doc.bytes);
        row.y+=run->gap;
        int inset=f.inset,room=(doc.edge-doc.margin)/3;
        if(inset>room)inset=room;
        int scale=((f.flags&DOUBLE)&&width>=108)?2:1;
        int cw=6*scale,lh=scale==2?23:14;
        while(i<end){
            if(doc.text[i]=='\n'){
                flush_row(&row,lh);i++;continue;
            }
            if(!row.h){
                row.left=doc.margin+inset;row.x=row.left;row.align=f.flags&ALIGNMENT;
                if(!(f.flags&PRE))while(i<end&&doc.text[i]==' ')i++;
                if(i==end||doc.text[i]=='\n')continue;
            }
            int available=(doc.edge-row.x)/cw;
            if(available<=0){flush_row(&row,0);continue;}
            unsigned stop=i,j=0;
            while(stop<end&&stop-i<(unsigned)available&&doc.text[stop]!='\n'){
                if(doc.text[stop]==' ')j=stop+1;
                stop++;
            }
            int wrap=stop<end&&doc.text[stop]!='\n';
            if(wrap&&doc.text[stop]!=' '&&!(f.flags&PRE)){
                if(j>i)stop=j;
                else if(row.h){flush_row(&row,0);continue;}
            }
            if(doc.nfrag==FRAG_CAP){doc.cut=1;break;}
            doc.frag[doc.nfrag++]=(Fragment){i,0,row.x,stop-i,r,scale,0};
            row.x+=(int)(stop-i)*cw;
            if(row.h<lh)row.h=lh;
            i=stop;
            if(wrap){
                if(!(f.flags&PRE))while(i<end&&doc.text[i]==' ')i++;
                if(i<end&&doc.text[i]!='\n')flush_row(&row,0);
            }
        }
    }
    flush_row(&row,0);
    doc.height=row.y+8+(doc.cut?22:0);
    if(prior)position(prior);else clamp();
}
void render13_load(const char *source,unsigned bytes,int plain){
    int width=doc.width?doc.width:480,view=doc.view?doc.view:160;
    doc.bytes=doc.nlinks=doc.nfrag=doc.nruns=doc.ntargets=doc.used=0;
    doc.width=doc.height=doc.scroll=doc.match=doc.matchlen=doc.truncated=doc.cut=0;
    doc.title[0]=doc.search[0]=0;doc.paper=PAPER;
    if(!source)bytes=0;
    Slice input={source,bytes>HTML_BYTES?HTML_BYTES:bytes};
    parse(input,plain);
    if(doc.truncated||bytes>HTML_BYTES){
        doc.run[doc.nruns++]=(Run){(Face){.fg=0x783a1c,.bg=0xffe4bb,.row_bg=doc.paper,.flags=BOLD},doc.bytes,0};
        const char *msg="\n[ Page shortened at the document limit ]";
        while(*msg)doc.text[doc.bytes++]=*msg++;
    }
    doc.text[doc.bytes]=0;
    layout(width,view);
}
const char *render13_title(void){return doc.title;}
unsigned render13_links(void){return doc.nlinks;}
const char *render13_href(unsigned i){return i<doc.nlinks?doc.meta+doc.links[i]:0;}
void render13_scroll(int pixels){
    int64_t offset=(int64_t)doc.scroll+pixels;
    doc.scroll=offset<0?0:offset>ceiling()?ceiling():(int)offset;
}
int render13_y(void){return doc.scroll;}
int render13_height(void){return doc.height;}
int render13_find(const char *needle){
    unsigned n=length(needle,sizeof doc.search);
    if(!n||n>=sizeof doc.search||n>doc.bytes)return 0;
    int same_query=n==doc.matchlen;
    for(unsigned i=0;i<n;i++){
        if(lower(needle[i])!=lower(doc.search[i]))same_query=0;
        doc.search[i]=needle[i];
    }
    doc.search[n]=0;
    unsigned start=same_query?doc.match+doc.matchlen:0;
    doc.matchlen=0;
    for(unsigned i=0;i<doc.bytes;i++){
        unsigned p=start+i;
        if(p>=doc.bytes)p-=doc.bytes;
        if(p+n>doc.bytes)continue;
        unsigned k=0;
        while(k<n&&lower(needle[k])==lower(doc.text[p+k]))k++;
        if(k==n&&after(p)<doc.nfrag){
            doc.match=p;doc.matchlen=n;
            position(p);return 1;
        }
    }
    return 0;
}
int render13_anchor(const char *id){
    if(!id)return 0;
    if(*id=='#')id++;
    char decoded[256];unsigned n=0;
    while(*id){
        if(n==sizeof decoded-1)return 0;
        unsigned v=(unsigned char)*id++;
        if(v=='%'&&id[0]&&id[1]&&nybble(id[0])>=0&&nybble(id[1])>=0){
            v=16*nybble(id[0])+nybble(id[1]);id+=2;
        }
        if(!v)return 0;
        decoded[n++]=(char)v;
    }
    if(!n){doc.scroll=0;return 1;}
    for(unsigned i=0;i<doc.ntargets;i++){
        Target a=doc.targets[i];const char *name=doc.meta+a.off;
        if(equal((Slice){name,length(name,256)},(Slice){decoded,n},0)){
            position(a.pos);return 1;
        }
    }
    if(is((Slice){decoded,n},"top")){doc.scroll=0;return 1;}
    return 0;
}
static int bounds(int w,int h){return w>=36&&h>=8&&w<=16384&&h<=16384;}
static int slider(int h){
    int size=(int)((int64_t)h*h/doc.height);
    if(size<12)size=12;
    if(size>h-2)size=h-2;
    return size;
}
int render13_pick(int x,int y,int width,int height){
    if(!bounds(width,height)||x<0||x>=width||y<0||y>=height)return -1;
    layout(width,height);
    if(x>=width-7&&ceiling()){
        int size=slider(height);
        int64_t n=(int64_t)(y-size/2)*ceiling()/(height-size);
        doc.scroll=n>ceiling()?ceiling():n<0?0:(int)n;
        return -1;
    }
    int py=doc.scroll+y;
    for(unsigned i=first_visible();i<doc.nfrag;i++){
        Fragment *f=&doc.frag[i];
        if(f->y>py)break;
        if(py>=f->y+f->h||x<f->x||x>=f->x+f->n*f->scale*6)continue;
        int sy=f->y-doc.scroll+(f->h-7*f->scale)/2;
        if(sy<0||sy+7*f->scale>height)continue;
        return (int)doc.run[f->run].face.link-1;
    }
    return -1;
}
static void band(int x,int y,int w,int h,unsigned color,int y0,int y1){
    if(y+h>y1)h=y1-y;
    if(y<y0){h-=y0-y;y=y0;}
    if(w>0&&h>0)rect(x,y,w,h,color);
}
static void paint_fragment(const Fragment *f,int left,int top,int bottom){
    Face style=doc.run[f->run].face;
    int x=left+f->x,y=top+f->y-doc.scroll,scale=f->scale,step=scale*6;
    int w=f->n*step,base=y+(f->h-7*scale)/2;
    uint32_t fg=style.fg,bg=style.bg;
    /* Paint each block background once. Multiple inline runs can share a row. */
    if(style.row_bg!=doc.paper&&(f==doc.frag||f[-1].y!=f->y))
        band(left+doc.margin,y,doc.edge-doc.margin,f->h,style.row_bg,top,bottom);
    if(doc.text[f->start]==1){
        band(left+doc.margin,y+f->h/2,doc.edge-doc.margin,1,mix(bg,mix(fg,bg)),top,bottom);return;
    }
    if((style.flags&QUOTE)&&f->x>=7)
        band(left+doc.margin-3,y,2,f->h,accent(bg),top,bottom);
    if(bg!=style.row_bg)band(x,y,w,f->h,bg,top,bottom);
    if(base<top||base+7*scale>bottom)return;
    if(style.flags&INLINE_BOX)band(x,y+f->h-1,w,1,mix(fg,bg),top,bottom);
    if(style.flags&EMPH)fg=mix(fg,mix(bg,fg));
    char text[128];
    for(unsigned i=0;i<f->n;){
        unsigned n=0;
        unsigned pos=f->start+i;
        int selected=doc.matchlen&&pos>=doc.match&&pos<doc.match+doc.matchlen;
        while(i+n<f->n&&n<sizeof text-1){
            unsigned a=pos+n;
            if((doc.matchlen&&a>=doc.match&&a<doc.match+doc.matchlen)!=selected)break;
            text[n++]=doc.text[a];
        }
        int draw_x=x+i*step;
        text[n]=0;
        if(selected)band(draw_x,y,step*n,f->h,0xffd364,top,bottom);
        unsigned color=selected?0x382900:fg;
        native_text(draw_x,base,text,scale,color);
        if(style.flags&BOLD)native_text(draw_x+1,base,text,scale,color);
        if(style.flags&UNDER)band(draw_x,base+7*scale+1,n*step,1,color,top,bottom);
        if(style.flags&STRIKE)band(draw_x,base+3*scale,n*step,1,color,top,bottom);
        i+=n;
    }
}
void render13_draw(int x,int y,int width,int height){
    if(x<0||y<0||x>65535||y>65535||!bounds(width,height))return;
    layout(width,height);
    rect(x,y,width,height,doc.paper);
    for(unsigned i=first_visible();i<doc.nfrag;i++){
        Fragment *f=&doc.frag[i];
        if(f->y>=doc.scroll+height)break;
        paint_fragment(f,x,y,y+height);
    }
    if(doc.cut&&width>=108&&doc.height-doc.scroll<=height+2)
        native_text(x+doc.margin,y+height-8,"[Layout limit]",1,accent(doc.paper));
    if(ceiling()){
        int size=slider(height);
        int off=(int)((int64_t)(height-size)*doc.scroll/ceiling());
        unsigned track=mix(doc.paper,mix(doc.paper,dark(doc.paper)?0x6989ad:0xb4c7d9));
        rect(x+width-6,y,6,height,track);
        rect(x+width-5,y+off,4,size,dark(doc.paper)?0x7aafc4:0x6789a7);
    }
}
_Static_assert(sizeof doc+sizeof rules+sizeof stack+sizeof css<=1300000,"bounded R13 viewer");
