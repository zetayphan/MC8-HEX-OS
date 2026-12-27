/* Remember conversations per project. Imports never select a provider.
   Offline messages can be appended. Other threads are archival only. */
typedef struct {unsigned offset,assistant;} NxMessage;
typedef struct {char topic[192];unsigned count;NxMessage message[30];} NxThread;
typedef struct {NxThread thread[8];unsigned count,used;char data[131072];} NxChat;
static NxChat chats[NPROJECTS],chat_stage;
static Machine assistant_vm;
static NxThread *chat_offline(NxChat *c,int create){
    for(unsigned i=0;i<c->count;i++)if(str_eq(c->thread[i].topic,"offline"))return &c->thread[i];
    if(!create||c->count==LEN(c->thread))return 0;
    NxThread *t=&c->thread[c->count++];copy(t->topic,"offline");t->count=0;return t;
}
static void chat_encode(const NxChat *c){
    awc('{');
    for(unsigned i=0;i<c->count;i++){
        const NxThread *t=c->thread+i;
        if(i)awc(',');
        awq(t->topic);aws(":[");
        for(unsigned j=0;j<t->count;j++){
            const NxMessage *m=t->message+j;
            if(j)awc(',');
            aws("{\"role\":");awq(m->assistant?"assistant":"user");
            aws(",\"content\":");awq(c->data+m->offset);awc('}');
        }
        awc(']');
    }
    awc('}');
}
static int chat_decode(Span obj,NxChat *c){
    memset(c,0,sizeof *c);
    if(!obj.p)return 1;
    if(*obj.p!='{')return 0;
    const char *cursor=0;Span key,messages,msg;
    while(jnext(obj,&cursor,&key,&messages)){
        if(c->count==LEN(c->thread)||*messages.p!='[')return 0;
        NxThread *t=c->thread+c->count;
        if(!jcopy(key,t->topic,sizeof t->topic)||
           (!str_eq(t->topic,"offline")&&!starts(t->topic,"cloud.[")))return 0;
        for(unsigned i=0;i<c->count;i++)if(str_eq(c->thread[i].topic,t->topic))return 0;
        c->count++;
        const char *p=0;
        while(jnext(messages,&p,0,&msg)){
            if(t->count==LEN(t->message))return 0;
            Span role=jfind(msg,"role");
            unsigned assistant=jmatch(role,"assistant");
            if(!assistant&&!jmatch(role,"user"))return 0;
            if(!jcopy(jfind(msg,"content"),c->data+c->used,sizeof c->data-c->used))return 0;
            unsigned n=length(c->data+c->used);
            if(n>50000)return 0;
            t->message[t->count++]=(NxMessage){c->used,assistant};c->used+=n+1;
        }
    }
    return 1;
}
static void chat_compact(NxChat *c){
    unsigned n=0;
    for(unsigned i=0;i<c->count;i++)for(unsigned j=0;j<c->thread[i].count;j++){
        NxMessage *m=&c->thread[i].message[j];const char *s=c->data+m->offset;
        copy(chat_stage.data+n,s);m->offset=n;n+=length(s)+1;
    }
    memcpy(c->data,chat_stage.data,n);c->used=n;
}
static void chat_pair(const char *question,const char *reply){
    NxChat *c=chats+active_project;NxThread *t=chat_offline(c,1);
    unsigned need=length(question)+length(reply)+2;
    if(t){
        unsigned drop=t->count>28?t->count-28:0;
        unsigned room=sizeof c->data-c->used;
        for(unsigned i=0;i<t->count;i++){
            if(i>=drop&&room>=need)break;
            room+=length(c->data+t->message[i].offset)+1;
            drop=i+1>drop?i+1:drop;
        }
        if(room>=need){
            if(drop){
                t->count-=drop;
                for(unsigned i=0;i<t->count;i++)t->message[i]=t->message[i+drop];
                chat_compact(c);
            }
            for(unsigned i=0;i<2;i++){
                const char *s=i?reply:question;
                t->message[t->count++]=(NxMessage){c->used,i};
                copy(c->data+c->used,s);c->used+=length(s)+1;
            }
            return;
        }
    }
    print("Chat capacity reached. Reply not retained.\n");
}
static int chat_contains(const char *s,const char *term){
    for(;*s;s++){
        unsigned j=0;
        while(term[j]&&s[j]){
            char c=s[j];if(c>='A'&&c<='Z')c+=32;
            if(c!=term[j])break;
            j++;
        }
        if(!term[j])return 1;
    }
    return 0;
}
static void chat_answer(const char *s){
    Machine *m=&assistant_vm;
    current=m;nx_async=1;nx.used=nx.overflow=0;nx.log[0]=0;nx.capture=1;
    if(chat_contains(s,"review")||chat_contains(s,"check code")){
        const char *code=interactive.source;
        print("Review of ");print(draft()->title);print("  ");print_num(length(code));print(" bytes\n");
        if(!*code)print("Open a script or add statements before review.");
        else if(compile(code)){
            unsigned functions=0,classes=0,lines=1;
            for(unsigned i=0;i<nx.ns;i++){functions+=!!nx.functions[i].code;classes+=!!nx.classes[i].defined;}
            for(const char *p=code;*p;p++)lines+=*p=='\n';
            print_num(lines);print(" lines, ");print_num(functions);print(" functions, ");
            print_num(classes);print(" classes. Compiles to ");print_num(nx.ni);print(" instructions.\n");
            if(chat_contains(code,"paint("))print("paint() can change live cells. Snapshot the lattice before running.");
            else if(chat_contains(code,"while"))print("Trace the loop condition. A run stops after 60000 instructions.");
            else if(!chat_contains(code,"print("))print("Add print(value) to inspect your result.");
            else print("Use break N and screen editor to check control flow.");
        }else print("Use edit N TEXT to revise the reported line.");
    }else if(chat_contains(s,"class")||chat_contains(s,"inherit"))
        print("class A {func answer(){return 42;}} print(A().answer());");
    else if(chat_contains(s,"example")||chat_contains(s,"hello"))print("func main(){print(42);} main();");
    else if(chat_contains(s,"workflow")||chat_contains(s,"analyze")){
        print("Active workflow: ");print(*pipelines[active_project]?pipelines[active_project]:"validate stats quality graph");
        print("\nTry analyze 1,3,5,7 and library add Sample.");
    }else if(chat_contains(s,"debug")||chat_contains(s,"error")||chat_contains(s,"step")){
        print("Line ");print_num(interactive.line);print("  ");
        print(interactive.err?interactive.err:interactive.running?"paused or waiting":"idle");
        print("\nUse stack and watch NAME to inspect a paused frame. Resume with over or out.");
    }else if(chat_contains(s,"quantum")||chat_contains(s,"circuit"))print("Try archive circuit 2 H:0,CNOT:0:1 and screen plot.");
    else if(chat_contains(s,"schedul"))print("Use plan for data workflows or schedule 60 print(42); for a script.");
    else print("Use assistant review for a local compile check. Ask about classes, workflows, circuits, examples or debugging.");
    nx.capture=0;current=&interactive;nx_async=0;
    print("Offline rules  ");print(m->log);putc('\n');chat_pair(s,m->log);
}
static int chat_command(const char *s){
    const char *a=prefix(s,"assistant"),*p=prefix(s,"chat");
    if(!p&&!a)return 0;
    if(a&&*a){chat_answer(a);return 1;}
    NxChat *c=chats+active_project;
    if(!p||!*p){
        print("assistant review / chat ask QUESTION\nchat show / chat topics / chat show N\nchat export FILE (offline text)\nchat clear (all local threads)\narchive share FILE includes all threads\n");
        return 1;
    }
    if((a=prefix(p,"ask"))&&*a){chat_answer(a);return 1;}
    if(str_eq(p,"clear")){memset(c,0,sizeof *c);print("Project chat cleared. Exported files remain.\n");return 1;}
    if(str_eq(p,"topics")){
        for(unsigned i=0;i<c->count;i++){
            print_num(i+1);print(str_eq(c->thread[i].topic,"offline")?"  offline  ":"  archived  ");
            print_num(c->thread[i].count);print(" messages\n");
        }
        return 1;
    }
    const char *file=prefix(p,"export");
    if((a=prefix(p,"show"))||file){
        NxThread *t=chat_offline(c,0);
        if(a&&*a){int i=parse_num(&a);if(i<=0||(unsigned)i>c->count||*a)return 1;t=c->thread+i-1;}
        if(!t||!t->count){print("No messages\n");return 1;}
        archive_doc.size=archive_doc.error=0;
        for(unsigned i=0;i<t->count;i++){
            NxMessage *m=t->message+i;
            if(i)aws("\n\n");
            aws(m->assistant?(str_eq(t->topic,"offline")?"Offline rules\n":"Assistant\n"):"You\n");
            aws(c->data+m->offset);
        }
        if(file){
            print(mc_blob_write(file,(uint8_t*)archive_doc.buf,archive_doc.size)>=0?"Plaintext chat written\n":"Check filename\n");
        }else{
            archive_doc.buf[archive_doc.size]=0;
            unsigned off=archive_doc.size>4096?archive_doc.size-4096:0;
            if(off)print("Showing last 4096 bytes\n");
            print(archive_doc.buf+off);putc('\n');
        }
        return 1;
    }
    print("Use chat for commands\n");return 1;
}
