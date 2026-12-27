#include "blob.h"
#include "ramfs.h"
void *memcpy(void *,const void *,size_t);
void *memset(void *,int,size_t);

int mc_blob_name(char *path,const char *name,unsigned part){
    if(!ram_path(name)||part>999)return 0;
    unsigned i=0;
    while(name[i]){path[i]=name[i];i++;}
    if(part){
        if(i+4>=MC_NAME)return 0;
        path[i++]='.';path[i++]='0'+part/100;path[i++]='0'+(part/10)%10;path[i++]='0'+part%10;
    }
    path[i]=0;
    return 1;
}
static int collect(const char *name,unsigned *ids,unsigned *count){
    unsigned bytes=0;
    *count=0;
    for(unsigned i=0;i<1000;i++){
        char path[MC_NAME];
        if(!mc_blob_name(path,name,i))break;
        int id=ram_index(path);if(id<0)break;
        unsigned size=ramfiles[id].length;
        if(size>MC_DATA)return -1;
        ids[(*count)++]=id;bytes+=size;
        if(size<MC_DATA)break;
    }
    return *count?(int)bytes:-1;
}
int mc_blob_size(const char *name){
    unsigned ids[1000],n;return collect(name,ids,&n);
}
int mc_blob_read(const char *name,uint8_t *dest,unsigned cap){
    unsigned ids[1000],count;
    int len=collect(name,ids,&count);
    if(len<0||(unsigned)len>cap||(!dest&&len))return -1;
    for(unsigned i=0;i<count;i++)if(ramfiles[ids[i]].length)
        memcpy(dest+i*MC_DATA,ramfiles[ids[i]].data,ramfiles[ids[i]].length);
    return len;
}
int mc_blob_write(const char *name,const uint8_t *src,unsigned len){
    if(len>MC_DATA*1000||(!src&&len))return -1;
    unsigned parts=len?(len+MC_DATA-1)/MC_DATA:1;
    unsigned ids[1000],count=0;char path[MC_NAME];
    for(unsigned i=0;i<MC_FILES&&count<parts;i++)if(!ramfiles[i].used)ids[count++]=i;
    if(count!=parts)return -1;
    for(unsigned i=0;i<parts;i++)
        if(!mc_blob_name(path,name,i)||ram_index(path)>=0)return -1;
    if(len&&!(len%MC_DATA)&&mc_blob_name(path,name,parts)&&ram_index(path)>=0)return -1;
    for(unsigned i=0;i<parts;i++){
        struct mc_ramfile *f=&ramfiles[ids[i]];
        memset(f,0,sizeof *f);
        mc_blob_name(f->name,name,i);
        unsigned n=len-i*MC_DATA;
        f->length=n>MC_DATA?MC_DATA:n;
        if(n)memcpy(f->data,src+i*MC_DATA,f->length);
        f->used=f->binary=1;
    }
    return len;
}
