/* One indexed buffer per frame, allocated as required. Each node stores
   signed bytes, signed shorts, words, or no data for a silent node.
   Addresses are byte offsets in the high bits and element sizes in the
   low three bits. Lookup time does not grow with the age of a sample. */
struct sample19 {
    unsigned cap,tick,node[M11_NODES];
    Wire link[M13_WIRES];
    uint8_t payload[];
};
static struct sample19 *trace[M11_SAMPLES];
static unsigned bytes19,head,samples,marked;
static Chip baseline;
unsigned m14_bytes(void){return bytes19;}
/* The kernel reserves a private, page-aligned arena before handing
   the remaining pages to applications. Keep complete frames only.
   Logical offsets increase across physical wrap and reset on rewind.
   The latest sample is the live chip, so samples-1 frames use the pool. */
static uint8_t *arena19;
/* CSV export and Studio share this independent scratch region. Never
   borrow private app pages and never overwrite retained trace frames. */
char *trace_scratch19;
enum { M14_SCRATCH = (M11_WORDS*30+64+4095)&~4095 };
static unsigned span19;
static uint64_t cursor19,position19[M11_SAMPLES];
unsigned trace_bind19(void *base,uint64_t available){
    trace_scratch19=base;arena19=(uint8_t *)base+M14_SCRATCH;
    span19=available>=(256ull<<20)?64u<<20:available>=(192ull<<20)?32u<<20:4u<<20;
    return M14_SCRATCH+span19;
}
static void clear_trace19(void){
    head=bytes19=0;samples=1;cursor19=0;
}
static struct sample19 *frame19(unsigned cap){
    if(!arena19||cap>span19)return 0;
    unsigned at=cursor19%span19;
    if(at+cap>span19){cursor19+=span19-at;at=0;}
    while(samples>1){
        unsigned tail=(head+M11_SAMPLES-(samples-1))%M11_SAMPLES;
        if(samples<M11_SAMPLES && cursor19+cap-position19[tail]<=span19)break;
        bytes19-=trace[tail]->cap;samples--;
    }
    position19[head]=cursor19;cursor19+=cap;
    struct sample19 *s=trace[head]=(struct sample19 *)(arena19+at);
    s->cap=cap;bytes19+=cap;
    return s;
}
static void restore19(const struct sample19 *s);
static void rewind_trace19(unsigned count){
    while(count--){
        head=(head+M11_SAMPLES-1)%M11_SAMPLES;
        bytes19-=trace[head]->cap;cursor19=position19[head];samples--;
    }
    restore19(trace[head]);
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
    struct sample19 *s=frame19(cap);
    if(!s){clear_trace19();return;}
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
