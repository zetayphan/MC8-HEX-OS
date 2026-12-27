/* Live software rendition of the V14 layer stack, shared by the display
   and RGB PNG capture. No simulation RNG consumption while painting. */
static const unsigned heat_colors[]={0x68bcff,0x8cb1ff,0xb8a0ff,0xdc98fc,0xff8fca,
                                    0xff8397,0xff995d,0xffbf71,0xffe694,0xfff2d0};
static unsigned sky_step(unsigned *seed){
    *seed=*seed*1664525u+1013904223u;return *seed;
}
static void star_sky(Canvas v,Camera cam){
    int wv=v.b,h=v.h,m=min(wv,h);
    /* Four overlapping, inclined dust bands. */
    for(int i=18;i>0;i--){
        int rx=(int)(cam.scale*(.15+i*.076)),ry=(int)(rx*(.47+.2*__builtin_fabs(cam.sp)));
        if(ry<1)continue;
        unsigned tone=0x090b1d+(18-i)*0x020105;
        for(int j=-ry;j<=ry;j++){
            int y=h/2+j;if(y<0||y>=h)continue;
            int half=rx*root(max(0,1-sq((double)j/ry)));
            int left=max(0,wv/2-j/2-half),right=min(wv,wv/2-j/2+half);
            if(left<right)raster(v.x+left,v.y+y,right-left,1,tone);
        }
    }
    unsigned seed=8123;
    for(int i=0;i<wv*h/320;i++){
        int x=sky_step(&seed)%wv,y=sky_step(&seed)%h;
        unsigned level=sky_step(&seed)>>25;
        if(level>124&&m>100)dot(v,x,y,1,0x34326b);
        dot(v,x,y,0,0x252552+level*0x10101);
    }
    int dust=min(9200,wv*h/46);
    for(int i=0;i<dust;i++){
        double r=1.26*(sky_step(&seed)>>8)/16777216.;
        double t=r*6.6+(i%3)*TAU/3+((sky_step(&seed)>>8)/16777216.-.5)*(1+r);
        double p[3]={r*cosine(t),((sky_step(&seed)>>8)/16777216.-.5)*(.1+r*.22),r*sine(t)};
        int q[2];project(cam,p,q);
        dot(v,q[0],q[1],0,i%3?0x544094:0x7564b2);
    }
}
static void orbit_grid(Canvas v,Camera cam){
    const double rings[]={.34,.69,1.04,1.24,1.29};
    for(int r=0;r<5;r++){
        int q[2]={0};
        for(int i=0;i<=180;i++){
            double t=TAU*i/180,p[]={rings[r]*cosine(t),0,rings[r]*sine(t)};
            int point[2];project(cam,p,point);
            if(i&&((r!=1&&r!=4)||i%3))line(v,q[0],q[1],point[0],point[1],r==3?0x685c9b:0x453e7a);
            q[0]=point[0];q[1]=point[1];
            if(r==3&&!(i%3)){
                double length=i%15?1.013:1.036;p[0]*=length;p[2]*=length;project(cam,p,point);
                line(v,q[0],q[1],point[0],point[1],0x8d82be);
            }
        }
    }
}
/* V14 light.js uses at most 320 representative sites for this diagnostic
   overlay. Arrows show direction. Physics uses the full force calculation. */
static void gravity_slice(Canvas v,Camera cam){
    double mass=0,cx=0,cz=0;
    for(unsigned i=0;i<w->n;i++){
        Body *a=w->body+i;mass+=a->mass;cx+=a->mass*a->p[0];cz+=a->mass*a->p[2];
    }
    cx/=mass;cz/=mass;
    unsigned step=(w->n+319)/320;double g=w->param[GRAV],eps=sq(w->param[SOFT]);
    for(int i=-6;i<=6;i++)for(int j=-6;j<=6;j++){
        double p[3]={i*.18,0,j*.18},ax=-.14*p[0],az=-.14*p[2];
        if(w->physics){
            ax=w->confine?-1.6*g*mass*(p[0]-cx):0;az=w->confine?-1.6*g*mass*(p[2]-cz):0;
            for(unsigned k=0;k<w->n;k+=step){
                const Body *a=w->body+k;
                double dx=a->p[0]-p[0],dz=a->p[2]-p[2],r=sq(dx)+sq(dz)+sq(a->p[1])+eps;
                double s=g*a->mass*step/(r*root(r));ax+=dx*s;az+=dz*s;
            }
        }
        double d=root(sq(ax)+sq(az));if(d<.00001)continue;
        int a[2],b[2];project(cam,p,a);p[0]+=.062*ax/d;p[2]+=.062*az/d;project(cam,p,b);
        line(v,a[0],a[1],b[0],b[1],0x5797b1);
        double x=.24*(b[0]-a[0]),y=.24*(b[1]-a[1]);
        for(int t=-1;t<=1;t+=2)line(v,b[0],b[1],b[0]-x+t*.7*y,b[1]-y-t*.7*x,0x9bd5e1);
    }
}
static void disk_marker(Canvas v,int x,int y,int r,unsigned color){
    for(int dy=-r;dy<=r;dy++){
        int row=y+dy;if(row<0||row>=v.h)continue;
        int off=root(r*r-dy*dy),l=max(0,x-off),end=min(v.b,x+off+1);
        if(l<end)raster(v.x+l,v.y+row,end-l,1,color);
    }
}
static void target_marker(Canvas v,int x,int y,int r){
    for(int i=0;i<24;i++)dot(v,x+r*cosine(TAU*i/24),y+r*sine(TAU*i/24),0,0xffffff);
}
static void disk_scene(Canvas v){
    int (*xy)[2]=work.plot.xy,unit=min(v.b,v.h);
    Camera cam=camera(v.b,v.h);unsigned hidden=w->scene.hidden;
    if(!(hidden&8))star_sky(v,cam);
    if(!(hidden&16))orbit_grid(v,cam);
    if(w->scene.gravity)gravity_slice(v,cam);
    if(w->arrows){
        field();
        for(unsigned i=0;i<w->n;i+=1+w->n/36){
            int a[2],q[2];double end[3];
            AX end[k]=w->body[i].p[k]+work.p.acc[i][k]*1.4;
            project(cam,w->body[i].p,a);project(cam,end,q);
            line(v,a[0],a[1],q[0],q[1],0xdd986a);dot(v,q[0],q[1],1,0xffc36d);
        }
    }
    if(!(hidden&1)&&w->trails&&w->n<=2000)for(unsigned i=0;i<w->n;i++){
        int a[2];project(cam,w->body[i].p,a);
        for(unsigned j=0;j<10&&j<w->tail;j++){
            double pos[3];AX pos[k]=w->trail[(w->tail-1-j)%10][i][k];
            int b[2];project(cam,pos,b);
            line(v,a[0],a[1],b[0],b[1],0x8c82df-j*0x0a0910);a[0]=b[0];a[1]=b[1];
        }
    }
    for(unsigned i=0;i<w->n;i++)project(cam,w->body[i].p,xy[i]);
    if(w->show_bonds)for(unsigned i=0;i<w->nb;i++){
        int *a=xy[w->links[i].a],*b=xy[w->links[i].b];
        line(v,a[0],a[1],b[0],b[1],0x6b94be);
    }
    static const unsigned shades[]={0xc3b6ff,0xff9ee4,0x81a3ff,0x9e79ff,0x71dcff,0xff935a,0xb3f56e,0xfa8eaa,0x72eac1,0xffdd87,0xceb6ff};
    if(!(hidden&1))for(unsigned i=0;i<w->n;i++){
        const Body *a=w->body+i;int x=xy[i][0],y=xy[i][1];
        unsigned color=w->scene.thermal&&w->mode?heat_colors[(unsigned)min(9,a->heat*8)]:shades[a->sym<4?a->sym:4+a->sym%7];
        if(w->selected==(int)i)target_marker(v,x,y,unit>120?9:5);
        int r=limit((.9+min(4,a->mass))*root(w->zoom)*unit/330,1,6);
        if(w->n>2000||unit<=95){dot(v,x,y,0,color);continue;}
        if(w->n<=520){
            disk_marker(v,x,y,r*2+1,((color>>3)&0x1f1f1f)+0x18143a);
            disk_marker(v,x,y,r+1,((color>>2)&0x3f3f3f)+0x221846);
        }
        if(a->mass>1.31&&unit>=180){
            line(v,x-3*r,y,x+3*r,y,0x8d76cb);line(v,x,y-3*r,x,y+3*r,0x8d76cb);
        }
        disk_marker(v,x,y,r,color);dot(v,x,y,r>3,0xfffbff);
    }
    for(unsigned group=0;group<2;group++){
        if(hidden&(group?2:4))continue;
        unsigned count=group?w->living:RESOURCES;
        for(unsigned i=0;i<count;i++){
            double p[3];AX p[k]=group?w->agent[i].p[k]:w->source[i][k];
            int q[2];project(cam,p,q);int x=q[0],y=q[1],r=unit<145?1:unit<330?2:3;
            if(group){
                if(w->chosen==w->agent[i].id)target_marker(v,x,y,r+5);
                disk_marker(v,x,y,r+1,0x68ffd3);disk_marker(v,x,y,r,0x0c312e);dot(v,x,y,0,0x85ffda);
            }else{
                if(i+1==w->scene.resource)target_marker(v,x,y,r+4);
                int ready=!w->mode||w->ready[i]<=w->tick;
                if(ready&&r>1)disk_marker(v,x,y,r+1,0x5c362d);
                for(int j=-r;j<=r;j++)for(int k=-r+abs_i(j);k<=r-abs_i(j);k++)
                    dot(v,x+k,y+j,0,ready?0xffce77:0x63536b);
            }
        }
    }
    if(w->mode&&w->scene.thermal&&v.b>=130&&v.h>=35)
        for(unsigned i=0;i<10;i++)raster(v.x+8+i*10,v.y+v.h-8,10,4,heat_colors[i]);
}
static int scene_controls(char **a,int n){
    const char *const names[]={"particles","organisms","resources","sky","grid","thermal","gravity","bonds","trails"};
    if(EQ(a[0],"inspect")){
        if(w->scene.resource){
            int i=w->scene.resource-1;num("Resource ",i);real("  Food ",w->extra.resources[i]);
            num("  Ready ",w->ready[i]);nl();print("XYZ");AX real(" ",w->source[i][k]);nl();
        }else if(w->chosen!=~0u){
            for(unsigned i=0;i<w->living;i++)if(w->agent[i].id==w->chosen){
                Agent *p=w->agent+i;num("Agent ",p->id);num("  Gen ",p->gen);real("  Energy ",p->energy);nl();
                num("Founder ",p->founder);num("  Age ",p->age);nl();
                print("Memory");AX real(" ",p->memory[k]);nl();w->view=NETWORK;return 1;
            }
            print("Agent no longer alive.\n");
        }else if(w->selected>=0){
            Body *b=w->body+w->selected;num("Particle ",w->selected);print("  ");print(elements[b->sym]);
            real("  Mass ",b->mass);real("  Heat ",b->heat);nl();
            print("XYZ");AX real(" ",b->p[k]);nl();print("Velocity");AX real(" ",b->v[k]);nl();
            double reach=w->param[DIST]*cbrt01(min(1,256./w->n));unsigned count=0;
            for(unsigned i=0;i<w->n;i++)if(w->body+i!=b&&d2(w->body+i,b)<sq(reach))count++;
            num("Inside bond radius ",count);nl();
        }else print("Select a particle, resource or organism first.\n");
        return 1;
    }
    if(n==1){
        for(int i=0;i<9;i++){
            int active=i<5?!(w->scene.hidden&(1u<<i)):i==5?w->scene.thermal:i==6?w->scene.gravity:i==7?w->show_bonds:w->trails;
            print(names[i]);print(active?" on  ":" off  ");if(i%3==2)nl();
        }
        return 1;
    }
    int choice=FIND(a[1],names),on=toggle(a[2]);if(choice<0||on<0||n!=3)return 0;
    if(choice<5){if(on)w->scene.hidden&=~(1u<<choice);else w->scene.hidden|=1u<<choice;}
    else if(choice==5)w->scene.thermal=on;
    else if(choice==6)w->scene.gravity=on;
    else if(choice==7)w->show_bonds=on;
    else {w->trails=on;w->tail=0;}
    w->view=DISK;return 1;
}
