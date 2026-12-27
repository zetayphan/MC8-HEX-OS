/* Interchange the bounded records, independent of ring wrap in MC-8. */
static void hx_note(HJson j,char *text,unsigned cap){
    if(hj_in){
        if(j.e-j.p<2||*j.p!='"'||j.e[-1]!='"'||(unsigned)(j.e-j.p-2)>=cap){hj_bad=1;return;}
        unsigned n=j.e-j.p-2;
        for(unsigned i=0;i<n;i++){
            if(!j.p[i+1]){hj_bad=1;return;}
            text[i]=j.p[i+1];
        }
        text[n]=0;
    }
    if(!journal_text(text,cap)){hj_bad=1;return;}
    if(!hj_in)hj_quote(text);
}
#define HNOTE(j,k,v) hx_note(HGET(j,k),v,sizeof (v))
static void hx_qhistory(HJson j){
    HJson rows=HARR(j,"history");unsigned n=hj_len(rows,min(24,w->log.qcount),24);
    if(hj_in)w->log.qcount=n;
    for(unsigned i=0;i<n&&!hj_bad;i++){
        unsigned k=(w->log.qcount-n+i)%24;
        HNOTE(rows,0,w->log.qhistory[k]);
    }
    hj_done(rows);
}
static void hx_events(HJson j){
    HJson list=HARR(j,"events");unsigned n=hj_len(list,min(60,w->log.events),60);
    if(hj_in)w->log.events=n;
    for(unsigned i=0;i<n&&!hj_bad;i++){
        JournalEntry *e=w->log.entry+(w->log.events-n+i)%60;
        HJson row=HOBJ(list,0);HUINT(row,"tick",e->tick);HNOTE(row,"event",e->text);hj_put('}');
        if(e->tick>w->tick)hj_bad=1;
    }
    hj_done(list);
    if(hj_web)return;
    HJson cross=HARR(j,"cross_events");n=hj_len(cross,min(30,w->log.cross),30);
    if(hj_in)w->log.cross=n;
    for(unsigned i=0;i<n&&!hj_bad;i++){
        CrossEvent *e=w->log.telemetry+(w->log.cross-n+i)%30;
        HJson row=HOBJ(cross,0);HUINT(row,"tick",e->tick);
        HJson tag=HGET(row,"type");
        if(hj_in&&!hj_str(tag,"ecosystem_telemetry"))hj_bad=1;
        hj_quote("ecosystem_telemetry");
        HUINT(row,"population",e->living);HUINT(row,"bonds",e->links);hj_put('}');
        if(e->tick>w->tick||e->living>AGENTS||e->links>BONDS)hj_bad=1;
    }
    hj_done(cross);
}
/* These fields use fixed decimal precision in the source application.
   Serializing at the same precision avoids accumulating display noise. */
static void hx_decimal(HJson field,double *number,unsigned scale){
    if(hj_in){*number=hj_number(field,0,0);return;}
    double x=*number;
    if(!(x>-1e10&&x<1e10)){hj_float(x);return;}
    if(x<0){hj_put('-');x=-x;}
    uint64_t v=x*scale+.5;
    hj_uint(v/scale);v%=scale;
    if(v)hj_put('.');
    while(v){scale/=10;hj_put('0'+v/scale);v%=scale;}
}
static void hx_intel(HJson intel){
    HBOOL(intel,"enabled",w->monitor);HUINT(intel,"alerts",w->log.warnings);
    HJson hist=HARR(intel,"history");unsigned n=hj_len(hist,min(120,w->seen),120);
    if(hj_in)w->seen=n;
    unsigned last=0;
    for(unsigned i=0;i<n&&!hj_bad;i++){
        unsigned k=(w->seen-n+i)%120;
        Metric *m=w->recent+k;Observation *obs=w->log.detail+k;
        HJson r=HOBJ(hist,0);
        HUINT(r,"tick",m->tick);HUINT(r,"organisms",m->living);
        HUINT(r,"bonds",m->links);
        if(hj_web){
            HNUM(r,"energy",m->energy);
            if(m->tick>w->tick||(i&&m->tick<=last)||m->living>AGENTS||m->links>BONDS)hj_bad=1;
            if(hj_in){obs->dim=w->dim;obs->missing=2;}
            last=m->tick;hj_put('}');continue;
        }
        HUINT(r,"collisions",m->collisions);
        HUINT(r,"neural_decisions",obs->decisions);
        unsigned dim=obs->dim?obs->dim:w->dim;
        HUINT(r,"dimension",dim);if(hj_in)obs->dim=dim;
        if(m->tick>w->tick||(i&&m->tick<=last)||m->living>AGENTS||m->links>BONDS||!RANGE(dim,2,10))hj_bad=1;
        last=m->tick;
        HJson energy=HGET(r,"energy"),norm;
        if(hj_in?hj_is(energy,"null"):(obs->missing&1)!=0){
            if(hj_in)obs->missing|=1;
            hj_txt("null");
        }else hx_decimal(energy,&m->energy,10000000);
        norm=HGET(r,"quantum_norm");
        if(hj_in?hj_is(norm,"null"):(obs->missing&2)!=0){
            if(hj_in)obs->missing|=2;
            hj_txt("null");
        }else{
            double x=obs->dim?obs->norm:1;
            hx_decimal(norm,&x,100000000);if(hj_in)obs->norm=x;
        }
        hj_put('}');
    }
    hj_done(hist);
    if(!hj_web){
    HJson stamp=HGET(intel,"last_tick");
    if(n){
        unsigned tick=hj_number(stamp,last,1);
        if(tick!=last)hj_bad=1;
    }else{
        if(hj_in&&!hj_is(stamp,"-1"))hj_bad=1;
        hj_txt("-1");
    }
    }
    HJson list=HARR(intel,"findings");n=hj_len(list,min(30,w->flags),30);
    if(hj_in)w->flags=n;
    for(unsigned i=0;i<n&&!hj_bad;i++){
        unsigned k=(w->flags-n+i)%30;
        Finding *f=w->log.finding+k;
        HJson r=HOBJ(list,0);
        HUINT(r,"tick",w->when[k]);
        if(!hj_in&&!f->title[0]){
            HCONST(r,"severity","\"warning\"");HGET(r,"title");hj_quote(findings[w->alerts[k]]);
            HCONST(r,"recommendation","\"\"");
        }else{
            HNOTE(r,"severity",f->severity);HNOTE(r,"title",f->title);HNOTE(r,"recommendation",f->advice);
        }
        if(w->when[k]>w->tick)hj_bad=1;
        hj_put('}');
    }
    hj_done(list);hj_put('}');
}
/* Prefer an enumerated TSC frequency. There is no valid cross-machine
   time conversion when a virtual CPU omits its reference oscillator. */
static double hx_cycle_mhz(void){
    unsigned a=0,b,c=0,d;
    __asm__ volatile("cpuid":"+a"(a),"=b"(b),"+c"(c),"=d"(d));
    if(a<21)return 0;
    a=21;c=0;
    __asm__ volatile("cpuid":"+a"(a),"=b"(b),"+c"(c),"=d"(d));
    return a&&b&&c?(double)b*c/a/1e6:0;
}
static void hx_code(HJson code){
    HBOOL(code,"enabled",w->code_on);
    unsigned count=w->runs;
    if(hj_web)HUINT(code,"runs",count);
    HJson rows=HARR(code,hj_web?"history":"runs");
    unsigned n=hj_len(rows,min(40,w->runs),40);if(hj_in)w->runs=n;
    double mhz=n&&!hj_in?hx_cycle_mhz():0;
    for(unsigned i=0;i<n&&!hj_bad;i++){
        unsigned k=(w->runs-n+i)%40;
        CodeResult *r=w->code+k;Timing *t=w->log.timing+k;
        HJson row=HOBJ(rows,0);
        unsigned kind=HCHOICE(row,"template",r->kind,templates);
        if(hj_in)r->kind=kind;
        HUINT(row,"size",r->n);if(!RANGE(r->n,8,4096))hj_bad=1;
        unsigned reps=t->external?t->reps:r->n<=1024?20:5,equal=t->external?t->equivalent:1;
        HUINT(row,"repetitions",reps);HBOOL(row,"equivalent",equal);
        double ms[2];
        for(unsigned alt=0;alt<2;alt++){
            ms[alt]=t->external?t->ms[alt]:mhz?r->elapsed[alt]/mhz/1000.:0;
            hx_decimal(HGET(row,alt?"candidate_ms":"baseline_ms"),ms+alt,1000000);
            if(!RANGE(ms[alt],0,1e9))hj_bad=1;
        }
        if(hj_in){
            t->reps=reps;t->equivalent=equal;
            HJson wall=HGET(row,"wall_ms");
            if(wall.e>wall.p){t->has_wall=1;hx_decimal(wall,&t->wall,1000000);}
            HJson native=HGET(row,"mc8_tsc");
            if(native.e>native.p){
                HJson values=hj_inside(native,'[');
                for(unsigned a=0;a<3;a++){
                    double v=hj_number(HGET(values,0),0,0);
                    if(!RANGE(v,0,9007199254740991.)){hj_bad=1;return;}
                    if(a<2)r->elapsed[a]=(uint64_t)v;else r->value=(uint64_t)v;
                }
                hj_done(values);
            }else{
                t->external=1;
                for(unsigned a=0;a<2;a++){
                    t->ms[a]=ms[a];
                    if(!hj_bad)r->elapsed[a]=(uint64_t)(ms[a]*1e6+.5);
                }
            }
        }else if(t->external){
            if(t->has_wall)hx_decimal(HGET(row,"wall_ms"),&t->wall,1000000);
        }else{
            HGET(row,"mc8_tsc");hj_put('[');hj_uint(r->elapsed[0]);hj_put(',');
            hj_uint(r->elapsed[1]);hj_put(',');hj_uint(r->value);hj_put(']');
            HGET(row,"mc8_clock_known");hj_txt(mhz?"true":"false");
        }
        hj_put('}');
    }
    if(hj_web&&hj_in){
        if(count<n||(count>n&&n!=40))hj_bad=1;
        else if(count>n){ /* data is chronological. Restore its ring phase. */
            CodeResult tmp[40];Timing times[40];
            for(unsigned i=0;i<n;i++){tmp[i]=w->code[i];times[i]=w->log.timing[i];}
            for(unsigned i=0;i<n;i++){unsigned k=(count-n+i)%40;w->code[k]=tmp[i];w->log.timing[k]=times[i];}
            w->runs=count;
        }
    }
    hj_done(rows);hj_put('}');
}
#undef HNOTE
