/* One indexed buffer per frame, allocated as required. Each node stores
   signed bytes, signed shorts, words, or no data for a silent node.
   Addresses are byte offsets in the high bits and element sizes in the
   low three bits. Lookup time does not grow with the age of a sample. */
#ifdef MC8_SOLO13
extern void *vm_trace_alloc19(unsigned);
extern void vm_trace_free19(void *);
#else
extern void *malloc(__SIZE_TYPE__);
extern void free(void *);
#define vm_trace_alloc19 malloc
#define vm_trace_free19 free
#endif
struct sample19 {
    unsigned cap,tick,node[M11_NODES];
    Wire link[M13_WIRES];
    uint8_t payload[];
};
static struct sample19 *trace[M11_SAMPLES];
static unsigned bytes19,head,samples,marked;
static Chip baseline;
unsigned m14_bytes(void){return bytes19;}
static void release19(unsigned index){
    if(!trace[index])return;
    bytes19-=trace[index]->cap;
    vm_trace_free19(trace[index]);trace[index]=0;
}
static void clear_trace19(void){
    for(unsigned i=0;i<M11_SAMPLES;i++)release19(i);
    head=0;samples=1;
}
static void record19(void){
    unsigned off[M11_NODES],n=0;
    for(unsigned i=0;i<M11_NODES;i++){
        unsigned large=0,any=0;
        for(unsigned j=0;j<M11_COMPONENTS;j++){
            int v=live.words[i*M11_COMPONENTS+j];
            any|=(unsigned)v;large|=(unsigned)(v^(v>>31));
        }
        unsigned size=!any?0:large<128?1:large<32768?2:4;
        off[i]=n|size;n+=size*M11_COMPONENTS;
    }
    unsigned cap=(n+sizeof(struct sample19)+4095u)&~4095u;
    struct sample19 *s=trace[head];
    if(!s||s->cap<cap||s->cap>cap*2){
        release19(head);
        s=trace[head]=vm_trace_alloc19(cap);
        if(!s){clear_trace19();return;}
        s->cap=cap;bytes19+=cap;
    }
    s->tick=live.tick;
    for(unsigned k=0;k<M13_WIRES;k++)s->link[k]=live.link[k];
    for(unsigned i=0;i<M11_NODES;i++){
        unsigned pos=s->node[i]=off[i];
        unsigned size=pos&7;
        if(!size)continue;
        uint8_t *p=s->payload+(pos&~7u);
        for(unsigned j=0;j<M11_COMPONENTS;j++){
            unsigned v=live.words[i*M11_COMPONENTS+j];
            for(unsigned k=0;k<size;k++)*p++=v>>(k*8);
        }
    }
    head=(head+1)%M11_SAMPLES;
    if(samples<M11_SAMPLES)samples++;
}
static int read19(const struct sample19 *s,unsigned a){
    unsigned pos=s->node[a/M11_COMPONENTS],size=pos&7;
    if(!size)return 0;
    const uint8_t *p=s->payload+(pos&~7u)+(a%M11_COMPONENTS)*size;
    unsigned v=0;
    for(unsigned j=0;j<size;j++)v|=(unsigned)p[j]<<(j*8);
    return (int32_t)(v<<(32-size*8))>>(32-size*8);
}
static void restore19(const struct sample19 *s){
    live.tick=s->tick;
    for(unsigned k=0;k<M13_WIRES;k++)live.link[k]=s->link[k];
    for(unsigned a=0;a<M11_WORDS;a++)live.words[a]=read19(s,a);
}
