/* HX12 authenticated JSON interchange with the supplied Omniverse X V14.
   Key bytes are read only from an explicit local file. The envelope is
   authenticated before running the JSON scanner. All input goes to staging. */
#include "blob.h"
#include "lattice_hash.h"
static const char hx_prefix[]="{\"hmac_sha256\":\"";
static const char hx_divider[]="\",\n\"checkpoint\":";
enum {HX_OFF=sizeof hx_prefix+sizeof hx_divider+62};
static void hx_hmac(char signature[65],const uint8_t *key,unsigned bytes){
    char inner[65],outer[96];uint8_t *pad=archive.data+HX_OFF-64;
    for(unsigned i=0;i<64;i++){
        unsigned v=i<32?key[i]:0;
        pad[i]=v^0x36;outer[i]=v^0x5c;
    }
    lab_digest(inner,(char *)pad,bytes+64);
    for(unsigned i=0;i<32;i++){
        int a=inner[2*i],b=inner[2*i+1];
        outer[64+i]=16*(a>='a'?a-'a'+10:a-'0')+(b>='a'?b-'a'+10:b-'0');
    }
    lab_digest(signature,outer,96);
    for(unsigned i=0;i<64;i++)((volatile uint8_t *)pad)[i]=0;
    for(unsigned i=0;i<96;i++)((volatile char *)outer)[i]=0;
}
static int hx_same(const char *a,const char *b,unsigned n){
    unsigned mismatch=0;
    for(unsigned i=0;i<n;i++)mismatch|=(unsigned char)a[i]^(unsigned char)b[i];
    return !mismatch;
}
static int hj_in,hj_bad,hj_web;
static unsigned hj_at;
typedef struct {const char *p,*e;} HJson;
static const HJson hj_none={"",""};
static void hj_put(char c){
    if(hj_in)return;
    if(hj_at<sizeof archive.data)archive.data[hj_at++]=c;
    else hj_bad=1;
}
static void hj_txt(const char *s){if(!hj_in)while(*s)hj_put(*s++);}
static void hj_quote(const char *s){hj_put('"');hj_txt(s);hj_put('"');}
static void hj_uint(uint64_t n){
    char buf[22];int i=0;
    do{buf[i++]='0'+n%10;n/=10;}while(n);
    while(i)hj_put(buf[--i]);
}
static void hj_float(double x){
    if(!(x>-1e100&&x<1e100)){hj_bad=1;return;}
    if(x<0){hj_put('-');x=-x;}
    if(x==(uint64_t)min(x,1e17)){hj_uint(x);return;}
    int e=0;
    while(x<1){x*=10;e--;}
    while(x>=10){x*=.1;e++;}
    uint64_t m=(uint64_t)(x*1e15+.5);
    if(m>=10000000000000000ULL){m/=10;e++;}
    hj_put('0'+m/1000000000000000ULL);m%=1000000000000000ULL;
    if(m)hj_put('.');
    for(uint64_t k=100000000000000ULL;m;k/=10){hj_put('0'+m/k);m%=k;}
    if(e){hj_put('e');if(e<0){hj_put('-');e=-e;}hj_uint(e);}
}
static int hj_is(HJson j,const char *s){
    while(j.p<j.e&&*s&&*j.p==*s){j.p++;s++;}
    return j.p==j.e&&!*s;
}
static int hj_str(HJson j,const char *s){
    return j.e-j.p>=2&&*j.p=='"'&&j.e[-1]=='"'&&hj_is((HJson){j.p+1,j.e-1},s);
}
/* Compact, bounded scanner for the Python separators=(',', ':') encoding. */
static HJson hj_next(HJson *j){
    const char *s=j->p,*p=s;
    char close[40];int in=0,d=0;
    if(p==j->e){hj_bad=1;return hj_none;}
    while(p<j->e){
        char c=*p;
        if(in){
            if(c=='\\'){if(++p==j->e)break;}
            else if(c=='"')in=0;
        }else if(c=='"')in=1;
        else if(c=='['||c=='{'){
            if(d==40)break;
            close[d++]=c=='['?']':'}';
        }else if(c==']'||c=='}'){
            if(!d||close[--d]!=c){hj_bad=1;break;}
        }else if(!d&&(c==','||c==':'))break;
        p++;
    }
    if(in||d||s==p||p>j->e){hj_bad=1;j->p=j->e;return hj_none;}
    j->p=p<j->e?p+1:p;
    if(j->p==j->e&&p<j->e)hj_bad=1;
    return (HJson){s,p};
}
static HJson hj_get(HJson *j,const char *key){
    if(!hj_in){
        if(hj_at>HX_OFF&&hj_at<=sizeof archive.data&&archive.data[hj_at-1]!='{'&&archive.data[hj_at-1]!='[')hj_put(',');
        if(key){hj_quote(key);hj_put(':');}
        return hj_none;
    }
    if(!key)return hj_next(j);
    HJson it=*j;
    while(it.p<it.e&&!hj_bad){
        HJson k=hj_next(&it);
        if(it.p==it.e||it.p[-1]!=':'){hj_bad=1;break;}
        HJson v=hj_next(&it);if(hj_str(k,key))return v;
    }
    return hj_none;
}
static HJson hj_inside(HJson j,char c){
    if(!hj_in){hj_put(c);return hj_none;}
    if(j.e-j.p<2||*j.p!=c||j.e[-1]!=(c=='['?']':'}')){hj_bad=1;return hj_none;}
    return (HJson){j.p+1,j.e-1};
}
static void hj_done(HJson j){if(hj_in&&j.p!=j.e)hj_bad=1;hj_put(']');}
static unsigned hj_len(HJson j,unsigned n,unsigned cap){
    if(hj_in){n=0;while(j.p<j.e&&!hj_bad&&n<=cap){hj_next(&j);n++;}}
    if(n>cap){hj_bad=1;return 0;}
    return n;
}
static double hj_number(HJson j,double def,int integer_only){
    if(!hj_in){if(integer_only)hj_uint((unsigned)def);else hj_float(def);return def;}
    int sign=1,dot=0,digits=0,e=0;double f=0;
    if(j.p<j.e&&*j.p=='-'){sign=-1;j.p++;}
    while(j.p<j.e){
        char c=*j.p++;
        if(c=='.'&&!integer_only&&digits&&!dot){dot=1;continue;}
        if((c=='e'||c=='E')&&!integer_only&&digits){
            int sig=1,u=0;
            if(j.p<j.e&&(*j.p=='-'||*j.p=='+'))sig=*j.p++=='-'?-1:1;
            if(j.p==j.e)hj_bad=1;
            while(j.p<j.e){
                c=*j.p++;
                if(c<'0'||c>'9'||u>350){hj_bad=1;return 0;}
                u=u*10+c-'0';
            }
            e+=sig*u;break;
        }
        if(c<'0'||c>'9'||digits>=45){hj_bad=1;return 0;}
        f=f*10+c-'0';digits++;e-=dot;
    }
    if(!digits||e< -350||e>100){hj_bad=1;return 0;}
    while(e>0){f*=10;e--;}
    while(e<0){f/=10;e++;}
    f*=sign;
    if(!RANGE(f,-1e33,1e33)||(integer_only&&!RANGE(f,0,4294967295.))){hj_bad=1;return 0;}
    return f;
}
static int hj_flag(HJson j,int def){
    if(!hj_in){hj_txt(def?"true":"false");return def;}
    if(hj_is(j,"true"))return 1;
    if(!hj_is(j,"false"))hj_bad=1;
    return 0;
}
static int hj_enum(HJson j,int def,const char *const *words,unsigned n){
    if(!hj_in){if((unsigned)def>=n){hj_bad=1;return 0;}hj_quote(words[def]);return def;}
    for(unsigned i=0;i<n;i++)if(hj_str(j,words[i]))return i;
    hj_bad=1;return 0;
}
#define HGET(j,k) hj_get(&(j),k)
#define HOBJ(j,k) hj_inside(HGET(j,k),'{')
#define HARR(j,k) hj_inside(HGET(j,k),'[')
#define HNUM(j,k,v) do{double z_=hj_number(HGET(j,k),(v),0);if(hj_in)(v)=z_;}while(0)
#define HUINT(j,k,v) do{unsigned z_=hj_number(HGET(j,k),(v),1);if(hj_in)(v)=z_;}while(0)
#define HBOOL(j,k,v) do{int z_=hj_flag(HGET(j,k),(v));if(hj_in)(v)=z_;}while(0)
#define HVEC(j,k,v) do{HJson arr_=HARR(j,k);for(int ix_=0;ix_<3;ix_++)HNUM(arr_,0,(v)[ix_]);hj_done(arr_);}while(0)
#define HCONST(j,k,x) do{if(!hj_in){HGET(j,k);hj_txt(x);}}while(0)
#define HCHOICE(j,k,v,list) hj_enum(HGET(j,k),v,list,LEN(list))
static void hx_rng(HJson j,Rng *r){
    if(hj_web){
        HJson rng=HOBJ(j,"rng"),state=HARR(rng,"a");
        for(unsigned i=0;i<624;i++)HUINT(state,0,r->v[i]);
        hj_done(state);
        HUINT(rng,"index",r->k);
        HJson spare=HGET(rng,"spare");
        if(hj_in)r->spare=!hj_is(spare,"null");
        if(r->spare){double x=hj_number(spare,r->cached,0);if(hj_in)r->cached=x;}
        else hj_txt("null");
        hj_put('}');return;
    }
    HJson a=HARR(j,"rng");unsigned version=3;HUINT(a,0,version);if(version!=3)hj_bad=1;
    HJson state=HARR(a,0);
    for(unsigned i=0;i<624;i++)HUINT(state,0,r->v[i]);
    HUINT(state,0,r->k);hj_done(state);
    HJson spare=HGET(a,0);
    if(hj_in)r->spare=!hj_is(spare,"null");
    if(r->spare){double value=hj_number(spare,r->cached,0);if(hj_in)r->cached=value;}
    else hj_txt("null");
    hj_done(a);
}
static void hx_agent(HJson j,Agent *a){
    HUINT(j,"id",a->id);HUINT(j,"age",a->age);HUINT(j,"generation",a->gen);
    HNUM(j,"energy",a->energy);HVEC(j,"p",a->p);
    if(hj_in&&a->id>=w->next)hj_bad=1;
    Sensor *trace=w->extra.sensor+(a-w->agent);HUINT(j,"particle",trace->site);
    char hex[5]={0};for(int i=0;i<4;i++)hex[i]="0123456789ABCDEF"[a->id>>(12-i*4)&15];
    HJson hx=HGET(j,"hex");if(hj_in&&!hj_str(hx,hex)&&w->mode)hj_bad=1;hj_quote(hex);
    HVEC(j,"last_action",trace->action);
    double speed=limit(a->speed,.1,2),sense=limit(a->sense,.04,.5);
    HNUM(j,"speed",speed);HNUM(j,"sense",sense);
    if(hj_in){a->speed=speed;a->sense=sense;a->parent=~0u;a->founder=a->id;a->learning=.55;a->retention=.65;}
    if(w->mode){
        HUINT(j,"founder",a->founder);HUINT(j,"meals",a->meals);HNUM(j,"baseline",a->baseline);HNUM(j,"reward",a->reward);
        HJson parent=HGET(j,"parent");
        if(hj_in?!hj_is(parent,"null"):a->parent!=~0u){
            unsigned p=hj_number(parent,a->parent,1);
            if(hj_in)a->parent=p;
            if(p>=a->id||p<a->founder)hj_bad=1;
        }else hj_txt("null");
        HVEC(j,"memory",a->memory);
        HJson observation=HGET(j,"observation");
        if(hj_in)trace->observed=!hj_is(observation,"null");
        if(trace->observed){
            HJson row=hj_inside(observation,'[');
            for(int i=0;i<6;i++)HNUM(row,0,trace->obs[i]);
            hj_done(row);
        }else hj_txt("null");
        HJson dna=HOBJ(j,"dna");
        static const char *const dna_keys[]={"speed","sense","niche","retention","learning"};
        for(unsigned k=0;k<5;k++){
            double v=limit(a->dna[k],tlo[k],thi[k]);HNUM(dna,dna_keys[k],v);
            if(hj_in){if((k==0&&v!=speed)||(k==1&&v!=sense))hj_bad=1;a->dna[k]=v;}
        }
        hj_put('}');
    }
    HJson brain=HOBJ(j,"brain");
    if(hj_in){
        a->width=hj_len(HARR(brain,"w1"),0,16);
        HJson mid=HGET(brain,"mid");a->depth=1+(mid.e>mid.p);
    }
    if(a->width<4||a->width>16||a->width%4||(!w->mode&&(a->width!=8||a->depth!=1))){hj_bad=1;return;}
    Layer rows[3];layout(a->width,a->depth,rows);
    for(int k=0;k<3;k++)if(rows[k].rows){
        HJson table=HARR(brain,k==0?"w1":k==1?"mid":"w2");
        for(int r=0;r<rows[k].rows;r++){
            HJson row=HARR(table,0);
            for(int i=0;i<=rows[k].cols;i++)HNUM(row,0,a->weights[rows[k].offset+r*(rows[k].cols+1)+i]);
            hj_done(row);
        }
        hj_done(table);
    }
    hj_put('}');hj_put('}');
}
static void hx_world(HJson j){
    HUINT(j,"tick",w->tick);HUINT(j,"seed",w->seed);
    HBOOL(j,"enabled",w->active);HBOOL(j,"physics",w->physics);HBOOL(j,"chemistry",w->chem);
    HBOOL(j,"confinement",w->confine);HBOOL(j,"evolution",w->life);HBOOL(j,"neural",w->neural);
    HUINT(j,"max_organisms",w->cap);HUINT(j,"next_organism_id",w->next);
    HUINT(j,"births",w->births);HUINT(j,"deaths",w->deaths);HUINT(j,"food_eaten",w->food);
    HUINT(j,"neural_decisions",w->decisions);HUINT(j,"neural_mutations",w->mutations);
    HUINT(j,"collisions",w->collisions);HUINT(j,"reactions",w->reactions);
    HUINT(j,"bond_breaks",w->extra.broken);
    HVEC(j,"initial_momentum",w->study.initial_momentum);
    HNUM(j,"reproduction_threshold",w->study.reproduction_threshold);
    HNUM(j,"bond_break",w->study.bond_break);
    for(int i=0;i<8;i++)HNUM(j,i==0?"G":i==MUT?"neural_mutation":params[i],w->param[i]);
    if(hj_in){HJson mode=HGET(j,"mode");w->mode=mode.p==mode.e?0:hj_enum(mode,0,modes,3);}
    else if(w->mode||hj_web){HGET(j,"mode");hj_quote(modes[w->mode]);}
    if(w->mode){
        HJson m=HOBJ(j,"matter");
        for(int i=8;i<11;i++)HNUM(m,params[i],w->param[i]);
        HBOOL(m,"reactor",w->reactor);HBOOL(m,"catalyst",w->catalyst);HBOOL(m,"crowded",w->crowded);
        HUINT(m,"precision",w->precision);HUINT(m,"exchanges",w->exchanges);HUINT(m,"batches",w->batches);
        static const char *const changes[]={"","O2 + H2 \\u2192 2 OH","2 OH + H2 \\u2192 2 H2O"};
        unsigned stage=HCHOICE(m,"last_exchange",w->scene.last_exchange,changes);
        if(hj_in)w->scene.last_exchange=stage;
        hj_put('}');
        HJson l=HOBJ(j,"life");
        HNUM(l,"climate",w->climate);HUINT(l,"recovery",w->recovery);HBOOL(l,"adaptive",w->adaptive);
        HUINT(l,"shifts",w->shifts);HUINT(l,"updates",w->updates);HJson selected=HGET(l,"selected");
        if(hj_in?!hj_is(selected,"null"):w->chosen<w->next){
            unsigned chosen=hj_number(selected,w->chosen,1);if(chosen>=w->next)hj_bad=1;
            if(hj_in)w->chosen=chosen;
        }else hj_txt("null");
        HJson loss=HARR(l,"losses");AX HUINT(loss,0,w->losses[k]);hj_done(loss);hj_put('}');
    }
    HJson particles=HARR(j,"particles");
    unsigned n=hj_len(particles,w->n,BODIES);
    if(hj_in)w->n=n;
    if(!w->mode&&n!=256){hj_bad=1;return;}
    for(unsigned i=0;i<n&&!hj_bad;i++){
        Body *b=w->body+i;HJson p=HOBJ(particles,0);
        unsigned id=i;HUINT(p,"id",id);if(id!=i)hj_bad=1;
        HVEC(p,"p",b->p);HVEC(p,"v",b->v);HNUM(p,"m",b->mass);
        if(w->mode){HNUM(p,"heat",b->heat);HNUM(p,"q",b->q);}
        HJson el=HGET(p,"element");
        if(hj_in){
            char symbol[3]={0};
            if(el.e-el.p<3||el.e-el.p>4){hj_bad=1;return;}
            symbol[0]=el.p[1]+32;if(el.e-el.p==4)symbol[1]=el.p[2];
            int s=FIND(symbol,elements);if(s<0){hj_bad=1;return;}b->sym=s;
        }else{
            char symbol[]={elements[b->sym][0]-32,elements[b->sym][1],0};hj_quote(symbol);
        }
        hj_put('}');
    }
    hj_done(particles);
    HJson links=HARR(j,"bonds");
    unsigned nb=hj_len(links,w->nb,BONDS);
    if(hj_in)w->nb=nb;
    static uint8_t degrees[BODIES];static uint16_t peers[BODIES][4];clear(degrees,n);
    for(unsigned i=0;i<nb&&!hj_bad;i++){
        HJson pair=HARR(links,0);unsigned x=w->links[i].a,y=w->links[i].b;
        HUINT(pair,0,x);HUINT(pair,0,y);hj_done(pair);
        if(x>=y||y>=n||++degrees[x]>valence[w->body[x].sym]||++degrees[y]>valence[w->body[y].sym]){hj_bad=1;return;}
        if(hj_in){
            for(unsigned t=0;t+1<degrees[x];t++)if(peers[x][t]==y){hj_bad=1;return;}
            peers[x][degrees[x]-1]=y;peers[y][degrees[y]-1]=x;
            w->links[i]=(Pair){x,y};
        }
    }
    hj_done(links);
    HJson food=HARR(j,"resources");
    for(unsigned i=0;i<RESOURCES;i++){
        HJson r=HOBJ(food,0);HVEC(r,"p",w->source[i]);HNUM(r,"value",w->extra.resources[i]);
        if(w->mode)HUINT(r,"ready",w->ready[i]);
        hj_put('}');
    }
    hj_done(food);
    HJson agents=HARR(j,"organisms");unsigned count=hj_len(agents,w->living,AGENTS);if(hj_in)w->living=count;
    for(unsigned i=0;i<count&&!hj_bad;i++){
        hx_agent(HOBJ(agents,0),w->agent+i);
        for(unsigned k=0;k<i;k++)if(w->agent[k].id==w->agent[i].id)hj_bad=1;
    }
    hj_done(agents);hx_rng(j,&w->rng);hj_put('}');
}
#include "omni_hx_log.inc"
static void hx_quantum(HJson j){
    HUINT(j,"n",w->bits);HBOOL(j,"enabled",w->qauto);HUINT(j,"gates",w->applied);
    HUINT(j,"measurements",w->extra.reads);hx_qhistory(j);
    if(!RANGE(w->bits,2,12)){hj_bad=1;return;}
    HJson last=HGET(j,hj_web?"last":"last_measurement");
    if(hj_in){
        w->extra.last=0;
        if(!hj_is(last,"null")){
            if(last.e-last.p!=w->bits+2){hj_bad=1;return;}
            unsigned id=0;
            for(unsigned i=0;i<w->bits;i++){
                int bit=last.p[1+i]-'0';if(bit!=0&&bit!=1)hj_bad=1;
                id=id*2+bit;
            }
            w->extra.last=id+1;
        }
    }else if(!w->extra.last)hj_txt("null");
    else{
        hj_put('"');for(int i=w->bits-1;i>=0;i--)hj_put('0'+(((w->extra.last-1)>>i)&1));hj_put('"');
    }
    HJson wave=HARR(j,"amplitudes");
    double norm=0;
    if(!hj_in){for(unsigned i=0;i<sizeq();i++)norm+=prob(i);norm=root(norm);}
    for(unsigned i=0;i<sizeq();i++){
        HJson v=HARR(wave,0);
        double re=hj_in?0:w->wave[i].re/norm,im=hj_in?0:w->wave[i].im/norm;
        HNUM(v,0,re);HNUM(v,0,im);hj_done(v);
        if(hj_in){w->wave[i]=(Amp){re,im};norm+=re*re+im*im;}
    }
    if(hj_in&&!RANGE(norm,.999999,1.000001))hj_bad=1;
    hj_done(wave);
    /* Standalone V14 requires an absent field before the first sample. */
    if(hj_in||!hj_web||w->extra.shots){
    HJson sample=HGET(j,"sample");
    if(hj_in?sample.p<sample.e&&!hj_is(sample,"null"):w->extra.shots!=0){
        HJson s=hj_inside(sample,'{');
        HUINT(s,"shots",w->extra.shots);HUINT(s,"reads",w->extra.sreads);HUINT(s,"gates",w->extra.sgates);
        HJson counts=HARR(s,"counts");
        unsigned total=0;
        for(unsigned i=0;i<sizeq();i++){
            unsigned hits=w->extra.hits[i];HUINT(counts,0,hits);
            if(hits>8192)hj_bad=1;
            if(hj_in)w->extra.hits[i]=hits;
            total+=hits;
        }
        if(total!=w->extra.shots||!total)hj_bad=1;
        hj_done(counts);hj_put('}');
    }else hj_txt("null");
    }
    HJson circ=HARR(j,"circuit");unsigned n=hj_len(circ,w->ng,64);
    if(hj_in)w->ng=n;
    for(unsigned i=0;i<n;i++){
        Gate *g=w->circuit+i;
        HJson item=HARR(circ,0);
        unsigned op=HCHOICE(item,0,g->op,gates),a=g->a,b=g->b;
        HUINT(item,0,a);
        if(op>=10)HUINT(item,0,b);
        else if(op>=6)HNUM(item,0,g->angle);
        if(a>=w->bits||b>=w->bits||(op>=10&&a==b))hj_bad=1;
        if(hj_in){g->op=op;g->a=a;g->b=b;}
        hj_done(item);
    }
    hj_done(circ);hx_rng(j,&w->extra.qrng);hj_put('}');
}
static int hx_axis(char c,int n){
    for(int i=0;i<n;i++)if(axes[i]==c)return i;
    hj_bad=1;return 0;
}
static void hx_plane(HJson j,int *a,int *b,int n){
    if(hj_in){
        if(j.e-j.p!=4||*j.p!='"'||j.p[3]!='"'){hj_bad=1;return;}
        *a=hx_axis(j.p[1],n);*b=hx_axis(j.p[2],n);
        if(*b<=*a)hj_bad=1;
    }else{
        if(*a<0||*a>=*b||*b>=n){hj_bad=1;return;}
        char plane[]={axes[*a],axes[*b],0};hj_quote(plane);
    }
}
static void hx_dimension(HJson j){
    static const char *const projection[]={"perspective","orthographic","stereographic"};
    unsigned dim=w->dim;HUINT(j,"dimension",dim);
    if(!RANGE(dim,2,10)){hj_bad=1;return;}
    int mode=HCHOICE(j,"mode",w->projection,projection);
    if(hj_in){w->dim=dim;w->projection=mode;}
    HNUM(j,"speed",w->rate);HNUM(j,"depth",w->depth);HBOOL(j,"enabled",w->spin);
    Plane *active=w->rotation+dim;double angle=active->theta;int a=active->a,b=active->b;
    if(!hj_web){HNUM(j,"angle",angle);hx_plane(HGET(j,"plane"),&a,&b,dim);}
    HJson profiles=HOBJ(j,"profiles");
    for(int index=2;index<=10+hj_web;index++){
        int i=index==11?(int)dim:index;
        int cached=hj_web&&index==(int)dim;
        Plane *p=cached?&w->study.saved_profile:w->rotation+i;
        if(index==11)hj_put('}'); /* active overrides saved profile in browser */
        char id[3]={'0'+i,0,0};if(i==10){id[0]='1';id[1]='0';}
        HJson row=index==11?j:HOBJ(profiles,id);
        hx_plane(HGET(row,"plane"),&p->a,&p->b,i);hx_plane(HGET(row,"manual"),&p->man_a,&p->man_b,i);
        int default_plane=!p->a&&p->b==(i<=3?1:i-1);
        int auto_plane=default_plane&&!(cached?w->study.saved_manual:(w->optics.manual_planes&(1u<<i)));
        HBOOL(row,"automatic",auto_plane);HNUM(row,"angle",p->theta);HNUM(row,"angle2",p->phi);HNUM(row,"speed2",p->rate);
        if(hj_in){
            if(auto_plane&&!default_plane)hj_bad=1;
            if(cached)w->study.saved_manual=!auto_plane;
            else if(auto_plane)w->optics.manual_planes&=~(1u<<i);
            else w->optics.manual_planes|=1u<<i;
        }
        HJson second=HGET(row,"second");
        if(hj_in?!hj_is(second,"null"):p->c>=0){
            hx_plane(second,&p->c,&p->d,i);
            if(p->a==p->c||p->a==p->d||p->b==p->c||p->b==p->d)hj_bad=1;
        }else{if(hj_in)p->c=p->d=-1;hj_txt("null");}
        HJson cut=HGET(row,"slice");if(hj_in)p->sliced=!hj_is(cut,"null");
        if(p->sliced){
            HJson slice=hj_inside(cut,'{');HJson ax=HGET(slice,"axis");
            if(hj_in){if(ax.e-ax.p!=3)hj_bad=1;else p->cut=hx_axis(ax.p[1],i);}
            else {char label[]={axes[p->cut],0};hj_quote(label);}
            HNUM(slice,"offset",p->offset);hj_put('}');
        }else hj_txt("null");
        hj_put('}');
    }
    if(hj_web)return;
    if(hj_in)cache_profile(w);
    if(active->a!=a||active->b!=b||active->theta!=angle)hj_bad=1;
    hj_put('}');hj_put('}');
}
static void hx_history(HJson j){
    HJson hist=HARR(j,"history");unsigned n=hj_len(hist,min(HIST,w->samples),HIST);
    if(hj_in)w->samples=n;
    for(unsigned i=0;i<n&&!hj_bad;i++){
        unsigned k=(w->samples-n+i)%HIST;Metric *m=w->history+k;
        HJson row=HOBJ(hist,0);
        HUINT(row,"tick",m->tick);HUINT(row,"population",m->living);HUINT(row,"bonds",m->links);
        HUINT(row,"collisions",m->collisions);HUINT(row,"births",m->births);HUINT(row,"deaths",m->deaths);
        HUINT(row,"food",m->food);HUINT(row,"mutations",m->mutations);
        HNUM(row,"energy",m->energy);
        HJson kinetic=HGET(row,"mc8_kinetic");
        if(hj_in){w->kinetic[k]=kinetic.e>kinetic.p?hj_number(kinetic,0,0):max(m->energy,0);w->population[k]=m->living;}
        else hj_float(w->kinetic[k]);
        if(!RANGE(m->energy,-1e25,1e25)||m->living>AGENTS||m->tick>w->tick)hj_bad=1;
        hj_put('}');
    }
    hj_done(hist);
}
static int hx_state(HJson record,const char *name){
    HJson format=HGET(record,"format");
    const char *version="hex-omniverse-x/checkpoint-2";
    if(hj_in&&!hj_str(format,version))return 0;
    hj_quote(version);
    HJson id=HGET(record,"name");
    if(hj_in&&!hj_str(id,name))return 0;
    hj_quote(name);
    /* No trusted wall clock in MC-8. Reserve the Unix epoch for undated exports. */
    HCONST(record,"saved_at","\"1970-01-01T00:00:00Z\"");
    HJson sim=HOBJ(record,"state");
    unsigned tick=w->tick,seedval=w->seed;double speed=w->playback*.25;
    HUINT(sim,"tick",tick);HUINT(sim,"seed",seedval);HBOOL(sim,"running",w->running);HNUM(sim,"speed",speed);
    if(speed!=.25&&speed!=.5&&speed!=1&&speed!=2)return 0;
    if(hj_in)w->playback=speed*4;
    hx_world(HOBJ(sim,"world"));
    if(hj_bad||tick!=w->tick||seedval!=w->seed)return 0;
    hx_quantum(HOBJ(sim,"quantum"));
    hx_dimension(HOBJ(sim,"dimension"));
    hx_intel(HOBJ(sim,"intelligence"));
    hx_code(HOBJ(sim,"code_lab"));
    hx_history(sim);hx_events(sim);
    hj_put('}');hj_put('}');
    return !hj_bad;
}
static int hx_io(const char *name,int input){
    char file[MC_NAME],signature[65],*buf=(char *)archive.data;
    unsigned i=0;
    while(name[i]){
        char c=name[i];if(i>=40||!(RANGE(c,'a','z')||RANGE(c,'0','9')||c=='_'||c=='-'))return 0;
        file[i]=c;i++;
    }
    if(!i)return 0;
    copy(file+i,".hx12.json",11);
    int slot=ram_index(".hx12.key");
    if(slot<0||!ramfiles[slot].binary||ramfiles[slot].length!=32){
        print("Need the 32-byte local .hx12.key file.\n");return 1;
    }
    const uint8_t *key=(const uint8_t *)ramfiles[slot].data;
    hj_web=0;hj_in=input;hj_bad=0;hj_at=HX_OFF;
    if(input){
        int bytes=mc_blob_read(file,archive.data,sizeof archive.data);
        if(bytes<HX_OFF+4||!hx_same(buf,hx_prefix,sizeof hx_prefix-1)||
            !hx_same(buf+sizeof hx_prefix-1+64,hx_divider,sizeof hx_divider-1)||
            !hx_same(buf+bytes-2,"}\n",2))return 0;
        char supplied[64];copy(supplied,buf+sizeof hx_prefix-1,64);
        hx_hmac(signature,key,bytes-HX_OFF-2);
        if(!hx_same(signature,supplied,64)){print("HX12 authentication failed.\n");return 0;}
        World *origin=w;w=&work.checkpoint;
        clear(w,sizeof *w);w->precision=8;w->selected=-1;w->chosen=~0u;default_camera(w);w->show_bonds=1;
        HJson payload={buf+HX_OFF,buf+bytes-2};
        int ok=hx_state(hj_inside(payload,'{'),name)&&validate(w);
        w=origin;
        if(!ok){print("Unsupported HX12 state or invalid values.\n");return 0;}
        w=worlds+work.checkpoint.mode;copy(w,&work.checkpoint,sizeof *w);field();
        print("Authenticated HX12 loaded.\n");status();
    }else{
        if(!validate(w)||!hx_state(hj_inside(hj_none,'{'),name)||hj_at+2>sizeof archive.data)return 0;
        hx_hmac(signature,key,hj_at-HX_OFF);
        copy(buf,hx_prefix,sizeof hx_prefix-1);copy(buf+sizeof hx_prefix-1,signature,64);
        copy(buf+sizeof hx_prefix-1+64,hx_divider,sizeof hx_divider-1);hj_txt("}\n");
        if(mc_blob_write(file,archive.data,hj_at)<0){print("Need space or a fresh HX12 name.\n");return 1;}
        print("Signed ");print(file);num(" bytes ",hj_at);nl();
    }
    return 1;
}
#include "omni_portable.inc"
#include "omni_study.inc"
#undef HGET
#undef HOBJ
#undef HARR
#undef HNUM
#undef HUINT
#undef HBOOL
#undef HCONST
#undef HCHOICE
#undef HVEC
