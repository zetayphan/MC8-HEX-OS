/* Read-only debugger views. No expression evaluation in the display path. */
static unsigned screen_mode,screen_line,watch_count;
static char watch_names[24][128];
static int breakpoint(unsigned line){
    Document *d=draft();
    for(unsigned i=0;i<d->nb;i++)if(d->breaks[i]==line)return 1;
    return 0;
}
#include "nexus_inspector.inc"
#include "nexus_record.inc"
#include "nexus_blocks.inc"
#include "nexus_lab.inc"
static void nx_label(int,int,int,const char *,uint32_t);
#include "nexus_editor.inc"
#include "nexus_live12.inc"
static void watch_list(void){
    for(unsigned i=0;i<watch_count;i++){
        print(watch_names[i]);print(" = ");
        Value v;
        if(nx_resolve(watch_names[i],&v))show(v);else print("out of scope");
        putc('\n');
    }
    if(!watch_count)print("watch NAME / watch clear\n");
}
static int debug_command(const char *s){
    Document *d=draft();const char *a;
    if((a=prefix(s,"blocks"))){blocks_command(a);return 1;}
    if(lab_command(s)||replay_command(s)||inspector_command(s))return 1;
    if((a=prefix(s,"screen"))){
        const char *modes[]={"plot","editor","debug","jobs","library","files","trace","blocks","symbols","live"};
        for(unsigned i=0;i<LEN(modes);i++){
            const char *rest=prefix(a,modes[i]);if(!rest)continue;
            int line=parse_num(&rest);screen_line=line>0?(unsigned)line:0;
            if(i==8)scan_symbols();
            screen_mode=i;print(modes[i]);putc('\n');return 1;
        }
        print("screen plot / editor [LINE] / debug\nscreen jobs / library / files / trace / blocks\n");return 1;
    }
    if((a=prefix(s,"watch"))){
        if(str_eq(a,"clear"))watch_count=0;
        else if(*a&&length(a)<128&&watch_count<LEN(watch_names)){
            for(unsigned i=0;i<watch_count;i++)if(str_eq(watch_names[i],a)){watch_list();return 1;}
            copy(watch_names[watch_count++],a);
        }
        watch_list();return 1;
    }
    if((a=prefix(s,"break"))||(a=prefix(s,"unbreak"))){
        int n=parse_num(&a);
        if(n<0||*a){print("break LINE / unbreak LINE / break 0\n");return 1;}
        if(!n)d->nb=0;
        else if(*s=='u'){
            for(unsigned i=0;i<d->nb;i++)if(d->breaks[i]==(unsigned)n)d->breaks[i]=d->breaks[--d->nb];
        }else if(!breakpoint(n)){
            if(d->nb>=LEN(d->breaks)){print("Breakpoint limit\n");return 1;}
            d->breaks[d->nb++]=n;
        }
        print("Breakpoint ");print_num(n);putc('\n');return 1;
    }
    if(str_eq(s,"breaks")){
        print("Breakpoint lines");
        for(unsigned i=0;i<d->nb;i++){putc(' ');print_num(d->breaks[i]);}
        print("\nbreak N / unbreak N / break 0\nstep / over / out / resume / stack\nwatch NAME / vars / trace / screen debug\n");return 1;
    }
    if(str_eq(s,"stack")){
        position();
        for(unsigned i=nx.nf;i;i--){
            Frame *f=nx.callers+i-1;print("  frame ");print_num(i);print("  caller line ");
            print_num(f->code&&f->code<=nx.ni?nx.ins[f->code-1].line:0);putc('\n');
        }
        watch_list();return 1;
    }
    return 0;
}
static void nx_label(int x,int y,int width,const char *text,uint32_t color){
    char buf[128];int n=0;
    while(text[n]&&text[n]!='\n'&&n<127&&6*n+8<=width){buf[n]=text[n];n++;}
    buf[n]=0;if(n)native_text(x,y,buf,1,color);
}
static unsigned view_start(void){
    if(screen_mode==6&&!screen_line)return tape()->index>1?tape()->index-1:1;
    return screen_line?screen_line:screen_mode==1&&nx.running&&nx.line>2?nx.line-2:1;
}
static unsigned view_count(void){
    if(screen_mode==1){
        unsigned n=1;
        for(const char *p=nx.source;*p;p++)if(*p=='\n'&&p[1])n++;
        return n;
    }
    if(screen_mode==2){unsigned a,b;nx_range(&a,&b);return watch_count?watch_count:b-a;}
    if(screen_mode==3)return LEN(jobs);
    if(screen_mode==4)return collection()->nresults;
    if(screen_mode==6)return tape()->count;
    if(screen_mode==7)return order()->n;
    if(screen_mode==8)return symbol_count;
    return collection()->nfiles;
}
static int view_item(unsigned i,const char **name,Value *out){
    if(watch_count){
        if(i>=watch_count)return 0;
        *name=watch_names[i];return nx_resolve(*name,out);
    }
    unsigned start,end;nx_range(&start,&end);
    if(i>=end-start)return 0;
    Variable *v=nx.vars+start+i;
    *name=nx.names[v->id];*out=v->v;return 1;
}
static int debug_draw(int x,int y,int w,int h){
    if(!screen_mode||w<110||h<40)return 0;
    if(screen_mode==9){live_draw12(x,y,w,h);return 1;}
    if(editing&&screen_mode==1)return editor_draw(x,y,w,h);
    rect(x,y,w,h,0x081728);rect(x,y,w,17,0x17334e);
    const char *labels[]={"Plot","Source","Debugger","Job queue","Result library","Project files","Recording","Blocks","Symbols"};
    nx_label(x+6,y+5,w-82,labels[screen_mode],0x70dfd9);
    native_text(x+w-72,y+5,"< UP",1,0xbdd5ea);
    native_text(x+w-35,y+5,"DN >",1,0xbdd5ea);
    if(screen_mode==7&&w>254)native_text(x+70,y+5,"Run   Undo   Open",1,0xffc77a);
    else if(w>235)nx_label(x+100,y+5,w-180,draft()->title,0xffc77a);
    unsigned line=view_start(),at=1;
    const char *p=nx.source;
    if(screen_mode==1)while(*p&&at<line)if(*p++=='\n')at++;
    unsigned entries=view_count();
    for(int top=y+22;top+11<=y+h&&line<=entries;top+=13,line++){
        unsigned row=line-1;
        if(screen_mode==1){
            if(!*p)break;
            if(nx.running&&line==nx.line)rect(x+2,top-2,w-4,12,0x1d4566);
            int marked=breakpoint(line);
            if(marked)rect(x+1,top-1,3,10,0xff805d);
            native_num(x+6,top,line,1,marked?0xff805d:0x76a4c9);
            const char *s=spaces(p);uint32_t color=starts(s,"//")?0x63cfad:starts(s,"func ")?0xffc77a:0xd6e7fa;
            nx_label(x+48,top,w-52,p,color);
            while(*p&&*p!='\n')p++;
            if(*p)p++;
        }else if(screen_mode==8){
            NxSymbol *t=symbols+row;
            native_num(x+6,top,t->line,1,0x76a4c9);
            nx_label(x+48,top,w-52,symbol_kinds[t->kind],0xffc77a);
            if(w>104)nx_label(x+98,top,w-102,t->name,t->n?0x80ecd4:0xd6e7fa);
            if(w>200&&t->n)native_num(x+w-30,top,t->n,1,0x80ecd4);
        }else if(screen_mode==7){
            NxBlock *p=block_at(row);int selected=builder()->selected==line;
            uint32_t color=p->kind==B_PRINT||p->kind==B_VALUE?0x80ecd4:p->kind>=B_IF?0xffc77a:0x9acaff;
            if(selected)rect(x+2,top-2,w-4,12,0x214263);
            rect(x+2,top-1,3,10,color);native_num(x+8,top,line,1,color);
            nx_label(x+26,top,w-82,block_types[p->kind],color);
            if(w>145){
                char buf[48];unsigned n=0;
                for(unsigned j=0;p->name[j];j++)buf[n++]=p->name[j];
                if(n)buf[n++]=' ';
                for(unsigned j=0;p->value[j]&&n<47;j++)buf[n++]=p->value[j];
                buf[n]=0;nx_label(x+80,top,w-137,buf,0xd6e7fa);
            }
            native_text(x+w-53,top,"^  v  X",1,0xc9dce8);
        }else if(screen_mode==6){
            NxRecording *r=tape();NxFramePreview *f=r->frames+row;
            if(row==r->index)rect(x+2,top-2,w-4,12,0x214263);
            native_num(x+6,top,f->step,1,0x76a4c9);
            native_num(x+32,top,f->line,1,0xffc77a);
            nx_label(x+80,top,w-84,r->text+f->offset,0xd6e7fa);
        }else{
            const char *left="",*right;char buf[40];
            if(screen_mode==2){
                Value v;
                if(!view_item(row,&left,&v))right="out of scope";
                else if(v.type==SERIES||v.type==MATRIX){copy(buf,"numbers ");fmt(buf+8,v.size);right=buf;}
                else right=repr(v,buf);
            }else if(screen_mode==3){
                left=states[jobs[row].state];right=background[row].log;
            }else if(screen_mode==4){
                left=collection()->results[row].title;fmt(buf,collection()->results[row].n);right=buf;
            }else{
                NxFile *f=collection()->files+row;left=f->name;fmt(buf,length(collection()->code+f->off));right=buf;
            }
            nx_label(x+5,top,w/2-8,left,0xb0cce9);nx_label(x+w/2,top,w/2-5,right,0x8ae6c6);
        }
    }
    return 1;
}
void nexus_pick(int x,int y,int w,int h){APP11_VOID(A_NEXUS) 
    if(x<0||y<0||x>=w||y>=h||w<110||h<40)return;
    init();prepare();
    if(screen_mode==9){
        if(y<17&&w>=236&&x/38<(int)LEN(live_actions12))
            live12_command(live_actions12[x/38]);
        else if(y>=34&&y<48)live12_command("live goto");
        return;
    }
    if(editing&&screen_mode==1){editor_mouse(x,y,w,h);return;}
    if(!screen_mode){
        if(nx.chart_n>=2){
            unsigned clamped=x<4?0:x>w-5?w-9:x-4;
            chart_point=1+((uint64_t)clamped*(nx.chart_n-1)+(w-9)/2)/(w-9);
        }
        return;
    }
    unsigned first=view_start(),entries=view_count();
    if(y<17){
        if(screen_mode==7&&w>254&&x>=68&&x<174){
            if(x<93)blocks_command("run");
            else if(x>=103&&x<134)blocks_command("undo");
            else if(x>=143)blocks_command("open");
            return;
        }
        if(x<w-77){screen_line=0;return;}
        unsigned rows=(h-33)/13+1;
        if(x<w-39)screen_line=first>rows?first-rows:1;
        else if(first+rows<=entries)screen_line=first+rows;
        return;
    }
    if(y<20)return;
    unsigned row=(y-20)/13,i=first-1+row;
    if(i>=entries||33+row*13>(unsigned)h)return;
    if(screen_mode==1){
        Document *d=draft();
        for(unsigned j=0;j<d->nb;j++)if(d->breaks[j]==i+1){
            d->breaks[j]=d->breaks[--d->nb];return;
        }
        if(d->nb<LEN(d->breaks))d->breaks[d->nb++]=i+1;
    }else if(screen_mode==2){
        const char *name;Value v;
        if(!view_item(i,&name,&v))return;
        if((v.type==SERIES||v.type==MATRIX)&&v.size>=2){chart(data(v),v.size);screen_mode=0;chart_point=0;}
        else if(!watch_count){copy(watch_names[0],name);watch_count=1;screen_line=0;}
    }else if(screen_mode==3){
        if(background[i].chart_n){chart(background[i].chart,background[i].chart_n);screen_mode=0;chart_point=0;}
    }else if(screen_mode==4){
        NxResult *r=collection()->results+i;
        if(r->n>=2){chart(collection()->data+r->off,r->n);screen_mode=0;chart_point=0;}
    }else if(screen_mode==7){
        if(x>=w-59)blocks_move(i,x<w-41?-1:x<w-23?1:0);
        else{
            builder()->selected=i+1;
            print("Block ");print_num(i+1);print(" selected. Use blocks edit TYPE ...\n");
        }
    }else if(screen_mode==8){screen_mode=1;screen_line=symbols[i].line;
    }else if(screen_mode==6){tape()->index=i;trace_show(tape());
    }else if(!nx.running){
        NxFile *f=collection()->files+i;
        if(open_document(f))screen_mode=1;
    }
}
