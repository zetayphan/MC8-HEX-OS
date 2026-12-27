/* Studio V12.3 structural model. Neighbors are the three positive
 * Cartesian directions on an open grid. Coordinates and similarities
 * follow the supplied server. Cells and trace buffers remain untouched. */
enum { TREND_SAMPLES=80 };
typedef struct {
    uint64_t tick;
    unsigned n,edges,overlaps,entropy,similarity,components,degree,pairs,unique,equal;
    unsigned changes[17];
} Sample;
typedef struct {
    Sample sample[TREND_SAMPLES];
    struct {unsigned a,b,dist;} pair[64];
    unsigned count,head,paused,selected,threshold,radius,watching,tab;
} Trend;
static Trend trend[LS_COUNT];
static double grid_log2(unsigned n){
    /* log(1+x) via atanh with a reduced argument of at most 1/3. */
    unsigned k=0;while((2u<<k)<=n)k++;
    double v=(double)n/(1u<<k),t=(v-1)/(v+1),sq=t*t,sum=t;
    for(unsigned i=3;i<=25;i+=2){t*=sq;sum+=t/i;}
    return k+sum*2.8853900817779268;
}
static unsigned grid_root(unsigned v){
    while(old[v]!=v){old[v]=old[old[v]];v=old[v];}
    return v;
}
static unsigned grid_distance(unsigned sq){
    double z=512;
    for(unsigned i=0;i<19;i++)z=(z+sq/z)*.5;
    return sq?(unsigned)(z*(100000.0/255.0)+.5):0;
}
static void grid_entropy(Sample *m,const HexState *s){
    unsigned n=s->count,*in=old,*out=next;
    memcpy(in,s->cells,n*4);
    for(unsigned shift=0;shift<24;shift+=8){
        unsigned hist[256]={0},k=0;
        for(unsigned i=0;i<n;i++)hist[(in[i]>>shift)&255]++;
        for(unsigned i=0;i<256;i++){unsigned t=hist[i];hist[i]=k;k+=t;}
        for(unsigned i=0;i<n;i++)out[hist[(in[i]>>shift)&255]++]=in[i];
        unsigned *tmp=in;in=out;out=tmp;
    }
    double sum=0;
    for(unsigned i=0,j;i<n;i=j){
        j=i+1;while(j<n&&in[i]==in[j])j++;
        unsigned f=j-i;
        if(f>1){sum+=f*grid_log2(f);m->equal+=f*(f-1)/2;}
        m->unique++;
    }
    m->entropy=(unsigned)((grid_log2(n)-sum/n)*1e5+0.5);
}
static Sample *at_sample(Trend *t,unsigned i){
    return &t->sample[(t->head+TREND_SAMPLES-t->count+i)%TREND_SAMPLES];
}
static Sample *sample_grid(unsigned a){
    Trend *t=&trend[a];
    const HexState *s=&apps[a].view.s;
    if(!t->radius){t->radius=34;t->threshold=72;}
    Sample *m=&t->sample[t->head];memset(m,0,sizeof *m);
    unsigned n=s->count,d=s->dimension;
    m->tick=s->tick;m->n=m->components=n;
    memcpy(m->changes,s->stage_changes,sizeof m->changes);
    for(unsigned i=0;i<n;i++){old[i]=i;next[i]=1;}
    unsigned similarities=0;
    for(unsigned i=0;i<n;i++){
        unsigned stride=1;
        for(unsigned axis=0;axis<3;axis++,stride*=d){
            if(i/stride%d==d-1)continue;
            unsigned j=i+stride,x=s->cells[i],y=s->cells[j],sim=765,sq=0;
            for(unsigned k=0;k<3;k++){
                unsigned shift=16-8*k;
                int delta=(int)((y>>shift)&255)-(int)((x>>shift)&255);
                sim-=delta<0?-delta:delta;
                if(k==axis)delta+=255;
                sq+=delta*delta;
            }
            similarities+=sim;m->pairs++;
            if(sim*100>=t->threshold*765){
                m->edges++;
                unsigned l=grid_root(i),r=grid_root(j);
                if(l!=r){
                    if(next[l]<next[r]){unsigned z=l;l=r;r=z;}
                    old[r]=l;next[l]+=next[r];m->components--;
                }
            }
            if((uint64_t)sq*10000<=4ULL*255*255*t->radius*t->radius){
                if(m->overlaps<64){
                    unsigned p=m->overlaps;
                    t->pair[p].a=i;t->pair[p].b=j;t->pair[p].dist=grid_distance(sq);
                }
                m->overlaps++;
            }
        }
    }
    m->similarity=(unsigned)(((uint64_t)similarities*100000+765*m->pairs/2)/(765*m->pairs));
    m->degree=(unsigned)(((uint64_t)m->edges*200000+n/2)/n);
    grid_entropy(m,s);
    t->head=(t->head+1)%TREND_SAMPLES;
    if(t->count<TREND_SAMPLES)t->count++;
    t->selected=t->count-1;
    return m;
}
static void trend_tick(unsigned a){
    Trend *t=&trend[a];if(t->watching&&!t->paused)sample_grid(a);
}
static void fixed5(uint64_t value,int file){
    if(file){emit_number(value/100000);emit_char('.');}else{print_num(value/100000);putc('.');}
    for(unsigned k=10000;k;k/=10){
        char c='0'+value/k%10;
        if(file)emit_char(c);else putc(c);
    }
}
static void sample_info(const Sample *m){
    num("Tick ",m->tick);num("   Pairs ",m->pairs);
    num("\nEdges ",m->edges);num("   Groups ",m->components);
    num("\nOverlaps ",m->overlaps);num("   Equal pairs ",m->equal);
    print("\nEntropy ");fixed5(m->entropy,0);print(" bits\nSimilarity ");fixed5(m->similarity,0);
    print("   Degree ");fixed5(m->degree,0);nl();
}
static void trend_csv(Trend *t,const char *name){
    doc_reset();
    emit_string("tick,cells,edges,collisions,entropy_bits,mean_similarity,components,mean_degree");
    for(unsigned i=0;i<t->count;i++){
        Sample *m=at_sample(t,i);
        emit_string("\r\n");emit_number(m->tick);emit_char(',');emit_number(m->n);
        emit_char(',');emit_number(m->edges);emit_char(',');emit_number(m->overlaps);
        emit_char(',');fixed5(m->entropy,1);emit_char(',');fixed5(m->similarity,1);
        emit_char(',');emit_number(m->components);emit_char(',');fixed5(m->degree,1);
    }
    doc_save(name);
}
static void pair_csv(unsigned a,const char *name){
    Trend *t=&trend[a];Sample *m=sample_grid(a);doc_reset();
    emit_string("a,b,distance\n");
    for(unsigned i=0;i<m->overlaps&&i<64;i++){
        emit_number(t->pair[i].a);emit_char(',');emit_number(t->pair[i].b);emit_char(',');
        fixed5(t->pair[i].dist,1);emit_char('\n');
    }
    doc_save(name);
}
static void cell_csv(unsigned a,const char *name){
    HexState *s=&apps[a].view.s;
    unsigned d=s->dimension;
    doc_reset();emit_string("index,x,y,z,hex,r,g,b\n");
    for(unsigned i=0;i<s->count;i++){
        unsigned v=s->cells[i];emit_number(i);
        emit_char(',');emit_number(i%d);emit_char(',');emit_number(i/d%d);emit_char(',');emit_number(i/d/d);
        emit_char(',');emit_word(v);emit_char(',');emit_number(v>>16);emit_char(',');emit_number(v>>8&255);
        emit_char(',');emit_number(v&255);emit_char('\n');
    }
    doc_save(name);
}
static void delta_summary(const HexState *s,const HexState *r){
    compare(s,r);
    if(s->count!=r->count)return;
    uint64_t total=0;
    for(unsigned i=0;i<s->count;i++)total+=absd(s->cells[i],r->cells[i]);
    print("Mean absolute difference\n");fixed5((total*100000+s->count/2)/s->count,0);nl();
}
/* Studio V12.4 autonomous runs validate the entire operation list before
 * applying it. A named branch and live frame are committed together. */
#include "lattice_branches.inc"
static void branch_run(unsigned a,char **v,unsigned n){
    Project *p=&apps[a];HexState *s=&p->view.s;
    if(p->running){print("Pause before an experiment\n");return;}
    if(n<2||!branch_label(v[1])){print("experiment NAME [cycles start count HEX ops]\n");return;}
    unsigned cycles=10,start=0,count=64,operand=255,ops[]={0,1,2,3,4},k=5;
    if(n!=2){
        if(n<7||n>11||!parse(v[2],10,100,&cycles)||!cycles||!address(v[3],s->count,&start)||
           !parse(v[4],10,512,&count)||!count||count>s->count-start||!word24(v[5],&operand)){
            print("experiment NAME [cycles start\ncount HEX xor add and or rol]\n");return;
        }
        k=n-6;
        const char *const names[]={"xor","add","and","or","rol"};
        for(unsigned i=0;i<k;i++){
            unsigned j=0;
            while(j<5&&!str_eq(v[6+i],names[j]))j++;
            if(j==5&&str_eq(v[6+i],"rotate_left"))j=4;
            if(j==5){print("Use xor add and or rol\n");return;}
            ops[i]=j;
        }
    }
    trial=p->view;
    for(unsigned i=0;i<cycles;i++)for(unsigned j=0;j<k;j++)
        hex_batch_transform(&trial.s,ops[j],operand,start,count);
    if(!remember(a,&trial,L_CHECK,v[1])){print("Choose a free branch name\n");return;}
    branch_metrics(&archive[entries-1],s,&trial.s,cycles*k);
    before(p);p->view=trial;
    num("Saved branch. Operations ",cycles*k);nl();
    delta_summary(&p->other.s,&p->view.s);
}
static int branch_compare(unsigned a,const char *left,const char *right,const char *file){
    int i=search_record(a,L_CHECK,0,left,0),j=search_record(a,L_CHECK,0,right,0);
    if(i<0||j<0){print("Choose two named branches\n");return 1;}
    /* Compare two snapshots without overwriting a live or pinned frame. */
    static Frame baseline;
    if(!read_record(i,&trial)||!read_record(j,&baseline)){print("Damaged branch\n");return 0;}
    delta_summary(&trial.s,&baseline.s);
    if(file){branch_metrics(0,&trial.s,&baseline.s,0);doc_save(file);}
    return 1;
}
#include "lattice_batch.inc"
static unsigned metric(const Sample *m,unsigned row){
    return row==0?m->edges:row==1?m->overlaps:m->entropy;
}
static void plot_trend(Trend *t,int x,int y,int w,int h){
    static const unsigned color[]={0x65bcfa,0x4ae4a0,0xffb562};
    static const char *const labels[]={"SIMILAR BONDS","MODEL OVERLAPS","ENTROPY  /  1E-5 BITS"};
    if(!t->count||w<4||h<12)return;
    for(unsigned row=0;row<3;row++){
        int top=y+row*h/3,height=h/3;
        unsigned lo=~0u,hi=0;
        for(unsigned i=0;i<t->count;i++){
            unsigned val=metric(at_sample(t,i),row);
            if(val<lo)lo=val;
            if(val>hi)hi=val;
        }
        rect(x,top,w,height-2,0x111f34);
        if(w>=195&&height>=31){
            native_text(x+5,top+3,labels[row],1,color[row]);
            native_num(x+w-54,top+3,metric(at_sample(t,t->selected),row),1,MASK);
            height-=12;top+=12;
        }
        int prior=-1;
        for(int i=0;i<w;i++){
            unsigned u=(uint64_t)i*(t->count-1)*256/(w-1),j=u/256;
            unsigned l=metric(at_sample(t,j),row),r=metric(at_sample(t,j+1<t->count?j+1:j),row);
            uint64_t value=(uint64_t)(l-lo)*(256-u%256)+(r-lo)*(u%256);
            int line=hi==lo?(height-3)/2:height-3-(int)(value*(height-3)/(256ULL*(hi-lo)));
            if(prior<0)prior=line;
            rect(x+i,top+line,1,height-line-2,tint(color[row],68));
            rect(x+i,top+(line<prior?line:prior),1,absd(line,prior)+1,color[row]);
            prior=line;
        }
    }
    int selected=t->count>1?t->selected*(w-1)/(t->count-1):0;
    rect(x+selected,y,1,h,0xe5f2ff);
}
static void plot_stage_map(unsigned a,int x,int y,int w,int h){
    HexState *s=&apps[a].view.s;
    for(unsigned k=0;k<17;k++){
        int l=x+k*w/17,r=x+(k+1)*w/17-2;
        int bh=(uint64_t)s->stage_changes[k]*(h-19)/s->count;
        unsigned ink=coupled(k)?0xf5a45b:0x54d7ce;
        if(r<=l)continue;
        rect(l,y,r-l,h-17,0x20344d);
        if(bh)rect(l,y+h-bh-17,r-l,bh,ink);
        if(r-l>12)native_num(l,y+h-12,k+1,1,ink);
    }
}
static void plot_jobs(unsigned a,int x,int y,int w,int h){
    for(unsigned i=0;i<J_SLOTS;i++){
        Experiment *j=&runs[i];int top=y+i*h/3,hh=h/3-3;
        unsigned ink=j->status==J_DONE?0x4cd9b1:j->status==J_RUN?0x6ab8ff:0xf6ad77;
        rect(x,top,w,hh,0x1c2c46);
        native_num(x+5,top+4,i+1,1,ink);
        if(!j->status){native_text(x+28,top+4,"FREE",1,0x7390af);continue;}
        native_text(x+28,top+4,names[j->app],1,0x8daccf);
        native_text(x+86,top+4,j->status==J_DONE?"REVIEW":j->status==J_RUN?"ACTIVE":"HALTED",1,ink);
        if(w>210){native_text(x+137,top+4,"BOND",1,0x8daccf);native_num(x+171,top+4,j->start.param[2],1,ink);}
        unsigned done=j->done*j->steps+(j->done==j->reps?0:j->position);
        unsigned total=j->steps*j->reps;
        if(hh>30&&w>=172){
            native_text(x+5,top+17,a==j->app?"TICKS":"OTHER APP",1,0x95b9d9);
            native_num(x+75,top+17,done,1,MASK);native_text(x+110,top+17,"/",1,ink);native_num(x+125,top+17,total,1,MASK);
        }
        int bw=total?done*w/total:0;
        if(bw)rect(x,top+hh-3,bw,3,ink);
    }
}
static void plot_delta(unsigned a,int x,int y,int w,int h,int pick){
    Project *p=&apps[a];Frame *f=&p->view,*ref=&p->pinned;
    if(!p->baseline||ref->s.count!=f->s.count){if(!pick)native_text(x+4,y+4,"PIN A BASELINE",1,0xffbd67);return;}
    int d=f->s.dimension,size=w/3<h?w/3:h;
    if(size<d)return;
    int z=f->cursor/d/d;
    if(pick){
        if(x<0||y<0||x>=size*3||y>=size)return;
        unsigned idx=z*d*d+(((y+1)*d-1)/size)*d+((x%size+1)*d-1)/size;
        f->cursor=idx;
        num("Cell ",idx);print("\nPinned ");hex(ref->s.cells[idx]);print("  Live ");hex(f->s.cells[idx]);
        num("\nChanged bits ",bitcount(f->s.cells[idx]^ref->s.cells[idx]));nl();return;
    }
    for(int j=0;j<d;j++)for(int i=0;i<d;i++){
        int idx=z*d*d+j*d+i,l=i*size/d,r=(i+1)*size/d,t=j*size/d,b=(j+1)*size/d;
        unsigned base=ref->s.cells[idx],live=f->s.cells[idx],bits=bitcount(base^live);
        unsigned colors[]={base,live,bits?0x442013+((bits*7)<<16)+((bits*6)<<8):0x13243a};
        for(int k=0;k<3;k++)rect(x+k*size+l,y+t,r-l,b-t,colors[k]);
    }
}
#include "lattice_palette.inc"
static int studio_panel(unsigned a,int x,int y,int w,int h,int pick){
    if(palette_panel(a,x,y,w,h,pick))return 1;
    if(ctl[a].mode!=3)return 0;
    Trend *t=&trend[a];
    if(w<144||h<107)return 1;
    static const char *const menu[]={"TOOLS","TREND","STAGE","JOBS","DIFF"};
    static const char *const action[]={"desk","trends","stagemap","jobview","diffview"};
    static const char *const foot[]={"BACK","NEXT","STEP","2D","3D"};
    if(pick){
        if(x<0||x>=w||y<0||y>=h)return 1;
        unsigned col=((x+1)*5-1)/w;
        if(y<17){ls_args(a,action[col]);return 1;}
        if(y>=h-17){
            if(col<2){
                if(!t->tab)ctl[a].page=(ctl[a].page+(col?1:4))%5;
                else if(t->tab==1&&t->count){
                    t->selected=(t->selected+(col?1:t->count-1))%t->count;
                    sample_info(at_sample(t,t->selected));
                }else if(t->tab==4){
                    Frame *f=&apps[a].view;unsigned d=f->s.dimension;
                    f->cursor=(f->cursor+d*d*(col?1:d-1))%f->s.count;
                }
            }else ls_args(a,col==2?"step":col==3?"2d":"3d");
            return 1;
        }
        x-=3;y-=20;w-=6;h-=40;
        if(x<0||x>=w||y<0||y>=h)return 1;
        if(!t->tab){
            unsigned k=ctl[a].page*8+(((y+1)*4-1)/h)*2+(x>=w/2);
            print(catalog[k][0]);nl();ls_args(a,catalog[k][1]);
        }else if(t->tab==1&&t->count){
            t->selected=(x*(t->count-1)+(w-1)/2)/(w-1);
            sample_info(at_sample(t,t->selected));
        }else if(t->tab==2){
            unsigned k=((x+1)*17-1)/w;
            print(stages[k]);num("\nChanged ",apps[a].view.s.stage_changes[k]);print("  Sum ");hex(apps[a].view.s.stages[k]);nl();
            if(apps[a].trace_size)neighbors(&apps[a].trace[0][k]);
        }else if(t->tab==3){
            Experiment *j=&runs[((y+1)*3-1)/h];
            if(j->app==a&&j->status)delta_summary(&j->start.s,&j->current.s);
            else job_list();
        }else if(t->tab==4)plot_delta(a,x,y,w,h,1);
        return 1;
    }
    rect(x,y,w,h,0x0f182a);
    for(int i=0;i<5;i++){
        int left=x+i*w/5,width=(i+1)*w/5-i*w/5-1;
        rect(left,y,width,16,t->tab==(unsigned)i?0x196985:0x233755);
        rect(left,y+h-16,width,16,i==2?0x175953:0x233755);
        if(width>=34)native_text(left+2,y+5,menu[i],1,0xcae9ff);
        else native_num(left+3,y+5,i+1,1,0xcae9ff);
        native_text(left+2,y+h-11,foot[i],1,0xb6dfef);
    }
    x+=3;y+=20;w-=6;h-=40;
    if(!t->tab){
        for(int i=0;i<8;i++){
            int k=ctl[a].page*8+i,left=x+i%2*(w/2),top=y+(i/2)*h/4,width=w/2-2,height=h/4-2;
            rect(left,top,width,height,0x1e3049);
            rect(left,top,2,height,0x50debb);
            native_num(left+5,top+4,k+1,1,0x5fe8c5);
            char label[28];int j=0;
            while(j<27&&j*6+29<width&&catalog[k][0][j]){label[j]=catalog[k][0][j];j++;}
            label[j]=0;native_text(left+22,top+4,label,1,0xdceaff);
            if(width>=156&&height>=30)native_text(left+22,top+17,catalog[k][1],1,0x91adcf);
        }
    }else if(t->tab==1)plot_trend(t,x,y,w,h);
    else if(t->tab==2)plot_stage_map(a,x,y,w,h);
    else if(t->tab==3)plot_jobs(a,x,y,w,h);
    else plot_delta(a,x,y,w,h,0);
    return 1;
}
static int studio_command(unsigned a,char **v,unsigned n){
    Trend *t=&trend[a];unsigned x=0,y=0;
    if(measure_cmd(a,v,n)||palette_command(a,v,n))return 1;
    const char *op=v[0];
#define SX(k) str_eq(op,k)
    if(SX("desk")||SX("trends")||SX("stagemap")||SX("jobview")||SX("diffview")){
        if(SX("desk")&&n==2&&parse(v[1],10,5,&x)&&x)ctl[a].page=x-1;
        ctl[a].mode=3;ctl[a].spin=0;
        t->tab=SX("desk")?0:SX("trends")?1:SX("stagemap")?2:SX("jobview")?3:4;
        if(t->tab==1){
            if(n==2&&str_eq(v[1],"clear"))t->count=t->selected=t->head=0;
            t->paused=n==2&&str_eq(v[1],"pause");t->watching=1;
            if(!t->paused||!t->count)sample_grid(a);
            print(t->paused?"Sampling paused\n":"Capturing each tick\n");
            sample_info(at_sample(t,t->selected));
        }else if(t->tab==0)print("Select a tool to run its example\nBack / Next for more tools\n");
        else if(t->tab==2)print("Click a stage. Amber uses neighbors\n");
        else if(t->tab==3)print("Click to compare job vs start\n");
        else print("Pinned / live / changed bits\nBack and Next change the plane\n");
        return 1;
    }
    if(SX("structure")||SX("overlaps")){
        if(n>1){
            if(n!=3||!parse(v[1],10,100,&x)||!parse(v[2],10,200,&y)||!y){
                print("structure SIM% RADIUS/100\n");return 1;
            }
            t->threshold=x;t->radius=y;
        }
        Sample *m=sample_grid(a);sample_info(m);
        if(SX("overlaps"))for(unsigned i=0;i<m->overlaps&&i<10;i++){
            num("",t->pair[i].a);num(" - ",t->pair[i].b);print("  ");fixed5(t->pair[i].dist,0);nl();
        }
        return 1;
    }
    if(n==2&&SX("trendcsv")){if(!t->count)sample_grid(a);trend_csv(t,v[1]);return 1;}
    if(n==2&&SX("paircsv")){pair_csv(a,v[1]);return 1;}
    if(n==2&&SX("cellcsv")){cell_csv(a,v[1]);return 1;}
    if(SX("experiment")){branch_run(a,v,n);return 1;}
    if(SX("branches"))return branches_command(a,v,n);
    if(SX("branch")&&(n==4||n==5)&&str_eq(v[1],"compare"))return branch_compare(a,v[2],v[3],n==5?v[4]:0);
    if(SX("branch")){
        v[0]="checkpoint";if(n==3&&str_eq(v[1],"restore"))v[1]="load";
        return history_command(a,v,n);
    }
#undef SX
    return 0;
}
