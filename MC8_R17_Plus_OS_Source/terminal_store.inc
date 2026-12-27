/* HTW9 is a versioned little-endian MC-8 workspace with no host pointers.
   The program, bindings and vectors are never evaluated during a read. */
typedef struct {
    unsigned tag,checksum,size,engine_length;
    TpState state;
    uint8_t engine[sizeof(Frame)];
} TpBundle;
static TpBundle tp_bundle;
/* Preserve the exact ABI of the old state for one-way migration. */
typedef struct {
    unsigned tag,checksum,size,engine_length;
    struct {
        TEnv env;__typeof__(bytes) buffer;
        struct {char key[33],body[128];} alias[64],macro[64];
        unsigned watch[8],watch_count,break_at,pc,stopped,line_mode,trace_n;
        uint8_t breaks[TP_LINES+1],repeat_left[TP_LINES];uint16_t trace[64];
        char editor[TP_SRC];
    } state;
    uint8_t engine[sizeof(Frame)];
} TpBundle8;
static int tp_part(char *path,const char *name,unsigned i){
    return i<100?chunk_name(path,name,i):mc_blob_name(path,name,i);
}
static int tp_migrate(TpBundle *dst){
    static TpBundle8 old;
    memcpy(&old,dst,dst->size);
    TpState *d=&dst->state;memset(d,0,sizeof *d);
    d->env=old.state.env;d->buffer=old.state.buffer;
    for(unsigned i=0;i<64;i++){
        if(old.state.alias[i].body[127]||old.state.macro[i].body[127])return 0;
        memcpy(d->alias+i,old.state.alias+i,sizeof *old.state.alias);
        memcpy(d->macro+i,old.state.macro+i,sizeof *old.state.macro);
    }
    memcpy(d->watch,old.state.watch,offsetof(TpState,binary_name)-offsetof(TpState,watch));
    memcpy(dst->engine,old.engine,dst->engine_length);return 1;
}
static int tp_valid(const TpState *s){
    if(s->binary_name[180]||s->env.scope.n>TP_VARS||s->buffer.size>MC_DATA||s->watch_count>8||
       s->env.nf>=TP_FUNCTIONS||s->env.funcs[s->env.nf]||s->editor[TP_SRC-1]||
       s->pc>tp_len(s->editor)||s->stopped>1||s->line_mode>1)return 0;
    for(unsigned i=0;i<TP_LINES;i++)if(s->repeat_left[i]>100||s->breaks[i+1]>1)return 0;
    const TScope *f=&s->env.scope;
    if(f->names>TP_NAMES||f->used>TP_ARRAY_POOL)return 0;
    unsigned chars=0,items=0;
    for(unsigned i=0;i<f->n;i++){
        const TSlot *v=f->slot+i;
        if(v->name!=chars||chars>=f->names||v->offset!=items||v->len< -1||v->len>TP_ARRAY)return 0;
        while(chars<f->names&&f->strings[chars])chars++;
        if(chars==f->names||chars==v->name||chars-v->name>256)return 0;
        chars++;
        if(v->len>0)items+=v->len;
        if(v->scalar.neg>1||(v->scalar.neg&&ti_zero(&v->scalar)))return 0;
    }
    if(items!=f->used||chars!=f->names)return 0;
    for(unsigned i=0;i<f->used;i++)if(f->words[i].neg>1||(f->words[i].neg&&ti_zero(f->words+i)))return 0;
    for(unsigned i=0;i<64;i++){
        if(s->alias[i].key[32]||s->alias[i].body[TP_BIND]||
           s->macro[i].key[32]||s->macro[i].body[TP_BIND])return 0;
    }
    return 1;
}
static int tp_export(Project *p,TpState *s,const char *name){
    TpBundle *b=&tp_bundle;
    memset(b,0,sizeof *b);
    tp_store(s);b->state=*s;
    /* Drop remnants of cleared buffers and short drafts from the export. */
    unsigned end=tp_len(b->state.editor)+1;
    memset(b->state.editor+end,0,TP_SRC-end);
    end=tp_len(b->state.binary_name)+1;
    memset(b->state.binary_name+end,0,sizeof b->state.binary_name-end);
    unsigned n=b->state.buffer.size;
    memset(b->state.buffer.data+n,0,MC_DATA-n);
    memset(b->state.buffer.original+n,0,MC_DATA-n);
    b->tag=0x39575448;b->engine_length=frame_size(&p->view);
    b->size=offsetof(TpBundle,engine)+b->engine_length;
    store_record(&p->view,b->engine);
    b->checksum=file_check((const uint8_t*)b,b->size);
    unsigned left=b->size,parts=(left+MC_DATA-1)/MC_DATA,free=0;
    char path[MC_NAME];
    for(unsigned j=0;j<MC_FILES;j++)free+=!ramfiles[j].used;
    if(parts>free)return 0;
    for(unsigned i=0;i<parts;i++){
        if(!tp_part(path,name,i)||ram_index(path)>=0)return 0;
    }
    for(unsigned i=0;i<parts;i++){
        tp_part(path,name,i);
        unsigned len=left<MC_DATA?left:MC_DATA;
        if(!ram_binary(path,(const uint8_t*)b+i*MC_DATA,len))return 0;
        left-=len;
    }
    num("Workspace exported. Parts ",parts);nl();return 1;
}
static int tp_import(Project *p,TpState *s,const char *name){
    TpBundle *b=&tp_bundle;
    unsigned size=MC_DATA;
    char path[MC_NAME];
    for(unsigned at=0;at<size;at+=MC_DATA){
        if(!tp_part(path,name,at/MC_DATA))return 0;
        int idx=ram_index(path);
        if(idx<0||!ramfiles[idx].binary)return 0;
        unsigned n=size-at;if(n>MC_DATA)n=MC_DATA;
        if(ramfiles[idx].length!=n)return 0;
        memcpy((uint8_t*)b+at,ramfiles[idx].data,n);
        if(!at){
            unsigned header=b->tag==0x38575448?offsetof(TpBundle8,engine):offsetof(TpBundle,engine);
            if((b->tag!=0x38575448&&b->tag!=0x39575448)||b->engine_length>sizeof b->engine||
               b->engine_length<sizeof(Frame)-sizeof trial.s.cells||
               b->size!=header+b->engine_length)return 0;
            size=b->size;
        }
    }
    if(file_check((const uint8_t*)b,size)!=b->checksum)return 0;
    if(b->tag==0x38575448&&!tp_migrate(b))return 0;
    if(!tp_valid(&b->state))return 0;
    memset(&trial,0,sizeof trial);
    unsigned k=sizeof(Frame)-sizeof trial.s.cells;
    memcpy((uint8_t*)&trial+sizeof trial.s.cells,b->engine,k);
    HexState *h=&trial.s;unsigned m=h->dimension;
    if(!side_ok(m)||h->count!=m*m*m||trial.cursor>=h->count||h->flags>1||
       b->engine_length!=frame_size(&trial))return 0;
    for(unsigned i=0;i<4;i++)if(trial.param[i]>100)return 0;
    for(unsigned i=0;i<17;i++)if(h->stages[i]>MASK||h->stage_changes[i]>h->count)return 0;
    for(unsigned i=0;i<h->count;i++,k+=3){
        const uint8_t *c=b->engine+k;h->cells[i]=(c[0]<<16)|(c[1]<<8)|c[2];
    }
    if(h->checksum!=fold(h))return 0;
    before(p);p->view=trial;*s=b->state;tp_load(s);tp_fresh12(s);
    print("Workspace imported. Engine paused\n");return 1;
}
