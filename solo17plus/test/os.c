/* Linux host adapter for deterministic MC-8 Solo tests only.
 * Compile as a normal SysV translation unit. The VM's test bridge calls these
 * via sysv_abi declarations. Link with -lcrypto. No emulator or GUI required. */
#define _GNU_SOURCE
#include "../common.h"
#include <stdlib.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <iconv.h>
#include <fcntl.h>
#include <limits.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/file.h>
#include <sys/mman.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <time.h>

static U last;
static void require(int b, const char *msg) {
    if(!b){fprintf(stderr,"MC8 shim: %s\n",msg);exit(122);}
}
static int syserr(void) {
    switch(errno) {
    case EEXIST:last=183;break;
    case ENOENT:last=2;break;
    case ENOTDIR:last=3;break;
    case EWOULDBLOCK:last=32;break;
    default:last=5;break;
    }
    return 0;
}
static unsigned wsize(const W *w){unsigned n=0;while(w[n])n++;return n;}
/* wchar_t is two bytes here so glibc wide routines cannot be used. */
static char *utf8(const W *w) {
    static char ring[16][65536];static unsigned slot;
    if(!w)return "";
    char *p=ring[slot++%16], *out=p, *in=(char*)w;
    size_t il=wsize(w)*2, ol=sizeof ring[0]-1;
    iconv_t cd=iconv_open("UTF-8","UTF-16LE");
    require(cd!=(iconv_t)-1&&iconv(cd,&in,&il,&out,&ol)!=(size_t)-1,"UTF-16 input");
    iconv_close(cd);*out=0;return p;
}
static char *path(const W *w){
    char *p=utf8(w);
    for(char *q=p;*q;q++)if(*q=='\\')*q='/';
    return p;
}
static unsigned towin(const char *s,W *w,unsigned cap) {
    if(!cap)return 0;
    size_t il=strlen(s),ol=(cap-1)*2;
    char *in=(char*)s,*out=(char*)w;
    iconv_t cd=iconv_open("UTF-16LE","UTF-8");
    require(cd!=(iconv_t)-1,"UTF-8 converter");
    size_t r=iconv(cd,&in,&il,&out,&ol);iconv_close(cd);
    if(r==(size_t)-1){last=122;w[0]=0;return cap;}
    unsigned n=cap-1-ol/2;w[n]=0;
    for(unsigned i=0;i<n;i++)if(w[i]=='/')w[i]='\\';
    return n;
}
#define BADHANDLE ((H)(intptr_t)-1)
enum kind { FILE_OBJECT, HASH_OBJECT, EVENT_OBJECT };
struct handle {enum kind kind; int fd; const EVP_MD *md; int signaled,manual;};
static struct handle *new_handle(enum kind kind,int fd) {
    struct handle *x=calloc(1,sizeof *x);require(x!=0,"out of memory");x->kind=kind;x->fd=fd;return x;
}
static int descriptor(H h){return (!h||h==BADHANDLE)?-1:((struct handle*)h)->fd;}
U GetLastError(void){return last;}
U GetCurrentProcessId(void){return getpid();}
static Q ticks=1000;
Q GetTickCount64(void){return ticks;}
void audio14_test_advance(U);
void Sleep(U millis){
    audio14_test_advance(millis);
    /* Leave scheduling time for the separate loopback fixture process. */
    if(millis==10&&getenv("MC8_TEST_NET_DELAY"))usleep(1000);
    ticks+=millis;
}
void GetLocalTime(W *fields){
    W now[8]={2026,12,5,25,16,35,10,0};
    if(getenv("MC8_TEST_CLOCK")){
        time_t t=time(NULL);
        struct tm u;
        require(gmtime_r(&t,&u)!=NULL,"read UTC clock");
        now[0]=1900+u.tm_year;now[1]=1+u.tm_mon;now[2]=u.tm_wday;now[3]=u.tm_mday;
        now[4]=u.tm_hour;now[5]=u.tm_min;now[6]=u.tm_sec;
    }
    memcpy(fields,now,sizeof now);
}
void GetSystemTime(W *fields){GetLocalTime(fields);}
H CreateEventW(SEC *attrs,int manual,int initial,const W *name){
    struct handle *e=new_handle(EVENT_OBJECT,-1);
    e->manual=manual;e->signaled=initial;last=0;
    return e;
}
int SetEvent(H event){
    struct handle *e=event;
    if(!e||event==BADHANDLE||e->kind!=EVENT_OBJECT){last=6;return 0;}
    e->signaled=1;return 1;
}
U WaitForSingleObject(H event,U millis){
    struct handle *e=event;
    if(!e||event==BADHANDLE||e->kind!=EVENT_OBJECT){last=6;return ~0u;}
    if(e->signaled){if(!e->manual)e->signaled=0;return 0;}
    Sleep(millis);
    return 258; /* WAIT_TIMEOUT */
}
H GetModuleHandleW(const W *name){return (H)(uintptr_t)1;}
U GetModuleFileNameW(H h,W *dest,U n){
    char module[PATH_MAX+1];
    ssize_t len=readlink("/proc/self/exe",module,PATH_MAX);
    if(len<0)return syserr();
    module[len]=0;
    return towin(module,dest,n);
}
int SHGetFolderPathW(H window,int id,H token,U flags,W *dest){
    const char *appdata=getenv("LOCALAPPDATA");
    require(appdata && appdata[0]=='/',"set LOCALAPPDATA to a disposable absolute path");
    if(mkdir(appdata,0700)<0&&errno!=EEXIST){syserr();return -1;}
    return towin(appdata,dest,260)<260?0:-1;
}
void ExitProcess(U code){exit((int)code);}
int MessageBoxW(H h,const W *body,const W *title,U flags){
    fprintf(stderr,"MessageBox %s: %s\n",utf8(title),utf8(body));
    if((flags&15)==3){ /* Import dialog, one reply per existing source. */
        static const char *answers;
        if(!answers)answers=getenv("MC8_TEST_IMPORT");
        if(answers&&*answers){
            switch(*answers++){
            case 'C':return 2;
            case 'N':return 7;
            case 'Y':return 6;
            default:require(0,"expected Y, N or C in MC8_TEST_IMPORT");
            }
        }
        return 6;
    }
    if((flags&15)==4)return 6; /* IDYES */
    return 1; /* IDOK */
}
U GetFileAttributesW(const W *p){
    struct stat st;
    if(lstat(path(p),&st)){syserr();return ~0u;}
    return S_ISLNK(st.st_mode)?1024:S_ISDIR(st.st_mode)?16:128;
}
int CreateDirectoryW(const W *p,H sec){return mkdir(path(p),0700)==0||syserr();}
H CreateFileW(const W *w,U access,U share,SEC *sec,U create,U flags,H temp){
    const char *p=path(w);
    if(!strcasecmp(p,"NUL"))return new_handle(FILE_OBJECT,open("/dev/null",O_RDONLY));
    int how=(access&0x40000000U)?((access&0x80000000U)?O_RDWR:O_WRONLY):O_RDONLY;
    if(create==1)how|=O_EXCL|O_CREAT;
    else if(create==2||create==4)how|=O_CREAT;
    else if(create!=3&&create!=5){last=87;return BADHANDLE;}
    int existed=access?(!faccessat(AT_FDCWD,p,F_OK,0)):0;
    int f=open(p,how|O_CLOEXEC|O_NOFOLLOW,0600);
    if(f<0){syserr();if(create==1&&last==183)last=80;return BADHANDLE;}
    if(flock(f,(share?LOCK_SH:LOCK_EX)|LOCK_NB)<0||((create==2||create==5)&&ftruncate(f,0)<0)){
        syserr();close(f);return BADHANDLE;
    }
    last=existed&&(create==2||create==4)?183:0;
    return new_handle(FILE_OBJECT,f);
}
int ReadFile(H h,H dest,U length,U *done,H over){
    ssize_t n=read(descriptor(h),dest,length);
    if(done)*done=n<0?0:(U)n;
    return n>=0||syserr();
}
int WriteFile(H h,const void *src,U length,U *done,H over){
    ssize_t n=write(descriptor(h),src,length);
    if(done)*done=n<0?0:(U)n;
    return n>=0||syserr();
}
int GetFileSizeEx(H h,S *size){
    struct stat st;if(fstat(descriptor(h),&st)<0)return syserr();
    *size=st.st_size;return 1;
}
int SetFilePointerEx(H h,S off,S *result,U origin){
    off_t n=lseek(descriptor(h),off,origin);if(n<0)return syserr();
    if(result)*result=n;
    return 1;
}
int SetEndOfFile(H h){
    int f=descriptor(h);return ftruncate(f,lseek(f,0,SEEK_CUR))==0||syserr();
}
int FlushFileBuffers(H h){return fsync(descriptor(h))==0||syserr();}
int CloseHandle(H h){
    if(!h||h==BADHANDLE){last=6;return 0;}
    int fd=descriptor(h);free(h);return fd<0||close(fd)==0||syserr();
}
int MoveFileExW(const W *src,const W *dst,U flags){
    char *a=path(src),*b=path(dst);
    int rc=renameat2(AT_FDCWD,a,AT_FDCWD,b,(flags&1)?0:RENAME_NOREPLACE);
    return rc==0||syserr();
}
int DeleteFileW(const W *w){return unlink(path(w))==0||syserr();}
int RemoveDirectoryW(const W *w){return rmdir(path(w))==0||syserr();}

/* Track reservations separately from page commits. mmap provides demand-zero,
 * page-aligned memory and mprotect changes only committed subranges. */
struct region {void *base; size_t size; struct region *next;};
static struct region *regions;
static int within(struct region *r,void *p,Q bytes){
    uintptr_t delta=(uintptr_t)p-(uintptr_t)r->base;
    return delta<r->size && bytes<=r->size-delta;
}
H VirtualAlloc(H p,Q size,U flags,U prot){
    if(!size||size>SIZE_MAX-4095){last=87;return 0;}
    int rights=prot==1?PROT_NONE:prot==2?PROT_READ:PROT_READ|PROT_WRITE;
    if(p){
        if(!(flags&0x1000)){last=487;return 0;}
        for(struct region *r=regions;r;r=r->next)if(within(r,p,size)){
            uintptr_t off=(uintptr_t)p&4095;
            H start=(B*)p-off;
            if(mprotect(start,size+off,rights)<0){syserr();return 0;}
            return start;
        }
        last=487;return 0;
    }
    size=(size+4095)&~4095ull;
    int protection=(flags&0x1000)?rights:PROT_NONE;
    H base=mmap(0,size,protection,MAP_PRIVATE|MAP_ANONYMOUS,-1,0);
    if(base==MAP_FAILED){last=8;return 0;}
    struct region *r=malloc(sizeof *r);
    require(r!=0,"out of memory");
    *r=(struct region){base,size,regions};
    regions=r;return base;
}
int VirtualFree(H p,Q size,U flags){
    for(struct region **q=&regions;*q;q=&(*q)->next){
        struct region *r=*q;
        if(flags==0x8000&&r->base==p&&!size){
            if(munmap(p,r->size)<0)return syserr();
            *q=r->next;free(r);return 1;
        }
        if(flags==0x4000&&within(r,p,size)){
            if(!size&&p==r->base)size=r->size;
            if(mprotect(p,size,PROT_NONE)<0||madvise(p,size,MADV_DONTNEED)<0)return syserr();
            return 1;
        }
    }
    last=487;return 0;
}
int BCryptGenRandom(H h,B *bytes,U n,U flags){
    return !h&&flags==2&&n<=INT_MAX&&RAND_bytes(bytes,n)==1?0:-1;
}
int BCryptOpenAlgorithmProvider(H *out,const W *id,const W *impl,U flags){
    const EVP_MD *md=EVP_get_digestbyname(utf8(id));
    if(!md)return -1;
    struct handle *h=new_handle(HASH_OBJECT,-1);h->md=md;*out=h;return 0;
}
int BCryptHash(H h,B *key,U keylen,B *in,U len,B *out,U size){
    struct handle *x=h;
    if(!x||x->kind!=HASH_OBJECT||keylen||size!=(U)EVP_MD_get_size(x->md))return -1;
    U n=0;
    return EVP_Digest(in,len,out,&n,x->md,0)&&n==size?0:-1;
}
int BCryptCloseAlgorithmProvider(H h,U flags){return CloseHandle(h)?0:-1;}
/* Test the actual page permissions on this Linux process, independently
   of the board's requested settings. Only guest data is protected. */
int VirtualProtect(H p,Q bytes,U prot,U *old){
    if(!p||!bytes||((uintptr_t)p&4095)||(bytes&4095)||(prot!=4&&prot!=1))return 0;
    if(mprotect(p,bytes,prot==4?PROT_READ|PROT_WRITE:PROT_NONE))return 0;
    *old=0;return 1;
}
Q VirtualQuery(const void *ptr,H out,Q size){
    struct info {H base,allocation; U flags,pad; Q length; U state,access,type,pad2;};
    struct info *info=out;
    FILE *maps=fopen("/proc/self/maps","r");
    if(!maps)return 0;
    uintptr_t addr=(uintptr_t)ptr;
    char row[1024],rights[6];unsigned long a,b;Q got=0;
    while(fgets(row,sizeof row,maps)){
        if(sscanf(row,"%lx-%lx %5s",&a,&b,rights)!=3||a>addr||addr>=b)continue;
        if(size>=sizeof *info){
            info->base=(void*)a;info->length=b-a;info->state=4096;
            info->access=!strncmp(rights,"rw-",3)?4:!strncmp(rights,"---",3)?1:0;
            got=sizeof *info;
        }
        break;
    }
    fclose(maps);return got;
}
/* File pickers receive paths only from the disposable integration suite. */
struct test_pick17 { U size;H owner,instance;const W *filter;W *custom;U max_custom,filter_index;W *file;U max_file; };
static int test_select17(struct test_pick17 *d,const char *key){
    const char *name=getenv(key);
    require(d->size==152&&d->max_file==(!strcmp(key,"MC8_SAVE17")?260:32768),"Win64 file dialog structure");
    if(!name||!*name)return 0;
    if(strchr(name,'|')&&d->max_file>260){
        char *buf=strdup(name),*s=buf,*part;unsigned k=0;
        while((part=strsep(&s,"|"))&&k<32767)k+=1+towin(part,d->file+k,32767-k);
        free(buf);return k<32768;
    }
    return towin(name,d->file,d->max_file)<d->max_file;
}
int GetOpenFileNameW(struct test_pick17 *d){return test_select17(d,"MC8_OPEN17");}
int GetSaveFileNameW(struct test_pick17 *d){return test_select17(d,"MC8_SAVE17");}
U CommDlgExtendedError(void){return 0;}
H GetCurrentThread(void){return (H)(intptr_t)-2;}
int GetThreadTimes(H h,Q *created,Q *exit,Q *kernel,Q *user){
    *created=*exit=*kernel=0;*user=GetTickCount64()*800;return 1;
}
static W *clipboard18;
static Q bytes18;
int OpenClipboard(H h){(void)h;return 1;}
int EmptyClipboard(void){free(clipboard18);clipboard18=0;return 1;}
int CloseClipboard(void){return 1;}
H GetClipboardData(U fmt){
    if(!clipboard18&&getenv("MC8_CLIP18")){
        bytes18=400002;clipboard18=calloc(1,bytes18);towin(getenv("MC8_CLIP18"),clipboard18,200001);
    }
    return fmt==13?clipboard18:0;
}
H SetClipboardData(U fmt,H ptr){require(fmt==13,"UTF-16 clipboard");return clipboard18=ptr;}
H GlobalLock(H handle){return handle;}
H GlobalAlloc(U mode,Q bytes){bytes18=bytes;return calloc(1,bytes);}
Q GlobalSize(H handle){return bytes18;}
H GlobalFree(H h){free(h);return 0;}
int GlobalUnlock(H h){return 0;}
