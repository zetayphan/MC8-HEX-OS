#include "m12view17.h"
enum { M12_BASE_SLOT=M13_SLOTS+64 };
static int classic_node17,classic_channel17,classic_compare17;
static int classic_selection_changed17,classic_comparison_changed17;
static int64_t classic_value17(unsigned a){
    unsigned word=classic_addr14(a);
    return classic_compare17?m11_delta(word):m11_read(word);
}
/* Pack only the visible region in the R17 wire format. The R19 reader
   validates both this format and M11, with a shared FNV-1a checksum. */
static void classic_put17(uint8_t *p,uint32_t v){
    for(unsigned j=0;j<4;j++)p[j]=(uint8_t)(v>>(8*j));
}
static void classic_pack17(uint8_t *p){
    p[0]='M';p[1]='1';p[2]='2';p[3]=1;
    p[4]=M12_NODES;p[5]=M12_COMPONENTS;p[6]=classic_node17;p[7]=classic_channel17;
    classic_put17(p+8,m11_ticks());
    for(unsigned i=0;i<M12_WORDS;i++)classic_put17(p+12+i*4,(uint32_t)m11_read(classic_addr14(i)));
    uint32_t tag=2166136261u;
    for(unsigned j=0;j<M12_BYTES-4;j++)tag=(tag^p[j])*16777619u;
    classic_put17(p+M12_BYTES-4,tag);
}
static void classic_trace17(int x,int y,int w,int h,unsigned a,unsigned count){
    unsigned bg=0x101f33,range=1;
    rect(x,y,w,h,bg);
    m11_label15(x+8,y+5,"Word ",a,ICE,bg);
    a=classic_addr14(a);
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
/* R19 already indexes these filenames, including the old M11 slots. */
static const char *const *const classic_paths17=m11_paths16+M12_BASE_SLOT;
static struct {
    int open,confirm,op,page;
    unsigned tag;
    const char *msg;
    char export_path[24];
} classic_runs17;

static void classic_runs_close17(void){
    classic_runs17.open=classic_runs17.confirm=0;
    classic_runs17.msg=0;
}

/* Each output row uses at most 10+2+2+11 numeric characters, three
   commas and a newline, even with the largest possible tick. */
static void classic_csv17(void){
    static char s[M12_WORDS*29+64];
    char *path=classic_runs17.export_path;
    const char *prefix="m12/live";
    int k=0;while(prefix[k]){path[k]=prefix[k];k++;}
    const char *header="tick,node,channel,raw_q16_16\n";
    int n=0;
    while(header[n]){s[n]=header[n];n++;}
    unsigned tick=m11_ticks();
    for(unsigned a=0;a<M12_WORDS;a++){
        n+=m11_digits15(s+n,tick);s[n++]=',';
        n+=m11_digits15(s+n,a/M12_COMPONENTS);s[n++]=',';
        n+=m11_digits15(s+n,a%M12_COMPONENTS);s[n++]=',';
        n+=m11_digits15(s+n,m11_read(classic_addr14(a)));s[n++]='\n';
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
        if(mc_blob_write(path,(const uint8_t*)s,n)==n){classic_runs17.msg=path;return;}
        break;
    }
    classic_runs17.msg="No room for a new CSV file.";
}
static void classic_act17(int slot,int op,int id,const struct m11_run16 *run){
    if(op==1){
        if(slot>=M12_SLOTS)return;
        if(m11_draft16(classic_paths17[slot])){classic_runs17.msg="An open document has this name.";return;}
        uint8_t buf[M12_BYTES];
        classic_pack17(buf);
        if(id<0){
            int ok=ram_binary(classic_paths17[slot],buf,sizeof buf);
            classic_runs17.msg=ok?"Run saved in RAM.":"No room for a new run.";
        }else{
            /* The caller has checked binary type, exact length, checksum,
               confirmation and the saved tag again on this click. */
            for(unsigned j=0;j<sizeof buf;j++)ramfiles[id].data[j]=(char)buf[j];
            classic_runs17.msg="Run updated in RAM.";
        }
        return;
    }
    if(id<0||!load_run18(M12_BASE_SLOT+slot,0,op==2?M11_BASELINE16:M11_RESTORE16)){
        classic_runs17.msg="Cannot read this run.";return;
    }
    classic_node17=run->node/M11_COLS*M12_COLS+run->node%M11_COLS;
    classic_channel17=run->channel;
    classic_compare17=op==2;
    classic_selection_changed17=classic_comparison_changed17=1;
    classic_runs_close17();
    gui_notify14(op==2?"Showing differences from the selected run.":"Run restored. Trace restarted.",1);
}

static void classic_draw_runs17(int x,int y,int w,int h,int px,int py){
    int paint=px<0,top=h>=330?60:36,bottom=h>=300?54:32;
    int area=h-top-bottom,wide=w>=660;
    int page=classic_runs17.page,legacy=page==4,rows=legacy?3:M12_ROWS;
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
            if(px<w-353)classic_runs17.page=(page+4)%5;
            else if(px>=w-294&&px<w-238)classic_runs17.page=(page+1)%5;
            else return;
            classic_runs17.confirm=0;classic_runs17.msg=0;
            return;
        }
        classic_runs17.confirm=0;
        if(px>=w-101)classic_runs_close17();
        else if(px<w-107)classic_csv17();
        return;
    }
    for(int row=0;row<rows;row++){
        int i=page*M12_ROWS+row;
        int t=top+area*row/rows,rh=area*(row+1)/rows-area*row/rows-4;
        if(!paint&&(py<t||py>=t+rh))continue;
        int id=ram_index(classic_paths17[i]);
        struct m11_run16 run={0};
        int valid=id>=0&&load_run18(M12_BASE_SLOT+i,&run,M11_INSPECT16);
        if(valid){
            /* Count deltas only within the 1,024-word M12 projection. */
            run.changed=0;
            unsigned cols=legacy?6:8,rows17=legacy?4:8,channels=legacy?11:16;
            for(unsigned n=0;n<M12_NODES;n++){
                unsigned r=n/M12_COLS,c=n%M12_COLS;
                for(unsigned k=0;k<M12_COMPONENTS;k++){
                    uint32_t value=0;
                    if(r<rows17&&c<cols&&k<channels){
                        const uint8_t *p=record18+12+((r*cols+c)*channels+k)*4;
                        for(unsigned j=0;j<4;j++)value|=(uint32_t)p[j]<<(8*j);
                    }
                    run.changed+=value!=(uint32_t)m11_read(classic_node14(n)*M11_COMPONENTS+k);
                }
            }
        }
        int prompt=classic_runs17.confirm==i+1;
        int bw=wide?100:74,bh=rh>=54?34:26,left=w-3*bw-6,by=t+(rh-bh)/2;
        unsigned bg=prompt?0x3e3133:i%2?0x1a2c45:0x18263d;
        if(paint){
            rect(x,y+t,w,rh,bg);rect(x,y+t,3,rh,prompt?AMBER:valid?MINT:id<0?MUTE:PINK);
            int cy=y+t+rh/2-7;
            if(prompt){
                gui_text14(x+10,cy,classic_runs17.op==1?"Replace saved run":"Restore live from run",AMBER,bg);
                m11_label15(x+177,cy,"",legacy?row+1:i+1,AMBER,bg);
            }else{
                int line=cy-(rh>=60?12:0);
                m11_label15(x+8,line,legacy?"M11 ":"Run ",legacy?row+1:i+1,PAPER,bg);
                if(valid){
                    m11_label15(x+65,line,w>=460?"Tick ":"T",run.tick,MINT,bg);
                    if(wide)m11_label15(x+215,line,"Changed ",run.changed,AMBER,bg);
                }else gui_text14(x+65,line,id<0?"Empty":"Invalid file",id<0?MUTE:PINK,bg);
                if(rh>=60){
                    gui_text14(x+10,cy+11,classic_paths17[i],MUTE,bg);
                    if(valid&&wide){
                        m11_label15(x+140,cy+11,"Node ",run.node/M11_COLS*M12_COLS+run.node%M11_COLS,ICE,bg);
                        m11_label15(x+215,cy+11,"Channel ",run.channel,ICE,bg);
                    }
                }
                if(valid&&left>=433){
                    int step=(left-327)/M12_NODES,amp=(rh-16)/2;
                    unsigned peak=M11_Q;
                    for(int k=0;k<M12_NODES;k++)if(run.peaks[classic_node14(k)]>peak)peak=run.peaks[classic_node14(k)];
                    for(int k=0;k<M12_NODES;k++){
                        int mag=1+(uint64_t)run.peaks[classic_node14(k)]*amp/peak;
                        rect(x+315+k*step,y+t+rh/2+amp-mag,step>2?step-1:1,mag,run.peaks[classic_node14(k)]?MINT:0x455474);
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
                classic_runs17.msg=0;
                classic_runs17.confirm=0;
                if(prompt){
                    if(j==2)return;
                    if(!valid||classic_runs17.tag!=run.tag){classic_runs17.msg="Run changed. Try again.";return;}
                    classic_act17(i,classic_runs17.op,id,&run);
                }else if(valid&&j!=1){
                    classic_runs17.confirm=i+1;classic_runs17.op=j+1;classic_runs17.tag=run.tag;
                }else classic_act17(i,j+1,id,&run);
                return;
            }
        }
    }
    if(paint){
        const char *hint="Choose Save disk to keep your runs and CSV files.";
        const char *msg=classic_runs17.msg;
        if(classic_runs17.confirm&&classic_runs17.op==3){
            msg=w>=536?"Restore resets all M14 nodes, extra channels and links.":"Restore replaces all M14 state.";
        }else if(bottom<54&&!msg)msg="Save captures 8x8 x 16 only.";
        gui_text14(x+5,y+h-bottom+8,msg?msg:bottom<54?hint:legacy?"Restore converts the 4x6 M11 grid to 8x8.":"Save captures 8x8 x 16. M14 saves all channels.",classic_runs17.confirm?AMBER:msg?MINT:MUTE,base);
        if(bottom>=54)gui_text14(x+5,y+h-21,hint,ICE,base);
    }
}

static void classic_m12_panel(int x,int y,int w,int h,int px,int py){
    enum {BASE15=0x0c1729, BOX15=0x152840};
    int paint=px<0;
    if(w<420||h<205){
        if(paint&&w>175&&h>=16)gui_text14(x+4,y+1,"Expand to inspect M12",MUTE,BASE15);
        return;
    }
    if(classic_runs17.open){
        classic_draw_runs17(x,y,w,h,px,py);
        if(!paint)dashboard();
        return;
    }
    struct m11_metrics m;
    classic_measure17(&m);
    if(!m.marked)classic_compare17=0;
    int top=h>=310?40:28,footer=h-28,controls=footer-(h>=310?34:26),body=controls-top-6;
    int split=w<520?w/2:w*54/100,rw=w-split-8;
    int trace=body>=210?body/3:0,map=body-trace-(trace?6:0);
    int cols=body>=310?1:2,rows=(M12_COMPONENTS+cols-1)/cols;
    if(!paint){
        if(py>=0&&py<top-2&&px>=w-105){
            m12_rate17(0,timer_ticks);classic_runs17.open=1;
        }else if(py>=footer&&py<h){
            for(int i=0;i<6;i++)if(px>=i*w/6&&px<(i+1)*w/6-4){
                if(!i)m11_advance(1);
                else if(i==1)m11_advance(16);
                else if(i==2){
                    m11_event(classic_node14(classic_node17),classic_channel17,M11_Q);
                    classic_selection_changed17=1;
                }else if(i==3){m11_mark();classic_compare17=0;classic_comparison_changed17=1;}
                else if(i==4&&m.marked){classic_compare17=!classic_compare17;classic_comparison_changed17=1;}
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
            for(int n=0;n<M12_NODES;n++){
                int row=n/M12_COLS,col=n%M12_COLS;
                if(px>=col*split/8&&px<(col+1)*split/8-3&&
                   py>=top+row*map/8&&py<top+(row+1)*map/8-3){
                    classic_node17=n;
                    classic_selection_changed17=1;
                }
            }
        }else if(px>=split+8&&px<w&&py>=top+22&&py<top+body){
            for(int k=0;k<M12_COMPONENTS;k++){
                int row=k%rows,col=k/rows;
                if(px>=split+8+col*rw/cols&&px<split+8+(col+1)*rw/cols-2&&
                   py>=top+22+row*(body-22)/rows&&py<top+22+(row+1)*(body-22)/rows-1){
                    classic_channel17=k;
                    classic_selection_changed17=1;
                }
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
    unsigned peak[M12_NODES]={0},max=M11_Q;
    for(int n=0;n<M12_NODES;n++){
        for(int k=0;k<M12_COMPONENTS;k++){
            unsigned mag=m11_abs15(classic_value17(n*M12_COMPONENTS+k));
            if(mag>peak[n])peak[n]=mag;
        }
        if(peak[n]>max)max=peak[n];
    }
    for(int n=0;n<M12_NODES;n++){
        int row=n/8,col=n%8,tx=x+col*split/8,ty=y+top+row*map/8;
        int tw=(col+1)*split/8-col*split/8-3,th=(row+1)*map/8-row*map/8-3;
        unsigned level=0;
        while(level<60&&(uint64_t)level*level*max<(uint64_t)peak[n]*3600)level++;
        unsigned bg=classic_compare17?0x222238+level*0x030100:0x14253d+level*0x010302;
        unsigned accent=classic_compare17?AMBER:MINT;
        if(n==classic_node17){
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
    if(trace)classic_trace17(x,y+top+map+6,split-3,trace,
                         classic_node17*M12_COMPONENTS+classic_channel17,m.samples);

    int right=x+split+8;
    m11_label15(right+4,y+top+3,"Node ",classic_node17,MINT,BASE15);
    const char *unit=classic_compare17?"Delta (raw)":"Q16.16 raw";
    int side=classic_compare17&&cols==1&&rw>=360;
    if(side){
        gui_text14(right+rw-282,y+top+3,"Snapshot",AMBER,BASE15);
        gui_text14(right+rw-146,y+top+3,"Live",ICE,BASE15);
        gui_text14(right+rw-48,y+top+3,"Delta",MUTE,BASE15);
    }else gui_text14(right+rw-8*console_len14(unit)-6,y+top+3,unit,MUTE,BASE15);
    for(int k=0;k<M12_COMPONENTS;k++){
        int row=k%rows,col=k/rows;
        int tx=right+col*rw/cols,ty=y+top+22+row*(body-22)/rows;
        int tw=(col+1)*rw/cols-col*rw/cols-2;
        int th=(row+1)*(body-22)/rows-row*(body-22)/rows-1;
        int64_t raw=classic_value17(classic_node17*M12_COMPONENTS+k);
        unsigned fg=raw<0?0xffa3b1:raw?MINT:MUTE;
        unsigned bg=k==classic_channel17?0x284562:BOX15;
        rect(tx,ty,tw,th,bg);
        char val[24];int n=m11_digits15(val,raw);
        int cy=ty+(th-14)/2;
        if(side){
            unsigned a=classic_node17*M12_COMPONENTS+k;
            m11_label15(tx+6,cy,"C",k,PAPER,bg);
            gui_text14(tx+tw-6-8*n,cy,val,fg,bg);
            n=m11_digits15(val,m11_read(classic_addr14(a)));
            gui_text14(tx+tw-112-8*n,cy,val,ICE,bg);
            n=m11_digits15(val,m12_baseline17(classic_addr14(a)));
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
    const char *buttons[6]={"Step","+16","Pulse","Snapshot",classic_compare17?"Live":"Compare",
                            !m11_check15?"Test":m11_check15>0?"PASS":"FAIL"};
    for(int i=0;i<6;i++){
        unsigned ink=i==4&&!m.marked?MUTE:i==5&&m11_check15<0?0xff8599:(i==0||(i==5&&m11_check15))?MINT:PAPER;
        gui_button14(x+i*w/6,y+footer,(i+1)*w/6-i*w/6-4,28,buttons[i],ink,
                     i==0?0x174244:i==4&&classic_compare17?0x50412e:0x223959);
    }
}
