#include "blob.h"
/* M12 live inspector. Rendering is read-only and never advances the chip.
   A pulse adds one unit to the selected component and advances one tick. */
static int m11_node15, m11_channel15, m11_compare15, m11_check15;

static int speed17=1;
static const unsigned hz17[]={1,10,25,50,100};
void m12_tick17(uint64_t now){
    if(!m12_hz17())return;
    if(wm_locked()){m12_rate17(0,now);return;}
    static uint64_t painted;
    if(m12_due17(now)&&now-painted>=5){painted=now;dashboard();}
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
static int64_t m11_value15(unsigned a){return m11_compare15?m11_delta(a):m11_read(a);}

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
enum {M12_SLOTS=16, M12_ROWS=4};
static const char *const m11_paths16[]={
    "m12/run1.bin","m12/run2.bin","m12/run3.bin","m12/run4.bin",
    "m12/run5.bin","m12/run6.bin","m12/run7.bin","m12/run8.bin",
    "m12/run9.bin","m12/run10.bin","m12/run11.bin","m12/run12.bin",
    "m12/run13.bin","m12/run14.bin","m12/run15.bin","m12/run16.bin",
    "m11/run1.bin","m11/run2.bin","m11/run3.bin"
};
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

/* Each output row uses at most 10+2+2+11 numeric characters, three
   commas and a newline, even with the largest possible tick. */
static int m11_draft16(const char *path){
    char name[MC_NAME];
    for(unsigned j=0;j<16;j++)
        if(lite_find16(j,name,0,0)&&str_eq(name,path))return 1;
    return 0;
}
static void m11_csv16(void){
    static char s[M11_WORDS*29+64];
    char *path=m11_runs16.export_path;
    const char *prefix="m12/live";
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
static void m11_act16(int slot,int op,int id,const struct m11_run16 *run){
    if(op==1){
        if(slot>=M12_SLOTS)return;
        if(m11_draft16(m11_paths16[slot])){m11_runs16.msg="An open document has this name.";return;}
        if(id<0){
            uint8_t buf[M11_SIZE16];
            int ok=m11_pack16(buf,sizeof buf,m11_node15,m11_channel15)
                &&ram_binary(m11_paths16[slot],buf,sizeof buf);
            m11_runs16.msg=ok?"Run saved in RAM.":"No room for a new run.";
        }else{
            /* Only a previously validated, confirmed run can be replaced. */
            m11_runs16.msg=m11_pack16((uint8_t*)ramfiles[id].data,MC_DATA,m11_node15,m11_channel15)?
                "Run updated in RAM.":"Run unchanged.";
        }
        return;
    }
    if(id<0||!m11_open16((const uint8_t*)ramfiles[id].data,ramfiles[id].length,0,
                           op==2?M11_BASELINE16:M11_RESTORE16)){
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
    int page=m11_runs16.page,legacy=page==4,rows=legacy?3:M12_ROWS;
    const unsigned base=0x10192c,button=0x253f60;
    if(paint){
        rect(x,y,w,h,base);
        if(wide)text(x+4,y+8,legacy?"M11  Import":"M12  Saved runs",2,MINT);
        else if(w>=505)gui_text14(x+4,y+8,legacy?"M11":"M12",MINT,base);
        if(top>=60)gui_text14(x+4,y+34,legacy?
            (w>=630?"R16  /  Read-only. Restore, then save to an M12 slot to keep a copy.":"R16 files are read-only. Restore to migrate."):
            (w>=630?"Compare sets a baseline. Restore loads the run. Page 5 opens R16 runs.":"Page 5 imports R16 runs. Restore to load."),MUTE,base);
        gui_button14(x+w-408,y,55,29,"Prev",ICE,button);
        m11_label15(x+w-340,y+8,"",page+1,PAPER,base);
        gui_text14(x+w-327,y+8,"/ 5",MUTE,base);
        gui_button14(x+w-294,y,56,29,"Next",ICE,button);
        gui_button14(x+w-230,y,123,29,"Export CSV",ICE,button);
        gui_button14(x+w-101,y,101,29,"Live map",MINT,0x184444);
    }else if(py>=0&&py<29&&px>=w-408){
        if(px<w-230){
            if(px<w-353)m11_runs16.page=(page+4)%5;
            else if(px>=w-294&&px<w-238)m11_runs16.page=(page+1)%5;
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
        int i=page*M12_ROWS+row;
        int t=top+area*row/rows,rh=area*(row+1)/rows-area*row/rows-4;
        if(!paint&&(py<t||py>=t+rh))continue;
        int id=ram_index(m11_paths16[i]);
        struct m11_run16 run={0};
        int valid=id>=0&&ramfiles[id].binary&&ramfiles[id].length==(legacy?1072:M11_SIZE16)&&m11_open16((const uint8_t*)ramfiles[id].data,
                            ramfiles[id].length,&run,M11_INSPECT16);
        int prompt=m11_runs16.confirm==i+1;
        int bw=wide?100:74,bh=rh>=54?34:26,left=w-3*bw-6,by=t+(rh-bh)/2;
        unsigned bg=prompt?0x3e3133:i%2?0x1a2c45:0x18263d;
        if(paint){
            rect(x,y+t,w,rh,bg);rect(x,y+t,3,rh,prompt?AMBER:valid?MINT:id<0?MUTE:PINK);
            int cy=y+t+rh/2-7;
            if(prompt){
                gui_text14(x+10,cy,m11_runs16.op==1?"Replace saved run":"Restore live from run",AMBER,bg);
                m11_label15(x+177,cy,"",legacy?row+1:i+1,AMBER,bg);
            }else{
                int line=cy-(rh>=60?12:0);
                m11_label15(x+8,line,legacy?"M11 ":"Run ",legacy?row+1:i+1,PAPER,bg);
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
                if(valid&&left>=433){
                    int step=(left-327)/M11_NODES,amp=(rh-16)/2;
                    unsigned peak=M11_Q;
                    for(int k=0;k<M11_NODES;k++)if(run.peaks[k]>peak)peak=run.peaks[k];
                    for(int k=0;k<M11_NODES;k++){
                        int mag=1+(uint64_t)run.peaks[k]*amp/peak;
                        rect(x+315+k*step,y+t+rh/2+amp-mag,step>2?step-1:1,mag,run.peaks[k]?MINT:0x455474);
                    }
                }
            }
        }
        for(int j=0;j<3;j++){
            int l=left+j*bw;
            if(prompt&&j==0)continue;
            int enabled=prompt||((!legacy||j!=0)&&(valid||(id<0&&j==0)));
            const char *label=prompt?(j==1?"Confirm":"Cancel"):
                j==0?(legacy?"R16":id<0?"Save":"Replace"):j==1?"Compare":"Restore";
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
        const char *hint="Choose Save disk to keep your runs and CSV files.";
        const char *msg=m11_runs16.msg;
        gui_text14(x+5,y+h-bottom+8,msg?msg:bottom<54?hint:legacy?"Restore converts the 4x6 M11 grid to 8x8.":"Save captures the live chip and selection.",msg?MINT:MUTE,base);
        if(bottom>=54)gui_text14(x+5,y+h-21,hint,ICE,base);
    }
}

static void m11_panel15(int x,int y,int w,int h,int px,int py){
    enum {BASE15=0x0c1729, BOX15=0x152840};
    int paint=px<0;
    if(w<420||h<205){
        if(paint&&w>175&&h>=16)gui_text14(x+4,y+1,"Expand to inspect M11",MUTE,BASE15);
        return;
    }
    if(m11_runs16.open){
        m11_draw_runs16(x,y,w,h,px,py);
        if(!paint)dashboard();
        return;
    }
    struct m11_metrics m;
    m11_measure(&m);
    if(!m.marked)m11_compare15=0;
    int top=h>=310?40:28,footer=h-28,controls=footer-(h>=310?34:26),body=controls-top-6;
    int split=w<520?w/2:w*54/100,rw=w-split-8;
    int trace=body>=210?body/3:0,map=body-trace-(trace?6:0);
    int cols=body>=310?1:2,rows=(M11_COMPONENTS+cols-1)/cols;
    if(!paint){
        if(py>=0&&py<top-2&&px>=w-105){
            m12_rate17(0,timer_ticks);m11_runs16.open=1;
        }else if(py>=footer&&py<h){
            for(int i=0;i<6;i++)if(px>=i*w/6&&px<(i+1)*w/6-4){
                if(!i)m11_advance(1);
                else if(i==1)m11_advance(16);
                else if(i==2)m11_event(m11_node15,m11_channel15,M11_Q);
                else if(i==3){m11_mark();m11_compare15=0;}
                else if(i==4&&m.marked)m11_compare15=!m11_compare15;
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
            for(int n=0;n<M11_NODES;n++){
                int row=n/M11_COLS,col=n%M11_COLS;
                if(px>=col*split/8&&px<(col+1)*split/8-3&&
                   py>=top+row*map/8&&py<top+(row+1)*map/8-3)m11_node15=n;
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
    gui_text14(x+5,sy,"M12",MINT,BASE15);
    m11_label15(x+53,sy,"Tick ",m.tick,PAPER,BASE15);
    m11_label15(x+190,sy,"Active ",m.active_nodes,ICE,BASE15);
    if(w>=735){
        char energy[32];int n=m11_digits15(energy,m.energy_milli/1000);
        energy[n++]='.';
        for(unsigned d=100;d;d/=10)energy[n++]='0'+m.energy_milli/d%10;
        energy[n]=0;
        gui_text14(x+287,sy,"Energy",MUTE,BASE15);
        gui_text14(x+345,sy,energy,PAPER,BASE15);
    }
    if(m.marked){
        if(w>=855)m11_label15(x+w-357,sy,"Mark ",m.mark_tick,MUTE,BASE15);
        if(w>=505)m11_label15(x+w-216,sy,"Changed ",m.changed_words,AMBER,BASE15);
    }else if(w>=505)gui_text14(x+w-216,sy,"Live   /   64",MUTE,BASE15);
    gui_button14(x+w-105,y+2,105,top-6,"Saved runs",MINT,0x184444);

    /* Each node tile encodes its largest absolute component. Use a
       full-scale reference of at least 1.0, even for an almost quiet grid. */
    unsigned peak[M11_NODES]={0},max=M11_Q;
    for(int n=0;n<M11_NODES;n++){
        for(int k=0;k<M11_COMPONENTS;k++){
            unsigned mag=m11_abs15(m11_value15(n*M11_COMPONENTS+k));
            if(mag>peak[n])peak[n]=mag;
        }
        if(peak[n]>max)max=peak[n];
    }
    for(int n=0;n<M11_NODES;n++){
        int row=n/8,col=n%8,tx=x+col*split/8,ty=y+top+row*map/8;
        int tw=(col+1)*split/8-col*split/8-3,th=(row+1)*map/8-row*map/8-3;
        unsigned level=0;
        while(level<60&&(uint64_t)level*level*max<(uint64_t)peak[n]*3600)level++;
        unsigned bg=m11_compare15?0x222238+level*0x030100:0x14253d+level*0x010302;
        unsigned accent=m11_compare15?AMBER:MINT;
        if(n==m11_node15){
            rect(tx,ty,tw,th,accent);
            tx+=2;ty+=2;tw-=4;th-=4;
        }
        rect(tx,ty,tw,th,bg);
        char id[3]={'0'+n/10,'0'+n%10,0};
        if(th>=17)gui_text14(tx+(tw-16)/2,ty+(th-17)/2,id,level>42?0x10192c:PAPER,bg);
        else if(th>=7)text(tx+(tw-12)/2,ty+(th-7)/2,id,1,level>42?0x10192c:PAPER);
        if(peak[n]&&th>=17){
            int len=1+(int)((uint64_t)peak[n]*(tw-9)/max);
            rect(tx+4,ty+th-5,len,2,accent);
        }
    }
    if(trace)m11_trace15(x,y+top+map+6,split-3,trace,
                         m11_node15*M11_COMPONENTS+m11_channel15,m.samples);

    int right=x+split+8;
    m11_label15(right+4,y+top+3,"Node ",m11_node15,MINT,BASE15);
    const char *unit=m11_compare15?"Delta (raw)":"Q16.16 raw";
    int side=m11_compare15&&cols==1&&rw>=360;
    if(side){
        gui_text14(right+rw-282,y+top+3,"Snapshot",AMBER,BASE15);
        gui_text14(right+rw-146,y+top+3,"Live",ICE,BASE15);
        gui_text14(right+rw-48,y+top+3,"Delta",MUTE,BASE15);
    }else gui_text14(right+rw-8*console_len14(unit)-6,y+top+3,unit,MUTE,BASE15);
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
        if(side){
            unsigned a=m11_node15*M11_COMPONENTS+k;
            m11_label15(tx+6,cy,"C",k,PAPER,bg);
            gui_text14(tx+tw-6-8*n,cy,val,fg,bg);
            n=m11_digits15(val,m11_read(a));
            gui_text14(tx+tw-112-8*n,cy,val,ICE,bg);
            n=m11_digits15(val,m12_baseline17(a));
            gui_text14(tx+tw-216-8*n,cy,val,AMBER,bg);
        }else if(tw>=125&&th>=14){
            m11_label15(tx+6,cy,"C",k,PAPER,bg);
            gui_text14(tx+tw-7-8*n,cy,val,fg,bg);
        }else{
            number(tx+2,ty+(th-7)/2,k,1,PAPER);
            text(tx+tw-4-6*n,ty+(th-7)/2,val,1,fg);
        }
        if(tw>=190&&!side&&th>=14){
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
        unsigned ink=i==4&&!m.marked?MUTE:i==5&&m11_check15<0?0xff8599:(i==0||(i==5&&m11_check15))?MINT:PAPER;
        gui_button14(x+i*w/6,y+footer,(i+1)*w/6-i*w/6-4,28,buttons[i],ink,
                     i==0?0x174244:i==4&&m11_compare15?0x50412e:0x223959);
    }
}
