static int p_tick(uint64_t);
static int p_handled(unsigned,int);
static int p_stage(Span);
static void p_apply(void);
static void p_project_emit(void);
static void p_command(char **,unsigned);
#include "lattice_measures.inc"
#include "lattice_research.inc"
#include "lattice_models.inc"
#include "lattice_network.inc"
#include "lattice_bundle.inc"
#include "lattice_inspect.inc"
#include "lattice_evidence.inc"
#include "lattice_journal.inc"
#include "lattice_pdf.inc"
static int palette_tick(uint64_t);
static int tools_update(uint64_t ticks) {
    int changed=acquisition_tick(ticks)|palette_tick(ticks)|p_tick(ticks);
    static uint64_t last;
    for(unsigned i=0;i<LS_COUNT;i++)changed|=history_update(i,ticks);
    if(ticks-last>=10){
        last=ticks;
        for(unsigned i=0;i<J_SLOTS;i++)if(runs[i].status==J_RUN){work_job(i);changed=1;}
    }
    return changed;
}
static int ls_args(unsigned a,const char *line) {
    Args args;if(!split(&args,line))return 0;
    return execute(a,args.word,args.n);
}
static const char *const catalog[40][2]={
    {"Projects","projects"},{"Performance","benchmark"},
    {"Lattice explorer","3d"},{"Terminal","compute 0x12 + 4"},{"Stage lab","trace 0"},
    {"Multi-cell trace","trace 0 1 2"},{"Controlled trace","controlled"},{"State verification","verify"},
    {"Stage reference","reference"},{"Neighbor rules","neighbors"},{"Live metrics","stats"},
    {"Designer","design 5 2"},{"Parallel runs","parallel"},{"Parameters","sweep"},{"Run experiment","queue"},
    {"Batch planner","design"},{"Replication","replicate 3"},{"Automated trial","trial 3"},
    {"Job queue","jobs"},{"Observations","observe"},{"Differential","differential"},
    {"Temporal view","graph"},{"Statistics","analysis"},{"Recordings","recordings"},
    {"Evidence","evidence"},{"Discovery","discover"},{"Verification suite","verifyframe"},
    {"Model checks","models"},{"State audit","audit 5"},{"Repeatability","replicate 5"},
    {"Isolated model","isolated 1"},{"Algebraic replay","algebra 8"},{"Symbolic fallback","symbolic 4"},
    {"Notebook","book"},{"Research report","reports"},{"Strategy ranking","rank"},
    {"Predicate tests","predicates"},{"Follow-up trial","followup"},{"Hypotheses","hypotheses"},{"Batch report","batches"}
};
static void list_tools(unsigned page){
    num("Tools ",page);print("/5   tool NUMBER\n");
    for(unsigned i=(page-1)*8;i<page*8;i++){
        num("",i+1);putc(' ');print(catalog[i][0]);print(" / ");print(catalog[i][1]);nl();
    }
    print("tools 1..5  projects  history\npaintbox   playback   help linked\n");
}
static int studio_command(unsigned,char **,unsigned);
static int extras(unsigned a,Project *p,char **v,unsigned n) {
    unsigned x=0,y=0;
    const char *op=v[0];
#define LOP(cmd) str_eq(op,cmd)
    if(n==2&&(LOP("bundle")||LOP("packz")||LOP("backup")||LOP("studioframe")||LOP("gzip"))){
        project_export(a,v[1],LOP("bundle")?4:LOP("studioframe")?6:LOP("gzip")?7:5);return 1;
    }
    if(LOP("book")&&a!=LS_TERMINAL){book_line(a,"","");return 1;}
    if(LOP("projects")){
        if(a!=1)print("verifyframe [FILE]\nbranches  /  book  /  reports\njournal FILE.zip   recover FILE.zip\ncheckjournal FILE.zip\n");
        print("bundle FILE   packz FILE\nstudioframe FILE   gzip FILE\n");
        print("pack NAME.hexlab / unpack NAME\nstudiojson NAME / cellsjson NAME\ncheckpoint save|load|drop NAME\nrecord start|stop / play / frame 1\nhistory stats   compressed bytes\n");
        checkpoint_list(a);return 1;
    }
    if(n==2&&(LOP("pack")||LOP("studiojson")||LOP("cellsjson"))){
        project_export(a,v[1],LOP("pack")?1:LOP("studiojson")?2:3);return 1;
    }
    if(n==3&&LOP("project")&&str_eq(v[1],"export")){project_export(a,v[2],1);return 1;}
    if((n==2&&LOP("unpack"))||(n==3&&LOP("project")&&str_eq(v[1],"import"))){
        if(!project_import(a,v[n-1]))print("Invalid or unsupported project\n");
        return 1;
    }
    if(LOP("tools")){
        if(n==1)x=1;
        else if(n!=2||!parse(v[1],10,5,&x)||!x){print("tools 1..5\n");return 1;}
        list_tools(x);return 1;
    }
    if(LOP("tool")&&n==2&&parse(v[1],10,40,&x)&&x){
        print(catalog[x-1][0]);nl();
        if(!ls_args(a,catalog[x-1][1]))print("Tool unavailable\n");
        return 1;
    }
    if(a==LS_TERMINAL)return 0;
    if(a==LS_LAB&&(LOP("protocol")||LOP("pipeline"))){p_command(v,n);return 1;}
    if(a==LS_STUDIO&&studio12_command(p,v,n))return 1;
    if(LOP("verifyframe")&&n<=2){inspect_run(a,n==2?v[1]:0);return 1;}
    if(LOP("help")&&n==2&&str_eq(v[1],"linked")){
        print("paintbox [HEX]  playback 1 [2]\nsearchtakes cell 7\nstagereport 1 2 report.md\nevidence FILE  discover FILE\nwatch 0 1 7   tracewatch\nscore   recommend   cycle auto 3 2\njoblog   review 1   rerun 1\nnetwork auto 76 1200\nnetwork step   network list\npair bond 0 1 50   pair break 0 1\n");
        return 1;
    }
    if(network_command(a,v,n)||evidence_cmd(a,v,n)||journal_command(a,v,n)||studio_command(a,v,n))return 1;
    if(n==2&&LOP("pdf")){pdf_report(a,v[1]);return 1;}
    if((n==3||n==4)&&LOP("takes")&&parse(v[1],10,R_SLOTS,&x)&&x&&parse(v[2],10,R_SLOTS,&y)&&y){
        trace_comparison(a,x,y,n==4?v[3]:0);return 1;
    }
    if(LOP("recordings")){
        unsigned count=0;
        if(n==2&&parse(v[1],10,R_SLOTS,&x)&&x)x--;else x=0;
        for(unsigned i=x;i<R_SLOTS&&count<16;i++){
            Recording *r=recent(a,i);if(!r)break;
            num("Take ",i+1);num("  Tick ",r->tick);num("  Cells ",r->n);
            if(r->linked)print("  Job trace");
            nl();count++;
        }
        if(!count)print("Use trace 0 to record\n");
        else print("playback 1 [2]   searchtakes id ID\n");
        return 1;
    }
    if(LOP("take")&&n==2&&parse(v[1],10,R_SLOTS,&x)&&x){
        Recording *r=recent(a,x-1);
        if(!r)print("Recording unavailable\n");
        else {
            p->trace_size=r->n;p->trace_tick=r->tick;
            memcpy(p->trace,r->slot,r->n*sizeof p->trace[0]);show_trace(p,0);
        }
        return 1;
    }
    if(LOP("controlled")){
        trial=p->view;
        unsigned cells[TRACE_MAX],nwatch=watched(a,cells,&trial);
        hex_multi_config(cells,nwatch);cycle(&trial);hex_multi_config(0,0);
        p->trace_size=nwatch;p->trace_tick=trial.s.tick;
        memcpy(p->trace,multi_records,nwatch*sizeof p->trace[0]);
        collect_trace(p);show_trace(p,0);print("Live frame unchanged\n");return 1;
    }
    if(LOP("analytics")||LOP("analysis")){statistics(&p->view.s);return 1;}
    if(LOP("models")){rank_surrogate();stats(&p->view.s);return 1;}
    if(LOP("reference")||LOP("neighbors")){
        for(unsigned i=0;i<17;i++)if(coupled(i)||LOP("reference")){
            num("",i+1);print(coupled(i)?" neighbor  ":" isolated  ");print(stages[i]);nl();
        }
        print("Original neighbors required\nfor conditional recovery.\n");return 1;
    }
    if(n==2&&(LOP("isolated")||LOP("algebra")||LOP("symbolic"))&&parse(v[1],10,17,&x)&&x){
        tiny_model(x-1,p->view.s.flags,LOP("symbolic")?2:LOP("algebra"));return 1;
    }
    if(LOP("benchmark")||LOP("audit")||LOP("replicate")||LOP("trial")){
        x=3;
        if(n>1&&(n!=2||!parse(v[1],10,64,&x)||!x)){print("Choose 1..64 steps\n");return 1;}
        observations(a,x,LOP("replicate"));return 1;
    }
    if(LOP("jobs")||LOP("summary")){job_list();return 1;}
    if((LOP("cancel")||LOP("retry")||LOP("adopt"))&&n==2&&parse(v[1],10,J_SLOTS,&x)&&x){
        Experiment *e=&runs[x-1];
        if(!e->status||e->app!=a)print("Choose a job from this app\n");
        else if(LOP("cancel")&&e->status==J_RUN){e->status=J_HALTED;sync_job(e);print("Job stopped\n");}
        else if(LOP("retry")&&e->status!=J_RUN){start_job(e,e->steps,e->reps);register_job(e);print("Job restarted\n");}
        else if(LOP("adopt")&&e->status==J_DONE){before(p);p->view=e->current;status(p);}
        else print("Check job status\n");
        return 1;
    }
    if(LOP("differential")){
        if(n==3&&parse(v[1],10,J_SLOTS,&x)&&x&&parse(v[2],10,J_SLOTS,&y)&&y&&
           runs[x-1].status&&runs[y-1].status)compare(&runs[x-1].current.s,&runs[y-1].current.s);
        else {
            trial=p->view;cycle(&trial);
            print("Before vs next tick\n");compare(&p->view.s,&trial.s);
        }
        return 1;
    }
    if(LOP("predicates")||LOP("discover")||LOP("evidence")||LOP("hypotheses")){
        predicates(a,LOP("evidence")||LOP("discover"));return 1;
    }
    if(LOP("rank")){score_evidence(a,0,0);strategies(a,1);return 1;}
    if(LOP("design")||LOP("queue")||LOP("parallel")||LOP("followup")){
        x=design[a].steps?design[a].steps:5;y=design[a].reps?design[a].reps:2;
        if(n>3||(n>1&&(!parse(v[1],10,100,&x)||!x))||(n>2&&(!parse(v[2],10,100,&y)||!y))){
            print("Use steps and repeats 1..100\n");return 1;
        }
        if(LOP("design")){
            design[a].steps=x;design[a].reps=y;
            num("Steps ",x);num("  Repeats ",y);num("\nTotal ticks ",x*y);
            print("\nqueue or parallel to run\n");
        }else {
            unsigned adaptive=LOP("followup")?strategies(a,0):0;
            unsigned old=id_counter;
            if(!LOP("followup")||adaptive)submit(a,LOP("parallel")?3:1,x,y,adaptive);
            if(LOP("followup")&&old!=id_counter&&evaluate_evidence(a)){unsigned order[4];attach_cycle(a,rank_evidence(order,1));}
        }
        return 1;
    }
    if(LOP("note")||LOP("notes")){
        char *s=notebook[a==LS_LAB];
        if(n>1&&str_eq(v[1],"clear"))s[0]=0;
        else if(n>1){
            unsigned i=0;while(s[i])i++;
            if(i>891){print("Notebook full. Export first\n");return 1;}
            if(i){s[i++]=' ';s[i++]='/';s[i++]=' ';}
            for(unsigned j=1;j<n;j++){
                if(j>1)s[i++]=' ';
                const char *t=v[j];while(*t)s[i++]=*t++;
            }
            s[i]=0;
        }
        if(s[0]){print(s);nl();}
        else print("note TEXT   notes clear\n");
        return 1;
    }
    if(LOP("reports")||LOP("markdown")){
        if(n==2)markdown(a,v[1]);
        else print("markdown result.md\npdf result.pdf\nstagereport 1 [2] evidence.md\ntakes 1 2 compare.md\nreport log.csv\n");
        return 1;
    }
#undef LOP
    return 0;
}
#include "lattice_studio.inc"

#include "lattice_pipeline12.inc"
