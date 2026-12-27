/* A result is attached to stable job and experiment IDs. Reusing one of the
 * three execution slots must never associate an older trace with a new job. */
typedef struct {
    char id[33],cycle[33],discovery[33],digest[65];
    uint64_t stamp;
    unsigned steps,reps,done,status,cells[TRACE_MAX],n,hypothesis,bond,slot;
} Job;
typedef struct {
    Job job[J_HISTORY];
    unsigned count,watch[TRACE_MAX],n;
} Ledger;
static Ledger ledgers[LS_COUNT],staged_ledger;
static const char *const test_names[]={"unchanged_cell","zero_output","low_byte_preserved","parity_preserved"};
static const char *const status_names[]={"none","running","completed","cancelled","failed","interrupted"};
static unsigned id_counter;
static void lab_id(char id[33],unsigned a){
    uint64_t t=timer_ticks;
    unsigned part[]={t>>32,t,0xa8000000u|(a<<24)|apps[a].view.s.checksum,++id_counter};
    for(unsigned i=0;i<32;i++)id[i]="0123456789abcdef"[(part[i/8]>>(28-4*(i%8)))&15];
    id[32]=0;
}
static int valid_id(const char *id){
    for(unsigned i=0;i<32;i++)if(!jdigit(id[i])&&(id[i]<'a'||id[i]>'f'))return 0;
    return !id[32];
}
static Job *job_by_id(Ledger *q,const char *id){
    for(unsigned i=0;i<q->count;i++)if(str_eq(q->job[i].id,id))return &q->job[i];
    return 0;
}
static unsigned watched(unsigned a,unsigned *out,const Frame *f){
    Ledger *q=&ledgers[a];
    unsigned n=0;
    for(unsigned i=0;i<q->n;i++)if(q->watch[i]<f->s.count)out[n++]=q->watch[i];
    if(!n)out[n++]=f->cursor;
    return n;
}
static void sync_job(Experiment *e){
    Job *job=job_by_id(&ledgers[e->app],e->job);
    if(job){job->status=e->status;job->done=e->done;}
}
static void register_job(Experiment *e){
    Ledger *q=&ledgers[e->app];
    unsigned slot=(unsigned)(e-runs)+1;
    for(unsigned a=0;a<LS_COUNT;a++)for(unsigned i=0;i<ledgers[a].count;i++)
        if(ledgers[a].job[i].slot==slot)ledgers[a].job[i].slot=0;
    /* Keep jobs occupying other execution slots even after many submissions. */
    unsigned tail=q->count;
    if(tail==J_HISTORY){
        tail--;
        while(tail&&q->job[tail].slot)tail--;
    }else q->count++;
    for(unsigned i=tail;i;i--)q->job[i]=q->job[i-1];
    Job *j=&q->job[0];memset(j,0,sizeof *j);
    do{lab_id(e->job,e->app);}while(job_by_id(q,e->job));
    memcpy(j->id,e->job,33);
    e->n=watched(e->app,e->cells,&e->start);
    j->n=e->n;memcpy(j->cells,e->cells,e->n*sizeof(unsigned));
    uint64_t now=lab_ms();j->stamp=now?now/1000:timer_ticks/100;
    j->status=e->status;j->steps=e->steps;j->reps=e->reps;
    j->bond=e->start.param[2];j->slot=slot;
    e->experiment[0]=0;
}
static unsigned passes(const HexTrace *r,unsigned key){
    unsigned x=r->input,y=r->output;
    if(!key)return x==y;
    if(key==1)return !y;
    return key==2?(x&255)==(y&255):(x&1)==(y&1);
}
static unsigned count_pass(const Recording *r,unsigned key){
    unsigned n=0;
    for(unsigned j=0;j<r->n;j++)for(unsigned k=0;k<17;k++)n+=passes(&r->slot[j][k],key);
    return n;
}
