/* Data driven supplementary views. Everything is drawn through raster()
   so the same diagrams can also be saved as indexed PNG files. */
static int layer_y(Canvas v,int i,int count){return (2*i+1)*(v.h-1)/(2*count);}
static int layer_x(Canvas v,int i,int count){return (v.b-1)*(2*i+1)/(2*count);}
static void brain_view(Canvas v){
    if(!w->living)return;
    unsigned chosen=0;
    for(unsigned i=0;i<w->living;i++)if(w->agent[i].id==w->chosen)chosen=i;
    const Agent *a=w->agent+chosen;
    Layer layers[3];layout(a->width,a->depth,layers);
    int count=a->depth+2;
    double input[16]={0},output[16];
    for(int i=0;i<6;i++)input[i]=w->extra.sensor[chosen].obs[i];
    for(int t=0;t<count-1;t++){
        Layer r=layers[t==count-2?2:t];
        int x=layer_x(v,t,count),b=layer_x(v,t+1,count);
        for(int i=0;i<r.rows;i++){
            const double *weights=a->weights+r.offset+i*(r.cols+1);
            double value=weights[r.cols];
            for(int j=0;j<r.cols;j++){
                value+=weights[j]*input[j];
                int intensity=limit(__builtin_fabs(weights[j])*114,12,172);
                unsigned color=weights[j]>0?0x0b2340+intensity*0x101:0x351832+intensity*0x10001;
                line(v,x,layer_y(v,j,r.cols),b,layer_y(v,i,r.rows),color);
            }
            output[i]=activate(value);
        }
        for(int j=0;j<r.cols;j++){
            int y=layer_y(v,j,r.cols);
            dot(v,x,y,v.h>100?3:1,input[j]<0?0xfd81b9:0x6deecb);dot(v,x,y,0,0xffffff);
        }
        for(int i=0;i<r.rows;i++)input[i]=output[i];
    }
    for(int j=0;j<3;j++){
        int x=layer_x(v,count-1,count),y=layer_y(v,j,3);
        dot(v,x,y,v.h>100?4:2,input[j]<0?0xfd81b9:0x6deecb);dot(v,x,y,0,0xffffff);
    }
}
static void circuit_view(Canvas v){
    for(unsigned i=0;i<w->bits;i++){
        int y=layer_y(v,i,w->bits);line(v,0,y,v.b-1,y,0x304769);
    }
    for(unsigned i=0;i<w->ng;i++){
        Gate g=w->circuit[i];int x=layer_x(v,i,w->ng),y=layer_y(v,g.a,w->bits);
        int radius=limit(min(v.b/w->ng,v.h/w->bits)/3,1,9);
        unsigned color=g.op>=10?0xe2a966:g.op>=6?0xb698ff:0x63e4c3;
        if(g.op>=10){
            int z=layer_y(v,g.b,w->bits);
            line(v,x,y,x,z,color);dot(v,x,z,radius,color);dot(v,x,z,radius-1,0x352427);
            line(v,x-radius+1,z,x+radius-1,z,color);line(v,x,z-radius+1,x,z+radius-1,color);
            dot(v,x,y,max(1,radius/2),color);
        }else{
            dot(v,x,y,radius,color);
            if(radius>2)dot(v,x,y,radius-2,0x0e2134);
            if(!capture&&radius>=6){
                char label[]={gates[g.op][0]-32,0};
                native_text(v.x+x-2,v.y+y-3,label,1,color);
            }
        }
    }
}
static void bench_view(Canvas v){
    unsigned n=min(12,w->runs);
    for(unsigned i=0;i<n;i++){
        CodeResult *r=&w->code[(w->runs-n+i)%40];
        uint64_t peak=r->elapsed[0]>r->elapsed[1]?r->elapsed[0]:r->elapsed[1];
        if(!peak)continue;
        for(unsigned j=0;j<2;j++){
            unsigned pos=3*i+j,left=pos*v.b/(3*n),right=(pos+1)*v.b/(3*n);
            unsigned h=limit((v.h-1)*(double)r->elapsed[j]/peak,1,v.h);
            if(right>left)raster(v.x+left,v.y+v.h-h,right-left,h,j?0x56e6be:0xe69b69);
        }
    }
}

/* Same four metrics as V14's Analytics panel. Scale each channel to its
   own range. Preserve spikes when more than one sample falls in a pixel. */
static double read_channel(const Metric *m,unsigned channel){
    return channel==0?m->living:channel==1?m->links:channel==2?m->collisions:m->energy;
}
static void analytics_view(Canvas v){
    static const char *const names[]={"Population","Active bonds","Collisions","Total energy"};
    static const unsigned colors[]={0x57deb6,0x9b8aff,0xffb564,0x70beff};
    unsigned n=min(w->samples,HIST);
    if(!n||v.b<24||v.h<20)return;
    for(int c=0;c<4;c++){
        int x=(c&1)*v.b/2,y=(c>>1)*v.h/2;
        Canvas a={v.x+x,v.y+y,(c&1)?v.b-x:v.b/2,(c>>1)?v.h-y:v.h/2};
        int label=!capture&&a.b>=98&&a.h>=30;
        int top=label?15:3,bottom=a.h-4;
        raster(a.x+1,a.y+1,a.b-2,a.h-2,0x101b31);
        if(label)native_text(a.x+4,a.y+4,names[c],1,colors[c]);
        for(int k=0;k<=2;k++)line(a,4,top+k*(bottom-top)/2,a.b-5,top+k*(bottom-top)/2,0x23344d);
        double lo=1e30,hi=-1e30;
        for(unsigned i=0;i<n;i++){
            double value=read_channel(&w->history[(w->samples-n+i)%HIST],c);
            lo=min(value,lo);hi=max(value,hi);
        }
        int px=0,py=0;
        for(unsigned i=0;i<n;i++){
            double value=read_channel(&w->history[(w->samples-n+i)%HIST],c);
            int tx=4+(a.b-9)*i/(n>1?n-1:1);
            int ty=bottom-(int)nearest((hi==lo?.5:(value-lo)/(hi-lo))*(bottom-top));
            if(i)line(a,px,py,tx,ty,colors[c]);
            px=tx;py=ty;
        }
        dot(a,px,py,1,colors[c]);
    }
}
