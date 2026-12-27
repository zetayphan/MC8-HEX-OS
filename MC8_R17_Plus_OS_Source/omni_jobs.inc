/* One cooperative job at a time, dispatched by the MC-8 desktop timer.
   Trials advance identical isolated ecologies. Pairwise physics has no
   effect on the controller input and is omitted in the dedicated trials. */
typedef struct {unsigned living,food,births,deaths,mutations;} Score;
typedef struct {Score score[2];unsigned seed,ticks;} Trial;
static struct {
    World isolated;
    Trial rows[10],pending;
    CodeResult result;
    unsigned count,arm,t,serial,kind,mode,size,state;
    double parameters[11];
} jobs;
enum { JOB_EMPTY, JOB_BUSY, JOB_DONE, JOB_FAILED, JOB_CANCELED, JOB_TRIAL=3 };
static int job_slice(void){
    if(jobs.state!=JOB_BUSY)return 0;
    if(jobs.kind!=JOB_TRIAL){
        World *owner=worlds+jobs.mode;
        if(!do_benchmark(jobs.kind,jobs.size,&jobs.result))jobs.state=JOB_FAILED;
        else{
            jobs.state=JOB_DONE;
            owner->log.timing[owner->runs%40]=(Timing){0};owner->code[owner->runs++%40]=jobs.result;
        }
        return 1;
    }
    World *original=w;
    w=&jobs.isolated;
    if(!jobs.t){
        clear(w,sizeof *w);w->seed=jobs.pending.seed;w->n=256;w->neural=jobs.arm;
        copy(w->param,jobs.parameters,sizeof w->param);
        rules_default(w);populate();
    }
    for(unsigned i=0;i<32&&jobs.t<jobs.pending.ticks;i++){
        w->tick=++jobs.t;
        if(!(jobs.t%4))evolve();
    }
    if(jobs.t==jobs.pending.ticks){
        jobs.pending.score[jobs.arm]=(Score){w->living,w->food,w->births,w->deaths,w->mutations};
        if(jobs.arm){jobs.rows[jobs.count++%10]=jobs.pending;jobs.state=JOB_DONE;}
        else{jobs.t=0;jobs.arm++;}
    }
    w=original;
    return 1;
}
static void trial_stats(const Trial *t){
    num("Seed ",t->seed);num("  Ticks ",t->ticks);nl();
    for(unsigned i=0;i<2;i++){
        const Score *s=&t->score[i];
        print(i?"Neural":"Heuristic");num("  Life ",s->living);num("  Food ",s->food);
        num("  Births ",s->births);num("  Lost ",s->deaths);num("  Mutations ",s->mutations);nl();
    }
}
static int job_cmd(char **a,int n){
    if(EQ(a[0],"experiments")){
        num("Controller comparisons ",jobs.count);nl();
        for(unsigned j=min(10,jobs.count);j;j--)trial_stats(&jobs.rows[(jobs.count-j)%10]);
        return 1;
    }
    if(EQ(a[0],"jobs")){
        if(n==2&&EQ(a[1],"cancel")&&jobs.state==JOB_BUSY)jobs.state=JOB_CANCELED;
        if(!jobs.state){print("No jobs yet.\n");return 1;}
        const char *const states[]={"","Running","Complete","Failed","Canceled"};
        num("Job ",jobs.serial);print("  ");print(jobs.kind==JOB_TRIAL?"Experiment":templates[jobs.kind]);
        print("  ");print(states[jobs.state]);nl();
        if(jobs.state==JOB_BUSY&&jobs.kind==JOB_TRIAL){
            num("Ticks ",jobs.t+jobs.arm*jobs.pending.ticks);num(" / ",2*jobs.pending.ticks);nl();
        }
        if(jobs.state==JOB_DONE){
            if(jobs.kind==JOB_TRIAL)trial_stats(&jobs.pending);
            else code_report(&jobs.result);
        }
        return 1;
    }
    if(jobs.state==JOB_BUSY){print("A job is running. Use jobs or jobs cancel.\n");return 1;}
    if(EQ(a[0],"experiment")){
        int idx=1+EQ(a[1],"run"),ticks=n==idx?240:integer(a[idx]);
        if(n>idx+1||!RANGE(ticks,4,1200))return 0;
        jobs.pending=(Trial){.seed=w->seed,.ticks=ticks};jobs.t=jobs.arm=0;
        copy(jobs.parameters,w->param,sizeof jobs.parameters);
        jobs.kind=JOB_TRIAL;
    }else{
        int kind=FIND(a[2],templates),size=n==4?integer(a[3]):512;
        if(n<3||n>4||kind<0||!RANGE(size,8,4096))return 0;
        if(!w->code_on){print("Enable with code on\n");return 1;}
        jobs.kind=kind;jobs.size=size;
    }
    jobs.mode=w->mode;jobs.state=JOB_BUSY;num("Queued job ",++jobs.serial);print(". Use jobs to check.\n");
    return 1;
}
static void component(const char *label,int value){print(label);print(value?" on   ":" off   ");}
static void engines(int channels){
    int active=w->active&&w->running;
    if(channels){
        component("Neural to evolution",w->active&&w->neural&&w->life);nl();
        component("Physics to chemistry",w->active&&w->physics&&w->chem);nl();
        print("Quantum and dimensions are independent.\n");return;
    }
    component("Universe",active);component("Physics",active&&w->physics);component("Chemistry",active&&w->chem);nl();
    component("Evolution",active&&w->life);component("Neural",active&&w->life&&w->neural);nl();
    component("Dimension",w->running&&w->spin);component("Quantum",w->running&&w->qauto);nl();
    component("Intelligence",w->running&&w->monitor);component("Code Lab",w->code_on);nl();
}
static void reseed_world(unsigned value,int defaults_only){
    int playing=w->running;
    World *old=&work.checkpoint;
    /* init's force scratch aliases work.checkpoint. Stage the fresh world,
       restore controls, then calculate fields after the final copy. */
    World *original=w;
    if(defaults_only){init(w->mode,value);w->running=playing;return;}
    w=old;init(original->mode,value);
    w->running=playing;w->playback=original->playback;w->active=original->active;w->physics=original->physics;
    w->chem=original->chem;w->life=original->life;w->neural=original->neural;w->confine=original->confine;
    w->dim=original->dim;w->rate=original->rate;w->depth=original->depth;w->spin=original->spin;
    w->projection=original->projection;w->monitor=original->monitor;w->qauto=original->qauto;
    w->code_on=original->code_on;w->runs=original->runs;copy(w->code,original->code,sizeof w->code);
    copy(w->log.timing,original->log.timing,sizeof w->log.timing);
    copy(w->rotation,original->rotation,sizeof w->rotation);
    w->optics.manual_planes=original->optics.manual_planes;
    w->study=original->study;
    w->study.saved_profile.theta=w->study.saved_profile.phi=0;
    for(int i=2;i<=10;i++)w->rotation[i].theta=w->rotation[i].phi=0;
    copy(w->param,original->param,8*sizeof(double));
    disk();copy(original,w,sizeof *w);w=original;field();w->samples=0;measure(1);
}
