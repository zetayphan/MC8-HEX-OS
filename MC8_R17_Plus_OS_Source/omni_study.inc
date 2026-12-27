/* Read-only analytical snapshots. This export serves the original studies
   and diagnostics consumers. It does not contain a restorable world. */
static void study_key(const char *key){HJson parent=hj_none;hj_get(&parent,key);}
static void study_real(const char *key,double value){study_key(key);hj_float(value);}
static void study_count(const char *key,unsigned value){study_key(key);hj_uint(value);}
static void study_bool(const char *key,unsigned value){study_key(key);hj_txt(value?"true":"false");}
static void study_text(const char *key,const char *value){study_key(key);hj_quote(value);}
static void study_vector(const char *key,const double *v,unsigned n,unsigned scale){
    study_key(key);hj_put('[');
    for(unsigned i=0;i<n;i++){
        double value=v[i];study_key(0);
        if(scale)hx_decimal(hj_none,&value,scale);else hj_float(value);
    }
    hj_put(']');
}
static void study_diagnostics(const Diagnostics *d){
    study_key("diagnostics");hj_put('{');
    study_real("kinetic",d->kinetic);study_real("potential",d->potential);
    study_real("chemical_potential",d->chemical);study_real("total_energy",d->total);
    study_vector("momentum",d->momentum,3,0);
    study_vector("initial_momentum",w->study.initial_momentum,3,0);
    study_count("collisions",w->collisions);study_count("bonds",w->nb);study_count("reactions",w->reactions);
    study_count("bond_breaks",w->extra.broken);study_count("organisms",w->living);study_count("births",w->births);
    study_count("deaths",w->deaths);study_count("food_eaten",w->food);
    study_real("average_fitness",nearest(d->fitness*1e4)/1e4);
    study_real("mean_steering",nearest(d->steering*1e4)/1e4);
    study_count("max_generation",d->generation);study_bool("neural_enabled",w->neural);
    study_count("neural_decisions",w->decisions);study_count("neural_mutations",w->mutations);
    if(w->mode){
        study_real("thermal_energy",d->thermal);study_real("electric_energy",d->electric);
        study_real("pressure",d->pressure);study_real("temperature",d->temperature);
        study_real("charge",d->charge);study_real("mass",d->mass);
        study_real("rms_radius",d->radius);study_real("center_offset",d->center);
        study_count("chains",d->groups);study_count("largest_chain",d->largest);
        study_count("exchanges",w->exchanges);study_bool("crowded",w->crowded);
        study_text("solver",!w->physics?"Central":w->n<=400?"Direct":"Mesh");
        unsigned counts[3];census(counts);
        study_count("species",(counts[0]!=0)+(counts[1]!=0)+(counts[2]!=0));
        study_real("diversity",nearest(d->diversity*1e6)/1e6);
        study_count("extinctions",w->losses[0]+w->losses[1]+w->losses[2]);
        study_count("niche_shifts",w->shifts);study_count("lineages",d->lineages);
        study_count("capacity",capacity());study_count("neural_updates",w->updates);
        study_real("mean_reward",nearest(d->reward*1e6)/1e6);
    }
    hj_put('}');
}
static void study_plane(const char *key,int a,int b){
    if(a<0){study_key(key);hj_txt("null");return;}
    char name[]={axes[a],axes[b],0};study_text(key,name);
}
static void study_dimensions(void){
    static const char *const modes3[]={"perspective","orthographic","stereographic"};
    static const char *const labels[]={"Perspective","Orthographic","Stereographic"};
    Plane *p=&w->rotation[w->dim];Section s=section();
    study_key("dimension");hj_put('{');study_count("dimension",w->dim);
    study_bool("enabled",w->spin);study_real("speed",w->rate);
    study_real("depth",w->depth);study_text("mode",modes3[w->projection]);
    study_text("projection",w->dim<4?"3D coordinates":w->dim==4&&!w->projection?"4D perspective to 3D":labels[w->projection]);
    study_plane("plane",p->a,p->b);study_plane("manual",p->man_a,p->man_b);study_plane("second",p->c,p->d);
    study_bool("automatic",!(w->optics.manual_planes&(1u<<w->dim)));
    study_real("angle",p->theta);study_real("angle2",p->phi);study_real("speed2",p->rate);
    study_key("slice");
    if(p->sliced){
        char axis_name[]={axes[p->cut],0};hj_put('{');study_text("axis",axis_name);
        study_real("offset",p->offset);hj_put('}');
    }else hj_txt("null");
    study_key("planes");hj_put('[');
    for(int a=0;a<w->dim;a++)for(int b=a+1;b<w->dim;b++)study_plane(0,a,b);
    hj_put(']');
    study_real("extent",s.extent);study_count("vertex_count",s.n);study_count("edge_count",s.n*s.free/2);
    study_key("vertices");hj_put('[');
    for(int i=0;i<s.n;i++){
        /* Python itertools.product enumerates the final axis first. */
        unsigned id=0;for(int j=0;j<s.free;j++)id=(id<<1)|((i>>j)&1);
        double point[10]={0},xyz[3];vertex(&s,id,point);project_vertex(point,xyz);
        study_vector(0,xyz,3,10000000);
    }
    hj_put(']');study_key("edges");hj_put('[');
    for(int i=0;i<s.n;i++)for(int bit=1;bit<s.n;bit*=2)if(!(i&bit)){
        study_key(0);hj_put('[');study_count(0,i);study_count(0,i|bit);hj_put(']');
    }
    hj_put(']');hj_put('}');
}
static void study_neural(unsigned index){
    const Agent *a=&w->agent[index];const Sensor *t=&w->extra.sensor[index];
    hj_put('{');study_count("id",a->id);study_text("species",groups[species(a)]);
    study_count("founder",a->founder);study_key("parent");
    if(a->parent==~0u)hj_txt("null");else hj_uint(a->parent);
    study_count("generation",a->gen);study_count("meals",a->meals);study_real("energy",a->energy);
    study_vector("memory",a->memory,3,0);study_vector("action",t->action,3,0);
    study_real("reward",a->reward);study_real("baseline",a->baseline);
    study_key("dna");hj_put('{');for(int i=0;i<5;i++)study_real(traits[i],a->dna[i]);hj_put('}');
    study_bool("sampled",t->observed);study_count("width",a->width);study_count("depth",a->depth);
    Layer layout3[3];layout(a->width,a->depth,layout3);
    double in[16]={0},output[16]={0};
    if(t->observed)copy(in,t->obs,sizeof t->obs);
    study_key("layers");hj_put('[');study_vector(0,in,6,10000);
    for(int i=0;i<3;i++)if(layout3[i].rows){
        Layer L=layout3[i];
        for(int j=0;j<L.rows;j++){
            const double *r=a->weights+L.offset+j*(L.cols+1);double sum=0;
            for(int k=0;k<L.cols;k++)sum+=r[k]*in[k];
            output[j]=activate(sum+r[L.cols]);
        }
        copy(in,output,sizeof in);study_vector(0,in,L.rows,10000);
    }
    hj_put(']');study_key("weights");hj_put('[');
    for(int i=0;i<3;i++)if(layout3[i].rows){
        Layer L=layout3[i];study_key(0);hj_put('[');
        for(int j=0;j<L.rows;j++)study_vector(0,a->weights+L.offset+j*(L.cols+1),L.cols,10000);
        hj_put(']');
    }
    hj_put(']');hj_put('}');
}
static void study_life(const Diagnostics *d){
    unsigned counts[3];census(counts);
    study_key("life");hj_put('{');study_count("cap",w->cap);study_count("capacity",capacity());
    study_count("available",d->available);study_count("recovery",w->recovery);
    study_bool("adaptive",w->adaptive);study_real("climate",w->climate);
    study_count("species",(counts[0]!=0)+(counts[1]!=0)+(counts[2]!=0));
    study_real("diversity",nearest(d->diversity*1e6)/1e6);
    study_count("extinctions",w->losses[0]+w->losses[1]+w->losses[2]);
    study_count("niche_shifts",w->shifts);study_count("lineages",d->lineages);
    study_count("neural_updates",w->updates);study_real("mean_reward",nearest(d->reward*1e6)/1e6);
    study_key("counts");hj_put('[');AX study_count(0,counts[k]);hj_put(']');
    study_key("agent");
    if(!w->living)hj_txt("null");
    else{
        unsigned n=0;while(n<w->living&&w->agent[n].id!=w->chosen)n++;
        study_neural(n<w->living?n:0);
    }
    hj_put('}');
}
static int export_study(const char *name){
    if(!ram_path(name)||ram_index(name)>=0||!validate(w))return 0;
    Diagnostics d=diagnostics();hj_in=0;hj_at=HX_OFF;hj_web=0;hj_bad=0;
    hj_put('{');study_text("mode",modes[w->mode]);study_count("seed",w->seed);study_count("tick",w->tick);
    study_bool("running",w->running);study_real("speed",w->playback*.25);
    study_count("samples",min(HIST,w->samples));study_diagnostics(&d);study_dimensions();study_life(&d);
    study_key("trends");hj_put('{');study_count("samples",min(w->seen,60));study_count("horizon",12);
    study_key("series");hj_put('{');
    for(int k=0;k<3;k++){
        Fit f;if(!trend(k,&f))continue;
        study_key(k==0?"bonds":k==1?"organisms":"energy");hj_put('{');
        study_real("slope",f.slope);study_real("r2",f.fit);
        study_real("forecast",f.prediction);study_real("residual",f.residual);hj_put('}');
    }
    hj_put('}');hj_put('}');
    HJson doc=hj_none;
    hx_history(doc);hx_events(doc);hx_intel(HOBJ(doc,"intelligence"));hx_code(HOBJ(doc,"code_lab"));
    hx_quantum(HOBJ(doc,"quantum"));
    if(!hj_bad){
        /* Add projected probabilities to the live register in this report. */
        hj_at--;study_key("probabilities");hj_put('[');double norm=0;
        for(unsigned i=0;i<sizeq();i++){double value=prob(i);study_real(0,value);norm+=value;}
        hj_put(']');study_real("norm",norm);study_key("basis");hj_put('[');
        for(unsigned i=0;i<sizeq();i++){
            study_key(0);hj_put('"');
            for(int bit=w->bits-1;bit>=0;bit--)hj_put('0'+((i>>bit)&1));
            hj_put('"');
        }
        hj_put(']');hj_put('}');
    }
    hj_put('}');
    if(hj_bad||mc_blob_write(name,archive.data+HX_OFF,hj_at-HX_OFF)<0)return 0;
    print("Study saved ");print(name);num("  bytes ",hj_at-HX_OFF);nl();
    return 1;
}
