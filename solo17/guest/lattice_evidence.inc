/* Port of shared/analysis.js. The discovery sample is the lowest stable
 * recording ID. Averages weight recordings equally, not individual rows. */
typedef struct {
    unsigned seen,passed,held,failures,priority,order,score,mean,spread;
    const char *status;
} Evaluation;
static Recording *evidence_order[R_SLOTS];
static unsigned evidence_size;
static Evaluation evaluations[4];
static int label_before(const char *l,const char *r){
    while(*l&&*l==*r){l++;r++;}
    return (uint8_t)*l<(uint8_t)*r;
}
static unsigned evaluate_evidence(unsigned a){
    unsigned n=0;
    for(unsigned i=0;i<R_SLOTS&&i<sequence;i++){
        Recording *r=&records[(sequence-i-1)%R_SLOTS];if(r->app!=a)continue;
        unsigned j=n++;
        while(j&&label_before(r->id,evidence_order[j-1]->id)){evidence_order[j]=evidence_order[j-1];j--;}
        evidence_order[j]=r;
    }
    evidence_size=n;
    if(!n)return 0;
    for(unsigned k=0;k<4;k++){
        Evaluation *e=&evaluations[k];memset(e,0,sizeof *e);
        double min=1,max=0,total=0;
        for(unsigned j=0;j<n;j++){
            Recording *r=evidence_order[j];
            unsigned count=r->n*17,success=count_pass(r,k);
            double p=(double)success/count;
            if(p<min)min=p;
            if(p>max)max=p;
            total+=p;
            if(!j){e->seen=count;e->passed=success;}
            else{e->held+=count;e->failures+=count-success;}
        }
        if(e->seen!=e->passed){e->priority=3;e->status="NOT_PROPOSED";e->failures=0;}
        else if(!e->held){e->priority=2;e->status="INSUFFICIENT_VALIDATION";}
        else if(e->failures){e->priority=4;e->status="CONTRADICTED";}
        else{e->priority=1;e->status="CONSISTENT_WITH_OBSERVATIONS";}
        double average=total/n,spread=max-min,dist=2*average-1;
        double score=.6*spread+.4*(1-(dist<0?-dist:dist));
        e->score=(unsigned)(score*10000+.5);e->mean=(unsigned)(average*10000+.5);
        e->spread=(unsigned)(spread*10000+.5);
    }
    return n;
}
static unsigned rank_evidence(unsigned order[4],int priority){
    for(unsigned i=0;i<4;i++){
        unsigned j=i;
        while(j){
            unsigned k=order[j-1];
            unsigned x=priority?evaluations[i].priority:evaluations[i].score;
            unsigned y=priority?evaluations[k].priority:evaluations[k].score;
            if(x<y||(x==y&&label_before(test_names[k],test_names[i])))break;
            order[j]=k;j--;
        }
        order[j]=i;
    }
    return order[0];
}
static void output_score(unsigned score,int file){
    if(file){emit_number(score/10000);emit_char('.');}
    else {print_num(score/10000);putc('.');}
    for(unsigned n=1000;n;n/=10){
        char c='0'+(score/n)%10;
        if(file)emit_char(c);else putc(c);
    }
}
static void recording_digest(const Recording *r,char hash[65]){
    doc_reset();emit_recording(r,2);lab_digest(hash,doc.buf,doc.n);
}
#include "lattice_review.inc"
static int score_evidence(unsigned a,int priorities,const char *file){
    if(!evaluate_evidence(a)){print("First capture a trace\n");return -1;}
    unsigned order[4],best=rank_evidence(order,priorities);
    if(file){
        doc_reset();emit_string("{\"runs\":");emit_number(evidence_size);
        emit_string(",\"discovery_run\":\"");emit_string(evidence_order[0]->id);emit_string("\",\"strategies\":[");
    }else num("Recordings ",evidence_size);
    for(unsigned i=0;i<4;i++){
        unsigned k=order[i];Evaluation *e=&evaluations[k];
        if(file){
            if(i)emit_char(',');
            emit_string("{\"hypothesis\":\"");emit_string(test_names[k]);
            emit_string("\",\"status\":\"");emit_string(e->status);
            emit_string("\",\"score\":");output_score(e->score,1);
            emit_string(",\"observed_pass_fraction\":");output_score(e->mean,1);
            emit_string(",\"between_run_spread\":");output_score(e->spread,1);
            emit_string(",\"validation_records\":");emit_number(e->passed==e->seen?e->held:0);
            emit_string(",\"counterexamples\":");emit_number(e->failures);
            emit_string(",\"priority\":");emit_number(e->priority);emit_char('}');
        }else{
            nl();print(test_names[k]);print("  ");
            if(priorities)print_num(e->priority);else output_score(e->score,0);
            nl();print(e->status);
        }
    }
    if(file){emit_string("]}");doc_save(file);}
    else {print("\nSuggested ");print(test_names[best]);nl();}
    return (int)best;
}
static int linked_recording(Job *job,const Recording *r){
    return r->linked==1&&job&&r->trial&&r->trial<=job->done&&str_eq(r->job,job->id);
}
static void evidence_export(unsigned a,const char *file){
    evaluate_evidence(a);
    Ledger *q=&ledgers[a];
    doc_reset();emit_string("{\"version\":\"23.0\"");evidence_stamp();
    emit_string(",\"playback_evidence\":[");
    for(unsigned i=0;i<evidence_size;i++){
        Recording *r=evidence_order[i];Job *job=job_by_id(q,r->job);
        unsigned at=doc.n;
        emit_recording(r,2);
        if(doc.full){print("Recording limit\n");return;}
        char digest[65];lab_digest(digest,doc.buf+at,doc.n-at);doc.n=at;
        if(i)emit_char(',');
        emit_string("{\"id\":\"");emit_string(r->id);emit_string("\",\"job_id\":");
        if(linked_recording(job,r)){emit_char('"');emit_string(r->job);emit_char('"');}
        else emit_string("null");
        unsigned same=count_pass(r,0);
        emit_string(",\"records\":");emit_number(r->n*17);emit_string(",\"changed\":");emit_number(r->n*17-same);
        emit_string(",\"unchanged\":");emit_number(same);emit_string(",\"sha256\":\"");emit_string(digest);emit_string("\"}");
    }
    intelligence_summary(q);doc_save(file);
}
static void attach_cycle(unsigned a,unsigned hypothesis){
    Job *j=&ledgers[a].job[0];
    if(!evidence_size||!j->id[0])return;
    lab_id(j->cycle,a);j->hypothesis=hypothesis;
    memcpy(j->discovery,evidence_order[0]->id,33);
    recording_digest(evidence_order[0],j->digest);
    print("Cycle ");print(test_names[hypothesis]);nl();
}
static void trace_review(unsigned a,unsigned ix,const char *file){
    Ledger *q=&ledgers[a];
    if(!ix||ix>q->count){print("Use joblog for history numbers\n");return;}
    Job *j=&q->job[ix-1];
    unsigned failed=0,total=0,links=0;
    if(file){doc_reset();emit_string("{\"job_id\":\"");emit_string(j->id);emit_string("\",\"linked_playback_ids\":[");}
    if(j->status==J_DONE&&evaluate_evidence(a)){
        for(unsigned i=0;i<evidence_size;i++){
            Recording *r=evidence_order[i];
            if(!linked_recording(j,r)||str_eq(j->discovery,r->id))continue;
            if(file){if(links)emit_char(',');emit_char('"');emit_string(r->id);emit_char('"');}
            links++;total+=r->n*17;failed+=r->n*17-count_pass(r,j->hypothesis);
        }
    }
    const char *assessment=j->status==J_RUN?"PENDING":j->status!=J_DONE?"INCOMPLETE_JOB":
        !total?"INSUFFICIENT_LINKED_EVIDENCE":failed?"CONTRADICTED":"CONSISTENT_WITH_OBSERVATIONS";
    if(file){
        emit_string("],\"tested_records\":");emit_number(total);emit_string(",\"counterexamples\":");emit_number(failed);
        emit_string(",\"assessment\":\"");emit_string(assessment);emit_char('"');
        if(j->cycle[0]){
            emit_string(",\"cycle_id\":\"");emit_string(j->cycle);
            emit_string("\",\"job_status\":\"");emit_string(status_names[j->status]);
            emit_string("\",\"completed_runs\":");emit_number(j->done);
            emit_string(",\"expected_runs\":");emit_number(j->reps);
            emit_string(",\"limitations\":[\"Only verified follow-up recordings are tested.\","
                "\"Repeated runs can share the same starting state.\"]");
        }
        emit_char('}');doc_save(file);return;
    }
    print(j->id);nl();print(test_names[j->hypothesis]);nl();
    num("Completed ",j->done);num("/",j->reps);num("   Linked ",links);
    num("\nRows ",total);num("  Counterexamples ",failed);nl();print(assessment);nl();
}
static int evidence_cmd(unsigned a,char **v,unsigned n){
    const char *op=v[0];unsigned x=0,y=0;Ledger *q=&ledgers[a];Project *p=&apps[a];
    if(str_eq(op,"searchtakes")){search_recordings(a,v,n);return 1;}
    if(str_eq(op,"discover")&&n==2){discovery_report(a,v[1]);return 1;}
    if(str_eq(op,"stagereport")){
        if((n==3||n==4)&&parse(v[1],10,R_SLOTS,&x)&&x&&(n==3||(parse(v[2],10,R_SLOTS,&y)&&y)))
            stage_report(a,x,y,v[n-1]);
        else print("stagereport TAKE [TAKE] FILE.md\n");
        return 1;
    }
    if(str_eq(op,"watch")){
        if(n==2&&str_eq(v[1],"clear"))q->n=0;
        else if(n>1){
            unsigned indices[TRACE_MAX];
            if(n>TRACE_MAX+1){print("Watch at most 16 cells\n");return 1;}
            for(unsigned i=0;i<n-1;i++){
                if(!address(v[i+1],p->view.s.count,&indices[i])){print("Cell out of range\n");return 1;}
                for(unsigned j=0;j<i;j++)if(indices[i]==indices[j]){print("Duplicate cell\n");return 1;}
            }
            q->n=n-1;memcpy(q->watch,indices,q->n*4);
        }
        if(!q->n)print("Using current cell for trials\n");
        for(unsigned i=0;i<q->n;i++){
            num("Cell ",q->watch[i]);print("  ");
            if(q->watch[i]<p->view.s.count)hex(p->view.s.cells[q->watch[i]]);else print("outside grid");
            nl();
        }
        return 1;
    }
    if(str_eq(op,"tracewatch")){
        unsigned cells[TRACE_MAX],k=watched(a,cells,&p->view);
        before(p);hex_multi_config(cells,k);advance(p);show_trace(p,0);num("Slots recorded ",k);nl();return 1;
    }
    if(str_eq(op,"joblog")){
        x=1;
        if(n>1&&!parse(v[1],10,J_HISTORY,&x))x=1;
        if(!x)x=1;
        num("Jobs ",q->count);print("  Latest first\n");
        for(unsigned i=x-1;i<q->count&&i<x+11;i++){
            Job *j=&q->job[i];
            num("",i+1);print("  ");print(status_names[j->status]);num("  ",j->done);num("/",j->reps);
            if(j->slot)num("  slot ",j->slot);
            if(j->cycle[0])print("  cycle");
            nl();
        }
        print("review N [FILE]  rerun N\n");return 1;
    }
    if(str_eq(op,"rerun")&&n==2&&parse(v[1],10,q->count,&x)&&x){
        Job plan=q->job[x-1];
        for(unsigned i=0;i<plan.n;i++)if(plan.cells[i]>=p->view.s.count){print("Choose matching dimensions\n");return 1;}
        unsigned tmp[TRACE_MAX],m=q->n;memcpy(tmp,q->watch,sizeof tmp);
        q->n=plan.n;memcpy(q->watch,plan.cells,sizeof tmp);
        submit(a,1,plan.steps,plan.reps,plan.bond+1);
        q->n=m;memcpy(q->watch,tmp,sizeof tmp);return 1;
    }
    if(str_eq(op,"review")&&n<=3){
        x=1;if(n>1&&!parse(v[1],10,J_HISTORY,&x))x=0;
        trace_review(a,x,n==3?v[2]:0);return 1;
    }
    if(str_eq(op,"score")||str_eq(op,"recommend")){
        if(n==3&&str_eq(v[1],"full"))ranked_report(a,str_eq(op,"recommend"),v[2]);
        else if(n<=2)score_evidence(a,str_eq(op,"recommend"),n==2?v[1]:0);
        else print("score|recommend [full] [FILE]\n");
        return 1;
    }
    if(str_eq(op,"evidence")&&n==2){evidence_export(a,v[1]);return 1;}
    if(str_eq(op,"cycle")){
        if(!evaluate_evidence(a)){print("Capture at least one trace\n");return 1;}
        unsigned ord[4],key=rank_evidence(ord,0);x=3;y=2;
        if(n>1){
            if(str_eq(v[1],"auto"))key=ord[0];
            else for(key=0;key<4&&!str_eq(v[1],test_names[key]);key++);
        }
        if(key>=4||n>4||(n>2&&(!parse(v[2],10,20,&x)||!x))||(n>3&&(!parse(v[3],10,100,&y)||!y))){
            print("cycle auto [steps repeats]\nUse score to see keys\n");return 1;
        }
        unsigned old=id_counter;submit(a,1,x,y,0);
        if(old!=id_counter)attach_cycle(a,key);
        return 1;
    }
    return 0;
}
