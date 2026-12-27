/* Single-threaded freestanding C services for a pinned Mbed TLS 3.6.6 build.
   Socket and filesystem adapters in the upstream distribution are unused.
   This module always uses the System V ABI internally. */
#include <stdint.h>
#include <stddef.h>
#include "tls13.h"
extern uint64_t BOARD_ABI mc8_utc_ms(void);
extern int BOARD_ABI secure_bytes13(unsigned char *,unsigned);
extern int BOARD_ABI net13_send(const unsigned char *,unsigned);
extern int BOARD_ABI net13_recv(unsigned char *,unsigned);
uintptr_t mt_guard;
__attribute__((noreturn)) void mt___stack_chk_fail(void){__builtin_trap();}
void *mt_memset(void *p,int v,size_t n){unsigned char *s=p;while(n--)*s++=v;return p;}
void *mt_memcpy(void *p,const void *v,size_t n){unsigned char *s=p;const unsigned char *q=v;while(n--)*s++=*q++;return p;}
void *mt_memmove(void *p,const void *v,size_t n){
    if((uintptr_t)p<=(uintptr_t)v)return mt_memcpy(p,v,n);
    unsigned char *s=p;const unsigned char *q=v;while(n){n--;s[n]=q[n];}return p;
}
int mt_memcmp(const void *p,const void *v,size_t n){
    const unsigned char *s=p,*q=v;
    for(size_t i=0;i<n;i++)if(s[i]!=q[i])return (int)s[i]-q[i];return 0;
}
size_t mt_strlen(const char *s){size_t n=0;while(s[n])n++;return n;}
int mt_strncmp(const char *p,const char *q,size_t n){
    while(n--){int c=(unsigned char)*p-(unsigned char)*q;if(c||!*p)return c;p++;q++;}return 0;
}
int mt_strcmp(const char *p,const char *q){return mt_strncmp(p,q,(size_t)-1);}
char *mt_strchr(const char *s,int c){do{if((unsigned char)*s==(unsigned char)c)return (char*)s;}while(*s++);return 0;}
char *mt_strstr(const char *s,const char *x){size_t k=mt_strlen(x);if(!k)return (char*)s;for(;*s;s++)if(!mt_strncmp(s,x,k))return (char*)s;return 0;}
char *mt_strncpy(char *out,const char *p,size_t n){size_t i=0;while(i<n&&p[i]){out[i]=p[i];i++;}while(i<n)out[i++]=0;return out;}
void *mt___memcpy_chk(void *p,const void *v,size_t n,size_t cap){if(n>cap)mt___stack_chk_fail();return mt_memcpy(p,v,n);}
void *mt___memset_chk(void *p,int v,size_t n,size_t cap){if(n>cap)mt___stack_chk_fail();return mt_memset(p,v,n);}
void mt___explicit_bzero_chk(void *p,size_t n,size_t cap){
    if(n>cap)mt___stack_chk_fail();
    volatile unsigned char *b=p;while(n--)*b++=0;
}
typedef struct block {size_t size;int used;unsigned mark;} Block;
static unsigned char pool[1536*1024] __attribute__((aligned(16)));
static Block *after(Block *b){return (Block *)((unsigned char*)(b+1)+b->size);}
void *mt_calloc(size_t n,size_t sz){
    if(!n||!sz||n>sizeof pool/sz)return 0;
    size_t want=(n*sz+15)&~(size_t)15;
    Block *b=(Block*)pool;
    if(!b->mark)*b=(Block){sizeof pool-sizeof *b,0,13};
    for(; (unsigned char*)b<pool+sizeof pool;b=after(b)){
        if(b->mark!=13)mt___stack_chk_fail();
        if(b->used)continue;
        Block *next=after(b);
        while((unsigned char*)next<pool+sizeof pool&&!next->used){
            b->size+=sizeof *b+next->size;next=after(b);
        }
        if(b->size<want)continue;
        if(b->size>=want+sizeof *b+16){
            size_t old=b->size;b->size=want;*after(b)=(Block){old-want-sizeof *b,0,13};
        }
        b->used=1;return mt_memset(b+1,0,b->size);
    }
    return 0;
}
void mt_free(void *p){
    if(!p)return;
    Block *b=(Block*)p-1;
    if((uintptr_t)b<(uintptr_t)pool||(uintptr_t)b>=(uintptr_t)(pool+sizeof pool)||b->mark!=13||b->used!=1)mt___stack_chk_fail();
    mt___explicit_bzero_chk(p,b->size,pool+sizeof pool-(unsigned char*)p);b->used=0;
}
static int mt_err;
int *mt___errno_location(void){return &mt_err;}
long mt_syscall(long which,void *out,unsigned long bytes,unsigned flags){
    if(which!=318||bytes>65536||!secure_bytes13(out,(unsigned)bytes)){mt_err=5;return -1;}return bytes;
}
static int entropy(void *ctx,unsigned char *to,size_t n){
    if(n>65536||!secure_bytes13(to,(unsigned)n))return -1;return 0;
}
long mt_time(long *p){long seconds=mc8_utc_ms()/1000;if(p)*p=seconds;return seconds;}
int mt_gettimeofday(long *v,void *z){uint64_t ms=mc8_utc_ms();v[0]=ms/1000;v[1]=ms%1000*1000;return 0;}
int mt_clock_gettime(int c,long *v){int r=mt_gettimeofday(v,0);v[1]*=1000;return r;}
static int leap(int y){return y%4==0&&(y%100!=0||y%400==0);}
int *mt_gmtime_r(const long *epoch,int *t){
    if(*epoch<0||*epoch>4102444799LL)return 0;
    unsigned long sec=*epoch;unsigned days=sec/86400;int y=1970,m=0;
    const unsigned char mo[]={31,28,31,30,31,30,31,31,30,31,30,31};
    t[0]=sec%60;t[1]=sec/60%60;t[2]=sec/3600%24;t[6]=(days+4)%7;
    while(days>=365+leap(y)){days-=365+leap(y);y++;}
    t[7]=days;
    while(m<11&&days>=mo[m]+(m==1&&leap(y))){days-=mo[m]+(m==1&&leap(y));m++;}
    t[3]=days+1;t[4]=m;t[5]=y-1900;t[8]=0;return t;
}
int mt_inet_pton(int family,const char *s,unsigned char *dst){
    if(family!=2)return 0;
    unsigned char addr[4];
    for(unsigned i=0;i<4;i++){
        unsigned v=0,n=0;
        while(*s>='0'&&*s<='9'){if(++n>3||(!v&&n>1))return 0;v=v*10+*s++-'0';}
        if(!n||v>255||*s!=(i<3?'.':0))return 0;
        addr[i]=v;if(i<3)s++;
    }
    mt_memcpy(dst,addr,4);return 1;
}
int mt_getpid(void){return 1;}
int mt_rand(void){unsigned n;if(!secure_bytes13((unsigned char*)&n,4))mt___stack_chk_fail();return n&0x7fffffff;}
/* The TLS state machine runs on the only guest thread. */
#define STUB(fn,res) long mt_##fn(void){return res;}
STUB(pthread_mutex_init,0) STUB(pthread_mutex_destroy,0) STUB(pthread_mutex_lock,0) STUB(pthread_mutex_unlock,0)
STUB(fgets,0) STUB(fopen,0) STUB(fclose,-1) STUB(fread,0) STUB(fwrite,0) STUB(fseek,-1) STUB(ftell,-1) STUB(ferror,1)
STUB(closedir,-1) STUB(opendir,0) STUB(readdir,0) STUB(remove,-1) STUB(rename,-1) STUB(stat,-1)
STUB(accept,-1) STUB(bind,-1) STUB(connect,-1) STUB(close,-1) STUB(fcntl,-1) STUB(freeaddrinfo,0)
STUB(getaddrinfo,-1) STUB(getsockname,-1) STUB(getsockopt,-1) STUB(listen,-1) STUB(read,-1)
STUB(recvfrom,-1) STUB(select,-1) STUB(setbuf,0) STUB(setsockopt,-1) STUB(shutdown,-1) STUB(socket,-1) STUB(write,-1)
STUB(__sysv_signal,-1) STUB(__fdelt_chk,0) STUB(__printf_chk,-1)
int mt_snprintf(char *s,size_t n,...){if(n)*s=0;return -1;}
int mt___snprintf_chk(char *s,size_t n,...){if(n)*s=0;return -1;}
int mt___vsnprintf_chk(char *s,size_t n,...){if(n)*s=0;return -1;}

/* Pinned library C entry points. Objects are opaque, overallocated and aligned.
   No external process or key store. The same library and roots serve both OSes. */
extern int psa_crypto_init(void);
extern void mbedtls_ssl_init(void*),mbedtls_ssl_free(void*),mbedtls_ssl_config_init(void*),mbedtls_ssl_config_free(void*);
extern int mbedtls_ssl_config_defaults(void*,int,int,int);
extern void mbedtls_ssl_conf_ca_chain(void*,void*,void*),mbedtls_ssl_conf_authmode(void*,int);
extern void mbedtls_ssl_conf_rng(void*,int (*)(void*,unsigned char*,size_t),void*);
extern int mbedtls_ssl_setup(void*,const void*),mbedtls_ssl_set_hostname(void*,const char*);
extern void mbedtls_ssl_set_bio(void*,void*,int(*)(void*,const unsigned char*,size_t),int(*)(void*,unsigned char*,size_t),void*);
extern int mbedtls_ssl_handshake(void*);
extern uint32_t mbedtls_ssl_get_verify_result(const void*);
extern const char *mbedtls_ssl_get_version(const void*);
extern int mbedtls_ssl_read(void*,unsigned char*,size_t),mbedtls_ssl_write(void*,const unsigned char*,size_t);
extern void mbedtls_x509_crt_init(void*),mbedtls_x509_crt_free(void*);
extern int mbedtls_x509_crt_parse_der_nocopy(void*,const unsigned char*,size_t);
extern const unsigned char mt_roots[],mt_end[];
static unsigned char ssl[32768] __attribute__((aligned(64))), config[16384] __attribute__((aligned(64))), chain[8192] __attribute__((aligned(64)));
enum { WANT_R=-0x6900,WANT_W=-0x6880,NOTIFY=-0x7880 };
static int opened,ready,verified,err;
static const char *message="TLS inactive";
static int failure(const char *s,int e){message=s;err=e;return -1;}
static int sendfn(void *arg,const unsigned char *p,size_t n){int k=net13_send(p,n);return k<0?-0x004e:k?k:WANT_W;}
static int recvfn(void *arg,unsigned char *p,size_t n){int k=net13_recv(p,n);return k<0?0:k?k:WANT_R;}
static int prepare(void){
    if(ready)return 1;
    if(!mt_guard&&(!secure_bytes13((unsigned char*)&mt_guard,8)||!mt_guard))return failure("Hardware entropy unavailable",-1);
    int r=psa_crypto_init();if(r)return failure("TLS initialization failed",r);
    mbedtls_x509_crt_init(chain);
    const unsigned char *p=mt_roots;unsigned imported=0;
    while(p<mt_end){
        if(mt_end-p<4)break;
        uint32_t len;mt_memcpy(&len,p,4);p+=4;
        if(!len||len>(unsigned long)(mt_end-p))break;
        if(!mbedtls_x509_crt_parse_der_nocopy(chain,p,len))imported++;
        p+=len;
    }
    if(!imported||p!=mt_end){mbedtls_x509_crt_free(chain);return failure("No trusted certificates",-1);}
    ready=1;return 1;
}
void BOARD_ABI tls13_end(void){
    if(opened){mbedtls_ssl_free(ssl);mbedtls_ssl_config_free(config);}
    opened=verified=0;
}
extern void mbedtls_ssl_conf_max_version(void*,int,int);
static int begin(const char *host,int only12){
    tls13_end();err=0;message="TLS negotiating";
    if(!host||!*host||mt_strlen(host)>253)return failure("TLS hostname required",-1);
    if(mc8_utc_ms()<1704067200000ULL)return failure("Set the clock before using TLS",-1);
    if(prepare()<0)return -1;
    mbedtls_ssl_init(ssl);mbedtls_ssl_config_init(config);opened=1;
    int r=mbedtls_ssl_config_defaults(config,0,0,0);
    if(r)return failure("TLS configuration error",r);
    if(only12)mbedtls_ssl_conf_max_version(config,3,3);
    mbedtls_ssl_conf_ca_chain(config,chain,0);
    mbedtls_ssl_conf_authmode(config,2);
    mbedtls_ssl_conf_rng(config,entropy,0);
    r=mbedtls_ssl_setup(ssl,config);if(r)return failure("TLS setup failed",r);
    r=mbedtls_ssl_set_hostname(ssl,host);if(r)return failure("TLS hostname error",r);
    mbedtls_ssl_set_bio(ssl,0,sendfn,recvfn,0);
    return 1;
}
int BOARD_ABI tls13_handshake(void){
    if(!opened)return -1;
    if(verified)return 1;
    int r=mbedtls_ssl_handshake(ssl);
    if(r==WANT_R||r==WANT_W)return 0;
    unsigned flags=mbedtls_ssl_get_verify_result(ssl);
    if(r||flags){
        if(flags&&flags!=0xffffffffu)return failure(flags&4?"Certificate name mismatch":flags&1?"Certificate expired":flags&512?"Certificate not yet valid":"Untrusted certificate",r?r:-1);
        return failure("TLS handshake rejected",r?r:-1);
    }
    const char *v=mbedtls_ssl_get_version(ssl);
    if(mt_strcmp(v,"TLSv1.2")&&mt_strcmp(v,"TLSv1.3"))return failure("TLS version rejected",-1);
    message=v;verified=1;return 1;
}
int BOARD_ABI tls13_send(const unsigned char *p,unsigned n){
    if(!verified)return -1;
    int r=mbedtls_ssl_write(ssl,p,n);
    return r==WANT_R||r==WANT_W?0:r>0?r:failure("TLS write error",r);
}
int BOARD_ABI tls13_recv(unsigned char *p,unsigned n){
    if(!verified)return -1;
    int r=mbedtls_ssl_read(ssl,p,n);
    if(r==WANT_R||r==WANT_W)return 0;
    if(r==NOTIFY)return -2;
    return r>0?r:failure(r?"TLS read error":"TLS closed without notification",r);
}
const char * BOARD_ABI tls13_status(void){return message;}
int BOARD_ABI tls13_error(void){return err;}
int BOARD_ABI tls13_begin(const char *host){return begin(host,0);}
int BOARD_ABI tls13_begin12(const char *host){return begin(host,1);}
/* One retry for mixed-version signature selection if already on 1.2. */
int BOARD_ABI tls13_retry12(void){
    return opened && !verified && err==-0x6600 &&
        !mt_strcmp(mbedtls_ssl_get_version(ssl),"TLSv1.2") &&
        mbedtls_ssl_get_verify_result(ssl)==0;
}
