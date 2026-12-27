/* Links between Studio, the graph, the Lab, the project library and circuits.
   The inspector accepts numeric literals only. It never runs source text. */
typedef struct {
    char log[MC_DATA];
    unsigned ready,stale,clipped,failed,line,paused;
} NxConsole;
static NxConsole consoles[NPROJECTS][NTABS];
static NxConsole *tab_console(void){return &consoles[active_project][project()->tab];}
static void tab_output(int stopped){
    if(!editor_run)return;
    NxConsole *c=tab_console();copy(c->log,nx.log);
    c->ready=1;c->stale=0;c->clipped=nx.overflow;c->paused=nx.running&&!stopped;
    c->failed=stopped||nx.err;c->line=nx.err?nx.line:0;
    if(!c->paused)editor_run=0;
}
static void tab_changed(void){tab_console()->stale=1;tape()->earlier=1;}
static void project_changed(void){
    memset(consoles[active_project],0,sizeof consoles[active_project]);
    memset(recordings[active_project],0,sizeof recordings[active_project]);
}
static int console_command(const char *s){
    NxConsole *c=tab_console();
    if(!c->ready){print("Run this tab first\n");return 1;}
    if(str_eq(s,"error")){
        if(c->stale||!c->line)print("No current error location\n");
        else{screen_line=c->line;screen_mode=1;print("Line ");print_num(c->line);putc('\n');}
        return 1;
    }
    if(c->stale)print("Earlier revision\n");
    print(c->log);if(c->clipped)print("[truncated]\n");
    if(c->paused)print("Execution suspended\n");
    if(c->line&&!c->stale)print("console error jumps to the reported line\n");
    return 1;
}
static int lab_number(const char **input,double *out){
    const char *s=*input;
    int sign=*s=='-'?-1:1;
    if(*s=='+'||*s=='-')s++;
    unsigned digits=0;
    double v=0;
    while(digit(*s)){if(++digits>64)return 0;v=10*v+(*s++-'0');}
    if(*s=='.'){
        s++;double f=.1;
        while(digit(*s)){if(++digits>64)return 0;v+=(*s++-'0')*f;f*=.1;}
    }
    if(!digits)return 0;
    if(*s=='e'||*s=='E'){
        s++;int neg=*s=='-';if(neg||*s=='+')s++;
        if(!digit(*s))return 0;
        unsigned e=0;
        while(digit(*s)){e=e*10+*s++-'0';if(e>300)return 0;}
        while(e--)v*=neg?.1:10;
    }
    if(v>=1e12)return 0;
    *out=sign*v;*input=s;return 1;
}
/* In editor mode, require a single bracketed declaration on one line.
   Output mode also accepts numbers separated by whitespace or commas. */
static unsigned lab_parse(const char *s,double *values,int editor){
    s=editor?spaces(s):jwhite(s);
    int list=*s=='[';
    if(editor&&!list)return 0;
    if(list)s=editor?spaces(s+1):jwhite(s+1);
    unsigned n=0;
    for(;;){
        if(n==200||!lab_number(&s,&values[n]))return 0;
        n++;
        const char *end=s;s=editor?spaces(s):jwhite(s);
        if(*s==','){s=editor?spaces(s+1):jwhite(s+1);continue;}
        if(!editor&&s!=end&&*s&&*s!=']')continue;
        break;
    }
    if(list){if(*s!=']')return 0;s++;}
    if(editor){
        s=spaces(s);if(*s==';')s=spaces(s+1);
        if(*s&&*s!='\n'&&!starts(s,"//"))return 0;
    }else if(*jwhite(s))return 0;
    return n>=2?n:0;
}
typedef struct {char name[32];unsigned line,kind,off,n;} NxSymbol;
static const char *const symbol_kinds[]={"let","var","func","class","module"};
static NxSymbol symbols[384];
static unsigned symbol_count;
static double lab_values[200];
static void scan_symbols(void){
    const char *s=nx.source;unsigned line=1;
    symbol_count=0;
    while(*s&&symbol_count<LEN(symbols)){
        const char *p=spaces(s),*start=p;
        if(starts(p,"export")&&(p[6]==' '||p[6]=='\t'))p=spaces(p+6);
        for(unsigned k=0;k<LEN(symbol_kinds);k++){
            const char *kind=symbol_kinds[k];
            if(!starts(p,kind))continue;
            p+=length(kind);
            if(*p!=' '&&*p!='\t')break;
            p=spaces(p);start=p;if(!alpha(*p))break;
            while(alpha(*p)||digit(*p))p++;
            if(p-start>31)break;
            NxSymbol *t=&symbols[symbol_count++];
            *t=(NxSymbol){.line=line,.kind=k};memcpy(t->name,start,p-start);
            p=spaces(p);
            if(k<2&&*p=='='){
                t->off=p+1-nx.source;
                t->n=lab_parse(p+1,lab_values,1);
            }
            break;
        }
        while(*s&&*s!='\n')s++;
        if(*s)s++;
        line++;
    }
}
static void editor_reset(void);
static void source_changed(void){
    editor_reset();
    if(screen_mode==8)scan_symbols();
    screen_line=0;
}
static void symbol_view(const char *target){
    scan_symbols();
    if(*target){
        for(unsigned i=0;i<symbol_count;i++)if(str_eq(target,symbols[i].name)){
            screen_mode=1;screen_line=symbols[i].line;
            print(target);print("  line ");print_num(screen_line);putc('\n');return;
        }
        print("No matching declaration\n");return;
    }
    screen_mode=8;screen_line=0;
    print_num(symbol_count);print(" declarations. Click to jump.\njump NAME   lab source NAME\n");
}
static double lab_median(double *v,unsigned n){return (v[n/2]+v[(n-1)/2])/2;}
static void lab_fmt(double x){char buf[40];fmt(buf,x);aws(buf);}
static void lab_profile(const char *path){
    unsigned n=nx.chart_n;
    if(n<2||n>200){print("Lab uses 2 to 200 numbers below 1e12\n");return;}
    double sorted[200],*x=nx.chart;
    for(unsigned i=0;i<n;i++){
        if(mag(x[i])>=1e12){print("Values must be below 1e12\n");return;}
        sorted[i]=x[i];
    }
    sort(sorted,n);
    double mean=total(sorted,n)/n,median=lab_median(sorted,n);
    double q1=lab_median(sorted,n/2),q3=lab_median(sorted+(n+1)/2,n/2),iqr=q3-q1;
    Sum sq={0};
    for(unsigned i=0;i<n;i++)accumulate(&sq,(x[i]-mean)*(x[i]-mean));
    double sum=sq.s+sq.err;
    archive_doc.error=archive_doc.size=0;
    aws("{\"stats\":{\"count\":");awn(n);aws(",\"mean\":");lab_fmt(mean);
    aws(",\"median\":");lab_fmt(median);aws(",\"min\":");lab_fmt(sorted[0]);aws(",\"max\":");lab_fmt(sorted[n-1]);
    aws(",\"stdev\":");lab_fmt(root(sum/(n-1)));
    aws("},\"profile\":{\"count\":");awn(n);aws(",\"mean\":");lab_fmt(mean);aws(",\"median\":");lab_fmt(median);
    aws(",\"stddev_population\":");lab_fmt(root(sum/n));
    aws(",\"q1\":");lab_fmt(q1);aws(",\"q3\":");lab_fmt(q3);aws(",\"iqr\":");lab_fmt(iqr);
    aws(",\"outliers\":[");unsigned count=0;
    for(unsigned i=0;i<n;i++)if(x[i]<q1-1.5*iqr||x[i]>q3+1.5*iqr){
        if(count++>=100)continue;
        if(count>1)awc(',');
        aws("{\"index\":");awn(i);aws(",\"value\":");lab_fmt(x[i]);awc('}');
    }
    aws("],\"outlier_count\":");awn(count);aws("}}");archive_doc.buf[archive_doc.size]=0;
    if(*path){plan_write(path);return;}
    const char *labels[]={"Mean ","Median ","Q1 ","Q3 ","IQR ","Sample SD ","Population SD "};
    double values[]={mean,median,q1,q3,iqr,root(sum/(n-1)),root(sum/n)};
    for(unsigned i=0;i<LEN(labels);i++){
        char buf[40];fmt(buf,values[i]);print(labels[i]);print(buf);putc('\n');
    }
    print("Outliers ");print_num(count);
    if(count)for(unsigned i=0;i<n;i++)if(x[i]<q1-1.5*iqr||x[i]>q3+1.5*iqr){putc(' ');print_num(i);}
    putc('\n');
}
static void lab_flow(void){
    if(nx.running||nx.chart_n<2||nx.chart_n>200){print("Stop VM and select 2 to 200 numbers\n");return;}
    for(unsigned i=0;i<nx.chart_n;i++)if(mag(nx.chart[i])>=1e12){print("Values must be below 1e12\n");return;}
    apply_pipeline(nx.chart,nx.chart_n,pipelines[active_project],1);
}
static void lab_gates(const char *arg){
    int n=parse_num(&arg);
    if(n<1||n>5||*arg||nx.running||nx.overflow||nx.err){print("Use lab gates 1..5 after printing gate text\n");return;}
    const char *s=spaces(nx.log);
    unsigned size=length(s);
    while(size&&(s[size-1]=='\n'||s[size-1]==' '||s[size-1]=='\r'))size--;
    if(!size||size>3000){print("Expected 1..3000 gate characters\n");return;}
    memcpy(nx_scratch,s,size);nx_scratch[size]=0;
    if(simulate_circuit(n,nx_scratch)){screen_mode=0;chart_point=0;}
}
static int lab_command(const char *s){
    const char *a,*b;
    if((a=prefix(s,"console")))return console_command(a);
    if(str_eq(s,"symbols")){symbol_view("");return 1;}
    if((a=prefix(s,"jump"))){symbol_view(a);return 1;}
    if(!(a=prefix(s,"lab")))return 0;
    if((b=prefix(a,"save"))){lab_profile(b);return 1;}
    if((b=prefix(a,"gates"))){lab_gates(b);return 1;}
    if(str_eq(a,"flow")){lab_flow();return 1;}
    unsigned n=0;
    if((b=prefix(a,"source"))){
        scan_symbols();
        for(unsigned i=0;i<symbol_count;i++)if(symbols[i].n&&str_eq(b,symbols[i].name)){
            n=lab_parse(nx.source+symbols[i].off,lab_values,1);break;
        }
    }else if(str_eq(a,"output")||str_eq(a,"console")){
        NxConsole *c=tab_console();
        if(*a=='c'){
            if(c->ready&&!c->stale&&!c->failed&&!c->paused&&!c->clipped&&length(c->log)<=8000)n=lab_parse(c->log,lab_values,0);
        }else if(!nx.overflow&&!nx.running&&!nx.err&&length(nx.log)<=8000)n=lab_parse(nx.log,lab_values,0);
    }else if(str_eq(a,"profile")){lab_profile("");return 1;}
    else{
        print("lab source NAME / output / console\nlab profile / save FILE / flow\nlab gates QUBITS uses printed gates\n");return 1;
    }
    if(n<2){print("Expected 2 to 200 complete numeric values\n");return 1;}
    chart(lab_values,n);screen_mode=0;chart_point=0;lab_profile("");return 1;
}
static void lab_script(NxArchive *c,NxResult *r){
    if(!r->n||nx.running){print("Stop VM and select a dataset\n");return;}
    unsigned i=0;commit_editor();
    while(i<NTABS&&(project()->doc[i].text[0]||project()->doc[i].title[0]))i++;
    if(i==NTABS){print("No unused tab\n");return;}
    archive_doc.size=archive_doc.error=0;aws("let data = [");
    for(unsigned j=0;j<r->n;j++){
        if(j)awc(',');
        lab_fmt(c->data[r->off+j]);
    }
    aws("];\nprint(mean(data));\nprint(max(data));");archive_doc.buf[archive_doc.size]=0;
    if(archive_doc.size>=NX_MAX_SOURCE){print("Generated source too large\n");return;}
    select_tab(active_project,i);copy(nx.source,archive_doc.buf);copy(draft()->title,"dataset1.hex");draft()->title[7]+=i;
    draft()->nsteps=draft()->nb=0;edited();screen_mode=1;screen_line=0;
    if(r->n>STACK)print("This literal exceeds the VM evaluation stack\n");
}
static int lab_library(const char *arg){
    const char *a;NxArchive *c=collection();
    if((a=prefix(arg,"output"))||(a=prefix(arg,"circuit"))){
        if(!*a||length(a)>128||c->nresults>=LEN(c->results)){print("Check title or library capacity\n");return 1;}
        int gates=*arg=='c';
        archive_doc.size=archive_doc.error=0;
        if(gates){
            if(!simulate_circuit(c->qubits,c->gates))return 1;
            aws("{\"qubits\":");awn(c->qubits);aws(",\"gates\":");awq(c->gates);awc('}');
        }else{
            if(nx.running||nx.overflow||!nx.used){print("Choose complete output first\n");return 1;}
            awq(nx.log);
        }
        NxResult *r=&c->results[c->nresults];
        *r=(NxResult){.off=c->count,.at=nx_clock*10,.n=gates?nx.chart_n:0};
        if(r->n>LEN(c->data)-c->count||!arc_detail(c,r,archive_doc.buf,archive_doc.size)){
            print("Result storage full\n");return 1;
        }
        for(unsigned j=0;j<r->n;j++)c->data[c->count++]=nx.chart[j];
        copy(r->title,a);c->nresults++;print("Result stored\n");return 1;
    }
    const char *const ops[]={"profile","flow","save","show","open","load"};
    a=arg;int op=word(&a,ops,LEN(ops));if(op<0)return 0;
    int i=parse_num(&a);
    if(i<1||(unsigned)i>c->nresults||(op!=2&&*a)){print("Check result number\n");return 1;}
    NxResult *r=c->results+i-1;
    if(op<2){
        if(r->n<2||r->n>200){print("Choose 2 to 200 samples\n");return 1;}
        chart(c->data+r->off,r->n);screen_mode=0;chart_point=0;
        if(op)lab_flow();else lab_profile("");
    }else if(op==2||op==3){
        archive_doc.size=archive_doc.error=0;arc_result(c,r);
        if(op==2)plan_write(a);
        else{
            unsigned n=archive_doc.size;
            if(n>2048)n=2048;
            archive_doc.buf[n]=0;print(archive_doc.buf);
            if(n<archive_doc.size)print("... use library save for full JSON");
            putc('\n');
        }
    }else if(op==4)lab_script(c,r);
    else{
        Span item={c->details+r->detail,c->details+r->detail+(r->nbytes?r->nbytes-1:0)};
        unsigned q;
        if(!r->nbytes||!jget(item,"qubits",5,&q)||!q||!jcopy(jfind(item,"gates"),nx_scratch,3001)){
            print("Choose a stored circuit\n");return 1;
        }
        if(simulate_circuit(q,nx_scratch)){screen_mode=0;chart_point=0;}
    }
    return 1;
}
