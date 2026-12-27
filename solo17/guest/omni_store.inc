/* R6 #1. Zero-run/literal packing of fixed-layout, pointer-free state.
   Each file group has one length, layout size and data checksum. */
static uint32_t digest(const uint8_t *p,unsigned n){
    uint32_t a=2166136261u;while(n--)a=(a^*p++)*16777619u;return a;
}
static int pack(void){
    unsigned out=sizeof(SaveHeader),j=0;
    const uint8_t *p=(const uint8_t *)w;
    while(j<sizeof(World)){
        unsigned start=j;
        while(j<sizeof(World)&&j-start<32767&&!p[j])j++;
        int zeros=j-start>=4;
        if(!zeros){
            while(j<sizeof(World)&&j-start<32767){
                if(j+3<sizeof(World)&&!(p[j]|p[j+1]|p[j+2]|p[j+3]))break;
                j++;
            }
        }
        unsigned len=j-start;
        if(!len||out+2+(zeros?0:len)>sizeof archive.data)return 0;
        archive.data[out++]=len;archive.data[out++]=(len>>8)|(zeros?128:0);
        if(!zeros){copy(archive.data+out,p+start,len);out+=len;}
    }
    archive.h=(SaveHeader){0x36584d4f,out,sizeof(World),digest(archive.data+sizeof(SaveHeader),out-sizeof(SaveHeader))};
    return 1;
}
static Body promote_body(const LegacyBody *a){
    Body b={.mass=a->mass,.q=a->q,.heat=a->heat,.sym=a->sym};
    AX {b.p[k]=a->p[k];b.v[k]=a->v[k];}
    return b;
}
static Gate promote_gate(LegacyGate g){return (Gate){g.op,g.a,g.b,g.angle};}
static int promote_world(unsigned size){
    LegacyWorld *old=&archive.legacy;
    World *m=&work.checkpoint;
    /* The compressed bytes have already passed the length and digest
       checks. Reuse the input buffer for the old representation. */
    clear(old,sizeof *old);copy(old,m,size);clear(m,sizeof *m);
    _Static_assert(offsetof(World,body)==offsetof(LegacyWorld,body),"prefix");
    copy(m,old,offsetof(World,body));
    if(m->n>BODIES||old->living>AGENTS||!RANGE(old->bits,2,12)||old->ng>64)return 0;
    for(unsigned i=0;i<m->n;i++)m->body[i]=promote_body(&old->body[i]);
#define KEEP(field) copy(&m->field,&old->field,sizeof m->field)
    KEEP(links);KEEP(living);KEEP(cap);KEEP(births);KEEP(deaths);KEEP(next);
    KEEP(food);KEEP(decisions);KEEP(mutations);m->climate=old->climate;
    KEEP(ready);KEEP(recovery);KEEP(adaptive);KEEP(losses);KEEP(shifts);KEEP(updates);
    for(unsigned i=0;i<m->living;i++){
        Agent *a=&m->agent[i];const LegacyAgent *o=&old->agent[i];
        AX {a->p[k]=o->p[k];a->memory[k]=o->memory[k];}
        for(int k=0;k<5;k++)a->dna[k]=o->dna[k];
        for(int k=0;k<275;k++)a->weights[k]=o->weights[k];
        a->energy=o->energy;a->reward=o->reward;a->baseline=o->baseline;
        a->id=o->id;a->age=o->age;a->gen=o->gen;a->meals=o->meals;
        a->parent=o->parent;a->founder=o->founder;a->width=o->width;a->depth=o->depth;
        Sensor *t=m->extra.sensor+i;const LegacySensor *r=old->extra.sensor+i;
        t->site=r->site;t->observed=r->observed;
        AX t->action[k]=r->action[k];
        for(int j=0;j<6;j++)t->obs[j]=r->obs[j];
    }
    for(int i=0;i<RESOURCES;i++){
        AX m->source[i][k]=old->source[i][k];
        m->extra.resources[i]=old->extra.resources[i];
    }
    KEEP(rng);KEEP(monitor);KEEP(seen);KEEP(flags);KEEP(when);KEEP(alerts);
    KEEP(history);KEEP(recent);KEEP(samples);KEEP(population);
    for(int i=0;i<HIST;i++)m->kinetic[i]=old->kinetic[i];
    KEEP(dim);KEEP(spin);KEEP(projection);KEEP(rate);KEEP(depth);KEEP(rotation);
    KEEP(bits);KEEP(ng);KEEP(applied);KEEP(qseed);KEEP(qauto);KEEP(trail);
    for(unsigned i=0;i<m->ng;i++)m->circuit[i]=promote_gate(old->circuit[i]);
    for(unsigned i=0;i<(1u<<m->bits);i++)m->wave[i]=(Amp){old->wave[i].re,old->wave[i].im};
    KEEP(extra.qrng);KEEP(extra.shots);KEEP(extra.reads);KEEP(extra.sgates);KEEP(extra.sreads);
    KEEP(extra.last);KEEP(extra.broken);KEEP(extra.hits);
    KEEP(log);KEEP(scene);KEEP(optics);
#undef KEEP
    if(size<=offsetof(LegacyWorld,optics)){
        m->optics.yaw=m->yaw;m->optics.tilt=limit(m->pitch+.53,-1.55,1.55);m->optics.scale=m->zoom;
    }
    if(size==offsetof(LegacyWorld,extra)){
        for(int i=0;i<RESOURCES;i++)m->extra.resources[i]=1;
        seed(&m->extra.qrng,(uint64_t)m->seed+600);
    }
    rules_default(m);
    return validate(m);
}
static int unpack(void){
    unsigned n=archive.h.length,i=sizeof(SaveHeader),pos=0;
    if((archive.h.layout!=sizeof(World)&&archive.h.layout!=sizeof(LegacyWorld)&&archive.h.layout!=offsetof(LegacyWorld,optics)&&archive.h.layout!=offsetof(LegacyWorld,scene)&&archive.h.layout!=offsetof(LegacyWorld,log)&&archive.h.layout!=offsetof(LegacyWorld,extra))||n<i||n>sizeof archive.data||
       archive.h.check!=digest(archive.data+i,n-i))return 0;
    uint8_t *v=(uint8_t *)&work.checkpoint;
    while(i+2<=n){
        unsigned tag=archive.data[i]|(archive.data[i+1]<<8),length=tag&32767;i+=2;
        if(!length||pos+length>sizeof(World))return 0;
        if(tag&32768)clear(v+pos,length);
        else{if(i+length>n)return 0;copy(v+pos,archive.data+i,length);i+=length;}
        pos+=length;
    }
    if(i!=n||pos!=archive.h.layout)return 0;
    return pos==sizeof(World)?validate(&work.checkpoint):promote_world(pos);
}
/* Legacy native R5 checkpoints used a fixed prefix and a variable wave. */
typedef struct { float p[3],energy,speed,sense; unsigned id,age,gen; int8_t weights[83]; } Agent5;
typedef struct { int a,b,c,d; double theta,phi,rate; } Plane5;
typedef struct {
    unsigned batches,catalyst;
    int running,active,physics,chem,life,neural,confine,reactor,view,mode;
    unsigned seed,tick,n,nb,reactions,collisions,exchanges,playback,frame;
    double param[11],potential;
    LegacyBody body[320]; Pair links[640];
    unsigned living,cap,births,deaths,next,food,decisions,mutations;
    Agent5 agent[90]; float source[RESOURCES][3]; Rng rng;
    unsigned samples; float kinetic[64];uint16_t population[64];
    int dim,spin,projection;double rate,depth;
    Plane5 rotation[11];
    unsigned bits,ng,applied,qseed,qauto;
    LegacyGate circuit[64];LegacyAmp wave[4096];
} World5;
static int migrate5(const World5 *s){
    if(s->mode<0||s->mode>2||s->n>320||s->nb>640||s->living>90||s->cap>90||s->ng>64||!RANGE(s->bits,2,12)||!RANGE(s->dim,2,10))return 0;
    World *current=w;
    w=&work.checkpoint;init(s->mode,s->seed);
    World *m=w;w=current;
    m->batches=s->batches;m->catalyst=s->catalyst;
    m->running=s->running;m->active=s->active;m->physics=s->physics;m->chem=s->chem;
    m->life=s->life;m->neural=s->neural;m->confine=s->confine;m->reactor=s->reactor;m->view=s->view;
    m->tick=s->tick;m->n=s->n;m->nb=s->nb;m->reactions=s->reactions;m->collisions=s->collisions;
    m->exchanges=s->exchanges;m->playback=s->playback;m->frame=s->frame;m->potential=s->potential;
    copy(m->param,s->param,sizeof s->param);for(unsigned i=0;i<s->n;i++)m->body[i]=promote_body(s->body+i);copy(m->links,s->links,sizeof s->links);
    m->living=s->living;m->cap=s->cap;m->births=s->births;m->deaths=s->deaths;m->next=s->next;
    m->food=s->food;m->decisions=s->decisions;m->mutations=s->mutations;
    for(unsigned i=0;i<RESOURCES;i++)AX m->source[i][k]=s->source[i][k];
    copy(&m->rng,&s->rng,sizeof m->rng);
    for(unsigned i=0;i<s->living;i++){
        Agent *a=m->agent+i;const Agent5 *b=s->agent+i;
        a->width=8;a->depth=1;a->id=b->id;a->founder=b->id;a->parent=~0u;a->age=b->age;a->gen=b->gen;
        a->speed=b->speed;a->sense=b->sense;a->energy=b->energy;
        AX a->p[k]=b->p[k];
        for(unsigned j=0;j<83;j++)a->weights[j]=limit(b->weights[j]/31.,-4,4);
    }
    AX m->study.initial_momentum[k]=0;
    m->samples=min(s->samples,64);
    for(unsigned i=0;i<m->samples;i++){
        unsigned j=(s->samples-m->samples+i)%64;
        m->kinetic[i]=s->kinetic[j];m->population[i]=s->population[j];
    }
    m->dim=s->dim;m->spin=s->spin;m->projection=s->projection;m->rate=s->rate;m->depth=s->depth;
    for(int i=2;i<=10;i++)copy(m->rotation+i,s->rotation+i,sizeof(Plane5));
    m->bits=s->bits;m->ng=s->ng;m->applied=s->applied;m->qseed=s->qseed;m->qauto=s->qauto;
    for(unsigned i=0;i<s->ng;i++)m->circuit[i]=promote_gate(s->circuit[i]);
    for(unsigned i=0;i<(1u<<s->bits);i++)m->wave[i]=(Amp){s->wave[i].re,s->wave[i].im};
    cache_profile(m);
    return validate(m);
}
static void suffix(char *p,unsigned i,int legacy){
    if(legacy){p[0]='a'+i;p[1]=0;return;}
    p[0]='0'+(i/100);p[1]='0'+(i/10)%10;p[2]='0'+i%10;p[3]=0;
}
static void checkpoint_files(void){
    unsigned count=0;
    for(unsigned i=0;i<MC_FILES;i++){
        const struct mc_ramfile *r=ramfiles+i;
        if(!r->used||!r->binary||r->length<sizeof(SaveHeader))continue;
        const char *p=r->name;
        unsigned n=0;while(p[n])n++;
        if(n<10||p[0]!='o'||p[1]!='m'||p[2]!='n'||p[3]!='i'||p[4]!='/'||!EQ(p+n-4,".000"))continue;
        SaveHeader h;copy(&h,r->data,sizeof h);if(h.magic!=0x36584d4f)continue;
        for(unsigned j=5;j<n-4;j++)putc(p[j]);
        num("  bytes ",h.length);nl();count++;
    }
    num("Checkpoint headers ",count);nl();
}
static int checkpoint(const char *id,int action){
    char path[MC_NAME]="omni/";unsigned at=5;
    if(!ram_path(id))return 0;
    while(*id&&at<MC_NAME-5)path[at++]=*id++;
    if(*id)return 0;
    path[at++]='.';
    unsigned prior=0;
    if(action){
        suffix(path+at,0,0);int old=ram_index(path)<0;
        if(action==3&&old)return 0;
        unsigned bytes=old?sizeof(World5):sizeof(archive.data),parts=0;
        for(unsigned off=0;off<bytes;off+=MC_DATA){
            suffix(path+at,parts++,old);int k=ram_index(path);
            if(k<0||!ramfiles[k].binary)return 0;
            unsigned n=ramfiles[k].length;if(n>MC_DATA||n+off>sizeof archive.data)return 0;
            copy(archive.data+off,ramfiles[k].data,n);
            if(!off&&!old){
                if(n<sizeof(SaveHeader)||archive.h.magic!=0x36584d4f||archive.h.length>sizeof archive.data)return 0;
                bytes=archive.h.length;
            }
            if(old&&off<offsetof(World5,wave)&&off+n>=offsetof(World5,wave)){
                unsigned bits=((World5 *)archive.data)->bits;if(!RANGE(bits,2,12))return 0;
                bytes=offsetof(World5,wave)+(1u<<bits)*sizeof(LegacyAmp);
            }
            if(n!=min(MC_DATA,bytes-off))return 0;
        }
        if(!(old?migrate5((World5 *)archive.data):unpack()))return 0;
        if(action==2){
            for(unsigned i=0;i<parts;i++){
                suffix(path+at,i,old);int slot=ram_index(path);
                if(slot>=0)clear(&ramfiles[slot],sizeof ramfiles[slot]);
            }
            print("Removed checkpoint from RAM\n");return 1;
        }
        if(action==3)prior=parts;
        else{
            w=&worlds[work.checkpoint.mode];copy(w,&work.checkpoint,sizeof(World));path[at-1]=0;
            print(old?"Migrated R5 ":"Restored ");print(path+5);nl();
        }
    }
    if(!action||prior){
        if(!pack()){print("Checkpoint exceeds RAMFS capacity. Export selected data instead.\n");return 1;}
        unsigned bytes=archive.h.length,need=(bytes+MC_DATA-1)/MC_DATA,room=0;
        for(unsigned i=0;i<MC_FILES;i++)room+=!ramfiles[i].used;
        if(room+prior<need){num("Free files required ",need-prior);nl();return 1;}
        suffix(path+at,0,1);if(ram_index(path)>=0)return 0;
        for(unsigned i=prior;i<need;i++){suffix(path+at,i,0);if(ram_index(path)>=0){print("Choose a new checkpoint name\n");return 1;}}
        /* The old chain has passed unpack(), and all slots and names have
           been reserved. This synchronous path cannot yield to another writer. */
        for(unsigned i=0;i<prior;i++){
            suffix(path+at,i,0);int slot=ram_index(path);
            clear(ramfiles+slot,sizeof ramfiles[slot]);
        }
        for(unsigned off=0;off<bytes;off+=MC_DATA){
            suffix(path+at,off/MC_DATA,0);
            if(!ram_binary(path,archive.data+off,min(bytes-off,MC_DATA)))return 0;
        }
        num("Saved blocks ",need);print(". Use kernel save to persist.\n");
    }
    status();return 1;
}
