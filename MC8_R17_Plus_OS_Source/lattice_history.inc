/* The archive shares a byte budget, so small grids keep long histories.
 * Named checkpoints are protected. Time series and edits are evicted first. */
#include "codec.h"
enum { L_UNDO=1,L_REDO,L_CHECK,L_FILM,L_LIMIT=740 };
static struct spool {
    unsigned start,size,serial,period,raw_size,crc;
    unsigned char owner,kind,filter;
    char name[41],created[41],metrics[256];
    unsigned steps;
} archive[L_LIMIT];
static uint8_t bank[5632*1024];
static unsigned used_bank,entries,next_id;
static struct control {
    int yaw,pitch,zoom,mode,spin;
    unsigned recording,play,period,position,page;
    uint64_t drawn,start_tick;
} ctl[LS_COUNT];
static unsigned count_kind(unsigned a,unsigned kind) {
    unsigned n=0;
    for(unsigned i=0;i<entries;i++)n+=archive[i].owner==a&&archive[i].kind==kind;
    return n;
}
static int search_record(unsigned a,unsigned kind,int reverse,const char *name,unsigned ordinal) {
    for(unsigned j=0;j<entries;j++){
        unsigned i=reverse?entries-1-j:j;
        struct spool *r=&archive[i];
        if(r->owner!=a||r->kind!=kind||(name&&!str_eq(name,r->name)))continue;
        if(!ordinal)return i;
        ordinal--;
    }
    return -1;
}
static void forget(unsigned n) {
    if(n>=entries)return;
    unsigned size=archive[n].size;
    used_bank-=size;
    for(unsigned i=archive[n].start;i<used_bank;i++)bank[i]=bank[i+size];
    --entries;
    for(unsigned i=n;i<entries;i++){archive[i]=archive[i+1];archive[i].start-=size;}
}
static void forget_kind(unsigned a,unsigned kind) {
    int i;
    while((i=search_record(a,kind,1,0,0))>=0)forget(i);
}
static unsigned frame_size(const Frame *f){
    return 3*f->s.count+sizeof *f-sizeof f->s.cells;
}
static void store_record(const Frame *f,uint8_t *dest) {
    const unsigned length=sizeof *f-sizeof f->s.cells;
    memcpy(dest,(const uint8_t*)f+sizeof f->s.cells,length);
    dest+=length;
    for(unsigned j=0;j<f->s.count;j++){
        unsigned c=f->s.cells[j];
        *dest++=c>>16;*dest++=c>>8;*dest++=c;
    }
}
/* Use two bounded buffers for all three lattice programs. Every entry is
 * self-contained. Evicting an older edit cannot break later undo or redo.
 * Frame serialization used by native files stays byte-for-byte unchanged. */
enum { HISTORY_MAX=sizeof(Frame)-sizeof(((Frame *)0)->s.cells)+3*MAX_CELLS+GRAPH_MAX };
/* A digest is made from an emitted or imported document. Its canonical
   JSON is never live while a frame is being encoded or decoded. */
static union {
    char canonical[6*1024*1024];
    struct {uint8_t plain[HISTORY_MAX],packed[HISTORY_MAX];} codec;
} history_workspace;
static void history_xor_index(uint8_t *p,unsigned n){
    for(unsigned i=0;i<n;i++,p+=3){
        uint32_t x=i*0x9E3779B9u;
        p[0]^=x>>16;p[1]^=x>>8;p[2]^=x;
    }
}
/* The initialization mask in hex_init hides repeating seed colours.
   Compare sparse samples with their predecessors before deciding to
   remove the mask. All RGB bytes are still encoded, including edits. */
static int history_seeded(const Frame *f){
    for(unsigned period=1;period<=32;period++){
        unsigned hits=0;
        for(unsigned j=0;j<16;j++){
            unsigned i=period+j*(f->s.count-period)/16;
            uint32_t delta=(i*0x9E3779B9u)^((i-period)*0x9E3779B9u);
            if((f->s.cells[i]^f->s.cells[i-period])==(delta&MASK))hits++;
        }
        if(hits>=12)return 1;
    }
    return 0;
}
_Static_assert(HISTORY_MAX*2<=HISTORY_RESERVE,"history undo reservation");
static int encode_history(struct spool *r,const Frame *f,const Network *g){
    unsigned dim=f->s.dimension;
    if(!side_ok(dim)||f->s.count!=dim*dim*dim||
       (g&&(g->dim!=dim||g->count>B_LIMIT||g->n>B_PAIRS)))return 0;
    uint8_t *plain=history_workspace.codec.plain,*packed=history_workspace.codec.packed;
    unsigned raw=frame_size(f)+graph_size(g);
    store_record(f,plain);
    store_network(g,plain+frame_size(f));
    r->raw_size=raw;r->crc=mc_crc32(plain,raw);
    r->filter=history_seeded(f);
    if(r->filter)history_xor_index(plain+frame_size(f)-3*f->s.count,f->s.count);
    int z=mc_deflate(plain,raw,packed,raw-1,MC_RAW);
    if(z<1){
        /* Keep incompressible frames at the old packed-RGB byte cost. */
        memcpy(packed,plain,raw);r->size=raw;
    }else r->size=(unsigned)z;
    return 1;
}
static void append_encoded(struct spool *r){
    r->start=used_bank;r->serial=++next_id;
    memcpy(bank+used_bank,history_workspace.codec.packed,r->size);
    used_bank+=r->size;archive[entries++]=*r;
}
static int read_record(int id,Frame *f) {
    if(id<0||(unsigned)id>=entries)return 0;
    const struct spool *r=&archive[id];
    const unsigned meta=sizeof *f-sizeof f->s.cells;
    if(!r->size||r->size>r->raw_size||r->raw_size>HISTORY_MAX||r->raw_size<meta||
       r->start>used_bank||r->size>used_bank-r->start)return 0;
    const uint8_t *src=bank+r->start;
    uint8_t *raw=history_workspace.codec.plain;
    if(r->size==r->raw_size)memcpy(raw,src,r->size);
    else if(mc_inflate(src,r->size,raw,r->raw_size,MC_RAW)!=(int)r->raw_size)return 0;
    if(r->filter>1)return 0;
    unsigned d,n;
    memcpy(&d,raw+(__builtin_offsetof(HexState,dimension)-sizeof f->s.cells),4);
    memcpy(&n,raw+(__builtin_offsetof(HexState,count)-sizeof f->s.cells),4);
    if(!side_ok(d)||n!=d*d*d||r->raw_size<meta+3*n)return 0;
    if(r->filter)history_xor_index(raw+meta,n);
    if(mc_crc32(raw,r->raw_size)!=r->crc)return 0;
    unsigned off=meta+3*n;
    if(r->raw_size>off){
        if(r->owner==LS_TERMINAL||!restore_network(&incoming_network,raw+off,r->raw_size-off,d))return 0;
    }else if(r->owner!=LS_TERMINAL&&r->kind)return 0;
    /* No writes to the destination frame before decoding and checking the
       whole record. A corrupt playback entry stops without changing it. */
    memcpy((uint8_t*)f+sizeof f->s.cells,raw,meta);
    src=raw+meta;
    for(unsigned i=0;i<n;i++,src+=3)f->s.cells[i]=(src[0]<<16)|(src[1]<<8)|src[2];
    memset(f->s.cells+n,0,sizeof(f->s.cells)-4*n);
    return 1;
}
/* read_record has already decoded the corresponding graph. Use it before
   reading a different record or mutating the archive. */
static Network *record_network(int id,const Frame *f){
    return archive[id].raw_size==frame_size(f)?0:&incoming_network;
}
static void apply_record_network(unsigned a,unsigned period){
    if(a!=LS_TERMINAL){
        commit_network(a);
        if(period)apps[a].period=period;
    }
}
static int remember(unsigned a,const Frame *f,unsigned kind,const char *name) {
    Network *g=live_network(a,f->s.dimension);
    unsigned len=0;
    struct spool encoded={.owner=a,.kind=kind,.period=apps[a].period};
    if(name){
        while(name[len])if(++len>=sizeof archive[0].name)return 0;
        if(search_record(a,kind,0,name,0)>=0)return 0;
    }
    if(!encode_history(&encoded,f,g))return 0;
    unsigned size=encoded.size;
    if(kind==L_CHECK) {
        if(count_kind(a,kind)>=24)return 0;
        unsigned protected=size+HISTORY_RESERVE;
        for(unsigned i=0;i<entries;i++)if(archive[i].kind==L_CHECK)protected+=archive[i].size;
        if(protected>sizeof bank)return 0;
    }
    unsigned cap=kind==L_FILM?250:48;
    if(count_kind(a,kind)>=cap)forget(search_record(a,kind,0,0,0));
    while(entries>=L_LIMIT||size+used_bank>sizeof bank){
        unsigned victim=0;
        while(victim<entries&&archive[victim].kind==L_CHECK)victim++;
        if(victim==entries)return 0;
        forget(victim);
    }
    if(name)memcpy(encoded.name,name,len+1);
    if(kind==L_CHECK)lab_iso(encoded.created,lab_ms());
    append_encoded(&encoded);
    return 1;
}
static void record_edit(Project *p) {
    unsigned a=p-apps;
    if(a>=LS_COUNT||!p->view.s.count)return;
    ctl[a].play=0;
    forget_kind(a,L_REDO);
    remember(a,&p->view,L_UNDO,0);
}
static void record_tick(Project *p){
    unsigned a=p-apps;
    if(a<LS_COUNT&&ctl[a].recording)remember(a,&p->view,L_FILM,0);
}
static void travel(unsigned a,unsigned kind){
    Project *p=&apps[a];
    int i=search_record(a,kind,1,0,0);
    if(i<0){print("No matching history\n");return;}
    if(!read_record(i,&trial)){print("Damaged frame. No changes\n");return;}
    unsigned period=archive[i].period;
    interrupt_batch(a);
    forget(i);
    remember(a,&p->view,kind==L_UNDO?L_REDO:L_UNDO,0);
    p->running=0;ctl[a].play=0;
    p->view=trial;apply_record_network(a,period);status(p);
}
static void checkpoint_list(unsigned a) {
    for(unsigned i=0;i<entries;i++)if(archive[i].owner==a&&archive[i].kind==L_CHECK){
        print(archive[i].name);num("  bytes ",archive[i].size);nl();
    }
    num("Named frames ",count_kind(a,L_CHECK));nl();
}
static int history_command(unsigned a,char **v,unsigned n) {
    Project *p=&apps[a];struct control *c=&ctl[a];
    if(n==2&&str_eq(v[0],"history")&&str_eq(v[1],"stats")){
        unsigned raw=0,actual=0,packed=0,files=0;
        for(unsigned i=0;i<entries;i++)if(archive[i].owner==a){
            struct spool *r=archive+i;
            raw+=r->raw_size;actual+=r->size;packed+=r->raw_size>r->size;files++;
        }
        num("Compressed ",packed);num(" / ",files);num("   Raw bytes ",raw);
        num("\nStored bytes ",actual);num("   Saved bytes ",raw-actual);nl();return 1;
    }
    if(n==1&&str_eq(v[0],"history")){
        num("Undo ",count_kind(a,L_UNDO));num("  Redo ",count_kind(a,L_REDO));
        num("\nFrames ",count_kind(a,L_FILM));num("  Named ",count_kind(a,L_CHECK));
        num("\nShared archive KiB ",used_bank>>10);print("/5632\n");return 1;
    }
    if(n==1&&(str_eq(v[0],"undo")||str_eq(v[0],"redo"))){
        travel(a,str_eq(v[0],"undo")?L_UNDO:L_REDO);return 1;
    }
    if(str_eq(v[0],"checkpoint")||str_eq(v[0],"project")){
        if(n==1||(n==2&&str_eq(v[1],"list")))checkpoint_list(a);
        else if(n==3&&str_eq(v[1],"save")){
            if(remember(a,&p->view,L_CHECK,v[2]))print("Named frame saved in memory\n");
            else print("Name taken, too long or full\n");
        }else if(n==3&&(str_eq(v[1],"load")||str_eq(v[1],"drop"))){
            int i=search_record(a,L_CHECK,0,v[2],0);
            if(i<0)print("Named frame unavailable\n");
            else if(str_eq(v[1],"drop")){forget(i);print("Removed in-memory frame\n");}
            else {
                unsigned period=archive[i].period;
                if(!read_record(i,&trial)){print("Damaged checkpoint\n");return 1;}
                before(p);
                p->view=trial;apply_record_network(a,period);status(p);
            }
        }else print("checkpoint save|load|drop NAME\n");
        return 1;
    }
    if(n<=2&&str_eq(v[0],"record")){
        if(n==1||str_eq(v[1],"start")){
            c->recording=1; c->play=0;
            remember(a,&p->view,L_FILM,0);
        }else if(str_eq(v[1],"stop"))c->recording=0;
        else if(str_eq(v[1],"clear")){c->recording=c->play=0;forget_kind(a,L_FILM);}
        else {print("record start|stop|clear\n");return 1;}
        num(c->recording?"Recording. Frames ":"Paused. Frames ",count_kind(a,L_FILM));nl();return 1;
    }
    if(n<=2&&str_eq(v[0],"play")){
        unsigned period=400;
        if(n==2&&str_eq(v[1],"stop")){c->play=0;print("Playback stopped\n");return 1;}
        if(n==2&&(!parse(v[1],10,5000,&period)||period<100))print("Use play 100..5000 ms\n");
        else if(!count_kind(a,L_FILM))print("Use record start first\n");
        else{before(p);c->recording=0;c->play=1;c->period=(period+9)/10;c->position=0;
            c->start_tick=timer_ticks;print("Playback. Undo to return\n");}
        return 1;
    }
    if(n==2&&str_eq(v[0],"frame")){
        unsigned idx;
        int i;
        if(!parse(v[1],10,250,&idx)||!idx||!read_record(i=search_record(a,L_FILM,0,0,idx-1),&trial)){
            print("Use frame 1 through last\n");return 1;
        }
        unsigned period=archive[i].period;
        before(p);p->view=trial;
        apply_record_network(a,period);status(p);return 1;
    }
    return 0;
}
static int history_update(unsigned a,uint64_t ticks) {
    struct control *c=&ctl[a];int changed=0;
    if(c->spin&&ticks-c->drawn>=10){
        c->yaw=(c->yaw+3)%360;c->drawn=ticks;changed=1;
    }
    if(c->play&&ticks-c->start_tick>=c->period){
        int i=search_record(a,L_FILM,0,0,c->position++);
        if(!read_record(i,&apps[a].view))c->play=0;
        else {
            apply_record_network(a,archive[i].period);
            c->start_tick=ticks;changed=1;
        }
    }
    return changed;
}
