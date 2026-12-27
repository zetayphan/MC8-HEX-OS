/* Transport both Lab X recordings and additional MC-8 archive metadata.
 * The live engine, archive, notes and captures are committed only after
 * validation has succeeded for all imported records. */
static void emit_branch_info(const struct spool *r,int embedded){
    emit_string(",\"steps\":");emit_number(r->steps);
    emit_string(",\"created\":\"");emit_text(r->created);
    /* Python metrics may include whitespace and 0.0. Keep that JSON as
     * text in a Lab project, whose digest uses JS numeric formatting. */
    emit_string("\",\"metrics\":");
    const char *m=r->metrics[0]?r->metrics:"{}";
    if(embedded)book_string(m);else emit_string(m);
}
static int read_branch_info(Span obj,struct spool *r){
    Span stamp=jfind(obj,"created"),m=jfind(obj,"metrics");
    if(stamp.p&&!jcopy(stamp,r->created,sizeof r->created))return 0;
    if(jfind(obj,"steps").p&&!jget(obj,"steps",500,&r->steps))return 0;
    if(m.p&&*m.p=='"'){
        if(!jcopy(m,r->metrics,sizeof r->metrics)||r->metrics[0]!='{')return 0;
        const char *end=jskip(r->metrics,0);
        if(!end||*end)return 0;
    }else if(m.p){
        if(*m.p!='{'||m.end-m.p>=(int)sizeof r->metrics)return 0;
        memcpy(r->metrics,m.p,m.end-m.p);r->metrics[m.end-m.p]=0;
    }
    return 1;
}
static const char *const operand_names[]={"input","left","right","up","down","output"};
static void emit_word(unsigned v){
    for(int i=20;i>=0;i-=4)emit_char("0123456789ABCDEF"[(v>>i)&15]);
}
#include "lattice_expression.inc"
#include "lattice_jobs.inc"
static void recording_id(const Recording *r){emit_string(r->id);}
static void emit_recording(const Recording *r,int summary){
    if(!summary){
        emit_string(",\"rec-");recording_id(r);emit_string("\":");
    }
    emit_string(summary==1?"{\"id\":\"":"{\"schema\":\"hex-v20.2-stage-playback\",\"id\":\"");recording_id(r);
    if(summary!=1){emit_string("\",\"created_at\":\"");emit_text(r->created);}
    emit_string("\",\"tick\":");emit_number(r->tick);
    emit_string(summary==1?",\"cells\":[":",\"selected_cells\":[");
    for(unsigned i=0;i<r->n;i++){if(i)emit_char(',');emit_number(r->slot[i][0].index);}
    emit_char(']');
    if(summary==1){emit_string(",\"created_at\":\"");emit_text(r->created);emit_char('"');}
    emit_string(",\"record_count\":");emit_number(17*r->n);
    if(summary==1){emit_char('}');return;}
    emit_string(",\"cells\":[");
    for(unsigned i=0;i<r->n;i++){
        if(i)emit_char(',');
        emit_string("{\"cell\":");emit_number(r->slot[i][0].index);emit_string(",\"records\":[");
        for(unsigned j=0;j<17;j++){
            const HexTrace *t=&r->slot[i][j];
            if(j)emit_char(',');
            emit_string("{\"stage\":");emit_number(j+1);
            emit_string(",\"name\":\"");emit_text(lab_stage_name[j]);
            emit_string("\",\"index\":");emit_number(t->index);
            emit_string(",\"expression\":\"");trace_expression(t,r->flags,0);emit_char('"');
            unsigned words[]={t->input,t->left,t->right,t->up,t->down,t->output};
            for(unsigned k=0;k<6;k++){
                emit_string(",\"");emit_string(operand_names[k]);emit_string("\":\"");
                emit_word(words[k]);emit_char('"');
            }
            emit_char('}');
        }
        emit_string("]}");
    }
    emit_string("],\"scope\":\"One on-device tick for the selected cells. Post-processing is excluded.\"");
    if(r->job[0]){
        emit_string(",\"experiment_id\":\"");emit_string(r->experiment);
        emit_string("\",\"job_id\":\"");emit_string(r->job);
        emit_string("\",\"linkage_schema\":\"hex-v23.2-verified-job-evidence\"");
    }
    emit_char('}');
}
static void emit_archive(unsigned a){
    Project *p=&apps[a];unsigned k=0;
    emit_acquisition(a);
    emit_queue(a);
    network_export(live_network(a,p->view.s.dimension));
    emit_string(",\"lab.mc8\":{\"version\":1,\"steps\":");emit_number(design[a].steps);
    emit_string(",\"reps\":");emit_number(design[a].reps);emit_string(",\"frames\":[");
    for(unsigned i=0;i<entries&&!doc.full;i++)if(archive[i].owner==a&&archive[i].kind!=L_CHECK){
        if(k++)emit_char(',');
        if(!read_record(i,&trial)){doc.full=1;return;}
        emit_string("{\"kind\":");emit_number(archive[i].kind);emit_string(",\"frame\":");
        emit_native_graph(&trial,archive[i].period,record_network(i,&trial));emit_char('}');
    }
    emit_string("]}");
    for(unsigned i=0;i<entries&&!doc.full;i++)if(archive[i].owner==a&&archive[i].kind==L_CHECK){
        const char *name=archive[i].name;
        for(;*name;name++)if(!((*name>='a'&&*name<='z')||(*name>='A'&&*name<='Z')||jdigit(*name)||*name=='-'||*name=='_')){
            print("Use checkpoint names A-Z 0-9 _ -\n");doc.full=1;return;
        }
        emit_string(",\"snapshot-");emit_text(archive[i].name);emit_string("\":");
        if(!read_record(i,&trial)){doc.full=1;return;}emit_frame(&trial,archive[i].period,1);
        if(!doc.full&&a!=LS_TERMINAL){
            doc.n--;network_export(record_network(i,&trial));
            emit_string(",\"mc8_branch\":{\"version\":1");emit_branch_info(&archive[i],1);emit_string("}}");
        }
    }
    if(p->baseline){emit_string(",\"engine-snapshot\":");emit_frame(&p->pinned,p->period,1);}
    emit_string(",\"recordings\":[");
    for(unsigned i=0;i<R_SLOTS;i++){
        Recording *r=recent(a,i);if(!r)break;
        if(i)emit_char(',');
        emit_recording(r,1);
    }
    emit_char(']');
    for(unsigned i=0;i<R_SLOTS;i++){
        Recording *r=recent(a,i);if(!r)break;
        emit_recording(r,0);
    }
}
static void project_export(unsigned a,const char *name,int format){
    Project *p=&apps[a];
    doc_reset();
    if(format==2||format==3||format==6){
        if(format==6)emit_native_graph(&p->view,p->period,live_network(a,p->view.s.dimension));
        else emit_frame(&p->view,p->period,format);
        doc_save(name);return;
    }
    emit_string("{\"format\":\"HexLabX\",\"version\":1,\"sha256\":\"");
    unsigned hash_pos=doc.n;
    for(unsigned i=0;i<64;i++)emit_char('0');
    emit_string("\",\"project\":");
    unsigned start=doc.n;
    emit_string("{\"name\":\"");emit_text(name);
    emit_string("\",\"engine\":\"hex-lattice-17\",\"data\":{\"live\":");emit_frame(&p->view,p->period,1);
    if(a!=LS_TERMINAL)book_emit(a);
    if(format==4||format==5)emit_archive(a);
    emit_string("}}");
    if(doc.full){print("Archive too large or unsupported\n");return;}
    char digest[65];lab_digest(digest,doc.buf+start,doc.n-start);
    memcpy(doc.buf+hash_pos,digest,64);
    if(format==5||format==7){
        int z=mc_deflate((uint8_t*)doc.buf+start,doc.n-start,jzip,sizeof jzip,MC_GZIP);
        if(z<1){print("Archive compression limit\n");return;}
        doc.n=hash_pos+64;
        emit_string("\",\"gzip\":\"");emit_b64(jzip,z);emit_char('"');
    }
    emit_char('}');doc_save(name);
}
typedef struct {
    struct spool spool[380];
    unsigned bytes,n,kinds[5],count,reps,steps,reset;
    Recording takes[R_SLOTS];
    char draft[1024];
} ImportSet;
static ImportSet unpacked;
static int stage_record(unsigned a,unsigned kind,const char *name,unsigned period){
    ImportSet *u=&unpacked;
    Network *graph=kind&&a!=LS_TERMINAL?&incoming_network:0;
    if(kind>L_FILM||u->n>=380)return 0;
    unsigned limit=kind==L_FILM?250:kind==L_CHECK?24:kind?48:1;
    if(++u->kinds[kind]>limit)return 0;
    struct spool *r=&u->spool[u->n];
    if(!encode_history(r,&trial,graph)||r->size>sizeof bank-u->bytes)return 0;
    unsigned size=r->size;
    if(name){
        unsigned n=0;
        while(name[n]){
            char c=name[n];
            if((!jdigit(c)&&!(c>='a'&&c<='z')&&!(c>='A'&&c<='Z')&&c!='_'&&c!='-')||n+1>=sizeof r->name)return 0;
            r->name[n++]=c;
        }
        if(!n)return 0;
        r->name[n]=0;
        for(unsigned i=0;i<u->n;i++)if(str_eq(u->spool[i].name,r->name))return 0;
    }
    r->kind=kind;r->start=u->bytes;r->size=size;r->period=period;
    memcpy(jzip+u->bytes,history_workspace.codec.packed,size);u->bytes+=size;u->n++;
    return 1;
}
static int decode_take(Span record,Recording *r){
    if(!jnum(jfind(record,"tick"),UINT64_MAX,&r->tick)||!read_lab_id(jfind(record,"id"),r->id))return 0;
    r->flags=1;
    Span stamp=jfind(record,"created_at");
    if(stamp.p&&*stamp.p=='"'){
        if(!jcopy(stamp,r->created,sizeof r->created))return 0;
        for(char *s=r->created;*s;s++)
            if(!jdigit(*s)&&*s!='+'&&*s!='-'&&*s!='.'&&*s!=':'&&*s!='T'&&*s!='Z'&&*s!=' ')return 0;
    }
    if(jfind(record,"job_id").p){
        if(!read_lab_id(jfind(record,"job_id"),r->job)||!read_lab_id(jfind(record,"experiment_id"),r->experiment))return 0;
        if(jmatch(jfind(record,"linkage_schema"),"hex-v23.2-verified-job-evidence"))r->linked=2;
    }
    const char *c=0;Span groups=jfind(record,"cells"),group;
    if(!groups.p||*groups.p!='[')return 0;
    while(jnext(groups,&c,0,&group)){
        unsigned id;
        if(r->n>=TRACE_MAX||!jget(group,"cell",MAX_CELLS-1,&id))return 0;
        for(unsigned k=0;k<r->n;k++)if(r->slot[k][0].index==id)return 0;
        const char *p=0;Span rows=jfind(group,"records"),row;
        unsigned n=0;
        if(!rows.p||*rows.p!='[')return 0;
        while(jnext(rows,&p,0,&row)){
            unsigned stage,index;
            if(n>=17||!jget(row,"stage",17,&stage)||stage!=n+1||!jget(row,"index",MAX_CELLS-1,&index)||index!=id)return 0;
            if(stage==4){
                char expression[160];
                if(jcopy(jfind(row,"expression"),expression,sizeof expression)&&expression[0]=='i'&&expression[1]=='n')r->flags=0;
            }
            unsigned v[6];char word[9];
            for(unsigned j=0;j<6;j++)
                if(!jcopy(jfind(row,operand_names[j]),word,sizeof word)||!word24(word,&v[j]))return 0;
            r->slot[r->n][n]=(HexTrace){n,id,v[0],v[1],v[2],v[3],v[4],v[5]};
            n++;
        }
        if(n!=17)return 0;
        r->n++;
    }
    return !!r->n;
}
static int stage_archive(unsigned a,Span data){
    ImportSet *u=&unpacked;
    memset(u,0,sizeof *u);
    Span meta=jfind(data,"lab.mc8"),takes=jfind(data,"recordings");
    if(a==LS_LAB&&!p_stage(data))return 0;
    if(a!=LS_TERMINAL&&!book_read(a,data,u->draft))return 0;
    unsigned period=40;
    if(meta.p){
        unsigned version;
        if(!jget(meta,"version",1,&version)||!version||!jget(meta,"steps",100,&u->steps)||!jget(meta,"reps",100,&u->reps))return 0;
        Span frames=jfind(meta,"frames"),entry;
        if(!frames.p||*frames.p!='[')return 0;
        const char *p=0;
        while(jnext(frames,&p,0,&entry)){
            unsigned kind;
            if(!jget(entry,"kind",L_FILM,&kind)||kind==L_CHECK||!kind||
               !decode_native(jfind(entry,"frame"),&period)||
               (a!=LS_TERMINAL&&!decode_bonds(jfind(jfind(entry,"frame"),"extras"),trial.s.dimension))||
               !stage_record(a,kind,0,period))return 0;
        }
        u->reset=1;
    }
    /* The original browser keeps a list of IDs and one indexed table per
     * recording, newest first. Retain only the most recent native capacity. */
    static char ids[R_SLOTS][37];static Span rows[R_SLOTS];memset(rows,0,sizeof rows);
    if(takes.p){
        if(*takes.p!='[')return 0;
        const char *q=0;Span summary;
        while(u->count<R_SLOTS&&jnext(takes,&q,0,&summary)){
            char *s=ids[u->count++];
            memcpy(s,"rec-",4);
            if(!jcopy(jfind(summary,"id"),s+4,33))return 0;
            if(!valid_id(s+4))return 0;
            for(unsigned i=0;i+1<u->count;i++)if(str_eq(ids[i],s))return 0;
        }
    }
    const char *cursor=0;Span key,val;
    while(jnext(data,&cursor,&key,&val)){
        if(jmatch(key,"engine-snapshot")){
            if(!decode_frame(val,0,1,&period)||!stage_record(a,0,0,period))return 0;
        }else if(key.end-key.p>10&&key.p[1]=='s'){
            const char *prefix="snapshot-";unsigned i=0;
            while(prefix[i]&&key.p[i+1]==prefix[i])i++;
            if(!prefix[i]){
                char id[52];
                if(!jcopy(key,id,sizeof id)||!decode_frame(val,0,1,&period)||(a!=LS_TERMINAL&&!network_import(val,trial.s.dimension))||
                   !stage_record(a,L_CHECK,id+i,period))return 0;
                Span info=jfind(val,"mc8_branch");
                if(info.p&&!read_branch_info(info,&u->spool[u->n-1]))return 0;
            }
        }else if(key.end-key.p==38&&key.p[1]=='r'){
            for(unsigned j=0;j<u->count;j++)if(jmatch(key,ids[j])){
                if(rows[j].p)return 0;
                rows[j]=val;
            }
        }
    }
    for(unsigned j=0;j<u->count;j++){
        if(!jmatch(jfind(rows[j],"id"),ids[j]+4)||!decode_take(rows[j],&u->takes[j]))return 0;
    }
    if(!stage_queue(a,data,u->takes,u->count))return 0;
    if(a!=1&&!stage_acquisition(data))return 0;
    u->reset|=u->n||takes.p||jfind(data,"queue-v22").p||jfind(data,"observations").p||jfind(data,"batch-index").p;
    if(!u->reset)return 1;
    unsigned reserve=u->bytes,count=u->n,protected=HISTORY_RESERVE;
    for(unsigned i=0;i<u->n;i++)if(u->spool[i].kind==L_CHECK)protected+=u->spool[i].size;
    for(unsigned i=0;i<entries;i++)if(archive[i].owner!=a&&archive[i].kind==L_CHECK)protected+=archive[i].size;
    for(unsigned i=0;i<entries;i++)if(archive[i].owner!=a){reserve+=archive[i].size;count++;}
    return protected<=sizeof bank&&reserve<=sizeof bank&&count<=L_LIMIT;
}
static void apply_archive(unsigned a){
    Project *p=&apps[a];ImportSet *u=&unpacked;
    if(a!=LS_TERMINAL){
        memcpy(notebook[a==LS_LAB],u->draft,sizeof u->draft);
        BOOK_AT(a==LS_LAB)=book_stage;
    }
    if(a==LS_LAB)p_apply();
    if(!u->reset){before(p);return;}
    for(unsigned i=entries;i>0;i--)if(archive[i-1].owner==a)forget(i-1);
    if(a!=1)acquisitions[a==LS_LAB]=acq_stage;
    p->running=p->history=p->baseline=p->trace_size=p->size=p->head=0;
    ctl[a].play=ctl[a].recording=0;
    design[a].steps=u->steps;design[a].reps=u->reps;
    apply_queue(a);
    for(unsigned i=0;i<u->n;i++){
        struct spool r=u->spool[i];
        memcpy(bank+used_bank,jzip+r.start,r.size);r.start=used_bank;r.owner=a;r.serial=++next_id;
        archive[entries]=r;used_bank+=r.size;entries++;
        if(!r.kind){
            read_record(entries-1,&p->pinned);p->baseline=1;
            forget(entries-1);
        }
    }
    for(unsigned j=0;j<R_SLOTS;j++)if(records[j].app==a)records[j].app=LS_COUNT;
    for(unsigned j=u->count;j>0;j--){
        Recording *r=&records[sequence%R_SLOTS];*r=u->takes[j-1];r->seq=++sequence;r->app=a;
    }
    if(u->count){
        p->trace_tick=u->takes[0].tick;p->trace_size=u->takes[0].n;
        memcpy(p->trace,u->takes[0].slot,sizeof p->trace);
    }
}
static int project_import(unsigned a,const char *name){
    if(!doc_read(name))return 0;
    const char *start=jwhite(doc.buf),*end=jskip(start,0);
    if(!end||*jwhite(end))return 0;
    Span root={start,end},format=jfind(root,"format");
    Project *p=&apps[a];unsigned interval;
    if(jmatch(format,"HexLabX")){
        unsigned version;
        char hash[65],expected[65];
        if(!jget(root,"version",1,&version)||version!=1||!jcopy(jfind(root,"sha256"),expected,sizeof expected))return 0;
        Span gzip=jfind(root,"gzip"),project=jfind(root,"project");
        if(gzip.p){
            if(project.p)return 0;
            int n=read_b64(gzip,jzip,sizeof jzip);
            if(n<=0)return 0;
            int z=mc_inflate(jzip,n,(uint8_t*)doc.buf,J_LIMIT,MC_GZIP);
            if(z<=0)return 0;
            doc.n=z;doc.buf[z]=0;
            const char *end=jskip(doc.buf,0);
            if(end!=doc.buf+z)return 0;
            project=(Span){doc.buf,end};
        }
        if(!project.p)return 0;
        lab_digest(hash,project.p,project.end-project.p);
        if(!str_eq(hash,expected)||!jmatch(jfind(project,"engine"),"hex-lattice-17"))return 0;
        Span data=jfind(project,"data");
        if(!stage_archive(a,data)||!decode_frame(jfind(data,"live"),0,1,&interval))return 0;
        if(a!=LS_TERMINAL&&!network_import(data,trial.s.dimension))return 0;
        apply_archive(a);
        commit_network(a);
    }else{
        int raw=jmatch(format,"MC8-Lattice-1");
        if(jfind(root,"native").p){
            if(!decode_native(root,&interval)||(a!=LS_TERMINAL&&!decode_bonds(jfind(root,"extras"),trial.s.dimension)))return 0;
        }else if((!raw&&!jmatch(format,"hex-studio-v4-state-1")&&!jmatch(format,"hex-studio-v3-state-1")&&
                  !jmatch(format,"hex-studio-v2-state-1"))||!decode_frame(root,raw,0,&interval))return 0;
        if(!jfind(root,"native").p&&a!=LS_TERMINAL){
            clear_graph(&incoming_network,trial.s.dimension);
            if(!raw&&!read_plot(root,&incoming_network,1))return 0;
        }
        before(p);commit_network(a);
    }
    p->view=trial;p->period=interval;status(p);return 1;
}
