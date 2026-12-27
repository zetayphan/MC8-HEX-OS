/* Lite 10 gravity lab. Fixed 1/90 step, pairwise kick-drift-kick. */
enum { GRAVITY_PANEL=17 };
typedef struct {double x,y,u,v,m,path[80][2];unsigned k,n;} Planet;
typedef struct {
    Planet b[64];unsigned n,steps,mode,playing,merge,vectors,trails;
    double strength,speed,zoom,mass,rem;uint64_t last;
} Orbit;
static Orbit orbit,orb_stage;
static double orb_root(double v){double z;__asm__("sqrtsd %1,%0":"=x"(z):"x"(v));return z;}
static double orb_radius(double m){
    double a=2,b=16;
    for(unsigned i=0;i<35;i++){
        double c=(a+b)*.5,t=c/3.4;t=t*t*t;
        if(t*t*.12<m)a=c;else b=c;
    }
    return (a+b)*.5;
}
static void orb_spawn(double x,double y,double u,double v,double mass){
    if(orbit.n<64)orbit.b[orbit.n++]=(Planet){x,y,u,v,mass,{{0}},0,0};
}
static void orb_init(unsigned mode){
    memset(&orbit,0,sizeof orbit);orbit.mode=mode;orbit.trails=1;
    orbit.speed=orbit.zoom=orbit.strength=1;orbit.mass=.12;
    if(mode==3){orb_spawn(-90,-9,32,4,36);orb_spawn(90,9,-32,-4,36);orbit.merge=1;return;}
    if(mode==1){
        double v=orb_root(180000./208);
        orb_spawn(-52,0,0,-v,100);orb_spawn(52,0,0,v,100);
    }else orb_spawn(0,0,0,0,120);
    unsigned n=mode==0?6:mode==1?5:38;
    for(unsigned i=0;i<n;i++){
        double r=mode==0?31+i*21:mode==1?120+i*9:20+i*3;
        double phi=i*(n>10?.36:2.4)+.5;
        double a=g_sin(phi+1.5707963267948966),b=g_sin(phi);
        double v=orb_root(1800*(mode==1?200:120)/r);
        orb_spawn(r*a,r*b,-v*b,v*a,.12);
    }
}
static void orb_kick(void){
    for(unsigned i=0;i<orbit.n;i++)for(unsigned j=i+1;j<orbit.n;j++){
        Planet *a=orbit.b+i,*b=orbit.b+j;
        double dx=b->x-a->x,dy=b->y-a->y,r=dx*dx+dy*dy+36;
        double f=10*orbit.strength/(r*orb_root(r));
        a->u+=dx*f*b->m;a->v+=dy*f*b->m;b->u-=dx*f*a->m;b->v-=dy*f*a->m;
    }
}
static void orb_step(void){
    orb_kick();
    for(unsigned i=0;i<orbit.n;i++){
        Planet *a=orbit.b+i;a->x+=a->u/90;a->y+=a->v/90;
        if(orbit.trails){
            a->path[a->k][0]=a->x;a->path[a->k][1]=a->y;
            a->k=(a->k+1)%80;if(a->n<80)a->n++;
        }
    }
    if(orbit.merge)for(unsigned i=0;i<orbit.n;i++)for(unsigned j=orbit.n-1;j>i;j--){
        Planet *a=orbit.b+i,*b=orbit.b+j;
        double dx=b->x-a->x,dy=b->y-a->y;
        if(orb_root(dx*dx+dy*dy)>orb_radius(a->m)+orb_radius(b->m))continue;
        double m=a->m+b->m;
        a->x=(a->m*a->x+b->m*b->x)/m;a->y=(a->m*a->y+b->m*b->y)/m;
        a->u=(a->m*a->u+b->m*b->u)/m;a->v=(a->m*a->v+b->m*b->v)/m;a->m=m;
        orbit.n--;for(unsigned k=j;k<orbit.n;k++)orbit.b[k]=orbit.b[k+1];
    }
    orb_kick();orbit.steps++;
}
static void orb_stats(void){
    double mass=0,px=0,py=0,e=0;
    for(unsigned i=0;i<orbit.n;i++){
        Planet *a=orbit.b+i;
        mass+=a->m;px+=a->m*a->u;py+=a->m*a->v;e+=.5*a->m*(a->u*a->u+a->v*a->v);
        for(unsigned j=0;j<i;j++){
            Planet *b=orbit.b+j;double dx=b->x-a->x,dy=b->y-a->y;
            e-=1800*orbit.strength*a->m*b->m/orb_root(dx*dx+dy*dy+36);
        }
    }
    print("Bodies ");print_num(orbit.n);print("   Steps ");print_num(orbit.steps);
    g_print("   Mass ",mass);g_print("\nMomentum ",px);g_print(", ",py);g_print("   Energy ",e);putc('\n');
}
static int orb_tick(uint64_t now){
    if(panel!=GRAVITY_PANEL||!orbit.playing){orbit.last=now;return 0;}
    unsigned dt=now-orbit.last>10?10:now-orbit.last;
    orbit.last=now;orbit.rem+=dt*.9*orbit.speed;
    unsigned k=(unsigned)orbit.rem;orbit.rem-=k;
    for(unsigned j=0;j<k;j++)orb_step();
    return k!=0;
}
static char orb_json[16384];
static unsigned orb_at;
static void oj(const char *s){while(*s&&orb_at<sizeof orb_json-1)orb_json[orb_at++]=*s++;orb_json[orb_at]=0;}
static void oj_num(double x){char text[30];g_decimal(text,x);oj(text);}
static int orb_save(const char *name){
    orb_at=0;oj("{\"steps\":");oj_num(orbit.steps);oj(",\"preset\":");oj_num(orbit.mode);
    oj(",\"merge\":");oj(orbit.merge?"true":"false");oj(",\"velocity\":");oj(orbit.vectors?"true":"false");
    oj(",\"trails\":");oj(orbit.trails?"true":"false");
    oj(",\"gravity\":\"");oj_num(orbit.strength);oj("\xc3\x97\",\"zoom\":\"");
    oj_num(orbit.zoom);oj("\xc3\x97 view\",\"speed\":\"");oj_num(orbit.speed);oj("\xc3\x97\",\"launch\":\"");
    oj(orbit.mass==80?"80 \xc2\xb7 Star":orbit.mass==12?"12 \xc2\xb7 Dwarf":orbit.mass==1?"1 \xc2\xb7 Giant":"0.12 \xc2\xb7 Planet");
    oj("\",\"bodies\":[");
    for(unsigned i=0;i<orbit.n;i++){
        Planet *p=orbit.b+i;
        if(!(g_abs(p->x)<1e8&&g_abs(p->y)<1e8&&g_abs(p->u)<1e8&&g_abs(p->v)<1e8&&p->m<=1e7))return 0;
        if(i)oj(",");
        oj("{\"x\":");oj_num(p->x);oj(",\"y\":");oj_num(p->y);oj(",\"vx\":");oj_num(p->u);
        oj(",\"vy\":");oj_num(p->v);oj(",\"m\":");oj_num(p->m);oj("}");
    }
    oj("]}");return orb_at<sizeof orb_json-1&&mc_blob_write(name,(uint8_t*)orb_json,orb_at)>=0;
}
static void or_ws(const char **s){while(**s&&**s<=32)(*s)++;}
static int or_tok(const char **s,const char *t){
    or_ws(s);if(!lx_prefix(*s,t))return 0;
    *s+=lx_len(t);or_ws(s);return 1;
}
static int or_number(const char **s,double *v,double max){
    GraphInput p={*s,0,0,0};int neg=g_take(&p,"-");double x=g_number(&p);
    if(p.err||!(x<=max))return 0;
    *s=p.s;*v=neg?-x:x;return 1;
}
static int orb_load(const char *name){
    int n=mc_blob_read(name,(uint8_t*)orb_json,sizeof orb_json-1);if(n<=0)return 0;
    orb_json[n]=0;const char *s=orb_json;
    Orbit *o=&orb_stage;memset(o,0,sizeof *o);o->zoom=o->strength=o->speed=1;o->mass=.12;o->trails=1;
    if(!or_tok(&s,"{"))return 0;
    unsigned fields=0;
    const char *keys[]={"\"steps\"","\"preset\"","\"merge\"","\"velocity\"","\"trails\"","\"gravity\"","\"zoom\"","\"speed\"","\"launch\"","\"bodies\""};
    do{
        unsigned f=0;while(f<10&&!or_tok(&s,keys[f]))f++;
        if(f==10||fields&(1u<<f)||!or_tok(&s,":"))return 0;
        fields|=1u<<f;double x;
        if(f<2){
            if(!or_number(&s,&x,f?3:4294967295.)||x<0||x!=(unsigned)x)return 0;
            if(f)o->mode=x;else o->steps=x;
        }else if(f<5){
            unsigned on=or_tok(&s,"true");if(!on&&!or_tok(&s,"false"))return 0;
            if(f==2)o->merge=on;else if(f==3)o->vectors=on;else o->trails=on;
        }else if(f<9){
            if(!or_tok(&s,"\"")||!or_number(&s,&x,f==8?80:4)||x<0)return 0;
            while(*s&&*s!='"')s++;
            if(!or_tok(&s,"\""))return 0;
            if(f==5)o->strength=x;else if(f==6&&x>=.25)o->zoom=x;else if(f==7&&x>=.25)o->speed=x;else if(f==8&&x>=.12)o->mass=x;
        }else{
            if(!or_tok(&s,"["))return 0;
            do{
                if(o->n>=64||!or_tok(&s,"{"))return 0;
                Planet *b=&o->b[o->n++];unsigned mask=0;
                const char *p[]={"\"x\"","\"y\"","\"vx\"","\"vy\"","\"m\""};
                double *dest[]={&b->x,&b->y,&b->u,&b->v,&b->m};
                do{
                    unsigned k=0;while(k<5&&!or_tok(&s,p[k]))k++;
                    if(k==5||mask&(1u<<k)||!or_tok(&s,":")||!or_number(&s,dest[k],k==4?1e7:99999999.999999))return 0;
                    mask|=1u<<k;
                }while(or_tok(&s,","));
                if(mask!=31||b->m<.000001||!or_tok(&s,"}"))return 0;
            }while(or_tok(&s,","));
            if(!or_tok(&s,"]"))return 0;
        }
    }while(or_tok(&s,","));
    if((fields&513)!=513||!or_tok(&s,"}")||s!=orb_json+n)return 0;
    orbit=*o;return 1;
}
static int orb_cmd(const char *s){
    const char *a=take(s,"orbit"),*v;if(!a)return 0;
    if(!orbit.n)orb_init(0);
    panel=GRAVITY_PANEL;
    if(str_eq(a,"solar"))orb_init(0);
    else if(str_eq(a,"binary"))orb_init(1);
    else if(str_eq(a,"cluster"))orb_init(2);
    else if(str_eq(a,"collision"))orb_init(3);
    else if(str_eq(a,"play")){orbit.playing=1;orbit.last=timer_ticks;}
    else if(str_eq(a,"pause"))orbit.playing=0;
    else if(str_eq(a,"merge"))orbit.merge^=1;
    else if(str_eq(a,"vectors"))orbit.vectors^=1;
    else if(str_eq(a,"trails"))orbit.trails^=1;
    else if((v=take(a,"step"))){
        int n=*v?readval(&v,1000):1;if(*v||n<1)goto help;
        orbit.playing=0;while(n--)orb_step();
    }else if((v=take(a,"save"))){print(orb_save(v)?"Orbit exported\n":"Check output name and space\n");return 1;}
    else if((v=take(a,"load"))){print(orb_load(v)?"Orbit loaded\n":"Invalid orbit snapshot\n");return 1;}
    else if((v=take(a,"spawn"))){
        double pos[5];for(int i=0;i<5;i++){or_ws(&v);if(!or_number(&v,pos+i,100000))goto help;}
        if(*v||pos[4]<.000001||orbit.n==64)goto help;
        orb_spawn(pos[0],pos[1],pos[2],pos[3],pos[4]);
    }else if((v=take(a,"gravity"))||(v=take(a,"speed"))||(v=take(a,"zoom"))||(v=take(a,"mass"))){
        double f;if(!or_number(&v,&f,80)||*v)goto help;
        if(*a=='m'){if(g_abs(f-.12)<1e-10)f=.12;if(f!=.12&&f!=1&&f!=12&&f!=80)goto help;orbit.mass=f;}
        else if((f==0&&*a=='g')||f==.25||f==.5||f==1||f==2||f==4){
            if(*a=='g')orbit.strength=f;else if(*a=='s')orbit.speed=f;else orbit.zoom=f;
        }else goto help;
    }else if(*a&&!str_eq(a,"stats"))goto help;
    orb_stats();return 1;
help:
    print("orbit solar / binary / cluster / collision\norbit play / pause / step N / merge / vectors / trails\n"
          "orbit gravity F / speed F / zoom F / mass M\norbit spawn X Y VX VY MASS / save FILE / load FILE\n");return 1;
}
static void orb_draw(int x,int y,int w,int h,int click){
    if(h<40)return;
    int cx=w/2,cy=h/2+10;double scale=orbit.zoom*(h-24)/340;
    if(click){
        if(y<20||orbit.n>=64)return;
        double X=(x-cx)/scale,Y=(y-cy)/scale,m=0;
        for(unsigned j=0;j<orbit.n;j++)m+=orbit.b[j].m;
        double r=orb_root(X*X+Y*Y);if(r<8)r=8;
        double v=orb_root(1800*orbit.strength*m/r)/r;
        orb_spawn(X,Y,g_limit(-v*Y,-500,500),g_limit(v*X,-500,500),orbit.mass);dashboard();return;
    }
    native_text(x+6,y+6,"GRAVITY",1,AQUA);native_num(x+72,y+6,orbit.n,1,LIGHT);
    native_text(x+110,y+6,orbit.playing?"PLAYING":"PAUSED",1,MUTED);native_num(x+178,y+6,orbit.steps,1,FRUIT);
    for(unsigned i=0;i<orbit.n;i++){
        Planet *b=orbit.b+i;unsigned col=inks[1+i%8];
        if(orbit.trails)for(unsigned k=0;k<b->n;k++){
            double px=cx+b->path[k][0]*scale,py=cy+b->path[k][1]*scale;
            if(px>=0&&py>=20&&px<w&&py<h)rect(x+(int)px,y+(int)py,1,1,col);
        }
        double xx=cx+b->x*scale,yy=cy+b->y*scale;
        if(!(xx>=0&&xx<w&&yy>=20&&yy<h))continue;
        int r=(int)orb_radius(b->m);
        for(int dy=-r;dy<=r;dy++)for(int dx=-r;dx<=r;dx++)
            if(dx*dx+dy*dy<=r*r&&xx+dx>=0&&xx+dx<w&&yy+dy>=20&&yy+dy<h)
                rect(x+(int)xx+dx,y+(int)yy+dy,1,1,col);
        if(orbit.vectors)for(int k=1;k<=32;k++){
            double a=xx+b->u*k*scale/80,c=yy+b->v*k*scale/80;
            if(a>=0&&a<w&&c>=20&&c<h)rect(x+(int)a,y+(int)c,1,1,LIGHT);
        }
    }
}
