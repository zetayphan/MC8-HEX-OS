/* Hex Omniverse X life.py. Row-major weights, last column is the bias.
   Input 6, first layer up to 16, optional second layer up to 8, output 3. */
typedef struct {int cols,rows,offset;} Layer;
static int layout(int width,int depth,Layer r[3]){
    r[0]=(Layer){6,width,0};
    r[1]=(Layer){width,depth==2?min(width,8):0,width*7};
    r[2]=(Layer){depth==2?r[1].rows:width,3,r[1].offset+r[1].rows*(width+1)};
    return r[2].offset+3*(r[2].cols+1);
}
static void network(Agent *a,int width,int depth){
    Layer old[3],out[3];double values[275]={0};
    layout(a->width,a->depth,old);layout(width,depth,out);
    for(int t=0;t<3;t++)for(int i=0;i<out[t].rows;i++){
        int from=old[t].offset+i*(old[t].cols+1),to=out[t].offset+i*(out[t].cols+1);
        for(int j=0;j<=out[t].cols;j++){
            int bias=j==out[t].cols;
            values[to+j]=(a->width&&i<old[t].rows&&(bias||j<old[t].cols))?
                a->weights[from+(bias?old[t].cols:j)]:(2*rnd(&w->rng)-1);
        }
    }
    copy(a->weights,values,sizeof values);a->width=width;a->depth=depth;
}
static void founder(Agent *a){
    clear(a,sizeof *a);a->id=w->next++;w->extra.sensor[a-w->agent]=(Sensor){.site=a->id};a->founder=a->id;a->parent=~0u;
    AX a->p[k]=1.3*rnd(&w->rng)-.65;
    a->energy=1.1;a->speed=.3+1.1*rnd(&w->rng);a->sense=.08+.22*rnd(&w->rng);
    double u=.5+.61803398875*a->id;
    a->niche=2*(u-(uint64_t)u)-1;a->retention=.65;a->learning=.55;
    network(a,8,1);
}
static void populate(void){
    seed(&w->rng,(uint64_t)w->seed+1000);w->living=24;w->cap=w->mode?160:90;
    w->adaptive=w->mode!=0;w->recovery=8;
    for(unsigned i=0;i<w->living;i++)founder(w->agent+i);
    for(int i=0;i<RESOURCES;i++)w->extra.resources[i]=1;
    for(int i=0;i<RESOURCES;i++)AX w->source[i][k]=1.6*rnd(&w->rng)-.8;
}
static double activate(double x){
    /* tanh via a reduced argument and the double angle identity. Keeping
       |z| <= 1/8 puts the rational remainder below binary64 rounding. */
    if(x>=20||x<=-20)return x<0?-1:1;
    int halves=0;
    while(x>.125||x<-.125){x*=.5;halves++;}
    double z=x*x;
    x=x*(135135+z*(17325+z*(378+z)))/(135135+z*(62370+z*(3150+z*28)));
    while(halves--)x=2*x/(1+x*x);
    return x;
}
static unsigned species(const Agent *a){return a->niche< -1./3?0:a->niche>1./3?2:1;}
static void census(unsigned c[3]){
    c[0]=c[1]=c[2]=0;
    for(unsigned i=0;i<w->living;i++)c[species(w->agent+i)]++;
}
static void losses(unsigned old[3]){
    unsigned c[3];census(c);
    AX if(!c[k]&&old[k])w->losses[k]++;
}
static unsigned capacity(void){
    if(!w->adaptive||!w->mode)return w->cap;
    double sum=0;for(unsigned i=0;i<RESOURCES;i++)sum+=w->extra.resources[i];
    double supply=2*sum*(w->param[GAIN]/.42)*(.006/max(.001,w->param[META]))*16/(8+w->recovery);
    return (unsigned)limit(supply+.5,2,w->cap);
}
static const char *const traits[]={"speed","sense","niche","retention","learning"};
static const char *const groups[]={"Frost","Lumen","Ember"};
static const double tlo[]={.1,.04,-1,0,0},thi[]={2,.5,1,.95,1},sigma[]={.5,.12,.52,.24,.27};
static unsigned random_site(void){
    unsigned bits=0,site;
    for(unsigned n=w->n;n;n>>=1)bits++;
    if(!bits)return 0;
    do{site=draw(&w->rng)>>(32-bits);}while(site>=w->n);
    return site;
}
static void child(Agent *b,Agent *a){
    w->extra.sensor[b-w->agent]=(Sensor){.site=random_site()};
    double mutation=w->param[MUT];
    a->energy*=.5;*b=*a;
    b->id=w->next++;b->parent=a->id;b->gen++;b->age=b->meals=0;
    b->reward=b->baseline=0;
    AX {b->p[k]=limit(b->p[k]+.09*rnd(&w->rng)-.045,-.98,.98);b->memory[k]=0;}
    w->births++;
    if(w->mode){
        if(!mutation)return;
        for(int j=0;j<5;j++)b->dna[j]=limit(a->dna[j]+gauss(&w->rng)*sigma[j]*mutation,tlo[j],thi[j]);
        w->shifts+=species(a)!=species(b);
    }else{
        b->speed=limit(b->speed+.07*gauss(&w->rng),.1,2);
        b->sense=limit(b->sense+.015*gauss(&w->rng),.04,.5);
    }
    Layer l[3];int n=layout(b->width,b->depth,l);
    for(int j=0;j<n;j++)if(rnd(&w->rng)<.2){
        double value=limit(b->weights[j]+mutation*gauss(&w->rng),-4,4);
        w->mutations+=value!=b->weights[j];b->weights[j]=value;
    }
}
static double distance_to(Agent *a,int j){
    double d=0;AX d+=sq((double)a->p[k]-w->source[j][k]);return root(d);
}
static void adjust(Agent *a,Layer l,double *steps,double *inputs){
    for(int i=0;i<l.rows;i++){
        double *row=a->weights+l.offset+i*(l.cols+1);
        for(int j=0;j<=l.cols;j++)row[j]=limit(row[j]+steps[i]*(j==l.cols?1:inputs[j]),-4,4);
    }
}
static void forage(Agent *a){
    double dist=0,tilt=w->mode?.32*a->niche+.12*w->climate:0,best=1e9;int idx=-1;
    Sensor *trace=w->extra.sensor+(a-w->agent);
    AX trace->action[k]=0;
    a->reward=0;
    for(int j=0;j<RESOURCES;j++){
        if(w->mode&&((int32_t)(w->ready[j]-w->tick)>0||!w->extra.resources[j]))continue;
        double d=distance_to(a,j),cost=d/(1+(j%2?tilt:-tilt));
        if(cost<best){best=cost;idx=j;dist=d;}
    }
    if(idx<0)return;
    double *target=w->source[idx];
    if(dist<.065){
        double sign=idx%2?1:-1;
        if(w->mode)a->energy=min(4,a->energy+w->param[GAIN]*w->extra.resources[idx]*(1+.3*a->niche*sign)*(1+.35*w->climate*sign));
        else a->energy+=w->param[GAIN]*w->extra.resources[idx];
        w->food++;a->meals++;
        int center=rnd(&w->rng)<.65;
        AX {target[k]=limit((center?a->p[k]:0)+.64*rnd(&w->rng)-.32,-.95,.95);a->memory[k]*=a->retention;}
        w->ready[idx]=w->tick+w->recovery;
        return;
    }
    double x[4][16]={{0}},action[3],draws[3]={0};
    AX action[k]=x[0][k]=(target[k]-a->p[k])/dist;
    Layer l[3];layout(a->width,a->depth,l);
    if(w->neural){
        x[0][3]=min(dist,1);x[0][4]=limit(a->energy*.5,0,1);x[0][5]=min(a->age/300.,1);
        trace->observed=1;for(int i=0;i<6;i++)trace->obs[i]=x[0][i];
        for(int t=0;t<3;t++){
            if(!l[t].rows){copy(x[2],x[1],sizeof x[1]);continue;}
            for(int i=0;i<l[t].rows;i++){
                double *row=a->weights+l[t].offset+i*(l[t].cols+1);
                double sum=0;
                for(int j=0;j<l[t].cols;j++)sum+=row[j]*x[t][j];
                x[t+1][i]=activate(sum+row[l[t].cols]);
            }
        }
        AX {
            double y=x[3][k];
            if(w->mode){
                draws[k]=rnd(&w->rng)<.5*(1+y)?1:-1;
                y=a->memory[k]=a->retention*a->memory[k]+(1-a->retention)*draws[k];
            }
            action[k]=.8*action[k]+.2*y;
        }
        w->decisions++;
    }
    AX trace->action[k]=action[k];
    double stride=.018*a->speed;
    AX a->p[k]=limit(a->p[k]+stride*action[k],-.98,.98);
    if(!w->neural||!w->mode)return;
    double after=distance_to(a,idx),reward=limit((dist-after)/stride-.8+(after<.065?.5:0),-2,2);
    double rate=a->learning*(dist<a->sense?.018:.009),prior=a->baseline;
    a->reward=reward;a->baseline=.92*prior+.08*reward;
    if(!rate)return;
    double delta[3];AX delta[k]=rate*(reward-prior)*(draws[k]-x[3][k]);
    if(l[1].rows){
        double mid[8]={0};
        for(int i=0;i<l[1].rows;i++){
            AX mid[i]+=a->weights[l[2].offset+k*(l[2].cols+1)+i]*delta[k];
            mid[i]*=1-sq(x[2][i]);
        }
        adjust(a,l[1],mid,x[1]);
    }
    adjust(a,l[2],delta,x[2]);w->updates++;
}
static void evolve(void){
    unsigned born=0,alive=0,limit_n=capacity(),old[3];census(old);
    for(unsigned i=0;i<w->living;i++){
        Agent *a=w->agent+i;
        double mismatch=w->mode?.08*__builtin_fabs(a->niche-w->climate):0;
        a->age++;a->energy-=w->param[META]*(.5+a->speed+mismatch);
        forage(a);
        if(a->energy<=0||a->age>1800){w->deaths++;continue;}
        if(a->energy>=w->study.reproduction_threshold&&w->living+born<limit_n)child(w->agent+w->living+born++,a);
        if(alive!=i){w->agent[alive]=*a;w->extra.sensor[alive]=w->extra.sensor[i];}
        alive++;
    }
    for(unsigned i=0;i<born;i++){
        w->agent[alive+i]=w->agent[w->living+i];
        w->extra.sensor[alive+i]=w->extra.sensor[w->living+i];
    }
    w->living=alive+born;
    if(w->mode)losses(old);
    if(w->chosen!=~0u){
        unsigned j=0;while(j<w->living&&w->agent[j].id!=w->chosen)j++;
        if(j==w->living)w->chosen=~0u;
    }
}

static int life_cmd(char **a,int n){
    char *cmd=a[0],*op=a[1];int id=integer(a[2]);
    if((EQ(cmd,"life")&&EQ(op,"status"))||(EQ(cmd,"evolution")&&EQ(op,"species"))){
        unsigned c[3];census(c);
        for(unsigned t=0;t<3;t++){num(groups[t],c[t]);print("  ");}nl();
        num("Birth limit ",capacity());num(" / ",w->cap);num("  Learning steps ",w->updates);nl();
        num("Shifts ",w->shifts);num("  Extinctions ",w->losses[0]+w->losses[1]+w->losses[2]);nl();
        w->view=LIFE;return 1;
    }
    if(w->mode&&EQ(cmd,"life")&&EQ(op,"habitat")&&n==6){
        double c=decimal(a[3]);int wait=integer(a[4]);
        if(!RANGE(id,2,AGENTS)||id<(int)w->living||!RANGE(c,-1,1)||!RANGE(wait,0,120)||
           (!EQ(a[5],"fixed")&&!EQ(a[5],"auto")))return 0;
        w->cap=id;w->climate=c;w->recovery=wait;w->adaptive=EQ(a[5],"auto");
        num("Habitat updated. Birth limit ",capacity());nl();w->view=LIFE;return 1;
    }
    if(w->mode&&EQ(cmd,"life")&&EQ(op,"add")&&n==3&&RANGE(id,1,128)&&id+(int)w->living<=(int)w->cap){
        for(int i=0;i<id;i++){
            unsigned site=random_site();founder(w->agent+w->living);
            w->extra.sensor[w->living++].site=site;
        }
        w->view=LIFE;num("Population ",w->living);nl();return 1;
    }
    Agent *p=0;for(unsigned i=0;i<w->living;i++)if(w->agent[i].id==(unsigned)id)p=w->agent+i;
    if(!p)return 0;
    if(w->mode&&EQ(cmd,"neural")&&EQ(op,"resize")&&n==5){
        int width=integer(a[3]),depth=integer(a[4]);
        if(!RANGE(width,4,16)||width%4||!RANGE(depth,1,2))return 0;
        network(p,width,depth);
    }else if(w->mode&&EQ(cmd,"genome")&&EQ(op,"set")&&(n==5||n==8)){
        double data[5];unsigned old[3];census(old);
        int i=n==5?FIND(a[3],traits):0,last=n==5?i+1:5;
        if(i<0)return 0;
        for(int j=i;j<last;j++){
            data[j]=decimal(a[n==5?4:3+j]);
            if(!RANGE(data[j],tlo[j],thi[j]))return 0;
        }
        for(;i<last;i++)p->dna[i]=data[i];
        losses(old);
    }else if(n!=3||!EQ(op,"inspect"))return 0;
    w->chosen=p->id;w->view=EQ(cmd,"neural")?NETWORK:LIFE;num("Organism ",p->id);print("  ");print(groups[species(p)]);num("  Gen ",p->gen);num("  Age ",p->age);nl();
    real("Speed ",p->speed);real("  Sense ",p->sense);real("  Energy ",p->energy);nl();
    real("Reward ",p->reward);real("  Niche ",p->niche);num("  Meals ",p->meals);nl();
    num("Network 6 / ",p->width);if(p->depth==2)num(" / ",min(8,p->width));print(" / 3\n");
    return 1;
}
