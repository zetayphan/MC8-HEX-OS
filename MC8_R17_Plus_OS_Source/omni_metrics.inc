/* V14 matter.metrics and life.metrics. Reconstruct connected components
   from the current graph on demand, with no persistent physics mutation. */
typedef struct {
    double kinetic,potential,electric,thermal,chemical,total,pressure,temperature;
    double mass,charge,radius,center,momentum[3],diversity,reward,fitness,steering;
    unsigned groups,largest,lineages,available,generation;
} Diagnostics;
static int cluster_parent[BODIES];
static unsigned cluster_root(unsigned v){
    while(cluster_parent[v]>=0){
        unsigned p=cluster_parent[v];
        if(cluster_parent[p]>=0)cluster_parent[v]=cluster_parent[p];
        v=p;
    }
    return v;
}
static double chemical_energy(void){
    double length=w->param[DIST]*(w->mode?cbrt01(min(1,256./w->n)):1),sum=0;
    for(unsigned i=0;i<w->nb;i++){
        Pair p=w->links[i];sum+=sq(root(d2(w->body+p.a,w->body+p.b))-length);
    }
    return sum*.5*w->param[STIFF];
}
static Diagnostics diagnostics(void){
    field();
    Diagnostics d={.potential=w->potential,.electric=electric_energy,.chemical=chemical_energy()};
    double radius=0,weighted=0,c[3]={0};
    for(unsigned i=0;i<w->n;i++){
        const Body *b=w->body+i;cluster_parent[i]=-1;
        d.mass+=b->mass;d.charge+=b->q;weighted+=b->mass*b->heat;
        d.kinetic+=.5*b->mass*(sq(b->v[0])+sq(b->v[1])+sq(b->v[2]));
        radius+=b->mass*(sq(b->p[0])+sq(b->p[1])+sq(b->p[2]));
        AX{
            d.momentum[k]+=b->mass*b->v[k];c[k]+=b->mass*b->p[k];
        }
    }
    d.temperature=weighted/d.mass;d.thermal=w->mode?weighted*.015:0;
    d.total=d.kinetic+d.potential+(w->mode?d.thermal+d.chemical:0);
    d.radius=root(radius/d.mass);d.center=root(sq(c[0])+sq(c[1])+sq(c[2]))/d.mass;
    double sphere=max(.05,root(5./3)*d.radius);
    d.pressure=d.thermal/(TAU*sphere*sphere*sphere);
    for(unsigned i=0;i<w->nb;i++){
        unsigned a=cluster_root(w->links[i].a),b=cluster_root(w->links[i].b);
        if(a==b)continue;
        if(cluster_parent[a]>cluster_parent[b]){unsigned t=a;a=b;b=t;}
        cluster_parent[a]+=cluster_parent[b];cluster_parent[b]=a;
    }
    for(unsigned i=0;i<w->n;i++)if(cluster_parent[i]<-1){
        d.groups++;d.largest=max(d.largest,-cluster_parent[i]);
    }
    unsigned counts[3];census(counts);double n=max(1,w->living);
    AX if(counts[k]){double f=counts[k]/n;d.diversity-=f*ln(f)/ln(3);}
    for(unsigned i=0;i<w->living;i++){
        const Agent *a=w->agent+i;unsigned prior=0;
        for(unsigned j=0;j<i;j++)if(w->agent[j].founder==a->founder){prior=1;break;}
        d.lineages+=!prior;d.generation=max(d.generation,a->gen);
        d.reward+=a->reward/n;d.fitness+=a->energy/n;
        const double *v=w->extra.sensor[i].action;
        d.steering+=root(sq(v[0])+sq(v[1])+sq(v[2]))/n;
    }
    for(unsigned i=0;i<RESOURCES;i++)if(w->extra.resources[i]>0&&(!w->mode||w->ready[i]<=w->tick))d.available++;
    return d;
}
static void show_metrics(void){
    Diagnostics d=diagnostics();
    real("Mass ",d.mass);real("  Charge ",d.charge);real("  Radius ",d.radius);nl();
    real("Center offset ",d.center);print("  Momentum");AX real(" ",d.momentum[k]);nl();
    real("Kinetic ",d.kinetic);real("  Field ",d.potential);real("  Total ",d.total);nl();
    real("Springs ",d.chemical);real("  Electric ",d.electric);real("  Thermal ",d.thermal);nl();
    if(w->mode){real("Heat ",d.temperature);real("  Pressure ",d.pressure);nl();}
    num("Groups ",d.groups);num("  Largest ",d.largest);num("  Broken ",w->extra.broken);nl();
    if(w->scene.last_exchange)print(w->scene.last_exchange==1?"O2 + H2 -> 2 OH\n":"2 OH + H2 -> 2 H2O\n");
    num("Lineages ",d.lineages);num("  Food ready ",d.available);num("  Max gen ",d.generation);nl();
    real("Diversity ",d.diversity);real("  Fitness ",d.fitness);real("  Reward ",d.reward);nl();
    real("Mean steering ",d.steering);if(w->crowded)print("  Dense cells clipped");nl();
}
