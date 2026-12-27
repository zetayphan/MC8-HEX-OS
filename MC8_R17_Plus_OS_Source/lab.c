#include "kernel.h"
#include "process.h"
#include "desktop.h"
#include "storage.h"
#include "vmprobe.h"
#include "exec.h"
#include "lab.h"
#include "display.h"
#include "vxi.h"
#include "calc.h"
#include "m11.h"
#include "studio.h"
#include "native.h"

#define MAX_RESULTS 64
#define MEMORY 8
struct result { const char *name; unsigned domain, status; };
static struct result rows[MAX_RESULTS];
static unsigned used, counts[3], overflow, collecting;
static const char *suite;
/* Keep a prior run per suite. Missing checks remain distinct from skips. */
struct run {
    struct result rows[MAX_RESULTS];
    unsigned used, tick;
};
static struct run prior[8], previous;
static unsigned current_tick;
static char memory[MEMORY][256];
static unsigned entries;
static const char *const actions[DOMAINS] = {
    "health", "vmprobe", "ai test apps", "ai test model",
    "ai test studio", "ai test m14", "ai test math", "services"
};
static const char *const notes[DOMAINS] = {
    "Check memory size and standard VGA.",
    "Check the page map and process isolation.",
    "Review the ELF reports and page balance.",
    "Check the VXi8 checkpoint and x87 support.",
    "Check the seeded public field against the reference.",
    "Compare the signed Q16.16 reference vectors.",
    "Check expression parsing and numerical bounds.",
    "Check the VM mouse, COM1 port and optional IDE disk."
};

static const char *match(const char *s, const char *w) {
    while (*w) {
        char c=*s++;
        if (c>='A' && c<='Z') c+=32;
        if (*w++!=c) return 0;
    }
    if (*s && *s!=' ') return 0;
    while (*s==' ') ++s;
    return s;
}
static unsigned append(char *s, unsigned cap, unsigned pos, const char *a) {
    while (*a && pos+1<cap) s[pos++]=*a++;
    s[pos]=0;
    return pos;
}
static unsigned decimal(char *s, unsigned cap, unsigned pos, unsigned n) {
    if (n>=10) pos=decimal(s,cap,pos,n/10);
    char c[]={'0'+n%10,0};
    return append(s,cap,pos,c);
}
static void remember(const char *label, const char *value) {
    char *s=memory[entries++%MEMORY];
    unsigned p=append(s,256,0,label);
    p=append(s,256,p,"  ");
    append(s,256,p,value);
}
static int contains(const char *s,const char *key) {
    if (!*key) return 1;
    for (;*s;++s) {
        unsigned j=0;
        while (key[j] && s[j]) {
            char a=s[j], b=key[j];
            if (a>='A' && a<='Z') a+=32;
            if (b>='A' && b<='Z') b+=32;
            if (a!=b) break;
            ++j;
        }
        if (!key[j]) return 1;
    }
    return 0;
}
unsigned lab_count(unsigned status) { return status<=SKIPPED ? counts[status] : 0; }
const char *lab_suite(void) { return suite; }
const char *lab_result15(unsigned index,unsigned *status){
    if(index>=used)return 0;
    *status=rows[index].status;
    return rows[index].name;
}
static const char *const marks[3]={"FAIL ","PASS ","SKIP "};
unsigned check(unsigned domain,int result,const char *name) {
    unsigned status=result==SKIPPED ? SKIPPED : !!result;
    if (collecting) {
        if (used<MAX_RESULTS) {
            rows[used++]=(struct result){name,domain,status};
            ++counts[status];
        } else overflow=1;
    }
    print(marks[status]); print(name); print("\n");
    return status==PASSED;
}
static void summary(char *s,unsigned cap) {
    unsigned p=append(s,cap,0,suite);
    p=append(s,cap,p,"  PASS ");
    p=decimal(s,cap,p,counts[PASSED]);
    p=append(s,cap,p,"  FAIL ");
    p=decimal(s,cap,p,counts[FAILED]);
    p=append(s,cap,p,"  SKIP ");
    p=decimal(s,cap,p,counts[SKIPPED]);
    if (overflow) append(s,cap,p,"  INCOMPLETE");
}
static void report(int details) {
    if (!suite) { print("Run ai test or ai quick first.\n"); return; }
    if (details) for (unsigned i=0;i<used;i++) {
        print(marks[rows[i].status]); print(rows[i].name); print("\n");
    }
    char s[96]; summary(s,sizeof s);
    print(s); print("\n");
    unsigned given=0;
    for (unsigned i=0;i<used;++i) {
        unsigned d=rows[i].domain;
        if (rows[i].status==FAILED && !(given&(1u<<d))) {
            given|=1u<<d;
            print(notes[d]); print("  Try "); print(actions[d]); print("\n");
        }
    }
    if (counts[SKIPPED]) {
        for(unsigned i=0;i<used;i++)if(rows[i].status==SKIPPED) {
            print("Skipped    "); print(rows[i].name); print("\n");
        }
    }
}
/* Only structured evidence influences troubleshooting. */
static void next_test(void) {
    static const unsigned order[DOMAINS]={CORE,VM,APPS,DEVICES,CHIP,FIELD,MATH,MODEL};
    if (!suite) {report(0); return;}
    if (overflow) {print("Incomplete results. Rerun a smaller suite.\n");return;}
    unsigned priority=counts[FAILED]?FAILED:counts[SKIPPED]?SKIPPED:PASSED;
    unsigned d=CORE;
    if(priority!=PASSED) {
        for(unsigned i=0;i<DOMAINS;i++) {
            for(unsigned j=0;j<used;j++) if(rows[j].domain==order[i] && rows[j].status==priority) {
                d=order[i];
                print(marks[priority]);print(rows[j].name);print("\n");
                goto selected;
            }
        }
    }
selected:
    print("Next check   ");print(actions[d]);print("\n");
}
static void compare(void) {
    if (!suite || !previous.used) {
        print("Run the same test suite twice to compare results.\n");
        return;
    }
    print("Comparing "); print(suite); print(" at M14 ticks ");
    print_num(previous.tick);print(" and ");print_num(current_tick);print("\n");
    unsigned changed=0;
    for (unsigned pass=0;pass<2;pass++) {
        struct result *a=pass?previous.rows:rows, *b=pass?rows:previous.rows;
        unsigned an=pass?previous.used:used, bn=pass?used:previous.used;
        for (unsigned i=0;i<an;i++) {
            unsigned j=0;
            while(j<bn && !str_eq(b[j].name,a[i].name))j++;
            if (j==bn) print(pass?"Missing   ":"New   ");
            else if (!pass && b[j].status!=a[i].status) {
                print(marks[b[j].status]);print("-> ");print(marks[a[i].status]);
            } else continue;
            print(a[i].name);print("\n");++changed;
        }
    }
    if (!changed) print("All check outcomes are unchanged.\n");
}
static void export_report(const char *name) {
    if (!suite) { report(0); return; }
    if (ram_index(name)>=0) { print("Choose a new filename.\n"); return; }
    ram_touch(name);
    int i=ram_index(name);
    if (i<0) return;
    char *s=ramfiles[i].data;
    summary(s,MC_DATA);
    unsigned p=0; while (s[p]) ++p;
    p=append(s,MC_DATA,p,"  M14 tick ");
    p=decimal(s,MC_DATA,p,current_tick);
    p=append(s,MC_DATA,p,"\n");
    for (unsigned j=0;j<used;++j) {
        p=append(s,MC_DATA,p,marks[rows[j].status]);
        p=append(s,MC_DATA,p,rows[j].name);
        p=append(s,MC_DATA,p,"\n");
    }
    ramfiles[i].length=p;
    print("Report in RAM. Inspect with studio view "); print(name); print("\n");
}
static int run_suite(const char *which) {
    static const char *const modes[]={"all","quick","vm","apps","model","studio","m14","math"};
    unsigned mode=0;
    if (str_eq(which,"m11")||str_eq(which,"m12")||str_eq(which,"m13"))which="m14";
    if (*which) {
        for (;mode<8;mode++) {const char *end=match(which,modes[mode]);if (end && !*end)break;}
        if (mode==8) { print("ai test [all / quick / vm / apps / model / studio / m14 / math]\n"); return 0; }
    }
    suite=modes[mode];
    previous.used=prior[mode].used; previous.tick=prior[mode].tick;
    for (unsigned i=0;i<previous.used;i++) previous.rows[i]=prior[mode].rows[i];
    counts[0]=counts[1]=counts[2]=used=overflow=0;
    collecting=1;
    if (mode==0) selftest_all();
    if (mode==2) vmprobe();
    if (mode==3) { apptest17(); elf_test(); desktop_test(); }
    if (mode<=1 || mode==4) check(MODEL,vxi_test(),"VXI8 CHECKPOINT PREDICTION");
    if (mode<=1 || mode==5) check(FIELD,studio_test(),"HEX STUDIO SEEDED FIELD");
    if (mode<=1 || mode==6) check(CHIP,m11_test(),"M14 REFERENCE VECTORS");
    if (mode<=1 || mode==7) check(MATH,calc_test(),"PROCEDURES");
    if (mode==0 || mode==6) chip_abi_test();
    collecting=0;
    m11_event(2,0,counts[FAILED]?-M11_Q/2:M11_Q/2);
    current_tick=m11_ticks();
    prior[mode].tick=current_tick; prior[mode].used=used;
    for(unsigned i=0;i<used;i++) prior[mode].rows[i]=rows[i];
    char s[96]; summary(s,sizeof s); remember("Tests",s);
    report(0);
    return 1;
}
void lab_run(const char *which) { (void)run_suite(which); }
/* VXi11 keeps the original model as one source of replies. Structured tools
   answer from guest state and never execute text as a command or script. */
static struct vxi_turn15 turns15[VX_HISTORY15];
static unsigned next_turn15,turn_count15;
_Static_assert(sizeof turns15[0].answer>=CALC_CAP,"calculator reply capacity");
unsigned vxi_count15(void){return turn_count15;}
const struct vxi_turn15 *vxi_turn15(unsigned age){
    return age>=turn_count15?0:turns15+(next_turn15+VX_HISTORY15-age-1)%VX_HISTORY15;
}
/* Only decimal calculator replies can populate ans. No text supplied by
   the model, filesystem or user is substituted into a later expression. */
static char ans16[32];
static unsigned revision17,offer17;
static struct vxi_turn15 *waiting17;
const char *vxi_ans16(void){return ans16;}
void vxi_clear15(void){
    waiting17=0;
    offer17=0;revision17++;
    for(unsigned i=0;i<sizeof ans16;i++)ans16[i]=0;
    for(unsigned i=0;i<VX_HISTORY15;i++)turns15[i]=(struct vxi_turn15){0};
    next_turn15=turn_count15=0;
    for(unsigned i=0;i<MEMORY;i++)for(unsigned j=0;j<sizeof memory[i];j++)memory[i][j]=0;
    entries=0;
}
/* Avoid collisions even with an unsaved Lite tab or a binary file.
   A single scan bounds the work if all 16384 records are occupied. */
enum { VX_SLOTS16=MC_FILES+16+1 };
static void vx_taken16(const char *path,unsigned char *taken){
    const char *prefix="vxi-";
    while(*prefix)if(*path++!=*prefix++)return;
    unsigned k=0;
    while(*path>='0'&&*path<='9'){
        k=k*10+(*path++-'0');
        if(k>VX_SLOTS16)return;
    }
    if(str_eq(path,".txt"))taken[k/8]|=1u<<(k%8);
}
const char *vxi_save16(unsigned age){
    static char path[MC_NAME];
    const struct vxi_turn15 *turn=vxi_turn15(age);
    if(!turn)return 0;
    _Static_assert(MC_DATA>sizeof(*turn)+128,"room for question, answer, source and labels");
    unsigned char taken[VX_SLOTS16/8+1]={0};
    unsigned used_slots=0;
    for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used){
        used_slots++;
        vx_taken16(ramfiles[i].name,taken);
    }
    if(used_slots==MC_FILES)return 0;
    for(unsigned i=0;i<16;i++){
        char label[36];
        if(lite_tab14(i,label))vx_taken16(label[0]=='*'?label+2:label,taken);
    }
    unsigned k=1;
    while(k<=VX_SLOTS16&&(taken[k/8]&(1u<<(k%8))))k++;
    if(k>VX_SLOTS16)return 0;
    unsigned n=append(path,sizeof path,0,"vxi-");
    n=decimal(path,sizeof path,n,k);
    append(path,sizeof path,n,".txt");
    if(ram_index(path)>=0)return 0;
    ram_touch(path);
    int id=ram_index(path);
    if(id<0)return 0;
    char *out=ramfiles[id].data;
    n=append(out,MC_DATA,0,"VXi11   /   ");
    n=append(out,MC_DATA,n,turn->source);
    n=append(out,MC_DATA,n,"\n\nQUESTION\n");
    n=append(out,MC_DATA,n,turn->question);
    n=append(out,MC_DATA,n,"\n\nANSWER\n");
    n=append(out,MC_DATA,n,turn->answer);
    ramfiles[id].length=append(out,MC_DATA,n,"\n");
    return path;
}
static int word15(char c){
    return (c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_';
}
static int topic15(const char *s,const char *token){
    for(const char *p=s;*p;p++)if(p==s||!word15(p[-1])){
        unsigned i=0;
        while(token[i]&&token[i]==p[i])i++;
        if(!token[i]&&!word15(p[i]))return 1;
    }
    return 0;
}
static int starts_number15(char c){
    return (c>='0'&&c<='9')||c=='('||c=='+'||c=='-'||c=='.';
}
static void cache_number16(const char *value){
    ans16[0]=0;
    unsigned i=value[0]=='-',point=0;
    uint64_t whole=0;
    for(;value[i];i++){
        char c=value[i];
        if(c=='.'&&!point){point=1;continue;}
        if(c<'0'||c>'9'||i+1>=sizeof ans16)return;
        if(!point){
            whole=whole*10+(c-'0');
            if(whole>9007199254740991ULL)return;
        }
    }
    append(ans16,sizeof ans16,0,value);
}
/* Expand whole-word references only. A missing answer or a result in a
   different base must not silently reuse a stale decimal value. */
static int expand_ans16(const char *s,char *buf,unsigned cap,char *out){
    unsigned n=0;
    if(str_eq(s,"double that")||str_eq(s,"double it"))s="ans * 2";
    if(str_eq(s,"half that")||str_eq(s,"halve it"))s="ans / 2";
    if(str_eq(s,"what was my last result")||str_eq(s,"what was the last result"))s="ans";
    const char *begin=s;
    while(*s){
        const char *e=0;
        if(s==begin||!word15(s[-1])){
            const char *const references[]={"ans","last result","previous result"};
            for(unsigned j=0;j<sizeof references/sizeof *references;j++){
                const char *key=references[j],*t=s;
                while(*key&&*key==*t){t++;key++;}
                if(!*key&&!word15(*t)&&*t!='.'&&(s==begin||s[-1]!='.')){e=t;break;}
            }
        }
        if(e){
            if(!ans16[0]){
                append(out,CALC_CAP,0,"No reusable decimal result. Try 7*(3+2), then ans*2.");
                return 0;
            }
            for(unsigned j=0;ans16[j];j++){
                if(n+1>=cap)goto long_expr;
                buf[n++]=ans16[j];
            }
            s=e;
        }else{
            if(n+1>=cap)goto long_expr;
            buf[n++]=*s++;
        }
    }
    buf[n]=0;
    return 1;
long_expr:
    append(out,CALC_CAP,0,"Input exceeds the calculator limit.");
    return 0;
}
/* Recognize only arithmetic and the bounded calculator's named procedures.
   Pass the entire expression to calc_eval so a bad suffix cannot be ignored. */
static int ask_calc15(const char *s,char *out){
    static const char *const ops[]={"sum","mean","median","variance","gcd","lcm","factorial",
                                   "fib","prime","sqrt","pow","hex","bin","dot"};
    char expanded[VX_PROMPT15+1];
    if(!expand_ans16(s,expanded,sizeof expanded,out))return -1;
    s=expanded;
    const char *p;
    if((p=match(s,"what is"))||(p=match(s,"what's"))||(p=match(s,"how much is")))s=p;
    int forced=0;
    if((p=match(s,"calculate"))||(p=match(s,"compute"))||(p=match(s,"calc"))){
        forced=1;s=p;
    }
    if((p=match(s,"the")))s=p;
    const char *prefix="";
    if((p=match(s,"square root of"))){prefix="sqrt ";s=p;}
    else if((p=match(s,"average of"))){prefix="mean ";s=p;}
    else if(!starts_number15(*s)){
        for(unsigned i=0;i<sizeof ops/sizeof *ops;i++){
            if((p=match(s,ops[i]))){
                const char *arg=match(p,"of"); if(!arg)arg=p;
                if(starts_number15(*arg)){prefix=ops[i];s=arg;}
                break;
            }
        }
        if(!*prefix&&!forced)return 0;
    }
    char expr[VX_PROMPT15+16];
    unsigned n=append(expr,sizeof expr,0,prefix);
    if(n&&expr[n-1]!=' ')expr[n++]=' ';
    while(*s&&n+1<sizeof expr){
        if((p=match(s,"times"))||(p=match(s,"multiplied by"))||(p=match(s,"x"))){expr[n++]='*';s=p;}
        else if((p=match(s,"plus"))){expr[n++]='+';s=p;}
        else if((p=match(s,"minus"))){expr[n++]='-';s=p;}
        else if((p=match(s,"divided by"))){expr[n++]='/';s=p;}
        else expr[n++]=*s++;
    }
    expr[n]=0;
    if(*s){append(out,CALC_CAP,0,"Input exceeds the calculator limit.");return -1;}
    if(!calc_eval(expr,out,CALC_CAP))return -1;
    if(str_eq(prefix,"hex")||str_eq(prefix,"bin"))ans16[0]=0;
    else cache_number16(out);
    return 1;
}
/* m11_delta can span -4294967295 to +4294967295. Use its signed
   64-bit result before comparing magnitudes. Ties keep address order. */
static unsigned vx_abs16(int64_t v){return (unsigned)(v<0?-v:v);}
static unsigned vx_signed16(char *out,unsigned n,int64_t v,int delta){
    if(v<0||delta)n=append(out,CALC_CAP,n,v<0?"-":"+");
    return decimal(out,CALC_CAP,n,vx_abs16(v));
}
#include "m12view17.h"
static void vx_changes16(char *out,const struct m11_metrics *m,int small){
    unsigned words=small?M12_WORDS:M11_WORDS;
    unsigned channels=small?M12_COMPONENTS:M11_COMPONENTS;
    if(!m->marked){
        append(out,CALC_CAP,0,"Press F8 and choose Snapshot. Select a node and channel, then use Pulse or Step. Return here and choose Changes.");
        return;
    }
    unsigned n=append(out,CALC_CAP,0,"Snapshot tick ");
    n=decimal(out,CALC_CAP,n,m->mark_tick);
    n=append(out,CALC_CAP,n,"  /  Current tick ");
    n=decimal(out,CALC_CAP,n,m->tick);
    if(!m->changed_words){
        n=append(out,CALC_CAP,n,"\nAll ");n=decimal(out,CALC_CAP,n,words);append(out,CALC_CAP,n," words match the snapshot.");
        return;
    }
    unsigned best[3]={0};unsigned changed=0,last_node=M11_NODES;
    int64_t diff[3]={0};
    for(unsigned i=0;i<words;i++){
        int64_t d=m11_delta(small?classic_addr14(i):i);
        if(!d)continue;
        if(i/channels!=last_node){last_node=i/channels;changed++;}
        for(unsigned rank=0;rank<3;rank++)if(vx_abs16(d)>vx_abs16(diff[rank])){
            for(unsigned j=2;j>rank;j--){best[j]=best[j-1];diff[j]=diff[j-1];}
            best[rank]=i;diff[rank]=d;break;
        }
    }
    n=append(out,CALC_CAP,n,"\n");
    n=decimal(out,CALC_CAP,n,m->changed_words);
    n=append(out,CALC_CAP,n,m->changed_words==1?" word changed across ":" words changed across ");
    n=decimal(out,CALC_CAP,n,changed);
    n=append(out,CALC_CAP,n,changed==1?" node.":" nodes.");
    n=append(out,CALC_CAP,n,"\n\nLargest changes (raw Q16.16)");
    for(unsigned i=0;i<3&&diff[i];i++){
        int64_t current=m11_read(small?classic_addr14(best[i]):best[i]);
        n=append(out,CALC_CAP,n,"\nNode ");
        n=decimal(out,CALC_CAP,n,best[i]/channels);
        n=append(out,CALC_CAP,n,"  C");
        n=decimal(out,CALC_CAP,n,best[i]%channels);
        n=append(out,CALC_CAP,n,"    ");
        n=vx_signed16(out,n,current-diff[i],0);
        n=append(out,CALC_CAP,n," -> ");
        n=vx_signed16(out,n,current,0);
        n=append(out,CALC_CAP,n,"    delta ");
        n=vx_signed16(out,n,diff[i],1);
    }
    append(out,CALC_CAP,n,"\n\nUse F8 > Compare to inspect all channels.");
}
#include "assistant17.inc"
#include "coach19.inc"
static const char *reply15(const char *q,const char *original,char *out){
    unsigned n=0;
    int small=topic15(q,"m12")&&!topic15(q,"m14");
    const char *coach=coach19(q,original,out);if(coach)return coach;
    if(match(q,"ollama"))return vx_provider17(original,out);
    if(str_eq(q,"context")||str_eq(q,"workspace context")||str_eq(q,"my workspace")){
        vx_workspace18(out);return "Workspace";
    }
    if(vx_analyze18(q,out))return "M14 analysis";
    if(vx_review18(q,out))return "Local code review";
    if(vx_help18(q,out))return "Desktop guide";
    if(vx_plan18(q,out))return "Desktop plan";
    if(vx_documents17(q,out))return "Local files";
    if(vx_propose17(q,out))return "Desktop preview";
    if((topic15(q,"m14")||topic15(q,"m13")||topic15(q,"m12")||topic15(q,"node"))&&vx_node17(q,out,small))return small?"M12 node":"M14 node";
    if(topic15(q,"explain")||topic15(q,"fail")||topic15(q,"failure")||topic15(q,"failed")||topic15(q,"error")||topic15(q,"errors")){
        if(topic15(q,"error")||topic15(q,"errors")||topic15(q,"failed")||topic15(q,"fail")||topic15(q,"failure")||
           topic15(q,"diagnostics")||topic15(q,"checks")||topic15(q,"tests")){
            vx_explain17(q,out);return "Diagnostics";
        }
    }
    int math=ask_calc15(q,out);
    if(math)return math>0?"Calculator":"Calculator error";
    if(topic15(q,"previous question")||topic15(q,"last question")||topic15(q,"what did i ask")){
        const struct vxi_turn15 *last=vxi_turn15(0);
        append(out,CALC_CAP,0,last?last->question:"No earlier question in this session.");
        return "Session history";
    }
    int chip=topic15(q,"m14")||topic15(q,"m13")||topic15(q,"m12")||topic15(q,"m11")||topic15(q,"f8")||topic15(q,"coprocessor");
    int changes=topic15(q,"changes")||topic15(q,"changed")||topic15(q,"difference")||
                topic15(q,"compare")||topic15(q,"deltas")||topic15(q,"diff");
    if(chip||(changes&&topic15(q,"snapshot"))||str_eq(q,"what changed")){
        struct m11_metrics m;
        if(small)classic_measure17(&m);else m11_measure(&m);
        if(changes){vx_changes16(out,&m,small);return small?"M12 changes":"M14 changes";}
        n=append(out,CALC_CAP,n,small?"M12 is at tick ":"M14 is at tick ");
        n=decimal(out,CALC_CAP,n,m.tick);
        n=append(out,CALC_CAP,n,". ");
        n=decimal(out,CALC_CAP,n,m.active_nodes);
        n=append(out,CALC_CAP,n," of ");
        n=decimal(out,CALC_CAP,n,small?M12_NODES:M11_NODES);
        n=append(out,CALC_CAP,n," nodes are active (magnitude 0.25 or higher). ");
        if(m.marked){
            n=decimal(out,CALC_CAP,n,m.changed_words);
            n=append(out,CALC_CAP,n," words differ from the marked state. ");
        }
        append(out,CALC_CAP,n,"Choose Changes to compare channels or F8 to inspect the grid.");
        return small?"M12 snapshot":"M14 snapshot";
    }
    if(topic15(q,"memory")||topic15(q,"ram")||topic15(q,"f3")){
        n=decimal(out,CALC_CAP,n,(unsigned)(usable_kib/1024));
        n=append(out,CALC_CAP,n," MiB of usable guest memory. The kernel has allocated ");
        n=decimal(out,CALC_CAP,n,(unsigned)allocated_pages);
        append(out,CALC_CAP,n," pages. View memory in System Center with F3.");
        return "Guest memory";
    }
    if(topic15(q,"storage")||topic15(q,"disk")||topic15(q,"save")||topic15(q,"files")||topic15(q,"f2")){
        unsigned records=0;
        for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used)records++;
        n=decimal(out,CALC_CAP,n,records);
        n=append(out,CALC_CAP,n," of ");
        n=decimal(out,CALC_CAP,n,MC_FILES);
        n=append(out,CALC_CAP,n," RAM file records in use. ");
        if(recovery_mode)append(out,CALC_CAP,n,"Recovery mode is active. Disk saves are disabled.");
        else if(!diskready)append(out,CALC_CAP,n,"No writable data disk is ready. RAM changes are lost on restart.");
        else{
            n=append(out,CALC_CAP,n,"Disk generation ");
            n=decimal(out,CALC_CAP,n,diskgen);
            append(out,CALC_CAP,n,". Save work inside each app, then select Save disk and wait for confirmation.");
        }
        return "Guest storage";
    }
    if(topic15(q,"tests")||topic15(q,"diagnostics")||topic15(q,"f6")){
        if(suite)summary(out,CALC_CAP);
        else append(out,CALC_CAP,0,"No test results yet. Open System Center with F6 to inspect diagnostics.");
        return "Last test suite";
    }
    if(topic15(q,"uptime")||topic15(q,"how long has")||topic15(q,"f1")){
        uint64_t elapsed=timer_ticks/100;
        n=append(out,CALC_CAP,n,"Guest uptime is ");
        n=decimal(out,CALC_CAP,n,(unsigned)(elapsed/60));
        n=append(out,CALC_CAP,n," min ");
        n=decimal(out,CALC_CAP,n,(unsigned)(elapsed%60));
        append(out,CALC_CAP,n," sec. Press F1 for the system monitor.");
        return "Guest clock";
    }
    if(topic15(q,"keyboard")||topic15(q,"shortcuts")||topic15(q,"system center")||topic15(q,"function keys")){
        append(out,CALC_CAP,0,"Ctrl+Alt+R opens advanced controls, including the Workbench and App Center. System Center groups F1 Monitor, F2 Files, F3 Memory, F4 Graphics, F5 Jobs, F6 Tests, F7 Studio, F8 M14, F9 Network, F10 Logs, F11 Storage and F12 Recovery. Ctrl+Alt+H opens Home. Ctrl+Alt+I opens this assistant.");
        return "Desktop guide";
    }
    if(topic15(q,"home")||topic15(q,"desktop")||topic15(q,"solo")){
        append(out,CALC_CAP,0,"Choose Home or press Ctrl+Alt+H. Ctrl+Alt+N creates a document. Ctrl+Alt+F opens Files. Ctrl+Alt+S commits your work to a writable data disk.");
        return "Desktop guide";
    }
    if(topic15(q,"help")||topic15(q,"vxi8")||topic15(q,"vxi9")||topic15(q,"vxi10")||topic15(q,"vxi11")||topic15(q,"what can you do")){
        append(out,CALC_CAP,0,"Try Generate ASM, Debug workbench, Plan experiment, Review tab 1, Analyze M14, M14 node 511, Troubleshoot sound, Remember trial 1, Recall or Open Paint then Calendar.\n\nSave chat creates a guest archive. Choose Save disk to keep it after restart. Search saved chats in the top bar. This ISO runs offline. Other questions use a small offline model. Verify its replies.");
        return "Assistant guide";
    }
    if(topic15(q,"model")){
        append(out,CALC_CAP,0,"The original VXi8 checkpoint has 126,720 binary16 parameters, two layers, four heads and a 160-byte context. VXi11 includes a 599,040-parameter next-word network for desktop help, a 199,711-parameter navigation network and local tools.");
        return "Model details";
    }
    if(!vxi_generate(original,out,81)){
        append(out,CALC_CAP,0,"No printable model reply. Try a shorter question or ask for help.");
        return "Model limit";
    }
    return "Local model";
}
static void ask15(const char *question){
    offer17=0;revision17++;
    if(provider_contains18(question))question="Credential omitted. Use the masked provider key field.";
    unsigned len=0;
    while(question[len])len++;
    while(len&&question[len-1]==' ')len--;
    struct vxi_turn15 *turn=&turns15[next_turn15];
    if(turn==waiting17)waiting17=0;
    unsigned copied=0;
    while(copied<len&&copied<VX_PROMPT15){turn->question[copied]=question[copied];copied++;}
    turn->question[copied]=0;
    if(!len){
        turn->source="Assistant guide";
        append(turn->answer,CALC_CAP,0,"Enter a question or choose a topic below.");
    }else if(len>VX_PROMPT15){
        turn->source="Input limit";
        append(turn->answer,CALC_CAP,0,"Use up to 240 characters for tools and 141 for the local model.");
    }else{
        char lower[VX_PROMPT15+1];
        for(unsigned i=0;i<len;i++){
            char c=question[i];
            lower[i]=c>='A'&&c<='Z'?c+32:c;
        }
        while(len&&(lower[len-1]=='?'||lower[len-1]==' '))len--;
        lower[len]=0;
        turn->source=reply15(lower,turn->question,turn->answer);
    }
    next_turn15=(next_turn15+1)%VX_HISTORY15;
    if(turn_count15<VX_HISTORY15)turn_count15++;
    if(str_eq(turn->source,"Local model"))print("VXi8 / local generation\n");
    else{print("VXi11 / ");print(turn->source);print("\n");}
    print(turn->answer);print("\n");remember(turn->question,turn->answer);
    /* Inspecting a snapshot must leave the measured chip unchanged. */
    if(!offer17&&!str_eq(turn->source,"M12 node")&&!str_eq(turn->source,"M12 changes")&&!str_eq(turn->source,"M12 snapshot")&&
       !str_eq(turn->source,"M14 analysis")&&!str_eq(turn->source,"Workspace")&&!str_eq(turn->source,"M14 node")&&!str_eq(turn->source,"M14 changes")&&!str_eq(turn->source,"M14 snapshot"))
        m11_event(3,0,M11_Q/4);
}

void ai_command(const char *args) {
    const char *arg;
    if ((arg=match(args,"test"))) { if(run_suite(arg)) next_test(); return; }
    if (str_eq(args,"quick")) { lab_run("quick"); return; }
    if (str_eq(args,"report")) { report(1); return; }
    if (str_eq(args,"compare")) { compare(); return; }
    if (str_eq(args,"next")) { next_test(); return; }
    if ((arg=match(args,"save"))) { export_report(arg); return; }
    if ((arg=match(args,"ask"))) { ask15(arg);return; }
    if (str_eq(args,"clear")) {vxi_clear15();print("Assistant history cleared.\n");return;}
    if ((arg=match(args,"proc")) || (arg=match(args,"/proc"))) {
        char out[2800];
        int ok=calc_eval(arg,out,sizeof out);
        if (!ok) print("Input error  ");
        print(out); print("\n");
        if (ok) { remember(arg,out); m11_event(3,1,M11_Q/8); }
        return;
    }
    if ((arg=match(args,"memory")) || (arg=match(args,"/memory"))) {
        unsigned found=0;
        for (unsigned i=entries>MEMORY?entries-MEMORY:0;i<entries;i++) {
            const char *s=memory[i%MEMORY];
            if (contains(s,arg)) { print(s); print("\n"); found=1; }
        }
        if (!found) print("No matching session entries.\n");
        return;
    }
    if (str_eq(args,"sys") || str_eq(args,"/sys")) {
        print("x86-64   RAM KiB ");print_num(usable_kib);
        print("   Pages in use ");print_num(allocated_pages);
        print("\nM14 tick "); print_num(m11_ticks());
        print("   Studio fields "); print_num(studio_generation());
        print("   Apps "); print_num(app_launches); print("\n");
        return;
    }
    if (str_eq(args,"model") || str_eq(args,"/model")) {
        print("VXi8 / 126720 binary16 parameters / 2 layers / 4 heads\n"
              "160 byte context / greedy / 80 byte reply limit\nVXi11 includes a 599,040-parameter next-word network for desktop help, a 199,711-parameter navigation network and local tools.\n");
        return;
    }
    print("VXi11   local model, tools and diagnostics\n"
          "ai test   ai quick   ai report   ai compare   ai next   ai save NAME\n"
          "ai ask hi   ai ask help   ai proc help   ai memory   ai clear   ai model   ai sys\n"
          "Check results come from the tests. Model text may be wrong.\n");
}

void studio_route(const char *args) {
    unsigned before=studio_generation();
    const char *arg=match(args,"app");
    if (arg) desktop_inspect(arg);
    else if ((arg=match(args,"export"))) desktop_export(arg);
    else if (str_eq(args,"plot")) {
        if (!studio_cell_count()) print("Generate a field first with studio gen 4x4 3 test.\n");
        else {print("Hex Studio byte map. Type to return to the terminal.\n");display_plot();}
    }
    else if (str_eq(args,"last")) desktop_inspect(0);
    else if (str_eq(args,"m14")||str_eq(args,"m12")||str_eq(args,"m11")) {
        uint32_t *snapshot=(uint32_t *)trace_scratch19;
        int small=!str_eq(args,"m14");
        unsigned words=small?M12_WORDS:M11_WORDS;
        for (unsigned i=0;i<words;++i) snapshot[i]=(uint32_t)m11_read(small?classic_addr14(i):i);
        studio_app(small?"M12 snapshot":"M14 snapshot",(const uint8_t*)snapshot,words*sizeof *snapshot);
    } else {
        if (!*args || str_eq(args,"help"))
            print("studio last   studio app files   studio m14\nstudio plot   studio export NAME\n");
        studio_command(args);
    }
    if (before!=studio_generation()) {
        int v=(int)studio_byte(0,0)*256+(int)studio_byte(0,1);
        m11_event(4,0,v);
    }
}
