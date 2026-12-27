/* Browser V6 history is an ordered list of boundaries plus an event cursor.
   Archived redo records are a stack, so read and write them in reverse order.
   The original compares JSON.stringify(capture()) with the current frame.
   Field order here is consequently part of the file format. */
typedef struct {unsigned serial,n;TpSample samples[500];char label[128];} TxBoundary;
static TxBoundary tx_log[96],tx_pending[65],tx_current;
static TxBoundary *tx_saved(int id){
    if(id<0)return 0;
    for(unsigned j=0;j<96;j++)if(tx_log[j].serial&&tx_log[j].serial==archive[id].serial)return tx_log+j;
    return 0;
}
static void tx_live(void){
    tx_current.n=tp_stream.taken<500?tp_stream.taken:500;
    for(unsigned i=0;i<tx_current.n;i++)
        tx_current.samples[i]=tp_stream.samples[(tp_stream.write+10000-tx_current.n+i)%10000];
}
static void tx_resume(TxBoundary *b){
    tp_stream.active=tp_stream.advance=0;
    tp_stream.write=tp_stream.taken=b->n;
    memcpy(tp_stream.samples,b->samples,b->n*sizeof(TpSample));
}
static int tx_snapshot(Frame *f,unsigned period,TxBoundary *b){
    HexState *s=&f->s;
    if(period<5||period>500||s->tick>9007199254740991ULL||s->checksum!=fold(s))return 0;
    emit_string("{\"format\":\"hex-studio-v4-state-1\",\"cells\":");emit_array(s->cells,s->count);
    emit_string(",\"stages\":");emit_array(s->stages,17);
    emit_string(",\"stage_changes\":");emit_array(s->stage_changes,17);
    emit_string(",\"tick\":");emit_number(s->tick);
    emit_string(",\"checksum\":");emit_number(s->checksum);
    emit_string(",\"flags\":");emit_number(s->flags);
    emit_string(",\"interval\":");emit_number(period/100);
    if(period%100){emit_char('.');emit_number(period%100/10);if(period%10)emit_number(period%10);}
    emit_string(",\"history\":[");
    if(b)for(unsigned i=0;i<b->n;i++){
        TpSample *m=b->samples+i;
        if(m->tick>9007199254740991ULL)return 0;
        if(i)emit_char(',');
        emit_string("{\"tick\":");emit_number(m->tick);
        emit_string(",\"value\":");emit_number(m->checksum);
        emit_string(",\"mean\":");emit_number(m->mean/100);emit_char('}');
    }
    emit_string("],\"persistent_network\":{\"autonomous\":{\"enabled\":false,\"similarity\":0.76,\"scan_budget\":1200},\"enabled\":false,\"bonds\":[]}");
    emit_string(",\"bonding\":{\"enabled\":false,\"strength\":0,\"threshold\":0},\"separation\":{\"rate\":");
    emit_number(f->param[0]);emit_string(",\"amplitude\":");emit_number(f->param[1]);
    emit_string("},\"unified_dynamics\":{\"bond_rate\":");emit_number(f->param[2]);
    emit_string(",\"flow_rate\":");emit_number(f->param[3]);emit_string("}}");
    return !doc.full;
}
static int tx_journal_write(Project *p,const char *name){
    unsigned cursor=count_kind(1,L_UNDO),events=cursor+count_kind(1,L_REDO);
    if(events>64){print("Browser limit 64 events\n");return 0;}
    doc_reset();emit_string("{\"cursor\":");emit_number(cursor);emit_string(",\"frames\":[");
    tx_live();
    for(unsigned i=0;i<=events;i++){
        if(i)emit_char(',');
        if(i==cursor){
            if(!tx_snapshot(&p->view,p->period,&tx_current))return 0;
        }else{
            int id=i<cursor?search_record(1,L_UNDO,0,0,i):search_record(1,L_REDO,1,0,i-cursor-1);
            if(!read_record(id,&trial)||!tx_snapshot(&trial,archive[id].period,tx_saved(id)))return 0;
        }
    }
    emit_string("],\"names\":[");
    for(unsigned i=0;i<events;i++){
        int id=i<cursor?search_record(1,L_UNDO,0,0,i):search_record(1,L_REDO,1,0,i-cursor);
        TxBoundary *b=tx_saved(id);
        if(i)emit_char(',');
        tp_quote(b?b->label:"MC-8 edit");
    }
    emit_string("]}");
    if(name)return doc_save(name);
    print("Journal verified. Events ");print_num(events);num("  cursor ",cursor);nl();return 1;
}
static int tx_boundary(Span snap,unsigned *period,TxBoundary *b){
    if(!jmatch(jfind(snap,"format"),"hex-studio-v4-state-1")||!decode_frame(snap,0,0,period)||
       trial.s.tick>9007199254740991ULL)return 0;
    Span h=jfind(snap,"history"),row;
    if(!h.p||*h.p!='[')return 0;
    const char *it=0;b->n=0;
    while(jnext(h,&it,0,&row)){
        if(b->n==500)return 0;
        TpSample *m=b->samples+b->n++;
        if(!jnum(jfind(row,"tick"),9007199254740991ULL,&m->tick)||
           !jget(row,"value",MASK,&m->checksum)||!jget(row,"mean",MASK,&m->mean))return 0;
        m->mean*=100;
    }
    return 1;
}
static int tx_journal_read(Project *p,const char *file){
    if(!doc_read(file))return 0;
    const char *start=jwhite(doc.buf),*end=jskip(start,0),*it=0;
    if(!end||*jwhite(end))return 0;
    Span root={start,end},frames=jfind(root,"frames"),names=jfind(root,"names"),snap;
    static Span ordered[65];unsigned cursor,n=0,events=0,period;
    if(!jget(root,"cursor",64,&cursor)||!frames.p||*frames.p!='['||!names.p||*names.p!='[')return 0;
    while(jnext(frames,&it,0,&snap)){if(n==65)return 0;ordered[n++]=snap;}
    it=0;
    while(jnext(names,&it,0,&snap)){
        if(events==64)return 0;
        unsigned i=events<cursor?events:events+1;
        if(!jcopy(snap,tx_pending[i].label,sizeof tx_pending[i].label))return 0;
        events++;
    }
    if(cursor>events||(n?n!=events+1:events!=0))return 0;
    ImportSet *u=&unpacked;u->bytes=u->n=0;memset(u->kinds,0,sizeof u->kinds);
    for(unsigned i=0;i<events;i++){
        unsigned at=i<cursor?i:events-(i-cursor);
        if(!tx_boundary(ordered[at],&period,tx_pending+at))return 0;
        /* The browser has a 64-event budget shared by both directions.
           Native project archives usually reserve 48 on each side. */
        struct spool *r=&u->spool[u->n++];
        *r=(struct spool){.start=u->bytes,.period=period,.kind=i<cursor?L_UNDO:L_REDO};
        if(!encode_history(r,&trial,0)||r->size>sizeof bank-u->bytes)return 0;
        memcpy(jzip+u->bytes,history_workspace.codec.packed,r->size);u->bytes+=r->size;
    }
    if(n&&!tx_boundary(ordered[cursor],&period,tx_pending+cursor))return 0;
    unsigned total=u->bytes,count=u->n;
    for(unsigned i=0;i<entries;i++){
        struct spool *r=archive+i;
        if(r->owner==1&&(r->kind==L_UNDO||r->kind==L_REDO))continue;
        total+=r->size;count++;
    }
    if(total>sizeof bank||count>L_LIMIT)return 0;
    /* Commit only after all checks, including snapshots beyond the cursor. */
    forget_kind(1,L_UNDO);forget_kind(1,L_REDO);
    memset(tx_log,0,sizeof tx_log);
    for(unsigned i=0;i<events;i++){
        struct spool r=u->spool[i];
        memcpy(bank+used_bank,jzip+r.start,r.size);
        r.start=used_bank;r.serial=++next_id;r.owner=1;r.name[0]=r.metrics[0]=r.created[0]=0;r.steps=0;
        archive[entries++]=r;used_bank+=r.size;
        tx_log[i]=tx_pending[i<cursor?i:events-(i-cursor)];tx_log[i].serial=r.serial;
    }
    if(n){
        interrupt_batch(1);ctl[1].play=ctl[1].recording=0;
        p->running=p->history=p->trace_size=p->size=p->head=0;
        p->view=trial;p->period=period;tx_resume(tx_pending+cursor);
    }
    num("Journal loaded. Events ",events);num("  cursor ",cursor);nl();return 1;
}
static int tx_move(Project *p,unsigned kind){
    int id=search_record(1,kind,1,0,0);TxBoundary *b=tx_saved(id);
    if(!b)return -1;
    unsigned period=archive[id].period;
    if(!read_record(id,&trial)){print("Damaged frame. No changes\n");return 1;}
    struct spool r={.period=p->period,.owner=1,.kind=kind==L_UNDO?L_REDO:L_UNDO};
    if(!encode_history(&r,&p->view,0)||used_bank-archive[id].size+r.size>sizeof bank){
        print("Archive full. No changes\n");return 1;
    }
    tx_live();interrupt_batch(1);forget(id);
    append_encoded(&r);b->serial=r.serial;
    p->view=trial;p->running=ctl[1].play=0;p->period=period;tx_resume(b);status(p);
    b->n=tx_current.n;
    memcpy(b->samples,tx_current.samples,b->n*sizeof(TpSample));return 1;
}
