/* Cooperative service. The shell calls nexus_tick outside IRQs. No worker
 * writes to the active console, and each has private code, variables and data. */
enum {IDLE,RUNNING,DONE,STOPPED,BROKEN,QUEUED};
typedef struct {unsigned state,period,runs,project;uint64_t next;} Task;
static Task jobs[3];
static const char *const states[]={"unused","running","complete","cancelled","error","scheduled"};
static unsigned active_project;
static void status_row(unsigned i){
    Machine *m=&background[i];Task *t=&jobs[i];
    print_num(i+1);print("  P");print_num(t->project+1);print("  ");
    print(m->delay&&t->state==RUNNING?"waiting":states[t->state]);
    print("  L");print_num(m->line);print("  steps ");print_num(m->steps);
    if(t->period){print("  every ");print_num(t->period);print("s");}
    print("  runs ");print_num(t->runs);putc('\n');
}
static void arm(void){
    nx.chart_n=nx.bp=nx.used=nx.overflow=0;nx.log[0]=0;nx.capture=1;
    if(compile(nx.source))nx.running=1;
}
/* Resume one time slice or a completed delay. The VM preserves all frames. */
static void dispatch(void){
    if(nx.delay){
        if((int64_t)(nx_clock-nx.wake)<0)return;
        nx.delay=0;
    }
    resume_execution(0);
    nx.detached=nx.running&&!nx.held;
}
static int plan_tick(void);
int nexus_tick(uint64_t ticks){APP11_SCOPE(A_NEXUS,0) 
    nx_clock=ticks;
    if(nx_async||current!=&interactive)return 0;
    nx_async=1;int changed=0;
    if(nx.running&&(nx.delay||nx.detached)){
        dispatch();
        if(!nx.running||nx.held)changed=1;
    }
    for(unsigned i=0;i<LEN(jobs);i++){
        Task *t=&jobs[i];current=&background[i];
        if(t->state==QUEUED&&(int64_t)(ticks-t->next)>=0){arm();t->state=RUNNING;}
        if(t->state!=RUNNING)continue;
        if(nx.running)dispatch();
        if(!nx.running){
            changed=1;t->runs++;
            if(nx.err)t->state=BROKEN;
            else if(t->period){t->state=QUEUED;t->next=ticks+100ull*t->period;}
            else t->state=DONE;
        }
    }
    current=&interactive;changed|=plan_tick();nx_async=0;return changed;
}
static void launch_task(const char *code,unsigned period){
    if(!*code)code=nx.source;
    if(!*code||length(code)>=NX_MAX_SOURCE){print("Expected 1 to 200000 source bytes\n");return;}
    unsigned i=0;
    while(i<LEN(jobs)&&jobs[i].state!=IDLE)++i;
    if(i==LEN(jobs)){print("All slots used. Try release N.\n");return;}
    current=&background[i];nx_async=1;
    copy(nx.source,code);arm();
    jobs[i]=(Task){.state=nx.err?BROKEN:RUNNING,.period=period,.project=active_project};
    current=&interactive;nx_async=0;
    print("Job ");status_row(i);
    if(jobs[i].state==BROKEN)print(background[i].log);
}
static void write_text(const char *name,const char *text){
    if(!ram_path(name)||ram_index(name)>=0||length(text)>=MC_DATA){
        print("Choose an unused filename. Max 8191 bytes.\n");return;
    }
    ram_touch(name);int i=ram_index(name);if(i<0)return;
    copy(ramfiles[i].data,text);ramfiles[i].length=length(text);
}
static int job_command(const char *s){
    const char *a=0;
    if((a=prefix(s,"background"))||(a=prefix(s,"bg"))){launch_task(a,0);return 1;}
    if((a=prefix(s,"schedule"))){
        int n=parse_num(&a);
        if(n<1||n>3600)print("schedule SECONDS [HexLang]\n");
        else launch_task(a,n);
        return 1;
    }
    if(str_eq(s,"jobs")||str_eq(s,"schedules")){
        print("Foreground  ");
        print(nx.running?(nx.delay?"waiting":nx.detached?"resuming":"paused"):nx.err?"error":"ready");putc('\n');
        for(unsigned i=0;i<LEN(jobs);i++)status_row(i);
        print("result [N]   monitor N   cancel N\n");
        print("background [source]   release N\nplan   persist N FILE   restart FILE\n");
        return 1;
    }
    const char *const keys[]={"result","monitor","publish","cancel","release","saveout"};
    for(unsigned k=0;k<LEN(keys);k++)if((a=prefix(s,keys[k]))){
        int n=*a?parse_num(&a):0;
        if(n<0||n>3||(!n&&k!=0&&k!=1&&k!=5)||(k!=5&&*a)){
            print("Use job number 1 to 3\n");return 1;
        }
        if(n&&jobs[n-1].state==IDLE){print("Unused job slot\n");return 1;}
        Machine *m=n?&background[n-1]:&interactive;
        if(k==0){
            if(m->used){print(m->log);if(m->overflow)print("[truncated]\n");}
            else print("No output yet\n");
        }else if(k==1){
            current=m;
            unsigned cap=nx.capture;nx.capture=0;
            position();print("Text bytes ");print_num(nx.nstr);print("  list words ");print_num(nx.np);
            putc('\n');inspect();nx.capture=cap;current=&interactive;
        }else if(k==2){
            if(m->chart_n){chart(m->chart,m->chart_n);print("Plot copied\n");}else print("No plot yet\n");
        }else if(k==3){
            jobs[n-1].state=STOPPED;m->stopped=1;m->ended=nx_clock;m->running=m->delay=m->detached=0;print("Cancelled\n");
        }else if(k==4){
            unsigned state=jobs[n-1].state;
            if(state==RUNNING||state==QUEUED)print("Cancel the active job first\n");
            else{jobs[n-1]=(Task){0};m->line=m->steps=0;print("Released\n");}
        }else if(m->overflow)print("Result truncated. Reduce output.\n");
        else write_text(a,m->log);
        return 1;
    }
    return 0;
}
