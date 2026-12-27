/* Lab observations and batches use the 11-field arrays in shared/batches.js.
 * Timestamp is elapsed PIT time in milliseconds on the native desktop. */
enum { M_LOG=1000,M_BATCHES=3 };
typedef struct {
    uint64_t stamp,tick;
    unsigned checksum,d,rgb[3],metric[3];
} Measurement;
typedef struct {
    Measurement rows[M_LOG];
    unsigned n,head;
} Series;
typedef struct {
    Series log,sets[M_BATCHES];
    unsigned count,remaining,delay,interval;
    uint64_t last,observed;
} Acquisition;
static Acquisition acquisitions[2],acq_stage;
static void interrupt_batch(unsigned a){
    if(a==LS_STUDIO||a==LS_LAB)acquisitions[a==LS_LAB].remaining=0;
}
static void emit_word(unsigned);
static void record_measurement(Series *,unsigned,uint64_t);
static Measurement *measurement_at(Series *s,unsigned index){return &s->rows[(s->head+index)%M_LOG];}
static void emit_measurement(Measurement *m,int csv){
    if(!csv)emit_char('[');
    emit_number(m->stamp);emit_char(',');emit_number(m->tick);emit_char(',');
    if(!csv)emit_char('"');
    emit_word(m->checksum);
    if(!csv)emit_char('"');
    emit_char(',');emit_number(m->d);emit_char(',');emit_number(m->d*m->d*m->d);
    for(unsigned j=0;j<3;j++){emit_char(',');emit_number(m->rgb[j]);}
    for(unsigned j=0;j<3;j++){emit_char(',');emit_number(m->metric[j]);}
    emit_char(csv?'\n':']');
}
static void emit_page(Series *s,unsigned start,unsigned extent){
    emit_char('[');
    for(unsigned j=start;j<s->n&&j<start+extent;j++){
        if(j>start)emit_char(',');
        emit_measurement(measurement_at(s,j),0);
    }
    emit_char(']');
}
static void emit_acquisition(unsigned a){
    if(a==1)return;
    Acquisition *r=&acquisitions[a==LS_LAB];
    emit_string(",\"observations\":");emit_page(&r->log,0,M_LOG);
    unsigned bytes[M_BATCHES]={0};
    for(unsigned i=0;i<r->count;i++){
        Series *s=&r->sets[i];
        for(unsigned j=0;j<s->n;j+=128){
            emit_string(",\"batch-mc8-");emit_number(i+1);emit_char('-');emit_number(j/128);emit_string("\":");
            unsigned initial=doc.n;emit_page(s,j,128);bytes[i]+=doc.n-initial;
        }
    }
    emit_string(",\"batch-index\":[");
    for(unsigned i=0;i<r->count;i++){
        if(i)emit_char(',');
        emit_string("{\"id\":\"mc8-");emit_number(i+1);emit_string("\",\"bytes\":");emit_number(bytes[i]);
        emit_string(",\"count\":");emit_number(r->sets[i].n);emit_char('}');
    }
    emit_char(']');
}
static int get_series(Series *s,Span rows){
    const char *c=0;Span row;
    if(!rows.p||*rows.p!='[')return 0;
    while(jnext(rows,&c,0,&row)){
        if(*row.p!='['||s->n>=M_LOG)return 0;
        Measurement *m=&s->rows[s->n++];
        const char *q=0;Span val;
        unsigned j=0;char hex[9];
        while(jnext(row,&q,0,&val)){
            uint64_t v;
            if(j==2){
                if(!jcopy(val,hex,sizeof hex)||!word24(hex,&m->checksum))return 0;
            }else{
                if(!jnum(val,j<=1?UINT64_MAX:MAX_CELLS*765u,&v))return 0;
                if(!j)m->stamp=v;
                else if(j==1)m->tick=v;
                else if(j==3){if(!side_ok(v))return 0;m->d=v;}
                else if(j==4){if(v!=m->d*m->d*m->d)return 0;}
                else if(j<8)m->rgb[j-5]=v;
                else if(j<11)m->metric[j-8]=v;
                else return 0;
            }
            j++;
        }
        if(j!=11)return 0;
    }
    return 1;
}
static int stage_acquisition(Span data){
    Acquisition *r=&acq_stage;
    memset(r,0,sizeof *r);
    Span rows=jfind(data,"observations"),index=jfind(data,"batch-index"),entry;
    if(rows.p&&!get_series(&r->log,rows))return 0;
    const char *c=0;
    if(index.p&&*index.p!='[')return 0;
    while(r->count<M_BATCHES&&jnext(index,&c,0,&entry)){
        unsigned n;char path[84];
        memcpy(path,"batch-",6);
        if(!jget(entry,"count",10000,&n)||!jcopy(jfind(entry,"id"),path+6,73))return 0;
        unsigned len=6;
        while(path[len])len++;
        path[len++]='-';path[len+1]=0;
        if(n>M_LOG)n=M_LOG;
        Series *s=&r->sets[r->count++];
        for(unsigned j=0;j<n;j+=128){
            path[len]='0'+j/128;
            if(!get_series(s,jfind(data,path)))return 0;
        }
        if(s->n<n)return 0;
        s->n=n;
    }
    return 1;
}
static int acquisition_tick(uint64_t ticks){
    int change=0;
    for(unsigned id=0;id<2;id++){
        Acquisition *r=&acquisitions[id];
        unsigned a=id?LS_LAB:LS_STUDIO;
        if(r->remaining&&ticks-r->last>=r->delay){
            r->last=ticks;
            advance(&apps[a]);record_measurement(&r->sets[0],a,ticks);
            r->remaining--;change=1;
        }
        if(r->interval&&ticks-r->observed>=r->interval){
            r->observed=ticks;record_measurement(&r->log,a,ticks);change=1;
        }
    }
    return change;
}
