/* Cloud-in-cell field corresponding to Omniverse matter._mesh.
   Recompute interpolation weights to keep scratch usage independent of N. */
typedef struct {double p[3],mass,charge,gravity[3],electric[3];} Node;
typedef struct {int count[3],step[3],offset[8],n;double bound[3],h[3],kernel[8];} Grid;
static Node nodes[12*6*12];
static void weights(double frac[3],double a[8]){
    for(int j=0;j<8;j++)a[j]=(j&1?frac[0]:1-frac[0])*(j&2?frac[1]:1-frac[1])*(j&4?frac[2]:1-frac[2]);
}
static int basis8(const Grid *g,const Body *b,double u[3],double a[8]){
    int first=0;
    AX {
        double t=(b->p[k]+g->bound[k])/g->h[k];
        int lower=limit((int)t,0,g->count[k]-2);
        u[k]=limit(t-lower,0,1);
        first+=g->step[k]*lower;
    }
    weights(u,a);return first;
}
static double mesh(double grav,double charge,double eps2){
    Grid g;
    int size=w->precision;
    g.count[0]=g.count[2]=size;g.count[1]=size/2;
    g.step[0]=1;g.step[1]=size;g.step[2]=size*size/2;g.n=size*g.step[2];
    AX {
        double bound=k==1?.4:1.25;
        for(unsigned i=0;i<w->n;i++){double x=w->body[i].p[k];bound=max(bound,x<0?-x:x);}
        g.bound[k]=bound;g.h[k]=2*bound/(g.count[k]-1);
    }
    for(int j=0;j<8;j++){
        double r2=eps2;int ix=0;AX if(j&(1<<k)){ix+=g.step[k];r2+=sq(g.h[k]);}
        g.offset[j]=ix;g.kernel[j]=1/root(r2);
    }
    clear(nodes,g.n*sizeof(Node));
    for(int i=0;i<g.n;i++)AX nodes[i].p[k]=g.h[k]*((i/g.step[k])%g.count[k]);
    double sg=0,se=0;
    for(unsigned i=0;i<w->n;i++){
        Body *b=w->body+i;double u[3],a[8];
        int base=basis8(&g,b,u,a);
        for(int j=0;j<8;j++){
            Node *t=nodes+base+g.offset[j];
            t->mass+=b->mass*a[j];t->charge+=b->q*a[j];
        }
        AX u[k]=2*u[k]*(1-u[k]);
        weights(u,a);double cross=0;
        for(int j=0;j<8;j++)cross+=a[j]*g.kernel[j];
        sg+=sq(b->mass)*cross;se+=sq(b->q)*cross;
    }
    double potential=0;
    for(int i=0;i<g.n;i++){
        Node *a=nodes+i;
        if(!a->mass)continue;
        sg-=sq(a->mass)/w->param[SOFT];se-=sq(a->charge)/w->param[SOFT];
        for(int j=i+1;j<g.n;j++){
            Node *b=nodes+j;if(!b->mass)continue;
            double r2=eps2;AX r2+=sq(a->p[k]-b->p[k]);
            double inv=1/root(r2),gf=grav*inv/r2,ef=charge*inv/r2;
            electric_energy+=inv*charge*a->charge*b->charge;
            potential+=inv*(charge*a->charge*b->charge-grav*a->mass*b->mass);
            AX {
                double dx=b->p[k]-a->p[k];
                a->gravity[k]+=dx*gf*b->mass;b->gravity[k]-=dx*gf*a->mass;
                a->electric[k]-=dx*ef*b->charge;b->electric[k]+=dx*ef*a->charge;
            }
        }
    }
    for(unsigned i=0;i<w->n;i++){
        Body *b=w->body+i;double u[3],a[8];
        int base=basis8(&g,b,u,a);
        for(int j=0;j<8;j++){
            Node *t=nodes+base+g.offset[j];
            AX work.p.acc[i][k]+=a[j]*(t->gravity[k]+t->electric[k]*b->q/b->mass);
        }
    }
    electric_energy-=.5*charge*se;
    return potential+.5*(grav*sg-charge*se);
}

/* Spatial hash. Fixed chains preserve the ascending input order within a cell.
   A node can be skipped when the original large-world crowd limit is hit. */
static struct {
    int first[32768],last[32768],next[BODIES],cell[BODIES][3];
    int mate[BODIES];
    unsigned degree[BODIES];uint16_t near[BODIES][4];
    Pair tmp[BONDS];unsigned sort[BODIES];
} neigh;
static unsigned bucket3(int x,int y,int z){return ((unsigned)x*73856093u^(unsigned)y*19349663u^(unsigned)z*83492791u)&32767;}
static int floor_g(double t){int x=t;return x-(x>t);}
static unsigned neighbors(double cutoff,double scale){
    unsigned pairs=0;
    clear(neigh.first,sizeof neigh.first);
    int cap=w->n>1024?64:(int)w->n;
    for(unsigned j=0;j<w->n;j++){
        int *p=neigh.cell[j];AX p[k]=floor_g(w->body[j].p[k]/cutoff);
        int local=0;
        for(int dx=-1;dx<=1;dx++)for(int dy=-1;dy<=1;dy++)for(int dz=-1;dz<=1;dz++){
            int x=p[0]+dx,y=p[1]+dy,z=p[2]+dz;
            for(int b=neigh.first[bucket3(x,y,z)];b;b=neigh.next[b-1]){
                int i=b-1,*c=neigh.cell[i];if(c[0]!=x||c[1]!=y||c[2]!=z)continue;
                if(!dx&&!dy&&!dz)local++;
                if(d2(w->body+i,w->body+j)<sq(cutoff)){
                    if(scale){advanced_pair(i,j,scale);continue;}
                    if(pairs==LEN(work.p.close)){w->crowded=1;return pairs;}
                    work.p.close[pairs++]=(Pair){i,j};
                }
            }
        }
        if(local>=cap){w->crowded=1;continue;}
        unsigned ix=bucket3(p[0],p[1],p[2]);
        if(!neigh.first[ix])neigh.first[ix]=j+1;else neigh.next[neigh.last[ix]-1]=j+1;
        neigh.last[ix]=j+1;neigh.next[j]=0;
    }
    return pairs;
}
static void remember(unsigned a,unsigned b){
    neigh.near[a][neigh.degree[a]++]=b;
    neigh.near[b][neigh.degree[b]++]=a;
}
static void order_bonds(void){
    for(int pass=0;pass<2;pass++){
        Pair *out=pass?w->links:neigh.tmp,*in=pass?neigh.tmp:w->links;
        clear(neigh.sort,w->n*sizeof *neigh.sort);
        for(unsigned i=0;i<w->nb;i++)neigh.sort[pass?in[i].a:in[i].b]++;
        unsigned pos=0;
        for(unsigned i=0;i<w->n;i++){unsigned c=neigh.sort[i];neigh.sort[i]=pos;pos+=c;}
        for(unsigned i=0;i<w->nb;i++)out[neigh.sort[pass?in[i].a:in[i].b]++]=in[i];
    }
}
