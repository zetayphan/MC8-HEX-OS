/* MC-8 native editions of Hex Studio Pro X, Hex Terminal Pro X and Hex Lab X.
 * All engine work, including the timer service, runs on the main thread.
 * In particular, no large arrays or console operations are used by the ISR. */
#include "lattice.h"
#include "native.h"
void *memcpy(void *,const void *,size_t);
void *memset(void *,int,size_t);
#include "lattice_engine.inc"

typedef struct {
    HexState s;
    unsigned param[4]; /* separation, wave amplitude, bonding, transport */
    unsigned cursor;
} Frame;
struct reading {uint64_t tick;unsigned checksum,index,value;};
#define PROJECT_FIELDS \
    Frame view, other, pinned; \
    unsigned history, baseline, running, period, heat, trace_size; \
    uint64_t last, trace_tick; \
    HexTrace trace[TRACE_MAX][17]; \
    struct reading log[64]; \
    unsigned head, size;
typedef struct { PROJECT_FIELDS } ProjectData;
#ifdef MC8_R11
/* A project has one dedicated directory entry. Only its structure is
   faultable. The rest of its 2 MiB virtual slot remains inaccessible. */
typedef union {
    struct { PROJECT_FIELDS };
    uint8_t reserved[0x200000];
} Project;
_Static_assert(sizeof(ProjectData)<0x200000,"project slot");
unsigned app11_project_size(void){return sizeof(ProjectData);}
#else
typedef ProjectData Project;
#endif
#undef PROJECT_FIELDS
static Project apps[LS_COUNT];
static Frame trial; /* isolated verification, sweeps and validated file reads */
static const char *const names[]={"studio","terminal","lab"};
static const unsigned seeds[]={0x071eb8,0xdb10bc,0xeb1078,0x0b1dbc};
static const char *const stages[]={
    "Late model","Layout","Location","Extension","Structure","Operation","Coordinates",
    "Integration","Action","Placement","Late feedback","Principle","File model",
    "Output","Input","Repeat","Store"
};

#include "lattice_term_cap.inc"
static void nl(void){putc('\n');}
static void num(const char *label,uint64_t n){print(label);print_num(n);}
static void digits(unsigned n,unsigned count) {
    while(count) { --count; putc("0123456789ABCDEF"[(n>>(count*4))&15]); }
}
static void hex(unsigned n){digits(n,6);}
static unsigned side_ok(unsigned n){return n==8||n==12||n==16||n==24||n==32;}
static unsigned absd(unsigned a,unsigned b){return a>b?a-b:b-a;}
static void fresh(Frame *f,unsigned n) {
    f->param[0]=55; f->param[1]=35; f->param[2]=48; f->param[3]=35;
    f->cursor=0;
    hex_init(&f->s,seeds,4,n);
}
void lattice_init(void) {
    /* The global boot flag lives in kernel .data. Avoid switching to the
       transfer directory on every cell read after initialization. */
    static unsigned pending=1;
    if(!pending)return;
    APP11_VOID(A_BROKER)
    pending=0;
    for(unsigned i=0;i<LS_COUNT;i++) if(!apps[i].view.s.count) {
        fresh(&apps[i].view,8);
        apps[i].period=40;
    }
}
static void trend_tick(unsigned);
static void record_edit(Project *);
static void record_tick(Project *);
static void collect_trace(Project *);
static int tools_update(uint64_t);
static int plot_view(unsigned,int,int,int,int);
static int pick_view(unsigned,int,int,int,int);
static void interrupt_batch(unsigned);
static void before(Project *p){
    interrupt_batch(p-apps);
    record_edit(p);
    p->running=0;
    p->other=p->view;
    p->history=1;
}
static void swap(Project *p) {
    trial=p->view; p->view=p->other; p->other=trial;
    p->history=3-p->history; p->running=0;
}
unsigned lattice_cell(unsigned a,unsigned i) {if(a>=LS_COUNT)return 0;APP11_SCOPE(a,0) 
    lattice_init();
    if(i>=apps[a].view.s.count)return 0;
    return apps[a].view.s.cells[i];
}
static void plot_point(Project *,const unsigned *);
void lattice_edit(unsigned a,unsigned i,unsigned val) {if(a>=LS_COUNT)return;APP11_VOID(a) 
    lattice_init();
    if(i>=apps[a].view.s.count||val>MASK)return;
    before(&apps[a]);
    hex_set_cell(&apps[a].view.s,i,val);
    apps[a].view.cursor=i;plot_point(&apps[a],0);
}
static void do_cycle(Frame *f,unsigned changed[3]){
    hex_step(&f->s);
    changed[0]=hex_separate_conservative(&f->s,f->param[0]);
    changed[1]=hex_separate_transform(&f->s,f->param[1]);
    changed[2]=hex_unified_dynamics(&f->s,f->param[2],f->param[3]);
}
static void cycle(Frame *f){unsigned changed[3];do_cycle(f,changed);}
static void advance(Project *p) {
    Frame *f=&p->view;
    unsigned changed[3];do_cycle(f,changed);plot_point(p,changed);
    if(multi_count==17) {
        memcpy(p->trace,multi_records,sizeof p->trace);
        p->trace_size=multi_n;
        p->trace_tick=f->s.tick;
        collect_trace(p);
        hex_multi_config(0,0);
    }
    p->log[p->head]=(struct reading){f->s.tick,f->s.checksum,f->cursor,f->s.cells[f->cursor]};
    p->head=(p->head+1)%64;
    if(p->size<64)p->size++;
    record_tick(p);
    if(p!=&apps[1])trend_tick(p-apps);
}
int lattice_update(uint64_t ticks) {APP11_SCOPE(A_BROKER,0) 
    int changed=tools_update(ticks);
    for(unsigned a=0;a<LS_COUNT;a++) {
        Project *p=&apps[a];
        if(p->running && ticks-p->last>=p->period) {
            p->last=ticks;
            advance(p);
            changed=1;
        }
    }
    return changed;
}
static void inspect(Frame *f) {
    unsigned i=f->cursor,n=f->s.dimension,v=f->s.cells[i];
    num("Cell ",i); num("  (",i%n); num(",",i/n%n); num(",",i/n/n); print(")  "); hex(v);nl();
    num("RGB ",v>>16); num(" ",v>>8&255); num(" ",v&255); nl();
}
static void status(Project *p) {
    HexState *s=&p->view.s;
    num("",s->dimension);print("^3  ");print(p->running?"Live":"Paused");
    num("  Tick ",s->tick);nl();
    num("Cells ",s->count); print("  Sum "); hex(s->checksum);nl();
    inspect(&p->view);
}

/* A wide panel gets orthogonal XY, XZ and YZ views. The same integer
 * partition maps a pointer to the displayed original cell at any scale. */
typedef struct {int size,count,x,y;} Layout;
static Layout layout(int w,int h) {
    int count=w>=h*2?3:1;
    int size=w/count<h?w/count:h;
    return (Layout){size,count,(w-size*count)/2,(h-size)/2};
}
static unsigned locate(unsigned n,unsigned cursor,int plane,unsigned u,unsigned v) {
    if(plane==1)return u+(cursor/n%n)*n+v*n*n;
    if(plane==2)return cursor%n+u*n+v*n*n;
    return u+v*n+cursor/(n*n)*n*n;
}
static int tp_panel(int,int,int,int);
static int tp_pick(int,int,int,int);
static int studio_panel(unsigned,int,int,int,int,int);
void lattice_plot(unsigned a,int x,int y,int w,int h) {if(a>=LS_COUNT)return;APP11_VOID(a) 
    if(w<=0||h<=0||x<0||y<0)return;
    if(a==1&&tp_panel(x,y,w,h))return;
    if(a!=1&&studio_panel(a,x,y,w,h,0))return;
    if(plot_view(a,x,y,w,h))return;
    const Frame *f=&apps[a].view;
    int n=(int)f->s.dimension;
    Layout b=layout(w,h);
    if(!n||!b.size)return;
    for(int plane=0;plane<b.count;plane++)
      for(int v=0;v<n;v++) for(int u=0;u<n;u++) {
        int l=u*b.size/n,r=(u+1)*b.size/n,t=v*b.size/n,d=(v+1)*b.size/n;
        int px=x+b.x+plane*b.size+l,py=y+b.y+t;
        int dw=r-l,dh=d-t;
        if(dw<=0||dh<=0)continue;
        unsigned i=locate(n,f->cursor,plane,u,v);
        unsigned c=f->s.cells[i];
        if(apps[a].heat) {
            unsigned level=((c>>16)+(c>>8&255)+(c&255))/3;
            c=(level<<16)|((255-absd(255,level*2))<<8)|(255-level);
        }
        if(dw>=6&&dh>=6) { dw--;dh--; }
        rect(px,py,dw,dh,c);
        if(i==f->cursor && dw>=4 && dh>=4) {
            unsigned ink=((c>>16)+2*(c>>8&255)+(c&255)>510)?0:MASK;
            rect(px,py,dw,1,ink);rect(px,py+dh-1,dw,1,ink);
            rect(px,py,1,dh,ink);rect(px+dw-1,py,1,dh,ink);
        }
      }
}
void lattice_pick(unsigned a,int x,int y,int w,int h) {if(a>=LS_COUNT)return;APP11_VOID(a) 
    if(w<=0||h<=0)return;
    lattice_init();
    if(a==1&&tp_pick(x,y,w,h))return;
    if(a!=1&&studio_panel(a,x,y,w,h,1))return;
    if(pick_view(a,x,y,w,h))return;
    Layout b=layout(w,h);
    x-=b.x;y-=b.y;
    if(x<0||y<0||x>=b.size*b.count||y>=b.size)return;
    Frame *f=&apps[a].view;
    int n=f->s.dimension;
    int u=((x%b.size+1)*n-1)/b.size, v=((y+1)*n-1)/b.size;
    f->cursor=locate(n,f->cursor,x/b.size,u,v);
    inspect(f);
}

/* Command scanner. All input must be consumed before an edit is committed. */
typedef struct { char buf[128];char *word[32];unsigned n; } Args;
static int split(Args *args,const char *line) {
    args->n=0;
    unsigned j=0,in=0,vector_mode=0;
    while(*line) {
        if(j==sizeof args->buf-1)return 0;
        char c=*line++;
        if(c=='[')vector_mode=1;
        if(c==' '||(c==','&&!vector_mode)||c=='\t'||c=='\r'){in=0;c=0;}
        else {
            if(!in) {
                if(args->n==32)return 0;
                args->word[args->n++]=args->buf+j;
                in=1;
            }
            if(c>='A'&&c<='Z')c+='a'-'A';
        }
        args->buf[j++]=c;
    }
    args->buf[j]=0;
    /* Python V12.4 labels are case-sensitive. Preserve only label tokens. */
    if(args->n>=2){
        unsigned first=str_eq(args->word[0],"branch")?2:str_eq(args->word[0],"experiment")?1:0;
        if(first)for(unsigned i=first;i<args->n&&i<=first+(first==2&&str_eq(args->word[1],"compare"));i++){
            char *s=args->word[i];
            for(;*s;s++)*s=*(line-j+(s-args->buf));
        }
    }
    return 1;
}
static int parse(const char *s,unsigned base,unsigned max,unsigned *out) {
    if(s[0]=='0'&&s[1]=='x'){s+=2;base=16;}
    if(!*s)return 0;
    unsigned v=0;
    for(;*s;s++){
        unsigned d=(*s>='0'&&*s<='9')?(unsigned)(*s-'0'):
            (*s>='a'&&*s<='f')?(unsigned)(*s-'a'+10):
            (*s>='A'&&*s<='F')?(unsigned)(*s-'A'+10):16;
        if(d>=base||d>max||v>(max-d)/base)return 0;
        v=v*base+d;
    }
    *out=v;
    return 1;
}
static int address(const char *s,unsigned count,unsigned *out){return parse(s,10,count-1,out);}
static int word24(const char *s,unsigned *out){return parse(s,16,MASK,out);}
static int appid(const char *s) {
    for(int a=0;a<LS_COUNT;a++)if(str_eq(s,names[a]))return a;
    return -1;
}

#include "lattice_store.inc"
#include "lattice_tools.inc"

#include "lattice_term.inc"

static void help(unsigned app,const char *topic){
    if(!*topic&&app==LS_TERMINAL){
        print("Terminal commands\n"
              "  compute 12 + 9       Show decimal and hexadecimal results\n"
              "  step                 Advance the engine one tick\n"
              "  memory inspect 0 8   Read eight cells\n"
              "  panel shell          Return to the full transcript\n"
              "  editor type          Edit a script, then press Esc to return\n"
              "  tabs                 List sessions\n"
              "  history              Show recent commands\n"
              "  clear                Clear this window's output\n"
              "  !help                List OS commands\n"
              "More help   help term   help run   help edit   help bytes   help lab\n");
        return;
    }
    if(!*topic&&app==LS_STUDIO)print("samples   seedfile   hexfile   guardset\n");
    if(!*topic&&app==LS_LAB)print("protocol   pipeline   sweep designer\n");
    if(!*topic)print("tools  3d  spin  graph  projects\n");
    if(str_eq(topic,"desk"))print(
        "desk 1..5   trends [pause]\n"
        "stagemap  jobview  diffview\n"
        "structure 72 34   overlaps\n"
        "experiment NAME   branch list\n"
        "branch compare first second\n"
        "cellcsv F  trendcsv F  paircsv F\n"
        "help batches   projects\n");
    else if(str_eq(topic,"batches"))print(
        "observe 200   observe stop\n"
        "batchrun 20 100   batches\n"
        "discovery 1   hypotheses 2 1\n"
        "batchcsv 1 FILE  pdf FILE\n"
        "takes 1 2 comparison.md\n"
        "packz FILE    unpack FILE\n");
    else if(str_eq(topic,"edit"))print(
        "dim 8|12|16|24|32  reset\n"
        "seed HEX [HEX...]  set I HEX\n"
        "find HEX  inspect I [N]\n"
        "slice [Z]  heat  rgb  hex [N]\n"
        "send studio|terminal|lab\n"
        "pin  restore  undo  redo\n"
        "save NAME  load NAME\n"
        "export FILE   (XY RGB)\n");
    else if(str_eq(topic,"run"))print(
        "step [1..16]   run   stop\n"
        "speed MS (100..5000)\n"
        "rates [flux wave bond flow]\n"
        "extension on|off   stages\n"
        "bond strength threshold\n"
        "filter R G B   flow bond rate\n"
        "flux 55  wave 35  verify\n"
        "Rates 0..100, gains 0..400\n");
    else if(str_eq(topic,"lab"))print(
        "trace I [I...] (up to 16)\n"
        "replay [slot]  near slot stage\n"
        "compare [studio|terminal|lab]\n"
        "sweep [flux|wave|bond|flow]\n"
        "stats  histogram  verify\n"
        "timeline [N]   report NAME\n"
        "book / branches / reports\n"
        "Trace slots start at 0\n");
    else if(str_eq(topic,"term"))print(
        "memory inspect 0 8  hex 4\n"
        "batch xor FF 0 16\n"
        "Ops xor add and or rol\n"
        "compute 0xa3 + 0x7f\n"
        "program list   program run FILE\n"
        "binary open sample.bin\n"
        "help bytes\n");
    else if(str_eq(topic,"bytes"))print(
        "binary open NAME\nbinary show [offset [count]]\n"
        "binary edit offset FF\n"
        "binary tocell offset cell\n"
        "binary fromcell offset cell\n"
        "binary diff   binary close\n"
        "binary write NAME\n");
    else {
        if(app!=LS_TERMINAL)print("desk   help desk   help batches\n");
        if(app==LS_STUDIO)print("Try set 0 FF0088 or slice\n");
        if(app==LS_TERMINAL)print("Try demo or hex 8\n");
        if(app==LS_LAB)print("Try trace 0 1 or sweep\n");
        print("help edit   Cells and files\n"
              "help run    Live engine\n"
              "help term   Terminal\n"
              "help bytes  Byte editor\n"
              "help lab    Experiments\n"
              "status   step   stop\n");
    }
}
#include "lattice_snapshot.inc"
#include "lattice_clock.inc"
#include "lattice_history.inc"
#include "lattice_graphics.inc"
#include "lattice_project.inc"
#include "lattice_lab.inc"
#include "extra_terminal.inc"

static int execute(unsigned a,char **v,unsigned n) {
    Project *p=&apps[a];
    Frame *f=&p->view;
    HexState *s=&f->s;
    unsigned x=0,y=0,z=0,k=0,values[32],i=0;
    static const char *const params[]={"flux","wave","bond","flow"};
    if(a==1 && n && terminal_extras(p,v,n))return 1;
    if(n && view_command(a,v,n)){
        if(a==1&&tp_view==7)tp_view=0;
        return 1;
    }
    if(n && extras(a,p,v,n))return 1;
    if(n && history_command(a,v,n))return 1;
    const char *op=n?v[0]:"status";
    if(n>1&&(str_eq(op,"engine")||str_eq(op,"memory")||str_eq(op,"checkpoint")||str_eq(op,"native"))){
        ++v;--n;op=v[0];
    }
#define IS(cmd) str_eq(op,cmd)
#define ONE(cmd) (n==1&&IS(cmd))
    if(!n||ONE("status")){status(p);return 1;}
    if(IS("help")||IS("?")){help(a,n>1?v[1]:"");return 1;}
    if(ONE("run")||ONE("start")){
        if(!p->running){before(p);p->running=1;p->last=timer_ticks;}
        status(p);return 1;
    }
    if(ONE("stop")||ONE("pause")){interrupt_batch(a);p->running=0;status(p);return 1;}
    if(IS("speed")&&n==2&&parse(v[1],10,5000,&x)&&x>=50){
        p->period=(x+9)/10;num("Interval ms ",p->period*10);nl();return 1;
    }
    if((IS("step")||IS("v6step"))&&(n==1||(n==2&&parse(v[1],10,16,&x)&&x))){
        before(p);
        for(i=0;i<(n==1?1:x);i++)advance(p);
        status(p);return 1;
    }
    if((IS("dim")||IS("dimension"))&&n==2&&parse(v[1],10,32,&x)&&side_ok(x)){
        before(p);fresh(f,x);reset_network(a,x);status(p);return 1;
    }
    if(ONE("reset")){before(p);fresh(f,s->dimension);reset_network(a,s->dimension);status(p);return 1;}
    if((IS("seed")||IS("input"))&&n>1) {
        for(i=1;i<n;i++)if(!word24(v[i],&values[i-1]))return 0;
        before(p);hex_init(s,values,n-1,s->dimension);reset_network(a,s->dimension);f->cursor=0;status(p);return 1;
    }
    if(IS("rates")&&(n==1||n==5)){
        if(n==5){
            for(i=0;i<4;i++)if(!parse(v[i+1],10,100,&values[i]))return 0;
            before(p);memcpy(f->param,values,sizeof f->param);
        }
        for(i=0;i<4;i++){print(params[i]);num(" ",f->param[i]);print(i%2?"\n":"  ");}
        print((s->flags&1)?"Extension on\n":"Extension off\n");return 1;
    }
    if(IS("extension")&&n==2&&(str_eq(v[1],"on")||str_eq(v[1],"off"))){
        before(p);hex_enable_extension(s,str_eq(v[1],"on"));status(p);return 1;
    }
    if(IS("slice")&&(n==1||(n==2&&address(v[1],s->dimension,&x)))){
        unsigned area=s->dimension*s->dimension;
        if(n==1)x=(f->cursor/area+1)%s->dimension;
        f->cursor=x*area+f->cursor%area;inspect(f);return 1;
    }
    if(ONE("heat")||ONE("rgb")) {
        p->heat=IS("heat");print(p->heat?"Heatmap\n":"Native RGB\n");return 1;
    }
    if(ONE("pin")){p->pinned=*f;p->baseline=1;print("Pinned baseline\n");return 1;}
    if(ONE("restore")&&p->baseline){before(p);*f=p->pinned;status(p);return 1;}
    if(ONE("undo")||ONE("redo")){
        if(p->history!=(IS("undo")?1u:2u))print("No matching history\n");
        else { swap(p);status(p); }
        return 1;
    }
    if(IS("compare")&&(n==1||n==2)){
        if(n==1&&!p->baseline){print("Use pin to set a baseline\n");return 1;}
        int b=n==2?appid(v[1]):0;
        if(b<0)return 0;
        APP11_SCOPE(A_BROKER,0)
        compare(s,n==1?&p->pinned.s:&apps[b].view.s);return 1;
    }
    if(IS("send")&&n==2) {
        int b=appid(v[1]);if(b<0||(unsigned)b==a)return 0;
        APP11_SCOPE(A_BROKER,0)
        Project *dest=&apps[b];
        before(dest);fresh(&dest->view,s->dimension);reset_network(dest-apps,s->dimension);
        memcpy(dest->view.s.cells,s->cells,s->count*sizeof s->cells[0]);
        dest->view.s.checksum=fold(&dest->view.s);
        num("Sent ",s->count);print(" cells to ");print(v[1]);nl();
        print("Paused. Undo at destination.\n");return 1;
    }
    if(IS("save")&&n==2){save_cube(f,v[1]);return 1;}
    if(IS("load")&&n==2){
        if(load_cube(p,v[1]))status(p);else print("Missing or invalid cube\n");
        return 1;
    }
    if(IS("export")&&n==2){export_slice(f,v[1]);return 1;}
    if(IS("report")&&n==2){write_report(p,v[1]);return 1;}
    if(ONE("ls")){ram_list();return 1;}
    if(IS("binary")&&a==LS_TERMINAL)return binary(p,v+1,n-1);
    if(IS("hex")&&n==4&&str_eq(v[1],"edit")){
        if(a==LS_TERMINAL&&bytes.size)return byte_edit(v[2],v[3]);
        ++v;--n;op="set";
    }
    if((IS("set")||IS("cell"))&&n==3&&address(v[1],s->count,&x)&&word24(v[2],&y)){
        lattice_edit(a,x,y);inspect(f);return 1;
    }
    if((IS("inspect")||IS("cell"))&&n<=2){
        if(n==2&&!address(v[1],s->count,&f->cursor))return 0;
        inspect(f);return 1;
    }
    if((IS("hex")&&n<=2)||(IS("inspect")&&n==3)){
        x=0;k=8;
        if(n==3&&!address(v[1],s->count,&x))return 0;
        if(n>1&&(!parse(v[n-1],10,64,&k)||!k||k>s->count-x))return 0;
        f->cursor=x;
        for(i=x;i<x+k;i++){
            digits(i,4);print("  ");hex(s->cells[i]);nl();
        }
        return 1;
    }
    if(IS("find")&&n==2&&word24(v[1],&x)){
        for(i=0;i<s->count;i++)if(s->cells[i]==x){f->cursor=i;inspect(f);return 1;}
        print("No exact match\n");return 1;
    }
    if((IS("batch")||IS("transform")||IS("v6transform"))&&n==5){
        static const char *const commands[]={"xor","add","and","or","rol"};
        for(i=0;i<5&&!str_eq(commands[i],v[1]);i++);
        if(i==5||!word24(v[2],&y)||!address(v[3],s->count,&x)||
           !parse(v[4],10,s->count-x,&k)||!k)return 0;
        before(p);f->cursor=x;
        num("Changed ",hex_batch_transform(s,i,y,x,k));plot_point(p,0);nl();inspect(f);return 1;
    }
    if((IS("bond")||IS("flow"))&&n==3&&parse(v[1],10,100,&x)&&parse(v[2],10,100,&y)){
        before(p);unsigned flips=IS("bond")?hex_bond_step(s,x,y):hex_unified_dynamics(s,x,y);
        if(a==LS_STUDIO){
            StudioTimeline *pt=&live_network(a,s->dimension)->plot;
            if(IS("bond")){pt->strength=x;pt->threshold=y;pt->bond=flips;plot_point(p,0);}
            else pt->changes[2]=flips;
        }
        num("Changed ",flips);
        nl();status(p);return 1;
    }
    if((IS("wave")||IS("flux"))&&n==2&&parse(v[1],10,100,&x)){
        before(p);num("Changed ",IS("flux")?hex_separate_conservative(s,x):hex_separate_transform(s,x));nl();return 1;
    }
    if(IS("filter")&&n==4&&parse(v[1],10,400,&x)&&parse(v[2],10,400,&y)&&parse(v[3],10,400,&z)){
        before(p);num("Changed ",hex_rgb_filter(s,x,y,z));nl();return 1;
    }
    if(ONE("stats")||(IS("rgb")&&n==2&&str_eq(v[1],"analyze"))){stats(s);return 1;}
    if(ONE("histogram")){histogram(s);return 1;}
    if(ONE("engines")||ONE("stages")){
        for(i=0;i<17;i++){
            num("",i+1);print(" ");hex(s->stages[i]);num(" ",s->stage_changes[i]);
            putc(' ');print(stages[i]);nl();
        }return 1;
    }
    if(IS("trace")&&n<=TRACE_MAX+1) {
        k=n==1?1:n-1;values[0]=f->cursor;
        for(i=1;i<n;i++)if(!address(v[i],s->count,&values[i-1]))return 0;
        if(!hex_multi_config(values,k))return 0;
        before(p);f->cursor=values[0];advance(p);
        show_trace(p,0);if(k>1){num("Slots recorded ",k);nl();}
        return 1;
    }
    if(IS("near")&&n==3&&p->trace_size&&address(v[1],p->trace_size,&x)&&parse(v[2],10,17,&y)&&y){
        neighbors(&p->trace[x][y-1]);return 1;
    }
    if(IS("replay")&&p->trace_size&&(n==1||(n==2&&address(v[1],p->trace_size,&x)))){
        show_trace(p,x);return 1;
    }
    if(IS("sweep")&&n<=2){
        x=2;
        if(n==2)for(x=0;x<4&&!str_eq(v[1],params[x]);x++);
        if(x==4)return 0;
        sweep(f,x);return 1;
    }
    if(IS("timeline")&&(n==1||(n==2&&parse(v[1],10,64,&x)&&x))){
        timeline(p,n==1?8:x);return 1;
    }
    if(ONE("verify")){
        print(verify(f)?"PASS sums, flux, trace, replay\n":"FAIL engine verification\n");
        return 1;
    }
    if(IS("compute")&&n>1)return compute(v+1,n-1);
#undef IS
#undef ONE
    return 0;
}
void lattice_cmd(unsigned app,const char *line) {if(app>=LS_COUNT)return;APP11_VOID(app) 
    if(!line)return;
    lattice_init();
    if(app==1 && terminal_line(&apps[1],line))return;
    if(book_input(app,line))return;
    Args args;
    if(!split(&args,line)){print("Command too long\n");return;}
    if(script(app,&args))return;
    if(!execute(app,args.word,args.n))print("Check command or range. Type help\n");
}

#undef putc
#undef print
#undef print_num

/* One undo step transfers a Workbench result into the first eight cells
   of the chosen project. Retain the rest of its cube and previous frame. */
int lattice_result18(unsigned app,const uint32_t *words){
    if(app>=LS_COUNT)return 0;
    APP11_SCOPE(app,0)
    lattice_init();Project *p=apps+app;
    if(p->view.s.count<8)return 0;
    before(p);p->running=0;
    for(unsigned j=0;j<8;j++)hex_set_cell(&p->view.s,j,words[j]&0xffffff);
    p->view.cursor=0;plot_point(p,0);return 1;
}
