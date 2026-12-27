/* 120 real-time observations, 30 findings, 10,000 half-rate samples. */
static const char *const findings[]={
    "Population extinct. Inspect food supply.",
    "All bonds lost. Check chemistry and heat.",
    "Bond count changed sharply.",
    "Population approaching capacity.",
    "Rapid population decline.",
    "Elevated collision activity.",
    "Quantum norm drift. Check amplitudes.",
    "Center of mass shifted."
};
static void alert(unsigned id){
    finding_record(w->flags%30,id);w->alerts[w->flags%30]=id;w->when[w->flags++%30]=w->tick;
}
static void measure(int record){
    double energy=0;
    for(unsigned j=0;j<w->n;j++){
        Body *b=w->body+j;energy+=.5*b->mass*(sq(b->v[0])+sq(b->v[1])+sq(b->v[2]));
    }
    double extra=0,thermal=0;
    if(w->mode){
        extra=chemical_energy();
        for(unsigned i=0;i<w->n;i++)thermal+=w->body[i].mass*w->body[i].heat;
    }
    Metric row={w->tick,w->living,w->nb,w->collisions,w->births,w->deaths,w->food,w->mutations,energy+w->potential+thermal*.015+extra};
    if(record){
        unsigned i=w->samples++%HIST;
        w->kinetic[i]=energy;w->population[i]=w->living;w->history[i]=row;
    }
    if(!w->monitor||!w->tick)return;
    unsigned n=w->seen;
    Metric *prev=&w->recent[(n+119)%120];
    w->recent[w->seen++%120]=row;
    double norm=0;for(unsigned i=0;i<sizeq();i++)norm+=prob(i);
    w->log.detail[n%120]=(Observation){w->decisions,w->dim,0,root(norm)};
    if(__builtin_fabs(norm-1)>.00001)alert(6);
    if(!n)return;
    if(!row.living&&prev->living)alert(0);
    if(!row.links&&prev->links>=8)alert(1);
    if(w->tick%24==0&&n>=23){
        double center=0,var=0;
        for(unsigned i=1;i<=23;i++)center+=w->recent[(n-i)%120].links/23.;
        for(unsigned i=1;i<=23;i++)var+=sq(w->recent[(n-i)%120].links-center)/23.;
        if(__builtin_fabs(row.links-center)>max(8,3*root(var)))alert(2);
        double c[3]={0},mass=0;
        for(unsigned i=0;i<w->n;i++){Body *b=w->body+i;mass+=b->mass;AX c[k]+=b->mass*b->p[k];}
        if(w->mode&&root(sq(c[0])+sq(c[1])+sq(c[2]))>.4*mass)alert(7);
    }
    if(prev->living<.94*capacity()&&row.living>=.94*capacity())alert(3);
    if(w->tick%40==0&&n>=19){
        Metric *a=&w->recent[(n-19)%120];
        if(row.living&&row.living<.65*a->living)alert(4);
        if(row.collisions-a->collisions>100)alert(5);
    }
}
typedef struct {double slope,fit,prediction,residual;} Fit;
static double nearest(double value){
    if(__builtin_fabs(value)>=4503599627370496.)return value;
    int64_t n=(int64_t)value;
    double f=__builtin_fabs(value-n);
    return n+((f>.5||(f==.5&&(n&1)))?(value<0?-1:1):0);
}
/* V14 intelligence.trends. Fit on the actual observed ticks. A paused
   observer has gaps. A missing energy value is excluded from its series. */
static int trend(int key,Fit *out){
    unsigned n=min(60,w->seen),used=0;
    double mx=0,my=0,x[60],y[60],xx=0,xy=0,var=0,res=0;
    for(unsigned j=0;j<n;j++){
        unsigned i=(w->seen-n+j)%120;
        const Metric *m=&w->recent[i];
        if(key==2&&(w->log.detail[i].missing&1))continue;
        x[used]=m->tick;y[used]=key==0?m->links:key==1?m->living:nearest(m->energy*1e7)/1e7;
        mx+=x[used];my+=y[used];used++;
    }
    if(used<8)return 0;
    mx/=used;my/=used;
    for(unsigned j=0;j<used;j++){
        xx+=sq(x[j]-mx);xy+=(x[j]-mx)*(y[j]-my);var+=sq(y[j]-my);
    }
    if(!xx)return 0;
    out->slope=xy/xx;
    for(unsigned j=0;j<used;j++)res+=sq(y[j]-my-out->slope*(x[j]-mx));
    out->fit=var?max(0,1-res/var):1;out->residual=root(res/used);
    double predicted=my+out->slope*(w->recent[(w->seen-1)%120].tick+12.-mx);
    out->prediction=key==2?predicted:max(0,nearest(predicted));return 1;
}
static void forecast(void){
    if(w->seen<8){print("Collect 8 ticks for forecasts.\n");return;}
    static const char *const titles[]={"Bonds ","Life ","Energy "};
    print("12-tick forecast and fit\n");
    for(int k=0;k<3;k++){
        Fit fit;if(!trend(k,&fit))continue;
        real(titles[k],fit.prediction);real("  R2 ",fit.fit);
        real("  Slope ",fit.slope);real("  Residual ",fit.residual);nl();
    }
}
static void show_reading(unsigned back){
    const Metric *m=w->history+(w->samples-1-back)%HIST;
    num("Sample tick ",m->tick);num("  Population ",m->living);num("  Bonds ",m->links);nl();
    num("Collisions ",m->collisions);real("  Total energy ",m->energy);nl();
    num("Births ",m->births);num("  Deaths ",m->deaths);num("  Food ",m->food);num("  Mutations ",m->mutations);nl();
}
static int intel(const char *op){
    if(toggle(op)>=0)w->monitor=toggle(op);
    else if(EQ(op,"reset"))w->log.warnings=w->flags=w->seen=0;
    else if(EQ(op,"analyze")){w->view=TREND;forecast();return 1;}
    else if(!EQ(op,"report")&&!EQ(op,"status"))return 0;
    print(w->monitor?"Watching":"Idle");num("  Observed ",w->seen);num("  Findings ",w->flags);num("  Alerts ",w->log.warnings);nl();
    if(EQ(op,"report"))for(unsigned i=min(30,w->flags);i;i--){
        unsigned j=(w->flags-i)%30;num("Tick ",w->when[j]);print("  ");Finding *f=w->log.finding+j;
        if(f->title[0]){
            journal_print(f->severity);print("  ");journal_print(f->title);nl();journal_print(f->advice);
        }else print(findings[w->alerts[j]]);
        nl();
    }
    return 1;
}
#include "blob.h"
#define report archive.report
static unsigned here;
static void out(char c){if(here<sizeof report)report[here++]=c;}
static void word(const char *s){while(*s)out(*s++);}
static void digits(uint64_t v){
    char a[24];unsigned i=0;
    do{a[i++]='0'+v%10;v/=10;}while(v);
    while(i)out(a[--i]);
}
static void fixed(double f){
    if(f<0){out('-');f=-f;}
    if(!(f<1e12)){word("null");return;}
    uint64_t q=f*1e6+.5;
    digits(q/1000000);q%=1000000;
    if(q)out('.');
    for(unsigned n=100000;n&&q;n/=10){out('0'+q/n);q%=n;}
}
static int export_rows(char **a,int n){
    if(n<2||n>4||!ram_path(a[1])||ram_index(a[1])>=0)return 0;
    int json=EQ(a[0],"frame"),count=n>=3?integer(a[2]):(json?16:50),skip=n==4?integer(a[3]):0;
    if(n>=3&&EQ(a[2],"all"))count=json?BODIES:HIST;
    if(!RANGE(count,1,json?BODIES:HIST)||skip<0)return 0;
    unsigned size=json?w->n:min(HIST,w->samples);
    if((unsigned)skip>=size)return 0;
    unsigned rows=min(count,size-skip);here=0;
    if(json){
        word("{\"mode\":\"");word(modes[w->mode]);word("\",\"tick\":");digits(w->tick);
        word(",\"seed\":");digits(w->seed);word(",\"particles\":[");
        for(unsigned i=0;i<rows;i++){
            Body *b=w->body+i+skip;
            if(i)out(',');
            word("{\"id\":");digits(i+skip);word(",\"element\":\"");word(elements[b->sym]);word("\",\"m\":");fixed(b->mass);
            word(",\"p\":[");AX {if(k)out(',');fixed(b->p[k]);}
            word("],\"v\":[");AX {if(k)out(',');fixed(b->v[k]);}
            word("],\"q\":");fixed(b->q);word(",\"heat\":");fixed(b->heat);out('}');
        }
        word("]}\n");
    }else{
        word("tick,energy,population,births,deaths,food,mutations,bonds,collisions\n");
        for(unsigned i=0;i<rows;i++){
            Metric *m=&w->history[(w->samples-skip-rows+i)%HIST];
            digits(m->tick);out(',');fixed(m->energy);
            unsigned cols[]={m->living,m->births,m->deaths,m->food,m->mutations,m->links,m->collisions};
            for(int j=0;j<7;j++){out(',');digits(cols[j]);}
            out('\n');
        }
    }
    if(here>=sizeof report)return 0;
    if(here>=MC_DATA){
        if(mc_blob_write(a[1],(const uint8_t *)report,here)<0)return 0;
        num("Rows saved ",rows);num("  Parts ",(here+MC_DATA-1)/MC_DATA);nl();return 1;
    }
    ram_touch(a[1]);int ix=ram_index(a[1]);if(ix<0)return 0;
    copy(ramfiles[ix].data,report,here);ramfiles[ix].length=here;ramfiles[ix].data[here]=0;
    num("Rows saved ",rows);nl();return 1;
}

#undef report
