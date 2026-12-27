/* R12. The real interpreter suspends before the selected statement.
   The monitor uses detached copies so a saved breakpoint continues to
   describe the frozen stack even after the VM has returned. */
typedef struct {
    char name[32],value[161];
    const char *kind;
} LiveVariable12;
typedef struct {
    unsigned line,step,depth,frames,count,shown,bytes,clipped;
    char scope[66],statement[201],stack[FRAMES][66];
    LiveVariable12 vars[40];
} LiveInfo12;
static LiveInfo12 live_pause12,live_view12;
static struct {
    unsigned budget;
    unsigned char pool[32000/8],items[2048/8],strings[65536/8],objects[96/8];
} measured12;
static int seen12(unsigned char *set,unsigned i){
    unsigned mask=1u<<(i&7);unsigned char *p=set+(i>>3);
    if(*p&mask)return 1;
    *p|=mask;return 0;
}
/* Count bytes in the VM's real arenas, including references. Shared backing
   storage is counted once. A self-pointing object cannot recurse forever. */
static void measure12(LiveInfo12 *m,Value v,unsigned level){
    if(level>32||!measured12.budget){m->clipped=1;return;}
    measured12.budget--;
    if(v.type==TEXT){
        if(!seen12(measured12.strings,v.start))m->bytes+=v.size+1;
    }else if(v.type==SERIES||v.type==MATRIX){
        if(!v.size)return;
        if(!seen12(measured12.pool,v.start))m->bytes+=sizeof(double)*v.size;
        if(v.size>measured12.budget){measured12.budget=0;m->clipped=1;}
        else measured12.budget-=v.size;
    }else if(v.type==DICT||v.type==MIXED){
        if(!v.size||seen12(measured12.items,v.start))return;
        unsigned n=v.size*(1+(v.type==DICT));
        m->bytes+=sizeof(Value)*n;
        for(unsigned i=0;i<n;i++){
            if(!measured12.budget){m->clipped=1;break;}
            measure12(m,nx.items[v.start+i],level+1);
        }
    }else if(v.type==OBJECT||v.type==SUPER){
        if(seen12(measured12.objects,v.start))return;
        for(unsigned j=0;j<nx.nfields;j++)if(nx.fields[j].obj==v.start){
            m->bytes+=sizeof(Field);measure12(m,nx.fields[j].value,level+1);
        }
    }
}
static void live_name12(char *out,unsigned cls,unsigned method){
    if(cls){
        copy(out,nx.names[cls-1]);out+=length(out);*out++='.';
    }
    copy(out,method?nx.names[method-1]:"init");
}
static void preview12(Value v,unsigned level){
    if(preview.n>=160){nputc('.');return;}
    if(v.type!=OBJECT&&v.type!=SUPER){
        if(level&&v.type==TEXT)putc(39);
        show(v);
        if(level&&v.type==TEXT)putc(39);
        return;
    }
    if(level>2){print("{...}");return;}
    print("{'__hex_class__': '");print(nx.names[nx.instances[v.start]-1]);putc(39);
    for(unsigned j=0;j<nx.nfields;j++)if(nx.fields[j].obj==v.start){
        Field *f=nx.fields+j;
        print(", '");print(nx.names[f->id]);print("': ");
        preview12(f->value,level+1);
        if(preview.n>=160)break;
    }
    putc('}');
}
static void live_var12(LiveInfo12 *m,const char *name,Value v){
    static const char *const types[]={"int","list","str","bool","dict","dict","list","list","dict","NoneType"};
    if(name[0]=='_')return;
    if(++m->count>LEN(m->vars)){m->clipped=1;return;}
    LiveVariable12 *slot=m->vars+m->shown++;
    copy(slot->name,name);
    slot->kind=v.type==NUMBER&&v.x!=(long long)v.x?"float":types[v.type];
    preview.active=1;preview.n=0;preview12(v,0);preview.active=0;
    preview.buf[preview.n]=0;
    if(preview.n>=160)m->clipped=1;
    while(preview.n&&!nx_utf8(preview.buf))preview.buf[--preview.n]=0;
    copy(slot->value,preview.buf);
    m->bytes+=sizeof(Value);
    measure12(m,v,0);
}
static void live_capture12(LiveInfo12 *m){
    memset(&measured12,0,sizeof measured12);measured12.budget=2048;
    m->count=m->shown=m->bytes=m->clipped=0;
    m->line=nx.line;m->step=nx.debug_steps;m->depth=nx.depth;m->frames=nx.nf;
    unsigned marker=nx.mark;
    Variable *vars=nx.vars+base();unsigned n=nx.nv-base();
    for(unsigned i=0;i<nx.nf;i++){
        Frame f=nx.callers[i];
        live_name12(m->stack[i],f.owner,f.constructor?0:nx.ins[f.code-1].arg+1);
    }
    if(nx.nf){
        copy(m->scope,m->stack[nx.nf-1]);
        unsigned obj=nx.callers[nx.nf-1].object;
        if(obj)live_var12(m,"this",(Value){.type=OBJECT,.start=obj});
    }else if(!nx.running&&!n&&!nx.err&&nx.scope_mark){
        vars=nx.last;n=nx.nlast;
        marker=nx.scope_mark;m->line=nx.ins[marker-1].line;
        live_name12(m->scope,nx.scope_class,nx.scope_name);
    }else copy(m->scope,"global");
    copy(m->statement,mark_text(marker));
    for(unsigned i=0;i<n;i++)live_var12(m,nx.names[vars[i].id],vars[i].v);
}
static void live_remember12(void){live_capture12(&live_pause12);}
static const char *live_state12(void){
    if(nx.stopped)return "stopped";
    if(nx.err)return "error";
    if(nx.running)return nx.held?"paused":nx.delay?"waiting":"running";
    return nx.steps?"finished":"ready";
}
static uint64_t live_elapsed12(void){
    return ((nx.running?nx_clock:nx.ended)-nx.began)*10;
}
static void live_json12(LiveInfo12 *m){
    archive_doc.error=archive_doc.size=0;
    aws("{\"state\":");awq(live_state12());aws(",\"step\":");awn(m->step);
    aws(",\"line\":");awn(m->line);aws(",\"statement\":");awq(m->statement);
    aws(",\"scope\":");awq(m->scope);aws(",\"depth\":");awn(m->depth);
    aws(",\"call_stack\":[");
    for(unsigned i=0;i<m->frames;i++){
        aws("{\"name\":");awq(m->stack[i]);aws("},");
    }
    aws("{\"name\":\"current\",\"line\":");awn(m->line);aws("}]");
    for(unsigned field=0;field<2;field++){
        aws(field?",\"variable_types\":{":",\"variables\":{");
        for(unsigned i=0;i<m->shown;i++){
            LiveVariable12 *slot=m->vars+i;
            if(i)awc(',');
            awq(slot->name);awc(':');awq(field?slot->kind:slot->value);
        }
        awc('}');
    }
    aws(",\"variable_count\":");awn(m->count);aws(",\"memory_bytes\":");awn(m->bytes);
    aws(",\"truncated\":");aws(m->clipped?"true":"false");
    aws(",\"elapsed_ms\":");awn(live_elapsed12());
    aws(",\"output\":");unsigned n=nx.used;
    if(n&&nx.log[n-1]=='\n')n--;
    while(n&&((uint8_t)nx.log[n]&192)==128)n--;
    char last=nx.log[n];nx.log[n]=0;
    if(!nx.output&&!nx.running&&!nx.stopped&&!nx.err&&nx.steps)awq("(Program completed without output)");
    else if(nx_utf8(nx.log))awq(nx.log);
    else awq("");
    nx.log[n]=last;
    aws(",\"output_clipped\":");aws(nx.overflow?"true":"false");
    aws(",\"error\":");awq(nx.err?nx.err:"");awc('}');
}
static void live_text12(LiveInfo12 *m){
    print(nx.stopped?"Stopped":nx.err?"Error":nx.running?(nx.held?"Paused":nx.delay?"Waiting":"Running"):nx.steps?"Finished":"Ready");
    print(" L");print_num(m->line);print("  step ");print_num(m->step);
    print("  depth ");print_num(m->depth);putc('\n');
    print(m->scope);print("  ");print(m->statement);putc('\n');
    print_num(m->count);print(" names   ");print_num(m->bytes);print(" bytes");
    if(m->clipped)print("  clipped");
    putc('\n');
    for(unsigned i=0;i<m->shown;i++){
        LiveVariable12 *slot=m->vars+i;
        print(slot->name);print("  ");print(slot->kind);print("  ");print(slot->value);putc('\n');
    }
}
static void observe12(const char *a){
    int i=*a?parse_num(&a):0;
    if(i<0||i>3){print("observe 0 [FILE] for foreground, 1..3 for jobs\n");return;}
    if(i&&(!jobs[i-1].state||jobs[i-1].project!=active_project)){print("Job unavailable in this project\n");return;}
    current=i?background+i-1:&interactive;
    unsigned saved=nx.capture;nx.capture=0;
    live_capture12(&live_view12);
    if(*a)live_json12(&live_view12);
    else live_text12(&live_view12);
    nx.capture=saved;current=&interactive;
    if(*a)plan_write(a);
}
static int live12_command(const char *line){
    const char *a,*path;
    if((a=prefix(line,"observe"))){observe12(a);return 1;}
    if(!(a=prefix(line,"live")))return 0;
    prepare();
    if(!*a||str_eq(a,"help")){
        print("live start   live step_into   live step_over\nlive next   live out   live resume   live stop\nlive status   live save FILE   live goto\nbreak LINE   breakstep STEPS   observe 0 [FILE]\n");
        return 1;
    }
    if(str_eq(a,"start")){
        if(nx.running){print("Stop the foreground VM first\n");return 1;}
        live_pause12.line=0;
        editing=0;screen_mode=9;screen_line=0;
        run(nx.source,4);
    }else{
        if(!nx.debug_active){print("Use live start on the current tab\n");return 1;}
        if((path=prefix(a,"save"))){
            if(!*path){print("live save FILE\n");return 1;}
            if(!live_pause12.line)live_capture12(&live_pause12);
            live_json12(&live_pause12);plan_write(path);return 1;
        }
        if(str_eq(a,"goto")){
            unsigned row=nx.err?nx.line:live_pause12.line;
            if(!row){print("No source location\n");return 1;}
            screen_mode=1;screen_line=row>2?row-2:1;print("Source L");print_num(row);putc('\n');return 1;
        }
        if(str_eq(a,"stop")){
            if(nx.running){
                update_execution(1);nx.running=nx.delay=nx.detached=nx.held=nx.step_mode=0;
                nx.stopped=1;nx.ended=nx_clock;run_until=0;
            }
        }else if(!str_eq(a,"status")){
            int action=str_eq(a,"resume")?0:
                str_eq(a,"next")||str_eq(a,"step")||str_eq(a,"step_into")?1:
                str_eq(a,"over")||str_eq(a,"step_over")?2:str_eq(a,"out")?3:-1;
            if(action<0){print("Use live help\n");return 1;}
            if(!nx.running||!nx.held){print("Wait for a pause or use live start\n");return 1;}
            resume_execution(action);
        }
        screen_mode=9;screen_line=0;
    }
    live_capture12(&live_view12);
    live_text12(&live_view12);
    return 1;
}
static const char *const live_keys12[]={"Into","Over","Out","Run","Stop","Line"};
static const char *const live_actions12[]={"live step_into","live step_over","live out","live resume","live stop","live goto"};
static void live_draw12(int x,int y,int w,int h){
    rect(x,y,w,h,0x081728);rect(x,y,w,17,0x17334e);
    if(w<236){
        nx_label(x+4,y+4,w-8,"Live / type live help",0x8ee8db);
    }else for(unsigned i=0;i<LEN(live_keys12);i++)
        nx_label(x+4+i*38,y+4,37,live_keys12[i],i==4?0xff9483:0x8ee8db);
    LiveInfo12 *m=&live_view12;
    live_capture12(m);
    nx_label(x+4,y+21,w-8,live_state12(),nx.err?0xff9483:0xffce79);
    if(w>188){
        native_num(x+66,y+21,m->line,1,0x90cede);
        nx_label(x+117,y+21,w-120,m->scope,0x8ee8db);
    }
    if(h<48)return;
    nx_label(x+4,y+35,w-8,m->statement,0xe5f2ff);
    if(h<63)return;
    native_num(x+4,y+49,m->bytes,1,0xa8c0df);
    nx_label(x+59,y+49,w-62,"bytes / variables",0xa8c0df);
    for(unsigned i=0;i<m->shown&&(int)(74+13*i)<=h;i++){
        LiveVariable12 *slot=m->vars+i;int ty=y+63+13*i;
        nx_label(x+4,ty,w/3-4,slot->name,0x73dcbd);
        nx_label(x+4+w/3,ty,2*w/3-8,slot->value,0xd6e7fa);
    }
}
