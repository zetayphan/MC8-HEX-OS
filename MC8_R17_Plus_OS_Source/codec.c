/* Native, allocation-free DEFLATE. Canonical prefix codes are decoded
   in bit order. The compressor emits a fixed-code block with LZ77 matches. */
#include "codec.h"
#include <stddef.h>
static uint32_t table[256];
uint32_t mc_crc32(const uint8_t *p,unsigned n){
    if(!table[1])for(unsigned i=0;i<256;i++){
        uint32_t c=i;
        for(unsigned j=0;j<8;j++)c=(c>>1)^((0u-(c&1))&0xedb88320u);
        table[i]=c;
    }
    uint32_t c=~0u;
    for(unsigned i=0;i<n;i++)c=table[(c^p[i])&255]^(c>>8);
    return ~c;
}
static uint32_t adler(const uint8_t *p,unsigned n){
    unsigned a=1,b=0;
    while(n){
        unsigned k=n<5000?n:5000;n-=k;
        while(k--){a+=*p++;b+=a;}
        a%=65521;b%=65521;
    }
    return (b<<16)|a;
}
static unsigned le(const uint8_t *p,unsigned n){
    unsigned u=0;while(n)u=(u<<8)|p[--n];return u;
}
static uint32_t be(const uint8_t *p){
    return ((uint32_t)p[0]<<24)|(p[1]<<16)|(p[2]<<8)|p[3];
}
typedef struct {const uint8_t *p;unsigned n,pos,buf,bits;int failed;} Stream;
static unsigned get(Stream *s,unsigned n){
    while(s->bits<n){
        if(s->pos>=s->n){s->failed=1;return 0;}
        s->buf|=(uint32_t)s->p[s->pos++]<<s->bits;s->bits+=8;
    }
    unsigned out=s->buf&((1u<<n)-1);s->buf>>=n;s->bits-=n;return out;
}
typedef struct {unsigned count[16];uint16_t symbol[288];} Codes;
static int codes(Codes *t,const uint8_t *len,unsigned n,int single){
    unsigned off[16]={0};
    for(unsigned i=0;i<16;i++)t->count[i]=0;
    for(unsigned i=0;i<n;i++)t->count[len[i]]++;
    int balance=1;
    for(unsigned i=1;i<=15;i++){
        balance=balance*2-(int)t->count[i];
        if(balance<0)return 0;
        if(i>1)off[i]=off[i-1]+t->count[i-1];
    }
    if(balance&&!(single&&t->count[1]==1&&t->count[0]==n-1))return 0;
    for(unsigned i=0;i<n;i++)if(len[i])t->symbol[off[len[i]]++]=i;
    return 1;
}
static unsigned decode(Stream *s,const Codes *t){
    unsigned index=0,c=0;
    for(unsigned i=1;i<=15;i++){
        c=(c<<1)|get(s,1);
        if(c<t->count[i])return t->symbol[index+c];
        c-=t->count[i];index+=t->count[i];
    }
    s->failed=1;return 0;
}
static int trees(Stream *s,unsigned type,Codes *l,Codes *d){
    uint8_t lengths[320]={0};
    if(type==1){
        for(unsigned i=0;i<288;i++)lengths[i]=i<144?8:i<256?9:i<280?7:8;
        for(unsigned i=288;i<320;i++)lengths[i]=5;
        return codes(l,lengths,288,0)&&codes(d,lengths+288,32,0);
    }
    static const uint8_t order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    unsigned n=get(s,5)+257;unsigned m=get(s,5)+1;unsigned k=get(s,4)+4;
    if(n>286||m>30||s->failed)return 0;
    uint8_t lens[19]={0};Codes meta;
    for(unsigned i=0;i<k;i++)lens[order[i]]=get(s,3);
    if(!codes(&meta,lens,19,0))return 0;
    for(unsigned i=0;i<n+m;){
        unsigned value=decode(s,&meta),repeat=1;
        if(value==16){
            if(!i)return 0;
            value=lengths[i-1];repeat=get(s,2)+3;
        }else if(value>16){
            repeat=value==17?get(s,3)+3:get(s,7)+11;value=0;
        }
        if(s->failed||repeat>n+m-i)return 0;
        while(repeat--)lengths[i++]=value;
    }
    if(!lengths[256]||!codes(l,lengths,n,1))return 0;
    return codes(d,lengths+n,m,1)||d->count[0]==m;
}
static const unsigned lb[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
static const unsigned db[]={1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577};
static unsigned lx(unsigned k){return k<8||k==28?0:k/4-1;}
static unsigned dx(unsigned k){return k<4?0:k/2-1;}
int mc_inflate(const uint8_t *src,unsigned len,uint8_t *out,unsigned cap,int format){
    if(!src||!out||cap>0x7fffffff||len>0x7fffffff)return -1;
    unsigned start=0,end=len;
    if(format==MC_ZLIB){
        if(len<8||(src[0]&15)!=8||src[0]>0x78||(src[1]&32)||((src[0]<<8)+src[1])%31)return -1;
        start=2;end-=4;
    }else if(format==MC_GZIP){
        if(len<20||le(src,3)!=0x088b1f||(src[3]&224))return -1;
        start=10;end-=8;
        if(src[3]&4){start+=2+le(src+10,2);if(start>end)return -1;}
        for(unsigned j=8;j<=16;j*=2)if(src[3]&j){
            while(start<end&&src[start])start++;
            if(start>=end)return -1;
            start++;
        }
        if(src[3]&2){
            if(start+2>end||(mc_crc32(src,start)&65535)!=le(src+start,2))return -1;
            start+=2;
        }
    }else if(format!=MC_RAW)return -1;
    Stream s={.p=src,.n=end,.pos=start};
    unsigned written=0,final;
    do{
        final=get(&s,1);unsigned type=get(&s,2);
        if(s.failed||type==3)return -1;
        if(type==0){
            s.bits=s.buf=0;
            unsigned size=get(&s,16),inverse=get(&s,16);
            if(s.failed||(size^inverse)!=65535||size>cap-written||size>end-s.pos)return -1;
            while(size--)out[written++]=src[s.pos++];
            continue;
        }
        Codes lit,dist;
        if(!trees(&s,type,&lit,&dist))return -1;
        for(;;){
            unsigned sym=decode(&s,&lit);
            if(s.failed||sym>285)return -1;
            if(sym==256)break;
            if(sym<256){if(written==cap)return -1;out[written++]=sym;continue;}
            unsigned k=sym-257,length=lb[k]+get(&s,lx(k));
            k=decode(&s,&dist);
            if(s.failed||k>29)return -1;
            unsigned back=db[k]+get(&s,dx(k));
            if(s.failed||back>written||length>cap-written)return -1;
            while(length--){out[written]=out[written-back];written++;}
        }
    }while(!final);
    if(s.pos!=end||s.failed)return -1;
    if(format==MC_GZIP&&(le(src+end,4)!=mc_crc32(out,written)||le(src+end+4,4)!=written))return -1;
    if(format==MC_ZLIB&&be(src+end)!=adler(out,written))return -1;
    return written;
}
typedef struct {uint8_t *p;unsigned cap,n,bits,buf;int fail;} Writer;
static void send_bits(Writer *w,unsigned x,unsigned n){
    w->buf|=x<<w->bits;w->bits+=n;
    while(w->bits>=8){
        if(w->n>=w->cap){w->fail=1;w->buf=w->bits=0;return;}
        w->p[w->n++]=w->buf;w->buf>>=8;w->bits-=8;
    }
}
static void send_code(Writer *w,unsigned x,unsigned n){
    unsigned rev=0;
    for(unsigned i=0;i<n;i++){rev=(rev<<1)|(x&1);x>>=1;}
    send_bits(w,rev,n);
}
static void emit_fixed(Writer *w,unsigned x){
    if(x<144)send_code(w,48+x,8);
    else if(x<256)send_code(w,400+x-144,9);
    else if(x<280)send_code(w,x-256,7);
    else send_code(w,192+x-280,8);
}
static unsigned last[65536];
static unsigned h3(const uint8_t *p){return ((p[0]*251u+p[1])*251u+p[2])&65535;}
int mc_deflate(const uint8_t *src,unsigned len,uint8_t *dst,unsigned cap,int format){
    if(!src||!dst||cap>0x7fffffff||len>0x7fffffff)return -1;
    Writer w={.p=dst,.cap=cap};
    if(format==MC_GZIP){
        static const uint8_t header[]={31,139,8,0,0,0,0,0,0,255};
        for(unsigned i=0;i<10;i++)send_bits(&w,header[i],8);
    }else if(format==MC_ZLIB)send_bits(&w,0x0178,16);
    else if(format!=MC_RAW)return -1;
    for(unsigned i=0;i<65536;i++)last[i]=0;
    send_bits(&w,3,3);
    for(unsigned i=0;i<len;){
        unsigned match=0,back=0;
        if(len-i>=3){
            unsigned h=h3(src+i),prev=last[h];last[h]=i+1;
            if(prev&&i+1-prev<=32768){
                back=i+1-prev;
                while(match<258&&i+match<len&&src[i+match]==src[i+match-back])match++;
            }
        }
        if(match>=3){
            unsigned k=0;
            while(k<28&&lb[k+1]<=match)k++;
            emit_fixed(&w,k+257);send_bits(&w,match-lb[k],lx(k));
            k=0;while(k<29&&db[k+1]<=back)k++;
            send_code(&w,k,5);send_bits(&w,back-db[k],dx(k));
            for(unsigned j=1;j<match&&i+j+2<len;j++)last[h3(src+i+j)]=i+j+1;
            i+=match;
        }else emit_fixed(&w,src[i++]);
        if(w.fail)return -1;
    }
    emit_fixed(&w,256);if(w.bits)send_bits(&w,0,8-w.bits);
    if(format==MC_ZLIB){
        unsigned a=adler(src,len);
        for(int i=3;i>=0;i--)send_bits(&w,(a>>(8*i))&255,8);
    }else if(format==MC_GZIP){
        unsigned crc=mc_crc32(src,len);
        for(unsigned i=0;i<4;i++)send_bits(&w,(crc>>(8*i))&255,8);
        for(unsigned i=0;i<4;i++)send_bits(&w,(len>>(8*i))&255,8);
    }
    return w.fail?-1:(int)w.n;
}
