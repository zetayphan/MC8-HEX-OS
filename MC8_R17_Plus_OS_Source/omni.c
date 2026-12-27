/* Freestanding port of Hex Omniverse X 14. Native model and framebuffer.
   Numerical quantities are dimensionless. All storage has a fixed bound. */
#include <stdint.h>
#include "native.h"
#include "omni.h"

enum { BODIES=10000, AGENTS=1024, RESOURCES=80, BONDS=2*BODIES, HIST=10000 };
enum { DISK, LIFE, CUBE, QUANTUM, TREND, NETWORK, CIRCUIT, HISTOGRAM, BENCH, ANALYTICS };
enum { GRAV, SOFT, DT, MUT, META, GAIN, DIST, STIFF, ELECTRIC, MAGNET, COMPRESS };
typedef struct { uint32_t v[624]; unsigned k,spare; double cached; } Rng;
typedef struct { double p[3],v[3],mass; double q,heat; unsigned sym; } Body;
typedef struct {
    double p[3],energy;
    union {double dna[5];struct {double speed,sense,niche,retention,learning;};};
    unsigned id,age,gen,meals,parent,founder,width,depth;
    double reward,baseline,memory[3],weights[275];
} Agent;
typedef struct {unsigned site,observed;double action[3],obs[6];} Sensor;
typedef struct { uint16_t a,b; } Pair;
typedef struct { double re,im; } Amp;
typedef struct { uint8_t op,a,b; double angle; } Gate;
typedef struct { int a,b,c,d; double theta,phi,rate; int sliced,cut; double offset; int man_a,man_b; } Plane;
typedef struct {unsigned tick,living,links,collisions,births,deaths,food,mutations;double energy;} Metric;
typedef struct { unsigned kind,n; uint64_t value,elapsed[2]; } CodeResult;
typedef struct {unsigned tick;char text[512];} JournalEntry;
typedef struct {unsigned tick,living,links;} CrossEvent;
typedef struct {char title[192],severity[24],advice[384];} Finding;
typedef struct {unsigned decisions,dim,missing;double norm;} Observation;
typedef struct {unsigned external,has_wall,equivalent,reps;double ms[2],wall;} Timing;
typedef struct {
    unsigned events,cross,qcount,warnings;
    JournalEntry entry[60];CrossEvent telemetry[30];char qhistory[24][768];
    Observation detail[120];Finding finding[30];Timing timing[40];
} Journal;
typedef struct {
    unsigned batches,catalyst,precision,crowded;
    int selected;unsigned chosen,arrows,trails,tail,show_bonds;
    double yaw,pitch,zoom;
    unsigned runs,code_on;CodeResult code[40];
    int running,active,physics,chem,life,neural,confine,reactor,view,mode;
    unsigned seed,tick,n,nb,reactions,collisions,exchanges,playback,frame;
    double param[11],potential;
    Body body[BODIES]; Pair links[BONDS];
    unsigned living,cap,births,deaths,next,food,decisions,mutations;
    double climate;unsigned ready[RESOURCES],recovery,adaptive,losses[3],shifts,updates;
    Agent agent[AGENTS]; double source[RESOURCES][3]; Rng rng;
    unsigned monitor,seen,flags,when[30],alerts[30];Metric history[HIST],recent[120];
    unsigned samples; double kinetic[HIST]; uint16_t population[HIST];
    int dim,spin,projection; double rate,depth;
    Plane rotation[11];
    unsigned bits,ng,applied,qseed,qauto;
    Gate circuit[64];
    float trail[10][2000][3];
    Amp wave[4096];
    struct {
        Rng qrng;
        unsigned shots,reads,sgates,sreads,last,broken;
        uint16_t hits[4096];
        Sensor sensor[AGENTS];double resources[RESOURCES];
    } extra;
    Journal log;
    struct { unsigned hidden,thermal,gravity,resource,last_exchange; } scene;
    struct { double yaw,tilt,scale;unsigned focus,manual_planes; } optics;
    struct {
        double initial_momentum[3],bond_break,reproduction_threshold;
        Plane saved_profile;
        unsigned saved_manual;
    } study;
} World;
#include "omni_legacy.inc"
static void cache_profile(World *m){
    m->study.saved_profile=m->rotation[m->dim];
    m->study.saved_manual=(m->optics.manual_planes>>m->dim)&1u;
}
static void rules_default(World *m){
    m->study.bond_break=.24;
    m->study.reproduction_threshold=1.55;
    if(m->dim>=2&&m->dim<=10)cache_profile(m);
}

static void default_camera(World *m){
    m->yaw=.52;m->pitch=0;m->zoom=1;
    m->optics.yaw=.6;m->optics.tilt=.33;m->optics.scale=1;
}
static World worlds[3], *w=worlds;
#define PREFIX offsetof(World,wave)
static union {
    struct { double acc[BODIES][3]; Pair close[131072]; unsigned degree[BODIES]; } p;
    struct { double cdf[4096]; uint16_t hits[4096]; } q;
    struct { int xy[BODIES][2]; } plot;
    struct { unsigned input[4096],tmp[4096],result[2][4096]; } code;
    World checkpoint;
} work;
static Rng seed_stream;

static const char *const modes[]={"classic","advanced","sandbox"};
static const char *const views[]={"disk","life","cube","quantum","trend","network","circuit","histogram","bench","analytics"};
static const char *const elements[]={"h","o","c","n","he","li","be","b","f","ne","na","mg","al","si","p","s","cl","ar","k","ca","fe","cu","zn","br","kr","ag","i","xe","au","ni","co","ti","ge","se","sr","ba"};
static const uint8_t valence[]={1,2,4,3,0,1,2,3,1,0,1,2,3,4,3,2,1,0,1,2,3,2,2,1,0,1,1,0,3,2,2,4,4,2,2,2};
static const char *const params[]={"gravity","softening","dt","mutation","metabolism","food_gain","bond_distance","bond_strength","electric","magnetic","compression"};
static const double low[]={0,.01,.001,0,0,0,.04,0,0,-1,0}, high[]={.002,.5,2,1,.05,2,.20,.01,.002,1,1};
static const double defaults[]={.00018,.09,.04,.12,.006,.42,.11,.0015,0,0,0};
#define LEN(a) (sizeof(a)/sizeof((a)[0]))
#define EQ(a,b) str_eq(a,b)
#define FIND(s,a) lookup(s,a,LEN(a))
#define AX for(int k=0;k<3;k++)
#define TAU 6.2831853071795864769
#define RANGE(x,lo,hi) ((x)>=(lo)&&(x)<=(hi))
static int lookup(const char *s,const char *const *a,int n){for(int i=0;i<n;i++)if(EQ(s,a[i]))return i;return -1;}
static void clear(void *p,size_t n){uint8_t *v=p;while(n--)*v++=0;}
static void copy(void *dst,const void *src,size_t n){uint8_t *d=dst;const uint8_t *s=src;while(n--)*d++=*s++;}
static double min(double a,double b){return a<b?a:b;}
static double max(double a,double b){return a>b?a:b;}
static double limit(double v,double l,double h){return min(max(l,v),h);}
static double root(double x){double y;__asm__("sqrtsd %1,%0":"=x"(y):"x"(x));return y;}
static double sine(double x){double y;__asm__("fsin":"=t"(y):"0"(x));return y;}
static double cosine(double x){double y;__asm__("fcos":"=t"(y):"0"(x));return y;}
static double ln(double x){double y;__asm__("fldln2; fxch; fyl2x":"=t"(y):"0"(x));return y;}
static double cbrt01(double x){double y=1;for(int i=0;i<19;i++)y=(2*y+x/(y*y))/3;return y;}
static double sq(double x){return x*x;}
static double d2(const Body *a,const Body *b){return sq(a->p[0]-b->p[0])+sq(a->p[1]-b->p[1])+sq(a->p[2]-b->p[2]);}

/* MT19937 init_by_array and 53-bit draws agree with random.Random(integer). */
static void seed(Rng *r,uint64_t value){
    uint32_t *s=r->v;s[0]=19650218;
    for(unsigned i=1;i<624;i++)s[i]=1812433253u*(s[i-1]^(s[i-1]>>30))+i;
    unsigned i=1,j=0;
    for(unsigned k=0;k<624;k++){
        s[i]=(s[i]^((s[i-1]^(s[i-1]>>30))*1664525u))+(uint32_t)(value>>(32*j))+j;
        j=(value>>32)?1-j:0;
        if(++i==624){s[0]=s[623];i=1;}
    }
    for(unsigned k=0;k<623;k++){
        s[i]=(s[i]^((s[i-1]^(s[i-1]>>30))*1566083941u))-i;
        if(++i==624){s[0]=s[623];i=1;}
    }
    s[0]=0x80000000;r->k=624;r->spare=0;
}
static uint32_t draw(Rng *r){
    if(r->k==624){
        for(int i=0;i<624;i++){
            uint32_t x=(r->v[i]&0x80000000u)|(r->v[(i+1)%624]&0x7fffffffu);
            r->v[i]=r->v[(i+397)%624]^(x>>1)^((x&1)?0x9908b0dfu:0);
        }
        r->k=0;
    }
    uint32_t y=r->v[r->k++];
    y^=y>>11;y^=(y<<7)&0x9d2c5680u;y^=(y<<15)&0xefc60000u;
    return y^(y>>18);
}
static double rnd(Rng *r){uint32_t a=draw(r)>>5;return (a*67108864.+(draw(r)>>6))/9007199254740992.;}
static double gauss(Rng *r){
    if(r->spare){r->spare=0;return r->cached;}
    double t=TAU*rnd(r),scale=root(-2*ln(1-rnd(r)));
    r->spare=1;r->cached=sine(t)*scale;return cosine(t)*scale;
}

static void center(int velocity){
    double m=0,c[3]={0};
    for(unsigned i=0;i<w->n;i++){Body *b=w->body+i;m+=b->mass;AX c[k]+=b->mass*(velocity?b->v:b->p)[k];}
    for(unsigned i=0;i<w->n;i++){Body *b=w->body+i;AX (velocity?b->v:b->p)[k]-=c[k]/m;}
}
static void disk(void){
    Rng *r=&seed_stream;seed(r,w->seed);
    w->n=256;
    double omega=root(w->physics?w->param[GRAV]*256*(.81*3*TAU/(8*1.08*1.08*1.08)+(w->confine?1.6:0)):.14);
    for(unsigned i=0;i<w->n;i++){
        double u=(i+rnd(r))/w->n,radius=1.08*root(1-sq(cbrt01(1-u)));
        double t=i*TAU*.61803398875+(-.05+.1*rnd(r));
        Body *b=w->body+i;
        b->p[0]=radius*cosine(t);b->p[1]=gauss(r)*.065;b->p[2]=radius*sine(t);
        b->v[0]=-omega*b->p[2]+gauss(r)*.04;b->v[1]=gauss(r)*.046;b->v[2]=omega*b->p[0]+gauss(r)*.04;
        b->mass=.6+.8*rnd(r);b->sym=i%4;b->heat=.12;
    }
    center(0);center(1);
    AX w->study.initial_momentum[k]=0;
    for(unsigned i=0;i<w->n;i++)AX w->study.initial_momentum[k]+=w->body[i].mass*w->body[i].v[k];
}

/* Direct symmetric field and harmonic envelope. One pair evaluation supplies
   both accelerations, including repulsion between like charges. */
static double electric_energy;
static void advanced_pair(unsigned,unsigned,double);
#include "omni_mesh.inc"
static void field(void){
    double (*acc)[3]=work.p.acc, m=0, c[3]={0},scale=min(1,256./w->n);
    double g=w->param[GRAV]*scale,e=w->param[ELECTRIC]*scale,eps=sq(w->param[SOFT]),potential=0;
    electric_energy=0;clear(acc,w->n*sizeof *acc);
    for(unsigned i=0;i<w->n;i++){
        Body *a=w->body+i;
        m+=a->mass;AX c[k]+=a->mass*a->p[k];
        if(!w->physics||w->n>400)continue;
        for(unsigned j=i+1;j<w->n;j++){
            Body *b=w->body+j;
            double r2=d2(a,b)+eps,d=root(r2),grav=g/d,coul=e*a->q*b->q/d;
            double left=grav/r2*b->mass-coul/r2/a->mass,right=grav/r2*a->mass-coul/r2/b->mass;
            electric_energy+=coul;potential+=coul-grav*a->mass*b->mass;
            AX {double delta=b->p[k]-a->p[k];acc[i][k]+=left*delta;acc[j][k]-=right*delta;}
        }
    }
    if(w->physics&&w->n>400)potential=mesh(g,e,eps);
    if(w->confine||!w->physics){
        double stiffness=w->physics?(1.6+2*w->param[COMPRESS])*g*m:.14;
        for(unsigned i=0;i<w->n;i++)AX{
            double delta=w->body[i].p[k]-(w->physics?c[k]/m:0);
            acc[i][k]-=stiffness*delta;
            potential+=.5*w->body[i].mass*stiffness*sq(delta);
        }
    }
    w->potential=potential;
}
static void exchange(Body *a,Body *b,double lost,double rate){
    double sum=a->mass+b->mass,inc=lost/(.015*sum),diff=rate*(b->heat-a->heat)/sum;
    a->heat=min(8,a->heat+inc+diff*b->mass); b->heat=min(8,b->heat+inc-diff*a->mass);
}
static void contact(Body *a,Body *b,double diameter){
    double d=root(d2(a,b));if(d>=diameter)return;
    double f=a->mass/(a->mass+b->mass),u[3]={1,0,0},closing=0;
    if(d>0){AX u[k]=(b->p[k]-a->p[k])/d;}
    AX closing+=(a->v[k]-b->v[k])*u[k];
    AX {
        double delta=(diameter-d)*u[k];
        a->p[k]-=(1-f)*delta;b->p[k]+=f*delta;
        if(closing>0){
            double impulse=(w->mode?1.97:2)*closing*u[k];
            a->v[k]-=(1-f)*impulse;b->v[k]+=f*impulse;
        }
    }
    if(closing>0)w->collisions++;
    if(w->mode)exchange(a,b,.5*a->mass*(1-f)*(1-.97*.97)*sq(max(0,closing)),.16);
}
static int linked(unsigned i,unsigned j){
    for(unsigned t=0;t<neigh.degree[i];t++)if(neigh.near[i][t]==j)return 1;
    return 0;
}
static void link(unsigned a,unsigned b){
    if(w->nb>=BONDS)return;
    unsigned i=w->nb++;
    w->links[i]=(Pair){a,b};w->reactions++;
}
static void advanced_pair(unsigned i,unsigned j,double scale){
    Body *a=w->body+i,*b=w->body+j;
    if(w->physics)contact(a,b,.05*scale);
    if(!w->chem||!work.p.degree[i]||!work.p.degree[j]||
       d2(a,b)>=sq(w->param[DIST]*scale)||a->heat+b->heat>=1.4||linked(i,j))return;
    link(i,j);remember(i,j);work.p.degree[i]--;work.p.degree[j]--;
}
static void react(double);
static void bonds(unsigned pairs,double scale,double dt){
    if(!w->chem){w->nb=0;if(w->mode&&w->physics)neighbors(.05*scale,scale);return;}
    unsigned count=0,*free=work.p.degree;
    clear(neigh.degree,w->n*sizeof *neigh.degree);
    double reach=w->param[DIST]*scale;
    for(unsigned i=0;i<w->n;i++)free[i]=valence[w->body[i].sym];
    for(unsigned k=0;k<w->nb;k++){
        Pair pair=w->links[k]; Body *a=w->body+pair.a,*b=w->body+pair.b;
        if(!free[pair.a]||!free[pair.b]||d2(a,b)>sq(w->study.bond_break*scale)||(w->mode&&a->heat+b->heat>=1.8))continue;
        free[pair.a]--;free[pair.b]--;remember(pair.a,pair.b);w->links[count++]=pair;
    }
    w->extra.broken+=w->nb-count;w->nb=count;
    if(w->mode)neighbors(max(.05*scale,reach),scale);
    for(unsigned k=0;k<pairs;k++){
        unsigned i=work.p.close[k].a,j=work.p.close[k].b;
        Body *a=w->body+i,*b=w->body+j;
        if(!free[i]||!free[j]||d2(a,b)>=sq(reach)||(w->mode&&a->heat+b->heat>=1.4)||linked(i,j))continue;
        link(i,j);remember(i,j);free[i]--;free[j]--;
    }
    order_bonds();
    if(w->reactor){react(min(1.35*reach,.99*w->study.bond_break*scale));order_bonds();}
    for(unsigned t=0;t<w->nb;t++){
        Body *a=w->body+w->links[t].a,*b=w->body+w->links[t].b;
        double d=root(d2(a,b));if(d<1e-12)continue;
        double u[3],relative=0;AX{u[k]=(b->p[k]-a->p[k])/d;relative+=(b->v[k]-a->v[k])*u[k];}
        double force=w->param[STIFF]*(d-reach)+.0004*relative;
        AX {double impulse=dt*force*u[k];a->v[k]+=impulse/a->mass;b->v[k]-=impulse/b->mass;}
        if(w->mode)exchange(a,b,.0004*relative*relative*dt,.035);
    }
}
static void turn(Body *b,double dt){
    if(!w->physics||!b->q)return;
    double t=.25*w->param[MAGNET]*b->q*dt/b->mass,c=(1-t*t)/(1+t*t),s=2*t/(1+t*t),x=b->v[0],z=b->v[2];
    b->v[0]=c*x-s*z;b->v[2]=s*x+c*z;
}
static void verlet(double dt){
    field();
    for(unsigned i=0;i<w->n;i++){
        Body *a=w->body+i;
        if(w->mode){
            double h=a->heat;
            a->heat=limit(h+dt*(.012*(.12-h)-.45*max(0,h-.58)),0,8);
            if(w->confine){
                double r=root(sq(a->p[0])+sq(a->p[1])+sq(a->p[2]));
                if(r>1.6){double t=-dt*min(1,r-1.6),drag=1;for(int n=13;n>=1;n--)drag=1+t*drag/n;AX a->v[k]*=drag;}
            }
        }
        AX a->v[k]+=.5*dt*work.p.acc[i][k];
        if(w->mode)turn(a,dt);
        AX a->p[k]=limit(a->p[k]+dt*a->v[k],-1e5,1e5);
    }
    double scale=w->mode?cbrt01(min(1,256./w->n)):1;
    double diameter=.05*scale,cutoff=w->chem?max(diameter,w->param[DIST]*scale):diameter;
    unsigned pairs=!w->mode&&(w->chem||w->physics)?neighbors(cutoff,0):0;
    if(w->physics)for(unsigned t=0;t<pairs;t++)contact(w->body+work.p.close[t].a,w->body+work.p.close[t].b,diameter);
    if(w->mode){bonds(pairs,scale,dt);if(w->confine)center(0);}
    field();
    for(unsigned i=0;i<w->n;i++){
        Body *a=w->body+i;if(w->mode)turn(a,dt);
        AX a->v[k]=limit(a->v[k]+.5*dt*work.p.acc[i][k],-1e4,1e4);
    }
    if(w->mode){if(w->confine)center(1);}else bonds(pairs,scale,dt);
}
static void num(const char *name,uint64_t n){print(name);print_num(n);}
static void nl(void){print("\n");}
static void real(const char *name,double x){
    print(name);if(x<0){putc('-');x=-x;}
    if(!(x<1e12)){print("range");return;}
    uint64_t v=x*1000000+.5;print_num(v/1000000);v%=1000000;
    if(v){putc('.');for(unsigned n=100000;n&&v;n/=10){putc('0'+v/n);v%=n;}}
}
static double decimal(const char *s){
    double x=0,place=0;int neg=(*s=='-'),digits=0;
    if(neg||*s=='+')s++;
    for(;*s;s++){
        if(*s=='.'&&!place){place=1;continue;}
        if(*s<'0'||*s>'9'||x>4294967295.)return -1e25;
        digits++;
        if(place){place*=.1;x+=(*s-'0')*place;}
        else x=10*x+(*s-'0');
    }
    return digits?(neg?-x:x):-1e25;
}
static int integer(const char *s){
    double v=decimal(s);return RANGE(v,0,1000000)&&v==(int)v?(int)v:-1;
}
#include "omni_life.inc"
static void basis(unsigned id){putc('|');for(int t=w->bits-1;t>=0;t--)putc('0'+((id>>t)&1));putc('>');}
static int toggle(const char *arg){return EQ(arg,"on")?1:EQ(arg,"off")?0:-1;}
static const char *const gates[]={"h","x","y","z","s","t","ry","rx","rz","phase","cnot","cz","swap"};
static const char *const findings[8];
#include "omni_journal.inc"
static unsigned sizeq(void){return 1u<<w->bits;}
static void zeroq(void){w->log.qcount=0;clear(w->wave,sizeof(Amp)*sizeq());w->wave[0].re=1;w->applied=0;w->extra.last=w->extra.reads=w->extra.shots=w->extra.sgates=w->extra.sreads=0;}
static double prob(unsigned t){return sq(w->wave[t].re)+sq(w->wave[t].im);}
static Amp mul(Amp x,double c,double s){return (Amp){x.re*c-x.im*s,x.re*s+x.im*c};}
static Amp add(Amp x,Amp y){return (Amp){x.re+y.re,x.im+y.im};}
static void gate(Gate g){
    unsigned a=1u<<g.a,b=1u<<g.b;
    double t=g.angle*(g.op==9?1:.5),s=sine(t),c=cosine(t),h=.7071067811865476;
    for(unsigned i=0;i<sizeq();i++){
        if(i&a)continue;
        unsigned j=i|a;
        if(g.op>=10){
            if(i&b)continue;
            if(g.op==11)w->wave[j|b]=mul(w->wave[j|b],-1,0);
            else {unsigned l=(g.op==10?j:i)|b;Amp tmp=w->wave[j];w->wave[j]=w->wave[l];w->wave[l]=tmp;}
            continue;
        }
        Amp x=w->wave[i],y=w->wave[j],u=x,v=y;
        switch(g.op){
        case 0:u=mul(add(x,y),h,0);v=mul(add(x,mul(y,-1,0)),h,0);break;
        case 1:u=y;v=x;break;
        case 2:u=mul(y,0,-1);v=mul(x,0,1);break;
        case 3:v=mul(y,-1,0);break;
        case 4:v=mul(y,0,1);break;
        case 5:v=mul(y,h,h);break;
        case 6:u=add(mul(x,c,0),mul(y,-s,0));v=add(mul(x,s,0),mul(y,c,0));break;
        case 7:u=add(mul(x,c,0),mul(y,0,-s));v=add(mul(x,0,-s),mul(y,c,0));break;
        case 8:u=mul(x,c,-s);v=mul(y,c,s);break;
        case 9:v=mul(y,c,s);break;
        }
        w->wave[i]=u;w->wave[j]=v;
    }
    w->applied++;quantum_record(g);
}
static int quantum(char **arg,int n){
    char *op=arg[1];int x=integer(arg[2]),y=integer(arg[3]);
    if(n==2&&EQ(op,"history")){show_events(2);return 1;}
    if(n==2&&toggle(op)>=0)w->qauto=toggle(op);
    else if(n==3&&(EQ(op,"size")||EQ(op,"set"))&&RANGE(x,2,12)){w->bits=x;w->ng=0;zeroq();}
    else if(n==2&&EQ(op,"reset"))zeroq();
    else if(n==2&&EQ(op,"clear"))w->ng=0;
    else if(n==2&&(EQ(op,"bell")||EQ(op,"ghz")||EQ(op,"interference"))){
        w->ng=0;w->circuit[w->ng++]=(Gate){.op=0};
        if(EQ(op,"interference")){
            w->circuit[w->ng++]=(Gate){9,0,0,TAU/2};
            w->circuit[w->ng++]=(Gate){.op=0};
        }else for(unsigned b=1;b<(EQ(op,"bell")?2:w->bits);b++)w->circuit[w->ng++]=(Gate){10,0,b,0};
        zeroq();w->qauto=0;for(unsigned i=0;i<w->ng;i++)gate(w->circuit[i]);
    }else if((n==2||(n==3&&(EQ(arg[2],"zero")||EQ(arg[2],"current"))))&&EQ(op,"run")&&w->ng){
        if(!EQ(arg[2],"current"))zeroq();
        w->qauto=0;for(unsigned i=0;i<w->ng;i++)gate(w->circuit[i]);
    }else if(((n==3&&EQ(op,"remove"))||(n==4&&EQ(op,"move")&&y>=1&&y<=(int)w->ng))&&x>=1&&x<=(int)w->ng){
        Gate save=w->circuit[x-1];for(int i=x;i<(int)w->ng;i++)w->circuit[i-1]=w->circuit[i];
        if(n==3)w->ng--;
        else{for(int i=w->ng-1;i>=y;i--)w->circuit[i]=w->circuit[i-1];w->circuit[y-1]=save;}
    }else if((n==3&&EQ(op,"sample")&&RANGE(x,1,8192))||(n==2&&EQ(op,"measure"))){
        double total=0;unsigned id=0,shots=n==2?1:x;
        for(unsigned i=0;i<sizeq();i++){work.q.cdf[i]=total+=prob(i);work.q.hits[i]=0;}
        for(unsigned t=0;t<shots;t++){
            double target=rnd(&w->extra.qrng)*total;
            unsigned lo=0,hi=sizeq()-1;
            while(lo<hi){unsigned mid=(lo+hi)/2;if(target<work.q.cdf[mid])hi=mid;else lo=mid+1;}
            id=lo;work.q.hits[id]++;
        }
        if(n==2){w->extra.reads++;w->extra.last=id+1;quantum_outcome(0,id);clear(w->wave,sizeq()*sizeof(Amp));w->wave[id].re=1;print("Measured ");basis(id);nl();}
        else {
            w->extra.shots=shots;w->extra.sgates=w->applied;w->extra.sreads=w->extra.reads;
            copy(w->extra.hits,work.q.hits,sizeq()*sizeof(uint16_t));
            quantum_outcome(shots,id);num("Shots ",shots);nl();
            unsigned shown=0;for(unsigned i=0;i<sizeq()&&shown<8;i++)if(work.q.hits[i]){basis(i);num(" ",work.q.hits[i]);nl();shown++;}
        }
    }else if(n!=1&&!EQ(op,"status")){
        int append=EQ(op,"add"),i=1+append;int g=FIND(arg[i],gates),a=integer(arg[i+1]),b=integer(arg[i+2]);
        double t=decimal(arg[i+2]);
        if(g<0||a<0||a>=(int)w->bits||n!=i+2+(g>=6)||(append&&w->ng>=64))return 0;
        if(g>=10&&(b<0||b>=(int)w->bits||b==a))return 0;
        if(g>=6&&g<=9&&!RANGE(t,-100000,100000))return 0;
        Gate q={g,a,g>=10?b:0,g>=6&&g<=9?t:0};
        if(append)w->circuit[w->ng++]=q;else gate(q);
    }
    w->view=EQ(op,"sample")?HISTOGRAM:EQ(op,"add")||EQ(op,"move")||EQ(op,"remove")?CIRCUIT:QUANTUM;num("Qubits ",w->bits);num("  Gates ",w->applied);num("  Circuit ",w->ng);nl();
    unsigned shown=0;
    for(unsigned i=0;i<sizeq()&&shown<6;i++)if(prob(i)>.000001){basis(i);real(" ",prob(i));nl();shown++;}
    return 1;
}

#include "omni_metrics.inc"
#include "omni_stats.inc"
static void init(int mode,unsigned seedval){
    clear(w,sizeof *w);
    w->mode=mode;w->running=w->physics=w->chem=w->confine=w->life=w->neural=w->active=1;
    w->selected=-1;w->chosen=~0u;default_camera(w);w->show_bonds=1;
    w->precision=8;w->code_on=1;w->playback=4;w->seed=seedval;w->dim=4;w->spin=1;w->rate=.012;w->depth=3.5;
    for(int i=2;i<=10;i++)w->rotation[i]=(Plane){.b=i<=3?1:i-1,.c=-1,.d=-1,.rate=-.008,.man_b=i<=3?1:i-1};
    rules_default(w);
    w->bits=2;w->qauto=1;w->qseed=seedval+600;seed(&w->extra.qrng,(uint64_t)seedval+600);zeroq();
    copy(w->param,defaults,sizeof defaults);
    LogLine l=event_begin("Universe initialized with seed ");log_uint(&l,seedval);
    w->monitor=1;disk();populate();if(w!=&work.checkpoint)field();measure(1);
}
static void ensure(void){if(!w->n)init(0,42);}
static void advance(void){
    unsigned births=w->births,deaths=w->deaths;
    w->tick++;
    if(w->active){
        w->crowded=0;int parts=w->mode?(int)(w->param[DT]*4):1;
        if(w->mode&&parts*.25<w->param[DT])parts++;
        for(int i=0;i<parts;i++)verlet(w->param[DT]/parts);
        if(w->life&&!(w->tick%4))evolve();
    }
    /* While stopped, a parameter edit can still change potential energy.
       Refresh the field before recording, without advancing body state. */
    else if(w->monitor||!(w->tick%2))field();
    if(w->trails&&w->n<=2000){
        unsigned j=w->tail++%10;
        for(unsigned i=0;i<w->n;i++)AX w->trail[j][i][k]=w->body[i].p[k];
    }
    if(w->spin){
        Plane *p=w->rotation+w->dim;
        p->theta+=w->rate;if(p->c>=0)p->phi+=p->rate;
        if(p->theta>=TAU)p->theta-=TAU;
        if(p->theta<0)p->theta+=TAU;
        if(p->phi>=TAU)p->phi-=TAU;
        if(p->phi<0)p->phi+=TAU;
    }
    if(w->qauto&&!(w->tick%12)){gate((Gate){6,0,0,.14});gate((Gate){10,0,1,0});}
    measure(!(w->tick%2));record_life(births,deaths);
}
static int job_slice(void);
int omni_animate(void){APP11_SCOPE(A_OMNI,0) 
    ensure();int dirty=job_slice();if(!w->running)return dirty;
    w->frame+=w->playback;
    if(w->frame<4)return dirty;
    while(w->frame>=4){advance();w->frame-=4;}
    return 1;
}
static void status(void){
    print(modes[w->mode]);print(w->running?"  Running":"  Paused");num("  Tick ",w->tick);nl();
    num("Particles ",w->n);num("  Bonds ",w->nb);num("  Life ",w->living);nl();
    num("Collisions ",w->collisions);num("  Exchanges ",w->exchanges);nl();
}
static void analysis(void){
    unsigned values[256]={0},unique=0;
    for(unsigned i=0;i<256;i++)if(!values[(i*i+7)%256]++)unique++;
    num("(x*x+7) mod 256  outputs ",unique);num("  collisions ",256-unique);nl();
    Diagnostics values_now=diagnostics();
    real("Kinetic ",values_now.kinetic);real("  Potential ",values_now.potential);nl();
    num("Births ",w->births);num("  Deaths ",w->deaths);num("  Food ",w->food);nl();
    num("Decisions ",w->decisions);num("  Mutations ",w->mutations);nl();
    forecast();
    w->view=TREND;
}
static const char axes[]="xyzwuvabcd";
static int axis(char c){for(int i=0;i<w->dim;i++)if(axes[i]==c)return i;return -1;}
#include "omni_sections.inc"
static int dimension(char **a,int n){
    char *op=a[1],*arg=a[2];int v=integer(arg);double t=decimal(arg);
    Plane *p=w->rotation+w->dim;
    static const char *const projection[]={"perspective","orthographic","stereographic"};
    if(n==2&&toggle(op)>=0)w->spin=toggle(op);
    else if(n==3&&EQ(op,"set")&&RANGE(v,2,10)){w->dim=v;cache_profile(w);}
    else if(n==3&&EQ(op,"depth")&&RANGE(t,2,12))w->depth=t;
    else if(n==3&&EQ(op,"speed")&&RANGE(t,-.2,.2))w->rate=t;
    else if(n==3&&EQ(op,"slice")&&EQ(arg,"off"))p->sliced=0;
    else if(EQ(op,"slice")&&(n==3||n==4)){
        int cut=n==3?w->dim-1:axis(arg[0]);double value=decimal(a[n-1]);
        if(cut<0||(n==4&&arg[1])||!RANGE(value,-1.42,1.42))return 0;
        p->cut=cut;p->offset=value;p->sliced=1;
    }
    else if(n==3&&EQ(op,"plane")&&EQ(arg,"manual")){w->optics.manual_planes|=1u<<w->dim;p->a=p->man_a;p->b=p->man_b;}
    else if(n==3&&EQ(op,"plane")&&EQ(arg,"auto")){w->optics.manual_planes&=~(1u<<w->dim);p->a=0;p->b=w->dim<=3?1:w->dim-1;}
    else if(n==3&&EQ(op,"second")&&EQ(arg,"off"))p->c=p->d=-1;
    else if(n==3&&EQ(op,"projection")&&FIND(arg,projection)>=0)w->projection=FIND(arg,projection);
    else if(((n==3&&EQ(op,"plane"))||(RANGE(n,3,4)&&EQ(op,"second")))&&arg[0]&&arg[1]&&!arg[2]){
        int x=axis(arg[0]),y=axis(arg[1]);if(x<0||y<=x)return 0;
        if(EQ(op,"plane")){w->optics.manual_planes|=1u<<w->dim;p->man_a=p->a=x;p->man_b=p->b=y;}
        else {
            if(x==p->a||x==p->b||y==p->a||y==p->b)return 0;
            if(n==4){t=decimal(a[3]);if(!RANGE(t,-.2,.2))return 0;p->rate=t;}
            p->c=x;p->d=y;
        }
    }else if(n!=1&&!(n==2&&EQ(op,"status")))return 0;
    p=w->rotation+w->dim;w->view=CUBE;
    if(p->c>=0&&(p->a==p->c||p->a==p->d||p->b==p->c||p->b==p->d)){
        p->c=p->d=-1;print("Overlapping second plane switched off.\n");
    }
    num("Dimension ",w->dim);print("  Plane ");putc(axes[p->a]);putc(axes[p->b]);nl();
    real("Angle ",p->theta);real("  Speed ",w->rate);print(w->spin?"  rotating":"  paused");nl();
    if(p->c>=0){print("Second ");putc(axes[p->c]);putc(axes[p->d]);real("  Angle ",p->phi);real("  Speed ",p->rate);nl();}
    print(projection[w->projection]);real("  Depth ",w->depth);nl();
    Section sec=section();num("Vertices ",sec.n);num("  Edges ",sec.n*sec.free/2);nl();
    if(p->sliced){print("Slice ");putc(axes[p->cut]);real(" = ",p->offset);real("  Extent ",sec.extent);nl();}
    return 1;
}

/* Window-local rasterizer. Clip dots and lines to the panel even when the
   disk disperses or a high-dimensional vertex projects out of view. */
#include "omni_export.inc"
typedef struct {int x,y,b,h;} Canvas;
static void dot(Canvas v,int i,int j,int radius,unsigned rgb){
    int x=max(i-radius,0),y=max(j-radius,0),r=min(i+radius+1,v.b),s=min(j+radius+1,v.h);
    if(r>x&&s>y)raster(v.x+x,v.y+y,r-x,s-y,rgb);
}
static int abs_i(int n){return n<0?-n:n;}
static void line(Canvas v,int x,int y,int a,int b,unsigned rgb){
    if(x<0||a<0||y<0||b<0||x>=v.b||a>=v.b||y>=v.h||b>=v.h)return;
    int dx=abs_i(a-x),dy=-abs_i(b-y),sx=x<a?1:-1,sy=y<b?1:-1,err=dx+dy;
    for(;;){
        raster(v.x+x,v.y+y,1,1,rgb);
        if(x==a&&y==b)return;
        int twice=2*err;if(twice>=dy){err+=dy;x+=sx;}if(twice<=dx){err+=dx;y+=sy;}
    }
}
#include "omni_camera.inc"
#include "omni_scene.inc"
#include "omni_views.inc"
void omni_plot(int x,int y,int b,int h){APP11_VOID(A_OMNI) 
    if(b<=0||h<=0||x<0||y<0)return;
    Canvas v={x,y,b,h};
    raster(x,y,b,h,0x070f20);
    if(!w->n)return;
    if(!capture&&b>=150&&h>=44){
        native_text(x+5,y+3,w->running?"LIVE":"PAUSED",1,w->running?0x51e8b9:0xffbe75);
        native_text(x+49,y+3,"Tick",1,0x8badc3);native_num(x+79,y+3,w->tick,1,0xe4f3ff);
        if(b>=210)native_text(x+b-63,y+3,modes[w->mode],1,0xbaa4ff);
        if(b>=360&&w->view==DISK&&w->selected>=0){
            native_text(x+153,y+3,"Particle",1,0x93bde1);native_num(x+207,y+3,w->selected,1,0xffca74);
            native_text(x+246,y+3,elements[w->body[w->selected].sym],1,0x86e5af);
        }
        if(b>=360&&(w->view==LIFE||w->view==DISK)&&w->chosen!=~0u){
            native_text(x+153,y+3,"Agent",1,0x93bde1);native_num(x+195,y+3,w->chosen,1,0xffca74);
        }
        if(b>=360&&w->view==DISK&&w->scene.resource){
            native_text(x+153,y+3,"Food",1,0xffc879);native_num(x+188,y+3,w->scene.resource-1,1,0xffca74);
        }
        if(b>=490){
            for(int i=0;i<4;i++){
                int left=x+b-218+36*i;
                const char *title=i==0?" - ":i==1?" + ":i==2?"Home":w->optics.focus?"Exit":"Focus";
                raster(left,y,34,12,i==3?0x583988:0x193456);
                native_text(left+2,y+3,title,1,0xc9e9ff);
            }
        }
        if(b>=240&&h>=106){
            int top=y+h-17;
            for(int i=0;i<7;i++){
                const char *const tabs[]={"Disk","Life","Cube","Qbit","Plot","Heat","Field"};
                int left=x+i*b/7,right=x+(i+1)*b/7;
                int active=i<5?w->view==i:i==5?w->scene.thermal:w->scene.gravity;
                raster(left,top,right-left-1,17,active?0x324973:0x14213d);
                native_text(left+4,top+5,tabs[i],1,active?0xebfff8:0x9ab8d4);
            }
            h-=17;
        }
        y+=12;h-=12;v.y=y;v.h=h;
    }
    int unit=min(b,h),(*xy)[2]=work.plot.xy;
    if(w->view==CUBE){hypercube(v);return;}
    if(w->view==NETWORK){brain_view(v);return;}
    if(w->view==CIRCUIT){circuit_view(v);return;}
    if(w->view==BENCH){bench_view(v);return;}
    if(w->view==ANALYTICS){analytics_view(v);return;}
    if(w->view==QUANTUM||w->view==HISTOGRAM){
        unsigned n=min(sizeq(),min(b,256));double values[256]={0},peak=.000001;
        for(unsigned i=0;i<sizeq();i++){unsigned bucket=i*n/sizeq();values[bucket]+=w->view==HISTOGRAM?(w->extra.shots?w->extra.hits[i]:0):prob(i);peak=max(peak,values[bucket]);}
        for(unsigned i=0;i<n;i++){
            int a=i*b/n,r=(i+1)*b/n,height=(h-1)*values[i]/peak;
            if(height>0)raster(x+a,y+h-height,r-a-(r-a>2),height,i%2?0xad82ff:0x55e8cb);
        }
        return;
    }
    if(w->view==TREND){
        int n=min(w->samples,HIST);double peak=.001;
        for(int i=0;i<n;i++)peak=max(peak,w->kinetic[i]);
        for(int t=0;t<2;t++)for(int i=0;i<n;i++){
            int k=(w->samples-n+i)%HIST;
            xy[i][0]=(b-1)*i/(n>1?n-1:1);
            xy[i][1]=(h-1)*(1-(t?w->population[k]/(double)w->cap:w->kinetic[k]/peak));
            if(i)line(v,xy[i-1][0],xy[i-1][1],xy[i][0],xy[i][1],t?0x55e8cb:0xf5ac78);
        }
        return;
    }
    if(w->view==LIFE){
        for(int j=0;j<RESOURCES;j++)dot(v,b/2+.47*unit*w->source[j][0],h/2+.47*unit*w->source[j][2],1,w->mode&&w->ready[j]>w->tick?0x313146:0x2e815c);
        for(unsigned j=0;j<w->living;j++){
            Agent *a=w->agent+j;int i=b/2+.47*unit*a->p[0],k=h/2+.47*unit*a->p[2];
            const unsigned tones[]={0x80cbff,0x77eab3,0xff9564};
            if(w->chosen==a->id)dot(v,i,k,4,0xffffff);
            dot(v,i,k,2,w->mode?tones[species(a)]:(a->gen?0xffb668:0x6ad7ff));dot(v,i,k,0,0xffffff);
        }
        return;
    }
    disk_scene(v);axis_guide(v,0);
}

#include "omni_sites.inc"
static void unlink_pair(unsigned a,unsigned b){
    unsigned n=0;
    for(unsigned t=0;t<w->nb;t++){
        Pair p=w->links[t];
        if(!((p.a==a&&p.b==b)||(p.a==b&&p.b==a)))w->links[n++]=p;
    }
    w->extra.broken+=w->nb-n;w->nb=n;
}
/* Two-stage O2 + 2 H2 exchange on isolated pairs. Each site is consumed
   at most once in a substep, matching the reaction resource constraint. */
static void react(double reach){
    int *mate=neigh.mate;double active=w->catalyst?.04:.16;
    for(unsigned i=0;i<w->n;i++)mate[i]=-1;
    for(unsigned k=0;k<w->nb;k++){
        int a=w->links[k].a,b=w->links[k].b;
        if(mate[a]!=-1)mate[a]=-2;else mate[a]=b;
        if(mate[b]!=-1)mate[b]=-2;else mate[b]=a;
    }
    for(unsigned i=0;i<w->n;i++){
        if(mate[i]<0||mate[mate[i]]!=(int)i||w->body[i].heat<active||w->body[i].heat>=.65)mate[i]=-1;
    }
    for(unsigned a=0;a<w->n;a++){
        int b=mate[a];if(b<(int)a||mate[b]!=(int)a||w->body[a].sym||w->body[b].sym)continue;
        int x=-1,y=-1;double near=reach*reach;
        for(unsigned i=0;i<w->n;i++){
            int j=mate[i];if(j<0||mate[j]!=(int)i||w->body[i].sym!=1||w->body[j].sym!=1)continue;
            double d=d2(w->body+a,w->body+i);
            if(d<near&&d2(w->body+b,w->body+j)<sq(reach)){x=i;y=j;near=d;}
        }
        int stage=x>=0?1:2;if(x>=0)unlink_pair(x,y);
        else {
            for(int h=0;h<2;h++){
                near=sq(reach);
                for(unsigned i=0;i<w->n;i++){
                    int j=mate[i];if(j<0||mate[j]!=(int)i||w->body[i].sym!=1||w->body[j].sym||x==(int)i)continue;
                    double d=d2(w->body+(h?(unsigned)b:a),w->body+i);
                    if(d<near){if(h)y=i;else x=i;near=d;}
                }
            }
            if(x<0||y<0)continue;
        }
        unlink_pair(a,b);link(min(a,x),max(a,x));link(min(b,y),max(b,y));
        mate[a]=mate[b]=mate[x]=mate[y]=-1;w->exchanges++;w->scene.last_exchange=stage;
        w->body[a].heat+=.02;w->body[b].heat+=.02;w->body[x].heat+=.02;w->body[y].heat+=.02;
    }
}
static int element(const char *s){
    static const char *const names[]={"hydrogen","oxygen","carbon","nitrogen"};
    int k=FIND(s,names);return k<0?FIND(s,elements):k;
}
static int inject(int sym,int count,double charge,const Site *recipe){
    if((!recipe&&sym<0)||count<1||count>BODIES-(int)w->n||!RANGE(charge,-2,2))return 0;
    unsigned start=w->n;w->tail=0;
    Rng *r=&seed_stream;
    seed(r,w->seed^(w->tick*2654435761u)^(start*48271u)^(w->batches++*69069u));
    double speed=root(w->physics?w->param[GRAV]*256*(1.515+(w->confine?1.6:0)):.14);
    double spacing=max(.053,w->param[DIST])*cbrt01(256./(w->n+count));
    double p[3]={0},vel[3]={0};
    for(int i=0;i<count;i++){
        if(!recipe||i==0){
            double angle=TAU*rnd(r),rad=1.08*root(1-sq(cbrt01(rnd(r))));
            p[0]=rad*cosine(angle);p[1]=recipe?.46:gauss(r)*.065;p[2]=rad*sine(angle);
            vel[0]=-speed*p[2]+gauss(r)*.04;vel[1]=gauss(r)*.04;vel[2]=speed*p[0]+gauss(r)*.04;
        }
        Body *b=w->body+w->n++;
        AX {b->p[k]=p[k];b->v[k]=vel[k];}
        if(recipe){
            const Site *s=recipe+i;sym=s->sym;charge=s->q;
            b->p[0]+=spacing*s->x;b->p[1]+=spacing*s->y;b->p[2]+=spacing*s->z;
            if(s->parent>=0)link(start+s->parent,start+i);
        }
        b->q=charge;b->heat=recipe?.20:.12;b->sym=sym;b->mass=.6+.8*rnd(r);
    }
    if(w->confine){center(0);center(1);}
    return 1;
}
static int matter(char **a,int n){
    char *op=a[1];int id=integer(a[2]);double x=decimal(a[2]);
    if(EQ(a[0],"particle")&&EQ(op,"inspect")&&n==3&&id>=0&&id<(int)w->n){
        w->selected=id;w->scene.resource=0;w->chosen=~0u;Body *b=w->body+id;print(elements[b->sym]);real(" mass ",b->mass);real(" heat ",b->heat);real(" charge ",b->q);nl();
        print("Position");AX real(" ",b->p[k]);nl();print("Velocity");AX real(" ",b->v[k]);nl();
        return 1;
    }
    if(!w->mode){print("Select universe mode sandbox first.\n");return 1;}
    if(EQ(a[0],"particle")){
        if((EQ(op,"create")||EQ(op,"add"))&&RANGE(n,3,5)){
            if(!inject(element(a[2]),n>=4?integer(a[3]):1,n==5?decimal(a[4]):0,0))return 0;
        }else if(EQ(op,"edit")&&w->mode==2&&(n==7||n==13)&&id>=0&&id<(int)w->n){
            int sym=element(a[3]);double m=decimal(a[4]),q=decimal(a[5]),heat=decimal(a[6]);
            if(sym<0||!RANGE(m,.05,100)||!RANGE(q,-2,2)||!RANGE(heat,0,8))return 0;
            Body b=w->body[id];b.mass=m;b.q=q;b.heat=heat;b.sym=sym;
            if(n==13)AX {
                b.p[k]=decimal(a[k+7]);b.v[k]=decimal(a[k+10]);
                if(!RANGE(b.p[k],-8,8)||!RANGE(b.v[k],-2,2))return 0;
            }
            unsigned cnt=0,edges=0;
            for(unsigned i=0;i<w->nb;i++){
                Pair p=w->links[i];if((p.a==id||p.b==id)&&++edges>valence[sym])continue;
                w->links[cnt++]=p;
            }
            w->extra.broken+=w->nb-cnt;w->nb=cnt;w->body[id]=b;if(w->confine){center(0);center(1);}
        }else return 0;
    }else if(EQ(a[0],"molecule")&&w->chem&&(n==2||(n==3&&EQ(op,"create")))){
        unsigned i=0;for(;i<LEN(recipes);i++)if(EQ(a[n-1],recipes[i].id))break;
        if(i<LEN(recipes)){
            if(!inject(0,recipes[i].count,0,recipes[i].sites))return 0;
        }else{
            Site chain[12];int count=0;
            char *symbol=a[n-1];
            for(;;){
                char *next=symbol;while(*next&&*next!='-')next++;
                int more=*next!=0;if(more)*next++=0;
                int sym=FIND(symbol,elements);
                if(count>=12||sym<0||valence[sym]<(count&&more?2:1))return 0;
                chain[count]=(Site){sym,count-1,0,0,count%2?.25:-.25,0};count++;
                if(!more)break;
                symbol=next;
            }
            for(int k=0;k<count;k++)chain[k].x=.8660254*(k-(count-1)*.5);
            if(count<2||!inject(0,count,0,chain))return 0;
        }
    }else if(EQ(a[0],"matter")){
        int key=FIND(op,params);
        if(n==3&&key>=ELECTRIC&&RANGE(x,low[key],high[key]))w->param[key]=x;
        else if(n==3&&EQ(op,"precision")&&(id==6||id==8||id==10||id==12))w->precision=id;
        else if(n==6&&EQ(op,"fields")){
            double f[3];
            for(int i=0;i<3;i++){f[i]=decimal(a[2+i]);if(!RANGE(f[i],low[ELECTRIC+i],high[ELECTRIC+i]))return 0;}
            int p=integer(a[5]);if(p!=6&&p!=8&&p!=10&&p!=12)return 0;
            w->precision=p;for(int i=0;i<3;i++)w->param[ELECTRIC+i]=f[i];
        }
        else if(n==3&&EQ(op,"heat")&&RANGE(x,-1,1)){for(unsigned i=0;i<w->n;i++)w->body[i].heat=limit(w->body[i].heat+x,0,8);}
        else if(n==3&&EQ(op,"reactor")&&toggle(a[2])>=0)w->reactor=toggle(a[2]);
        else if(n==3&&EQ(op,"catalyst")&&toggle(a[2])>=0)w->catalyst=toggle(a[2]);
        else if(n==4&&EQ(op,"reaction")&&toggle(a[2])>=0&&toggle(a[3])>=0){w->reactor=toggle(a[2]);w->catalyst=toggle(a[3]);}
        else if(EQ(op,"status")&&n==2){
            print(w->n>400?"Cloud mesh":"Direct pairs");num("  Resolution ",w->precision);
            nl();show_metrics();
        }else return 0;
    }else return 0;
    w->view=DISK;status();return 1;
}

/* Validate a complete staged image before replacing the destination world. */
static int valid_profile(const Plane *p,int i){
    if(p->man_a<0||p->man_b<=p->man_a||p->man_b>=i||!RANGE(p->sliced,0,1)||!RANGE(p->cut,0,i-1)||
        !RANGE(p->offset,-1.42,1.42)||p->a<0||p->b<=p->a||p->b>=i||p->c < -1||
        !RANGE(p->theta,0,TAU)||!RANGE(p->phi,0,TAU)||!RANGE(p->rate,-.2,.2))return 0;
    return p->c==-1||(p->d>p->c&&p->d<i&&p->a!=p->c&&p->a!=p->d&&p->b!=p->c&&p->b!=p->d);
}
static int validate(const World *m){
    if(m->optics.focus>1||!RANGE(m->optics.yaw,-TAU,TAU)||
       !RANGE(m->optics.tilt,-1.55,1.55)||!RANGE(m->optics.scale,.2,5))return 0;
    if(!journal_ok(m)||m->scene.resource>RESOURCES||m->scene.last_exchange>2)return 0;
    if(m->extra.qrng.k>624||m->extra.shots>8192||m->extra.sreads>m->extra.reads||
       m->extra.sgates>m->applied||!RANGE(m->extra.qrng.cached,-20,20))return 0;
    if(!RANGE(m->rng.cached,-20,20)||!RANGE(m->potential,-1e25,1e25))return 0;
    if(!RANGE(m->mode,0,2)||!RANGE(m->view,0,ANALYTICS)||!RANGE(m->n,256,BODIES)||m->nb>BONDS||
       !RANGE(m->cap,2,AGENTS)||m->living>m->cap||m->rng.k>624||!RANGE(m->bits,2,12)||
       m->ng>64||!RANGE(m->dim,2,10)||m->playback>8||m->frame>=4||!RANGE(m->rate,-.2,.2)||!RANGE(m->depth,2,12))return 0;
    if(m->selected< -1||m->selected>=(int)m->n||!RANGE(m->zoom,.2,5)||!RANGE(m->yaw,-TAU,TAU)||
        !RANGE(m->pitch,-2.2,1.02))return 0;
    for(unsigned j=0;j<10;j++)for(unsigned i=0;i<2000;i++)AX if(!RANGE(m->trail[j][i][k],-1e7,1e7))return 0;
    if(!RANGE(m->climate,-1,1)||m->recovery>120||!RANGE(m->precision,6,12)||m->precision%2)return 0;
    for(int i=0;i<40;i++)if(m->code[i].kind>2)return 0;
    for(int i=0;i<30;i++)if(m->alerts[i]>=LEN(findings))return 0;
    for(int i=0;i<120;i++)if(!RANGE(m->recent[i].energy,-1e25,1e25))return 0;
    for(unsigned i=0;i<LEN(params);i++)if(!RANGE(m->param[i],low[i],high[i]))return 0;
    for(unsigned i=0;i<m->n;i++){
        const Body *b=m->body+i;
        if(b->sym>=LEN(elements)||!RANGE(b->mass,.05,100)||!RANGE(b->q,-2,2)||!RANGE(b->heat,0,8))return 0;
        AX if(!RANGE(b->p[k],-1e7,1e7)||!RANGE(b->v[k],-1e6,1e6))return 0;
    }
    for(unsigned i=0;i<m->nb;i++)if(m->links[i].a>=m->links[i].b||m->links[i].b>=m->n)return 0;
    for(unsigned i=0;i<m->living;i++){
        const Agent *a=m->agent+i;
        const Sensor *sensor=m->extra.sensor+i;
        for(int k=0;k<6;k++)if(!RANGE(sensor->obs[k],-1.01,1.01))return 0;
        AX if(!RANGE(sensor->action[k],-1.01,1.01))return 0;
        if(!RANGE(a->width,4,16)||a->width%4||!RANGE(a->depth,1,2)||!RANGE(a->energy,0,1e12))return 0;
        for(int j=0;j<5;j++)if(!RANGE(a->dna[j],tlo[j]-.000001,thi[j]+.000001))return 0;
        for(int j=0;j<275;j++)if(!RANGE(a->weights[j],-4,4))return 0;
        AX if(!RANGE(a->memory[k],-1,1))return 0;
        if(!RANGE(a->reward,-2,2)||!RANGE(a->baseline,-2,2))return 0;
        AX if(!RANGE(a->p[k],-1,1))return 0;
    }
    for(unsigned i=0;i<RESOURCES;i++)if(!RANGE(m->extra.resources[i],0,100))return 0;
    for(unsigned i=0;i<RESOURCES;i++)AX if(!RANGE(m->source[i][k],-1,1))return 0;
    for(int i=2;i<=10;i++)if(!valid_profile(m->rotation+i,i))return 0;
    if(!valid_profile(&m->study.saved_profile,m->dim)||m->study.saved_manual>1||
       !(m->study.bond_break>m->param[DIST])||m->study.bond_break>2||
       !RANGE(m->study.reproduction_threshold,0,1e6))return 0;
    AX if(!RANGE(m->study.initial_momentum[k],-1e12,1e12))return 0;
    for(unsigned i=0;i<m->ng;i++){
        Gate g=m->circuit[i];if(g.a>=m->bits||g.b>=m->bits||g.op>=LEN(gates)||!RANGE(g.angle,-1e5,1e5))return 0;
    }
    for(unsigned i=0;i<HIST;i++)if(!RANGE(m->kinetic[i],0,1e25)||m->population[i]>AGENTS||
        !RANGE(m->history[i].energy,-1e25,1e25))return 0;
    if(m->extra.last>(1u<<m->bits)||!RANGE(m->projection,0,2))return 0;
    if(m->extra.shots){
        unsigned total=0;for(unsigned i=0;i<(1u<<m->bits);i++)total+=m->extra.hits[i];
        if(total!=m->extra.shots)return 0;
    }
    double norm=0;
    for(unsigned i=0;i<(1u<<m->bits);i++)norm+=sq(m->wave[i].re)+sq(m->wave[i].im);
    return RANGE(norm,.98,1.02);
}
#include "omni_store.inc"
#include "omni_code.inc"
#include "omni_hx.inc"
#include "omni_jobs.inc"
static int dispatch(char **a,int n){
    if(EQ(a[0],"events")&&(n==1||(n==2&&EQ(a[1],"cross")))){show_events(n==2);return 1;}
    if(EQ(a[0],"jobs")||EQ(a[0],"experiments")||EQ(a[0],"experiment")||
        (EQ(a[0],"code")&&(EQ(a[1],"run")||EQ(a[1],"queue"))))return job_cmd(a,n);
    if(EQ(a[0],"code"))return code_lab(a,n);
    if(EQ(a[0],"engines")){engines(0);return 1;}
    if(EQ(a[0],"couplings")){engines(1);return 1;}
    char *cmd=a[0],*op=a[1],*arg=a[2];
    if(!n||EQ(cmd,"status")||(EQ(cmd,"universe")&&EQ(op,"status"))){status();return 1;}
    if(EQ(cmd,"help")){
        print("pause | resume | step [1-32] | speed 0.25/0.5/1/2\n"
              "view disk / life / cube / quantum / trend\n"
              "view network / histogram / circuit / bench\n"
              "view analytics | analytics [offset] | study report.json\n"
              "set bond_break 0.24 | set reproduction_threshold 1.55\n"
              "universe mode classic / advanced / sandbox\n"
              "physics / neural / evolution / chemistry on/off\n"
              "set gravity 0.00018 | analysis | reset [seed]\n"
              "particle create carbon 8 | molecule H2O\n"
              "matter reactor on | particle inspect 0\n"
              "quantum bell | quantum sample 128\n"
              "dimension set 4 | dimension plane xw\n"
              "experiment 240 | jobs | experiments | engines\n"
              "os save/load NAME | os files\n"
              "os files | os files all | os replace NAME\n"
              "os fromweb FILE.json | os toweb FILE.json\n"
              "events | events cross | quantum history\n"
              "os import NAME / os export NAME   (HX12)\n"
              "life habitat 256 0.4 16 auto | neural resize 1 16 2\n"
              "code templates | code run sort 512 | intelligence report\n"
              "trails on | arrows on | zoom 1.5 | dimension slice w 0.4\n"
              "focus on/off | camera reset | zoom in/out | orbit 0.1 0.25\n"
              "layers | layer gravity on | inspect | metrics\n"
              "capture scene.png | csv all.csv all\n"
              "png sky.png | csv stats.csv | frame disk.json\n");return 1;
    }
    if(n==2&&EQ(cmd,"study"))return export_study(op);
    if(EQ(cmd,"analytics")&&n<=2){
        int back=n==1?0:integer(op);
        if(back<0||(unsigned)back>=min(HIST,w->samples))return 0;
        w->view=ANALYTICS;show_reading(back);return 1;
    }
    if(n==2&&EQ(cmd,"png"))return save_png(op);
    if(n==2&&EQ(cmd,"capture"))return scene_photo(op,960,540);
    if(n==4&&(EQ(cmd,"png")||EQ(cmd,"capture")))return scene_photo(op,integer(a[2]),integer(a[3]));
    if(EQ(cmd,"layer")||EQ(cmd,"layers")||EQ(cmd,"inspect"))return scene_controls(a,n);
    if(EQ(cmd,"focus")||EQ(cmd,"zoom")||EQ(cmd,"camera")||EQ(cmd,"orbit")||EQ(cmd,"trails")||EQ(cmd,"arrows")||EQ(cmd,"bonds"))return camera_cmd(a,n);
    if(EQ(cmd,"quantum"))return quantum(a,n);
    if(EQ(cmd,"dimension"))return dimension(a,n);
    if(EQ(cmd,"life")||EQ(cmd,"genome")||((EQ(cmd,"neural")||EQ(cmd,"evolution"))&&toggle(op)<0))return life_cmd(a,n);
    if(EQ(cmd,"particle")||EQ(cmd,"matter")||EQ(cmd,"molecule"))return matter(a,n);
    if(EQ(cmd,"os")){
        if(n==3&&(EQ(op,"fromweb")||EQ(op,"toweb")))return web_io(arg,EQ(op,"fromweb"));
        if(n==3&&(EQ(op,"import")||EQ(op,"export")))return hx_io(arg,EQ(op,"import"));
        if(EQ(op,"status")){
            unsigned files=0;for(unsigned i=0;i<MC_FILES;i++)files+=ramfiles[i].used!=0;
            num("Files ",files);num(" / ",MC_FILES);num("  Tick ",w->tick);nl();return 1;
        }
        if(EQ(op,"files")&&n==2){checkpoint_files();return 1;}
        if(EQ(op,"files")&&n==3&&EQ(arg,"all")){ram_list();return 1;}
        if(EQ(op,"replace")&&n==3)return checkpoint(arg,3);
        if(n==3&&(EQ(op,"save")||EQ(op,"load")||EQ(op,"delete")))return checkpoint(arg,EQ(op,"delete")?2:EQ(op,"load"));
        return 0;
    }
    if(EQ(cmd,"metrics")||EQ(cmd,"diagnostics")){show_metrics();return 1;}
    if(EQ(cmd,"analysis")){analysis();return 1;}
    if(EQ(cmd,"intelligence"))return intel(op);
    if(EQ(cmd,"csv")||EQ(cmd,"frame"))return export_rows(a,n);
    if(EQ(cmd,"universe")&&EQ(op,"mode")&&n==3){
        int m=FIND(arg,modes);if(m<0)return 0;
        unsigned current=w->seed;w=worlds+m;if(!w->n)init(m,current);
    }else if(EQ(cmd,"view")&&n==2&&FIND(op,views)>=0)w->view=FIND(op,views);
    else if(EQ(cmd,"step")&&n<=2){
        int count=n==1?1:integer(op);if(!RANGE(count,1,32))return 0;
        w->running=0;while(count--)advance();
    }else if(EQ(cmd,"pause")||EQ(cmd,"resume"))w->running=EQ(cmd,"resume");
    else if(EQ(cmd,"speed")&&n==2){
        double s=decimal(op);if(s!=.25&&s!=.5&&s!=1&&s!=2)return 0;
        w->playback=s*4;
    }else if(EQ(cmd,"reset")||EQ(cmd,"defaults")){
        double v=EQ(cmd,"defaults")?42:n==1?w->seed:decimal(op);
        if(!RANGE(v,0,4294967295.)||(unsigned)v!=v)return 0;
        reseed_world((unsigned)v,EQ(cmd,"defaults"));
    }else if((EQ(cmd,"start")||EQ(cmd,"stop"))&&EQ(op,"universe")){w->active=EQ(cmd,"start");event_begin(w->active?"Universe enabled":"Universe paused");}
    else if((EQ(cmd,"set")||(EQ(cmd,"physics")&&EQ(op,"gravity")))&&n==3){
        int i=FIND(op,params);double x=decimal(arg);
        if(EQ(op,"bond_break")&&x>w->param[DIST]&&x<=2){w->study.bond_break=x;real("Bond break ",x);nl();return 1;}
        if(EQ(op,"reproduction_threshold")&&RANGE(x,0,1e6)){w->study.reproduction_threshold=x;real("Reproduction threshold ",x);nl();return 1;}
        if(i<0||i>=ELECTRIC||!RANGE(x,low[i],high[i])||(i==DIST&&x>=w->study.bond_break))return 0;
        w->param[i]=x;real(op,x);nl();LogLine l=event_begin(op);log_word(&l," set to ");log_word(&l,arg);
    }else if(n==2&&toggle(op)>=0){
        int value=toggle(op);
        if(EQ(cmd,"physics"))w->physics=value;
        else if(EQ(cmd,"chemistry")){w->chem=value;if(!value)w->nb=0;}
        else if(EQ(cmd,"neural"))w->neural=value;
        else if(EQ(cmd,"confinement"))w->confine=value;
        else if(EQ(cmd,"evolution"))w->life=value;
        else return 0;
        LogLine l=event_begin(cmd);log_char(&l,32);log_word(&l,op);
    }else return 0;
    status();return 1;
}
void omni_cmd(const char *line){APP11_VOID(A_OMNI) 
    ensure();
    char buf[1025],*a[16];int n=0,j=0;
    for(int i=0;i<16;i++)a[i]="";
    while(*line){
        while(*line==' '||*line=='\t')line++;
        if(!*line)break;
        if(n>=16)goto invalid;
        a[n++]=buf+j;
        while(*line&&*line!=' '&&*line!='\t'){
            if(j>=1024)goto invalid;
            char c=*line++;buf[j++]=RANGE(c,'A','Z')?c+32:c;
        }
        buf[j++]=0;
    }
    if(n>=2&&(EQ(a[0],"v11")||EQ(a[0],"v12"))){
        if(EQ(a[1],"status")){engines(1);return;}
        if(EQ(a[1],"snapshot")||EQ(a[1],"restore")){a[0]="os";a[1]=EQ(a[1],"snapshot")?"save":"load";}
        else{for(int i=1;i<n;i++)a[i-1]=a[i];a[--n]="";}
    }
    if(dispatch(a,n))return;
invalid:
    print("Invalid Omniverse command or value. Try help.\n");
}

void omni_speeds(double *values,unsigned count){APP11_VOID(A_OMNI) 
    ensure();
    for(unsigned i=0;i<count;i++){
        const Body *b=&w->body[i%w->n];
        double s=sq(b->v[0])+sq(b->v[1])+sq(b->v[2]);
        double v;
        __asm__ volatile("sqrtsd %1,%0":"=x"(v):"x"(s));
        values[i]=(v>=0&&v<=1e12)?v:0;
    }
}
