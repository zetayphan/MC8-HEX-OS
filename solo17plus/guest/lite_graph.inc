/* Freestanding port of HEX OS Lite's Research Lab function graph.
 * Sample in world coordinates once per view change. Drawing uses the cached
 * samples, never evaluates expressions in the mouse interrupt handler. */
enum { G_SIZE=401,G_PANEL=8 };
static struct graph_data {
    char formula[111];
    double center,extent,lo,hi,ys[G_SIZE];
    uint8_t valid[G_SIZE];
    int cursor;
} gp,gp_stage;
static double g_abs(double x){return x<0?-x:x;}
static double g_limit(double x,double low,double high){return x<low?low:x>high?high:x;}
static double g_sin(double x) {
    const double pi=3.141592653589793;
    x-=2*pi*(int64_t)(x/(2*pi));
    if(x>pi)x-=2*pi;
    if(x<-pi)x+=2*pi;
    if(x>pi/2)x=pi-x;
    if(x<-pi/2)x=-pi-x;
    double z=x*x;
    return x*(1-z*(1./6-z*(1./120-z*(1./5040-z*(1./362880-z*(1./39916800-z*(1./6227020800)))))));
}
typedef struct { const char *s;double x;int err;unsigned depth; } GraphInput;
static void g_ws(GraphInput *p){while(*p->s==' '||*p->s=='\t')p->s++;}
static int g_take(GraphInput *p,const char *word){
    g_ws(p);
    const char *s=p->s;
    while(*word&&*s==*word){word++;s++;}
    if(*word)return 0;
    p->s=s;return 1;
}
static double g_number(GraphInput *p){
    double x=0,div=1;
    int digits=0;
    while(*p->s>='0'&&*p->s<='9'){x=x*10+*p->s++-'0';digits++;}
    if(*p->s=='.'){
        p->s++;
        while(*p->s>='0'&&*p->s<='9'){div*=10;x+=(*p->s++-'0')/div;digits++;}
    }
    if(!digits)p->err=1;
    if(*p->s=='e'||*p->s=='E'){
        p->s++;int neg=*p->s=='-';if(neg||*p->s=='+')p->s++;
        unsigned e=0;
        if(*p->s<'0'||*p->s>'9')p->err=1;
        while(*p->s>='0'&&*p->s<='9'){
            e=e*10+*p->s++-'0';if(e>100){p->err=1;return 0;}
        }
        while(e--)x=neg?x/10:x*10;
    }
    return x;
}
static double g_expr(GraphInput *p,unsigned level);
static double g_primary(GraphInput *p){
    if(g_take(p,"-"))return -g_expr(p,3);
    if(g_take(p,"+"))return g_expr(p,3);
    if(g_take(p,"x")||g_take(p,"X"))return p->x;
    if(g_take(p,"pi"))return 3.141592653589793;
    static const char *const funcs[]={"","sin","cos","tan","sqrt","abs"};
    for(int i=5;i>=0;i--){
        if(!g_take(p,funcs[i]))continue;
        if(!g_take(p,"(")){if(i)p->err=1;break;}
        double arg=g_expr(p,1);
        if(!g_take(p,")")||p->err||!(g_abs(arg)<=1e12)){p->err=1;return 0;}
        if(!i)return arg;
        if(i==1)return g_sin(arg);
        if(i==2)return g_sin(arg+1.5707963267948966);
        if(i==3){
            double c=g_sin(arg+1.5707963267948966);
            if(g_abs(c)<1e-9){p->err=1;return 0;}
            return g_sin(arg)/c;
        }
        if(i==4) {
            if(arg<0){p->err=1;return 0;}
            double y=arg>1?arg:1;
            if(!arg)return 0;
            for(int k=0;k<50;k++)y=0.5*(y+arg/y);
            return y;
        }
        return g_abs(arg);
    }
    return g_number(p);
}
static double g_expr(GraphInput *p,unsigned level){
    if(p->depth>=18){p->err=1;return 0;}
    p->depth++;
    double x=g_primary(p);
    while(!p->err){
        if(!(g_abs(x)<=1e12)){p->err=1;break;}
        g_ws(p);char op=*p->s;
        unsigned prec=(op=='+'||op=='-')?1:(op=='*'||op=='/')?2:op=='^'?3:0;
        if(prec<level)break;
        p->s++;
        double y=g_expr(p,op=='^'?prec:prec+1);
        if(p->err||!(g_abs(y)<=1e12)){p->err=1;break;}
        if(op=='+')x+=y;
        else if(op=='-')x-=y;
        else if(op=='*')x*=y;
        else if(op=='/'){if(y==0)p->err=1;else x/=y;}
        else{
            if(g_abs(y)>32||y!=(int)y||(!x&&y<0)){p->err=1;break;}
            double factor=y<0?1/x:x;
            x=1;
            for(int i=0;i<(int)g_abs(y);i++)x*=factor;
        }
    }
    p->depth--;return x;
}
static int g_eval(const char *formula,double x,double *result){
    GraphInput p={formula,x,0,0};
    *result=g_expr(&p,1);g_ws(&p);
    return !p.err&&!*p.s&&g_abs(*result)<=1e12;
}
/* Use the kernel's general calculator for sample positions and offsets. */
static int g_scalar(const char *s,double *x){
    char buf[96];
    if(!calc_eval(s,buf,sizeof buf))return 0;
    GraphInput p={buf,0,0,0};
    int neg=g_take(&p,"-");
    double n=g_number(&p);
    if(p.err||*p.s||!(n<=1e8))return 0;
    *x=neg?-n:n;return 1;
}
static unsigned g_decimal(char *out,double x){
    if(!(g_abs(x)<=1e12)){out[0]='?';out[1]=0;return 1;}
    uint64_t v=(uint64_t)(g_abs(x)*1000000+.5);
    char temp[22];unsigned n=0,j=0;
    if(x<0&&v)out[j++]='-';
    do{temp[n++]='0'+v%10;v/=10;}while(v||n<7);
    while(n){if(n==6)out[j++]='.';out[j++]=temp[--n];}
    while(out[j-1]=='0')j--;
    if(out[j-1]=='.')j--;
    out[j]=0;return j;
}
static void g_print(const char *title,double value){
    char buf[28];g_decimal(buf,value);print(title);print(buf);
}
static double g_x(const struct graph_data *g,int i){
    return g->center+g->extent*((i-200)/200.);
}
static int g_refresh(const char *s,double center,double extent){
    struct graph_data *g=&gp_stage;
    unsigned n=0;
    while(s[n]){
        if(n>=sizeof g->formula-1){print("Formula limit 110 characters\n");return 0;}
        g->formula[n]=s[n];n++;
    }
    g->formula[n]=0;g->cursor=-1;
    g->center=g_limit(center,-1e8,1e8);g->extent=g_limit(extent,.001,1e6);
    unsigned seen=0;
    for(int i=0;i<G_SIZE;i++){
        g->valid[i]=g_eval(s,g_x(g,i),&g->ys[i]);
        if(g->valid[i]){
            double y=g->ys[i];
            if(!seen||g->lo>y)g->lo=y;
            if(!seen||g->hi<y)g->hi=y;
            seen++;
        }
    }
    if(!seen){
        print("No valid values. Try plot sin(x) or plot help\n");return 0;
    }
    double pad=(g->hi-g->lo)*0.08;
    if(pad<1e-9)pad=1;
    g->lo-=pad;g->hi+=pad;
    gp=*g;panel=G_PANEL;
    print("y = ");print(gp.formula);g_print("\nx  ",g_x(&gp,0));g_print(" to ",g_x(&gp,400));
    print("   samples ");print_num(seen);print("/401\n");return 1;
}
static void g_sample(double x) {
    double y,l,r;
    g_print("x ",x);
    gp.cursor=-1;
    if(!g_eval(gp.formula,x,&y)){print("   undefined\n");return;}
    g_print("   y ",y);
    double h=g_limit(gp.extent/10000,1e-5,.01);
    if(g_eval(gp.formula,x-h,&l)&&g_eval(gp.formula,x+h,&r))g_print("   slope ~ ",(r-l)/(2*h));
    else print("   slope undefined");
    print("\n");
    if(g_abs(x-gp.center)<=gp.extent)gp.cursor=(int)(200.5+200*(x-gp.center)/gp.extent);
}
static void g_csv(const char *name){
    if(!ram_path(name)||ram_index(name)>=0){print("Choose a new filename\n");return;}
    static char content[MC_DATA];
    char row[60];
    unsigned pos=4;
    content[0]='x';content[1]=',';content[2]='y';content[3]='\n';
    for(int i=0;i<G_SIZE;i++){
        unsigned j=g_decimal(row,g_x(&gp,i));row[j++]=',';
        if(gp.valid[i])j+=g_decimal(row+j,gp.ys[i]);
        row[j++]='\n';
        if(pos+j>=MC_DATA){print("CSV exceeds 8 KiB. Reduce the range.\n");return;}
        for(unsigned k=0;k<j;k++)content[pos++]=row[k];
    }
    ram_touch(name);int id=ram_index(name);if(id<0)return;
    struct mc_ramfile *f=ramfiles+id;
    for(unsigned i=0;i<pos;i++)f->data[i]=content[i];
    f->length=pos;f->data[pos]=0;
    print("Saved 401 samples\n");
}
static int graph_extra(const char *s){
    const char *arg;double x=0;
    if((arg=take(s,"plot"))||(!str_eq(s,"graph")?0:panel!=RESEARCH)){
        if(arg&&str_eq(arg,"help")){
            print("plot sin(x)+cos(2*x)/2\n"
                  "x pi + - * / ^ (integer powers) abs sqrt sin cos tan\n"
                  "pan left|right|DX    zoom in|out|FACTOR    plotreset\n"
                  "sample X    slope X    plotcsv NAME\n");return 1;
        }
        g_refresh(arg&&*arg?arg:gp.formula[0]?gp.formula:"sin(x)+cos(2*x)/2",gp.extent?gp.center:0,gp.extent?gp.extent:8);
        return 1;
    }
    if(panel!=G_PANEL||!gp.extent)return 0;
    if((arg=take(s,"pan"))){
        if(str_eq(arg,"left"))x=-gp.extent/2;
        else if(str_eq(arg,"right"))x=gp.extent/2;
        else if(!g_scalar(arg,&x)){print("pan left|right|DX\n");return 1;}
        g_refresh(gp.formula,gp.center+x,gp.extent);
    }else if((arg=take(s,"zoom"))){
        if(str_eq(arg,"in"))x=2;
        else if(str_eq(arg,"out"))x=.5;
        else if(!g_scalar(arg,&x)||x<=0){print("zoom in|out|FACTOR\n");return 1;}
        g_refresh(gp.formula,gp.center,gp.extent/x);
    }else if(str_eq(s,"plotreset"))g_refresh(gp.formula,0,8);
    else if((arg=take(s,"sample"))||(arg=take(s,"slope"))){
        if(!g_scalar(arg,&x))print("sample X   or   slope X\n");
        else g_sample(x);
    }else if((arg=take(s,"plotcsv")))g_csv(arg);
    else return 0;
    return 1;
}
static void graph_draw(int x,int y,int w,int h) {
    if(!gp.extent||w<2||h<2)return;
    rect(x,y,w,h,0x10182d);
    for(int i=1;i<8;i++)rect(x+i*w/8,y,1,h,0x202e48);
    for(int i=1;i<4;i++)rect(x,y+i*h/4,w,1,0x202e48);
    if(g_abs(gp.center)<=gp.extent)rect(x+(int)((w-1)*(1-gp.center/gp.extent)/2),y,1,h,0x8595c3);
    if(gp.lo<=0&&gp.hi>=0)rect(x,y+(int)((h-1)*gp.hi/(gp.hi-gp.lo)),w,1,0x8595c3);
    int prev=-1;
    for(int px=0;px<w;px++){
        int i=(px*400)/(w-1),k=i<400?i+1:i;
        if(!gp.valid[i]||!gp.valid[k]){prev=-1;continue;}
        double f=px*400.0/(w-1)-i;
        double v=gp.ys[i]*(1-f)+gp.ys[k]*f;
        int py=(int)g_limit((h-1)*(gp.hi-v)/(gp.hi-gp.lo),0,h-1);
        int d=py-prev;if(d<0)d=-d;
        if(prev<0||d>h/2){d=0;prev=py;}
        rect(x+px,y+(py<prev?py:prev),1,d+1,0x67efd0);
        prev=py;
    }
    if(gp.cursor>=0&&gp.cursor<=400){
        int px=gp.cursor*(w-1)/400;
        rect(x+px,y,1,h,0xffbf70);
    }
    if(w>=170&&h>=42){
        char s[28];
        g_decimal(s,gp.hi);native_text(x+3,y+3,s,1,0xb9bfee);
        g_decimal(s,gp.lo);native_text(x+3,y+h-10,s,1,0xb9bfee);
    }
}
static void graph_pick(int x,int y,int w,int h){
    if(!gp.extent||x<0||y<0||w<2||x>=w||y>=h)return;
    g_sample(g_x(&gp,(x*400+(w-1)/2)/(w-1)));
}
