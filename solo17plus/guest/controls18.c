#include "kernel.h"
#include "controls18.h"
#include "storage.h"
#include "native.h"
#include "video.h"
#include "desktop.h"
#include "../machine.h"
void *memcpy(void *,const void *,size_t);
static const char profile18[]="sys18/options.bin";
struct option18 ui18={{'H','X','1','8'},{"Personal","Workshop","Media"},{{0}},0,0,0,0,0,0,0,0};
static int valid18(struct option18 *p){
    if(p->magic[0]!='H'||p->magic[1]!='X'||p->magic[2]!='1'||p->magic[3]!='8')return 0;
    for(int i=0;i<3;i++){
        if(p->folder[i][47]||(p->folder[i][0]&&!ram_path(p->folder[i])))return 0;
        if(!p->desk[i][0]||p->desk[i][16])return 0;
        for(int j=0;p->desk[i][j];j++)if(p->desk[i][j]<32||p->desk[i][j]>126)return 0;
    }
    return p->light<=1&&p->wide<=1&&p->still<=1&&p->bar<=2&&p->screen<4&&p->memory<3&&p->space<4&&p->interval<4;
}
int persist18(void){
    int id=ram_index(profile18);
    if(id<0)return ram_binary(profile18,(const uint8_t*)&ui18,sizeof ui18);
    struct mc_ramfile *r=ramfiles+id;
    if(!r->binary||r->length!=sizeof ui18||!valid18((void*)r->data))return 0;
    memcpy(r->data,&ui18,sizeof ui18);return 1;
}
unsigned used18(void){
    unsigned used=0;for(unsigned i=0;i<MC_FILES;i++)used+=!!ramfiles[i].used;
    return used;
}
extern uint64_t next_page,end_page,chosen_region_bytes;
int pool18(unsigned n){
    if(n>=3)return 0;
    unsigned mb=n==0?640:n==1?128:320;
    uint64_t top=BOOT_LIMIT+((uint64_t)mb<<20);
    if(next_page>top)return 0;
    end_page=top;chosen_region_bytes=end_page-(BOOT_LIMIT+FRAME_ALLOC18);usable_kib=mb*1024;
    ui18.memory=n;return 1;
}
void render_size18(unsigned n){
    if(n>3)return;
    unsigned w=n==1?1280:n==2?1440:n==3?1920:1024,h=n==1?800:n==2?900:n==3?1080:768;
    struct info64 m={.magic=EFI_MAGIC,.screen=0xe0000000,.width=w,.height=h,.bits=32,
        .pitch=w*4,.shift={16,8,0},.size={8,8,8},.count=1,.region={{BOOT_LIMIT,DIRECT_LIMIT-BOOT_LIMIT}}};
    if(!video_valid(&m))return;
    video_attach(&m,vm_ram(),vm_scanout());vm_size18(w,h);
    mouse_w=w;mouse_h=h;if(mx>=(int)w)mx=w-1;if(my>=(int)h)my=h-1;
    ui18.screen=n;
}
void start18(void){
    int i=ram_index(profile18);
    if(i>=0&&ramfiles[i].binary&&ramfiles[i].length==sizeof ui18&&valid18((void*)ramfiles[i].data)){
        memcpy(&ui18,ramfiles[i].data,sizeof ui18);
        pool18(ui18.memory);
        if(used18()<=(MC_FILES>>ui18.space))quota_set18(MC_FILES>>ui18.space);
        else ui18.space=0;
        if(ui18.screen)render_size18(ui18.screen);
    }
}
