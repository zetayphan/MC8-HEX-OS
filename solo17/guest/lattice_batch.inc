static void record_measurement(Series *s,unsigned a,uint64_t ticks){
    const HexState *f=&apps[a].view.s;
    if(s->n==M_LOG){s->n--;s->head=(s->head+1)%M_LOG;}
    Measurement *m=measurement_at(s,s->n++);
    m->stamp=ticks*10;m->tick=f->tick;m->checksum=f->checksum;m->d=f->dimension;
    totals(f,m->rgb);
    Sample info={0};grid_entropy(&info,f);
    m->metric[0]=info.unique;m->metric[1]=m->metric[2]=0;
    for(unsigned i=1;i<f->count;i++){
        unsigned x=f->cells[i],y=f->cells[i-1];
        m->metric[1]+=x!=y;
        for(unsigned k=0;k<3;k++,x>>=8,y>>=8)m->metric[2]+=absd(x&255,y&255);
    }
}
static unsigned rgb_error(const Measurement *x,const Measurement *y){
    unsigned e=0;
    for(unsigned j=0;j<3;j++)e+=absd(x->rgb[j],y->rgb[j]);
    return e;
}
static void describe_batch(Series *s){
    if(!s->n){print("No samples\n");return;}
    unsigned stable=0,turns[3]={0},repeated=0;
    int last[3]={0};
    uint64_t e=0;
    for(unsigned j=1;j<s->n;j++){
        Measurement *x=measurement_at(s,j-1),*y=measurement_at(s,j);
        unsigned delta=rgb_error(x,y);e+=delta;stable+=delta==0;
        for(unsigned i=0;i<3;i++){
            int d=(int)y->metric[i]-(int)x->metric[i];
            turns[i]+=(int64_t)last[i]*d<0;last[i]=d;
        }
        for(unsigned k=0;k<j;k++){
            Measurement *m=measurement_at(s,k);
            if(m->metric[0]==y->metric[0]&&m->metric[1]==y->metric[1]&&m->metric[2]==y->metric[2]){
                repeated++;break;
            }
        }
    }
    num("Samples ",s->n);num("   RGB stable ",stable);num("/",s->n-1);
    num("\nRGB L1 error ",e);num("\nRepeated signatures ",repeated);
    print("\nStart / end / reversals\n");
    const char *labels[]={"Colors ","Changes ","Gradient "};
    for(unsigned k=0;k<3;k++){
        num(labels[k],measurement_at(s,0)->metric[k]);num(" / ",measurement_at(s,s->n-1)->metric[k]);
        num(" / ",turns[k]);nl();
    }
}
static int confirms(unsigned metric,unsigned rule,Measurement *x,Measurement *y){
    if(!metric)return !rgb_error(x,y);
    unsigned before=x->metric[metric-1],after=y->metric[metric-1];
    return !rule?after==before:rule==1?after>=before:after<=before;
}
static unsigned matches_rule(Series *s,unsigned metric,unsigned rule){
    unsigned matches=0;
    for(unsigned i=1;i<s->n;i++)matches+=confirms(metric,rule,measurement_at(s,i-1),measurement_at(s,i));
    return matches;
}
static void test_batches(Series *train,Series *validation){
    if(train->n<2||validation->n<2){print("Both runs need at least 2 rows\n");return;}
    const char *metrics[]={"RGB","Colors","Transitions","Gradient"};
    const char *rules[]={" stable"," nondecreasing"," nonincreasing"};
    unsigned tests=0;
    for(unsigned k=0;k<4;k++)for(unsigned j=0;j<(k?3u:1u);j++){
        if(matches_rule(train,k,j)!=train->n-1)continue;
        tests++;
        unsigned n=validation->n-1,passed=matches_rule(validation,k,j);
        print(metrics[k]);print(rules[j]);num("\nHeld out ",passed);num("/",n);
        double p=(double)passed/n,z=1.96,d=1+z*z/n,center=(p+z*z/(2*n))/d;
        double q=p*(1-p)/n+z*z/(4*n*n),root=1;
        for(unsigned r=0;r<20;r++)root=(root+q/root)*.5;
        double margin=z*root/d;
        print("\nWilson 95% ");fixed5((unsigned)((center>margin?center-margin:0)*1e5+.5),0);
        print(" - ");fixed5((unsigned)((center+margin)*1e5+.5),0);nl();
        break;
    }
    if(!tests)print("No supported training patterns\n");
}
static int measure_cmd(unsigned a,char **v,unsigned n){
    Acquisition *r=&acquisitions[a==LS_LAB];unsigned x=0,y=0;
    const char *op=v[0];
    if(str_eq(op,"observe")){
        if(n==2&&str_eq(v[1],"stop"))r->interval=0;
        else if(n==2&&str_eq(v[1],"clear")){r->interval=r->log.n=r->log.head=0;}
        else if(n==2&&parse(v[1],10,3600000,&x)&&x>=200){
            r->observed=timer_ticks;r->interval=(x+9)/10;
            record_measurement(&r->log,a,r->observed);
        }else if(n==1)record_measurement(&r->log,a,timer_ticks);
        else {print("observe 200..3600000 ms | stop\n");return 1;}
        num("Log rows ",r->log.n);num("   Interval ms ",10*r->interval);nl();return 1;
    }
    if(str_eq(op,"batchrun")){
        if(n==2&&str_eq(v[1],"stop")){r->remaining=0;print("Batch stopped\n");return 1;}
        if(r->remaining){print("Batch in progress\n");return 1;}
        if(n<2||n>3||!parse(v[1],10,M_LOG-1,&x)||!x||(n==3&&!parse(v[2],10,10000,&y))){
            print("batchrun 1..999 [delay ms]\n");return 1;
        }
        before(&apps[a]);
        for(unsigned k=M_BATCHES-1;k;k--)r->sets[k]=r->sets[k-1];
        if(r->count<M_BATCHES)r->count++;
        r->sets[0].head=r->sets[0].n=0;
        r->last=timer_ticks;r->remaining=x;r->delay=(y+9)/10;
        record_measurement(&r->sets[0],a,r->last);
        num("Started batch. Steps ",x);nl();return 1;
    }
    if(str_eq(op,"batches")){
        num("Remaining ",r->remaining);num("  Log rows ",r->log.n);nl();
        for(unsigned j=0;j<r->count;j++){num("Batch ",j+1);num("  Rows ",r->sets[j].n);nl();}
        print("discovery 1 / hypotheses 2 1\n");return 1;
    }
    if(str_eq(op,"hypotheses")&&n==3){
        if(!parse(v[1],10,r->count,&x)||!x||!parse(v[2],10,r->count,&y)||!y||x==y)
            print("Select distinct saved batches\n");
        else test_batches(&r->sets[x-1],&r->sets[y-1]);
        return 1;
    }
    if((str_eq(op,"discovery")&&n==2)||(str_eq(op,"batchcsv")&&n==3)){
        if(!parse(v[1],10,r->count,&x)){print("Use 0 for log, 1..3 for batch\n");return 1;}
        Series *s=x?&r->sets[x-1]:&r->log;
        if(n==2)describe_batch(s);
        else{
            doc_reset();emit_string("time_ms,tick,checksum,dimension,cells,r,g,b,distinct,transitions,gradient\n");
            for(unsigned j=0;j<s->n;j++)emit_measurement(measurement_at(s,j),1);
            doc_save(v[2]);
        }
        return 1;
    }
    return 0;
}
