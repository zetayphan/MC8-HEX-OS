/* Two durable slots and a separate rotating history. SHA-256 binds the
   complete uncompressed record sequence, including generation and layout.
   Zero/identical ranges have no payload. Only the serialized guest worker
   calls the compression routines. Vault mode uses per-user Windows DPAPI. */
#include "guest/codec.h"
// dll: crypt32.dll CryptProtectData CryptUnprotectData
// dll: kernel32.dll LocalFree
typedef struct {U n; B *p;} Dp19;
#ifndef SOLO_HOST_TEST
extern int CryptProtectData(Dp19 *,const W *,Dp19 *,H,H,U,Dp19 *);
extern int CryptUnprotectData(Dp19 *,W **,Dp19 *,H,H,U,Dp19 *);
extern H LocalFree(H);
#endif
#define MIB19 (1024u*1024)
#define X8_INIT (256u*MIB19)
#define X8_LARGE (320u*MIB19)
#define X8_HALF (128u*MIB19-512)
#define X8_MAX (264577u*512)
#define X8_BLK (256u*1024)
#define X8_MAGIC 0x3831584d
typedef struct {U tag,gen,raw,stored,base,protect;B digest[32];B pad[456];} Header19;
_Static_assert(sizeof(Header19)==512,"header size");
static U profile19,capacity19=X8_INIT;
static U packed19[2],logical19[2],delta19,damaged19;
static int io_failed;
static int write_at19(H f,U pos,const void *p,U n){
    U w=0;return SetFilePointerEx(f,pos,0,0)&&WriteFile(f,p,n,&w,0)&&w==n;
}
static int digest19(const B *p,U n,B *out){
    H a=0;
    if(BCryptOpenAlgorithmProvider(&a,L"SHA256",0,0))return 0;
    int ok=!BCryptHash(a,0,0,(B*)p,n,out,32);
    BCryptCloseAlgorithmProvider(a,0);return ok;
}
static int equal19(const B *x,const B *y,U n){
    for(U i=0;i<n;i++)if(x[i]!=y[i])return 0;
    return 1;
}
static int protect19(int encode,B *in,U n,B *out,U bound){
#ifdef SOLO_HOST_TEST
    (void)encode;(void)in;(void)n;(void)out;(void)bound;
    return -1; /* An adapter without DPAPI must never fall back to plain storage. */
#else
    Dp19 src={n,in},dst={0};
    if(!(encode?CryptProtectData(&src,L"MC-8 X8",0,0,0,1,&dst):CryptUnprotectData(&src,0,0,0,0,1,&dst)))return -1;
    int len=dst.n<=bound?(int)dst.n:-1;
    for(int i=0;i<len;i++)out[i]=dst.p[i];
    if(dst.p){volatile B *p=dst.p;for(U i=0;i<dst.n;i++)p[i]=0;LocalFree(dst.p);}
    return len;
#endif
}
/* Offsets of both pre-expansion slots are invariant. Growth adds two
   exclusive spill areas. Checkpoint files are linear (slot 2). */
static int x8io19(H f,U slot,U off,B *p,U len,int wr){
    U limit=slot>=2?X8_MAX+4*MIB19:X8_HALF+(capacity19-X8_INIT)/2;
    if(off>limit||len>limit-off)return 0;
    while(len){
        U k=len,pos=off;
        if(slot<2){
            if(off<X8_HALF){
                pos=512+slot*(128u*MIB19)+off;
                if(k>X8_HALF-off)k=X8_HALF-off;
            }else pos=X8_INIT+slot*32*MIB19+off-X8_HALF;
        }
        if(!(wr?write_at19(f,pos,p,k):read_file(f,pos,p,k)))return 0;
        p+=k;len-=k;off+=k;
    }
    return 1;
}
static B packedblock19[X8_BLK+4096],clearblock19[X8_BLK+16];
static int x8write19(H f,U slot,const B *src,U n,U gen,const B *base,U bn,U bg){
    if(!n||n>X8_MAX||!gen||n%512)return 0;
    Header19 h={X8_MAGIC,gen,n,512,bg,profile19==2};
    if(!digest19(src,n,h.digest))return 0;
    for(U i=0;i<n;i+=X8_BLK){
        U k=n-i<X8_BLK?n-i:X8_BLK;
        U size=0;
        if(!(base&&i+k<=bn&&equal19(src+i,base+i,k))){
            int z=mc_deflate(src+i,k,clearblock19+1,k,MC_RAW);
            if(z>0&&(U)z<k){clearblock19[0]=1;size=z+1;}
            else {clearblock19[0]=0;for(U j=0;j<k;j++)clearblock19[j+1]=src[i+j];size=k+1;}
        }
        B *payload=clearblock19;
        if(h.protect&&size){
            int m=protect19(1,payload,size,packedblock19,sizeof packedblock19);
            if(m<=0)return 0;
            size=m;payload=packedblock19;
        }
        if(!x8io19(f,slot,h.stored,(B*)&size,4,1)||!x8io19(f,slot,h.stored+4,payload,size,1))return 0;
        h.stored+=size+4;
    }
    return FlushFileBuffers(f)&&x8io19(f,slot,0,(B*)&h,512,1)&&FlushFileBuffers(f);
}
static U x8read19(H f,U slot,B *out,U cap,U expected,U basegen,U bn){
    Header19 h;B check[32];
    if(!x8io19(f,slot,0,(B*)&h,512,0)||h.tag!=X8_MAGIC||!h.gen||
       (expected&&h.gen!=expected)||h.protect!=(profile19==2)||h.base!=basegen||
       h.raw<512||h.raw>cap||h.raw>X8_MAX||h.raw%512||h.stored<516||h.stored>X8_MAX+4*MIB19)return 0;
    U off=512;
    for(U i=0;i<h.raw;i+=X8_BLK){
        U n,k=h.raw-i<X8_BLK?h.raw-i:X8_BLK;
        if(off+4>h.stored||!x8io19(f,slot,off,(B*)&n,4,0)||n>sizeof packedblock19||n>h.stored-off-4)return 0;
        off+=4;
        if(!n){if(!basegen||i+k>bn)return 0;continue;}
        if(!x8io19(f,slot,off,packedblock19,n,0))return 0;
        off+=n; B *p=packedblock19;
        if(h.protect){
            int m=protect19(0,p,n,clearblock19,sizeof clearblock19);
            if(m<=0)return 0;
            n=m;p=clearblock19;
        }
        if(*p==1){
            if(mc_inflate(p+1,n-1,out+i,k,MC_RAW)!=(int)k)return 0;
        }else if(*p==0&&n==k+1){
            for(U j=0;j<k;j++)out[i+j]=p[j+1];
        }else return 0;
    }
    U g;__builtin_memcpy(&g,out+4,4);
    if(off!=h.stored||h.gen!=g||!digest19(out,h.raw,check)||!equal19(check,h.digest,32))return 0;
    if(slot<2){packed19[slot]=h.stored;logical19[slot]=h.raw;}
    return h.raw;
}
int read_commit19(U s,B *out,U cap){
    if(s>1)return -1;
    Header19 h;
    if(!read_file(disk,512+s*128u*MIB19,(B*)&h,sizeof h)){io_failed=1;return -1;}
    if(!h.tag&&!h.gen&&!h.raw)return 0;
    U n=x8read19(disk,s,out,cap,0,0,0);
    if(!n)damaged19|=1u<<s;
    else damaged19&=~(1u<<s);
    return (int)n;
}
int write_commit19(U s,const B *p,U n,U g){
    return s<2&&!io_failed&&x8write19(disk,s,p,n,g,0,0,0);
}
int ata_flush(void){return !io_failed&&FlushFileBuffers(disk);}
int ata_sector(U lba,int wr,void *p){
    return !lba&&!wr&&p&&read_file(disk,0,p,512);
}
U vm_disk19(U q){
    return q==0?capacity19/MIB19:q==1?packed19[0]+packed19[1]:q==2?logical19[0]+logical19[1]:
           q==3?delta19:q==4?damaged19:q==5?profile19:0;
}
int vm_grow19(void){
    if(capacity19!=X8_INIT||!ata_flush())return 0;
    if(MessageBoxW(0,L"Expand this X8 profile from 256 to 320 MiB? Existing saves stay in place. This cannot be undone.",caption,0x10034)!=6)return -1;
    S n=0;
    if(!SetFilePointerEx(disk,X8_LARGE,0,0)||!SetEndOfFile(disk)||!FlushFileBuffers(disk)||
       !GetFileSizeEx(disk,&n)||n!=X8_LARGE)return 0;
    capacity19=X8_LARGE;return 1;
}
