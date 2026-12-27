/* Freestanding, single-instance services for the pinned x86-64 feed decoder.
   Every entry called by the library uses SysV regardless of the board ABI. */
#define MPABI __attribute__((sysv_abi))
static int errno14;
int *MPABI mp14___errno_location(void){return &errno14;}
static const char err_msg[]="mp3 input unavailable";
const char *MPABI mp14_strerror(int e){return err_msg;}
const char *MPABI mp14_strerror_l(int e,void *l){return err_msg;}
void *MPABI mp14_uselocale(void *l){return 0;}
void *mp14_stderr;
uintptr_t mp14_guard;
MPABI __attribute__((noreturn)) void mp14___stack_chk_fail(void){__builtin_trap();}
void *MPABI mp14_memset(void *p,int c,size_t n){
    unsigned char *b=p;while(n--)*b++=(unsigned char)c;return p;
}
void *MPABI mp14_memcpy(void *d,const void *s,size_t n){
    unsigned char *to=d;const unsigned char *from=s;while(n--)*to++=*from++;return d;
}
void *MPABI mp14_memmove(void *d,const void *s,size_t n){
    if((uintptr_t)d<=(uintptr_t)s)return mp14_memcpy(d,s,n);
    unsigned char *to=d;const unsigned char *from=s;
    while(n){--n;to[n]=from[n];}return d;
}
int MPABI mp14_memcmp(const void *x,const void *y,size_t n){
    const unsigned char *a=x,*b=y;
    for(size_t i=0;i<n;i++)if(a[i]!=b[i])return a[i]-b[i];
    return 0;
}
size_t MPABI mp14_strlen(const char*s){size_t n=0;while(s[n])n++;return n;}
int MPABI mp14_strncmp(const char *a,const char *b,size_t n){
    for(size_t i=0;i<n;i++){
        int d=(unsigned char)a[i]-(unsigned char)b[i];if(d||!a[i])return d;
    }
    return 0;
}
static unsigned lower14(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
int MPABI mp14_strncasecmp(const char *a,const char *b,size_t n){
    while(n--){
        int d=(int)lower14((unsigned char)*a)-lower14((unsigned char)*b);
        if(d||!*a)return d;
        a++;b++;
    }
    return 0;
}
int MPABI mp14_strcasecmp(const char *a,const char *b){return mp14_strncasecmp(a,b,(size_t)-1);}
char *MPABI mp14_strncpy(char *d,const char *s,size_t n){
    size_t i=0;while(i<n&&s[i]){d[i]=s[i];i++;}while(i<n)d[i++]=0;return d;
}
/* The media heap is deliberately separate from TLS and the application maps. */
typedef struct {size_t len;unsigned magic,live;} Block14;
static unsigned char arena14[256*1024] __attribute__((aligned(64)));
#define LIMIT14 (arena14+sizeof arena14)
static unsigned heap_bad;
static Block14 *next14(Block14 *b){return (Block14*)((unsigned char*)(b+1)+b->len);}
static int valid14(Block14*b){
    return (uintptr_t)b>=(uintptr_t)arena14&&
        (uintptr_t)b<=(uintptr_t)LIMIT14-sizeof *b&&
        !((uintptr_t)b&15)&&b->magic==0xa014&&b->live<=1&&
        b->len<=(size_t)(LIMIT14-(unsigned char*)(b+1))&&!(b->len&15);
}
void *MPABI mp14_malloc(size_t n){
    if(!n||n>sizeof arena14-sizeof(Block14))return 0;
    n=(n+15)&~(size_t)15;
    for(Block14*b=(Block14*)arena14;(unsigned char*)b<LIMIT14;b=next14(b)){
        if(!valid14(b)){heap_bad=1;return 0;}
        if(b->live)continue;
        Block14*c=next14(b);
        while((unsigned char*)c<LIMIT14){
            if(!valid14(c)){heap_bad=1;return 0;}
            if(c->live)break;
            b->len+=sizeof *c+c->len;c=next14(b);
        }
        if(b->len<n)continue;
        if(b->len>=n+sizeof *b+16){
            size_t old=b->len;b->len=n;
            *next14(b)=(Block14){old-n-sizeof *b,0xa014,0};
        }
        b->live=1;return b+1;
    }
    return 0;
}
void MPABI mp14_free(void*p){
    if(!p)return;
    Block14*b=(Block14*)p-1;
    if(!valid14(b)||!b->live){heap_bad=1;return;}
    b->live=0;
}
void *MPABI mp14_realloc(void*p,size_t n){
    if(!p)return mp14_malloc(n);
    if(!n){mp14_free(p);return 0;}
    Block14*b=(Block14*)p-1;
    if(!valid14(b)||!b->live){heap_bad=1;return 0;}
    if(b->len>=n)return p;
    void*q=mp14_malloc(n);
    if(q){mp14_memcpy(q,p,b->len);mp14_free(p);}
    return q;
}
/* The selected decoder uses pregenerated tables. Preserve the math interfaces
   for library scaling and normalization paths without a dynamic libm. */
double MPABI mp14_exp2(double x){
    double y;
    __asm__ volatile("fldl %1; fld %%st(0); frndint; fxch; fsub %%st(1),%%st(0); f2xm1; fld1; faddp; fscale; fstp %%st(1); fstpl %0"
                    :"=m"(y):"m"(x):"st","st(1)","st(2)");
    return y;
}
double MPABI mp14_exp(double x){return mp14_exp2(x*1.4426950408889634);}
double MPABI mp14_log(double x){
    double y;__asm__ volatile("fldln2; fldl %1; fyl2x; fstpl %0":"=m"(y):"m"(x):"st","st(1)");return y;
}
/* No filesystem, signal handling, diagnostic output or text metadata reader
   is exposed to the guest from the upstream utility functions. */
double MPABI mp14_strtod(const char*s,char**end){if(end)*end=(char*)s;return 0;}
#define DISABLED(f,r) long MPABI mp14_##f(void){return r;}
DISABLED(__fprintf_chk,-1) DISABLED(__isoc99_sscanf,-1)
DISABLED(close,-1) DISABLED(closedir,-1) DISABLED(fclose,-1) DISABLED(fdopen,0)
DISABLED(fopen,0) DISABLED(fwrite,0) DISABLED(getenv,0) DISABLED(lseek,-1)
DISABLED(open,-1) DISABLED(opendir,0) DISABLED(read,-1) DISABLED(readdir,0)
DISABLED(sigaction,-1) DISABLED(sigemptyset,-1) DISABLED(stat,-1) DISABLED(write,-1)
