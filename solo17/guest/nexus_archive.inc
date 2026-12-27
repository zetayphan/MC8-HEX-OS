/* HEX-NEXUS-12 archive. Never execute imported source, chat, schedules or
   manifests. Resolve names in the original project even on a queued job. */
typedef struct {char name[81];unsigned off;} NxFile;
typedef struct {char name[41],steps[64];} NxFlow;
typedef struct {char title[129];uint64_t at;unsigned n,off,detail,nbytes;} NxResult;
typedef struct {
    char name[81],folders[16][41],workname[81],steps[64],gates[3001];
    unsigned nfiles,nflows,nfolders,nresults,qubits;
    NxFile files[100];NxFlow flows[64];NxResult results[100];
    char code[640*1024];unsigned used;
    double data[32768];unsigned count;
    char details[192*1024];unsigned detail_size;
} NxArchive;
static NxArchive nx_archives[NPROJECTS],pending;
static struct {char buf[5*1024*1024];unsigned size,error;} archive_doc;
static NxArchive *collection(void){return nx_archives+active_project;}
static int arc_file(NxArchive *c,const char *name){
    for(unsigned i=0;i<c->nfiles;i++)if(str_eq(c->files[i].name,name))return (int)i;
    return -1;
}
static const char *archive_module(const char *name,int *file){
    unsigned pid=active_project;
    if(current!=&interactive)for(unsigned j=0;j<LEN(jobs);j++)
        if(current==background+j&&jobs[j].state==QUEUED)pid=jobs[j].project;
    NxArchive *c=nx_archives+pid;
    int i=arc_file(c,name);if(i<0)return 0;
    *file=MC_FILES+i;return c->code+c->files[i].off;
}
static int arc_name(const char *s,int simple){
    unsigned n=length(s);
    if(!n||n>(simple?40:80)||str_eq(s,".")||str_eq(s,"..")||str_eq(s,"__proto__")||
       str_eq(s,"constructor")||str_eq(s,"prototype"))return 0;
    for(;*s;s++)if(!alpha(*s)&&!digit(*s)&&*s!='-'&&(simple||*s!='.'))return 0;
    return 1;
}
static void awc(char ch){
    if(archive_doc.size<LEN(archive_doc.buf)-1)archive_doc.buf[archive_doc.size++]=ch;
    else archive_doc.error=1;
}
static void aws(const char *s){while(*s)awc(*s++);}
static void awn(uint64_t n){
    char buf[21];unsigned i=0;
    do{buf[i++]='0'+n%10;n/=10;}while(n);
    while(i)awc(buf[--i]);
}
static void awq(const char *s){
    awc('"');
    while(*s){
        char c=*s++;
        if(c=='\n')aws("\\n");
        else if(c=='\r')aws("\\r");
        else if(c=='\t')aws("\\t");
        else if(c=='\b')aws("\\b");
        else if(c=='\f')aws("\\f");
        else if((unsigned char)c<32){
            const char *hex="0123456789abcdef";
            aws("\\u00");awc(hex[c>>4]);awc(hex[c%16]);
        }else{
            if(c=='\\'||c=='"')awc('\\');
            awc(c);
        }
    }
    awc('"');
}
static void awsteps(const char *s){
    int ops[5],n=sequence(s,ops),first=1;
    awc('[');
    for(int j=0;j<n;j++)if(ops[j]!=2){
        if(!first)awc(',');
        awq(operations[ops[j]]);first=0;
    }
    awc(']');
}
#include "nexus_chat.inc"
/* Keep arbitrary JSON results from V12 as inert payloads. Only explicitly
   typed requests below interpret a stored dataset or quantum circuit. */
static int arc_detail(NxArchive *c,NxResult *r,const char *json,unsigned n){
    if(n+1>LEN(c->details)-c->detail_size)return 0;
    r->detail=c->detail_size;r->nbytes=n+1;
    memcpy(c->details+r->detail,json,n);c->details[r->detail+n]=0;c->detail_size+=n+1;
    return 1;
}
static void arc_result(NxArchive *c,NxResult *r){
    aws("{\"title\":");awq(r->title);aws(",\"at\":");awn(r->at);
    if(r->n){
        aws(",\"values\":[");
        for(unsigned j=0;j<r->n;j++){char buf[40];fmt(buf,c->data[r->off+j]);if(j)awc(',');aws(buf);}
        awc(']');
    }
    if(r->nbytes){aws(",\"result\":");aws(c->details+r->detail);}
    awc('}');
}
static void arc_write(const char *path,int include_chat){
    NxArchive *c=collection();commit_editor();
    archive_doc.error=archive_doc.size=0;
    aws("{\"format\":\"HEX-NEXUS-12\",\"name\":");awq(c->name[0]?c->name:"MC8");
    aws(",\"folders\":[");
    for(unsigned i=0;i<c->nfolders;i++){if(i)awc(',');awq(c->folders[i]);}
    aws("],\"files\":[");
    for(unsigned i=0;i<c->nfiles;i++){
        if(i)awc(',');
        awc('[');awq(c->files[i].name);awc(',');awq(c->code+c->files[i].off);awc(']');
    }
    aws("],\"flows\":[");
    for(unsigned i=0;i<c->nflows;i++){
        if(i)awc(',');
        awc('[');awq(c->flows[i].name);awc(',');awsteps(c->flows[i].steps);awc(']');
    }
    aws("],\"library\":[");
    for(unsigned i=0;i<c->nresults;i++){
        NxResult *r=c->results+i;
        if(i)awc(',');
        arc_result(c,r);
    }
    aws("],\"tabs\":{\"current\":");
    unsigned tab=0,count=0;char names[NTABS][81];
    for(unsigned i=0;i<NTABS;i++){
        Document *d=&project()->doc[i];
        if(!d->title[0]&&!d->text[0]&&project()->tab!=i)continue;
        if(project()->tab==i)tab=count;
        count++;
    }
    awn(tab);aws(",\"items\":[");count=0;
    for(unsigned i=0;i<NTABS;i++){
        Document *d=&project()->doc[i];
        if(!d->title[0]&&!d->text[0]&&project()->tab!=i)continue;
        char *name=names[count];
        if(*d->title)copy(name,d->title);
        else{copy(name,"tab1.hex");name[3]+=(char)i;}
        if(!arc_name(name,0)){print("Use valid tab titles\n");return;}
        for(unsigned k=0;k<count;k++)if(str_eq(name,names[k])){print("Duplicate tab title\n");return;}
        if(count++)awc(',');
        aws("{\"name\":");awq(name);aws(",\"code\":");awq(d->text);aws(",\"base\":");
        if(!d->base)aws("null");else awq(baseline(project(),d));
        aws(",\"pos\":");awn(cursor_convert(d->text,d->pos,1));aws(",\"lines\":[");
        for(unsigned j=0;j<d->nb;j++){if(j)awc(',');awn(d->breaks[j]);}
        aws("]}");
    }
    aws("]},\"workbench\":{\"name\":");awq(c->workname);aws(",\"steps\":");
    awsteps(pipelines[active_project]);awc('}');
    if(c->qubits){aws(",\"circuit\":{\"qubits\":");awn(c->qubits);aws(",\"gates\":");awq(c->gates);awc('}');}
    aws(",\"chat\":");
    if(include_chat)chat_encode(&chats[active_project]);else aws("{}");
    awc('}');
    if(archive_doc.error||mc_blob_write(path,(uint8_t*)archive_doc.buf,archive_doc.size)<0)print("Check size, file name or free space\n");
    else{print("V12 export bytes ");print_num(archive_doc.size);putc('\n');}
}
static int arc_steps(Span array,char *steps){
    if(!array.p||*array.p!='[')return 0;
    *steps=0;const char *cursor=0;Span val;unsigned mask=0;
    while(jnext(array,&cursor,0,&val)){
        unsigned i=0;while(i<LEN(operations)&&!jmatch(val,operations[i]))i++;
        if(i>=LEN(operations)||i==2||(mask&(1u<<i)))return 0;
        if(mask)copy(steps+length(steps)," ");
        copy(steps+length(steps),operations[i]);mask|=1u<<i;
    }
    return 1;
}
static int arc_float(Span src,double *out){
    if(!src.p||src.end-src.p>64)return 0;
    const char *s=src.p;int negative=*s=='-';s+=negative;
    if(!digit(*s))return 0;
    double n=0;
    while(digit(*s))n=n*10+*s++-'0';
    if(*s=='.'){
        double f=0.1;s++;
        while(digit(*s)){n+=(*s++-'0')*f;f*=.1;}
    }
    if(*s=='e'||*s=='E'){
        s++;int neg=*s=='-';if(neg||*s=='+')s++;
        unsigned exp=0;while(digit(*s)){exp=exp*10+*s++-'0';if(exp>300)return 0;}
        for(unsigned j=0;j<exp;j++)n*=neg?.1:10;
    }
    if(s!=src.end||n>=1e15)return 0;
    *out=negative?-n:n;return 1;
}
static NxArchive prior_archive;
static NxChat prior_chat;
static char prior_steps[64];
static void arc_swap(void){
    prior_archive=*collection();prior_chat=chats[active_project];
    copy(prior_steps,pipelines[active_project]);
    replace_project(&staged);*collection()=pending;chats[active_project]=chat_stage;
    copy(pipelines[active_project],pending.steps);
    recovery_project=active_project+1;
}
static int arc_read(const char *path){
    if(nx.running)return 0;
    int n=mc_blob_read(path,(uint8_t*)archive_doc.buf,LEN(archive_doc.buf)-1);
    if(n<=0)return 0;
    archive_doc.buf[n]=0;
    const char *start=jwhite(archive_doc.buf),*end=jskip(start,0),*it=0;
    if(!end||jwhite(end)!=archive_doc.buf+n)return 0;
    Span root={start,end},a,item,pair,key,val;
    NxArchive *c=&pending;memset(c,0,sizeof *c);memset(&staged,0,sizeof staged);
    if(!jmatch(jfind(root,"format"),"HEX-NEXUS-12")||!jcopy(jfind(root,"name"),c->name,sizeof c->name)||!*spaces(c->name))return 0;
    a=jfind(root,"folders");if(a.p&&*a.p!='[')return 0;
    while(jnext(a,&it,0,&item)){
        if(c->nfolders==LEN(c->folders)||!jcopy(item,c->folders[c->nfolders],41)||!arc_name(c->folders[c->nfolders],1))return 0;
        c->nfolders++;
    }
    for(int k=0;k<2;k++){
        a=jfind(root,k?"flows":"files");if(!a.p||*a.p!='[')return 0;
        it=0;
        while(jnext(a,&it,0,&pair)){
            const char *p=0;
            if(*pair.p!='['||!jnext(pair,&p,0,&key)||!jnext(pair,&p,0,&val)||jnext(pair,&p,0,&item))return 0;
            if(k){
                if(c->nflows>=LEN(c->flows))return 0;
                NxFlow *f=c->flows+c->nflows;
                if(!jcopy(key,f->name,sizeof f->name)||!arc_name(f->name,1)||!arc_steps(val,f->steps)||!f->steps[0])return 0;
                for(unsigned j=0;j<c->nflows;j++)if(str_eq(f->name,c->flows[j].name))return 0;
                c->nflows++;
            }else{
                if(c->nfiles>=LEN(c->files))return 0;
                NxFile *f=c->files+c->nfiles;
                if(!jcopy(key,f->name,sizeof f->name)||!arc_name(f->name,0)||arc_file(c,f->name)>=0||!jcopy(val,c->code+c->used,
                    LEN(c->code)-c->used<NX_MAX_SOURCE?LEN(c->code)-c->used:NX_MAX_SOURCE))return 0;
                f->off=c->used;c->used+=length(c->code+f->off)+1;
                c->nfiles++;
            }
        }
    }
    it=0;a=jfind(root,"library");if(!a.p||*a.p!='[')return 0;
    while(jnext(a,&it,0,&item)){
        if(c->nresults==LEN(c->results))return 0;
        NxResult *r=c->results+c->nresults++;r->off=c->count;
        if(!jcopy(jfind(item,"title"),r->title,sizeof r->title)||!jnum(jfind(item,"at"),UINT64_MAX,&r->at))return 0;
        Span details=jfind(item,"result");
        if(details.p&&!arc_detail(c,r,details.p,details.end-details.p))return 0;
        Span values=jfind(item,"values");const char *p=0;
        if(values.p&&*values.p!='['&&*values.p!='n')return 0;
        while(jnext(values,&p,0,&val)){
            if(r->n==CHART||c->count==LEN(c->data)||!arc_float(val,c->data+c->count))return 0;
            c->count++;
            r->n++;
        }
    }
    Span tabs=jfind(root,"tabs");a=jfind(tabs,"items");it=0;unsigned count=0;
    if(tabs.p&&*tabs.p!='n'&&(!a.p||*a.p!='['||!jget(tabs,"current",NTABS-1,&staged.tab)))return 0;
    while(jnext(a,&it,0,&item)){
        if(count>=NTABS)return 0;
        Document *d=staged.doc+count;Span base=jfind(item,"base"),lines=jfind(item,"lines");
        if(!jcopy(jfind(item,"name"),d->title,sizeof d->title)||!arc_name(d->title,0)||
           !jcopy(jfind(item,"code"),d->text,NX_MAX_SOURCE)||!base.p||(*base.p!='n'&&*base.p!='"')||!lines.p||*lines.p!='[')return 0;
        if(!nx_utf8(d->text))return 0;
        if(*base.p=='"'&&(!jcopy(base,nx_scratch,NX_MAX_SOURCE)||!nx_utf8(nx_scratch)||!set_base(&staged,d,nx_scratch)))return 0;
        if(jfind(item,"pos").p&&!jget(item,"pos",NX_MAX_SOURCE-1,&d->pos))return 0;
        d->pos=d->anchor=cursor_convert(d->text,d->pos,0);
        for(unsigned j=0;j<count;j++)if(str_eq(d->title,staged.doc[j].title))return 0;
        const char *p=0;uint64_t line;
        while(jnext(lines,&p,0,&val)){
            if(d->nb==LEN(d->breaks)||!jnum(val,200000,&line)||!line)return 0;
            d->breaks[d->nb++]=line;
        }
        count++;
    }
    if(staged.tab&&staged.tab>=count)return 0;
    if(!count&&c->nfiles){copy(staged.doc->title,c->files->name);copy(staged.doc->text,c->code+c->files->off);set_base(&staged,staged.doc,staged.doc->text);}
    a=jfind(root,"workbench");
    if(a.p&&*a.p!='n'&&(!jcopy(jfind(a,"name"),c->workname,sizeof c->workname)||!arc_steps(jfind(a,"steps"),c->steps)))return 0;
    a=jfind(root,"circuit");
    if(a.p&&*a.p!='n'&&(!jget(a,"qubits",5,&c->qubits)||!c->qubits||!jcopy(jfind(a,"gates"),c->gates,sizeof c->gates)))return 0;
    if(!chat_decode(jfind(root,"chat"),&chat_stage))return 0;
    arc_swap();
    print("Project loaded. No code started.\n");
    if(chat_stage.count)print("Remembered chat loaded locally\n");
    return 1;
}
/* Keep project files and series packed. Offsets always follow collection
   order, which also makes replacement and deletion reclaim all storage. */
static void arc_drop_file(NxArchive *c,unsigned id){
    unsigned at=c->files[id].off,n=length(c->code+at)+1;
    for(unsigned j=at+n;j<c->used;j++)c->code[j-n]=c->code[j];
    c->used-=n;c->nfiles--;
    for(unsigned j=id;j<c->nfiles;j++){
        c->files[j]=c->files[j+1];c->files[j].off-=n;
    }
}
static int arc_put_file(NxArchive *c,const char *name,const char *text){
    int i=arc_file(c,name);
    unsigned room=sizeof c->code-c->used;
    if(i>=0)room+=length(c->code+c->files[i].off)+1;
    else if(c->nfiles==LEN(c->files))return 0;
    if(length(text)+1>room||!arc_name(name,0))return 0;
    if(i>=0)arc_drop_file(c,i);
    NxFile *f=c->files+c->nfiles++;copy(f->name,name);f->off=c->used;
    copy(c->code+f->off,text);c->used+=length(text)+1;return 1;
}
static void arc_drop_series(NxArchive *c,unsigned id){
    unsigned n=c->results[id].n,at=c->results[id].off;
    for(unsigned j=at+n;j<c->count;j++)c->data[j-n]=c->data[j];
    unsigned bytes=c->results[id].nbytes,off=c->results[id].detail;
    if(bytes)for(unsigned j=off+bytes;j<c->detail_size;j++)c->details[j-bytes]=c->details[j];
    c->detail_size-=bytes;c->count-=n;c->nresults--;
    for(unsigned j=id;j<c->nresults;j++){
        c->results[j]=c->results[j+1];c->results[j].off-=n;
        if(c->results[j].nbytes)c->results[j].detail-=bytes;
    }
}
static int lab_library(const char *arg);
static int simulate_circuit(unsigned n,const char *gates){
    if(n<1||n>5||nx.running){print("Set circuit or stop VM\n");return 0;}
    /* Avoid invalidating globals and watched lists in the foreground VM. */
    current=&assistant_vm;nx.capture=0;nx.np=nx.work=0;nx.err=0;
    Value p=circuit(n,gates);
    const char *why=nx.err;
    if(!why){show(p);putc('\n');}
    const double *values=data(p);current=&interactive;
    if(why){print("Circuit error  ");print(why);putc('\n');return 0;}
    NxArchive *c=collection();if(c->gates!=gates)copy(c->gates,gates);
    c->qubits=n;chart(values,p.size);return 1;
}
static int open_document(NxFile *f){
    const char *text=collection()->code+f->off;
    if(!set_base(project(),draft(),text)){print("Tab baseline pool full\n");return 0;}
    checkpoint_editor();copy(nx.source,text);copy(draft()->title,f->name);
    draft()->nb=draft()->nsteps=draft()->pos=draft()->anchor=0;edited();return 1;
}
static int archive_command(const char *s){
    const char *arg=prefix(s,"archive"),*a;NxArchive *c=collection();
    if(arg){
        if((a=prefix(arg,"import"))){if(!arc_read(a))print("Invalid or oversized V12 archive, or VM running\n");}
        else if((a=prefix(arg,"export")))arc_write(a,0);
        else if((a=prefix(arg,"share")))arc_write(a,1);
        else if((a=prefix(arg,"name"))&&*a&&length(a)<sizeof c->name){copy(c->name,a);print("Project named\n");}
        else if((a=prefix(arg,"put"))){
            if(!*a)a=draft()->title;
            if(!base_room(project(),draft(),nx.source)||!arc_put_file(c,a,nx.source))print("Invalid name or project file storage full\n");
            else{set_base(project(),draft(),nx.source);copy(draft()->title,a);print("Project file stored\n");}
        }else if((a=prefix(arg,"open"))||(a=prefix(arg,"drop"))){
            int i=arc_file(c,a);
            if(i<0||nx.running)print("Check filename and stop the VM\n");
            else if(*arg=='d'){arc_drop_file(c,i);print("Removed\n");}
            else{
                open_document(c->files+i);
            }
        }else if((a=prefix(arg,"folder"))&&arc_name(a,1)&&c->nfolders<LEN(c->folders)){
            copy(c->folders[c->nfolders++],a);print("Folder added\n");
        }else if((a=prefix(arg,"flow"))&&arc_name(a,1)){
            unsigned i=0;while(i<c->nflows&&!str_eq(c->flows[i].name,a))i++;
            const char *steps=pipelines[active_project];
            int ops[5],count=sequence(steps,ops);
            for(int j=0;j<count;j++)if(ops[j]==2)count=0;
            if(!count||i>=LEN(c->flows))print("Use workflow validate stats graph save first\n");
            else{
                if(i==c->nflows)c->nflows++;
                copy(c->flows[i].name,a);copy(c->flows[i].steps,steps);print("Saved workflow\n");
            }
        }else if((a=prefix(arg,"use"))){
            unsigned i=0;while(i<c->nflows&&!str_eq(c->flows[i].name,a))i++;
            if(i==c->nflows)print("Missing workflow\n");
            else{copy(pipelines[active_project],c->flows[i].steps);copy(c->workname,a);print(c->flows[i].steps);putc('\n');}
        }else if((a=prefix(arg,"circuit"))){
            if(*a){
                int n=parse_num(&a);
                if(n<1||n>5||length(a)>3000){print("archive circuit 2 H:0,CNOT:0:1\n");return 1;}
                simulate_circuit(n,a);
            }else simulate_circuit(c->qubits,c->gates);
        }else{
            print(*c->name?c->name:"MC8");print(" / V12\n");
            for(unsigned j=0;j<c->nfolders;j++){print(c->folders[j]);print("/\n");}
            for(unsigned j=0;j<c->nfiles;j++){print(c->files[j].name);print("   ");print_num(length(c->code+c->files[j].off));putc('\n');}
            for(unsigned j=0;j<c->nflows;j++){print(c->flows[j].name);print("   ");print(c->flows[j].steps);putc('\n');}
            print("archive name TITLE / folder NAME\narchive put / open / drop FILE\narchive flow / use NAME\narchive circuit [2 H:0,CNOT:0:1]\narchive import / export FILE\narchive share FILE includes chats\nlibrary   screen   breaks\n");
        }
        return 1;
    }
    if((arg=prefix(s,"library"))){
        if(lab_library(arg))return 1;
        if((a=prefix(arg,"add"))&&*a&&length(a)<129&&c->nresults<LEN(c->results)&&nx.chart_n){
            if(nx.chart_n>LEN(c->data)-c->count){print("Library storage full\n");return 1;}
            NxResult *r=&c->results[c->nresults++];*r=(NxResult){.off=c->count};c->count+=nx.chart_n;copy(r->title,a);r->n=nx.chart_n;r->at=nx_clock*10;
            for(unsigned j=0;j<r->n;j++)c->data[r->off+j]=nx.chart[j];
            print("Chart stored\n");
        }else if((a=prefix(arg,"plot"))||(a=prefix(arg,"drop"))||(a=prefix(arg,"csv"))){
            int i=parse_num(&a);
            if(i<1||(unsigned)i>c->nresults){print("Check result number\n");return 1;}
            NxResult *r=&c->results[i-1];
            if(*arg=='d'){arc_drop_series(c,i-1);print("Removed\n");}
            else if(*arg=='p'){
                if(r->n<2)print("No series\n");
                else{chart(c->data+r->off,r->n);print(r->title);putc('\n');}
            }else{
                archive_doc.size=archive_doc.error=0;aws("index,value\n");
                for(unsigned j=0;j<r->n;j++){char buf[40];fmt(buf,c->data[r->off+j]);awn(j);awc(',');aws(buf);awc('\n');}
                print(mc_blob_write(a,(uint8_t*)archive_doc.buf,archive_doc.size)>=0?"CSV written\n":"Check file name\n");
            }
        }else{
            for(unsigned i=0;i<c->nresults;i++){
                print_num(i+1);print("  ");print(c->results[i].title);print("  ");print_num(c->results[i].n);putc('\n');
            }
            print("library add TITLE / plot N / drop N\nlibrary csv N FILE / save N FILE\nlibrary output TITLE / circuit TITLE\nlibrary show N / open N / load N\nlibrary profile N / flow N\n");
        }
        return 1;
    }
    return 0;
}
