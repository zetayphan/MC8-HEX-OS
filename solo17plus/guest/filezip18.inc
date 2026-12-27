/* Single-disk ZIP32. Both the packed size and combined expansion are
   bounded. Decode, check every name, size, directory and CRC, and reserve
   storage before committing a single entry. Never write to a host path. */
#include "codec.h"
enum {FM_ZCOUNT18=512,FM_ZCAP18=MC_DATA*1000};
static uint8_t fm_plain18[FM_ZCAP18];
struct fm_zip18 {char path[MC_NAME];unsigned off,bytes;int directory;};
static struct fm_zip18 fm_entries18[FM_ZCOUNT18];
static unsigned fm16get18(const uint8_t *p){return p[0]|p[1]<<8;}
static unsigned fm32get18(const uint8_t *p){return fm16get18(p)|(fm16get18(p+2)<<16);}
static void fm16put18(uint8_t *p,unsigned n){p[0]=n;p[1]=n>>8;}
static void fm32put18(uint8_t *p,unsigned n){fm16put18(p,n);fm16put18(p+2,n>>16);}
static const char *fm_unpack18(const char *src,const char *target){
    const char *err=fm_check17(target,0);
    if(err)return err;
    const char *bad="Invalid ZIP. No files extracted.";
    const char *paths="Unsafe, conflicting or long paths. Try a shorter folder.";
    int total=mc_blob_read(src,transfer17,sizeof transfer17);
    if(total<22)return bad;
    const uint8_t *z=transfer17;
    unsigned len=total,end=len-22;
    while(end&&len-22-end<65535&&fm32get18(z+end)!=0x06054b50)end--;
    const uint8_t *e=z+end;
    if(fm32get18(e)!=0x06054b50||fm32get18(e+4)||fm16get18(e+20)!=len-22-end)return bad;
    unsigned files=fm16get18(e+10),start=fm32get18(e+16),at=start,used=0,slots=0,prev=0;
    if(!files||files>FM_ZCOUNT18||files!=fm16get18(e+8)||start>end||fm32get18(e+12)!=end-start)return bad;
    for(unsigned i=0;i<files;i++){
        if(end-at<46)return bad;
        const uint8_t *p=z+at;
        unsigned flags=fm16get18(p+8),method=fm16get18(p+10);
        if(fm32get18(p)!=0x02014b50||fm16get18(p+34))return bad;
        if((flags&~0x80eu)||(method&&method!=8))return "Use an unencrypted Store or Deflate archive.";
        unsigned off=fm32get18(p+42),n=fm16get18(p+28),packed=fm32get18(p+20),raw=fm32get18(p+24);
        at+=46+n+fm16get18(p+30)+fm16get18(p+32);
        if(at>end||!n||n>=MC_NAME||off<prev||off>start||start-off<30+n)return bad;
        if(raw>FM_ZCAP18-used)return "Expanded ZIP exceeds 8,192,000 bytes.";
        const uint8_t *q=z+off;
        if(fm32get18(q)!=0x04034b50||fm16get18(q+6)!=flags||fm16get18(q+8)!=method||fm16get18(q+26)!=n)return bad;
        if(!(flags&8)&&(fm32get18(q+14)!=fm32get18(p+16)||fm32get18(q+18)!=packed||fm32get18(q+22)!=raw))return bad;
        unsigned pos=off+30+n+fm16get18(q+28);
        if(pos>start||packed>start-pos)return bad;
        prev=pos+packed;
        char local[MC_NAME];
        for(unsigned j=0;j<n;j++){
            unsigned c=p[46+j];if(!c||q[30+j]!=c)return bad;
            local[j]=c>='A'&&c<='Z'?c+32:c==' '?'_':c;
        }
        local[n]=0;
        int dir=local[n-1]=='/';
        if(dir){local[--n]=0;if(raw)return bad;}
        struct fm_zip18 *item=fm_entries18+i;
        if(fm_unsafe17(local)||fm_part17(local)||str_eq(fm_leaf17(local),".lite-dir")||
            !fm_join17(item->path,target,local)||fm_protect17(item->path))return paths;
        unsigned plen=console_len14(item->path);
        if((dir&&plen+10>=MC_NAME)||(raw>MC_DATA&&plen+4>=MC_NAME))return paths;
        for(unsigned j=0;j<i;j++){
            struct fm_zip18 *old=fm_entries18+j;
            if(str_eq(old->path,item->path)||(!old->directory&&fm_below17(item->path,old->path))||
                (!dir&&fm_below17(old->path,item->path)))return paths;
        }
        uint8_t *body=fm_plain18+used;
        if(method){
            if(mc_inflate(z+pos,packed,body,raw,MC_RAW)!=(int)raw)return bad;
        }else{
            if(raw!=packed)return bad;
            for(unsigned b=0;b<raw;b++)body[b]=z[pos+b];
        }
        if(mc_crc32(body,raw)!=fm32get18(p+16))return "ZIP checksum mismatch. No files extracted.";
        item->off=used;item->bytes=raw;item->directory=dir;
        used+=raw;slots+=raw?(raw+MC_DATA-1)/MC_DATA:1;
    }
    if(at!=end)return bad;
    if(!fm_room18(slots))return "Not enough storage to extract. Check F11.";
    for(unsigned i=0;i<files;i++){
        struct fm_zip18 *item=fm_entries18+i;
        char path[MC_NAME];
        if(item->directory){if(!fm_join17(path,item->path,".lite-dir"))return paths;}
        else fm_copy17(path,item->path);
        const uint8_t *body=fm_plain18+item->off;
        if(mc_blob_write(path,body,item->bytes)!=(int)item->bytes){
            /* The destination subtree did not exist before this operation. */
            for(unsigned j=0;j<MC_FILES;j++)if(ramfiles[j].used&&fm_below17(ramfiles[j].name,target))
                ramfiles[j]=(struct mc_ramfile){0};
            return bad;
        }
        int plain=item->bytes<MC_DATA;
        for(unsigned b=0;plain&&b<item->bytes;b++)if((body[b]<32&&body[b]!=9&&body[b]!=10&&body[b]!=13)||body[b]>126)plain=0;
        int idx=ram_index(path);
        if(plain&&idx>=0)ramfiles[idx].binary=0;
    }
    return 0;
}
static const char *fm_pack18(const char *path,unsigned *result){
    if(path){const char *e=fm_check17(path,0);if(e)return e;}
    uint8_t *z=transfer17;
    unsigned at=0,count=0,used=0;
    int skip=console_len14(fm17.cwd);skip+=!!skip;
    const char *size="ZIP exceeds 512 entries or 8,192,000 bytes.";
    fm_index17();
    for(unsigned i=0;i<MC_FILES;i++){
        struct mc_ramfile *r=ramfiles+i;
        if(!r->used||fm17.owner[i]!=i||!fm_picked18(r->name))continue;
        if(fm_protect17(r->name)||fm_below17(r->name,"trash"))return "Choose unprotected files outside the Bin.";
        for(unsigned j=0;j<16;j++){
            char open[MC_NAME];
            if(lite_find16(j,open,0,0)==2&&str_eq(r->name,open))return "Save pending edits before creating a ZIP.";
        }
        if(count>=FM_ZCOUNT18)return size;
        struct fm_zip18 *item=fm_entries18+count;
        fm_copy17(item->path,r->name+skip);
        int dir=str_eq(fm_leaf17(item->path),".lite-dir");
        if(dir)item->path[fm_leaf17(item->path)-item->path]=0;
        unsigned n=console_len14(item->path);
        int raw=dir?0:mc_blob_read(r->name,fm_plain18,FM_ZCAP18-used);
        if(!n||raw<0||at+30+n>FM_ZCAP18)return size;
        used+=raw;
        uint8_t *p=z+at;
        unsigned room=FM_ZCAP18-at-30-n;
        int compressed=raw>32?mc_deflate(fm_plain18,raw,p+30+n,room,MC_RAW):-1;
        int deflate=compressed>0&&compressed<raw;
        unsigned bytes=deflate?compressed:raw;
        if(bytes>room)return size;
        if(!deflate)for(unsigned j=0;j<bytes;j++)p[30+n+j]=fm_plain18[j];
        for(unsigned j=0;j<30;j++)p[j]=0;
        fm32put18(p,0x04034b50);fm16put18(p+4,20);fm16put18(p+8,deflate?8:0);
        fm16put18(p+12,33);fm32put18(p+14,mc_crc32(fm_plain18,raw));
        fm32put18(p+18,bytes);fm32put18(p+22,raw);fm16put18(p+26,n);
        for(unsigned j=0;j<n;j++)p[30+j]=item->path[j];
        item->off=at;item->directory=dir;at+=30+n+bytes;count++;
    }
    if(!count)return "Select at least one file or folder.";
    unsigned start=at;
    for(unsigned i=0;i<count;i++){
        struct fm_zip18 *item=fm_entries18+i;
        unsigned n=console_len14(item->path);
        if(at+46+n+22>FM_ZCAP18)return size;
        uint8_t *p=z+at,*q=z+item->off;
        for(unsigned j=0;j<46;j++)p[j]=0;
        fm32put18(p,0x02014b50);fm16put18(p+4,20);
        for(unsigned j=0;j<26;j++)p[6+j]=q[4+j];
        fm32put18(p+38,item->directory?16:0);
        fm32put18(p+42,item->off);
        for(unsigned j=0;j<n;j++)p[46+j]=q[30+j];
        at+=46+n;
    }
    uint8_t *p=z+at;
    for(unsigned j=0;j<22;j++)p[j]=0;
    fm32put18(p,0x06054b50);fm16put18(p+8,count);fm16put18(p+10,count);
    fm32put18(p+12,at-start);fm32put18(p+16,start);at+=22;
    if(path&&(!fm_room18((at+MC_DATA-1)/MC_DATA)||mc_blob_write(path,z,at)!=(int)at))
        return "Insufficient guest storage or name already used.";
    if(result)*result=at;
    return 0;
}
