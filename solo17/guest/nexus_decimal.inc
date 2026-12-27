/* Base-10 coefficient arithmetic for the v12 decimal functions. Inputs have
 * up to 256 digits. The largest aligned sum uses <= 768 digits. All temporary
 * coefficients reside here, outside the kernel stack. */
enum {DIGITS=800};
typedef struct {unsigned char d[DIGITS];int n,e,neg;} Decimal;
static Decimal dec_a,dec_b,dec_z,dec_t,dec_r;
static void zero(Decimal *v){v->d[0]=0;v->n=1;v->e=v->neg=0;}
static void trim(Decimal *v){while(v->n>1&&!v->d[v->n-1])v->n--;}
static int is_zero(Decimal *v){return v->n==1&&!v->d[0];}
static int decimal_bounds(Decimal *v){
    int high=v->e+v->n-1;
    if(high< -256||high>256)fail("Decimal exponent range");
    return !nx.err;
}
static void decimal_parse(Decimal *v,Value a){
    char buf[40];
    if(a.type!=TEXT&&(a.type!=NUMBER||a.x!=(long long)a.x)){fail("Decimal needs integer or text");return;}
    const char *s=repr(a,buf);
    if(length(s)>256){fail("Decimal input too long");return;}
    zero(v);v->n=0;v->neg=*s=='-';if(v->neg||*s=='+')s++;
    int point=0;
    while(*s){
        if(digit(*s)){v->d[v->n++]=*s-'0';v->e-=point;}
        else if(*s=='.'&&!point)point=1;
        else break;
        s++;
    }
    if(*s=='e'||*s=='E'){
        s++;int minus=*s=='-';if(minus||*s=='+')s++;
        int e=0,n=0;
        while(digit(*s)&&n<3){e=e*10+*s++-'0';n++;}
        if(!n)fail("Missing exponent");
        v->e+=minus?-e:e;
    }
    if(!v->n||*s){fail("Invalid decimal");return;}
    for(int i=0;i<v->n/2;i++){
        int j=v->n-i-1,d=v->d[j];v->d[j]=v->d[i];v->d[i]=d;
    }
    trim(v);decimal_bounds(v);
}
static void extend(Decimal *v,int n){
    if(is_zero(v)||!n)return;
    if(n<0||n>=DIGITS-v->n){fail("Decimal digit limit");return;}
    for(int i=v->n-1;i>=0;--i)v->d[i+n]=v->d[i];
    for(int i=0;i<n;i++)v->d[i]=0;
    v->n+=n;
}
static int cmp(Decimal *a,Decimal *b){
    if(a->n!=b->n)return a->n-b->n;
    for(int i=a->n-1;i>=0;i--)if(a->d[i]!=b->d[i])return a->d[i]-b->d[i];
    return 0;
}
static void subtract(Decimal *a,Decimal *b){
    int borrow=0;
    for(int i=0;i<a->n;i++){
        int d=a->d[i]-(i<b->n?b->d[i]:0)-borrow;
        borrow=d<0;a->d[i]=d+borrow*10;
    }
    trim(a);
}
static void append_digit(Decimal *a,int d){
    extend(a,1);a->d[0]=d;
}
static void decimal_add(Decimal *z,Decimal *a,Decimal *b){
    z->e=a->e<b->e?a->e:b->e;
    extend(a,a->e-z->e);extend(b,b->e-z->e);
    if(cmp(a,b)<0){Decimal *t=a;a=b;b=t;}
    z->neg=a->neg;z->n=a->n;
    if(a->neg!=b->neg){
        subtract(a,b);z->n=a->n;
        for(int i=0;i<z->n;i++)z->d[i]=a->d[i];
        if(is_zero(z))z->neg=0;
    }else{
        int carry=0;
        for(int i=0;i<a->n;i++){
            int sum=a->d[i]+(i<b->n?b->d[i]:0)+carry;
            z->d[i]=sum%10;carry=sum/10;
        }
        if(carry)z->d[z->n++]=carry;
    }
}
static void decimal_mul(Decimal *z,Decimal *a,Decimal *b){
    z->neg=a->neg^b->neg;z->n=a->n+b->n;z->e=a->e+b->e;
    for(int i=0;i<z->n;i++)z->d[i]=0;
    for(int i=0;i<a->n;i++){
        int carry=0;
        for(int j=0;j<b->n;j++){
            int d=z->d[i+j]+a->d[i]*b->d[j]+carry;
            z->d[i+j]=d%10;carry=d/10;
        }
        z->d[i+b->n]=carry;
    }
    trim(z);
}
static int decimal_div(Decimal *z,Decimal *a,Decimal *b,int prec){
    if(is_zero(b)){fail("Division by zero");return 0;}
    Decimal *r=&dec_r;zero(r);z->e=a->e-b->e;z->neg=a->neg^b->neg;
    for(int i=a->n-1;i>=0||(!is_zero(r)&&z->n<=prec);--i){
        if(!charge(1+9*b->n))break;
        append_digit(r,i>=0?a->d[i]:0);
        if(i<0)--z->e;
        int d=0;while(cmp(r,b)>=0){d++;subtract(r,b);}
        append_digit(z,d);
    }
    return !is_zero(r);
}
static int decimal_sqrt(Decimal *z,Decimal *a,int prec){
    if(a->neg&&!is_zero(a)){fail("Negative decimal square root");return 0;}
    if(a->e%2){extend(a,1);--a->e;}
    z->e=a->e/2;
    Decimal *r=&dec_r,*t=&dec_t;zero(r);
    for(int i=((a->n+1)/2)*2-2;i>=0||(!is_zero(r)&&z->n<=prec);i-=2){
        if(!charge(1+20*z->n))break;
        append_digit(r,i>=0&&i+1<a->n?a->d[i+1]:0);
        append_digit(r,i>=0?a->d[i]:0);
        if(i<0)--z->e;
        int d=9;
        for(;d>0;--d){
            int carry=d*d;t->n=1;t->d[0]=carry%10;carry/=10;
            for(int j=0;j<z->n;j++){
                int val=z->d[j]*2*d+carry;t->d[t->n++]=val%10;carry=val/10;
            }
            while(carry){t->d[t->n++]=carry%10;carry/=10;}
            trim(t);
            if(cmp(t,r)<=0){subtract(r,t);break;}
        }
        append_digit(z,d);
    }
    return !is_zero(r);
}
static void nearest_even(Decimal *v,int prec,int sticky){
    int skip=v->n-prec;if(skip<=0)return;
    for(int j=0;j<skip-1;++j)sticky|=v->d[j];
    int f=v->d[skip-1],carry=(f>5)||(f==5&&(sticky||(v->d[skip]&1)));
    v->n=prec;v->e+=skip;
    for(int j=0;j<prec;++j){
        int d=v->d[j+skip]+carry;
        v->d[j]=d%10;carry=d/10;
    }
    if(carry){v->d[prec-1]=1;v->e++;}
}
static Value decimal_output(Decimal *v){
    char buf[104],*s=buf;
    int high=v->n+v->e-1;
    if(v->neg)*s++='-';
    if(v->e>0||high< -6){
        *s++='0'+v->d[v->n-1];
        if(v->n>1)*s++='.';
        for(int j=v->n-2;j>=0;j--)*s++='0'+v->d[j];
        *s++='E';*s++=high<0?'-':'+';
        if(high<0)high=-high;
        if(high>=100)*s++='0'+high/100;
        if(high>=10)*s++='0'+high/10%10;
        *s++='0'+high%10;
    }else{
        if(high<0){*s++='0';*s++='.';}
        for(int i=-1;i>high;i--)*s++='0';
        for(int i=v->n-1;i>=0;i--){
            *s++='0'+v->d[i];if(i&&i+v->e==0)*s++='.';
        }
    }
    return string(buf,s-buf);
}
static Value decimal_fn(const char *name,Value *args,unsigned count){
    int square=str_eq(name,"decimal_sqrt"),sticky=0;
    unsigned arity=square?1:2;
    if(count<arity||count>arity+1){fail("Decimal argument count");return num(0);}
    int prec=count>arity?whole(args[arity],1,80):34;
    Decimal *a=&dec_a,*b=&dec_b,*z=&dec_z;
    zero(z);decimal_parse(a,args[0]);if(!square)decimal_parse(b,args[1]);
    if(nx.err||!charge(100))return num(0);
    if(square)sticky=decimal_sqrt(z,a,prec);
    else if(str_eq(name,"decimal_div"))sticky=decimal_div(z,a,b,prec);
    else if(str_eq(name,"decimal_mul")){
        if(!charge(a->n*b->n))return num(0);
        decimal_mul(z,a,b);
    }else if(str_eq(name,"decimal_add")||str_eq(name,"decimal_sub")){
        b->neg^=str_eq(name,"decimal_sub");
        decimal_add(z,a,b);
    }else fail("Unknown decimal function");
    nearest_even(z,prec,sticky);
    if(nx.err||!decimal_bounds(z))return num(0);
    return decimal_output(z);
}
