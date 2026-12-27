/* Source history is per desktop session. A recalled entry only edits the
   current buffer. Archive recovery swaps the complete last imported project. */
typedef struct {
    char code[NX_MAX_SOURCE],log[MC_DATA];
    unsigned project,steps,status,truncated;
} NxRevision;
static NxRevision revisions[15];
static NxRevision *live_revision;
static void update_execution(int stopped){
    trace_output(stopped);
    tab_output(stopped);
    NxRevision *r=live_revision;
    if(!r)return;
    r->steps=nx.steps;r->truncated=nx.overflow;
    r->status=stopped?3:nx.err?2:nx.running?1:0;
    copy(r->log,nx.log);
    if(!nx.running||stopped)live_revision=0;
}
static unsigned revision_end,revision_count;
static void record_execution(const char *s){
    if(!s||!*s||length(s)>=NX_MAX_SOURCE){update_execution(0);return;}
    NxRevision *r=revisions+revision_end;
    copy(r->code,s);r->project=active_project;
    live_revision=r;update_execution(0);
    if(revision_count<LEN(revisions))revision_count++;
    revision_end=(revision_end+1)%LEN(revisions);
}
static void revision_command(const char *s){
    const char *a=prefix(s,"open");int open=!!a;
    if(!a)a=prefix(s,"result");
    if(a){
        int n=parse_num(&a);if(n<=0||(unsigned)n>revision_count||*a){print("Check history number\n");return;}
        NxRevision *r=revisions+(revision_end+LEN(revisions)-n)%LEN(revisions);
        if(open){
            if(nx.running){print("Stop execution before recalling a run\n");return;}
            checkpoint_editor();copy(nx.source,r->code);edited();screen_mode=1;screen_line=0;
        }else{print(r->log);if(r->truncated)print("[truncated]\n");}
        return;
    }
    if(str_eq(s,"clear")){
        live_revision=0;memset(revisions,0,sizeof revisions);revision_count=revision_end=0;
        print("Run history cleared\n");return;
    }
    for(unsigned i=1;i<=revision_count;i++){
        NxRevision *r=revisions+(revision_end+LEN(revisions)-i)%LEN(revisions);
        print_num(i);print("  P");print_num(r->project+1);print("  ");
        print(r->status==3?"stopped":r->status==2?"error":r->status==1?"paused":"complete");
        print("  ");print_num(r->steps);print(" steps  ");print_num(length(r->code));print(" bytes\n");
    }
    print("history open N / result N / clear\n");
}
static int dataset_read(const char *path){
    /* One numerical column or exported index,value CSV. Do not evaluate
       input as HexLang. Commit a chart only after checking every sample. */
    static double values[CHART];unsigned count=0;
    int len=mc_blob_read(path,(uint8_t*)archive_doc.buf,sizeof archive_doc.buf-1);
    if(len<=0)return 0;
    archive_doc.buf[len]=0;
    const char *s=jwhite(archive_doc.buf);
    if(starts(s,"index,value"))s+=11;
    else if(starts(s,"value"))s+=5;
    while(*(s=jwhite(s))){
        if(count>=CHART)return 0;
        const char *end=jskip(s,0);if(!end)return 0;
        const char *p=spaces(end);
        if(*p==','){
            uint64_t row;
            if(!jnum((Span){s,end},CHART,&row)||row!=count)return 0;
            s=spaces(p+1);end=jskip(s,0);
            if(!end)return 0;
            p=spaces(end);
        }
        if((*p&&*p!='\n')||!arc_float((Span){s,end},values+count))return 0;
        count++;s=p;
    }
    if(count<2||s!=archive_doc.buf+len)return 0;
    chart(values,count);chart_point=0;screen_mode=0;return 1;
}
static void dataset_command(const char *s){
    const char *a=prefix(s,"load");
    if(a){
        if(!dataset_read(a))print("Expected numeric CSV with 2..10000 samples\n");
        else{print("Samples ");print_num(nx.chart_n);putc('\n');}
        return;
    }
    if(!nx.chart_n){print("No chart\n");return;}
    if((a=prefix(s,"sample"))){
        int i=parse_num(&a);
        if(i<0||(unsigned)i>=nx.chart_n||*a){print("Check sample index\n");return;}
        char text[40];fmt(text,nx.chart[i]);print(text);putc('\n');chart_point=i+1;screen_mode=0;return;
    }
    if((a=prefix(s,"save"))){
        archive_doc.size=archive_doc.error=0;aws("index,value\n");
        for(unsigned j=0;j<nx.chart_n;j++){
            char buf[40];fmt(buf,nx.chart[j]);awn(j);awc(',');aws(buf);awc('\n');
        }
        plan_write(a);return;
    }
    unsigned n=nx.chart_n;double lo=nx.chart[0],hi=lo;
    for(unsigned i=1;i<n;i++){
        double v=nx.chart[i];if(v<lo)lo=v;if(v>hi)hi=v;
    }
    char buf[40];print_num(n);print(" samples  Min ");fmt(buf,lo);print(buf);print("  Max ");
    fmt(buf,hi);print(buf);print("  Mean ");fmt(buf,total(nx.chart,n)/n);print(buf);
    print("\ndataset load FILE / save FILE / sample I\nstyle line / bars / points\n");
}
static int recovery_command(const char *line){
    const char *s,*a;
    if((s=prefix(line,"dataset"))){dataset_command(s);return 1;}
    if((s=prefix(line,"history"))){revision_command(s);return 1;}
    if(!(s=prefix(line,"recovery")))return 0;
    if(str_eq(s,"revert")){
        if(nx.running){print("Stop the foreground VM\n");return 1;}
        if(!recovery_project){print("No import to undo\n");return 1;}
        if(recovery_project!=active_project+1){print("Switch to project ");print_num(recovery_project);putc('\n');return 1;}
        pending=prior_archive;chat_stage=prior_chat;copy(pending.steps,prior_steps);
        copy_project(&staged,snapshots+active_project);
        arc_swap();screen_line=0;print("Project recovered. No code started.\n");return 1;
    }
    if((a=prefix(s,"save"))){arc_write(a,0);return 1;}
    if((a=prefix(s,"load"))){
        if(!arc_read(a))print("Invalid archive, capacity exceeded or VM running\n");
        return 1;
    }
    print("recovery revert swaps last import\nrecovery save FILE excludes conversations\nrecovery load FILE restores a V12 archive\nhistory  last 15 programs and results\n");
    if(recovery_project){print("Recovery available for P");print_num(recovery_project);putc('\n');}
    return 1;
}
