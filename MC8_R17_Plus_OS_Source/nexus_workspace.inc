/* Session tabs are independent of the RAMFS. Use save for individual files or
 * pack/unpack to persist a small project. Serialization is length-delimited
 * and validated into a separate staging project before changing drafts. */
enum {NPROJECTS=4,NTABS=6};
typedef struct {char title[81],text[NX_MAX_SOURCE];unsigned pos,anchor,base,breaks[128],nb,step_points[20],nsteps;} Document;
typedef struct {unsigned tab,used;char bases[400*1024];Document doc[NTABS];} Project;
static Project projects[NPROJECTS],snapshots[NPROJECTS],staged;
static unsigned recovery_project;
static unsigned snapped[NPROJECTS],has_undo[NPROJECTS][NTABS],workspace_ready;
static char previous[NPROJECTS][NTABS][NX_MAX_SOURCE];
static Project *project(void){return &projects[active_project];}
static Document *draft(void){return &project()->doc[project()->tab];}
#include "nexus_cursor.inc"
static void commit_editor(void){cursor_limit(draft(),nx.source);copy(draft()->text,nx.source);}
static void tab_changed(void);
static void project_changed(void);
static void checkpoint_editor(void){
    tab_changed();
    unsigned i=project()->tab;
    copy(previous[active_project][i],nx.source);has_undo[active_project][i]=1;
}
static void prepare(void){
    if(workspace_ready)return;
    workspace_ready=1;copy(draft()->title,"main.hex");commit_editor();
}
static void select_tab(unsigned p,unsigned t){
    if(nx.running){print("Stop active execution before switching tabs\n");return;}
    commit_editor();active_project=p;project()->tab=t;copy(nx.source,draft()->text);
    print("Project ");print_num(p+1);print("  tab ");print_num(t+1);print("  ");
    edited();
}
static void tabs(void){
    commit_editor();print("Project ");print_num(active_project+1);putc('\n');
    for(unsigned i=0;i<NTABS;i++){
        Document *d=&project()->doc[i];
        print(i==project()->tab?"> ":"  ");print_num(i+1);print("  ");
        print(*d->title?d->title:"untitled");print("  ");print_num(length(d->text));print(" bytes\n");
    }
}
static void copy_project(Project *d,const Project *s){
    if(d==s)return;
    d->tab=s->tab;d->used=s->used;memcpy(d->bases,s->bases,s->used);
    for(unsigned i=0;i<NTABS;i++){
        copy(d->doc[i].title,s->doc[i].title);
        copy(d->doc[i].text,s->doc[i].text);
        d->doc[i].pos=s->doc[i].pos;d->doc[i].anchor=s->doc[i].anchor;
        d->doc[i].base=s->doc[i].base;
        d->doc[i].nb=s->doc[i].nb;
        d->doc[i].nsteps=s->doc[i].nsteps;
        for(unsigned j=0;j<d->doc[i].nsteps;j++)d->doc[i].step_points[j]=s->doc[i].step_points[j];
        for(unsigned j=0;j<d->doc[i].nb;j++)d->doc[i].breaks[j]=s->doc[i].breaks[j];
    }
}
static void replace_project(const Project *input){
    if(nx.running){print("Stop execution before restoring\n");return;}
    commit_editor();
    copy_project(&staged,input);
    copy_project(&snapshots[active_project],project());snapped[active_project]=1;
    if(recovery_project==active_project+1)recovery_project=0;
    project_changed();copy_project(project(),&staged);
    for(unsigned i=0;i<NTABS;i++)has_undo[active_project][i]=0;
    copy(nx.source,draft()->text);edited();
}
static void pack(const char *name){
    commit_editor();
    unsigned n=6;
    for(unsigned i=0;i<NTABS;i++)
        n+=3+length(project()->doc[i].title)+length(project()->doc[i].text);
    if(n>MC_DATA){print("Project too large. Save individual tabs.\n");return;}
    uint8_t *b=(uint8_t*)nx_scratch;
    copy(nx_scratch,"HNX6");b[4]=project()->tab;b[5]=NTABS;
    unsigned p=6;
    for(unsigned i=0;i<NTABS;i++){
        Document *d=&project()->doc[i];unsigned t=length(d->title),m=length(d->text);
        b[p++]=t;b[p++]=m&255;b[p++]=m>>8;
        for(unsigned j=0;j<t;j++)b[p++]=d->title[j];
        for(unsigned j=0;j<m;j++)b[p++]=d->text[j];
    }
    if(ram_binary(name,b,n))print("Packed in RAM. Use !save for disk.\n");
}
static int unpack(const char *name){
    int f=ram_index(name);
    if(f<0||!ramfiles[f].binary)return 0;
    unsigned n=ramfiles[f].length;
    uint8_t *b=(uint8_t*)ramfiles[f].data;
    if(n<6||n>MC_DATA||b[0]!='H'||b[1]!='N'||b[2]!='X'||b[3]!='6'||b[4]>=b[5]||!b[5]||b[5]>NTABS)return 0;
    unsigned p=6;memset(&staged,0,sizeof staged);staged.tab=b[4];
    for(unsigned i=0;i<NTABS;i++){
        if(p+3>n)return 0;
        unsigned t=b[p],m=b[p+1]+256*b[p+2];p+=3;
        Document *d=&staged.doc[i];d->nb=d->nsteps=0;
        if(t>=sizeof(d->title)||m>=MC_DATA||p+t+m>n)return 0;
        for(unsigned j=0;j<t+m;j++){
            unsigned c=b[p++];
            if((c<32&&!(j>=t&&(c==9||c==10||c==13)))||c>126)return 0;
            if(j<t)d->title[j]=c;else d->text[j-t]=c;
        }
        d->title[t]=0;d->text[m]=0;
    }
    if(p!=n)return 0;
    replace_project(&staged);return 1;
}
static int starts(const char *s,const char *needle){
    while(*needle&&*s==*needle){s++;needle++;}
    return !*needle;
}
static void find_text(const char *q){
    if(!*q){print("find TEXT\n");return;}
    commit_editor();
    unsigned found=0;
    for(unsigned i=0;i<NTABS;i++){
        unsigned line=1;
        const char *p=project()->doc[i].text;
        while(*p){
            if(starts(p,q)){
                if(++found<=18){print("Tab ");print_num(i+1);print(" L");print_num(line);putc('\n');}
                p+=length(q);continue;
            }
            if(*p++=='\n')++line;
        }
    }
    print_num(found);print(" matches\n");
}
static void replace_text(const char *arg){
    char q[64];unsigned m=0;
    while(*arg&&*arg!=' '&&m+1<sizeof q)q[m++]=*arg++;
    if(!m||*arg!=' '){print("replace WORD replacement\n");return;}
    q[m]=0;const char *v=spaces(arg);unsigned size=length(v),n=0,count=0;
    if(size>=NX_MAX_SOURCE){print("Replacement too large\n");return;}
    const char *s=nx.source;
    while(*s){
        if(starts(s,q)){
            if(n+size>=NX_MAX_SOURCE){print("Editor full\n");return;}
            copy(nx_scratch+n,v);n+=size;s+=m;count++;
        }else{
            if(n+1>=NX_MAX_SOURCE){print("Editor full\n");return;}
            nx_scratch[n++]=*s++;
        }
    }
    if(count){
        checkpoint_editor();nx_scratch[n]=0;copy(nx.source,nx_scratch);edited();
    }
    print_num(count);print(" replacements\n");
}
static void complete(const char *q){
    static const char *const builtins[]={"func","let","class","super","this","try","throw","catch",
        "extends","print","for","while","else","wait_ms","mean","median","moving_mean","stdev",
        "abs","acos","asin","atan","atan2","ceil","cos","cumsum","degrees","diff","dot","exp",
        "floor","hypot","len","linspace","log","log10","max","min","percentile","pi","pstdev",
        "radians","range","round","sin","sorted","sqrt","sum","tan","variance","decimal_add",
        "decimal_mul","decimal_sub","decimal_div","decimal_sqrt","quantum","paint","cell","plot"};
    unsigned found=0;
    for(unsigned i=0;i<LEN(builtins);i++)if(starts(builtins[i],q)){
        print(builtins[i]);putc(' ');found++;
    }
    char names[32][32];unsigned count=0;
    const char *p=nx.source;
    while(*p&&count<32){
        if(!alpha(*p)){p++;continue;}
        const char *s=p++;while(alpha(*p)||digit(*p))p++;
        if(p-s>31||!starts(s,q)||length(q)>(unsigned)(p-s))continue;
        char *name=names[count];unsigned k=0;
        while(s<p)name[k++]=*s++;
        name[k]=0;unsigned dup=0;
        for(unsigned i=0;i<count;i++)if(str_eq(names[i],name))dup=1;
        for(unsigned i=0;i<LEN(builtins);i++)if(str_eq(builtins[i],name))dup=1;
        if(!dup){print(name);putc(' ');count++;found++;}
    }
    if(!found)print("No completions");
    putc('\n');
}
static void lint(void){
    unsigned line=1,col=0,warnings=0;
    for(const char *p=nx.source;*p;++p){
        if(*p=='\n'){++line;col=0;continue;}
        if((++col==161||*p=='\t')&&warnings++<12){
            print("Line ");print_num(line);print(*p=='\t'?"  tab\n":"  long line\n");
        }
    }
    if(compile(nx.source)){print("Compiled. Warnings ");print_num(warnings);putc('\n');}
}
static int workspace_command(const char *line){
    prepare();
    const char *a;
    if(str_eq(line,"tabs")||str_eq(line,"overview")){tabs();return 1;}
    if((a=prefix(line,"project"))||(a=prefix(line,"tab"))){
        unsigned p=line[0]=='p';int n=parse_num(&a);
        if(n<1||n>(p?NPROJECTS:NTABS)||*a)print("project 1..4   tab 1..6\n");
        else if(p)select_tab(n-1,projects[n-1].tab);
        else select_tab(active_project,n-1);
        return 1;
    }
    if((a=prefix(line,"title"))){
        if(length(a)>=sizeof(draft()->title))print("Max 80 characters\n");
        else{if(!str_eq(draft()->title,a))set_base(project(),draft(),0);copy(draft()->title,a);tabs();}
        return 1;
    }
    if(str_eq(line,"undo")){
        unsigned i=project()->tab;
        if(!has_undo[active_project][i])print("No prior revision in tab\n");
        else{
            tab_changed();char *other=previous[active_project][i];
            copy(nx_scratch,nx.source);copy(nx.source,other);copy(other,nx_scratch);edited();
        }
        return 1;
    }
    if(str_eq(line,"snapshot")){
        if(recovery_project==active_project+1)recovery_project=0;
        commit_editor();copy_project(&snapshots[active_project],project());
        snapped[active_project]=1;print("Project snapshot in memory\n");return 1;
    }
    if(str_eq(line,"restore")){
        if(!snapped[active_project])print("No project snapshot\n");
        else replace_project(&snapshots[active_project]);
        return 1;
    }
    if((a=prefix(line,"pack"))){pack(a);return 1;}
    if((a=prefix(line,"unpack"))){if(!unpack(a))print("Invalid HNX6 project\n");return 1;}
    if((a=prefix(line,"find"))){find_text(a);return 1;}
    if((a=prefix(line,"replace"))){replace_text(a);return 1;}
    if((a=prefix(line,"complete"))){complete(a);return 1;}
    if(str_eq(line,"lint")){lint();return 1;}
    if(str_eq(line,"trace")){
        unsigned n=nx.traced>LEN(nx.trace)?LEN(nx.trace):nx.traced;print("Statement lines\n");
        for(unsigned i=nx.traced-n;i<nx.traced;i++){print_num(nx.trace[i%LEN(nx.trace)]);putc(' ');}
        putc('\n');return 1;
    }
    if(str_eq(line,"workspace")){
        print("project 1..4   tab 1..6   tabs   title\n");
        print("snapshot  restore  pack NAME  unpack NAME\n");
        print("find TEXT  replace OLD NEW  undo\n");
        print("complete PREFIX  lint  trace  over\n");
        print("jobs  plugins  science  workflow\n");return 1;
    }
    if(str_eq(line,"new")||str_eq(line,"starter")||prefix(line,"add")||prefix(line,"edit")
          ||prefix(line,"del")||prefix(line,"load"))checkpoint_editor();
    return 0;
}
