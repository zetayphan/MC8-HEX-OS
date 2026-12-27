/* V12 Block builder. Orders contain indices into an immutable instruction
   pool. Each edit allocates at most one new instruction; sampling, moving and
   removing share old ones. Retain 80 levels of undo without copying text. */
enum {B_LET,B_ADD,B_PRINT,B_VALUE,B_IF,B_ELSE,B_WHILE,B_END};
static const char *const block_types[]={"let","add","print","printvar","if","else","while","end"};
typedef struct {unsigned kind;char name[32],value[513];} NxBlock;
typedef struct {unsigned n;uint8_t index[80];} NxOrder;
typedef struct {
    NxBlock pool[166];NxOrder past[81];
    unsigned at,undo,selected;
} NxBuilder;
static NxBuilder builders[NPROJECTS];
static NxBuilder *builder(void){return builders+active_project;}
static NxOrder *order(void){return &builder()->past[builder()->at];}
static NxBlock *block_at(unsigned i){return builder()->pool+order()->index[i];}
static void blocks_push(NxOrder next){
    NxBuilder *b=builder();
    b->at=(b->at+1)%LEN(b->past);b->past[b->at]=next;
    if(b->undo<80)b->undo++;
    b->selected=0;screen_mode=7;
}
static void blocks_undo(void){
    NxBuilder *b=builder();
    if(!b->undo){print("No earlier sequence\n");return;}
    b->at=(b->at+80)%LEN(b->past);b->undo--;b->selected=0;
    screen_mode=7;screen_line=0;
}
static void blocks_sample(void){
    static const NxBlock sample[]={
        {B_LET,"power","1"},{B_WHILE,"power","4"},{B_VALUE,"power",""},
        {B_ADD,"power","1"},{B_END,"",""}
    };
    for(unsigned i=0;i<LEN(sample);i++)builder()->pool[i]=sample[i];
    blocks_push((NxOrder){5,{0,1,2,3,4}});screen_line=0;
}
static void blocks_move(unsigned i,int direction){
    NxOrder q=*order();
    if(i>=q.n||(direction<0&&!i)||(direction>0&&i+1==q.n))return;
    if(!direction){
        q.n--;for(unsigned j=i;j<q.n;j++)q.index[j]=q.index[j+1];
    }else{
        unsigned j=direction>0?i+1:i-1;
        uint8_t tmp=q.index[i];q.index[i]=q.index[j];q.index[j]=tmp;
    }
    blocks_push(q);
    if(screen_line>q.n)screen_line=q.n;
}
static int block_name(const char **arg,char *s){
    const char *a=*arg;
    if(!alpha(*a))return 0;
    unsigned n=0;
    while(alpha(*a)||digit(*a)){
        if(n==31)return 0;
        s[n++]=*a++;
    }
    if(*a&&*a!=' ')return 0;
    s[n]=0;*arg=spaces(a);
    const char *reserved="let var if else while for func return throw try catch class extends super this module print true false True False None and or not in is def del from yield import break continue as async await assert except finally global lambda nonlocal pass raise with elif export";
    if(starts(s,"else")||starts(s,"catch"))return 0;
    while(*reserved){
        if(prefix(reserved,s))return 0;
        while(*reserved&&*reserved!=' ')reserved++;
        reserved=spaces(reserved);
    }
    return 1;
}
static void block_set(unsigned i,const char *s){
    NxBuilder *b=builder();NxOrder q=*order();
    if(i>q.n||i>=LEN(q.index)){print("Choose an existing block or add up to 80\n");return;}
    int k=word(&s,block_types,LEN(block_types));
    if(k<0){print("Use let add print printvar if else while end\n");return;}
    NxBlock item={.kind=(unsigned)k};
    if(k==B_PRINT){
        if(length(s)>512){print("Text limited to 512 bytes\n");return;}
        for(const char *p=s;*p;p++)if((unsigned char)*p<32||(unsigned char)*p>126){print("Use printable ASCII\n");return;}
        copy(item.value,s);
    }else{
        if(k!=B_END&&k!=B_ELSE&&!block_name(&s,item.name)){
            print("Use an unreserved name up to 31 characters\n");return;
        }
        if(k!=B_VALUE&&k!=B_END&&k!=B_ELSE){
            const char *end=jskip(s,0);double d;
            if(!end||!arc_float((Span){s,end},&d)||mag(d)>1e12||*end){
                print("Use a number from -1e12 to 1e12\n");return;
            }
            copy(item.value,s);
        }else if(*s){print("Unexpected argument\n");return;}
    }
    uint8_t used[166]={0};
    for(unsigned j=0;j<=b->undo;j++){
        NxOrder *o=&b->past[(b->at+81-j)%81];
        for(unsigned m=0;m<o->n;m++)used[o->index[m]]=1;
    }
    unsigned slot=5;while(slot<LEN(used)&&used[slot])slot++;
    if(slot==LEN(used)){print("Block history full\n");return;}
    b->pool[slot]=item;q.index[i]=slot;
    if(i==q.n)q.n++;
    blocks_push(q);b->selected=i+1;screen_line=i>2?i-1:1;
}
static void block_quote(const char *s){
    /* The Python expression normalizer rewrites literal operators. Use
       ASCII Unicode escapes just as V12 does to keep printed text intact. */
    static const char hex[]="0123456789abcdef";
    const char *start=s;awc('"');
    while(*s){
        unsigned c=*s;
        int left=s==start||(!alpha(s[-1])&&!digit(s[-1]));
        if(c=='!'||c=='&'||c=='|'||(left&&((starts(s,"true")&&!alpha(s[4])&&!digit(s[4]))||
              (starts(s,"false")&&!alpha(s[5])&&!digit(s[5]))))){
            aws("\\u00");awc(hex[c>>4]);awc(hex[c%16]);
        }else{
            if(c=='"'||c=='\\')awc('\\');
            awc(c);
        }
        s++;
    }
    awc('"');
}
static void block_line(const NxBlock *p){
    const char *n=p->name,*v=p->value;
    switch(p->kind){
    case B_LET:aws("let ");aws(n);aws(" = ");aws(v);awc(';');break;
    case B_ADD:aws(n);aws(" = ");aws(n);aws(" + ");aws(v);awc(';');break;
    case B_PRINT:aws("print(");block_quote(v);aws(");");break;
    case B_VALUE:aws("print(");aws(n);aws(");");break;
    case B_IF:aws("if (");aws(n);aws(" > ");aws(v);aws(") {");break;
    case B_ELSE:aws("} else {");break;
    case B_WHILE:aws("while (");aws(n);aws(" < ");aws(v);aws(") {");break;
    case B_END:awc('}');break;
    }
}
static int blocks_build(void){
    unsigned stack[80],depth=0;
    if(!order()->n){print("Add a block or use blocks sample\n");return 0;}
    archive_doc.error=archive_doc.size=0;
    aws("module nexus;\nfunc main() {\n");
    for(unsigned i=0;i<order()->n;i++){
        NxBlock *p=block_at(i);
        if(p->name[0]&&p->kind!=B_LET){
            unsigned j=0;
            while(j<i&&(block_at(j)->kind!=B_LET||!str_eq(block_at(j)->name,p->name)))j++;
            if(j==i){
                print("Block ");print_num(i+1);print("  set ");print(p->name);print(" first\n");return 0;
            }
        }
        if(p->kind==B_END||p->kind==B_ELSE){
            if(!depth||(p->kind==B_ELSE&&stack[depth-1]!=B_IF)){
                print("Block ");print_num(i+1);print(p->kind==B_END?"  unmatched end\n":"  else needs an open if\n");return 0;
            }
            depth--;
        }
        for(unsigned j=0;j<=depth;j++)aws("  ");
        block_line(p);awc('\n');
        if(p->kind==B_IF||p->kind==B_ELSE||p->kind==B_WHILE)stack[depth++]=p->kind;
    }
    aws("}\nmain();\n");archive_doc.buf[archive_doc.size]=0;
    if(depth){print("Missing end blocks  ");print_num(depth);putc('\n');return 0;}
    if(archive_doc.size>25001){print("Exceeds 25000 source characters\n");return 0;}
    return 1;
}
static void blocks_command(const char *s){
    NxBuilder *b=builder();const char *a;
    screen_mode=7;
    if(!*s){
        screen_line=0;
        print("blocks sample / code / run / open / save FILE\nblocks let NAME N / add NAME N / print TEXT\nblocks printvar NAME / if NAME N / else\nblocks while NAME N / end\nblocks edit N TYPE ... / up N / down N\nblocks remove N / undo / clear\n");
        return;
    }
    if(str_eq(s,"sample"))blocks_sample();
    else if(str_eq(s,"clear")){blocks_push((NxOrder){0});screen_line=0;}
    else if(str_eq(s,"undo"))blocks_undo();
    else if(str_eq(s,"run")||str_eq(s,"code")||str_eq(s,"open")||(a=prefix(s,"save"))){
        if(nx.running&&(*s=='r'||*s=='o')){print("Stop active execution first\n");return;}
        if(!blocks_build())return;
        if(*s=='c')print(archive_doc.buf);
        else if(*s=='r')run(archive_doc.buf,0);
        else if(*s=='s')plan_write(a);
        else{
            unsigned i=0;commit_editor();
            while(i<NTABS&&(*project()->doc[i].text||*project()->doc[i].title))i++;
            if(i==NTABS){print("No unused tab. Use blocks save FILE\n");return;}
            select_tab(active_project,i);
            copy(draft()->title,"blocks.hex");
            for(unsigned k=0;k<NTABS;k++)if(k!=i&&str_eq(project()->doc[k].title,draft()->title)){
                copy(draft()->title,"blocks1.hex");draft()->title[6]+=i;
            }
            draft()->nb=draft()->nsteps=0;copy(nx.source,archive_doc.buf);
            edited();screen_mode=1;screen_line=0;
        }
        return;
    }else if((a=prefix(s,"edit"))||(a=prefix(s,"up"))||(a=prefix(s,"down"))||(a=prefix(s,"remove"))){
        int i=digit(*a)?parse_num(&a):(int)b->selected;
        if(i<=0||(unsigned)i>order()->n||(*s!='e'&&*a)){print("Select an existing block\n");return;}
        if(*s=='e')block_set(i-1,a);
        else blocks_move(i-1,*s=='u'?-1:*s=='d'?1:0);
    }else block_set(order()->n,s);
    print_num(order()->n);print(" / 80 blocks\n");
}
