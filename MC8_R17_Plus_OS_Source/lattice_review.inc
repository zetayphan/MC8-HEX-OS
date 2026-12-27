/* The V20.3 report compares the cells of A, including cells absent in B.
 * The older 'takes' comparison intentionally lists only the intersection. */
static void describe_take(const Recording *r,char label,const char digest[65]){
    emit_string("- Run ");emit_char(label);emit_string(": `");emit_string(r->id);emit_string("`\n");
    emit_string("- SHA-256 ");emit_char(label);emit_string(": `");emit_string(digest);emit_string("`\n");
    emit_string("- Tick ");emit_char(label);emit_string(": ");emit_number(r->tick);emit_char('\n');
    emit_string("- Captured ");emit_char(label);emit_string(": ");emit_string(*r->created?r->created:"unknown");emit_char('\n');
}
static void stage_report(unsigned a,unsigned i,unsigned j,const char *file){
    Recording *x=recent(a,i-1),*y=j?recent(a,j-1):0;
    if(!x||(j&&(!y||x==y))){print("Choose one or two distinct takes\n");return;}
    char left[65],right[65];
    recording_digest(x,left);if(y)recording_digest(y,right);
    doc_reset();emit_string("# Hex Lab X — Evidence Report\n\n## Evidence\n\n");
    describe_take(x,'A',left);if(y)describe_take(y,'B',right);
    emit_string("\n## Recorded transformation summary\n\n");
    unsigned matches=0;
    for(unsigned n=0;n<x->n;n++){
        const HexTrace *t=x->slot[n],*other=matched_cell(y,t->index);
        unsigned changed=0,gaps=0;
        for(unsigned k=0;k<17;k++){
            changed+=t[k].input!=t[k].output;
            gaps+=k&&t[k-1].output!=t[k].input;
            matches+=other&&t[k].output==other[k].output;
        }
        emit_string("### Cell ");emit_number(t->index);emit_string("\n- Stages recorded: 17\n- Stages with changed value: ");
        emit_number(changed);emit_string("\n- Adjacent stage discontinuities: ");emit_number(gaps);
        emit_string("\n\n| Stage | Input | Output | Modular delta | XOR | Expression |\n|---:|---|---|---|---|---|\n");
        for(unsigned k=0;k<17;k++){
            unsigned in=t[k].input,out=t[k].output;
            emit_string("| ");emit_number(k+1);emit_string(" | `");emit_word(in);emit_string("` | `");
            emit_word(out);emit_string("` | `");emit_word((out-in)&MASK);emit_string("` | `");emit_word(in^out);
            emit_string("` | ");trace_expression(t+k,x->flags,1);emit_string(" |\n");
        }
        emit_char('\n');
    }
    if(y){
        emit_string("## Recorded stage comparison\n\n- Matching outputs: ");emit_number(matches);
        emit_char('/');emit_number(17*x->n);
        emit_string("\n\n| Cell | Stage | A output | B output | Match |\n|---:|---:|---|---|---|\n");
        for(unsigned n=0;n<x->n;n++){
            const HexTrace *t=x->slot[n],*other=matched_cell(y,t->index);
            for(unsigned k=0;k<17;k++){
                emit_string("| ");emit_number(t->index);emit_string(" | ");emit_number(k+1);
                emit_string(" | `");emit_word(t[k].output);emit_string("` | `");
                if(other)emit_word(other[k].output);else emit_string("missing");
                emit_string(other&&t[k].output==other[k].output?"` | Yes |\n":"` | No |\n");
            }
        }
        emit_char('\n');
    }
    emit_string("## Interpretation and limitations\n\n"
        "- The saved stages cover selected cells and exclude post-processing.\n"
        "- Modular differences and XOR values describe individual stage transitions.\n"
        "- Selected cells alone cannot establish RGB conservation, reversibility or complete-state recurrence.\n"
        "- Each SHA-256 identifies the recording JSON at report generation.\n"
        "- Generating this report leaves the engine unchanged.\n");
    if(doc_save(file)&&y){num("Matches ",matches);num("/",17*x->n);nl();}
}
static void source_ids(void){
    emit_string(",\"discovery_run\":");
    if(evidence_size){emit_char('"');emit_string(evidence_order[0]->id);emit_char('"');}
    else emit_string("null");
    emit_string(",\"validation_runs\":[");
    for(unsigned j=1;j<evidence_size;j++){
        if(j>1)emit_char(',');
        emit_char('"');emit_string(evidence_order[j]->id);emit_char('"');
    }
    emit_char(']');
}
static void intelligence_summary(const Ledger *q){
    unsigned done=0,failed=0;
    for(unsigned i=0;i<q->count;i++){
        done+=q->job[i].status==J_DONE;failed+=q->job[i].status==J_FAIL;
    }
    emit_string("],\"hypotheses\":[{\"name\":\"All recorded selected-cell stage outputs equal their inputs\"");
    source_ids();
    const char *status="INSUFFICIENT_EVIDENCE";
    Evaluation *e=&evaluations[0];
    if(evidence_size){
        emit_string(",\"generated\":");
        if(e->passed!=e->seen){emit_string("false");status="NOT_PROPOSED_DISCOVERY_COUNTEREXAMPLE";}
        else{
            emit_string("true");
            if(e->held){
                emit_string(",\"tested_records\":");emit_number(e->held);
                emit_string(",\"counterexamples\":");emit_number(e->failures);
                status=e->status;
            }
        }
    }
    emit_string(",\"status\":\"");emit_string(status);
    emit_string("\"}],\"warnings\":[],\"jobs\":{\"total\":");emit_number(q->count);
    emit_string(",\"completed\":");emit_number(done);emit_string(",\"failed\":");emit_number(failed);
    emit_string("},\"limitations\":[\"Equality concerns selected stage values only.\","
        "\"Recordings may share initial conditions.\",\"Unmatched jobs remain unlinked.\"]}");
}
static const char *const predicate_description[]={
    "Stage output equals stage input","Stage output is zero","Low 8 bits preserved","Least-significant bit preserved"
};
static void evidence_stamp(void){
    char when[28];lab_iso(when,lab_ms());
    if(*when){emit_string(",\"generated_at\":");book_string(when);}
}
static void discovery_report(unsigned a,const char *file){
    evaluate_evidence(a);
    doc_reset();emit_string("{\"version\":\"24.0\"");evidence_stamp();
    emit_string(",\"warnings\":[],\"hypotheses\":[");
    for(unsigned i=0;i<4;i++){
        Evaluation *e=&evaluations[i];
        if(i)emit_char(',');
        emit_string("{\"key\":\"");emit_string(test_names[i]);
        emit_string("\",\"description\":\"");emit_string(predicate_description[i]);emit_char('"');
        source_ids();
        emit_string(",\"discovery_records\":");emit_number(evidence_size?e->seen:0);
        emit_string(",\"validation_records\":");emit_number(evidence_size&&e->seen==e->passed?e->held:0);
        emit_string(",\"counterexamples\":");emit_number(evidence_size?e->failures:0);
        emit_string(",\"status\":\"");emit_string(evidence_size?e->status:"INSUFFICIENT_DISCOVERY");emit_string("\"}");
    }
    emit_string("],\"runs\":[");
    for(unsigned i=0;i<evidence_size;i++){
        Recording *r=evidence_order[i];unsigned start=doc.n;
        emit_recording(r,2);
        if(doc.full){print("Recording limit\n");return;}
        char hash[65];lab_digest(hash,doc.buf+start,doc.n-start);doc.n=start;
        if(i)emit_char(',');
        emit_string("{\"id\":\"");emit_string(r->id);emit_string("\",\"sha256\":\"");emit_string(hash);
        emit_string("\",\"record_count\":");emit_number(r->n*17);emit_char('}');
    }
    emit_string("],\"recurrence\":[");
    for(unsigned i=0;i<evidence_size;i++){
        /* The capture and decoder enforce a distinct cell per slot and
         * precisely one instance of every stage, so no signatures repeat. */
        if(i)emit_char(',');
        emit_string("{\"run\":\"");emit_string(evidence_order[i]->id);
        emit_string("\",\"repeated_record_signatures\":0,\"scope\":\"Selected cell/stage signatures only\"}");
    }
    emit_string("],\"limitations\":[\"Only selected stages are evaluated.\","
        "\"Held-out recordings may be correlated.\",\"Candidate patterns do not establish full-state behavior.\"]}");
    doc_save(file);
}
static int contains_id(const char *s,const char *sub){
    while(*s){
        unsigned k=0;while(sub[k]&&s[k]==sub[k])k++;
        if(!sub[k])return 1;
        s++;
    }
    return 0;
}
static void search_recordings(unsigned a,char **v,unsigned n){
    int cell=n>=2&&str_eq(v[1],"cell"),tick=n>=2&&str_eq(v[1],"tick");
    unsigned key=0,first=1,shown=0,found=0;
    uint64_t target=0;
    if(tick&&n>=3){
        const char *p=v[2];while(*p)p++;
        tick=jnum((Span){v[2],p},UINT64_MAX,&target);
    }
    if((n!=3&&n!=4)||(n==4&&(!parse(v[3],10,R_SLOTS,&first)||!first))||
       (cell&&!parse(v[2],10,MAX_CELLS-1,&key))||(!tick&&!cell&&!str_eq(v[1],"id"))){
        print("searchtakes cell|tick|id VALUE [start]\n");return;
    }
    for(unsigned i=0;i<R_SLOTS;i++){
        Recording *r=recent(a,i);if(!r)break;
        if(cell?!matched_cell(r,key):tick?r->tick!=target:!contains_id(r->id,v[2]))continue;
        found++;if(found<first||shown==8)continue;
        num("Take ",i+1);num("  Tick ",r->tick);nl();print(r->id);nl();shown++;
    }
    num("Matches ",found);nl();
}
/* Preserve the compact R8 tables and offer the original V24.4/V25
 * response shape for an external evidence consumer. */
static void ranked_row(unsigned k,int priorities){
    static const char *const reasons[]={
        "Choose a discovery recording with valid stage values.",
        "Try to reproduce the agreement with new recordings.",
        "Another recording is needed for validation.",
        "The discovery recording failed this test. Try it under different conditions.",
        "Check the observed counterexamples in an independent follow-up."
    };
    const Evaluation *e=&evaluations[k];
    emit_string("{\"hypothesis\":\"");emit_string(test_names[k]);emit_char('"');
    if(priorities){
        emit_string(",\"description\":\"");emit_string(predicate_description[k]);
        emit_string("\",\"discovery_status\":\"");emit_string(e->status);
        emit_string("\",\"validation_records\":");emit_number(e->seen==e->passed?e->held:0);
        emit_string(",\"counterexamples\":");emit_number(e->failures);
        emit_string(",\"priority\":");emit_number(e->priority);
        emit_string(",\"reason\":\"");emit_string(reasons[e->priority]);emit_string("\"}");
    }else{
        emit_string(",\"score\":");output_score(e->score,1);
        emit_string(",\"observed_pass_fraction\":");output_score(e->mean,1);
        emit_string(",\"between_run_spread\":");output_score(e->spread,1);
        emit_string(",\"run_count\":");emit_number(evidence_size);
        emit_string(",\"suggested_cells\":[0,1,2],\"steps\":3,\"repetitions\":2,"
            "\"reason\":\"Priority increases with disagreement between recordings and mixed outcomes.\"}");
    }
}
static void ranked_report(unsigned a,int priorities,const char *file){
    doc_reset();
    if(!evaluate_evidence(a)){
        emit_string("{\"status\":\"NO_EVIDENCE\",\"message\":\"Save a trace first.\",");
        emit_string(priorities?"\"recommendation\":null,\"rankings\":[]}":"\"strategies\":[],\"runs\":0}");
        doc_save(file);return;
    }
    unsigned order[4],top=rank_evidence(order,priorities);
    emit_string(priorities?"{\"status\":\"RECOMMENDATION_AVAILABLE\",\"recommendation\":":
        "{\"status\":\"STRATEGIES_AVAILABLE\",\"recommended\":");
    ranked_row(top,priorities);
    emit_string(priorities?",\"rankings\":[":",\"strategies\":[");
    for(unsigned i=0;i<4;i++){
        if(i)emit_char(',');
        ranked_row(order[i],priorities);
    }
    if(priorities){
        emit_string("],\"evidence_runs\":");emit_number(evidence_size);
        emit_string(",\"message\":\"Priorities suggest which test to run next.\"}");
    }else{
        emit_string("],\"runs\":");emit_number(evidence_size);
        emit_string(",\"evidence\":[");
        for(unsigned i=0;i<evidence_size;i++){
            Recording *r=evidence_order[i];unsigned start=doc.n;
            emit_recording(r,2);
            if(doc.full){print("Recording limit\n");return;}
            char hash[65];lab_digest(hash,doc.buf+start,doc.n-start);doc.n=start;
            if(i)emit_char(',');
            emit_string("{\"id\":\"");emit_string(r->id);emit_string("\",\"sha256\":\"");emit_string(hash);emit_string("\"}");
        }
        emit_string("],\"limitations\":[\"Scores measure observed variation.\","
            "\"Repeated runs can share a starting state.\"]}");
    }
    doc_save(file);
}
