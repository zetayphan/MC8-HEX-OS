/* ZIP 2.0 single-volume archives, store and DEFLATE. Validate the entire
   archive and stage files before changing the active RAMFS. */
#include "codec.h"
#include "blob.h"
enum { AZ_CAP=MC_DATA*999, AZ_MAX=MC_FILES*4+16 };
static uint8_t zip_buf[AZ_CAP],az_plain[MC_DATA*2000+2],az_source[4*1024*1024];
static struct mc_ramfile az_stage[MC_FILES];
static unsigned az_count,az_at,az_entries;
static struct zip_location {unsigned off,len;int raw;} az_pos[AZ_MAX];
static unsigned zread16(const uint8_t *p){return p[0]+(p[1]<<8);}
static unsigned zread32(const uint8_t *p){return zread16(p)|(zread16(p+2)<<16);}
static void zput16(uint8_t *p,unsigned v){p[0]=v;p[1]=v>>8;}
static void zput32(uint8_t *p,unsigned v){zput16(p,v);zput16(p+2,v>>16);}
static int zname(const char *s){
    if(!ram_path(s))return 0;
    for(;;){
        if(s[0]=='.'&&(!s[1]||s[1]=='/'||(s[1]=='.'&&(!s[2]||s[2]=='/'))))return 0;
        while(*s&&*s!='/')s++;
        if(!*s)return 1;
        s++;
    }
}
static int az_stage_add(const char *name,const uint8_t *p,unsigned n,int raw){
    unsigned parts=n?(n+MC_DATA-1)/MC_DATA:1;
    if(!zname(name)||parts>MC_FILES-az_count||parts>1000)return 0;
    if(n>=MC_DATA)raw=1;
    for(unsigned i=0;!raw&&i<n;i++)if(!p[i])raw=1;
    for(unsigned part=0;part<parts;part++){
        struct mc_ramfile *f=az_stage+az_count;
        memset(f,0,sizeof *f);
        if(!mc_blob_name(f->name,name,part))return 0;
        for(unsigned i=0;i<az_count;i++)if(str_eq(f->name,az_stage[i].name))return 0;
        unsigned len=n>MC_DATA?MC_DATA:n;
        if(len)memcpy(f->data,p,len);
        f->used=1;f->binary=!!raw;f->length=len;az_count++;
        n-=len;p+=len;
    }
    return 1;
}
static int az_commit(void){
    unsigned free=0;
    for(unsigned i=0;i<MC_FILES;i++)free+=!ramfiles[i].used;
    if(az_count>free)return 0;
    for(unsigned i=0;i<az_count;i++)if(ram_index(az_stage[i].name)>=0)return 0;
    unsigned j=0;
    for(unsigned i=0;i<MC_FILES&&j<az_count;i++)if(!ramfiles[i].used)ramfiles[i]=az_stage[j++];
    return 1;
}
static void az_start(void){az_at=az_entries=0;}
static int az_add(const char *name,const uint8_t *src,unsigned len,int raw){
    unsigned l=lx_len(name);
    if(az_entries>=AZ_MAX||!l||l>78||len>sizeof az_source||az_at+30+l>AZ_CAP)return 0;
    for(unsigned i=0;i<az_entries;i++){
        if(az_pos[i].len!=l)continue;
        const uint8_t *other=zip_buf+az_pos[i].off+30;
        unsigned j=0;while(j<l&&name[j]==other[j])j++;
        if(j==l)return 0;
    }
    uint8_t *p=zip_buf+az_at;
    unsigned room=AZ_CAP-az_at-30-l;
    int compressed=len>32?mc_deflate(src,len,p+30+l,room,MC_RAW):-1;
    int method=compressed>0&&(unsigned)compressed<len?8:0;
    unsigned size=method?(unsigned)compressed:len;
    if(size>room)return 0;
    if(!method)memcpy(p+30+l,src,len);
    memset(p,0,30);zput32(p,0x04034b50);zput16(p+4,20);zput16(p+8,method);zput16(p+12,33);
    zput32(p+14,mc_crc32(src,len));zput32(p+18,size);zput32(p+22,len);
    zput16(p+26,l);memcpy(p+30,name,l);
    az_pos[az_entries++]=(struct zip_location){az_at,l,raw};
    az_at+=30+l+size;return 1;
}
static int az_finish(void){
    unsigned start=az_at;
    if(!az_entries)return 0;
    for(unsigned i=0;i<az_entries;i++){
        struct zip_location *entry=az_pos+i;
        unsigned l=entry->len;
        if(az_at+46+l+22>AZ_CAP)return 0;
        uint8_t *p=zip_buf+az_at,*q=zip_buf+entry->off;
        memset(p,0,46);zput32(p,0x02014b50);zput16(p+4,20);
        memcpy(p+6,q+4,26);zput16(p+36,!entry->raw);
        zput32(p+42,entry->off);memcpy(p+46,q+30,l);az_at+=46+l;
    }
    uint8_t *p=zip_buf+az_at;memset(p,0,22);
    zput32(p,0x06054b50);zput16(p+8,az_entries);zput16(p+10,az_entries);
    zput32(p+12,az_at-start);zput32(p+16,start);az_at+=22;return 1;
}
static int pack_lite(const char *s){
    char name[MC_NAME],item[MC_NAME];
    if(!lx_arg(&s,name)||!zname(name)||ram_index(name)>=0)return 0;
    az_start();
    while(*s){
        if(!lx_arg(&s,item)||!zname(item))return 0;
        int id=ram_index(item);
        if(id<0)return 0;
        int n=mc_blob_read(item,az_source,sizeof az_source);
        if(n<0||!az_add(item,az_source,n,ramfiles[id].binary))return 0;
    }
    return az_finish()&&mc_blob_write(name,zip_buf,az_at)>0;
}
static int az_append_name(char *out,const char *prefix,const char *name){
    unsigned a=lx_len(prefix),b=lx_len(name);
    if(!b||a+b>=MC_NAME)return 0;
    memcpy(out,prefix,a);memcpy(out+a,name,b+1);
    return zname(out);
}
static int az_restore(unsigned total,const char *prefix,int profile){
    if(total<22||total>AZ_CAP)return 0;
    const uint8_t *z=zip_buf;
    unsigned end=total-22;
    while(end&&total-22-end<65535&&zread32(z+end)!=0x06054b50)end--;
    const uint8_t *e=z+end;
    if(zread32(e)!=0x06054b50||zread32(e+4)||zread16(e+20)!=total-22-end)return 0;
    unsigned count=zread16(e+10),start=zread32(e+16),at=start,used=0,signature=0;
    if(!count||count>AZ_MAX||count!=zread16(e+8)||start>end||zread32(e+12)!=end-start)return 0;
    az_count=0;
    for(unsigned i=0;i<count;i++){
        if(end-at<46)return 0;
        const uint8_t *p=z+at;
        unsigned flags=zread16(p+8),method=zread16(p+10);
        if(zread32(p)!=0x02014b50||(flags&~0x80eu)||(method!=0&&method!=8)||zread16(p+34))return 0;
        unsigned off=zread32(p+42),l=zread16(p+28),n=zread32(p+20),decoded=zread32(p+24);
        at+=46+l+zread16(p+30)+zread16(p+32);
        if(at>end||!l||l>78||off>start||start-off<30+l||
           decoded>sizeof az_source||decoded>MC_FILES*MC_DATA-used)return 0;
        const uint8_t *q=z+off;
        if(zread32(q)!=0x04034b50||zread16(q+6)!=flags||zread16(q+8)!=method||zread16(q+26)!=l)return 0;
        if(!(flags&8)&&(zread32(q+14)!=zread32(p+16)||zread32(q+18)!=n||zread32(q+22)!=decoded))return 0;
        unsigned k=off+30+l+zread16(q+28);
        if(k>start||start-k<n)return 0;
        char id[80],target[MC_NAME];
        for(unsigned j=0;j<l;j++){
            if(p[46+j]!=q[30+j]||!p[46+j])return 0;
            id[j]=p[46+j];
        }
        id[l]=0;
        /* Each validated member is copied into the staging area. Reuse
           the decoder buffer while preserving the total expansion bound. */
        uint8_t *body=az_plain;
        if(method==8){
            if(mc_inflate(z+k,n,body,decoded,MC_RAW)!=(int)decoded)return 0;
        }else{
            if(n!=decoded)return 0;
            memcpy(body,z+k,n);
        }
        if(mc_crc32(body,decoded)!=zread32(p+16))return 0;
        used+=decoded;
        if(!str_eq(id,"HEX-Lite-10.json"))for(unsigned j=0;j<l;j++){
            if(id[j]>='A'&&id[j]<='Z')id[j]+=32;
            if(id[j]==' ')id[j]='-';
        }
        if(id[l-1]=='/'){
            id[l-1]=0;
            if(decoded)return 0;
            if(profile&&lx_prefix(id,"files/")){if(!zname(id+6))return 0;}
            else if(!zname(id))return 0;
            continue;
        }
        if(profile){
            if(str_eq(id,"HEX-Lite-10.json")){
                char marker[22];unsigned m=0;
                for(unsigned j=0;j<decoded;j++)if(body[j]>32){
                    if(m==20)return 0;
                    marker[m++]=body[j];
                }
                marker[m]=0;
                if(signature||!str_eq(marker,"{\"format\":1}"))return 0;
                signature=1;continue;
            }
            if(lx_prefix(id,"files/")){
                if(!az_append_name(target,"",id+6)||lx_prefix(target,"profiles/")||lx_prefix(target,".state/")||(profile==2&&str_eq(target,".hx12.key")))return 0;
            }else if(lx_prefix(id,"state/")){
                if(!az_append_name(target,".state/",id+6))return 0;
            }else return 0;
        }else if(!az_append_name(target,prefix,id))return 0;
        int raw=!(zread16(p+36)&1);
        if((p[5]==3||p[5]==0)&&!zread16(p+36)&&decoded<MC_DATA){
            if(p[5]==3)raw=0;
            for(unsigned j=0;j<decoded;j++)if(body[j]<9||(body[j]>13&&body[j]<32)){raw=1;break;}
        }
        if(!az_stage_add(target,body,decoded,raw))return 0;
    }
    return at==end&&(!profile||signature);
}
static int unpack_lite(const char *s){
    char src[MC_NAME],prefix[MC_NAME];
    if(!lx_arg(&s,src)||!lx_arg(&s,prefix)||*s||!zname(prefix))return 0;
    int size=mc_blob_read(src,zip_buf,AZ_CAP);
    unsigned pre=lx_len(prefix);
    if(size<22||pre>=MC_NAME-1)return 0;
    prefix[pre++]='/';prefix[pre]=0;
    for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used&&lx_prefix(ramfiles[i].name,prefix))return 0;
    return az_restore(size,prefix,0)&&az_commit();
}
