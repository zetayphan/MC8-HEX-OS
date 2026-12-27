/* Native Lab X experiments. Jobs have disjoint starting and working frames.
 * One cooperative quantum advances at most one tick for each active job. */
enum { J_SLOTS=3,J_RUN=1,J_DONE=2,J_HALTED=3,J_FAIL=4,J_INTERRUPTED=5,R_SLOTS=512,J_HISTORY=96 };
typedef struct {
    Frame start,current;
    unsigned app,status,steps,reps,done,position,seed,first,consistent,same,changed;
    unsigned peak,stage[17];
    uint64_t elapsed;
    char job[33],experiment[33];
    unsigned cells[TRACE_MAX],n;
} Experiment;
static Experiment runs[J_SLOTS];
static struct {unsigned steps,reps,limit; } design[3];
typedef struct {
    uint64_t tick;
    unsigned app,source,seq,n,trial,linked,flags;
    char created[40];
    char id[33],job[33],experiment[33];
    HexTrace slot[TRACE_MAX][17];
} Recording;
static Recording records[R_SLOTS];
static unsigned sequence;
#include "lattice_ledger.inc"
static Recording *recent(unsigned a,unsigned ordinal) {
    for(unsigned i=0;i<R_SLOTS&&i<sequence;i++){
        Recording *r=&records[(sequence-1-i)%R_SLOTS];
        if(r->app==a&&!ordinal--)return r;
    }
    return 0;
}
static Recording *keep_record(unsigned a,unsigned source,uint64_t tick,unsigned n,HexTrace slot[][17]){
    Recording *dst=&records[sequence%R_SLOTS];
    dst->linked=dst->trial=0;lab_iso(dst->created,lab_ms());
    dst->flags=source?runs[source-1].current.s.flags:apps[a].view.s.flags;
    dst->job[0]=dst->experiment[0]=0;
    lab_id(dst->id,a);
    dst->tick=tick;dst->n=n;dst->source=source;dst->app=a;
    dst->seq=++sequence;memcpy(dst->slot,slot,n*sizeof slot[0]);return dst;
}
static void collect_trace(Project *p){
    keep_record(p-apps,0,p->trace_tick,p->trace_size,p->trace);
}
static void statistics(const HexState *s) {
    /* Three stable radix passes. Work only in the idle engine buffers. */
    unsigned hist[3][256]={{0}},r[3]={0},n=s->count;
    uint64_t gradient=0,sq[3]={0},rg=0;
    unsigned transitions=0;
    for(unsigned i=0;i<n;i++){
        unsigned x=s->cells[i];
        old[i]=x;
        if(i)transitions+=x!=s->cells[i-1];
        rg+=((x>>16)&255)*((x>>8)&255);
        for(unsigned j=0;j<3;j++){
            unsigned channel=(x>>(16-8*j))&255;
            hist[j][channel]++;r[j]+=channel;sq[j]+=channel*channel;
            if(i)gradient+=absd(channel,(s->cells[i-1]>>(16-8*j))&255);
        }
    }
    uint32_t *src=old,*dst=next;
    for(unsigned j=0;j<3;j++){
        unsigned pos[256],base=0;
        for(unsigned i=0;i<256;i++){pos[i]=base;base+=hist[2-j][i];}
        for(unsigned i=0;i<n;i++)dst[pos[(src[i]>>(j*8))&255]++]=src[i];
        uint32_t *tmp=src;src=dst;dst=tmp;
    }
    unsigned distinct=1;
    for(unsigned i=1;i<n;i++)distinct+=src[i]!=src[i-1];
    num("Distinct ",distinct);num(" / ",n);num("\nTransitions ",transitions);
    num("\nRGB gradient ",gradient);nl();
    print("   Mean  Median  Variance\n");
    for(unsigned j=0;j<3;j++) {
        unsigned median=0,total=0;
        while(median<255 && (total+=hist[j][median])<(n+1)/2)median++;
        putc("RGB"[j]);num("  ",r[j]/n);num("    ",median);
        num("      ",(sq[j]*n-(uint64_t)r[j]*r[j])/((uint64_t)n*n));nl();
    }
    int64_t cov=(int64_t)(rg*n)-(int64_t)r[0]*r[1];
    double var0=(double)(sq[0]*n-(uint64_t)r[0]*r[0]);
    double var1=(double)(sq[1]*n-(uint64_t)r[1]*r[1]);
    if(var0>0&&var1>0) {
        double radius=var0+var1;
        for(unsigned j=0;j<32;j++)radius=(radius+var0*var1/radius)*0.5;
        num(cov<0?"R-G corr x1000 -":"R-G corr x1000 ",(unsigned)((cov<0?-cov:cov)*1000.0/radius+0.5));nl();
    }else print("R-G correlation undefined\n");
}
static unsigned changed_cells(const HexState *a,const HexState *b) {
    unsigned count=0;
    for(unsigned i=0;i<a->count;i++)count+=a->cells[i]!=b->cells[i];
    return count;
}
static void start_job(Experiment *j,unsigned steps,unsigned reps){
    j->current=j->start;j->steps=steps;j->reps=reps;j->status=J_RUN;
    j->position=j->done=j->first=j->changed=j->peak=j->elapsed=j->same=0;
    j->consistent=1;memset(j->stage,0,sizeof j->stage);
}
static void work_job(unsigned id){
    Experiment *j=&runs[id];const uint64_t start=timer_ticks;
    unsigned rgb[3],after[3];
    if(!j->position)lab_id(j->experiment,j->app);
    totals(&j->current.s,rgb);hex_multi_config(j->cells,j->n);cycle(&j->current);
    totals(&j->current.s,after);
    j->same+=rgb[0]==after[0]&&rgb[1]==after[1]&&rgb[2]==after[2];
    for(unsigned k=0;k<17;k++)j->stage[k]+=j->current.s.stage_changes[k];
    Recording *take=keep_record(j->app,id+1,j->current.s.tick,j->n,multi_records);
    memcpy(take->job,j->job,33);memcpy(take->experiment,j->experiment,33);
    take->trial=j->done+1;take->linked=1;
    hex_multi_config(0,0);
    if(++j->position>=j->steps){
        if(!j->done)j->first=j->current.s.checksum;
        else j->consistent&=j->first==j->current.s.checksum;
        j->changed=changed_cells(&j->current.s,&j->start.s);
        j->done++;
        if(j->done<j->reps){j->position=0;j->current=j->start;}
        else j->status=J_DONE;
    }
    uint64_t span=timer_ticks-start;
    j->elapsed+=span;sync_job(j);
    if(span>j->peak)j->peak=span;
}
static void submit(unsigned a,unsigned count,unsigned steps,unsigned repeats,unsigned adaptive){
    unsigned free_count=0;
    for(unsigned i=0;i<J_SLOTS;i++)free_count+=runs[i].status!=J_RUN;
    if(count>free_count){print("Jobs busy. Use jobs or cancel\n");return;}
    unsigned slot[J_SLOTS],num_slots=0;
    for(unsigned pass=0;pass<2;pass++)
        for(unsigned i=0;i<J_SLOTS;i++)if((!pass&&!runs[i].status)||(pass&&runs[i].status>J_RUN))slot[num_slots++]=i;
    for(unsigned j=0;j<count;j++){
        Experiment *e=&runs[slot[j]];
        e->start=apps[a].view;e->app=a;
        if(count>1)e->start.param[2]=50*j;
        if(adaptive)e->start.param[2]=adaptive-1;
        start_job(e,steps,repeats);register_job(e);
        num("Queued ",slot[j]+1);num("  Bond ",e->start.param[2]);num("  Steps ",steps);num(" x ",repeats);nl();
    }
}
static void job_list(void) {
    for(unsigned i=0;i<J_SLOTS;i++){
        Experiment *j=&runs[i];
        if(!j->status){num("Free slot ",i+1);nl();continue;}
        num("",i+1);print(" ");print(names[j->app]);print(j->status==J_DONE?" complete":j->status==J_RUN?" running":" stopped");
        num(" ",j->done);num("/",j->reps);
        num("\n  Step ",j->position);num("/",j->steps);print("  ");hex(j->current.s.checksum);nl();
        if(j->status==J_DONE){
            num("  Changed ",j->changed);
            if(j->reps>1)print(j->consistent?"  Sums agree":"  Mismatch");
            num("\n  RGB conserved ",j->same);num("/",j->steps*j->reps);nl();
        }
    }
}
static void observations(unsigned a,unsigned k,unsigned repeat) {
    Frame *f=&apps[a].view;
    unsigned exact=0,conserved=0,recur=0;
    uint32_t seen[65];seen[0]=f->s.checksum;trial=*f;
    uint64_t t0=timer_ticks;
    for(unsigned i=1;i<=k;i++){
        unsigned before_rgb[3],after_rgb[3];totals(&trial.s,before_rgb);
        cycle(&trial);totals(&trial.s,after_rgb);
        conserved+=before_rgb[0]==after_rgb[0]&&before_rgb[1]==after_rgb[1]&&before_rgb[2]==after_rgb[2];
        for(unsigned j=0;j<i;j++)if(seen[j]==trial.s.checksum){recur++;break;}
        seen[i]=trial.s.checksum;
    }
    num("Trial ticks ",k);num("\nRGB totals preserved ",conserved);num("/",k);
    num("\nRepeated cell sums ",recur);num("\nChanged cells ",changed_cells(&trial.s,&f->s));nl();
    if(repeat){
        trial=*f;
        for(unsigned i=1;i<=k;i++){cycle(&trial);exact+=seen[i]==trial.s.checksum;}
        num("Replicated sums ",exact);num("/",k);nl();
    }
    num("Clock ticks (10ms) ",timer_ticks-t0);nl();
    print("Original frame retained\n");
}
static void predicates(unsigned a,int detail) {
    unsigned count=0,all=0,held=0,passes[4]={0},discovery[4]={0},initial=0;
    for(int i=R_SLOTS-1;i>=0;i--){
        const Recording *r=recent(a,i);
        if(!r)continue;
        unsigned unchanged=0;
        for(unsigned j=0;j<r->n;j++)for(unsigned k=0;k<17;k++){
            unsigned x=r->slot[j][k].input,y=r->slot[j][k].output;
            unsigned checks[]={x==y,y==0,(x&255)==(y&255),(x&1)==(y&1)};
            unchanged+=checks[0];
            for(unsigned m=0;m<4;m++)if(count)passes[m]+=checks[m];else discovery[m]+=checks[m];
            if(count)held++;else initial++;
            all++;
        }
        if(detail){
            num("Run ",r->seq);num("  changed ",r->n*17-unchanged);num("/",r->n*17);nl();
        }
        count++;
    }
    if(!count){print("Capture with trace 0 first\n");return;}
    num("Runs ",count);num("  Rows ",all);num("  Held ",held);nl();
    static const char *const labels[]={"Same","Zero","Low byte","Parity"};
    for(unsigned i=0;i<4;i++){
        print(labels[i]);num(" ",discovery[i]);num("/",initial);
        if(discovery[i]<initial)print(" rejected");
        else if(!held)print(" need more");
        else num(" failures ",held-passes[i]);
        nl();
    }
}
static unsigned strategies(unsigned a,int show){
    unsigned order[17],scores[17]={0},sample=0;
    for(unsigned i=0;i<R_SLOTS;i++){
        Recording *r=recent(a,i);
        if(!r)break;
        for(unsigned j=0;j<r->n;j++){
            sample++;
            for(unsigned k=0;k<17;k++)scores[k]+=r->slot[j][k].input!=r->slot[j][k].output;
        }
    }
    for(unsigned i=0;i<17;i++){
        unsigned pos=i;
        while(pos&&scores[order[pos-1]]<scores[i]){order[pos]=order[pos-1];pos--;}
        order[pos]=i;
    }
    if(!sample){print("First capture a trace\n");return 0;}
    unsigned best=0,bond=apps[a].view.param[2];
    for(unsigned i=0;i<J_SLOTS;i++){
        Experiment *j=&runs[i];
        if(j->status==J_DONE&&j->app==a&&j->changed>=best){best=j->changed;bond=j->start.param[2];}
    }
    unsigned proposal=bond>85?bond-10:bond+10;
    if(show) {
        print("Most changed stages\n");
        for(unsigned i=0;i<5;i++){num("",order[i]+1);print(" ");print(stages[order[i]]);num(" ",scores[order[i]]);num("/",sample);nl();}
        num("Next trial bond ",proposal);print("\nUse followup to submit\n");
    }
    return proposal+1;
}
#include "lattice_notebook.inc"
static void render_markdown(unsigned a){
    doc_reset();const HexState *s=&apps[a].view.s;
    emit_string("# Hex Lab X\n\nCurrent tick ");emit_number(s->tick);
    emit_string(", side length ");emit_number(s->dimension);
    emit_string(", checksum ");emit_number(s->checksum);
    emit_string("\n\n## Notebook\n\n");emit_string(notebook[a==LS_LAB]);
    book_report(a);
    emit_string("\n\n## Observations\n\n");
    Acquisition *ac=&acquisitions[a==LS_LAB];
    emit_string("Timer samples ");emit_number(ac->log.n);emit_string(". Saved batches ");emit_number(ac->count);emit_string(".\n");
    for(unsigned i=0;i<ac->count;i++){
        Series *q=&ac->sets[i];if(!q->n)continue;
        emit_string("- Batch ");emit_number(i+1);emit_string(", rows ");emit_number(q->n);
        emit_string(", tick ");emit_number(measurement_at(q,0)->tick);emit_string(" through ");emit_number(measurement_at(q,q->n-1)->tick);
        emit_string(", final gradient ");emit_number(measurement_at(q,q->n-1)->metric[2]);emit_char('\n');
    }
    emit_string("\n\n## Experiments\n\n");
    for(unsigned i=0;i<J_SLOTS;i++){
        const Experiment *j=&runs[i];if(j->app!=a||!j->status)continue;
        emit_string("- Job ");emit_number(i+1);emit_string(" completed ");emit_number(j->done);emit_string(" of ");emit_number(j->reps);
        emit_string(" trials. Last checksum ");emit_number(j->current.s.checksum);emit_string(".\n");
    }
    for(unsigned i=0;i<R_SLOTS;i++){
        Recording *r=recent(a,i);if(!r)break;
        emit_string("\n## Recording ");emit_number(r->seq);emit_string(" at tick ");emit_number(r->tick);
        emit_string("\n\n| Cell | Stage | Input | Output | XOR |\n|---:|---:|---:|---:|---:|\n");
        for(unsigned j=0;j<r->n;j++)for(unsigned k=0;k<17;k++){
            HexTrace *t=&r->slot[j][k];
            unsigned cols[]={t->index,k+1,t->input,t->output,t->input^t->output};
            for(unsigned c=0;c<5;c++){emit_char('|');emit_number(cols[c]);}
            emit_string("|\n");
        }
    }
    emit_string("\nTrace rows describe selected cells before postprocessing. Matching checksums alone cannot establish equal states.\n");
}
static void markdown(unsigned a,const char *name){
    render_markdown(a);doc_save(name);
}
