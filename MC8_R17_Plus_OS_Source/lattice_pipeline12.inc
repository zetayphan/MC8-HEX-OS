/* Hex Lab X protocol designer and reproducible parameter runs.
   Each lane holds an independent engine. Only the desktop loop advances
   them. A protocol edit never mutates an in-flight plan or live cells. */
enum { P_ADV=4,P_WRITE,P_MEASURE,P_OFFSET=4,P_TICKS,P_REPEAT,
       P_RUN=1,P_PAUSED,P_DONE,P_CANCEL,P_ERROR,P_LANES=6 };
static const char *const p_ops[]={"rate","amplitude","bond","flow","advance","write","measure"};
static const char *const p_axes[]={"rate","amplitude","bond","flow","offset","ticks","repeat"};
static const char *const p_states[]={"idle","running","paused","complete","cancelled","error"};
typedef struct {unsigned op,n,index;char hex[9];} POp;
typedef struct {
    char title[71],seed[513];
    unsigned live,dim,probe,param[4],extension,len,words[48],count;
    POp op[16];
} PPlan;
typedef struct {
    uint64_t tick;
    unsigned step,probe,checksum,distinct,rgb,gradient;
} PReading;
typedef struct {
    unsigned ticks,ms,count;
    PReading sample[17];
} PRow;
typedef struct {
    PPlan plan;
    HexState frame;
    unsigned axis,values[256],n,ticks,state,lanes,done;
    uint64_t elapsed;
    char id[33],started[48],source[20];
    PRow rows[256];
} PBatch;
typedef struct {
    PPlan draft;
    unsigned ready,count;
    PBatch b[3];
} PArchive;
typedef struct {
    Frame f;
    PRow partial;
    unsigned row,pc,left;
    uint64_t started;
} PWorker;
static struct {
    PArchive active,stage;
    PWorker lanes[P_LANES];
    unsigned selected,next,turn,threads;
    uint64_t clock,last;
} lab_pipe12;
_Static_assert(sizeof lab_pipe12<3000000,"Lab pipeline storage");
static const PPlan default_plan={
    .title="Channel response",.seed="071EB8 DB10BC EB1078 0B1DBC",.dim=8,
    .param={55,35,48,35},.extension=1,.len=2,.op={{P_ADV,4},{P_ADV,8}},
    .words={0x071eb8,0xdb10bc,0xeb1078,0x0b1dbc},.count=4
};
static int p_word(const char *s,unsigned *v){
    if(s[0]=='0'&&(s[1]=='x'||s[1]=='X'))s+=2;
    return *s&&book_len(s)<=6&&word24(s,v);
}
static unsigned p_size(const PPlan *p){return p->dim*p->dim*p->dim;}
static int p_tokens(PPlan *p){
    const char *s=p->seed;p->count=0;
    while(*s){
        while(*s==' '||*s=='\t'||*s==','||*s=='\n'||*s=='\r')s++;
        if(!*s)break;
        char token[9];unsigned n=0;
        while(*s&&*s!=' '&&*s!=','&&*s!='\t'&&*s!='\r'&&*s!='\n'){
            if(n==8)return 0;
            token[n++]=*s++;
        }
        token[n]=0;
        if(p->count==48||!p_word(token,&p->words[p->count]))return 0;
        p->count++;
    }
    return p->count>0;
}
static unsigned p_lookup(const char *s,const char *const *keys,unsigned n){
    unsigned i=0;while(i<n&&!str_eq(s,keys[i]))i++;
    return i;
}
static int p_plan_valid(const PPlan *p){
    if(!side_ok(p->dim)||!p->len||p->len>16||p->probe>=p_size(p)||!p->count||!*jwhite(p->title))return 0;
    unsigned advances=0;
    for(unsigned i=0;i<p->len;i++){
        const POp *o=p->op+i;
        if(o->op==P_ADV)advances++;
        if(o->op==P_WRITE&&o->index>=p_size(p))return 0;
    }
    return advances!=0;
}
static int p_read_plan(PPlan *p,Span obj){
    *p=(PPlan){0};
    Span ops=jfind(obj,"ops"),source=jfind(obj,"source"),item;
    const char *q=0;
    if(!jcopy(jfind(obj,"title"),p->title,sizeof p->title)||
        !jcopy(jfind(obj,"seed"),p->seed,sizeof p->seed)||!p_tokens(p)||
        !jget(obj,"dimension",32,&p->dim)||!side_ok(p->dim)||
        !jget(obj,"probe",p_size(p)-1,&p->probe)||
        !bond_switch(jfind(obj,"extension"),&p->extension)||
        !ops.p||*ops.p!='[')return 0;
    if(jmatch(source,"live"))p->live=1;else if(!jmatch(source,"seed"))return 0;
    for(unsigned i=0;i<4;i++)if(!jget(obj,p_ops[i],100,p->param+i))return 0;
    while(jnext(ops,&q,0,&item)){
        if(p->len>=16)return 0;
        POp *o=p->op+p->len++;
        Span type=jfind(item,"type");
        while(o->op<7&&!jmatch(type,p_ops[o->op]))o->op++;
        if(o->op<4){if(!jget(item,"n",100,&o->n))return 0;}
        else if(o->op==P_ADV){if(!jget(item,"n",1000,&o->n)||!o->n)return 0;}
        else if(o->op==P_WRITE){
            if(!jget(item,"index",p_size(p)-1,&o->index)||!jcopy(jfind(item,"hex"),o->hex,sizeof o->hex)||
               !p_word(o->hex,&o->n))return 0;
        }else if(o->op!=P_MEASURE)return 0;
    }
    return p_plan_valid(p);
}
static void p_emit_plan(const PPlan *p){
    emit_string("{\"title\":");book_string(p->title);
    emit_string(",\"source\":");book_string(p->live?"live":"seed");
    emit_string(",\"dimension\":");emit_number(p->dim);
    emit_string(",\"probe\":");emit_number(p->probe);
    emit_string(",\"seed\":");book_string(p->seed);
    for(unsigned j=0;j<4;j++){emit_char(',');book_string(p_ops[j]);emit_char(':');emit_number(p->param[j]);}
    emit_string(",\"extension\":");emit_string(p->extension?"true":"false");
    emit_string(",\"ops\":[");
    for(unsigned j=0;j<p->len;j++){
        const POp *o=p->op+j;
        if(j)emit_char(',');
        emit_string("{\"type\":");book_string(p_ops[o->op]);
        if(o->op==P_WRITE){
            emit_string(",\"index\":");emit_number(o->index);
            emit_string(",\"hex\":");book_string(o->hex);
        }else if(o->op!=P_MEASURE){emit_string(",\"n\":");emit_number(o->n);}
        emit_char('}');
    }
    emit_string("]}");
}
static unsigned p_run_ticks(const PBatch *b,unsigned index){
    unsigned ticks=0;
    for(unsigned i=0;i<b->plan.len;i++)if(b->plan.op[i].op==P_ADV)
        ticks+=!ticks&&b->axis==P_TICKS?b->values[index]:b->plan.op[i].n;
    return ticks;
}
static int p_ready(PBatch *b){
    if(!p_plan_valid(&b->plan)||b->axis>=7||!b->n||b->n>256||
        (b->axis==P_OFFSET&&b->plan.live))return 0;
    b->ticks=0;
    unsigned limit=b->axis<4?100:b->axis==P_OFFSET?MASK:b->axis==P_TICKS?1000:256;
    for(unsigned i=0;i<b->n;i++){
        if(b->values[i]>limit||(b->axis==P_TICKS&&!b->values[i]))return 0;
        b->ticks+=p_run_ticks(b,i);
    }
    return (uint64_t)b->ticks*p_size(&b->plan)<=536870912;
}
static void p_sample(PWorker *w,const PPlan *p){
    HexState *s=&w->f.s;
    PReading *r=&w->partial.sample[w->partial.count++];
    *r=(PReading){.tick=s->tick,.step=w->pc,.probe=s->cells[p->probe],.checksum=s->checksum};
    Sample info={0};grid_entropy(&info,s);r->distinct=info.unique;
    for(unsigned i=0;i<s->count;i++){
        unsigned a=s->cells[i],b=i?s->cells[i-1]:a;
        for(unsigned j=0;j<3;j++,a>>=8,b>>=8){
            r->rgb+=a&255;r->gradient+=absd(a&255,b&255);
        }
    }
}
static int p_begin(PWorker *w,PBatch *b){
    unsigned i=lab_pipe12.next;
    while(i<b->n&&b->rows[i].count)i++;
    if(i>=b->n)return 0;
    lab_pipe12.next=i+1;
    w->row=i+1;w->pc=w->left=0;w->partial=(PRow){0};
    w->started=timer_ticks;
    PPlan *p=&b->plan;
    unsigned value=b->values[i],seed[48];
    if(p->live)w->f.s=b->frame;
    else{
        for(unsigned k=0;k<p->count;k++)seed[k]=(p->words[k]+(b->axis==P_OFFSET?value:0))&MASK;
        hex_init(&w->f.s,seed,p->count,p->dim);
    }
    w->f.s.flags=p->extension;w->f.cursor=p->probe;
    for(unsigned j=0;j<4;j++)w->f.param[j]=j==b->axis?value:p->param[j];
    p_sample(w,p);return 1;
}
static uint64_t p_elapsed(PBatch *b){
    return b->elapsed+(b->state==P_RUN?(timer_ticks-lab_pipe12.clock)*10:0);
}
static void p_stop(PBatch *b,unsigned state){
    b->elapsed=p_elapsed(b);b->state=state;
}
static void p_turn(PBatch *b){
    PWorker *w=0;
    for(unsigned i=0;i<b->lanes;i++){
        w=&lab_pipe12.lanes[lab_pipe12.turn++%b->lanes];
        if(w->row||p_begin(w,b))break;
    }
    if(!w||!w->row){p_stop(b,P_ERROR);return;}
    const PPlan *p=&b->plan;
    unsigned ran=0;
    while(w->pc<p->len){
        const POp *o=p->op+w->pc;
        if(o->op==P_ADV){
            if(ran)return;
            if(!w->left)w->left=!w->partial.ticks&&b->axis==P_TICKS?b->values[w->row-1]:o->n;
            cycle(&w->f);w->partial.ticks++;ran=1;
            if(--w->left)return;
        }else if(o->op==P_WRITE)hex_set_cell(&w->f.s,o->index,o->n);
        else if(o->op<4)w->f.param[o->op]=o->n;
        w->pc++;
        if(o->op==P_MEASURE||w->pc==p->len)p_sample(w,p);
    }
    w->partial.ms=(timer_ticks-w->started)*10;
    b->rows[w->row-1]=w->partial;w->row=0;
    if(++b->done==b->n)p_stop(b,P_DONE);
}
static int p_pump(unsigned n){
    PBatch *b=lab_pipe12.active.b;
    if(b->state!=P_RUN)return 0;
    for(unsigned i=0;i<n&&b->state==P_RUN;i++)p_turn(b);
    return 1;
}
static int p_tick(uint64_t now){
    if(lab_pipe12.last==now)return 0;
    lab_pipe12.last=now;return p_pump(1);
}
static void p_reset_lanes(void){
    lab_pipe12.selected=lab_pipe12.turn=lab_pipe12.next=0;
    for(unsigned i=0;i<P_LANES;i++)lab_pipe12.lanes[i].row=0;
    lab_pipe12.clock=timer_ticks;
}
static void p_push(PBatch *next){
    PArchive *a=&lab_pipe12.active;
    if(a->count<3)a->count++;
    for(unsigned i=a->count-1;i;i--)a->b[i]=a->b[i-1];
    a->b[0]=*next;p_reset_lanes();
}
static int p_start(PBatch *b,int replay){
    if(!replay){
        b->plan=lab_pipe12.active.draft;
        if(b->plan.live){
            b->frame=apps[LS_LAB].view.s;b->plan.dim=b->frame.dimension;
            if(b->frame.tick>9007199254720991ULL)return 0;
        }
    }
    if(!p_ready(b))return 0;
    b->lanes=lab_pipe12.threads?lab_pipe12.threads:3;
    b->state=P_RUN;b->elapsed=b->done=0;
    for(unsigned i=0;i<b->n;i++)b->rows[i].count=0;
    lab_id(b->id,LS_LAB);lab_iso(b->started,lab_ms());
    p_push(b);return 1;
}
static void p_ratio(unsigned total,unsigned count){
    uint64_t scale=10000000000ULL;
    uint64_t x=((uint64_t)total*scale+count/2)/count;
    emit_number(x/scale);x%=scale;
    if(x){
        emit_char('.');
        do{scale/=10;emit_char('0'+x/scale);x%=scale;}while(x);
    }
}
static void p_emit_row(const PReading *r,unsigned n,int csv){
    if(!csv)emit_string("\"step\":");
    emit_number(r->step);
    emit_string(csv?",":",\"tick\":");emit_number(r->tick);
    emit_string(csv?",":",\"mean\":");p_ratio(r->rgb,3*n);
    emit_string(csv?",":",\"distinct\":");emit_number(r->distinct);
    emit_string(csv?",":",\"gradient\":");p_ratio(r->gradient,3*(n-1));
    emit_string(csv?",":",\"probe\":\"");emit_word(r->probe);
    emit_string(csv?",":"\",\"checksum\":\"");emit_word(r->checksum);
    if(!csv)emit_char('"');
}
static void p_emit_batch(PBatch *b,int csv){
    unsigned n=p_size(&b->plan);
    if(csv){
        emit_string("run,");emit_string(p_axes[b->axis]);
        emit_string(",operation,tick,rgb_mean,distinct,mean_rgb_gradient,probe_hex,checksum_hex,run_ms");
    }else{
        emit_string("{\"id\":");book_string(b->id);
        emit_string(",\"name\":");book_string(b->plan.title);
        emit_string(",\"startedAt\":");book_string(b->started);
        emit_string(",\"source\":");book_string(b->source);
        emit_string(",\"plan\":");p_emit_plan(&b->plan);
        emit_string(",\"frame\":");
        if(!b->plan.live)emit_string("null");
        else{
            emit_string("{\"dimension\":");emit_number(b->frame.dimension);
            emit_string(",\"tick\":");emit_number(b->frame.tick);
            emit_string(",\"checksum\":");emit_number(b->frame.checksum);
            emit_string(",\"cells\":");emit_array(b->frame.cells,n);emit_char('}');
        }
        emit_string(",\"axis\":");book_string(p_axes[b->axis]);
        emit_string(",\"ticks\":");emit_number(b->ticks);
        emit_string(",\"values\":");emit_array(b->values,b->n);
        emit_string(",\"elapsedMs\":");emit_number(p_elapsed(b));
        emit_string(",\"state\":");book_string(p_states[b->state]);
        emit_string(",\"threads\":");emit_number(b->lanes);
        emit_string(",\"mode\":\"local\",\"message\":\"\",\"rows\":[");
    }
    for(unsigned i=0;i<b->n;i++){
        PRow *row=&b->rows[i];
        if(!csv){
            if(i)emit_char(',');
            if(!row->count){emit_string("null");continue;}
            emit_string("{\"index\":");emit_number(i+1);
            emit_string(",\"value\":");emit_number(b->values[i]);emit_char(',');
            p_emit_row(&row->sample[row->count-1],n,0);
            emit_string(",\"ticks\":");emit_number(row->ticks);
            emit_string(",\"ms\":");emit_number(row->ms);
            emit_string(",\"samples\":[");
        }
        for(unsigned j=0;j<row->count;j++){
            if(csv){
                emit_string("\r\n");emit_number(i+1);emit_char(',');emit_number(b->values[i]);emit_char(',');
            }else{if(j)emit_char(',');emit_char('{');}
            p_emit_row(&row->sample[j],n,csv);
            if(csv){emit_char(',');emit_number(row->ms);}else emit_char('}');
        }
        if(!csv)emit_string("]}");
    }
    if(!csv)emit_string("]}");
}
/* Ratios are restored into integer channel sums so the same output can be
   continued, exported and reimported without accumulating rounding error. */
static int p_real(Span in,unsigned scale,unsigned max,unsigned *out){
    if(!in.p||!jdigit(*in.p))return 0;
    const char *q=in.p;double x=0,f=.1;
    while(q<in.end&&jdigit(*q)){x=x*10+(*q++-'0');if(x>max)return 0;}
    if(q<in.end&&*q=='.'){
        q++;while(q<in.end&&jdigit(*q)){x+=f*(*q++-'0');f*=.1;}
    }
    if(q!=in.end||x>max)return 0;
    *out=(unsigned)(x*scale+.5);return 1;
}
static int p_read_sample(PReading *r,Span row,unsigned n){
    char probe[9],checksum[9];
    return jget(row,"step",16,&r->step)&&jnum(jfind(row,"tick"),9007199254740991ULL,&r->tick)&&
      jget(row,"distinct",n,&r->distinct)&&r->distinct&&jcopy(jfind(row,"probe"),probe,sizeof probe)&&
      p_word(probe,&r->probe)&&jcopy(jfind(row,"checksum"),checksum,sizeof checksum)&&p_word(checksum,&r->checksum)&&
      p_real(jfind(row,"mean"),3*n,255,&r->rgb)&&p_real(jfind(row,"gradient"),3*(n-1),255,&r->gradient);
}
static int p_read_batch(PBatch *b,Span obj){
    char axis[16],state[16];
    unsigned elapsed;
    memset(b,0,sizeof *b);
    if(!jcopy(jfind(obj,"axis"),axis,sizeof axis)||!jcopy(jfind(obj,"state"),state,sizeof state)||
       !jcopy(jfind(obj,"startedAt"),b->started,sizeof b->started)||!read_lab_id(jfind(obj,"id"),b->id)||
       !p_read_plan(&b->plan,jfind(obj,"plan"))||!p_real(jfind(obj,"elapsedMs"),1,UINT32_MAX-1,&elapsed))return 0;
    b->elapsed=elapsed;
    if(!jcopy(jfind(obj,"source"),b->source,sizeof b->source))memcpy(b->source,"batch",6);
    if(!jget(obj,"threads",6,&b->lanes)||!b->lanes)b->lanes=3;
    b->axis=p_lookup(axis,p_axes,7);
    b->state=p_lookup(state,p_states,6);
    b->n=jarray(jfind(obj,"values"),b->values,256,MASK);
    if(!b->state||b->state>5||!p_ready(b))return 0;
    unsigned n=p_size(&b->plan);
    if(b->plan.live){
        Span frame=jfind(obj,"frame");HexState *s=&b->frame;
        if(!jget(frame,"dimension",32,&s->dimension)||s->dimension!=b->plan.dim||
           !jnum(jfind(frame,"tick"),9007199254720991ULL,&s->tick)||!jget(frame,"checksum",MASK,&s->checksum)||
           (s->count=jarray(jfind(frame,"cells"),s->cells,MAX_CELLS,MASK))!=n||fold(s)!=s->checksum)return 0;
    }
    Span rows=jfind(obj,"rows"),row;
    if(!rows.p||*rows.p!='[')return 0;
    const char *cursor=0;unsigned i=0;
    while(jnext(rows,&cursor,0,&row)){
        if(i>=b->n)return 0;
        PRow *r=b->rows+i++;
        if(*row.p=='n')continue;
        unsigned idx,val;
        Span samples=jfind(row,"samples"),s;
        if(!samples.p||*samples.p!='['||!jget(row,"index",256,&idx)||idx!=i||
           !jget(row,"value",MASK,&val)||val!=b->values[i-1]||
           !jget(row,"ticks",16000,&r->ticks)||r->ticks!=p_run_ticks(b,i-1)||
           !p_real(jfind(row,"ms"),1,UINT32_MAX-1,&r->ms))return 0;
        const char *p=0;
        while(jnext(samples,&p,0,&s)){
            if(r->count>=17||!p_read_sample(r->sample+r->count,s,n))return 0;
            r->count++;
        }
        PReading last;
        if(r->count<2||!p_read_sample(&last,row,n)||r->sample[0].step)return 0;
        uint64_t tick=b->frame.tick;
        unsigned j=1,advanced=0;
        if(r->sample[0].tick!=tick)return 0;
        for(unsigned k=0;k<b->plan.len;k++){
            POp *op=&b->plan.op[k];
            if(op->op==P_ADV){tick+=!advanced&&b->axis==P_TICKS?val:op->n;advanced++;}
            if(op->op==P_MEASURE||k+1==b->plan.len){
                if(j>=r->count||r->sample[j].step!=k+1||r->sample[j].tick!=tick)return 0;
                j++;
            }
        }
        if(j!=r->count)return 0;
        PReading *final=&r->sample[j-1];
        if(last.tick!=final->tick||last.checksum!=final->checksum||last.step!=final->step||
           last.probe!=final->probe||last.rgb!=final->rgb||last.gradient!=final->gradient||
           last.distinct!=final->distinct)return 0;
        b->done++;
    }
    if(b->done==b->n)b->state=P_DONE;
    else if(b->state!=P_CANCEL&&b->state!=P_ERROR)b->state=P_PAUSED;
    return i==b->n;
}
static void p_project_emit(void){
    PArchive *a=&lab_pipe12.active;
    if(!a->ready)return;
    if(p_plan_valid(&a->draft)){
        emit_string(",\"pipeline.plan\":");p_emit_plan(&a->draft);
    }
    if(!a->count)return;
    emit_string(",\"pipeline.batch\":");p_emit_batch(a->b,0);
    emit_string(",\"pipeline.history\":[");
    for(unsigned i=1;i<a->count;i++){if(i>1)emit_char(',');p_emit_batch(a->b+i,0);}
    emit_char(']');
}
static int p_stage(Span data){
    PArchive *a=&lab_pipe12.stage;
    a->count=a->ready=0;
    Span plan=jfind(data,"pipeline.plan"),b=jfind(data,"pipeline.batch");
    if(plan.p&&*plan.p!='n'){
        if(!p_read_plan(&a->draft,plan))return 0;
        a->ready=1;
    }
    if(jfind(b,"plan").p){
        if(!p_read_batch(a->b,b))return 0;
        a->count=1;
        if(!a->ready)a->draft=a->b->plan;
        a->ready=1;
        Span history=jfind(data,"pipeline.history"),row;
        const char *p=0;
        if(history.p&&*history.p!='n'&&*history.p!='[')return 0;
        while(jnext(history,&p,0,&row)){
            if(a->count==3||!p_read_batch(a->b+a->count,row))return 0;
            a->count++;
        }
    }
    return 1;
}
static int p_handled(unsigned key,int staging){
    PArchive *a=staging?&lab_pipe12.stage:&lab_pipe12.active;
    return (key==3&&a->ready)||((key==1||key==2)&&a->count);
}
static void p_apply(void){
    PArchive *a=&lab_pipe12.active,*stage=&lab_pipe12.stage;
    a->ready=stage->ready;a->count=stage->count;
    if(a->ready)a->draft=stage->draft;
    for(unsigned i=0;i<a->count;i++)a->b[i]=stage->b[i];
    if(!a->count)a->b[0].state=0;
    p_reset_lanes();
}
static Span p_file(const char *name){
    Span none={0};
    if(!doc_read(name))return none;
    const char *p=jwhite(doc.buf),*end=jskip(p,0);
    if(!end||*jwhite(end))return none;
    return (Span){p,end};
}
static int p_edit(PPlan *p,char **v,unsigned n){
    const char *s=n>1?v[1]:"show";
    unsigned i=p_lookup(s,p_ops,7),val;
    if(n==2&&str_eq(s,"reset"))*p=default_plan;
    else if(n==2&&str_eq(s,"clear"))p->len=0;
    else if(n==2&&str_eq(s,"pop")&&p->len)p->len--;
    else if(n==2&&str_eq(s,"live")){
        Frame *f=&apps[LS_LAB].view;
        p->live=1;p->dim=f->s.dimension;p->probe=f->cursor;
        memcpy(p->param,f->param,sizeof p->param);p->extension=f->s.flags;
    }else if(n==3&&str_eq(s,"dim")&&parse(v[2],10,32,&val)&&side_ok(val)){p->dim=val;p->live=0;}
    else if(n==3&&str_eq(s,"probe")&&address(v[2],p_size(p),&val))p->probe=val;
    else if(n==3&&str_eq(s,"extension")&&(str_eq(v[2],"on")||str_eq(v[2],"off")))p->extension=str_eq(v[2],"on");
    else if(n==6&&str_eq(s,"rates")){
        for(unsigned j=0;j<4;j++)if(!parse(v[2+j],10,100,p->param+j))return 0;
    }else if(n>=3&&(str_eq(s,"title")||str_eq(s,"seed"))){
        int seed=str_eq(s,"seed");char *dst=seed?p->seed:p->title;
        unsigned off=0;
        for(unsigned j=2;j<n;j++){
            unsigned length=book_len(v[j]);
            if(off+length+(j>2)>(seed?512u:70u))return 0;
            if(j>2)dst[off++]=' ';
            memcpy(dst+off,v[j],length+1);off+=length;
        }
        if(seed){p->live=0;if(!p_tokens(p))return 0;}
    }else if(n==3&&str_eq(s,"load"))return p_read_plan(p,p_file(v[2]));
    else if(i<7&&p->len<16){
        POp op={.op=i};
        if(i==P_MEASURE){if(n!=2)return 0;}
        else if(i==P_WRITE){
            if(n!=4||!address(v[2],p_size(p),&op.index)||!p_word(v[3],&op.n))return 0;
            memcpy(op.hex,v[3],book_len(v[3])+1);
        }else if(n!=3||!parse(v[2],10,i<4?100:1000,&op.n)||(i==P_ADV&&!op.n))return 0;
        p->op[p->len++]=op;
    }else if(n!=1&&!(n==2&&str_eq(s,"show")))return 0;
    return 1;
}
static void p_status(PBatch *b){
    if(!b->state){print("No pipeline runs\n");return;}
    print(b->plan.title);print(" / ");print(p_axes[b->axis]);nl();
    print(p_states[b->state]);num(" ",b->done);num("/",b->n);num("   Ticks ",b->ticks);
    num("   Lanes ",b->lanes);nl();print(b->id);nl();
    for(unsigned i=0;i<b->n&&i<6;i++)if(b->rows[i].count){
        PRow *r=b->rows+i;
        num("Run ",i+1);num("  Value ",b->values[i]);print("  ");hex(r->sample[r->count-1].checksum);nl();
    }
}
static void p_command(char **v,unsigned n){
    PArchive *a=&lab_pipe12.active;
    if(!a->ready){a->ready=1;a->draft=default_plan;}
    if(str_eq(v[0],"protocol")){
        if(n==3&&str_eq(v[1],"save")){
            if(!p_plan_valid(&a->draft)){print("Incomplete plan\n");return;}
            doc_reset();p_emit_plan(&a->draft);doc_save(v[2]);return;
        }
        PPlan d=a->draft;
        if(!p_edit(&d,v,n)){print("Invalid protocol. No changes\n");return;}
        a->draft=d;
        print(d.title);print(d.live?" live ":" seed ");num("",d.dim);num("^3 probe ",d.probe);
        num("\nOperations ",d.len);print(p_plan_valid(&d)?" ready\n":" incomplete\n");
        if(n==1||str_eq(v[1],"show")){
            for(unsigned i=0;i<d.len;i++){
                POp *o=d.op+i;num("",i+1);putc(' ');print(p_ops[o->op]);
                if(o->op==P_WRITE){num(" ",o->index);putc(' ');hex(o->n);}
                else if(o->op!=P_MEASURE)num(" ",o->n);
                nl();
            }
            print("protocol clear|live|advance N\nwrite I HEX / measure / rates F A B T\nprotocol load|save FILE\n");
        }
        return;
    }
    const char *s=n>1?v[1]:"status";
    PBatch *current=a->b,*picked=a->b+lab_pipe12.selected,*incoming=lab_pipe12.stage.b;
    unsigned x=0,y=0,z=0;
#define PCMD(t) str_eq(s,t)
    if(n==3&&PCMD("select")&&parse(v[2],10,a->count,&x)&&x){lab_pipe12.selected=x-1;p_status(a->b+x-1);return;}
    if(n==3&&PCMD("lanes")&&parse(v[2],10,6,&x)&&x){lab_pipe12.threads=x;num("Lanes ",x);nl();return;}
    if((PCMD("run")||PCMD("sweep")||PCMD("load")||PCMD("replay"))){
        if(current->state==P_RUN||current->state==P_PAUSED){print("Finish or cancel active batch\n");return;}
        if(PCMD("load")&&n==3){
            if(!p_read_batch(incoming,p_file(v[2])))goto invalid;
            a->draft=incoming->plan;p_push(incoming);
        }else if(PCMD("replay")&&n==2&&a->count){
            *incoming=*picked;if(!p_start(incoming,1))goto invalid;
        }else{
            if(n<4||!(PCMD("run")||PCMD("sweep")))goto invalid;
            incoming->n=0;incoming->axis=p_lookup(v[2],p_axes,7);
            if(PCMD("run")){
                for(unsigned j=3;j<n;j++)if(!parse(v[j],10,MASK,&incoming->values[incoming->n++]))goto invalid;
                memcpy(incoming->source,"batch",6);
            }else{
                if(n!=6||!parse(v[3],10,MASK,&x)||!parse(v[4],10,MASK,&y)||!parse(v[5],10,MASK,&z)||!z)goto invalid;
                unsigned gap=absd(x,y),count=gap/z+1;
                if(count>256)goto invalid;
                for(unsigned j=0;j<count;j++)incoming->values[incoming->n++]=x<=y?x+j*z:x-j*z;
                memcpy(incoming->source,"sweep",6);
            }
            if(!p_start(incoming,0))goto invalid;
        }
    }else if(n==2&&PCMD("pause")&&current->state==P_RUN)p_stop(current,P_PAUSED);
    else if(n==2&&PCMD("resume")&&(current->state==P_PAUSED||current->state==P_ERROR)){
        current->state=P_RUN;lab_pipe12.clock=timer_ticks;
    }else if(n==2&&PCMD("cancel")&&(current->state==P_RUN||current->state==P_PAUSED||current->state==P_ERROR))p_stop(current,P_CANCEL);
    else if(n==3&&PCMD("pump")&&parse(v[2],10,128,&x)&&x)p_pump(x);
    else if(n==3&&(PCMD("csv")||PCMD("json"))&&a->count){
        doc_reset();p_emit_batch(picked,PCMD("csv"));doc_save(v[2]);return;
    }else if(n==3&&PCMD("inspect")&&parse(v[2],10,picked->n,&x)&&x&&a->count){
        PRow *r=&picked->rows[x-1];
        if(!r->count)print("Pending run\n");
        for(unsigned j=0;j<r->count;j++){
            PReading *q=r->sample+j;num("Op ",q->step);num(" tick ",q->tick);
            print(" probe ");hex(q->probe);print(" sum ");hex(q->checksum);nl();
        }
        return;
    }else if(n==2&&PCMD("attach")&&a->count){book_line(LS_LAB,"batch",picked->id);return;}
    else if(n==1||(n==2&&PCMD("status"))){
        p_status(picked);
        print("pipeline run bond 0 50 100\npipeline sweep rate 0 100 20\npause resume cancel inspect N\nselect N replay attach json|csv FILE\n");
        return;
    }else goto invalid;
    p_status(current);return;
invalid:
    print("Invalid pipeline action or limit\n");
#undef PCMD
}
