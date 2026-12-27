/* Lite expression debugger. Replay a prefix against a clean environment.
   No I/O or persistent side effects during evaluation. */
typedef struct {double x;const char *s;} HValue;
static struct {
    char arena[131073],names[256][64],stmt[MC_DATA];
    HValue val[256];const char *p,*err;
    unsigned vars,at,depth,count,line,budget;
} hx;
static void hskip(void){while(*hx.p==' '||*hx.p=='\r'||*hx.p=='\t')hx.p++;}
static int hid(char c){return c=='_'||(c>='a'&&c<='z')||(c>='A'&&c<='Z');}
static int hname(char *out){
    hskip();if(!hid(*hx.p))return 0;
    unsigned n=0;
    while(hid(*hx.p)||(*hx.p>='0'&&*hx.p<='9')){
        if(n>=63){hx.err="Name too long";return 0;}
        out[n++]=*hx.p++;
    }
    out[n]=0;hskip();return 1;
}
static int hmatch(char c){hskip();if(*hx.p!=c)return 0;hx.p++;return 1;}
static HValue hfail(const char *why){if(!hx.err)hx.err=why;return (HValue){0};}
static HValue hn(double x){if(!(g_abs(x)<=1e100))return hfail("Numeric range");return (HValue){x,0};}
static HValue htext(const char *a,const char *b){
    unsigned n=lx_len(a),k=lx_len(b);
    if(n+k>4096||hx.at+n+k+1>sizeof hx.arena)return hfail("String capacity");
    char *p=hx.arena+hx.at;memcpy(p,a,n);memcpy(p+n,b,k+1);hx.at+=n+k+1;
    return (HValue){0,p};
}
static HValue hexpr(unsigned prec);
static double hlog(double x){
    if(!(x>0))return 1e101;
    double z;__asm__ volatile("fldln2; fldl %1; fyl2x; fstpl %0":"=m"(z):"m"(x):"st","st(1)");return z;
}
static double hatan(double y,double x){
    double z;__asm__ volatile("fldl %1; fldl %2; fpatan; fstpl %0":"=m"(z):"m"(y),"m"(x):"st","st(1)");return z;
}
static HValue hfunc(const char *key){
    double a[24];unsigned n=0;
    do{
        HValue v=hexpr(1);if(hx.err||v.s||n>=24)return hfail("Expected numeric arguments");
        a[n++]=v.x;
    }while(hmatch(','));
    if(!hmatch(')'))return hfail("Expected )");
    double x=a[0];
    if(n==2&&str_eq(key,"pow"))return hn(calc_power(x,a[1]));
    if(n==2&&str_eq(key,"log")&&x>0&&a[1]>0&&a[1]!=1)return hn(hlog(x)/hlog(a[1]));
    if(n>1&&(str_eq(key,"max")||str_eq(key,"min"))){
        for(unsigned j=1;j<n;j++)if(key[1]=='a'?x<a[j]:x>a[j])x=a[j];
        return hn(x);
    }
    if((n==1||n==2)&&str_eq(key,"round")){
        if(n==2&&(g_abs(a[1])>100||a[1]!=calc_floor(a[1])))return hfail("Rounding precision");
        int places=n==1?0:(int)a[1];
        long double scale=1;
        for(int j=0;j<(places<0?-places:places);j++)scale*=10;
        long double y=places>=0?x*scale:x/scale;
        if(y>9e15L||y< -9e15L)return hn(x);
        int64_t floor=(int64_t)y;
        if(floor>y)floor--;
        long double fraction=y-floor;
        if(fraction>.5L||(fraction==.5L&&(floor&1)))floor++;
        return hn(places>=0?floor/scale:floor*scale);
    }
    if(n!=1)return hfail("Argument count");
    if(str_eq(key,"sqrt")&&x>=0)return hn(orb_root(x));
    if(str_eq(key,"abs"))return hn(g_abs(x));
    if(str_eq(key,"floor"))return hn(calc_floor(x));
    if(str_eq(key,"ceil"))return hn(-calc_floor(-x));
    if(str_eq(key,"degrees"))return hn(x*57.29577951308232);
    if(str_eq(key,"radians"))return hn(x*.017453292519943295);
    if(str_eq(key,"log"))return hn(hlog(x));
    if(str_eq(key,"log10")&&x>0)return hn(hlog(x)/2.302585092994046);
    if(str_eq(key,"exp")){
        if(x<-746)return hn(0);
        if(x>230.2585093)return hfail("Numeric range");
        double f=calc_power(2.718281828459045,x/8);f*=f;f*=f;return hn(f*f);
    }
    if(str_eq(key,"atan"))return hn(hatan(x,1));
    if(str_eq(key,"asin")&&g_abs(x)<=1)return hn(hatan(x,orb_root(1-x*x)));
    if(str_eq(key,"acos")&&g_abs(x)<=1)return hn(hatan(orb_root(1-x*x),x));
    if(g_abs(x)<=1e12){
        if(str_eq(key,"sin"))return hn(g_sin(x));
        if(str_eq(key,"cos"))return hn(g_sin(x+1.5707963267948966));
        if(str_eq(key,"tan"))return hn(g_sin(x)/g_sin(x+1.5707963267948966));
    }
    return hfail("Unknown function or domain");
}
static unsigned hv_index(const char *name){
    unsigned i=0;while(i<hx.vars&&!str_eq(hx.names[i],name))i++;return i;
}
static HValue hatom(void){
    if(hmatch('(')){HValue a=hexpr(1);if(!hmatch(')'))return hfail("Expected )");return a;}
    if(*hx.p=='-'||*hx.p=='+'){
        char op=*hx.p++;HValue a=hexpr(3);
        return a.s?hfail("Numeric unary operator"):hn(op=='-'?-a.x:a.x);
    }
    if(*hx.p=='"'||*hx.p=='\''){
        char quote=*hx.p++;unsigned start=hx.at;
        while(*hx.p&&*hx.p!=quote){
            char c=*hx.p++;
            if(c=='\\'&&*hx.p){c=*hx.p++;c=c=='t'?9:c=='n'?10:c=='r'?13:c;}
            if(hx.at-start>=4096||hx.at+1>=sizeof hx.arena)return hfail("String capacity");
            hx.arena[hx.at++]=c;
        }
        if(!*hx.p||hx.at>=sizeof hx.arena)return hfail("Unclosed string");
        hx.p++;hx.arena[hx.at++]=0;return (HValue){0,hx.arena+start};
    }
    char key[64];
    if(hname(key)){
        if(hmatch('('))return hfunc(key);
        unsigned i=hv_index(key);if(i<hx.vars)return hx.val[i];
        if(str_eq(key,"e")||str_eq(key,"E"))return hn(2.718281828459045);
        if(str_eq(key,"pi")||str_eq(key,"PI"))return hn(3.141592653589793);
        if(str_eq(key,"True")||str_eq(key,"False"))return hn(*key=='T');
        return hfail("Unknown variable");
    }
    long double n=0,scale=1;
    unsigned digits=0;
    for(int part=0;part<2;part++){
        while(*hx.p>='0'&&*hx.p<='9'){
            n=n*10+(*hx.p++-'0');if(part)scale*=10;digits++;
        }
        if(part||*hx.p!='.')break;
        hx.p++;
    }
    if(!digits)return hfail("Expected value");
    if(*hx.p=='e'||*hx.p=='E'){
        hx.p++;int minus=*hx.p=='-';if(minus||*hx.p=='+')hx.p++;
        if(*hx.p<'0'||*hx.p>'9')return hfail("Exponent");
        int e=0;
        while(*hx.p>='0'&&*hx.p<='9'){
            e=e*10+(*hx.p++-'0');if(e>400)return hfail("Exponent range");
        }
        while(e--)if(minus)scale*=10;else n*=10;
    }
    return hn(n/scale);
}
static HValue hexpr(unsigned prec){
    if(hx.depth>=32)return hfail("Nesting limit");
    hx.depth++;
    HValue a=hatom();
    while(!hx.err){
        hskip();char c=*hx.p;
        unsigned len=(c=='*'||c=='/')&&hx.p[1]==c?2:1;
        unsigned level=c=='+'||c=='-'?1:c=='*'&&len==2?3:c=='*'||c=='/'||c=='%'?2:0;
        if(level<prec)break;
        hx.p+=len;HValue b=hexpr(level+(level!=3));
        if(hx.err)break;
        if(a.s||b.s)a=c=='+'&&a.s&&b.s?htext(a.s,b.s):hfail("Type mismatch");
        else if(c=='+')a=hn(a.x+b.x);
        else if(c=='-')a=hn(a.x-b.x);
        else if(c=='*')a=hn(len==2?calc_power(a.x,b.x):a.x*b.x);
        else if(!b.x)a=hfail("Division by zero");
        else if(c=='%')a=hn(a.x-calc_floor(a.x/b.x)*b.x);
        else a=hn(len==1?a.x/b.x:calc_floor(a.x/b.x));
    }
    hx.depth--;return a;
}
static void hreset(void){hx.depth=hx.count=hx.vars=hx.at=hx.budget=0;hx.err=0;hx.line=1;}
static int hcalc(const char *expr,char *out,unsigned cap){
    hreset();hx.p=expr;HValue v=hexpr(1);hskip();
    if(hx.err||*hx.p||v.s)return calc_eval(expr,out,cap);
    return calc_result(v.x,out,cap);
}
static void hstatement(int verbose){
    hx.p=hx.stmt;hskip();if(!*hx.p||lx_prefix(hx.p,"//"))return;
    const char *start=hx.p;char key[64];int assign=0,output=0;
    if(hname(key)){
        if(str_eq(key,"let")||str_eq(key,"var")||str_eq(key,"const")){
            if(!hname(key))return (void)hfail("Expected variable name");
        }
        assign=hmatch('=');
        if(!assign&&str_eq(key,"print"))output=1;
        if(!assign&&!output)hx.p=start;
    }
    HValue a=hexpr(1);hskip();
    if(hx.err||*hx.p)return (void)hfail("Unexpected token");
    char buffer[80];if(!a.s)calc_result(a.x,buffer,sizeof buffer);
    const char *text=a.s?a.s:buffer;
    hx.budget+=lx_len(text);if(hx.budget>131072)return (void)hfail("Output limit");
    if(assign){
        unsigned i=hv_index(key);
        if(i==256)return (void)hfail("Variable limit");
        if(i==hx.vars){memcpy(hx.names[i],key,lx_len(key)+1);hx.vars++;}
        hx.val[i]=a;
    }
    hx.count++;
    if(verbose||output){
        if(assign){print(key);print(" = ");}
        print(text);putc('\n');
    }
}
static void hrun(Document *d,unsigned limit,unsigned through,int verbose){
    hreset();const char *s=d->text;
    while(*s&&hx.count<limit&&hx.line<=through&&!hx.err){
        unsigned n=0;char quote=0;
        while(*s&&*s!='\n'){
            char c=*s++;
            if(quote){
                if(c=='\\'&&*s&&*s!='\n'){hx.stmt[n++]=c;c=*s++;}
                else if(c==quote)quote=0;
            }else if(c=='#'||(c=='/'&&*s=='/'&&!n)){while(*s&&*s!='\n')s++;break;}
            else if(c==';')break;
            else if(c=='\''||c=='"')quote=c;
            hx.stmt[n++]=c;
        }
        hx.stmt[n]=0;unsigned old=hx.count;hstatement(verbose);
        if(old!=hx.count||hx.err)d->top=hx.line>4?hx.line-4:0;
        if(!hx.err&&*s=='\n'){s++;hx.line++;}
    }
    d->pc=hx.count;
    if(hx.err){print("HEX error on line ");print_num(hx.line);print("  ");print(hx.err);putc('\n');}
    else {print("HEX statements ");print_num(hx.count);print("   variables ");print_num(hx.vars);putc('\n');}
}
static int hcmd(const char *s){
    const char *q=take(s,"hex"),*a;
    if(!q&&!(q=take(s,"doc hex")))return 0;
    if(str_eq(q,"sample")){
        const char *name="projects/orbit.hex";
        if(ram_index(name)<0)lx_new(name,"# Travel distance for one circular orbit\nlet radius = 12\nlet pi = 3.14159265\nlet circumference = 2 * pi * radius\nprint(circumference)\n",0);
        if(lx_open(name)){print("Try hex step / hex back / hex to 4 / hex run\n");return 1;}
    }
    if((a=take(q,"run"))&&*a){if(!lx_open(a)){print("Cannot open source\n");return 1;}q="run";}
    Document *d=lx_active();
    if(!*d->path){print("Try hex sample or edit FILE\n");return 1;}
    panel=7;
    if(str_eq(q,"step"))hrun(d,d->pc+1,8192,1);
    else if(str_eq(q,"back"))hrun(d,d->pc?d->pc-1:0,8192,1);
    else if(str_eq(q,"run"))hrun(d,8192,8192,0);
    else if(str_eq(q,"reset"))hrun(d,0,8192,0);
    else if((a=take(q,"to"))){
        int n=readval(&a,8192);
        if(*a||n<1)print("hex to LINE\n");else hrun(d,8192,n,1);
    }else print("hex sample / run [FILE] / step / back / reset / to LINE\n");
    return 1;
}
