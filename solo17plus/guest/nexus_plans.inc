/* Portable workflow schedules use minutes, matching Nexus V6. The native
   timer is monotonic. Loading a file never arms a timer or executes code. */
typedef struct {
    char name[33],steps[64],report[MC_DATA];
    double values[200];unsigned n,minutes,runs,active,plotted,failed;
    uint64_t due;
} NxPlan;
typedef struct {unsigned count;NxPlan items[12];} NxPlans;
typedef struct {char name[33];unsigned failed;uint64_t time;} NxEvent;
static NxPlans plans,plan_stage;
static NxEvent events[50];
static unsigned event_index,event_count,plan_cursor;
static NxPlan *plan_lookup(NxPlans *list,const char *name){
    for(unsigned i=0;i<list->count;i++)if(str_eq(list->items[i].name,name))return list->items+i;
    return 0;
}
static int plan_word(const char **s,char *out){
    unsigned n=0;
    while(**s&&**s!=' '){
        if(n==32)return 0;
        out[n++]=*(*s)++;
    }
    out[n]=0;*s=spaces(*s);return arc_name(out,1);
}
static int plan_write(const char *path){
    if(archive_doc.error||mc_blob_write(path,(uint8_t*)archive_doc.buf,archive_doc.size)<0){
        print("Check size, free space and new filename\n");return 0;
    }
    print("Saved in RAMFS. Use !save to commit to disk.\n");return 1;
}
static int plan_read(const char *path,Span *root){
    int size=mc_blob_read(path,(uint8_t*)archive_doc.buf,sizeof archive_doc.buf-1);
    if(size<2)return 0;
    archive_doc.buf[size]=0;
    const char *s=jwhite(archive_doc.buf),*end=jskip(s,0);
    if(*s!='{'||!end||jwhite(end)!=archive_doc.buf+size)return 0;
    *root=(Span){s,end};return 1;
}
static void store_plans(const char *path){
    archive_doc.error=archive_doc.size=0;awc('{');
    for(unsigned i=0;i<plans.count;i++){
        NxPlan *p=plans.items+i;
        if(i)awc(',');
        awq(p->name);aws(":{\"name\":");awq(p->name);
        aws(",\"interval_minutes\":");awn(p->minutes);
        aws(",\"steps\":[");
        int ops[5],count=sequence(p->steps,ops),save=0;
        for(int j=0;j<count;j++){
            if(j)awc(',');
            awq(operations[ops[j]]);if(ops[j]==4)save=1;
        }
        aws("],\"values\":[");
        for(unsigned j=0;j<p->n;j++){
            char numtext[40];fmt(numtext,p->values[j]);if(j)awc(',');aws(numtext);
        }
        aws("],\"enabled\":false,\"next_run\":0,\"mc8_runs\":");awn(p->runs);
        if(save&&p->report[0]){
            aws(",\"mc8_result\":");awq(p->report);
            aws(",\"mc8_failed\":");awn(p->failed);
            aws(",\"mc8_plotted\":");awn(p->plotted);
        }
        awc('}');
    }
    awc('}');plan_write(path);
}
static int read_plans(const char *path){
    Span root,k,obj;
    if(!plan_read(path,&root))return 0;
    memset(&plan_stage,0,sizeof plan_stage);
    const char *cursor=0;
    while(jnext(root,&cursor,&k,&obj)){
        if(plan_stage.count==LEN(plans.items))return 0;
        NxPlan *p=plan_stage.items+plan_stage.count;
        if(!jcopy(k,p->name,sizeof p->name)||!arc_name(p->name,1)||!jmatch(jfind(obj,"name"),p->name)||
           plan_lookup(&plan_stage,p->name)||!jget(obj,"interval_minutes",1440,&p->minutes)||p->minutes<5)return 0;
        Span steps=jfind(obj,"steps"),values=jfind(obj,"values"),val;
        if(!steps.p||*steps.p!='['||!values.p||*values.p!='[')return 0;
        unsigned mask=0;
        const char *q=0;
        while(jnext(steps,&q,0,&val)){
            unsigned i=0;
            while(i<LEN(operations)&&!jmatch(val,operations[i]))i++;
            if(i==LEN(operations)||(mask&(1u<<i)))return 0;
            if(mask)copy(p->steps+length(p->steps)," ");
            copy(p->steps+length(p->steps),operations[i]);mask|=1u<<i;
        }
        if(!mask)return 0;
        q=0;
        while(jnext(values,&q,0,&val)){
            if(p->n>=LEN(p->values)||!arc_float(val,p->values+p->n)||mag(p->values[p->n])>1e9)return 0;
            p->n++;
        }
        if(p->n<2)return 0;
        if(jfind(obj,"mc8_runs").p&&!jget(obj,"mc8_runs",UINT32_MAX,&p->runs))return 0;
        if(jfind(obj,"mc8_result").p){
            if(!jcopy(jfind(obj,"mc8_result"),p->report,sizeof p->report)||
               !jget(obj,"mc8_plotted",1,&p->plotted)||!jget(obj,"mc8_failed",1,&p->failed))return 0;
        }
        plan_stage.count++;
    }
    plans=plan_stage;plan_cursor=0;return 1;
}
static void plan_next(NxPlan *p){p->due=nx_clock+(uint64_t)p->minutes*6000;}
static void plan_execute(NxPlan *p){
    /* One bounded calculation, no console output or file I/O from a tick. */
    unsigned previous=nx_async;
    nx_async=1;current=&assistant_vm;nx.chart_n=0;
    apply_pipeline(p->values,p->n,p->steps,0);
    copy(p->report,nx.log);
    p->plotted=nx.chart_n!=0;
    p->failed=nx.overflow||chat_contains(nx.log,"quality check failed");
    current=&interactive;nx_async=previous;
    NxEvent *entry=events+event_index;
    copy(entry->name,p->name);entry->time=nx_clock;entry->failed=p->failed;
    event_index=(event_index+1)%LEN(events);if(event_count<LEN(events))event_count++;
    if(p->runs<UINT32_MAX)p->runs++;
    plan_next(p);
}
static int plan_tick(void){
    for(unsigned i=0;i<plans.count;i++){
        unsigned k=(plan_cursor+i)%plans.count;NxPlan *p=plans.items+k;
        if(p->active&&(int64_t)(nx_clock-p->due)>=0){
            plan_execute(p);plan_cursor=(k+1)%plans.count;return 1;
        }
    }
    return 0;
}
static void script_snapshot(const char *s){
    int i=parse_num(&s);
    if(i<1||i>(int)LEN(jobs)||!jobs[i-1].period||!*s){print("persist JOB FILE for a repeating script\n");return;}
    archive_doc.error=archive_doc.size=0;
    aws("{\"format\":\"MC8-NEXUS-SCHEDULE-1\",\"interval_seconds\":");awn(jobs[i-1].period);
    aws(",\"source\":");awq(background[i-1].source);awc('}');plan_write(s);
}
static void load_script_schedule(const char *s,int run_now){
    static char code[NX_MAX_SOURCE];Span root;unsigned sec;
    if(!plan_read(s,&root)||!jmatch(jfind(root,"format"),"MC8-NEXUS-SCHEDULE-1")||
       !jget(root,"interval_seconds",3600,&sec)||!sec||!jcopy(jfind(root,"source"),code,sizeof code)||!*code){
        print("Invalid script schedule\n");return;
    }
    if(run_now)launch_task(code,sec);
    else{print("Every ");print_num(sec);print(" seconds\n");print(code);putc('\n');}
}
static int plan_command(const char *s){
    const char *a;
    if((a=prefix(s,"persist"))){script_snapshot(a);return 1;}
    if((a=prefix(s,"restart"))){load_script_schedule(a,1);return 1;}
    if((a=prefix(s,"preview"))){load_script_schedule(a,0);return 1;}
    s=prefix(s,"plan");if(!s)return 0;
    if(!*s||str_eq(s,"list")){
        for(unsigned i=0;i<plans.count;i++){
            NxPlan *p=plans.items+i;
            print(p->name);print(p->active?"  armed  ":"  paused  ");print_num(p->minutes);print(" min  runs ");
            print_num(p->runs);
            if(p->active){
                print("  due s ");print_num((int64_t)(p->due-nx_clock)>0?(p->due-nx_clock+99)/100:0);
            }
            putc('\n');
        }
        if(!*s)print("plan new NAME MINUTES CSV\nplan run / start / pause / drop NAME\nplan result / plot NAME / history\nplan save FILE / load FILE (paused)\nplan report NAME FILE\npersist JOB FILE / preview FILE / restart FILE\n");
        return 1;
    }
    if((a=prefix(s,"save"))){store_plans(a);return 1;}
    if((a=prefix(s,"load"))){
        print(read_plans(a)?"Loaded schedules paused. Use plan start NAME\n":"Invalid schedule collection\n");return 1;
    }
    if(str_eq(s,"history")){
        for(unsigned i=event_count;i;i--){
            NxEvent *e=&events[(event_index+LEN(events)-i)%LEN(events)];
            print_num(e->time/100);print("s  ");print(e->name);print(e->failed?"  failed\n":"  complete\n");
        }
        return 1;
    }
    if((a=prefix(s,"new"))){
        char name[33];
        if(plans.count==LEN(plans.items)||!plan_word(&a,name)||plan_lookup(&plans,name)){
            print("Choose an unused name. Max 12 plans\n");return 1;
        }
        int minutes=parse_num(&a);NxPlan *p=plans.items+plans.count;
        memset(p,0,sizeof *p);
        int n=read_csv(a,p->values);
        if(n<2||minutes<5||minutes>1440){print("Use 5..1440 minutes, 2..200 numbers\n");return 1;}
        for(int i=0;i<n;i++)if(mag(p->values[i])>1e9){print("Maximum magnitude 1e9\n");return 1;}
        copy(p->name,name);p->minutes=minutes;p->n=n;
        copy(p->steps,*pipelines[active_project]?pipelines[active_project]:"validate stats quality graph");
        plans.count++;p->active=1;plan_next(p);
        print("Armed. Save with plan save FILE\n");return 1;
    }
    const char *verbs[]={"run","start","pause","drop","result","plot","report"};
    int op=word(&s,verbs,LEN(verbs));char name[33];
    if(op<0||!plan_word(&s,name)||(op!=6&&*s)){print("Type plan for options\n");return 1;}
    NxPlan *p=plan_lookup(&plans,name);if(!p){print("No such plan\n");return 1;}
    switch(op){
        case 0:plan_execute(p);print(*p->report?p->report:"Run complete\n");break;
        case 1:p->active=1;plan_next(p);print("Armed\n");break;
        case 2:p->active=0;print("Paused\n");break;
        case 3:*p=plans.items[--plans.count];print("Removed\n");break;
        case 4:print(p->steps);putc('\n');print(*p->report?p->report:"No saved output\n");break;
        case 5:if(p->plotted){chart(p->values,p->n);print("Plot copied\n");}else print("No plot yet\n");break;
        case 6:if(*p->report)write_text(s,p->report);else print("No output yet\n");break;
    }
    return 1;
}
