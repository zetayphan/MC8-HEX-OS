/* Hex Lab X queue-v22, cycle plans and linked recordings. The original
 * browser resolves playback IDs inside the result for each repetition. */
static Experiment staged_runs[J_SLOTS];
static void emit_job(const Job *job,unsigned a){
    unsigned state=job->status==J_RUN?J_INTERRUPTED:job->status;
    emit_string("{\"id\":\"");emit_string(job->id);emit_string("\",\"created\":");emit_number(job->stamp);
    emit_string(",\"updated\":");emit_number(job->stamp);emit_string(",\"status\":\"");emit_string(status_names[state]);
    emit_string("\",\"cells\":");emit_array(job->cells,job->n);emit_string(",\"steps\":");emit_number(job->steps);
    emit_string(",\"repetitions\":");emit_number(job->reps);emit_string(",\"completed\":");emit_number(job->done);
    emit_string(",\"mc8_bond\":");emit_number(job->bond);emit_string(",\"error\":null,\"results\":[");
    unsigned written=0;
    /* Walk once in chronological order. Only completed repetitions count.
     * Interleaved slots and retries retain separate experiment IDs. */
    char current[33]={0};
    for(unsigned i=0;i<sequence&&i<R_SLOTS;i++){
        unsigned ordinal=(sequence>R_SLOTS?R_SLOTS:sequence)-1-i;
        Recording *r=&records[(sequence-1-ordinal)%R_SLOTS];
        if(r->app!=a||!r->linked||!r->trial||r->trial>job->done||!str_eq(r->job,job->id))continue;
        if(!str_eq(current,r->experiment)){
            if(written)emit_string("],\"reports\":[]},");
            emit_string("{\"experiment_id\":\"");emit_string(r->experiment);
            emit_string("\",\"mc8_trial\":");emit_number(r->trial);
            emit_string(",\"playback_runs\":[");
            memcpy(current,r->experiment,33);written++;
        }else emit_char(',');
        emit_char('"');emit_string(r->id);emit_char('"');
    }
    if(written)emit_string("],\"reports\":[]}");
    emit_string("]}");
}
static void emit_queue(unsigned a){
    Ledger *q=&ledgers[a];
    emit_string(",\"prefs.watch\":");emit_array(q->watch,q->n);
    emit_string(",\"queue-v22\":{\"jobs\":[");
    for(unsigned i=0;i<q->count;i++){
        if(i)emit_char(',');
        emit_job(&q->job[i],a);
    }
    emit_string("],\"cycles\":[");
    unsigned n=0;
    for(unsigned i=0;i<q->count;i++){
        Job *j=&q->job[i];if(!j->cycle[0])continue;
        if(n++)emit_char(',');
        emit_string("{\"id\":\"");emit_string(j->cycle);emit_string("\",\"job_id\":\"");
        emit_string(j->id);emit_string("\",\"created\":");emit_number(j->stamp);
        emit_string(",\"status\":\"queued\",\"plan\":{\"hypothesis\":\"");emit_string(test_names[j->hypothesis]);
        emit_string("\",\"discovery_run\":\"");emit_string(j->discovery);emit_string("\",\"discovery_sha256\":\"");
        emit_string(j->digest);emit_string("\",\"cells\":");emit_array(j->cells,j->n);
        emit_string(",\"steps\":");emit_number(j->steps);emit_string(",\"repetitions\":");emit_number(j->reps);
        emit_string("}}");
    }
    emit_string("]}");
    /* Native extension retains repeatable starting and result frames. */
    emit_string(",\"lab.mc8.jobs\":[");n=0;
    for(unsigned i=0;i<J_SLOTS&&!doc.full;i++){
        Experiment *e=&runs[i];if(!e->status||e->app!=a)continue;
        if(n++)emit_char(',');
        emit_string("{\"job\":\"");emit_string(e->job);emit_string("\",\"slot\":");emit_number(i+1);
        emit_string(",\"first\":");emit_number(e->first);emit_string(",\"same\":");emit_number(e->same);
        emit_string(",\"consistent\":");emit_number(e->consistent);emit_string(",\"position\":");emit_number(e->position);
        emit_string(",\"peak\":");emit_number(e->peak);emit_string(",\"elapsed\":");emit_number(e->elapsed);
        emit_string(",\"changes\":");emit_array(e->stage,17);
        emit_string(",\"start\":");emit_native(&e->start,apps[a].period);
        emit_string(",\"result\":");emit_native(&e->current,apps[a].period);emit_char('}');
    }
    emit_char(']');
}
static int read_lab_id(Span value,char *s){
    return jcopy(value,s,33)&&valid_id(s);
}
static int job_cells(Span row,unsigned *out,unsigned *n,int empty){
    if(!row.p||*row.p!='[')return 0;
    *n=jarray(row,out,TRACE_MAX,MAX_CELLS-1);
    if(!*n)return empty&&*jwhite(row.p+1)==']';
    for(unsigned i=0;i<*n;i++)for(unsigned j=0;j<i;j++)if(out[i]==out[j])return 0;
    return 1;
}
static int read_job(Span row,Job *job,Recording *takes,unsigned count){
    Span state=jfind(row,"status"),results=jfind(row,"results"),result;
    if(!read_lab_id(jfind(row,"id"),job->id)||
       !job_cells(jfind(row,"cells"),job->cells,&job->n,0)||
       !jget(row,"steps",100,&job->steps)||!job->steps||
       !jget(row,"repetitions",100,&job->reps)||!job->reps||
       !jget(row,"completed",job->reps,&job->done)||
       !results.p||*results.p!='[')return 0;
    for(unsigned i=J_DONE;i<=J_INTERRUPTED;i++)if(jmatch(state,status_names[i]))job->status=i;
    if(!job->status||(job->status==J_DONE&&job->done!=job->reps))return 0;
    jget(row,"mc8_bond",100,&job->bond);
    Span stamp=jfind(row,"created");
    if(stamp.p){const char *c=stamp.p;while(c<stamp.end&&jdigit(*c))c++;jnum((Span){stamp.p,c},UINT64_MAX,&job->stamp);}
    const char *p=0;
    unsigned k=0;
    while(jnext(results,&p,0,&result)){
        char eid[33];Span ids=jfind(result,"playback_runs"),ref;
        if(++k>job->done||!read_lab_id(jfind(result,"experiment_id"),eid)||!ids.p||*ids.p!='[')return 0;
        unsigned number=k;
        if(jfind(result,"mc8_trial").p&&(!jget(result,"mc8_trial",job->done,&number)||!number))return 0;
        const char *q=0;
        while(jnext(ids,&q,0,&ref)){
            char id[33];if(!read_lab_id(ref,id))return 0;
            for(unsigned j=0;j<count;j++){
                Recording *r=&takes[j];
                if(!str_eq(r->id,id))continue;
                if(!str_eq(r->job,job->id)||!str_eq(r->experiment,eid)||r->linked!=2)return 0;
                r->trial=number;r->linked=1;break;
            }
        }
    }
    return 1;
}
static int stage_queue(unsigned a,Span data,Recording *takes,unsigned count){
    Ledger *q=&staged_ledger;
    memset(q,0,sizeof *q);memset(staged_runs,0,sizeof staged_runs);
    Span watch=jfind(data,"prefs.watch");
    if(watch.p&&!job_cells(watch,q->watch,&q->n,1))return 0;
    Span queue=jfind(data,"queue-v22"),active=jfind(data,"lab.mc8.jobs");
    Span jobs=jfind(queue,"jobs"),cycles=jfind(queue,"cycles"),row;
    if(queue.p&&(!jobs.p||*jobs.p!='['||!cycles.p||*cycles.p!='['))return 0;
    const char *p=0;
    while(jnext(jobs,&p,0,&row)){
        if(q->count>=J_HISTORY)return 0;
        Job *j=&q->job[q->count];
        if(!read_job(row,j,takes,count)||job_by_id(q,j->id))return 0;
        q->count++;
    }
    p=0;
    while(jnext(cycles,&p,0,&row)){
        char id[33];Span plan=jfind(row,"plan"),key=jfind(plan,"hypothesis");
        if(!read_lab_id(jfind(row,"job_id"),id))return 0;
        Job *j=job_by_id(q,id);
        if(!j||j->cycle[0]||!read_lab_id(jfind(row,"id"),j->cycle)||
            !read_lab_id(jfind(plan,"discovery_run"),j->discovery)||
            !jcopy(jfind(plan,"discovery_sha256"),j->digest,65))return 0;
        for(unsigned k=0;k<64;k++)if(hex17(j->digest[k])<0)return 0;
        for(j->hypothesis=0;j->hypothesis<4;j->hypothesis++)if(jmatch(key,test_names[j->hypothesis]))break;
        if(j->hypothesis==4)return 0;
    }
    if(active.p&&*active.p!='[')return 0;
    p=0;unsigned used=0;
    while(jnext(active,&p,0,&row)){
        char id[33];unsigned slot,period;
        if(!read_lab_id(jfind(row,"job"),id)||!jget(row,"slot",J_SLOTS,&slot)||!slot)return 0;
        Job *j=job_by_id(q,id);
        if(!j||j->slot)return 0;
        unsigned requested=slot-1;
        slot=J_SLOTS;
        for(unsigned i=0;i<J_SLOTS;i++){
            unsigned k=(requested+i)%J_SLOTS;
            if(!(used&(1u<<k))&&(!runs[k].status||runs[k].app==a)){slot=k;break;}
        }
        if(slot==J_SLOTS)return 0;
        used|=1u<<slot;j->slot=slot+1;
        Experiment *e=&staged_runs[slot];
        if(!decode_native(jfind(row,"start"),&period))return 0;
        e->start=trial;
        if(!decode_native(jfind(row,"result"),&period)||e->start.s.count!=trial.s.count)return 0;
        e->current=trial;e->changed=changed_cells(&e->start.s,&e->current.s);
        for(unsigned k=0;k<j->n;k++)if(j->cells[k]>=trial.s.count)return 0;
        if(!jget(row,"first",MASK,&e->first)||!jget(row,"same",j->steps*j->reps,&e->same)||
           !jget(row,"consistent",1,&e->consistent)||!jget(row,"position",j->steps,&e->position)||
           !jget(row,"peak",UINT32_MAX,&e->peak)||!jnum(jfind(row,"elapsed"),UINT64_MAX,&e->elapsed)||
           jarray(jfind(row,"changes"),e->stage,17,MAX_CELLS*j->steps*j->reps)!=17)return 0;
        e->app=a;e->status=j->status;e->done=j->done;e->steps=j->steps;e->reps=j->reps;
        e->n=j->n;memcpy(e->cells,j->cells,sizeof e->cells);memcpy(e->job,j->id,33);
    }
    for(unsigned j=0;j<count;j++){
        Recording *r=&takes[j];Job *job=job_by_id(q,r->job);
        if(r->linked!=1||!job)r->linked=0;
        else r->source=job->slot;
    }
    return 1;
}
static void apply_queue(unsigned a){
    ledgers[a]=staged_ledger;
    for(unsigned i=0;i<J_SLOTS;i++){
        if(staged_runs[i].status)runs[i]=staged_runs[i];
        else if(runs[i].app==a)runs[i].status=0;
    }
}
