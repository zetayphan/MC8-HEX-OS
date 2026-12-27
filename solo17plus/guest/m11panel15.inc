#include "blob.h"
/* M14 live inspector. Rendering is read-only and never advances the chip.
   A pulse adds one unit to the selected component and advances one tick. */
static int m11_node15, m11_channel15, m11_compare15, m11_check15;

static int view3d18, turn18, setup18;
static int speed17=1;
static const unsigned hz17[]={1,10,25,50,100};
void m12_tick17(uint64_t now){
    if(!m12_hz17())return;
    if(wm_locked()){m12_rate17(0,now);return;}
    static uint64_t painted;
    if(m12_due17(now)&&(now-painted>=5||!m12_hz17())){painted=now;dashboard();}
}

static int m11_digits15(char *s,int64_t v){
    unsigned n=0;
    if(v<0){s[n++]='-';v=-v;}
    unsigned l=n;
    do{s[n++]='0'+v%10;v/=10;}while(v);
    for(unsigned i=l,j=n-1;i<j;i++,j--){char t=s[i];s[i]=s[j];s[j]=t;}
    s[n]=0;return (int)n;
}
static void m11_label15(int x,int y,const char *s,int64_t n,unsigned fg,unsigned bg){
    char t[24];
    gui_text14(x,y,s,fg,bg);m11_digits15(t,n);
    gui_text14(x+8*console_len14(s),y,t,fg,bg);
}
static unsigned m11_abs15(int64_t delta){return (unsigned)(delta<0?-delta:delta);}
static int64_t m11_value15(unsigned a){return m11_compare15==2?
    (int64_t)m11_read(a)-m13_peer(a):m11_compare15?m11_delta(a):m11_read(a);}

static void m11_trace15(int x,int y,int w,int h,unsigned a,unsigned count){
    unsigned bg=0x101f33,range=1;
    rect(x,y,w,h,bg);
    m11_label15(x+8,y+5,"Word ",a,ICE,bg);
    if(w>260)m11_label15(x+w-108,y+5,"Ticks ",count,MUTE,bg);
    for(unsigned i=0;i<count;i++){
        unsigned abs=m11_abs15(m11_history(i,a));
        if(abs>range)range=abs;
    }
    /* Preserve both extrema when the history is wider than the chart.
       For short traces, draw a step plot rather than a solitary pixel. */
    int axis=y+22+(h-23)/2,amp=(h-30)/2,prev=axis;
    int pixels=w-14;
    rect(x+7,axis,pixels,1,0x38516c);
    if(!count)return;
    for(int i=0;i<pixels;i++){
        unsigned l=(unsigned)i*count/pixels,r=(unsigned)(i+1)*count/pixels;
        if(r==l)r++;
        int lo=0,hi=0;
        for(unsigned j=l;j<r;j++){
            int yy=axis-(int)((int64_t)m11_history(count-1-j,a)*amp/(int64_t)range);
            if(j==l){
                lo=i&&prev<yy?prev:yy;
                hi=i&&prev>yy?prev:yy;
            }else{if(yy<lo)lo=yy;if(yy>hi)hi=yy;}
            prev=yy;
        }
        rect(x+7+i,lo,1,hi-lo+2,MINT);
    }
}
/* The panel only handles RAM files. Disk persistence always goes through
   the same Save disk action as the rest of the workspace. */
enum { M13_SLOTS=128, M13_ROWS=4, M13_PAGES=53, M13_PARTS=(M11_SIZE16+MC_DATA-1)/MC_DATA };
static const char *const m11_paths16[]={
    "m14/run1.bin","m14/run2.bin","m14/run3.bin","m14/run4.bin",
    "m14/run5.bin","m14/run6.bin","m14/run7.bin","m14/run8.bin",
    "m14/run9.bin","m14/run10.bin","m14/run11.bin","m14/run12.bin",
    "m14/run13.bin","m14/run14.bin","m14/run15.bin","m14/run16.bin",
    "m14/run17.bin","m14/run18.bin","m14/run19.bin","m14/run20.bin",
    "m14/run21.bin","m14/run22.bin","m14/run23.bin","m14/run24.bin",
    "m14/run25.bin","m14/run26.bin","m14/run27.bin","m14/run28.bin",
    "m14/run29.bin","m14/run30.bin","m14/run31.bin","m14/run32.bin",
    "m14/run33.bin","m14/run34.bin","m14/run35.bin","m14/run36.bin",
    "m14/run37.bin","m14/run38.bin","m14/run39.bin","m14/run40.bin",
    "m14/run41.bin","m14/run42.bin","m14/run43.bin","m14/run44.bin",
    "m14/run45.bin","m14/run46.bin","m14/run47.bin","m14/run48.bin",
    "m14/run49.bin","m14/run50.bin","m14/run51.bin","m14/run52.bin",
    "m14/run53.bin","m14/run54.bin","m14/run55.bin","m14/run56.bin",
    "m14/run57.bin","m14/run58.bin","m14/run59.bin","m14/run60.bin",
    "m14/run61.bin","m14/run62.bin","m14/run63.bin","m14/run64.bin",
    "m14/run65.bin","m14/run66.bin","m14/run67.bin","m14/run68.bin",
    "m14/run69.bin","m14/run70.bin","m14/run71.bin","m14/run72.bin",
    "m14/run73.bin","m14/run74.bin","m14/run75.bin","m14/run76.bin",
    "m14/run77.bin","m14/run78.bin","m14/run79.bin","m14/run80.bin",
    "m14/run81.bin","m14/run82.bin","m14/run83.bin","m14/run84.bin",
    "m14/run85.bin","m14/run86.bin","m14/run87.bin","m14/run88.bin",
    "m14/run89.bin","m14/run90.bin","m14/run91.bin","m14/run92.bin",
    "m14/run93.bin","m14/run94.bin","m14/run95.bin","m14/run96.bin",
    "m14/run97.bin","m14/run98.bin","m14/run99.bin","m14/run100.bin",
    "m14/run101.bin","m14/run102.bin","m14/run103.bin","m14/run104.bin",
    "m14/run105.bin","m14/run106.bin","m14/run107.bin","m14/run108.bin",
    "m14/run109.bin","m14/run110.bin","m14/run111.bin","m14/run112.bin",
    "m14/run113.bin","m14/run114.bin","m14/run115.bin","m14/run116.bin",
    "m14/run117.bin","m14/run118.bin","m14/run119.bin","m14/run120.bin",
    "m14/run121.bin","m14/run122.bin","m14/run123.bin","m14/run124.bin",
    "m14/run125.bin","m14/run126.bin","m14/run127.bin","m14/run128.bin",
    "m13/run1.bin","m13/run2.bin","m13/run3.bin","m13/run4.bin",
    "m13/run5.bin","m13/run6.bin","m13/run7.bin","m13/run8.bin",
    "m13/run9.bin","m13/run10.bin","m13/run11.bin","m13/run12.bin",
    "m13/run13.bin","m13/run14.bin","m13/run15.bin","m13/run16.bin",
    "m13/run17.bin","m13/run18.bin","m13/run19.bin","m13/run20.bin",
    "m13/run21.bin","m13/run22.bin","m13/run23.bin","m13/run24.bin",
    "m13/run25.bin","m13/run26.bin","m13/run27.bin","m13/run28.bin",
    "m13/run29.bin","m13/run30.bin","m13/run31.bin","m13/run32.bin",
    "m13/run33.bin","m13/run34.bin","m13/run35.bin","m13/run36.bin",
    "m13/run37.bin","m13/run38.bin","m13/run39.bin","m13/run40.bin",
    "m13/run41.bin","m13/run42.bin","m13/run43.bin","m13/run44.bin",
    "m13/run45.bin","m13/run46.bin","m13/run47.bin","m13/run48.bin",
    "m13/run49.bin","m13/run50.bin","m13/run51.bin","m13/run52.bin",
    "m13/run53.bin","m13/run54.bin","m13/run55.bin","m13/run56.bin",
    "m13/run57.bin","m13/run58.bin","m13/run59.bin","m13/run60.bin",
    "m13/run61.bin","m13/run62.bin","m13/run63.bin","m13/run64.bin",
    "m12/run1.bin","m12/run2.bin","m12/run3.bin","m12/run4.bin",
    "m12/run5.bin","m12/run6.bin","m12/run7.bin","m12/run8.bin",
    "m12/run9.bin","m12/run10.bin","m12/run11.bin","m12/run12.bin",
    "m12/run13.bin","m12/run14.bin","m12/run15.bin","m12/run16.bin",
    "m11/run1.bin","m11/run2.bin","m11/run3.bin",
};
static uint8_t record18[M11_SIZE16];
static struct {
    int open,confirm,op,page;
    unsigned tag;
    const char *msg;
    char export_path[24];
} m11_runs16;

static void m11_home16(void){
    m11_runs16.open=m11_runs16.confirm=0;
    m11_runs16.msg=0;
}

/* Each output row uses at most 10+3+2+11 numeric characters, three
   commas and a newline, even with the largest possible tick. */
static int m11_draft16(const char *path){
    char name[MC_NAME];
    for(unsigned j=0;j<16;j++)
        if(lite_find16(j,name,0,0)&&str_eq(name,path))return 1;
    return 0;
}
static void m11_csv16(void){
    static char s[M11_WORDS*30+64];
    char *path=m11_runs16.export_path;
    const char *prefix="m14/live";
    int k=0;while(prefix[k]){path[k]=prefix[k];k++;}
    const char *header="tick,node,channel,raw_q16_16\n";
    int n=0;
    while(header[n]){s[n]=header[n];n++;}
    unsigned tick=m11_ticks();
    for(unsigned a=0;a<M11_WORDS;a++){
        n+=m11_digits15(s+n,tick);s[n++]=',';
        n+=m11_digits15(s+n,a/M11_COMPONENTS);s[n++]=',';
        n+=m11_digits15(s+n,a%M11_COMPONENTS);s[n++]=',';
        n+=m11_digits15(s+n,m11_read(a));s[n++]='\n';
    }
    s[n]=0;
    unsigned parts=(unsigned)n/MC_DATA+1;
    for(unsigned j=1;j<=MC_FILES+17;j++){
        int t=k+m11_digits15(path+k,j);
        path[t++]='.';path[t++]='c';path[t++]='s';path[t++]='v';path[t]=0;
        unsigned part=0;
        for(;part<parts;part++){
            char piece[MC_NAME];
            if(!mc_blob_name(piece,path,part)||ram_index(piece)>=0||m11_draft16(piece))break;
        }
        if(part!=parts)continue;
        if(mc_blob_write(path,(const uint8_t*)s,n)==n){m11_runs16.msg=path;return;}
        break;
    }
    m11_runs16.msg="No room for a new CSV file.";
}
/* Read every part of a run before exposing the controls. Existing runs
   have fixed size. In-place replacement is allowed only after the original
   tag, all part lengths and every open draft have been checked again. */
static int load_run18(int slot,struct m11_run16 *run,unsigned action){
    const char *path=m11_paths16[slot];
    int expected=slot<128?M11_SIZE16:slot<192?32848:slot<208?4112:1072;
    int size=mc_blob_read(path,record18,sizeof record18);
    if(size!=expected)return 0;
    for(unsigned i=0;i*MC_DATA<(unsigned)size;i++){
        char part[MC_NAME];
        if(!mc_blob_name(part,path,i))return 0;
        int index=ram_index(part);
        if(index<0||!ramfiles[index].binary)return 0;
    }
    return m11_open16(record18,size,run,action);
}
static void m11_act16(int slot,int op,int id,const struct m11_run16 *run){
    if(op==1){
        if(slot>=M13_SLOTS)return;
        const char *path=m11_paths16[slot];
        int ids[M13_PARTS];
        for(unsigned i=0;i<M13_PARTS;i++){
            char piece[MC_NAME];
            if(!mc_blob_name(piece,path,i)||m11_draft16(piece)){
                m11_runs16.msg="Close the open run file first.";return;
            }
            int j=ids[i]=ram_index(piece);
            if((id<0&&j>=0)||(id>=0&&(j<0||!ramfiles[j].binary))){
                m11_runs16.msg="Existing file conflict.";return;
            }
        }
        if(!m11_pack16(record18,sizeof record18,m11_node15,m11_channel15)){
            m11_runs16.msg="Check the selected node.";return;
        }
        if(id<0)m11_runs16.msg=mc_blob_write(path,record18,sizeof record18)==sizeof record18?
              "Run saved in RAM.":"No room for a new run.";
        else{
            for(unsigned i=0;i<M13_PARTS;i++){
                struct mc_ramfile *f=ramfiles+ids[i];
                for(unsigned j=0;j<f->length;j++)f->data[j]=record18[i*MC_DATA+j];
            }
            m11_runs16.msg="Run updated in RAM.";
        }
        return;
    }
    if(id<0||!load_run18(slot,0,op==2?M11_BASELINE16:M11_RESTORE16)){
        m11_runs16.msg="Cannot read this run.";return;
    }
    m11_node15=run->node;m11_channel15=run->channel;
    m11_compare15=op==2;
    m11_home16();
    gui_notify14(op==2?"Showing differences from the selected run.":"Run restored. Trace restarted.",1);
}

static void m11_draw_runs16(int x,int y,int w,int h,int px,int py){
    int paint=px<0,top=h>=330?60:36,bottom=h>=300?54:32;
    int area=h-top-bottom,wide=w>=660;
    int page=m11_runs16.page,legacy=page>=32,rows=page==52?3:M13_ROWS;
    const unsigned base=0x10192c,button=0x253f60;
    if(paint){
        rect(x,y,w,h,base);
        if(wide)text(x+4,y+8,legacy?(page==52?"M11  Import":page>=48?"M12  Import":"M13  Import"):"M14  Saved runs",2,MINT);
        else if(w>=505)gui_text14(x+4,y+8,legacy?"Import":"M14",MINT,base);
        if(top>=60)gui_text14(x+4,y+34,legacy?
            (w>=630?"Read-only. Restore, then save to a new M14 slot on pages 1-32.":"Read-only. Restore to migrate."):
            (w>=630?"M14 on 1-32. R18 on 33-48, R17 on 49-52 and R16 on 53.":"Older runs on pages 33-53."),MUTE,base);
        gui_button14(x+w-408,y,55,29,"Prev",ICE,button);
        m11_label15(x+w-340,y+8,"",page+1,PAPER,base);
        gui_text14(x+w-322,y+8,"/53",MUTE,base);
        gui_button14(x+w-294,y,56,29,"Next",ICE,button);
        gui_button14(x+w-230,y,123,29,"Export CSV",ICE,button);
        gui_button14(x+w-101,y,101,29,"Live map",MINT,0x184444);
    }else if(py>=0&&py<29&&px>=w-408){
        if(px<w-230){
            if(px<w-353)m11_runs16.page=(page+M13_PAGES-1)%M13_PAGES;
            else if(px>=w-294&&px<w-238)m11_runs16.page=(page+1)%M13_PAGES;
            else return;
            m11_runs16.confirm=0;m11_runs16.msg=0;
            return;
        }
        m11_runs16.confirm=0;
        if(px>=w-101)m11_home16();
        else if(px<w-107)m11_csv16();
        return;
    }
    for(int row=0;row<rows;row++){
        int i=page*M13_ROWS+row,display=i-(page==52?208:page>=48?192:legacy?128:0)+1;
        int t=top+area*row/rows,rh=area*(row+1)/rows-area*row/rows-4;
        if(!paint&&(py<t||py>=t+rh))continue;
        int id=ram_index(m11_paths16[i]);
        struct m11_run16 run={0};
        int valid=id>=0&&load_run18(i,&run,M11_INSPECT16);
        int prompt=m11_runs16.confirm==i+1;
        int bw=wide?100:74,bh=rh>=54?34:26,left=w-3*bw-6,by=t+(rh-bh)/2;
        unsigned bg=prompt?0x3e3133:i%2?0x1a2c45:0x18263d;
        if(paint){
            rect(x,y+t,w,rh,bg);rect(x,y+t,3,rh,prompt?AMBER:valid?MINT:id<0?MUTE:PINK);
            int cy=y+t+rh/2-7;
            if(prompt){
                gui_text14(x+10,cy,m11_runs16.op==1?"Replace saved run":"Restore live from run",AMBER,bg);
                m11_label15(x+177,cy,"",display,AMBER,bg);
            }else{
                int line=cy-(rh>=60?12:0);
                m11_label15(x+8,line,legacy?(page==52?"M11 ":page>=48?"M12 ":"M13 "):"Run ",display,PAPER,bg);
                if(valid){
                    m11_label15(x+65,line,w>=460?"Tick ":"T",run.tick,MINT,bg);
                    if(wide)m11_label15(x+215,line,"Changed ",run.changed,AMBER,bg);
                }else gui_text14(x+65,line,id<0?"Empty":"Invalid file",id<0?MUTE:PINK,bg);
                if(rh>=60){
                    gui_text14(x+10,cy+11,m11_paths16[i],MUTE,bg);
                    if(valid&&wide){
                        m11_label15(x+140,cy+11,"Node ",run.node,ICE,bg);
                        m11_label15(x+215,cy+11,"Channel ",run.channel,ICE,bg);
                    }
                }
                if(valid&&left>=450){
                    int span=left-327,amp=(rh-16)/2;
                    unsigned peak=M11_Q;
                    for(int k=0;k<M11_NODES;k++)if(run.peaks[k]>peak)peak=run.peaks[k];
                    for(int k=0;k<M11_NODES;k++){
                        int mag=1+(uint64_t)run.peaks[k]*amp/peak;
                        int l=k*span/M11_NODES,r=(k+1)*span/M11_NODES;
                        rect(x+315+l,y+t+rh/2+amp-mag,r>l?r-l:1,mag,run.peaks[k]?MINT:0x455474);
                    }
                }
            }
        }
        for(int j=0;j<3;j++){
            int l=left+j*bw;
            if(prompt&&j==0)continue;
            int enabled=prompt||((!legacy||j!=0)&&(valid||(id<0&&j==0)));
            const char *label=prompt?(j==1?"Confirm":"Cancel"):
                j==0?(legacy?(page==52?"R16":page>=48?"R17":"R18"):id<0?"Save":"Replace"):j==1?"Compare":"Restore";
            if(paint){
                gui_button14(x+l,y+by,bw-4,bh,label,enabled?
                    (prompt?(j==1?AMBER:PAPER):j==0?MINT:j==1?ICE:PAPER):MUTE,enabled?button:0x132037);
            }else if(enabled&&px>=l&&px<l+bw-4&&py>=by&&py<by+bh){
                m11_runs16.msg=0;
                m11_runs16.confirm=0;
                if(prompt){
                    if(j==2)return;
                    if(!valid||m11_runs16.tag!=run.tag){m11_runs16.msg="Run changed. Try again.";return;}
                    m11_act16(i,m11_runs16.op,id,&run);
                }else if(valid&&j!=1){
                    m11_runs16.confirm=i+1;m11_runs16.op=j+1;m11_runs16.tag=run.tag;
                }else m11_act16(i,j+1,id,&run);
                return;
            }
        }
    }
    if(paint){
        const char *hint="Use Save disk to keep your runs and CSV files.";
        const char *msg=m11_runs16.msg;
        gui_text14(x+5,y+h-bottom+8,msg?msg:bottom<54?hint:legacy?"Restore maps the original grid to 16x32.":"Save captures chip A, links and selection.",msg?MINT:MUTE,base);
        if(bottom>=54)gui_text14(x+5,y+h-21,hint,ICE,base);
    }
}

/* Isometric columns. Local (row,column) is rotated before reading the
   register grid. Render in depth order and test the same cap and sides,
   keeping the frontmost hit when multiple columns share a screen pixel. */
static unsigned intensity18(unsigned value,unsigned scale){
    unsigned lo=0,hi=60;
    while(lo<hi){
        unsigned mid=(lo+hi)/2;
        if((uint64_t)mid*mid*scale<(uint64_t)value*3600)lo=mid+1;
        else hi=mid;
    }
    return lo;
}
static unsigned peak_grid18(unsigned *peak){
    unsigned scale=M11_Q;
    for(int n=0;n<M11_NODES;n++){
        unsigned p=0;
        for(int k=0;k<M11_COMPONENTS;k++){
            unsigned mag=m11_abs15(m11_value15(n*M11_COMPONENTS+k));
            if(mag>p)p=mag;
        }
        peak[n]=p;
        if(p>scale)scale=p;
    }
    return scale;
}
static unsigned cap18(unsigned level){
    return m11_compare15?0x25253b+level*0x030100:0x193250+level*0x010302;
}
static void iso_grid18(int x,int y,int w,int h,int px,int py,const unsigned *peak,unsigned scale){
    int rows=turn18&1?32:16,cols=48-rows;
    int paint=px<0,dx=(w-4)/48,dy=h/68;
    if(dy<1)dy=1;
    int amplitude=h-48*dy-5;
    if(paint)rect(x,y,w,h,0x101f33);
    for(int depth=0;depth<=46;depth++)for(int row=0;row<rows;row++){
        int col=depth-row;
        if(col<0||col>=cols)continue;
        int n=turn18==0?row*32+col:turn18==1?(15-col)*32+row:
              turn18==2?511-(row*32+col):col*32+(31-row);
        unsigned level=intensity18(peak[n],scale);
        int high=2+level*amplitude/60;
        int cx=w/2+(col-row-(cols-rows)/2)*dx,cy=h-2-(47-depth)*dy;
        unsigned cap=n==m11_node15?0xffcb82:cap18(level);
        if(!paint){
            int off=px-cx;if(off<0)off=-off;
            if(off<dx){
                int span=(dx-off)*dy/dx;
                if(py>=cy-high-span&&py<=cy+span)m11_node15=n;
            }
            continue;
        }
        unsigned left=(cap&0xfefefe)>>1,right=(cap&0xfcfcfc)>>2;
        for(int j=1-dx;j<dx;j++){
            int k=j<0?-j:j,span=(dx-k)*dy/dx;
            int mid=y+cy-high;
            rect(x+cx+j,mid+span+1,1,high,j<0?left:right);
            rect(x+cx+j,mid-span,1,2*span+1,cap);
            if(dy>=3)rect(x+cx+j,mid+span,1,1,left);
        }
    }
    if(paint){
        char heading[]={'0'+turn18,0};
        text(x+6,y+6,"VIEW",1,MUTE);
        number(x+w-34,y+6,m11_node15,1,AMBER);
        text(x+w-65,y+6,"NODE",1,MUTE);
        text(x+38,y+6,heading,1,ICE);
        text(x+6,y+h-15,"PEAK",1,MUTE);
        number(x+38,y+h-15,peak[m11_node15],1,ICE);
    }
}
static void flat_grid18(int x,int y,int w,int h,int selected,int other,const unsigned *peak,unsigned scale){
    for(int n=0;n<M11_NODES;n++){
        int row=n/32,col=n%32,tx=x+col*w/32,ty=y+row*h/16;
        int tw=(col+1)*w/32-col*w/32-2,th=(row+1)*h/16-row*h/16-1;
        unsigned level=intensity18(peak[n],scale);
        unsigned bg=cap18(level);
        if(n==selected||n==other){
            rect(tx,ty,tw,th,n==other?AMBER:MINT);
            tx++;ty++;tw-=2;th-=2;
        }
        rect(tx,ty,tw,th,bg);
        char id[8];
        int digits=m11_digits15(id,n);
        unsigned ink=!m11_compare15&&level>=39?0x0c192d:PAPER;
        if(th>=17&&tw>=digits*8+2)gui_text14(tx+(tw-8*digits)/2,ty+(th-14)/2,id,ink,bg);
        else if(th>=7&&tw>=digits*6)text(tx+(tw-6*digits)/2,ty+(th-7)/2,id,1,ink);
    }
}
static int node_at18(int x,int y,int w,int h){
    if(x<0||y<0||x>=w||y>=h)return -1;
    return (((y+1)*16-1)/h)*32+((x+1)*32-1)/w;
}
static int source18,dest18=511,gain18=4,pick18,wirepage19;
static int every19=1,repeat19=1,break19=0;
static void automation_panel19(int x,int y,int w,int h,int px,int py){
    const unsigned bg=0x0c1729,box=0x1c304e;
    int draw=px<0,rh=(h-72)/5;
    unsigned word=m11_node15*M11_COMPONENTS+m11_channel15;
    const unsigned periods[]={1,4,8,16,32,64,128},reps[]={0,4,8,16,32,64,128},levels[]={0,1,2,4,8,16,32};
    if(draw){
        rect(x,y,w,h,bg);gui_text14(x+8,y+7,"M14 sequencer",MINT,bg);
        m11_label15(x+138,y+7,"N",m11_node15,ICE,bg);
        m11_label15(x+193,y+7,"C",m11_channel15,ICE,bg);
        gui_button14(x+w-106,y,103,25,"Live map",PAPER,box);
    }else if(py<26&&px>=w-106){setup18=0;return;}
    const char *labels[]={"Ticks between pulses","Pulses of +1 on A","Break at magnitude"};
    unsigned values[]={periods[every19],reps[repeat19],levels[break19]};
    for(int i=0;i<3;i++){
        int t=30+i*rh;
        if(draw){
            gui_button14(x+3,y+t,w-7,rh-3,"",PAPER,box);
            gui_text14(x+14,y+t+(rh-15)/2,labels[i],ICE,box);
            if(values[i])m11_label15(x+w-122,y+t+(rh-15)/2,"",values[i],MINT,box);
            else gui_text14(x+w-122,y+t+(rh-15)/2,"Off",MUTE,box);
            gui_text14(x+w-42,y+t+(rh-15)/2,">",MINT,box);
        }else if(py>=t&&py<t+rh){
            if(!i)every19=(every19+1)%7;
            else if(i==1)repeat19=(repeat19+1)%7;
            else break19=(break19+1)%7;
            return;
        }
    }
    if(draw){
        int yy=y+30+3*rh;
        m11_label15(x+8,yy+3,"Remaining ",m14_sequence(),PAPER,bg);
        m11_label15(x+172,yy+3,"History KiB ",m14_bytes()/1024,ICE,bg);
        gui_text14(x+8,yy+rh+3,m14_trigger()?"Breakpoint reached. Sequence stopped.":"Set pulse count to Off for a watch only.",MUTE,bg);
        gui_button14(x+3,y+h-35,w/2-6,31,"Clear",PAPER,box);
        gui_button14(x+w/2,y+h-35,w/2-4,31,"Arm and run",bg,MINT);
    }else if(py>=h-35){
        if(px<w/2)m14_automate(0,0,0,0);
        else{
            if(!reps[repeat19]&&!levels[break19]){gui_notify14("Set a pulse count or breakpoint.",0);return;}
            m14_automate(word,periods[every19],reps[repeat19],levels[break19]*M11_Q);
            m12_rate17(hz17[speed17],timer_ticks);setup18=0;
        }
    }
}
static void setup_panel18(int x,int y,int w,int h,int px,int py,struct m11_metrics m){
    const unsigned bg=0x0c1729,box=0x1c304e;
    if(setup18==2){automation_panel19(x,y,w,h,px,py);return;}
    int draw=px<0,wide=w>=670&&h>=300,left=w*51/100;
    int top=wide?77:57,bottom=h-(wide?87:55),gh=bottom-top;
    int rx=left+8,rw=w-rx,rh=gh/8;
    if(draw){
        rect(x,y,w,h,bg);
        gui_text14(x+6,y+7,wide?"M14   /   Links and experiments":"M14",MINT,bg);
        char linkpage[]="Links 1/8";linkpage[6]+=wirepage19;
        gui_button14(x+w-324,y,105,25,linkpage,PAPER,box);
        gui_button14(x+w-214,y,109,25,"Sequence",AMBER,box);
        gui_button14(x+w-100,y,100,25,"Live map",MINT,box);
        if(wide)gui_text14(x+6,y+33,"Select two nodes. Set a signed gain, then link. Select an existing link to edit it.",MUTE,bg);
        unsigned peaks[M11_NODES],scale=peak_grid18(peaks);
        flat_grid18(x,y+top,left,gh,source18,dest18,peaks,scale);
    }else if(py<26&&px>=w-324){
        if(px>=w-100)setup18=0;
        else if(px>=w-214)setup18=2;
        else wirepage19=(wirepage19+1)%8;
        return;
    }
    if(!draw&&py>=top&&py<bottom&&px<left){
        int node=node_at18(px,py-top,left,gh);
        if(node>=0){
            if(pick18)dest18=node;else source18=node;
            pick18=!pick18;
        }
        return;
    }
    char a[16]="From ",b[16]="To ",g[16]="Gain ";
    m11_digits15(a+5,source18);m11_digits15(b+3,dest18);m11_digits15(g+5,gain18);
    const char *buttons[]={a,b,"-",g,"+","Link","Remove"};
    const int pos[]={0,20,35,44,61,70,84,100};
    for(int i=0;i<7;i++){
        int l=w*pos[i]/100,r=w*pos[i+1]/100-3;
        if(draw)gui_button14(x+l,y+top-27,r-l,24,buttons[i],i==pick18?bg:i==5?MINT:i==6?AMBER:PAPER,
                             i==pick18?(i?AMBER:MINT):box);
        else if(py>=top-27&&py<top-3&&px>=l&&px<r){
            if(i<=1)pick18=i;
            else if(i==2&&gain18>-8){if(--gain18==0)--gain18;}
            else if(i==4&&gain18<8){if(++gain18==0)++gain18;}
            else if(i==3)gain18=-gain18;
            else if(i>=5){
                int ok=m13_set_wire(source18,dest18,i==5?gain18:0);
                if(!ok)gui_notify14(i==6?"No matching link.":"Use different nodes and at most 128 links.",0);
                else gui_notify14(i==6?"Link removed.":"Directed link stored on chip A.",1);
            }
            return;
        }
    }
    for(int i=0;i<16;i++){
        unsigned from=0,to=0;int amount=m13_wire(i+wirepage19*16,&from,&to);
        int l=rx+i/8*rw/2,t=top+(i%8)*rh;
        if(draw){
            unsigned bar=amount&&from==source18&&to==dest18?0x3e3851:0x172940;
            rect(x+l,y+t,rw/2-3,rh-1,bar);
            if(!amount){
                if(rh>=18)m11_label15(x+l+7,y+t+(rh-14)/2,"Empty ",i+1+wirepage19*16,MUTE,bar);
                continue;
            }
            char label[28];
            int n=m11_digits15(label,from);label[n++]=' ';label[n++]='>';label[n++]=' ';
            n+=m11_digits15(label+n,to);label[n++]=' ';label[n++]=' ';
            if(amount>0)label[n++]='+';
            m11_digits15(label+n,amount);
            if(rh>=18&&rw/2>=130)gui_text14(x+l+7,y+t+(rh-14)/2,label,amount>0?MINT:AMBER,bar);
            else if(rh>=7&&rw/2>=6*console_len14(label)+4)text(x+l+4,y+t+(rh-7)/2,label,1,amount>0?MINT:AMBER);
        }else if(amount&&px>=l&&px<l+rw/2&&py>=t&&py<t+rh){
            source18=from;dest18=to;gain18=amount;pick18=0;return;
        }
    }
    char focus[]="Use B",diff[]="A - B",swap[]="Swap B",fork[]="Fork B",count[]="A/B changes ";
    focus[4]+=m14_peer()?m14_peer()-1:0;diff[4]=swap[5]=count[2]=focus[4];fork[5]+=m14_peers();
    if(draw&&wide){
        gui_text14(x+6,y+bottom+6,"Fork A into B, C or D. All advance together. Use cycles the control.",PAPER,bg);
        gui_text14(x+6,y+bottom+28,"Swap resets history. Rewind ends comparisons.",MUTE,bg);
        if(m13_running())m11_label15(x+w-203,y+bottom+28,count,m.peer_changes,AMBER,bg);
    }
    const char *cmd[]={m14_peers()==3?"Full":fork,m11_compare15==2?"Live A":diff,swap,"End all",focus};
    for(int i=0;i<5;i++){
        int l=i*w/5,r=(i+1)*w/5-4;
        int enabled=i?m13_running():m14_peers()<3;
        if(draw)gui_button14(x+l,y+h-34,r-l,32,cmd[i],enabled?i==0?MINT:PAPER:MUTE,box);
        else if(enabled&&px>=l&&px<r&&py>=h-34&&py<h){
            if(!i)m13_fork();
            if(i==1){m11_compare15=m11_compare15==2?0:2;setup18=0;}
            if(i==2)m13_swap();
            if(i==3){m13_stop();if(m11_compare15==2)m11_compare15=0;}
            if(i==4)m14_select(m14_peer()%m14_peers()+1);
            return;
        }
    }
}

static void m11_panel15(int x,int y,int w,int h,int px,int py){
    enum {BASE15=0x0c1729, BOX15=0x152840};
    int paint=px<0;
    if(w<420||h<205){
        if(paint&&w>175&&h>=16)gui_text14(x+4,y+1,"Expand to inspect M14",MUTE,BASE15);
        return;
    }
    if(m11_runs16.open){
        m11_draw_runs16(x,y,w,h,px,py);
        if(!paint)dashboard();
        return;
    }
    struct m11_metrics m;
    m11_measure(&m);
    if((m11_compare15==1&&!m.marked)||(m11_compare15==2&&!m13_running()))m11_compare15=0;
    if(setup18){
        setup_panel18(x,y,w,h,px,py,m);
        if(!paint)dashboard();
        return;
    }
    int top=h>=310?40:28,footer=h-28,controls=footer-(h>=310?34:26),body=controls-top-6;
    int split=w<520?w/2:w*54/100,rw=w-split-8;
    int trace=body>=210?body/3:0,map=body-trace-(trace?6:0);
    int cols=body>=600?2:body>=166?4:8,rows=M11_COMPONENTS/cols;
    int right=x+split+8;
    if(!paint){
        if(py>=0&&py<top-2){
            if(px>=w-105){
                m12_rate17(0,timer_ticks);m11_runs16.open=1;
            }else if(px>=w-190){
                m12_rate17(0,timer_ticks);setup18=1;
                source18=m11_node15;dest18=source18==511?0:511;pick18=1;
            }else if(px>=w-243)view3d18=!view3d18;
            else if(px>=w-305){if(view3d18)turn18=(turn18+1)%4;else{m12_rate17(0,timer_ticks);setup18=2;}}
            else if(px>=w-423&&px<w-305&&w>=618){
                if(m.anomalies){
                    m11_node15=m.first_anomaly/M11_COMPONENTS;
                    m11_channel15=m.first_anomaly%M11_COMPONENTS;
                    m12_rate17(0,timer_ticks);m11_compare15=0;
                }
                gui_notify14("Flags mark magnitude >= 4 or one-tick change >= 2.",!m.anomalies);
            }
        }else if(py>=footer&&py<h){
            for(int i=0;i<6;i++)if(px>=i*w/6&&px<(i+1)*w/6-4){
                if(!i)m11_advance(1);
                else if(i==1)m11_advance(16);
                else if(i==2)m11_event(m11_node15,m11_channel15,M11_Q);
                else if(i==3){m11_mark();m11_compare15=0;}
                else if(i==4&&(m.marked||m11_compare15))m11_compare15=m11_compare15?0:1;
                else if(i==5)m11_check15=m11_test()?1:-1;
                break;
            }
        }else if(py>=controls&&py<footer-3){
            for(int i=0;i<6;i++)if(px>=i*w/6&&px<(i+1)*w/6-4){
                if(i==0)m12_rate17(m12_hz17()?0:hz17[speed17],timer_ticks);
                else if(i==1){
                    speed17=(speed17+1)%5;
                    if(m12_hz17())m12_rate17(hz17[speed17],timer_ticks);
                }else{
                    unsigned back=i==2?1:i==3?16:i==4?64:256;
                    if(!m12_rewind17(back))gui_notify14("Not enough samples to rewind this far.",0);
                }
            }
        }else if(py>=top&&py<top+map&&px<split){
            if(view3d18){
                unsigned peaks[M11_NODES],scale=peak_grid18(peaks);
                iso_grid18(0,0,split,map,px,py-top,peaks,scale);
            }else{
                int picked=node_at18(px,py-top,split,map);
                if(picked>=0)m11_node15=picked;
            }
        }else if(px>=split+8&&px<w&&py>=top+22&&py<top+body){
            for(int k=0;k<M11_COMPONENTS;k++){
                int row=k%rows,col=k/rows;
                if(px>=split+8+col*rw/cols&&px<split+8+(col+1)*rw/cols-2&&
                   py>=top+22+row*(body-22)/rows&&py<top+22+(row+1)*(body-22)/rows-1)
                    m11_channel15=k;
            }
        }
        dashboard();return;
    }
    rect(x,y,w,h,BASE15);
    int sy=y+(top-14)/2;
    gui_text14(x+4,sy,"M14",MINT,BASE15);
    if(w>=475||m.tick<1000000)m11_label15(x+43,sy,w>=485?"Tick ":"",m.tick,PAPER,BASE15);
    if(w>=734)m11_label15(x+179,sy,"Active ",m.active_nodes,ICE,BASE15);
    if(w>=858){
        if(m14_trigger())gui_text14(x+286,sy,"Breakpoint hit",AMBER,BASE15);
        else if(m14_sequence())m11_label15(x+286,sy,"Pulses left ",m14_sequence(),MINT,BASE15);
        else if(m14_limit())m11_label15(x+286,sy,"Watch ",m14_watch(),AMBER,BASE15);
        else if(m11_compare15==2)m11_label15(x+286,sy,"Differences ",m.peer_changes,AMBER,BASE15);
        else if(m11_compare15)m11_label15(x+286,sy,"Changed ",m.changed_words,AMBER,BASE15);
        else if(m13_running())gui_text14(x+286,sy,"Parallel controls",MINT,BASE15);
        else {
            char energy[32];int n=m11_digits15(energy,m.energy_milli/1000);
            energy[n++]='.';
            for(unsigned d=100;d;d/=10)energy[n++]='0'+m.energy_milli/d%10;
            energy[n]=0;
            if(n<=12){
                gui_text14(x+286,sy,"Energy",MUTE,BASE15);
                gui_text14(x+344,sy,energy,PAPER,BASE15);
            }else gui_text14(x+286,sy,energy,PAPER,BASE15);
        }
    }
    if(w>=618){
        char alerts[20]="Flags  ";m11_digits15(alerts+7,m.anomalies);
        gui_button14(x+w-423,y+2,113,top-6,alerts,m.anomalies?AMBER:MUTE,m.anomalies?0x453528:0x16263d);
    }
    gui_button14(x+w-305,y+2,58,top-6,view3d18?"Turn":"Seq",ICE,0x223959);
    gui_button14(x+w-243,y+2,49,top-6,view3d18?"2D":"3D",ICE,0x223959);
    gui_button14(x+w-190,y+2,81,top-6,"Setup",PAPER,0x223959);
    gui_button14(x+w-105,y+2,105,top-6,"Saved runs",MINT,0x184444);
    unsigned peak[M11_NODES],max=peak_grid18(peak);
    if(view3d18)iso_grid18(x,y+top,split,map,-1,-1,peak,max);
    else flat_grid18(x,y+top,split,map,m11_node15,-1,peak,max);
    if(trace)m11_trace15(x,y+top+map+6,split-3,trace,
                         m11_node15*M11_COMPONENTS+m11_channel15,m.samples);

    m11_label15(right+4,y+top+3,"Node ",m11_node15,MINT,BASE15);
    char diff19[]="A - B";if(m14_peer())diff19[4]+=m14_peer()-1;
    const char *unit=m11_compare15==2?diff19:m11_compare15?"A - mark":"Q16.16 raw";
    gui_text14(right+rw-8*console_len14(unit)-6,y+top+3,unit,MUTE,BASE15);
    if(cols>=4||rw<310||body<270){
        unsigned addr=m11_node15*M11_COMPONENTS+m11_channel15;
        if(rw>=270)m11_label15(right+79,y+top+3,"C",m11_channel15,ICE,BASE15);
        if(rw>=315)m11_label15(right+121,y+top+3,"",m11_value15(addr),PAPER,BASE15);
    }
    for(int k=0;k<M11_COMPONENTS;k++){
        int row=k%rows,col=k/rows;
        int tx=right+col*rw/cols,ty=y+top+22+row*(body-22)/rows;
        int tw=(col+1)*rw/cols-col*rw/cols-2;
        int th=(row+1)*(body-22)/rows-row*(body-22)/rows-1;
        int64_t raw=m11_value15(m11_node15*M11_COMPONENTS+k);
        unsigned fg=raw<0?0xffa3b1:raw?MINT:MUTE;
        unsigned bg=k==m11_channel15?0x284562:BOX15;
        rect(tx,ty,tw,th,bg);
        char val[24];int n=m11_digits15(val,raw);
        int cy=ty+(th-14)/2;
        if(tw>=125&&th>=14){
            m11_label15(tx+6,cy,"C",k,PAPER,bg);
            gui_text14(tx+tw-7-8*n,cy,val,fg,bg);
        }else{
            number(tx+2,ty+(th-7)/2,k,1,PAPER);
            if(tw>6*n+20)text(tx+tw-4-6*n,ty+(th-7)/2,val,1,fg);
            else text(tx+tw-16,ty+(th-7)/2,"..",1,fg);
        }
        if(tw>=190&&th>=14){
            int mid=tx+38+(tw-144)/2,half=(tw-144)/2;
            int len=(int)((uint64_t)m11_abs15(raw)*half/max);
            if(raw&&!len)len=1;
            rect(mid-half,cy+6,half*2,2,0x38516c);
            if(len)rect(raw<0?mid-len:mid,cy+4,len,6,fg);
        }
    }
    const char *rates[]={"1 / sec","10 / sec","25 / sec","50 / sec","100 / sec"};
    const char *ops[]={m12_hz17()?"Pause":"Run",rates[speed17],"Back 1","Back 16","Back 64","Back 256"};
    for(int i=0;i<6;i++){
        unsigned back=i==2?1:i==3?16:i==4?64:i==5?256:0;
        gui_button14(x+i*w/6,y+controls,(i+1)*w/6-i*w/6-4,footer-controls-4,
                     ops[i],i==0?BASE15:back>=m.samples?MUTE:i==1?ICE:PAPER,
                     i==0?(m12_hz17()?AMBER:MINT):0x1d334f);
    }
    const char *buttons[6]={"Step","+16","Pulse","Snapshot",m11_compare15?"Live":"Compare",
                            !m11_check15?"Test":m11_check15>0?"PASS":"FAIL"};
    for(int i=0;i<6;i++){
        unsigned ink=i==4&&!m.marked&&!m11_compare15?MUTE:i==5&&m11_check15<0?0xff8599:(i==0||(i==5&&m11_check15))?MINT:PAPER;
        gui_button14(x+i*w/6,y+footer,(i+1)*w/6-i*w/6-4,28,buttons[i],ink,
                     i==0?0x174244:i==4&&m11_compare15?0x50412e:0x223959);
    }
}
