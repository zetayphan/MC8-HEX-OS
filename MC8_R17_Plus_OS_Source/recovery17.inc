/* Boot-time reservation in the 1:1 map. Read-only ISO. Keep three RAM
   snapshots while running and reload the two valid X7 slots at boot. */
static uint8_t *cache17;
static unsigned cap17,used17[3];
uint64_t disk_pool17(void *base,uint64_t bytes){
    const unsigned span=(sizeof diskbuf+4095u)&~4095u;
    cache17=base;cap17=0;
    if(bytes>(16ull<<20)){
        uint64_t avail=((bytes-(16ull<<20))/3u)&~4095ull;
        cap17=avail>=span?span:(unsigned)avail;
    }
    return 3ull*cap17;
}
static int vm_checkpoint17(const uint8_t *src,unsigned bytes,unsigned gen){
    if(!gen)return 0;
    unsigned i=(gen-1)%3;
    used17[i]=0;
    if(!cache17||bytes>cap17)return 0;
    uint8_t *d=cache17+i*cap17;
    for(unsigned j=0;j<bytes;j++)d[j]=src[j];
    used17[i]=bytes;return 1;
}
static unsigned vm_get_point17(unsigned i,uint8_t *d,unsigned bound){
    if(i>=3||!cache17||used17[i]>bound||used17[i]>cap17)return 0;
    const uint8_t *src=cache17+i*cap17;
    for(unsigned j=0;j<used17[i];j++)d[j]=src[j];
    return used17[i];
}
static unsigned points17[3],point_sizes17[3];
static int point_failed17;
unsigned generation17(unsigned i){return i<3?points17[i]:0;}
unsigned files_at17(unsigned i){return i<3?point_sizes17[i]:0;}
int checkpoint_failed17(void){return point_failed17;}
static int check_point17(unsigned i){
    unsigned len=vm_get_point17(i,diskbuf,sizeof diskbuf);
    if(len<512||get32(diskbuf)!=SLOT_MAGIC||!get32(diskbuf+4)||diskbuf[12]!=7)return 0;
    unsigned slots=get32(diskbuf+12)>>8;
    if(slots>MC_FILES||slot_sectors(slots)*512!=len||disk_slots!=MC_FILES)return 0;
    committed_slots=slots;active_sectors=len/512;
    return get32(diskbuf+8)==diskhash()&&valid_records();
}
void scan_points17(void){
    unsigned last=committed_slots,sectors=active_sectors;
    for(unsigned i=0;i<3;i++){
        points17[i]=point_sizes17[i]=0;
        if(check_point17(i)){
            points17[i]=get32(diskbuf+4);
            for(unsigned k=0;k<committed_slots;k++)
                if(get32(diskbuf+16+k*sizeof(struct mc_ramfile)+MC_NAME+MC_DATA))point_sizes17[i]++;
        }
    }
    committed_slots=last;active_sectors=sectors;
}
static void save_point17(void){
    if(!diskgen||disk_slots!=MC_FILES)return;
    unsigned slot=(diskgen-1)%3;
    point_failed17=!vm_checkpoint17(diskbuf,active_sectors*512,diskgen);
    if(point_failed17){print("AUTO SNAPSHOT FAILED. Disk save is intact.\n");return;}
    points17[slot]=diskgen;point_sizes17[slot]=0;
    for(unsigned i=0;i<committed_slots;i++)point_sizes17[slot]+=!!ramfiles[i].used;
}
int restore_point17(unsigned i,unsigned shown){
    if(i>=3||!shown||!diskready||diskgen==0xffffffffu||recovery_mode||
       disk_slots!=MC_FILES||!check_point17(i)||get32(diskbuf+4)!=shown)return 0;
    /* Never overwrite the current valid disk slot. First preserve a
       verified last save on the other physical X7 slot. */
    if(!diskread(diskslot)||get32(diskbuf+4)!=diskgen)return -1;
    if(!check_point17(i)||get32(diskbuf+4)!=shown)return 0;
    unsigned target=diskslot^1,base=1+disk_span*target;
    put32(diskbuf+4,diskgen+1);
    unsigned hash=diskhash();
    put32(diskbuf+8,hash);
    for(unsigned j=1;j<active_sectors;j++)
        if(!ata_sector(base+j,1,diskbuf+512*j))return -2;
    if(!ata_flush()||!ata_sector(base,1,diskbuf)||!ata_flush()||
       !diskread(target)||get32(diskbuf+4)!=diskgen+1||get32(diskbuf+8)!=hash)return -2;
    diskgen++;diskslot=target;
    print("RECOVERY COMPLETE. RESTARTING VM.\n");
    for(unsigned j=0;j<100000 && (inb(0x64)&2);j++){}
    outb(0x64,0xfe);
    for(;;)__asm__ volatile("cli; hlt");
}

#include "blob.h"
#include "native.h"
struct history18 compare18[MC_FILES];
static unsigned permutation18[MC_FILES*2];
static unsigned index18(const char *s){
    unsigned a=0;while(*s)a=31*a+(unsigned char)*s++;
    return a%(MC_FILES*2);
}
static struct mc_ramfile *slot_record18(unsigned i){return (struct mc_ramfile*)(diskbuf+16+i*sizeof(struct mc_ramfile));}
static void index_slot18(void){
    for(unsigned i=0;i<MC_FILES*2;i++)permutation18[i]=0;
    for(unsigned i=0;i<committed_slots;i++){
        struct mc_ramfile *r=slot_record18(i);if(!r->used)continue;
        unsigned k=index18(r->name);
        while(permutation18[k])k=(k+1)%(MC_FILES*2);
        permutation18[k]=i+1;
    }
}
static struct mc_ramfile *find_record18(const char *path){
    unsigned k=index18(path);
    while(permutation18[k]){
        struct mc_ramfile *r=slot_record18(permutation18[k]-1);
        if(str_eq(path,r->name))return r;
        k=(k+1)%(MC_FILES*2);
    }
    return 0;
}
static int continuation18(const char *name){
    char base[MC_NAME];unsigned j=0;
    while(name[j]){base[j]=name[j];j++;}
    if(j<5||name[j-4]!='.')return 0;
    unsigned a=0;for(unsigned i=j-3;i<j;i++){
        if(name[i]<'0'||name[i]>'9')return 0;
        a=a*10+name[i]-'0';
    }
    if(!a)return 0;
    base[j-4]=0;
    char path[MC_NAME];if(!mc_blob_name(path,base,a-1))return 0;
    struct mc_ramfile *prev=find_record18(path);return prev&&prev->length==MC_DATA;
}
static int open_point18(unsigned slot,unsigned gen){
    unsigned last=committed_slots,sectors=active_sectors;
    int ok=slot<3&&gen&&check_point17(slot)&&get32(diskbuf+4)==gen;
    unsigned n=committed_slots;
    if(ok)index_slot18();
    committed_slots=last;active_sectors=sectors;
    return ok?(int)n:-1;
}
/* The selected checkpoint is validated on entry and again on copy. */
int versions18(unsigned slot,unsigned gen){
    int n=open_point18(slot,gen),count=0;
    if(n<0)return -1;
    for(int i=0;i<n;i++){
        struct mc_ramfile *r=slot_record18(i);
        if(!r->used||continuation18(r->name))continue;
        struct history18 *item=compare18+count++;
        for(unsigned j=0;j<MC_NAME;j++)item->name[j]=r->name[j];
        item->status=ram_index(r->name)<0?2:0;item->bytes=0;
        char part[MC_NAME];unsigned k=0;
        while(k<1000&&mc_blob_name(part,r->name,k++)){
            struct mc_ramfile *p=find_record18(part);if(!p)break;
            item->bytes+=p->length;
            if(!item->status){
                int id=ram_index(part);
                if(id<0||p->binary!=ramfiles[id].binary||p->length!=ramfiles[id].length)item->status=1;
                else for(unsigned j=0;j<p->length;j++)if(p->data[j]!=ramfiles[id].data[j]){item->status=1;break;}
            }
            if(p->length<MC_DATA)break;
        }
        if(!item->status&&mc_blob_size(r->name)!=(int)item->bytes)item->status=1;
    }
    return count;
}
/* Reserve every needed destination and validate every name before
   copying any bytes. Use the validated X7 buffer for staged data so that
   file recovery needs no additional multi-megabyte scratch allocation. */
int recover_file18(unsigned slot,unsigned gen,const char *name,char *out){
    if(open_point18(slot,gen)<0)return 0;
    struct mc_ramfile *r=find_record18(name);if(!r||continuation18(name))return 0;
    unsigned selected[1000],dest[1000],count=0,free=0;
    char part[MC_NAME];
    for(unsigned k=0;k<1000&&mc_blob_name(part,name,k);k++){
        struct mc_ramfile *p=find_record18(part);if(!p)break;
        selected[count++]=((uint8_t *)p-diskbuf-16)/sizeof *p;
        if(p->length<MC_DATA)break;
    }
    if(!count)return 0;
    for(unsigned i=0;i<MC_FILES&&free<count;i++)if(!ramfiles[i].used)dest[free++]=i;
    if(free<count)return 0;
    unsigned extra=slot_record18(selected[count-1])->length==MC_DATA&&count<1000;
    const char *leaf=name;for(const char *v=name;*v;v++)if(*v=='/')leaf=v+1;
    unsigned length=0;while(leaf[length])length++;
    if(length>43)leaf+=length-43;
    for(unsigned trial=1;trial<=4096;trial++){
        char base[]="recovered/0000-";unsigned w=trial;
        for(int j=13;j>=10;j--){base[j]='0'+w%10;w/=10;}
        unsigned j=0;while(base[j]){out[j]=base[j];j++;}
        for(unsigned k=0;leaf[k];k++)out[j++]=leaf[k];
        out[j]=0;
        char tab[MC_NAME];int collision=0;
        for(unsigned k=0;k<count+extra;k++){
            if(!mc_blob_name(part,out,k)||ram_index(part)>=0){collision=1;break;}
            for(unsigned t=0;t<16;t++)if(lite_find16(t,tab,0,0)&&str_eq(tab,part)){collision=1;break;}
            if(collision)break;
        }
        if(collision)continue;
        for(unsigned k=0;k<count;k++){
            struct mc_ramfile *target=&ramfiles[dest[k]];
            *target=*slot_record18(selected[k]);
            for(unsigned n=0;n<MC_NAME;n++)target->name[n]=0;
            mc_blob_name(target->name,out,k);
        }
        return 1;
    }
    return 0;
}
