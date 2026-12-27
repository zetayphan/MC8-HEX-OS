/* Studio server.py pair bonds and optional weighted network. Vertex
 * indices fit in 15 bits. A separate chain per lower endpoint makes a
 * round-robin scan linear on nearest-neighbor graphs. */
enum { B_LIMIT=98304,B_PAIRS=4096 };
typedef struct {uint16_t left,right;unsigned strength,age,next;} Link;
typedef struct {uint16_t left,right;unsigned x,y,u,v;} Paired;
/* Plot samples belong to their frame. Pack only occupied entries into
   the same CRC-checked archive record as the graph and voxel data. */
typedef struct { uint64_t tick; unsigned value,mean; } StudioPoint;
typedef struct {
    uint64_t steps,errors;
    unsigned count,file_size,changes[3],bond,threshold,strength,enabled;
    char filename[513];
    StudioPoint points[500];
} StudioTimeline;
typedef struct {
    Link edges[B_LIMIT];
    unsigned head[MAX_CELLS];
    Paired pairs[B_PAIRS];
    unsigned dim,count,n,enabled,automatic,threshold,budget,cursor,added,removed,changed;
    StudioTimeline plot;
} Network;
static Network incoming_network;
#ifdef MC8_R11
static Network studio_net11,lab_net11;
#define NETWORK_AT(i) (*((i)?&lab_net11:&studio_net11))
#else
static Network networks[2];
#define NETWORK_AT(i) networks[i]
#endif
static void clear_graph(Network *g,unsigned d){
    memset(g->head,0,sizeof g->head);
    g->dim=d;g->count=g->n=g->automatic=g->enabled=g->cursor=g->added=g->removed=g->changed=0;
    g->threshold=76;g->budget=1200;
    memset(&g->plot,0,__builtin_offsetof(StudioTimeline,points));
    g->plot.strength=48;g->plot.threshold=25;
}
static unsigned graph_capacity(Network *g){return 3*g->dim*g->dim*(g->dim-1);}
static unsigned *link_ptr(Network *g,unsigned l,unsigned r){
    unsigned *idx=&g->head[l];
    while(*idx){
        Link *e=&g->edges[*idx-1];
        if(e->right==r)break;
        idx=&e->next;
    }
    return idx;
}
static int add_link(Network *g,unsigned l,unsigned r,unsigned strength,unsigned age){
    if(l>r){unsigned t=l;l=r;r=t;}
    unsigned *ptr=link_ptr(g,l,r);
    if(*ptr){Link *e=&g->edges[*ptr-1];e->strength=strength;e->age=age;return 1;}
    if(g->count>=graph_capacity(g)||g->count>=B_LIMIT)return 0;
    g->edges[g->count]=(Link){l,r,strength,age,0};*ptr=++g->count;
    return 1;
}
static void drop_link(Network *g,unsigned l,unsigned r){
    if(l>r){unsigned t=l;l=r;r=t;}
    unsigned *ptr=link_ptr(g,l,r);
    if(!*ptr)return;
    unsigned i=*ptr-1;
    *ptr=g->edges[i].next;
    if(i!=--g->count){
        Link *tail=&g->edges[g->count];
        unsigned *other=link_ptr(g,tail->left,tail->right);
        *other=i+1;g->edges[i]=*tail;
    }
}
/* The archive records only active edges in traversal order. Skip the
 * entire adjacency index and regenerate it on restore. No file data is
 * copied here until the decoder has checked all indices and sizes. */
enum {
    GRAPH_HEADER=__builtin_offsetof(Network,plot)-__builtin_offsetof(Network,dim),
    GRAPH_MAX=GRAPH_HEADER+sizeof(StudioTimeline)+9*B_LIMIT+sizeof(Paired)*B_PAIRS,
    HISTORY_RESERVE=2*(GRAPH_MAX+3*MAX_CELLS+256)
};
static Network *live_network(unsigned app,unsigned dim){
    if(app==LS_TERMINAL)return 0;
    Network *g=&NETWORK_AT(app==LS_LAB);
    if(g->dim!=dim)clear_graph(g,dim);
    return g;
}
static void reset_network(unsigned app,unsigned dim){
    if(app!=LS_TERMINAL)clear_graph(&NETWORK_AT(app==LS_LAB),dim);
}
static void plot_point(Project *p,const unsigned *changes){
    if(p!=&apps[LS_STUDIO])return;
    HexState *s=&p->view.s;
    StudioTimeline *t=&live_network(LS_STUDIO,s->dimension)->plot;
    if(changes){memcpy(t->changes,changes,12);t->steps++;t->bond=0;}
    uint64_t total=0;
    for(unsigned i=0;i<s->count;i++)total+=s->cells[i];
    if(t->count==500){
        for(unsigned i=0;i<499;i++)t->points[i]=t->points[i+1];
        t->count--;
    }
    t->points[t->count++]=(StudioPoint){s->tick,s->checksum,total/s->count};
}
static unsigned plot_size(const Network *g){
    return __builtin_offsetof(StudioTimeline,points)+g->plot.count*sizeof(StudioPoint);
}
static unsigned graph_size(const Network *g){
    return g?GRAPH_HEADER+plot_size(g)+9*g->count+sizeof(Paired)*g->n:0;
}
/* Arrange endpoint differences, edge lengths, strengths and ages in
 * separate columns before compressing. Differences are modulo 65536,
 * including negative jumps in non-sorted edge lists. Age stays 32-bit.
 * These transforms affect only the private in-memory archive. */
static void store_network(const Network *g,uint8_t *p){
    if(!g)return;
    memcpy(p,&g->dim,GRAPH_HEADER);p+=GRAPH_HEADER;
    memcpy(p,&g->plot,plot_size(g));p+=plot_size(g);
    memcpy(p,g->pairs,g->n*sizeof(Paired));p+=g->n*sizeof(Paired);
    unsigned prior=0,n=g->count;
    for(unsigned i=0;i<n;i++){
        const Link *e=&g->edges[i];
        unsigned u=e->left-prior,v=e->right-e->left;
        p[i]=u;p[i+n]=u>>8;p[i+2*n]=v;p[i+3*n]=v>>8;
        p[i+4*n]=e->strength;
        for(unsigned j=0;j<4;j++)p[i+(5+j)*n]=e->age>>(8*j);
        prior=e->left;
    }
}
static int restore_network(Network *g,const uint8_t *p,unsigned size,unsigned dimension){
    if(size<GRAPH_HEADER+__builtin_offsetof(StudioTimeline,points))return 0;
    memcpy(&g->dim,p,GRAPH_HEADER);p+=GRAPH_HEADER;
    memcpy(&g->plot,p,__builtin_offsetof(StudioTimeline,points));
    if(g->plot.count>500||g->dim!=dimension||g->count>B_LIMIT||g->n>B_PAIRS||graph_size(g)!=size)return 0;
    memcpy(&g->plot,p,plot_size(g));p+=plot_size(g);
    unsigned cells=dimension*dimension*dimension;
    memcpy(g->pairs,p,g->n*sizeof(Paired));p+=g->n*sizeof(Paired);
    for(unsigned i=0;i<g->n;i++)if(g->pairs[i].left>=cells||g->pairs[i].right>=cells)return 0;
    memset(g->head,0,cells*sizeof *g->head);
    unsigned prior=0,n=g->count;
    for(unsigned i=0;i<n;i++){
        Link *e=&g->edges[i];
        unsigned left=(prior+p[i]+256u*p[i+n])&65535u;
        unsigned right=left+p[i+2*n]+256u*p[i+3*n];
        if(right>=cells||left>=right)return 0;
        e->left=prior=left;e->right=right;e->strength=p[i+4*n];e->age=0;
        for(unsigned j=0;j<4;j++)e->age|=(unsigned)p[i+(5+j)*n]<<(8*j);
        e->next=g->head[left];g->head[left]=i+1;
    }
    return 1;
}
static void commit_network(unsigned app){
    if(app==LS_TERMINAL)return;
    const Network *g=&incoming_network;Network *dst=&NETWORK_AT(app==LS_LAB);
    memcpy(&dst->dim,&g->dim,GRAPH_HEADER);
    memcpy(&dst->plot,&g->plot,plot_size(g));
    memcpy(dst->pairs,g->pairs,g->n*sizeof(Paired));
    memcpy(dst->edges,g->edges,g->count*sizeof(Link));
    memcpy(dst->head,g->head,g->dim*g->dim*g->dim*sizeof *g->head);
}
