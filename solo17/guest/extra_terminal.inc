/* Terminal 10 workbench. Sessions own their language, binary and UI state.
   The live engine, named frames and RAMFS are shared across sessions. */
typedef struct { char key[33],body[TP_BIND+1]; } TpBinding;
typedef struct {
    TEnv env;
    __typeof__(bytes) buffer;
    TpBinding alias[64],macro[64];
    unsigned watch[8],watch_count,break_at,pc,stopped,line_mode,trace_n;
    uint8_t breaks[TP_LINES+1],repeat_left[TP_LINES];uint16_t trace[64];
    char editor[TP_SRC],binary_name[181];
} TpState;
typedef struct {
    TpState data;
    char history[300][TP_INPUT+1],log[MC_DATA];
    unsigned end,count,chars,active;
} TpTab;
static TpTab tp_tabs[8];

static struct { char name[24];Frame view;TpState state; } tp_saves[8];
static unsigned tp_budget,tp_busy;
static TpTab *tp_tab(void){return &tp_tabs[tp_index];}
static void tp_store(TpState *s){
    s->env=tp_env;s->buffer=bytes;
}
static void tp_load(const TpState *s){
    tp_env=s->env;bytes=s->buffer;if(bytes.size<=MC_DATA)tp_release(tp_index);
}
static unsigned tp_len(const char *s){unsigned i=0;while(s[i])++i;return i;}
static int tp_match(const char *line,const char *part){
    for(;*line;line++){
        unsigned i=0;
        while(part[i]&&line[i]){
            char c=line[i];
            if(c>='A'&&c<='Z')c+=32;
            if(c!=part[i])break;
            ++i;
        }
        if(!part[i])return 1;
    }
    return 0;
}
static int tp_precedes(const char *a,const char *b){
    while(*a&&*a==*b){a++;b++;}
    return (unsigned char)*a<(unsigned char)*b;
}
static void tp_log(TpTab *tab,const char *s){
    unsigned n=tp_len(s);
    if(n>=MC_DATA){s+=n-MC_DATA+1;n=MC_DATA-1;}
    if(tab->chars+n>=MC_DATA){
        unsigned excess=tab->chars+n-MC_DATA+1;
        while(excess<tab->chars&&tab->log[excess-1]!='\n')++excess;
        tab->chars-=excess;
        for(unsigned j=0;j<tab->chars;j++)tab->log[j]=tab->log[j+excess];
    }
    memcpy(tab->log+tab->chars,s,n+1);tab->chars+=n;
}
static int tp_write(const char *name,const char *text){
    if(!ram_path(name)||ram_index(name)>=0||tp_len(text)>=MC_DATA)return 0;
    for(unsigned i=0;i<MC_FILES;i++)if(!ramfiles[i].used){
        struct mc_ramfile *r=&ramfiles[i];
        memset(r,0,sizeof *r);memcpy(r->name,name,tp_len(name)+1);
        r->length=tp_len(text);memcpy(r->data,text,r->length+1);
        r->used=1;return 1;
    }
    return 0;
}
static void tp_capture_into(unsigned b){
    tp_buf[b].len=tp_buf[b].overflow=0;tp_buf[b].text[0]=0;tp_capture=b+1;
}
static int tp_filter(char **v,unsigned n){
    if(!n)return 0;
    const char *op=v[0];
    unsigned arg=10;
    int head=str_eq(op,"head"),tail=str_eq(op,"tail"),count=str_eq(op,"count");
    static char query[TP_CMD+1];int unique=str_eq(op,"uniq");
    int grep=str_eq(op,"grep"),sort=str_eq(op,"sort"),up=str_eq(op,"upper"),low=str_eq(op,"lower");
    if(head||tail){
        if(n>2||(n==2&&!parse(v[1],10,4096,&arg)))return 0;
    }else if(grep){if(n<2||!join_words(v+1,n-1,query))return 0;}
    else if(n!=1||!(sort||up||low||count||unique))return 0;
    unsigned b=tp_capture-1;
    if(tp_buf[b].overflow)return 0;
    static char *rows[4096];char *s=tp_buf[b].text;
    unsigned len=0;
    while(*s){
        if(len==4096)return 0;
        rows[len++]=s;
        while(*s&&*s!='\n')s++;
        if(*s)*s++=0;
    }
    tp_capture_into(1-b);
    if(count){num("",len);nl();return 1;}
    if(sort)for(unsigned i=1;i<len;i++){
        char *t=rows[i];unsigned j=i;
        while(j&&tp_precedes(t,rows[j-1])){rows[j]=rows[j-1];j--;}
        rows[j]=t;
    }
    for(unsigned i=0;i<len;i++){
        if((head&&i>=arg)||(tail&&i+arg<len)||(grep&&!tp_match(rows[i],query)))continue;
        if(unique){
            unsigned j=0;while(j<i&&!str_eq(rows[i],rows[j]))j++;
            if(j<i)continue;
        }
        for(s=rows[i];*s;s++){
            char c=*s;
            if(up&&c>='a'&&c<='z')c-=32;
            if(low&&c>='A'&&c<='Z')c+=32;
            putc(c);
        }
        nl();
    }
    return 1;
}
static int tp_binding(TpBinding *list,const char *name,int free_slot){
    int first=-1;
    for(int i=0;i<64;i++){
        if(!list[i].key[0]){if(first<0)first=i;}
        else if(str_eq(name,list[i].key))return i;
    }
    return free_slot?first:-1;
}
static int tp_valid_body(const char *body,int macro){
    static char text[TP_CMD+1],tokens[TP_CMD+1];
    static Args args;
    unsigned count=0,total=0;
    do{
        unsigned len=0;
        body=tp_ws(body);
        while(*body&&*body!=';'){
            if(len==TP_CMD||*body<32||*body>126)return 0;
            text[len++]=*body++;
        }
        while(len&&text[len-1]==' ')len--;
        text[len]=0;total+=len;
        if(!len||total>TP_CMD||++count>32||(*body&&!macro)||!tp_tokens(&args,text,tokens)||!args.n)return 0;
    }while(*body++);
    return 1;
}
static int tx_name(char *s);
static int tx_reserved(const char *name);
static int tp_define(TpBinding *list,char **v,unsigned n){
    if(!n||(n==1&&str_eq(v[0],"list"))){
        for(int i=0;i<64;i++)if(*list[i].key){
            print(list[i].key);print(" = ");print(list[i].body);nl();
        }
        return 1;
    }
    if(n==2&&(str_eq(v[0],"delete")||str_eq(v[0],"remove")||str_eq(v[0],"drop"))){
        int i=tp_binding(list,v[1],0);if(i<0)return 0;
        memset(&list[i],0,sizeof list[i]);print("Removed\n");return 1;
    }
    if(n&&str_eq(v[0],"save")){n--;v++;}
    if(n<3||!str_eq(v[1],"=")||tp_len(v[0])>=33||!tx_name(v[0])||tx_reserved(v[0]))return 0;
    int i=tp_binding(list,v[0],1);
    static char body[TP_CMD+1];
    if(i<0||!join_words(v+2,n-2,body)||!tp_valid_body(body,list==tp_tab()->data.macro))return 0;
    const char *trim=tp_ws(body);
    memset(&list[i],0,sizeof list[i]);memcpy(list[i].body,trim,tp_len(trim)+1);
    memcpy(list[i].key,v[0],tp_len(v[0])+1);
    print("Saved ");print(v[0]);nl();return 1;
}
#include "lattice_term_debug.inc"
static int tp_editor(TpState *d,char **v,unsigned n){
    if(tp_debug_lines(d,v,n))return 1;
    if(!n||str_eq(v[0],"show")){
        num("Next line ",tp_line_number(d->editor,d->pc));nl();print(d->editor);nl();return 1;
    }
    if(n==2&&str_eq(v[0],"open")){
        const char *s=tp_read_script(v[1]);
        if(!s||tp_len(s)>=TP_SRC)return 0;
        memcpy(d->editor,s,tp_len(s)+1);
        tp_rewind(d,1);tp_reset_vars();print("Editor loaded\n");return 1;
    }
    if(n==2&&str_eq(v[0],"save")){
        print(tp_write(v[1],d->editor)?"Source saved\n":"Use a new filename\n");return 1;
    }
    if(n>=2&&str_eq(v[0],"add")){
        static char text[TP_CMD+1];unsigned k=tp_len(d->editor);
        if(!join_words(v+1,n-1,text)||k+tp_len(text)+2>TP_SRC)return 0;
        memcpy(d->editor+k,text,tp_len(text));k+=tp_len(text);
        d->editor[k++]='\n';d->editor[k]=0;print("Line added\n");return 1;
    }
    if(n==1&&str_eq(v[0],"new")){
        d->editor[0]=0;tp_rewind(d,1);tp_reset_vars();print("Empty editor\n");return 1;
    }
    return 0;
}
static void tp_watch(Project *p,TpState *d){
    num("Tick ",p->view.s.tick);nl();
    for(unsigned i=0;i<d->watch_count;i++){
        unsigned idx=d->watch[i];
        num("Cell ",idx);print("  ");
        if(idx<p->view.s.count)hex(p->view.s.cells[idx]);else print("outside grid");
        nl();
    }
}
static int tp_debug(Project *p,TpState *d,char **v,unsigned n){
    unsigned x=0;
    if(n==1&&(str_eq(v[0],"step")||str_eq(v[0],"resume")))d->line_mode=1;
    if(tp_debug_lines(d,v,n))return 1;
    if(!n||str_eq(v[0],"inspect")){tp_watch(p,d);num("Break tick ",d->break_at);nl();return 1;}
    if(n==2&&str_eq(v[0],"watch")&&address(v[1],p->view.s.count,&x)&&d->watch_count<8){
        d->watch[d->watch_count++]=x;tp_watch(p,d);return 1;
    }
    if(n==3&&str_eq(v[0],"break")&&str_eq(v[1],"tick")&&parse(v[2],10,UINT32_MAX,&x)){
        d->break_at=x;num("Break tick ",x);nl();return 1;
    }
    if(n==1&&str_eq(v[0],"clear")){
        d->watch_count=d->break_at=0;print("Watches and tick break cleared\n");return 1;
    }
    if(n==2&&str_eq(v[0],"run")&&parse(v[1],10,100,&x)&&x){
        if(p->running){print("Stop before debugging\n");return 1;}
        for(unsigned i=0;i<x;i++){
            if(d->break_at&&p->view.s.tick>=d->break_at)break;
            before(p);advance(p);
            if(d->watch_count)tp_watch(p,d);
        }
        if(d->break_at&&p->view.s.tick>=d->break_at)print("Tick breakpoint\n");
        status(p);return 1;
    }
    if(n>1&&str_eq(v[0],"eval"))return compute(v+1,n-1);
    if(n==1&&str_eq(v[0],"vars")){
        for(unsigned i=0;i<tp_env.scope.n;i++){
            TSlot *slot=tp_env.scope.slot+i;
            tp_fetch(&tp_env.scope,slot,tp_codes->work);
            print(tp_env.scope.strings+slot->name);print(" = ");tp_showval(tp_codes->work);
        }
        print(tp_env.funcs);
        return 1;
    }
    return 0;
}
static void tp_fresh12(TpState *);
#include "terminal_store.inc"
static int tp_workspace(Project *p,TpState *s,char **v,unsigned n){
    if(!n||(n==1&&str_eq(v[0],"list"))){
        for(unsigned i=0;i<8;i++)if(tp_saves[i].name[0]){
            print(tp_saves[i].name);num("  tick ",tp_saves[i].view.s.tick);nl();
        }
        print("Workspaces are in RAM\n");return 1;
    }
    if(bytes.size>MC_DATA&&n==2&&(str_eq(v[0],"save")||str_eq(v[0],"export"))){
        print("Use binary write and close large buffers first\n");return 1;
    }
    if(n==2&&str_eq(v[0],"export"))return tp_export(p,s,v[1]);
    if(n==2&&str_eq(v[0],"import"))return tp_import(p,s,v[1]);
    if(n!=2||tp_len(v[1])>=sizeof tp_saves[0].name)return 0;
    int free=-1,id=-1;
    for(int i=0;i<8;i++){
        if(!*tp_saves[i].name)free=i;
        if(str_eq(tp_saves[i].name,v[1]))id=i;
    }
    if(str_eq(v[0],"save")&&id<0&&free>=0){
        memcpy(tp_saves[free].name,v[1],tp_len(v[1])+1);
        tp_store(s);tp_saves[free].state=*s;tp_saves[free].view=p->view;
        print("Workspace saved in RAM\n");return 1;
    }
    if(id>=0&&(str_eq(v[0],"load")||str_eq(v[0],"restore"))){
        before(p);*s=tp_saves[id].state;tp_load(s);tp_fresh12(s);p->view=tp_saves[id].view;
        print("Workspace restored\n");return 1;
    }
    if(id>=0&&str_eq(v[0],"drop")){
        memset(&tp_saves[id],0,sizeof tp_saves[id]);print("Workspace removed\n");return 1;
    }
    return 0;
}
static int terminal_extras(Project *p,char **v,unsigned n){
    /* This entry is reachable from a script. Never recursively run the editor,
       switch sessions or replace a running script's buffer here. */
    if(n==3&&str_eq(v[0],"checkpoint")&&str_eq(v[1],"restore")){
        v[1]="load";return history_command(1,v,n);
    }
    if(n==1&&str_eq(v[0],"v6history")){timeline(p,16);return 1;}
    if(n==3&&str_eq(v[0],"analyze")){
        int i=search_record(1,L_CHECK,0,v[1],0),j=search_record(1,L_CHECK,0,v[2],0);
        static Frame second;
        if(read_record(i,&trial)&&read_record(j,&second))compare(&trial.s,&second.s);
        else print("Use two named checkpoints\n");
        return 1;
    }
    if(n==3&&str_eq(v[0],"binary")&&str_eq(v[1],"paste")){
        static uint8_t copy[TP_CMD/2];unsigned length=tp_len(v[2]),x;
        if(!length||length>TP_CMD||(length&1))return 0;
        for(unsigned i=0;i<length;i+=2){
            char pair[3]={v[2][i],v[2][i+1],0};
            if(!parse(pair,16,255,&x))return 0;
            copy[i/2]=(uint8_t)x;
        }
        tp_release(tp_index);bytes.size=length/2;
        memcpy(bytes.data,copy,bytes.size);
        memcpy(bytes.original,bytes.data,bytes.size);num("Buffer bytes ",bytes.size);nl();return 1;
    }
    return 0;
}
#include "lattice_term_v8.inc"
static __attribute__((noinline)) int tp_control(Project *p,char **v,unsigned n){
    TpTab *t=tp_tab();TpState *d=&t->data;
    const char *cmd=*v;
    int cli=tp_cli(p,d,v,n);if(cli>=0)return cli;
    if(str_eq(cmd,"v8"))return tp_v8(p,d,v+1,n-1);
    if(str_eq(cmd,"panel")&&n==2){
        const char *modes[]={"cube","editor","bytes","watch","stream","inspect","timeline","shell"};
        for(unsigned i=0;i<sizeof modes/sizeof *modes;i++)if(str_eq(v[1],modes[i])){tp_view=i;print(modes[i]);nl();return 1;}
        return 0;
    }
    if(str_eq(cmd,"editor")){
        int ok=tp_edit_more(d,v+1,n-1);
        if(ok<0)ok=tp_editor(d,v+1,n-1);
        if(ok&&n>=2&&(str_eq(v[1],"new")||str_eq(v[1],"open")))tp_fresh12(d);
        if(ok&&n>1&&(str_eq(v[1],"edit")||str_eq(v[1],"insert")||str_eq(v[1],"del")||str_eq(v[1],"add"))){
            tp_edit12[tp_index].at=tp_edit12[tp_index].count=0;
            tp_apply12(d);
        }
        return ok;
    }
    if(str_eq(cmd,"alias"))return tp_define(d->alias,v+1,n-1);
    if(str_eq(cmd,"macro"))return tp_define(d->macro,v+1,n-1);
    if(str_eq(cmd,"workspace"))return tp_workspace(p,d,v+1,n-1);
    if(str_eq(cmd,"debug"))return tp_debug(p,d,v+1,n-1);

    if(str_eq(cmd,"vars"))return tp_debug(p,d,v,n);
    if(str_eq(cmd,"tabs")||str_eq(cmd,"tab")||str_eq(cmd,"session")){
        unsigned x;
        if(n==1||(n==2&&str_eq(v[1],"list"))){
            for(unsigned i=0;i<8;i++)if(tp_tabs[i].active){
                num(i==tp_index?"* Tab ":"  Tab ",i+1);num("   records ",tp_tabs[i].count);nl();
            }
            return 1;
        }
        if(n==2&&str_eq(v[1],"new")){
            for(x=0;x<8&&tp_tabs[x].active;x++);
            if(x==8)return 0;
            tp_tabs[x].active=1;
        }else if(n==2&&parse(v[1],10,8,&x)&&x&&tp_tabs[x-1].active){x--;}
        else if(n==3&&str_eq(v[1],"close")&&parse(v[2],10,8,&x)&&x&&x!=tp_index+1){
            tp_release(x-1);memset(tp_undo[x-1],0,sizeof tp_undo[0]);memset(tp_edit12+x-1,0,sizeof *tp_edit12);memset(&tp_tabs[x-1],0,sizeof tp_tabs[0]);print("Tab cleared\n");return 1;
        }else return 0;
        tp_store(d);tp_index=x;tp_load(&tp_tab()->data);
        
        num("Active tab ",x+1);nl();return 1;
    }
    if(str_eq(cmd,"history")){
        if(n==2&&str_eq(v[1],"edits"))return history_command(1,v,1);
        if(n==2&&str_eq(v[1],"clear")){
            memset(t->history,0,sizeof t->history);t->end=t->count=0;print("History cleared\n");return 1;
        }
        unsigned limit=20;
        if(n==2&&!parse(v[1],10,300,&limit)){
            for(unsigned i=t->count;i;i--){
                const char *line=t->history[(t->end+300-i)%300];
                if(tp_match(line,v[1])){print(line);nl();}
            }
            return 1;
        }
        if(n>1&&n!=2&&!(n==3&&str_eq(v[1],"search")))return 0;
        if(n==3)limit=300;
        if(limit>t->count)limit=t->count;
        for(unsigned i=limit;i;i--){
            const char *s=t->history[(t->end+300-i)%300];
            if(n!=3||tp_match(s,v[2])){print(s);nl();}
        }
        return 1;
    }
    if(str_eq(cmd,"transcript")){
        if(n==1)print(t->log);
        else if(n==2&&str_eq(v[1],"clear")){t->log[0]=0;t->chars=0;}
        else if(n==3&&str_eq(v[1],"save"))print(tp_write(v[2],t->log)?"Transcript saved\n":"Need a new filename\n");
        else return 0;
        return 1;
    }
    if(n==1&&str_eq(cmd,"workbench")){
        print("script run FILE / program run FILE / v6run FILE\nv6history toweb|fromweb FILE / replay\nwatch 1 10 / watch show / trace 10\nwatch save FILE / watch stop\nv8   project scripts and V8 JSON\npanel shell / editor / bytes / watch / inspect / cube / timeline\nmarks capture / step / runto / list / back / next\neditor type / del / insert / undo / check\nv8 draft / recover / cache / restore FILE\nv8 create NAME / rename NAME / read NAME FILE\nbinary new / fill / xor / find / reset\nbinary fromcells / goto N / delta / patch / revert\nvisualize 2d Z / 3d / rgb analyze\nanalyze A B [FILE] / compare A live [FILE]\ntab new | tab N | tabs | tab close N\n"
              "history [N] / history search TERM\n"
              "transcript [save FILE] / history edits\n"
              "alias peek = memory inspect 0 16\n"
              "macro save survey = engines | head 3 ; hex 4\n"
              "macro run survey / alias list / macro list\n"
              "Filters  head tail count grep sort upper lower\n"
              "editor new / open NAME / add LINE / save FILE\n"
              "editor help / break N / step / run / rewind\n"
              "debug watch INDEX / break tick N / run N\n"
              "debug clear / inspect / eval EXPR / vars\n"
              "checkpoint save|restore NAME / analyze A B\n"
              "workspace save|load|drop NAME (RAM)\nworkspace export|import FILE (RAMFS)\nworkspace tojson|fromjson FILE (V8 CLI)\nworkspace toweb|fromweb FILE (V8 local storage)\nhistory save|load FILE / transcript find TEXT\n");
        return 1;
    }
    if(str_eq(cmd,"array")||(str_eq(cmd,"cell")&&n>=4&&str_eq(v[2],"="))||str_eq(cmd,"let")||str_eq(cmd,"read")||str_eq(cmd,"assert")||str_eq(cmd,"print"))
        return statement(1,v,n);
    return -1;
}
static struct {char text[TP_CAP];unsigned len;} tp_prior;
static int tp_line_tokens(Args *args,const char *line,char *input,char *token){
    /* A macro body is parsed one command at a time, even when all 32
       commands together contain more than 32 tokens. */
    unsigned at=0;
    while(line[at]){
        char ch=line[at];input[at]=ch>='A'&&ch<='Z'?ch+32:ch;at++;
    }
    input[at]=0;
    char *body=0;
    if(at>=6){
        char first[7];memcpy(first,input,6);first[6]=0;
        if(str_eq(first,"macro ")||str_eq(first,"alias ")){
            for(unsigned i=6;i<at;i++)if(input[i]=='='){
                body=input+i+1;input[i]=0;break;
            }
        }
    }
    if(!tp_tokens(args,input,token)||!args->n)return 0;
    /* The V8 project name and script names are case-sensitive labels.
       The tokenizer keeps byte offsets within the original command. */
    if(args->n>=3&&str_eq(args->word[0],"v8")&&
       (str_eq(args->word[1],"new")||str_eq(args->word[1],"create")||
        str_eq(args->word[1],"read")||str_eq(args->word[1],"rename")||str_eq(args->word[1],"put"))){
        char *label=args->word[2];
        memcpy(label,line+(label-token),tp_len(label));
    }
    if(body){
        if(args->n>30)return 0;
        args->word[args->n++]="=";args->word[args->n++]=body;
    }
    return 1;
}
static int tp_run(Project *,char **,unsigned,unsigned);
static int tp_child(Project *p,Args *b,unsigned depth){
    /* Filters see this member's output alone. Stash earlier lines in
       a bounded shared stack while running a nested command. */
    unsigned old=tp_capture-1,base=tp_prior.len,len=tp_buf[old].len;
    if(tp_buf[old].overflow||base+len>=TP_CAP)return 0;
    if(len){
        memcpy(tp_prior.text+base,tp_buf[old].text,len);
        tp_prior.len+=len;tp_capture_into(old);
    }
    int success=tp_run(p,b->word,b->n,depth);
    if(len){
        unsigned child=tp_capture-1;tp_capture_into(1-child);
        tp_prior.len=base;tp_prior.text[base+len]=0;
        print(tp_prior.text+base);print(tp_buf[child].text);
        tp_buf[1-child].overflow|=tp_buf[child].overflow;
    }
    return success;
}
#include "lattice_term_script.inc"
static int tp_run(Project *p,char **v,unsigned n,unsigned depth){
    if(depth>=8||!tp_budget||!n)return 0;
    tp_budget--;
    int def=str_eq(*v,"alias")||(str_eq(*v,"macro")&&n>1&&str_eq(v[1],"save"));
    /* A vertical bar is also a HEX integer operator. Only recognized filter
       names following a separate bar start a pipeline. */
    unsigned end=n;
    if(!def)for(unsigned i=1;i+1<n;i++)if(str_eq(v[i],"|")){
        const char *next=v[i+1];
        if(str_eq(next,"head")||str_eq(next,"tail")||str_eq(next,"count")||str_eq(next,"grep")||
           str_eq(next,"sort")||str_eq(next,"uniq")||str_eq(next,"lower")||str_eq(next,"upper")){end=i;break;}
    }
    int ok=0;
    TpState *d=&tp_tab()->data;
    int macro=end==3&&str_eq(v[0],"macro")&&str_eq(v[1],"run");
    int id=macro?tp_binding(d->macro,v[2],0):tp_binding(d->alias,*v,0);
    static Args nested[8];Args *b=nested+depth;
    if(id>=0&&!def){
        static char saved[8][TP_BIND+1],token[8][TP_CMD+1];
        char *item=saved[depth];
        memcpy(item,macro?d->macro[id].body:d->alias[id].body,TP_BIND+1);
        do{
            char *next=item;while(*next&&*next!=';')next++;
            int more=*next!=0;*next=0;
            if(!tp_tokens(b,tp_ws(item),token[depth])||!b->n)return 0;
            if(!macro){
                if(b->n+end-1>32)return 0;
                for(unsigned i=1;i<end;i++)b->word[b->n++]=v[i];
            }
            if(!tp_child(p,b,depth+1))return 0;
            if(!more)break;
            item=next+1;
        }while(*item);
        ok=1;
    }else{
        if(end==3&&str_eq(*v,"script")&&str_eq(v[1],"run")){
            if(depth||tp_in_script){print("Nested scripts disabled\n");return 0;}
            ok=tp_shell_script(p,v[2]);
        }else ok=tp_control(p,v,end);
        if(ok<0){
            b->n=end;memcpy(b->word,v,end*sizeof *v);
            ok=script(1,b)||execute(1,v,end);
            if(end==1&&str_eq(v[0],"help"))print("workbench   Tabs, pipes, debugger and editor\n");
        }
    }
    while(ok&&end<n){
        unsigned j=end+1;while(j<n&&!str_eq(v[j],"|"))j++;
        ok=tp_filter(v+end+1,j-end-1);end=j;
    }
    return ok;
}
static int terminal_line(Project *p,const char *line){
    if(tp_busy)return 0;
    Args args;
    static char input[TP_INPUT+1],token[TP_CMD+1];
    if(tp_len(line)>TP_INPUT){print("Input limit 1024 bytes\n");return 1;}
    if(!tp_line_tokens(&args,line,input,token))return 0;
    TpTab *t=tp_tab();t->active=1;
    
    tp_busy=1;tp_budget=40;tp_prior.len=0;
    tp_capture_into(0);
    int success=tp_run(p,args.word,args.n,0);
    if(!success)print("Check command or range. Type help\n");
    unsigned b=tp_capture-1;
    tp_capture=tp_busy=0;
    if(!str_eq(args.word[0],"transcript")&&!(str_eq(args.word[0],"history")&&args.n>1&&(str_eq(args.word[1],"clear")||str_eq(args.word[1],"load")||str_eq(args.word[1],"save")))){
        memcpy(t->history[t->end],line,tp_len(line)+1);
        t->end=(t->end+1)%300;if(t->count<300)t->count++;
        tp_log(t,"> ");tp_log(t,line);tp_log(t,"\n");tp_log(t,tp_buf[b].text);
    }
    char cutoff=tp_buf[b].text[8191];tp_buf[b].text[8191]=0;
    tp_flush(tp_buf[b].text);tp_buf[b].text[8191]=cutoff;
    if(tp_buf[b].overflow||tp_buf[b].len>8191)tp_flush("\nOutput clipped at 8191 bytes\n");
    return 1;
}
