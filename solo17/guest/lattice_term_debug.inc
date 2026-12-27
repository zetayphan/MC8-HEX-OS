/* Persist source offsets and repeat counters, never a compiler pointer.
   Outer mode matches the V8 gutter. Line mode exposes branch and repeat
   bodies. Function calls are atomic in both modes. */
static unsigned tp_line_number(const char *s,unsigned pc){
    unsigned line=1;for(unsigned i=0;i<pc&&s[i];i++)line+=s[i]=='\n'||s[i]==';';
    return line;
}
static void tp_rewind(TpState *d,int reset){
    d->pc=d->stopped=d->trace_n=0;
    memset(d->repeat_left,0,sizeof d->repeat_left);
    if(reset)memset(d->breaks,0,sizeof d->breaks);
}
static int tp_breakpoint(TpState *d,unsigned first,unsigned last){
    for(unsigned i=first;i<=last&&i<=TP_LINES;i++)if(d->breaks[i])return 1;
    return 0;
}
static void tp_trace_line(TpState *d,unsigned line){
    d->trace[d->trace_n++%64]=line;
}
static void tp_step(TpState *d,unsigned limit,int respect){
    TCode *c=tp_codes;tp_start();
    if(!tp_parse(c,d->editor)){num("Invalid block at line ",tp_fault);nl();return;}
    if(!d->editor[d->pc])tp_rewind(d,0);
    unsigned pc=0;
    for(unsigned i=0;i<c->count;i++){
        if(c->rows[i].pos<d->pc)pc=i+1;
        if(c->rows[i].kind==TP_REPEAT)c->rows[i].count=d->repeat_left[i];
    }
    unsigned printed=0;
    while(limit&&pc<c->count){
        TRow *r=c->rows+pc;
        unsigned end=pc+1;
        if(r->kind==TP_DEF||(!d->line_mode&&(r->kind==TP_IF||r->kind==TP_REPEAT))){
            end=r->jump;
            if(r->kind==TP_IF&&c->rows[end-1].kind==TP_ELSE)end=c->rows[end-1].jump;
        }
        unsigned line=r->line;
        d->pc=r->pos;
        if(respect&&!d->stopped&&tp_breakpoint(d,line,c->rows[end-1].line)){
            d->stopped=1;num("Breakpoint at ",line);nl();return;
        }
        d->stopped=0;
        if(printed++<32){num("Line ",line);nl();}
        unsigned start=pc;
        do{
            TRow *here=c->rows+pc;
            tp_trace_line(d,here->line);
            unsigned at=pc;
            if(!tp_advance(c,&pc,0,0)){
                d->pc=here->pos;
                num("Stopped at line ",here->line);
                print(!tp_quota||!tp_cost?" (budget)\n":"\n");
                for(unsigned i=0;i<c->count;i++)d->repeat_left[i]=c->rows[i].count;
                return;
            }
            if(here->kind==TP_REPEAT)d->repeat_left[at]=here->count;
            if(here->kind==TP_END)d->repeat_left[here->back]=c->rows[here->back].count;
        }while(!d->line_mode&&pc>=start&&pc<end);
        d->pc=pc<c->count?c->rows[pc].pos:tp_len(d->editor);
        limit--;
    }
    if(pc>=c->count){d->pc=tp_len(d->editor);print("End of program\n");}
    else if(!limit){num("Next line ",c->rows[pc].line);nl();}
}
static int tp_debug_lines(TpState *d,char **v,unsigned n){
    if(!n)return 0;
    const char *op=v[0];unsigned x;
    if(n==2&&str_eq(op,"mode")&&(str_eq(v[1],"line")||str_eq(v[1],"block"))){
        d->line_mode=str_eq(v[1],"line");
        print(d->line_mode?"Line stepping\n":"Block stepping\n");return 1;
    }
    if(n==1&&(str_eq(op,"breaks")||str_eq(op,"trace"))){
        if(str_eq(op,"breaks")){
            print("Breakpoint lines");
            for(unsigned i=1;i<=TP_LINES;i++)if(d->breaks[i])num(" ",i);
        }else{
            print("Executed lines");
            unsigned k=d->trace_n<64?d->trace_n:64;
            for(;k;k--)num(" ",d->trace[(d->trace_n-k)%64]);
        }
        nl();return 1;
    }
    if(n==2&&(str_eq(op,"break")||str_eq(op,"unbreak"))&&parse(v[1],10,TP_LINES,&x)){
        if(!x)memset(d->breaks,0,sizeof d->breaks);
        else d->breaks[x]=str_eq(op,"break");
        d->stopped=0;num(d->breaks[x]?"Break line ":"Cleared line ",x);nl();return 1;
    }
    if(n==1&&str_eq(op,"rewind")){tp_rewind(d,0);print("Rewound\n");return 1;}
    if(n==1&&(str_eq(op,"step")||str_eq(op,"run")||str_eq(op,"resume")||str_eq(op,"next"))){
        int run=str_eq(op,"run")||str_eq(op,"resume");
        unsigned mode=d->line_mode;
        if(str_eq(op,"next"))d->line_mode=0;
        tp_step(d,run?2000:1,run);d->line_mode=mode;return 1;
    }
    if(n==1&&str_eq(op,"help")){
        print("editor mode line / mode block\neditor step / next / run / rewind\neditor break N / unbreak N / breaks\neditor break 0 clears all\neditor trace / show / check / undo\neditor new / open / add / edit / del\n");
        return 1;
    }
    return 0;
}
