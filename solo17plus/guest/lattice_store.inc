/* RGB triples plus stage statistics and settings. 8^3 and 12^3 use a
 * single RAMFS file. Preflight all names and storage before any writes.
 * The old[] staging area is idle outside the transformation routines. */
enum { L_HEADER=184 };
static void pack32(uint8_t *b,uint32_t v) {
    for(unsigned i=0;i<4;i++)b[i]=(uint8_t)(v>>(i*8));
}
static uint32_t unpack32(const uint8_t *b) {
    uint32_t v=0;
    for(unsigned i=0;i<4;i++)v|=(uint32_t)b[i]<<(i*8);
    return v;
}
static uint32_t file_check(const uint8_t *b,unsigned size) {
    uint32_t hash=2166136261u;
    for(unsigned i=8;i<size;i++)hash=(hash^b[i])*16777619u;
    return hash;
}
static int chunk_name(char *out,const char *base,unsigned part) {
    unsigned i=0;
    while(*base){
        if(i>=MC_NAME-4)return 0;
        out[i++]=*base++;
    }
    if(part) { out[i++]='.';out[i++]='0'+part/10;out[i++]='0'+part%10; }
    out[i]=0;
    return ram_path(out);
}
static void save_cube(const Frame *f,const char *name) {
    uint8_t *b=(uint8_t*)old;
    const HexState *s=&f->s;
    unsigned size=L_HEADER+s->count*3;
    unsigned free=0, parts=(size+MC_DATA-1)/MC_DATA;
    char path[MC_NAME];
    for(unsigned i=0;i<MC_FILES;i++)free+=!ramfiles[i].used;
    if(parts>free) {
        num("File slots needed ",parts);num(", free ",free);nl();return;
    }
    for(unsigned j=0;j<parts;j++) {
        if(!chunk_name(path,name,j)){print("Use a short RAM file name\n");return;}
        if(ram_index(path)>=0){print("Name in use. Pick another.\n");return;}
    }
    memset(b,0,L_HEADER);
    memcpy(b,"MCX1",4);
    b[8]=s->dimension;
    b[9]=s->flags&1;
    for(unsigned j=0;j<4;j++)b[10+j]=f->param[j];
    pack32(b+16,f->cursor);
    pack32(b+20,s->checksum);
    pack32(b+24,(uint32_t)s->tick);
    pack32(b+28,(uint32_t)(s->tick>>32));
    for(unsigned j=0;j<17;j++){
        pack32(b+32+j*4,s->stages[j]);
        pack32(b+100+j*4,s->stage_changes[j]);
    }
    for(unsigned i=0;i<s->count;i++){
        unsigned o=L_HEADER+3*i,v=s->cells[i];
        b[o]=v>>16;b[o+1]=v>>8;b[o+2]=v;
    }
    pack32(b+4,file_check(b,size));
    for(unsigned j=0;j<parts;j++) {
        chunk_name(path,name,j);
        unsigned left=size-j*MC_DATA;
        if(!ram_binary(path,b+j*MC_DATA,left>MC_DATA?MC_DATA:left)){
            for(unsigned k=0;k<j;k++){
                chunk_name(path,name,k);
                int id=ram_index(path);
                if(id>=0)memset(&ramfiles[id],0,sizeof ramfiles[id]);
            }
            print("Write failed\n");return;
        }
    }
    print("Saved ");print(name);num("  Parts ",parts);nl();
    print("Use shell save for disk\n");
}
static int load_cube(Project *p,const char *name) {
    uint8_t *b=(uint8_t*)old;
    unsigned size=L_HEADER;
    char path[MC_NAME];
    for(unsigned j=0;j*MC_DATA<size;j++){
        if(!chunk_name(path,name,j))return 0;
        int idx=ram_index(path);
        if(idx<0||!ramfiles[idx].binary)return 0;
        struct mc_ramfile *file=&ramfiles[idx];
        if(!j){
            unsigned n=(uint8_t)file->data[8];
            if(file->length<L_HEADER||!side_ok(n))return 0;
            size=L_HEADER+n*n*n*3;
        }
        unsigned left=size-j*MC_DATA;
        if(file->length!=(left>MC_DATA?MC_DATA:left))return 0;
        memcpy(b+j*MC_DATA,file->data,file->length);
    }
    if(unpack32(b)!=0x3158434d||unpack32(b+4)!=file_check(b,size)||b[9]>1)return 0;
    fresh(&trial,b[8]);
    HexState *s=&trial.s;
    for(unsigned j=0;j<4;j++) {
        if(b[10+j]>100)return 0;
        trial.param[j]=b[10+j];
    }
    trial.cursor=unpack32(b+16);
    if(trial.cursor>=s->count)return 0;
    s->tick=unpack32(b+24)|((uint64_t)unpack32(b+28)<<32);
    s->flags=b[9];
    for(unsigned i=0;i<17;i++) {
        s->stages[i]=unpack32(b+32+i*4);
        s->stage_changes[i]=unpack32(b+100+i*4);
        if(s->stages[i]>MASK||s->stage_changes[i]>s->count)return 0;
    }
    for(unsigned i=0;i<s->count;i++){
        unsigned o=L_HEADER+3*i;
        s->cells[i]=(b[o]<<16)|(b[o+1]<<8)|b[o+2];
    }
    s->checksum=fold(s);
    if(s->checksum!=unpack32(b+20))return 0;
    before(p);
    p->view=trial;
    return 1;
}

/* Terminal Pro's byte buffer is distinct from all three cell memories. */
static unsigned tp_index;
#include "blob.h"
static struct {
    uint8_t data[MC_DATA],original[MC_DATA];
    unsigned size;
} bytes;
enum {TP_BANKS=2, TP_BYTECAP=1048576};
typedef struct {unsigned owner;uint8_t data[TP_BYTECAP],initial[TP_BYTECAP];} TpBank;
static TpBank tp_banks[TP_BANKS];
static unsigned tp_offset[8];
static TpBank *tp_bank(unsigned tab){
    for(int i=0;i<TP_BANKS;i++)if(tp_banks[i].owner==tab+1)return tp_banks+i;
    return 0;
}
static void tp_release(unsigned tab){
    TpBank *b=tp_bank(tab);if(b)b->owner=0;
    tp_offset[tab]=0;
}
static uint8_t *tp_bytes(int original){
    TpBank *b=tp_bank(tp_index);
    if(b&&bytes.size>MC_DATA)return original?b->initial:b->data;
    return original?bytes.original:bytes.data;
}
static int tp_binary_open(const char *name,unsigned len){
    if(!len||len>TP_BYTECAP)return 0;
    if(len>MC_DATA&&!tp_bank(tp_index)){
        for(int i=0;i<TP_BANKS;i++)if(!tp_banks[i].owner){tp_banks[i].owner=tp_index+1;break;}
        if(!tp_bank(tp_index)){print("Two large buffers open. Close one first.\n");return 1;}
    }
    if(len<=MC_DATA)tp_release(tp_index);
    bytes.size=len;
    uint8_t *dst=tp_bytes(0);
    if(name){
        if(mc_blob_read(name,dst,len)!=(int)len){bytes.size=0;tp_release(tp_index);return 0;}
    }else memset(dst,0,len);
    memcpy(tp_bytes(1),dst,len);tp_offset[tp_index]=0;
    num("Buffer bytes ",len);nl();return 1;
}
static int byte_edit(const char *address_s,const char *value_s) {
    unsigned i,v;
    if(!bytes.size||!address(address_s,bytes.size,&i)||!parse(value_s,16,255,&v))return 0;
    tp_bytes(0)[i]=v;tp_offset[tp_index]=i;
    num("Byte ",i);print(" = ");digits(v,2);nl();
    return 1;
}
static int binary(Project *p,char **v,unsigned n) {
    unsigned i=0,k=16;
    if(n==2&&str_eq(v[0],"open")) {
        if(str_eq(v[1],"sample.bin")) {
            tp_release(tp_index);bytes.size=256;
            for(unsigned j=0;j<256;j++)bytes.data[j]=j;
        } else {
            int len=mc_blob_size(v[1]);
            return len>0&&tp_binary_open(v[1],len);
        }
        memcpy(bytes.original,bytes.data,bytes.size);
        num("Buffer bytes ",bytes.size);nl();return 1;
    }
    if(n==2&&str_eq(v[0],"new")&&parse(v[1],10,TP_BYTECAP,&k))return tp_binary_open(0,k);
    uint8_t *live=tp_bytes(0),*original=tp_bytes(1);
    if(!n||!bytes.size)return 0;
    if(str_eq(v[0],"edit")&&n==3)return byte_edit(v[1],v[2]);
    if(str_eq(v[0],"close")&&n==1){tp_release(tp_index);bytes.size=0;print("Buffer closed\n");return 1;}
    if(str_eq(v[0],"write")&&n==2) {
        if(mc_blob_write(v[1],live,bytes.size)==(int)bytes.size)print("Saved a new binary\n");
        return 1;
    }
    if(n==1&&str_eq(v[0],"reset")){memcpy(live,original,bytes.size);print("Edits reverted\n");return 1;}
    if(n==1&&str_eq(v[0],"commit")){memcpy(original,live,bytes.size);print("New comparison baseline\n");return 1;}
    if(n==4&&(str_eq(v[0],"fill")||str_eq(v[0],"xor"))){
        unsigned v8;
        if(!address(v[1],bytes.size,&i)||!parse(v[2],10,bytes.size-i,&k)||!k||!parse(v[3],16,255,&v8))return 0;
        tp_offset[tp_index]=i;
        int fill=str_eq(v[0],"fill");
        for(unsigned j=i;j<i+k;j++)live[j]=fill?v8:(live[j]^v8);
        num("Edited bytes ",k);nl();return 1;
    }
    if((n==2||n==3)&&str_eq(v[0],"find")){
        unsigned x;
        if(!parse(v[1],16,255,&x)||(n==3&&!address(v[2],bytes.size,&i)))return 0;
        for(;i<bytes.size;i++)if(live[i]==x){tp_offset[tp_index]=i;num("Found at ",i);nl();return 1;}
        print("No match\n");return 1;
    }
    if(str_eq(v[0],"show")&&n<=3) {
        if(n>=2&&!address(v[1],bytes.size,&i))return 0;
        if(n==3&&(!parse(v[2],10,128,&k)||!k))return 0;
        tp_offset[tp_index]=i;
        for(unsigned j=0;j<k&&i<bytes.size;j++,i++){
            if(j&&!(j%8))nl();
            digits(live[i],2);putc(' ');
        }
        nl();return 1;
    }
    if(str_eq(v[0],"diff")&&n==1) {
        unsigned count=0;
        for(unsigned j=0;j<bytes.size;j++)if(live[j]!=original[j]&&count++<16){
            digits(j,6);print("  ");digits(original[j],2);print(" -> ");digits(live[j],2);nl();
        }
        num("Different bytes ",count);nl();return 1;
    }
    if(n==3&&address(v[1],bytes.size,&i)&&i+2<bytes.size&&address(v[2],p->view.s.count,&k)){
        if(str_eq(v[0],"tocell")) {
            before(p);
            hex_set_cell(&p->view.s,k,(live[i]<<16)|(live[i+1]<<8)|live[i+2]);
            p->view.cursor=k;inspect(&p->view);return 1;
        }
        if(str_eq(v[0],"fromcell")) {
            unsigned c=p->view.s.cells[k];
            live[i]=c>>16;live[i+1]=c>>8;live[i+2]=c;
            print("Three bytes copied\n");return 1;
        }
    }
    return 0;
}
