typedef struct { double cy,sy,cp,sp,scale;int cx,cy0; } Camera;
static Camera camera(int b,int h){
    double p=w->pitch+.53;
    return (Camera){cosine(w->yaw),sine(w->yaw),cosine(p),sine(p),w->zoom*min(.352*b,.55*h)*(b<510?1.07:1),b/2,h/2};
}
static void project(Camera c,const double p[3],int xy[2]){
    double x=c.cy*p[0]-c.sy*p[2],z=c.sy*p[0]+c.cy*p[2];
    double y=c.sp*z-c.cp*p[1],f=1/limit(1-.093*(c.cp*z+c.sp*p[1]),.55,2);
    xy[0]=c.cx+c.scale*limit((x*.95966165+y*.28115745)*f,-10,10);
    xy[1]=c.cy0+c.scale*limit((y*.95966165-x*.28115745)*f,-10,10);
}
/* V14 uses two independent cameras. The legacy disk pitch is relative
   to a 0.53-radian tilt. The cube stores its own absolute tilt. */
static double *cam_zoom(void){return w->view==CUBE?&w->optics.scale:&w->zoom;}
static double *cam_yaw(void){return w->view==CUBE?&w->optics.yaw:&w->yaw;}
static double cam_tilt(void){return w->view==CUBE?w->optics.tilt:w->pitch+.53;}
static void cam_scale(double ratio){
    double *z=cam_zoom();*z=limit(*z*ratio,.25,4);
}
static void cam_reset(void){
    if(w->view==CUBE){w->optics.yaw=.6;w->optics.tilt=.33;w->optics.scale=1;}
    else{w->yaw=.52;w->pitch=0;w->zoom=1;w->selected=-1;w->scene.resource=0;w->chosen=~0u;}
}
static void cam_rotate(double dx,double dy){
    double *yaw=cam_yaw();*yaw+=dx;
    while(*yaw>TAU)*yaw-=TAU;
    while(*yaw< -TAU)*yaw+=TAU;
    double tilt=limit(cam_tilt()+dy,-1.55,1.55);
    if(w->view==CUBE)w->optics.tilt=tilt;else w->pitch=tilt-.53;
}
int omni_focus(void){APP11_SCOPE(A_OMNI,0) return w->n&&w->optics.focus;}
int omni_key(unsigned key){APP11_SCOPE(A_OMNI,0) 
    if(!omni_focus())return 0;
    switch(key){
    case 1:case 0x35:case 0x21:w->optics.focus=0;break;
    case 0x39:w->running=!w->running;break;
    case 0x14b:cam_rotate(-.15,0);break;
    case 0x14d:cam_rotate(.15,0);break;
    case 0x148:cam_rotate(0,.15);break;
    case 0x150:cam_rotate(0,-.15);break;
    case 0x147:cam_reset();break;
    case 0x0d:case 0x4e:cam_scale(1.2);break;
    case 0x0c:case 0x4a:cam_scale(1/1.2);break;
    default:return 0;
    }
    return 1;
}
static int lastx,lasty,downx,downy,orbiting,old_selected;
static unsigned old_chosen,old_resource;
void omni_pick(int x,int y,int width,int height){APP11_VOID(A_OMNI) 
    ensure();if(width<=0||height<=0||x<0||x>=width||y<0||y>=height)return;
    downx=lastx=x;downy=lasty=y;orbiting=-1;
    old_chosen=w->chosen;old_selected=w->selected;old_resource=w->scene.resource;
    if(width>=240&&height>=106){
        height-=17;
        if(y>=height){
            int i=((x+1)*7-1)/width;
            if(i<5)w->view=i;
            else{
                w->view=DISK;
                if(i==5)w->scene.thermal^=1;else w->scene.gravity^=1;
            }
            return;
        }
    }
    if(width>=150&&height>=44){
        if(y<12){
            if(x<48)w->running=!w->running;
            else if(width>=490&&x>=width-218&&x<width-74){
                switch((x-width+218)/36){
                    case 0:cam_scale(1/1.21);break;
                    case 1:cam_scale(1.21);break;
                    case 2:cam_reset();break;
                    case 3:w->optics.focus^=1;break;
                }
            }
            return;
        }
        height-=12;y-=12;
    }
    if(w->view==ANALYTICS&&w->samples&&width>=24&&height>=20){
        int left=x<width/2?0:width/2;
        int span=(left?width-left:width/2)-9;
        unsigned n=min(HIST,w->samples);
        if(span>0)show_reading((unsigned)nearest((1-limit((x-left-4.)/span,0,1))*(n-1)));
        return;
    }
    if(w->view==CUBE||w->view==DISK)orbiting=0;
    if(w->view!=DISK&&w->view!=LIFE)return;
    Camera c=camera(width,height);
    int best=13*13,picked=-1;
    unsigned n=w->view==DISK?(w->scene.hidden&1?0:w->n):w->living;
    for(unsigned i=0;i<n;i++){
        int pt[2];
        if(w->view==LIFE){
            Agent *a=w->agent+i;pt[0]=width/2+.47*min(width,height)*a->p[0];
            pt[1]=height/2+.47*min(width,height)*a->p[2];
        }else project(c,w->body[i].p,pt);
        double d=sq((double)x-pt[0])+sq((double)y-pt[1]);if(d<best){picked=i;best=d;}
    }
    w->selected=-1;w->chosen=~0u;w->scene.resource=0;
    if(w->view==DISK){
        w->selected=picked;
        for(int group=0;group<=1;group++){
            if(w->scene.hidden&(group?2:4))continue;
            unsigned count=group?w->living:RESOURCES;
            for(unsigned i=0;i<count;i++){
                double p[3];AX p[k]=group?w->agent[i].p[k]:w->source[i][k];
                int point[2];project(c,p,point);
                double d=sq((double)x-point[0])+sq((double)y-point[1]);
                if(d<best){best=d;w->selected=-1;w->scene.resource=group?0:i+1;w->chosen=group?w->agent[i].id:~0u;}
            }
        }
    }else w->chosen=picked<0?~0u:w->agent[picked].id;
}
void omni_drag(int x,int y,int width,int height){APP11_VOID(A_OMNI) 
    if(!w->n||width<=0||height<=0||!RANGE(x,0,width-1)||!RANGE(y,0,height-1))return;
    if(orbiting<0||(w->view!=DISK&&w->view!=CUBE))return;
    if(!orbiting&&sq(x-downx)+sq(y-downy)>16){
        orbiting=1;
        /* Pointer-down is also used by single-event PS/2 clients.
           Retract that provisional selection when this becomes a drag. */
        w->chosen=old_chosen;w->selected=old_selected;w->scene.resource=old_resource;
    }
    if(orbiting)cam_rotate((x-lastx)*.009,(y-lasty)*.009);
    lastx=x;lasty=y;
}
static int camera_cmd(char **a,int n){
    int sw=toggle(a[1]);
    if(EQ(a[0],"focus")&&(n==1||(n==2&&sw>=0))){
        w->optics.focus=n==1?!w->optics.focus:sw;
        print(w->optics.focus?"Focus enabled. Esc returns to the transcript.\n":"Focus disabled\n");return 1;
    }
    if(EQ(a[0],"zoom")&&n==2){
        if(EQ(a[1],"in"))cam_scale(1.21);
        else if(EQ(a[1],"out"))cam_scale(1/1.21);
        else{double z=decimal(a[1]);if(!RANGE(z,.2,5))return 0;*cam_zoom()=z;}
    }else if(EQ(a[0],"orbit")&&n==3){
        double x=decimal(a[1]),y=decimal(a[2]);
        if(!RANGE(x,-TAU,TAU))return 0;
        if(w->view==CUBE){
            if(!RANGE(y,-1.55,1.55))return 0;
            w->optics.yaw=x;w->optics.tilt=y;
        }else{
            if(!RANGE(y,-2.2,1.02))return 0;
            w->yaw=x;w->pitch=y;
        }
    }else if(EQ(a[0],"camera")&&n==2&&EQ(a[1],"reset"))cam_reset();
    else if(EQ(a[0],"trails")&&n==2&&sw>=0){w->trails=sw;w->tail=0;}
    else if(EQ(a[0],"arrows")&&n==2&&sw>=0)w->arrows=sw;
    else if(EQ(a[0],"bonds")&&n==2&&sw>=0)w->show_bonds=sw;
    else if(!(EQ(a[0],"camera")&&n==1))return 0;
    print(w->view==CUBE?"Cube  ":"Disk  ");
    real("Zoom ",*cam_zoom());real("  Yaw ",*cam_yaw());real("  Tilt ",cam_tilt());nl();
    if(w->trails&&w->n>2000)print("Trails suspended over 2,000 particles\n");
    return 1;
}
static void rotate_xyz(const double p[3],double out[3],int cube){
    double yaw=cube?w->optics.yaw:w->yaw,t=cube?w->optics.tilt:w->pitch+.53,roll=cube?0:-.285;
    double x=p[0]*cosine(yaw)-p[2]*sine(yaw),z=p[2]*cosine(yaw)+p[0]*sine(yaw);
    double y=z*sine(t)-p[1]*cosine(t);
    out[0]=x*cosine(roll)-y*sine(roll);out[1]=y*cosine(roll)+x*sine(roll);
    out[2]=z*cosine(t)+p[1]*sine(t);
}
static void axis_guide(Canvas v,int cube){
    if(v.b<120||v.h<350)return;
    unsigned colors[]={0xff829b,0x67e1be,0x9b9eff};
    int small=v.b<580,ox=v.b-(small?40:47),oy=v.h-(small?68:53),len=small?21:25;
    for(int i=0;i<3;i++){
        double p[3]={0},u[3];p[i]=1;rotate_xyz(p,u,cube);
        int x=ox+u[0]*len,y=oy+u[1]*len;
        line(v,ox,oy,x,y,colors[i]);dot(v,x,y,2,colors[i]);
        if(!capture)native_text(v.x+ox+u[0]*(len+12)-2,v.y+oy+u[1]*(len+12)-3,
                                i==0?"X":i==1?"Y":"Z",1,colors[i]);
    }
    dot(v,ox,oy,2,0xc9c4ec);
}
/* Same dimension-specific framing as the standalone X14 renderer. */
static void cube_point(const double p[3],int width,int height,int point[2]){
    int n=w->dim,ortho=n>=4&&w->projection==1,stereo=n>=4&&w->projection==2;
    double range=n<3?3.35:n==3?4.15:ortho?4.4+(n-4)*.9:stereo?
        10.4+(n-4)*1.2:(4.1+(n-4)*.78)*(1+1/(w->depth-1.38));
    double u[3];rotate_xyz(p,u,1);
    double unit=min(width,height>80?height-42:height*.80)*w->optics.scale/range;
    double den=1-u[2]*.03;
    double f=ortho?unit:unit/(__builtin_fabs(den)<.0001?.0001:den);
    point[0]=width*.5+limit(u[0]*f,-1.e6,1.e6);
    point[1]=(height>80?height-32:height)*.5+limit(u[1]*f,-1.e6,1.e6);
}
static void hypercube(Canvas v){
    Section s=section();int (*xy)[2]=work.plot.xy;
    const unsigned palette[]={0x7decde,0xc4a6ff,0xa68dff,0x7895f7,0xffc48e,0x78ceff};
    for(int i=0;i<s.n;i++){
        double u[10]={0},p[3];vertex(&s,i,u);project_vertex(u,p);
        cube_point(p,v.b,v.h,xy[i]);
        for(int j=0;j<s.free;j++)if(i&(1<<j)){
            int a=i^(1<<j);
            line(v,xy[i][0],xy[i][1],xy[a][0],xy[a][1],palette[j%6]);
        }
    }
    if(!s.n&&!capture&&v.b>=120&&v.h>=16)native_text(v.x+v.b/2-51,v.y+v.h/2-4,"Outside the shape",1,0xc6badf);
    for(int i=0;i<s.n;i++)dot(v,xy[i][0],xy[i][1],s.free<5?2:s.free<7?1:0,0xe3f6ff);
    axis_guide(v,1);
}
