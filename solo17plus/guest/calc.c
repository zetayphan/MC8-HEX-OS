/* Native version of VXi8 procedure() and calculate() in reference/ai/engine.js.
   No code evaluation, heap or C library. The parser, lists and decimal
   sequences are bounded independently of the kernel's command line. */
#include "calc.h"
#include <stdint.h>

typedef struct { const char *s, *err; } Input;
static int ws(char c) { return c==' ' || c=='\t' || c=='\r' || c=='\n'; }
static int digit(char c) { return c>='0' && c<='9'; }
static void skip(Input *p) { while (ws(*p->s)) p->s++; }
static double mag(double x) { return x<0 ? -x : x; }
static int eat(Input *p, const char *word) {
    const char *s=p->s;
    while (*word) {
        char c=*s++;
        if (c>='A' && c<='Z') c+='a'-'A';
        if (c!=*word++) return 0;
    }
    if (*s && !ws(*s)) return 0;
    p->s=s;
    skip(p);
    return 1;
}
static int copy(char *out, unsigned cap, const char *s) {
    unsigned i=0;
    while (i+1<cap && s[i]) { out[i]=s[i]; i++; }
    out[i]=0;
    return !s[i];
}
static int error(char *out, unsigned cap, const char *s) {
    copy(out,cap,s);
    return 0;
}
static double number(Input *p) {
    double x=0, denom=1;
    int decimal=0, seen=0;
    while (digit(*p->s) || (!decimal && *p->s=='.')) {
        char c=*p->s++;
        if (c=='.') { decimal=1; continue; }
        seen=1;
        x=x*10+(c-'0');
        if (decimal) denom*=10;
    }
    if (!seen) p->err="Expected a number";
    return x/denom;
}
static double expr(Input *p, unsigned depth);
static double atom(Input *p, unsigned depth) {
    skip(p);
    int sign=1;
    while (*p->s=='+' || *p->s=='-') {
        if (*p->s++=='-') sign=-sign;
        skip(p);
    }
    if (*p->s!='(') return sign*number(p);
    if (depth>=24) { p->err="Nesting limit 24"; return 0; }
    p->s++;
    double x=expr(p,depth+1);
    if (!p->err) {
        if (*p->s!=')') p->err="Expected )";
        else p->s++;
    }
    return sign*x;
}
static double floor_value(double x) {
    /* Larger finite binary64 numbers already have no fractional part.
       The comparison also guards the cast on a non-finite intermediate. */
    if (!(mag(x)<4503599627370496.0)) return x;
    int64_t i=(int64_t)x;
    return (double)i - (x<(double)i);
}
static double term(Input *p, unsigned depth) {
    double x=atom(p,depth);
    while (!p->err) {
        skip(p);
        char op=*p->s;
        if (op!='*' && op!='/' && op!='%') break;
        p->s++;
        if (op=='/' && *p->s=='/') { op='f'; p->s++; }
        double y=atom(p,depth);
        if (p->err) break;
        if (op=='*') x*=y;
        else if (y==0) p->err="Division by zero";
        else if (op=='/') x/=y;
        else {
            double f=floor_value(x/y);
            x=op=='f' ? f : x-f*y;
        }
    }
    return x;
}
static double expr(Input *p, unsigned depth) {
    double x=term(p,depth);
    while (!p->err && (*p->s=='+' || *p->s=='-')) {
        char op=*p->s++;
        double y=term(p,depth);
        x=op=='+' ? x+y : x-y;
    }
    return x;
}
/* Reverse digits are stored directly in the caller's temporary buffer. */
static unsigned base_digits(char *s, uint64_t n, unsigned base) {
    unsigned len=0;
    do {
        s[len++]="0123456789abcdef"[n%base];
        n/=base;
    } while (n);
    for (unsigned i=0;i<len/2;i++) {
        char c=s[i]; s[i]=s[len-1-i]; s[len-1-i]=c;
    }
    s[len]=0;
    return len;
}
/* Keep exact safe integers, otherwise round to 14 significant decimal
   digits. Use exponent notation for tiny and large magnitudes. */
static int format(double x, char *out, unsigned cap) {
    if (!(mag(x)<=1e100)) return error(out,cap,"Result out of range");
    char buf[64], digits[20], *s=buf;
    if (x<0) { *s++='-'; x=-x; }
    if (x<=9007199254740991. && x==(double)(uint64_t)x) {
        base_digits(s,(uint64_t)x,10);
        return copy(out,cap,buf);
    }
    int exp=13;
    while (x>=1e14) { x/=10; exp++; }
    while (x<1e13) { x*=10; exp--; }
    uint64_t v=(uint64_t)(x+0.5);
    if (v==100000000000000ULL) { v/=10; exp++; }
    int count=base_digits(digits,v,10);
    while (count>1 && digits[count-1]=='0') count--;
    int sci=exp< -6 || exp>=16, point=sci ? 1 : exp+1;
    if (point<=0) {
        *s++='0'; *s++='.';
        for (int i=point;i<0;i++) *s++='0';
    }
    for (int i=0;i<count || i<point;i++) {
        if (i==point && point>0) *s++='.';
        *s++=i<count ? digits[i] : '0';
    }
    *s=0;
    if (sci) {
        *s++='e';
        if (exp<0) { *s++='-'; exp=-exp; }
        base_digits(s,(unsigned)exp,10);
    }
    return copy(out,cap,buf);
}
/* Binary powering for integers. For non-integral exponents compute
   ln(x) with an atanh series after reducing to [1,2), then exponentiate
   the residual in [0, ln 2). All loops have bounded arguments. */
static double power(double x, double y) {
    if (y==floor_value(y)) {
        uint64_t n=(uint64_t)mag(y);
        double r=1;
        if (y<0) x=1/x;
        for (;n;n>>=1) {
            if (n&1) r*=x;
            if (n>1) x*=x;
        }
        return r;
    }
    if (x==0) return 0;
    const double ln2=.69314718055994530942;
    int e=0;
    while (x>=2) { x*=.5; e++; }
    while (x<1) { x*=2; e--; }
    double z=(x-1)/(x+1), u=z, sum=0;
    for (unsigned j=1;j<=39;j+=2) { sum+=u/j; u*=z*z; }
    double t=y*(2*sum+e*ln2);
    if (t>232) return 1e101;
    if (t< -746) return 0;
    e=(int)floor_value(t/ln2);
    t-=e*ln2;
    double v=1;
    for (int i=19;i>0;i--) v=1+v*t/i;
    while (e>0) { v*=2; e--; }
    while (e<0) { v*=.5; e++; }
    return v;
}
/* Least significant decimal digit first. 1000! has 2568 digits,
   F(1001) has 209. The prior argument checks enforce those bounds. */
static int sequence(unsigned n, int fib, char *out, unsigned cap) {
    unsigned char a[2570]={1}, b[2570]={0};
    unsigned len=1;
    for (unsigned i=1;i<=n;i++) {
        unsigned carry=0;
        for (unsigned j=0;j<len;j++) {
            unsigned v=carry+(fib ? a[j]+b[j] : a[j]*i);
            if (fib) b[j]=a[j];
            a[j]=v%10; carry=v/10;
        }
        while (carry) { a[len++]=carry%10; carry/=10; }
    }
    unsigned char *p=fib ? b : a;
    while (len>1 && !p[len-1]) len--;
    if (cap<=len) return error(out,cap,"Output too long");
    for (unsigned i=0;i<len;i++) out[i]='0'+p[len-1-i];
    out[len]=0;
    return 1;
}
/* LCM can exceed 64 bits, even for two inputs below 10^12. */
static int multiple(uint64_t a, uint64_t b, char *out, unsigned cap) {
    char product[26], *s=product+25;
    *s=0;
    uint64_t carry=0;
    if (!b) a=0;
    do {
        carry+=(a%10)*b;
        *--s='0'+carry%10;
        carry/=10;
        a/=10;
    } while (a || carry);
    return copy(out,cap,s);
}
static unsigned list(Input *p, double *values) {
    unsigned n=0;
    do {
        int sign=1;
        if (*p->s=='-' || *p->s=='+') sign=*p->s++=='-' ? -1 : 1;
        double v=sign*number(p);
        if (p->err) break;
        if (!(mag(v)<=1e12)) { p->err="Argument limit 1e12"; break; }
        if (n>=64) { p->err="At most 64 values"; break; }
        values[n++]=v;
        if (!ws(*p->s) && *p->s!=',') break;
        skip(p);
        if (*p->s==',') { p->s++; skip(p); }
        else if (!*p->s || *p->s==';') break;
    } while (1);
    return n;
}

enum operation { SUM, MEAN, MEDIAN, VARIANCE, GCD, LCM, FACT, FIB, PRIME,
                 SQRT, POW, HEX, BIN, DOT, ARITH };
static const char *const names[ARITH]={
    "sum","mean","median","variance","gcd","lcm","factorial","fib","prime",
    "sqrt","pow","hex","bin","dot"
};
int calc_eval(const char *expression, char *out, unsigned cap) {
    if (!out || !cap) return 0;
    *out=0;
    if (!expression) return error(out,cap,"Expected input");
    for (unsigned i=0;expression[i];i++)
        if (i>=127) return error(out,cap,"Input limit 127 bytes");
    Input p={expression,0};
    skip(&p);
    eat(&p,"/proc");
    if (eat(&p,"help"))
        return copy(out,cap,"Arithmetic + - * / // % ( )\nsum mean median variance gcd lcm factorial fib\nprime sqrt pow hex bin dot 1 2 ; 3 4");
    int op=0;
    while (op<ARITH && !eat(&p,names[op])) op++;
    double a[64], b[64], r=0;
    if (op==ARITH) {
        eat(&p,"calculate");
        r=expr(&p,0);
        if (!p.err && *p.s) p.err="Unexpected input";
        return p.err ? error(out,cap,p.err) : format(r,out,cap);
    }
    unsigned n=list(&p,a);
    if (p.err) return error(out,cap,p.err);
    if (op==DOT) {
        if (*p.s!=';') return error(out,cap,"Use dot 1 2 ; 3 4");
        p.s++; skip(&p);
        unsigned m=list(&p,b);
        if (p.err) return error(out,cap,p.err);
        if (m!=n) return error(out,cap,"Vector lengths differ");
        for (unsigned i=0;i<n;i++) r+=a[i]*b[i];
    }
    if (*p.s) return error(out,cap,"Unexpected input");
    if (op==DOT) return format(r,out,cap);
    if (op<=VARIANCE) {
        for (unsigned i=0;i<n;i++) r+=a[i];
        if (op==MEAN) r/=n;
        if (op==VARIANCE) {
            double mean=r/n; r=0;
            for (unsigned i=0;i<n;i++) r+=(a[i]-mean)*(a[i]-mean);
            r/=n;
        }
        if (op==MEDIAN) {
            for (unsigned i=1;i<n;i++) {
                double temp=a[i]; unsigned j=i;
                while (j && temp<a[j-1]) { a[j]=a[j-1]; j--; }
                a[j]=temp;
            }
            r=(a[(n-1)/2]+a[n/2])/2;
        }
        return format(r,out,cap);
    }
    if (n!=((op==GCD || op==LCM || op==POW) ? 2u : 1u))
        return error(out,cap,"Incorrect argument count");
    if (op==SQRT) {
        if (a[0]<0) return error(out,cap,"Negative square root");
        if (a[0]==0) return copy(out,cap,"0");
        /* Newton iteration starting above sqrt(x), 127-byte input bound. */
        r=a[0]>1 ? a[0] : 1;
        for (unsigned i=0;i<240;i++) {
            double next=.5*(r+a[0]/r);
            if (r==next) break;
            r=next;
        }
        return format(r,out,cap);
    }
    if (op==POW) {
        if ((!a[0] && a[1]<0) || (a[0]<0 && a[1]!=floor_value(a[1])))
            return error(out,cap,"Invalid power");
        return format(power(a[0],a[1]),out,cap);
    }
    for (unsigned i=0;i<n;i++) if (a[i]!=floor_value(a[i]))
        return error(out,cap,"Expected integers");
    uint64_t x=(uint64_t)mag(a[0]);
    if (op==HEX || op==BIN) {
        char buf[48];
        int neg=a[0]<0;
        if (neg) buf[0]='-';
        base_digits(buf+neg,x,op==HEX ? 16 : 2);
        return copy(out,cap,buf);
    }
    if (op==GCD || op==LCM) {
        uint64_t y=(uint64_t)mag(a[1]), m=x, k=y;
        while (k) {
            uint64_t rest;
#if defined(__i386__) && !__STDC_HOSTED__
            /* X3 exports a combined unsigned quotient/remainder helper. */
            extern uint64_t __udivmoddi4(uint64_t, uint64_t, uint64_t *);
            __udivmoddi4(m,k,&rest);
#else
            rest=m%k;
#endif
            m=k;
            k=rest;
        }
        char buf[20];
        if (op==LCM && m) return multiple(x/m,y,out,cap);
        base_digits(buf,m,10);
        return copy(out,cap,buf);
    }
    if (a[0]<0) return error(out,cap,"Expected nonnegative integer");
    if (op==PRIME) {
        if (x>1000000000) return error(out,cap,"Prime test limit 1 billion");
        unsigned v=(unsigned)x;
        int prime=v>=2;
        for (unsigned i=2;i*i<=v && prime;i++) if (!(v%i)) prime=0;
        return copy(out,cap,prime ? "true" : "false");
    }
    if (x>1000) return error(out,cap,"Limit 1000");
    return sequence((unsigned)x,op==FIB,out,cap);
}

int calc_test(void) {
    static const char *const examples[][2]={
        {"7*(3+2)","35"},{"-7 // 3","-3"},{"-7 % 3","2"},
        {"dot 1 2 ; 3 4","11"},{"variance 1 3","1"},{"sqrt 81","9"},
        {"lcm 15 9","45"},{"fib 100","354224848179261915075"},
        {"factorial 25","15511210043330985984000000"},{"hex 255","ff"}
    };
    char result[40];
    for (unsigned i=0;i<sizeof examples/sizeof examples[0];i++) {
        if (!calc_eval(examples[i][0],result,sizeof result)) return 0;
        const char *s=examples[i][1];
        unsigned j=0;
        while (s[j] && s[j]==result[j]) j++;
        if (s[j]!=result[j]) return 0;
    }
    return !calc_eval("2/0",result,sizeof result);
}

/* Public numeric primitives for the HEX expression editor. */
int calc_result(double value,char *out,unsigned cap){return format(value,out,cap);}
double calc_floor(double value){return floor_value(value);}
double calc_power(double x,double y){
    if(!(mag(x)<=1e100&&mag(y)<=100)||(!x&&y<0)||(x<0&&floor_value(y)!=y))return 1e101;
    return power(x,y);
}
