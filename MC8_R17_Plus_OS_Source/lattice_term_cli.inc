/* Live stream collection runs in the desktop loop. Never print from a tick.
   A trace advances a paused engine. A watch simply samples it. */
typedef struct {uint64_t tick;unsigned checksum,mean;} TpSample;
typedef struct {
    TpSample samples[10000];unsigned taken,write,limit,period,active,advance;
    uint64_t next;
} TpStream;
static TpStream tp_stream;
int terminal_tick(uint64_t ticks){APP11_SCOPE(A_TERM,0) 
    TpStream *r=&tp_stream;Project *p=&apps[1];HexState *s=&p->view.s;
    if(!r->active||!s->count||(int64_t)(ticks-r->next)<0)return 0;
    if(r->advance){
        if(p->running){r->active=0;return 1;}
        advance(p);
    }
    uint64_t sum=0;
    for(unsigned i=0;i<s->count;i++)sum+=s->cells[i];
    r->samples[r->write]=(TpSample){s->tick,s->checksum,(unsigned)((sum*100+s->count/2)/s->count)};
    r->write=(r->write+1)%10000;
    if(r->taken<10000)r->taken++;
    r->next=ticks+r->period;
    if(r->limit&&r->taken>=r->limit)r->active=0;
    return 1;
}
static void tp_stream_draw(int x,int y,int w,int h){
    TpStream *r=&tp_stream;
    native_text(x+5,y+5,r->advance?"Trace":"Watch",1,0x6ee5cb);
    native_num(x+46,y+5,r->taken,1,0xe4efff);
    if(r->active)rect(x+w-16,y+5,7,7,0x64dfa4);
    unsigned n=r->taken;
    if(n>(unsigned)(w-10))n=w-10;
    for(unsigned i=0;i<n;i++){
        TpSample *s=r->samples+(r->write+10000-n+i)%10000;
        unsigned bar=1+(uint64_t)(h-27)*s->checksum/MASK;
        rect(x+5+i,y+h-4-bar,1,bar,0x347bba);
        unsigned dot=(uint64_t)(h-27)*s->mean/(100*MASK);
        rect(x+5+i,y+h-6-dot,1,2,0xffce6d);
    }
}
static int tp_period(const char *s,unsigned *out){
    unsigned seconds=0,frac=0;
    while(*s>='0'&&*s<='9'){seconds=10*seconds+*s++-'0';if(seconds>60)return 0;}
    if(*s=='.'){
        s++;if(tp_isdigit(*s))frac=10*(*s++-'0');
        if(tp_isdigit(*s))frac+=*s++-'0';
    }
    *out=seconds*100+frac;return !*s&&*out>=20&&*out<=6000;
}
static int tp_stream_control(Project *p,char **v,unsigned n,int trace){
    TpStream *r=&tp_stream;
    if(n==2&&str_eq(v[1],"stop")){r->active=0;print("Stream stopped\n");return 1;}
    if(n==2&&str_eq(v[1],"show")){
        num("Samples ",r->taken);print(r->active?" live\n":" paused\n");
        unsigned count=r->taken>32?32:r->taken;
        for(;count;count--){
            TpSample *m=r->samples+(r->write+10000-count)%10000;
            num("Tick ",m->tick);print("  checksum ");hex(m->checksum);num("  mean ",m->mean/100);nl();
        }
        return 1;
    }
    if(n==3&&str_eq(v[1],"save")){
        doc_reset();emit_char('[');
        for(unsigned i=0;i<r->taken;i++){
            TpSample *m=r->samples+(r->write+10000-r->taken+i)%10000;
            if(i)emit_char(',');
            emit_string("{\"tick\":");emit_number(m->tick);
            emit_string(",\"checksum\":");emit_number(m->checksum);
            emit_string(",\"mean\":");emit_number(m->mean/100);emit_char('.');
            emit_char('0'+m->mean/10%10);emit_char('0'+m->mean%10);emit_char('}');
        }
        emit_char(']');return doc_save(v[2]);
    }
    unsigned period=100,limit=0;
    if(trace){
        limit=10;period=10;
        if(n>2||(n==2&&(!parse(v[1],10,200,&limit)||!limit)))return -1;
        if(p->running){print("Pause the engine before tracing\n");return 1;}
        before(p);
    }else if(n>3||(n>=2&&!tp_period(v[1],&period))||(n==3&&!parse(v[2],10,10000,&limit)))return 0;
    r->taken=r->write=0;r->limit=limit;r->period=period;r->next=0;
    r->advance=trace;r->active=1;tp_view=4;
    print(trace?"Trace armed\n":"Watch armed\n");print("watch show / save FILE / stop\n");return 1;
}
#include "lattice_term_exchange.inc"
#include "lattice_term_session.inc"
#include "lattice_term_v6.inc"
#include "lattice_term_inspect.inc"
#include "lattice_term_marks.inc"
static int tp_cli(Project *p,TpState *d,char **v,unsigned n){
    const char *op=v[0];HexState *h=&p->view.s;
    if(n==2&&str_eq(op,"history")&&str_eq(v[1],"stats"))return history_command(1,v,n);
    if(str_eq(op,"marks"))return tp_mark_command(p,v+1,n-1);
    if(str_eq(op,"history")&&n==3&&(str_eq(v[1],"save")||str_eq(v[1],"load")))
        return tp_history_file(tp_tab(),v[2],str_eq(v[1],"save"));
    if(str_eq(op,"transcript")&&n>=3&&str_eq(v[1],"find"))return tp_search_log(tp_tab(),v+2,n-2);
    if(str_eq(op,"binary")||(str_eq(op,"hex")&&n>=4&&str_eq(v[1],"edit")&&bytes.size)){
        int result=tp_bytes_cli(p,d,v+1,n-1);
        if(result>=0)return result;
    }
    if(str_eq(op,"workspace")&&n==3&&(str_eq(v[1],"tojson")||str_eq(v[1],"fromjson")||str_eq(v[1],"toweb")||str_eq(v[1],"fromweb"))){
        if(p->running|| (tp_stream.active&&tp_stream.advance)){print("Stop first to exchange a workspace\n");return 1;}
        if(str_eq(v[1],"toweb")){
            if(!tx_portable(p,d,v[2]))print("Browser export failed. Check V8 limits or file space\n");
        }else if(str_eq(v[1],"tojson")){
            if(!tx_export(p,d,v[2]))print("V8 export failed. Check commands and file space\n");
        }else if(!tx_restore(p,d,v[2],str_eq(v[1],"fromweb")))print("Invalid V8 workspace. No changes\n");
        return 1;
    }
    if(str_eq(op,"watch")||str_eq(op,"trace"))return tp_stream_control(p,v,n,op[0]=='t');
    if(str_eq(op,"stop")&&n==1)tp_stream.active=0;
    if(str_eq(op,"hexedit")&&n==3){v[0]="cell";return execute(1,v,n);}
    if(str_eq(op,"input")&&n>1){v[0]="seed";return execute(1,v,n);}
    if(str_eq(op,"engine")&&n==2&&str_eq(v[1],"list")){v[0]="engines";return execute(1,v,1);}
    if(str_eq(op,"hex")&&n==3){
        char *args[]={"inspect",v[2],v[1]};return execute(1,args,3);
    }
    if(str_eq(op,"memory")){
        unsigned i=1,start=0,count=16;
        if(i<n&&str_eq(v[i],"inspect"))i++;
        if(i<n&&!address(v[i++],h->count,&start))return 0;
        if(i<n&&(!parse(v[i++],10,4096,&count)||!count))return 0;
        if(i!=n)return 0;
        if(count>h->count-start)count=h->count-start;
        p->view.cursor=start;
        for(unsigned j=0;j<count;j++){
            unsigned color=h->cells[start+j];
            digits(start+j,4);print("  ");hex(color);print("  ");
            for(int b=16;b>=0;b-=8){unsigned c=color>>b&255;putc(c>=32&&c<127?c:'.');}
            nl();
        }
        return 1;
    }
    if(str_eq(op,"auto")&&n<=3){
        unsigned cycles=5,count=16;
        if(p->running||(n>1&&(!parse(v[1],10,100,&cycles)||!cycles))||
           (n==3&&(!parse(v[2],10,128,&count)||!count)))return 0;
        static const unsigned operands[]={0x55aa33,0x010101,0xffff00,0x0000ff,3};
        before(p);
        for(unsigned i=0;i<cycles;i++){
            hex_batch_transform(h,i%5,operands[i%5],0,count);
            num("Cycle ",i+1);print("  ");hex(h->checksum);nl();
        }
        print("Automatic operation batch complete\n");return 1;
    }
    if(str_eq(op,"state")||str_eq(op,"diagnostics")){
        status(p);num("Cell count ",h->count);num("  flags ",h->flags);
        num("  interval ms ",p->period*10);num("\nHEX variables ",tp_env.scope.n);
        num("  binary bytes ",bytes.size);num("\nTimer ticks ",timer_ticks);nl();return 1;
    }
    if(str_eq(op,"speed")&&n==2){
        unsigned ms;if(!parse(v[1],10,5000,&ms)||ms<50)return 0;
        p->period=(ms+9)/10;num("Interval ms ",p->period*10);nl();return 1;
    }
    if(str_eq(op,"program")&&n>=3&&str_eq(v[1],"eval"))return compute(v+2,n-2);
    if(str_eq(op,"v6run")&&n==2){
        const char *source=tp_read_script(v[1]);if(!source||p->running)return 0;
        return tp_legacy(p,source);
    }
    if(str_eq(op,"binary")&&n==2&&str_eq(v[1],"list")){
        print("sample.bin  256\n");
        for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used&&ramfiles[i].binary){
            print(ramfiles[i].name);num("  ",ramfiles[i].length);nl();
        }
        return 1;
    }
    if(str_eq(op,"pipes")){print("grep TEXT / head N / tail N / sort / uniq / count / upper / lower\n");return 1;}
    if(str_eq(op,"hexlang")){print("Enter LET, READ, ASSERT or PRINT directly.\nUse editor help for programs.\n");return 1;}
    if(str_eq(op,"snapshot")){v[0]="checkpoint";return history_command(1,v,n);}
    if((str_eq(op,"compare")||str_eq(op,"analyze"))&&(n==3||n==4))return tp_comparison(p,v,n);
    if(str_eq(op,"rgb")&&(n==1||(n==2&&str_eq(v[1],"analyze"))))return tp_rgb(p,n==2);
    if(str_eq(op,"visualize"))return tp_visualize(p,v,n);
    if(str_eq(op,"transform")&&n>2&&!str_eq(v[1],"xor")&&!str_eq(v[1],"add")&&
       !str_eq(v[1],"or")&&!str_eq(v[1],"and")&&!str_eq(v[1],"rol"))return statement(1,v,n);
    if(n==1&&(str_eq(op,"undo")||str_eq(op,"redo")))return tx_move(p,*op=='u'?L_UNDO:L_REDO);
    if(str_eq(op,"replay")&&(n==1||(n==2&&str_eq(v[1],"status"))))return tx_journal_write(p,0);
    if(str_eq(op,"v6history")&&n==3&&(str_eq(v[1],"toweb")||str_eq(v[1],"fromweb"))){
        if(p->running||tp_stream.active){print("Stop first to exchange history\n");return 1;}
        if(*v[1]=='t'){
            if(!tx_journal_write(p,v[2]))print("Browser history export failed\n");
        }else if(!tx_journal_read(p,v[2]))print("Invalid history or archive full. No changes\n");
        return 1;
    }
    if(str_eq(op,"v6history")&&n==2){
        if(str_eq(v[1],"rebase")){forget_kind(1,L_UNDO);forget_kind(1,L_REDO);print("Edit history cleared\n");return 1;}
        if(str_eq(v[1],"status")){v[0]="history";return history_command(1,v,1);}
    }
    if(str_eq(op,"workspace")&&n==2&&(str_eq(v[1],"save")||str_eq(v[1],"load"))){
        char *args[]={v[1],"default"};return tp_workspace(p,d,args,2);
    }
    return -1;
}
