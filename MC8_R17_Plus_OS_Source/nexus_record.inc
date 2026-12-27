/* R9 recordings are tab-local and immutable as the VM, its modules and
   variable arenas are reused. Budget space for every statement, then fit
   as many named value previews as possible in the remaining shared pool. */
typedef struct {
    unsigned line,pc,offset;
    uint16_t step,depth,nvars,clipped;
} NxFramePreview;
typedef struct {
    NxFramePreview frames[300];
    unsigned count,index,used,limited,output_clipped;
    char text[120*1024],output[MC_DATA];
    unsigned steps,paused,earlier;
} NxRecording;
static NxRecording recordings[NPROJECTS][NTABS];
static NxRecording *tape(void){return &recordings[active_project][project()->tab];}
static void trace_text(NxRecording *r,const char *s){
    copy(r->text+r->used,s);r->used+=length(s)+1;
}
static const char *trace_next(const char *s){return s+length(s)+1;}
static int statement_stop(Insn ins){
    if(recording){
        NxRecording *r=tape();
        if(r->count==LEN(r->frames))r->limited=1;
        else{
            NxFramePreview *f=r->frames+r->count;
            *f=(NxFramePreview){.line=nx.line,.pc=nx.steps,.offset=r->used,.step=nx.debug_steps,.depth=nx.nf};
            char text[141];unsigned ntext=0;const char *excerpt=mark_text(nx.mark);
            (void)ins;
            while(ntext<140&&excerpt[ntext]){text[ntext]=excerpt[ntext];ntext++;}
            text[ntext]=0;while(ntext&&!nx_utf8(text))text[--ntext]=0;
            trace_text(r,text);
            const char *scope="global";
            if(nx.nf){
                unsigned addr=nx.callers[nx.nf-1].code;
                if(addr&&addr<=nx.ni&&nx.ins[addr-1].arg<SYMBOLS)scope=nx.names[nx.ins[addr-1].arg];
            }
            trace_text(r,scope);
            r->index=r->count++;
            unsigned limit=LEN(r->text)-(LEN(r->frames)-r->count)*(141+32);
            for(unsigned i=base();i<nx.nv;i++){
                Variable *v=nx.vars+i;const char *name=nx.names[v->id];
                if(name[0]=='_')continue;
                if(f->nvars>=40){f->clipped=1;break;}
                preview.active=1;preview.n=0;show(v->v);preview.active=0;
                preview.buf[preview.n]=0;
                if(r->used+length(name)+preview.n+2>limit){f->clipped=1;break;}
                trace_text(r,name);trace_text(r,preview.buf);f->nvars++;
            }
        }
    }
    Document *d=draft();
    for(unsigned j=0;j<d->nsteps;j++)if(d->step_points[j]==nx.debug_steps)return 1;
    return 0;
}
static void trace_output(int stopped){
    if(!recording)return;
    NxRecording *r=tape();
    copy(r->output,nx.log);r->steps=nx.debug_steps;r->paused=nx.running&&!stopped;
    r->output_clipped=nx.overflow;
    if(!r->paused)recording=0;
}
static void trace_show(NxRecording *r){
    if(!r->count){print("Use record to run the editor and capture frames\n");return;}
    NxFramePreview *f=r->frames+r->index;
    print("Frame ");print_num(r->index+1);putc('/');print_num(r->count);
    print("  L");print_num(f->line);print("  step ");print_num(f->step);
    print("  VM ");print_num(f->pc);putc('\n');
    const char *p=r->text+f->offset,*scope=trace_next(p);
    print(scope);print("  depth ");print_num(f->depth);putc('\n');print(p);putc('\n');
    p=trace_next(scope);
    for(unsigned j=0;j<f->nvars;j++){
        print(p);p=trace_next(p);print(" = ");print(p);putc('\n');p=trace_next(p);
    }
    if(f->clipped)print("Some variables omitted\n");
    if(r->limited)print("Showing first 300 frames\n");
    if(r->earlier)print("Earlier revision\n");
}
static int plan_write(const char *);
static void trace_export(NxRecording *r,const char *path){
    archive_doc.error=archive_doc.size=0;
    aws("{\"output\":");awq(r->output);aws(",\"trace\":[");
    for(unsigned i=0;i<r->count;i++){
        NxFramePreview *f=r->frames+i;
        const char *p=r->text+f->offset;
        if(i)awc(',');
        aws("{\"step\":");awn(f->step);aws(",\"line\":");awn(f->line);
        aws(",\"statement\":");awq(p);p=trace_next(p);
        aws(",\"scope\":");awq(p);p=trace_next(p);
        aws(",\"depth\":");awn(f->depth);aws(",\"vm_step\":");awn(f->pc);
        aws(",\"variables\":{");
        for(unsigned j=0;j<f->nvars;j++){
            if(j)awc(',');
            awq(p);p=trace_next(p);awc(':');awq(p);p=trace_next(p);
        }
        aws(f->clipped?"},\"omitted\":true}":"}}");
    }
    aws("],\"steps\":");awn(r->steps);aws(",\"paused\":");aws(r->paused?"true":"false");
    if(r->limited)aws(",\"limited\":true");
    if(r->output_clipped)aws(",\"output_clipped\":true");
    awc('}');plan_write(path);
}
static void step_breaks(const char *a){
    Document *d=draft();
    if(str_eq(a,"clear")||str_eq(a,"0"))d->nsteps=0;
    else if(*a){
        unsigned values[20],n=0;
        for(;;){
            if(!digit(*a))goto invalid;
            unsigned v=0;
            while(digit(*a)){
                v=10*v+*a++-'0';
                if(v>12000)goto invalid;
            }
            if(!v)goto invalid;
            unsigned i=0;while(i<n&&values[i]!=v)i++;
            if(i==n){if(n==LEN(values))goto invalid;values[n++]=v;}
            a=spaces(a);if(!*a)break;
            if(*a!=',')goto invalid;
            a=spaces(a+1);
        }
        for(unsigned i=0;i<n;i++)d->step_points[i]=values[i];
        d->nsteps=n;
    }
    print("Step stops");
    for(unsigned i=0;i<d->nsteps;i++){putc(' ');print_num(d->step_points[i]);}
    print("\nbreakstep 1,3,8   breakstep clear\n");
    return;
invalid:
    print("Use up to 20 debug steps from 1 to 12000 separated by commas\n");
}
static int replay_command(const char *s){
    const char *a,*b;NxRecording *r=tape();
    if((a=prefix(s,"breakstep"))){step_breaks(a);return 1;}
    if(str_eq(s,"record")||str_eq(s,"trace record")){
        if(nx.running){print("Stop current execution before recording\n");return 1;}
        memset(r,0,sizeof *r);
        screen_mode=6;screen_line=0;run(nx.source,-1);
        print_num(r->count);print(" recorded frames. Use replay.\n");return 1;
    }
    if(!(a=prefix(s,"replay"))&&!(a=prefix(s,"trace")))return 0;
    if(str_eq(a,"clear")){
        if(recording)print("Stop recording first\n");
        else{memset(r,0,sizeof *r);print("Trace cleared\n");}
        return 1;
    }
    if((b=prefix(a,"save"))){trace_export(r,b);return 1;}
    if(str_eq(a,"output")){print(r->output);if(r->output_clipped)print("[truncated]\n");return 1;}
    if(str_eq(a,"prev")){if(r->index)r->index--;}
    else if(str_eq(a,"next")){if(r->index+1<r->count)r->index++;}
    else if(*a){
        int i=parse_num(&a);
        if(i<=0||(unsigned)i>r->count||*a){print("replay N / prev / next / output / save FILE / clear\n");return 1;}
        r->index=i-1;
    }else print("replay N / prev / next / output / save FILE / clear\n");
    screen_mode=6;screen_line=0;trace_show(r);return 1;
}
