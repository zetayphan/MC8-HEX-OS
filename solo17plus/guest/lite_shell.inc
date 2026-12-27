/* Direct port of the Lite workspace terminal and HXS command allow-list.
 * An HXS plan never enters kernel / desktop command dispatch. Report data
 * stays in the staging buffer until the final command succeeds. */
#ifndef MC8_LITE_SHELL_INCLUDED
#define MC8_LITE_SHELL_INCLUDED
enum { SH_SOURCE=32768,SH_LINES=64,SH_REPORT=262144,SH_HISTORY=120,SH_ARGC=256 };
typedef struct {
    char cmd[24],*v[SH_ARGC];
    const char *args;unsigned n;
} SHCommand;
typedef struct {char *raw;unsigned line;} SHStep;
static struct {
    char cwd[MC_NAME],profile[MC_NAME],script[SH_SOURCE+1],program[SH_SOURCE+1];
    char tokens[SH_SOURCE+2],scratch[SH_REPORT+1],report[SH_REPORT+1];
    SHCommand cmd;SHStep step[SH_LINES];
    unsigned count,n;
    const char *error;
    char history[SH_HISTORY][1025];
    unsigned first,entries,save;

    char paths[MC_FILES][MC_NAME];unsigned files;
} sh8;
static const char sh_template[]=
    "# HEX Terminal script \xc2\xb7 one command per line\n"
    "# Run in Studio or save and type script ~/Projects/Survey.hxs\n"
    "echo Workspace survey\nversion\ndate\nfsinfo\ndiagnostics\n"
    "hex let r = 12; print(2 * pi * r)\n";
static int sh_fail(const char *msg){if(!sh8.error)sh8.error=msg;return 0;}
static char sh_lower(char c){return c>='A'&&c<='Z'?c+32:c;}
static int sh_ws(char c){return c==' '||c=='\t'||c=='\r'||c=='\n'||c=='\v'||c=='\f';}
static const char *sh_spaces(const char *s){while(sh_ws(*s))s++;return s;}
static int sh_suffix(const char *s,const char *extension){
    unsigned n=lx_len(s),len=lx_len(extension);
    if(n<len)return 0;
    for(unsigned i=0;i<len;i++)if(sh_lower(s[n-len+i])!=extension[i])return 0;
    return 1;
}
static int sh_hexpath(const char *s){return sh_suffix(s,".hex")||sh_suffix(s,".hexlang");}
static void sh_ch(char c){
    if(sh8.n<SH_REPORT)sh8.report[sh8.n++]=c;
    else sh_fail("Report is larger than 256 KiB");
}
static void sh_out(const char *s){while(*s&&!sh8.error)sh_ch(*s++);}
static void sh_num(uint64_t v){
    char s[24];unsigned n=0;
    do{s[n++]='0'+v%10;v/=10;}while(v);
    while(n)sh_ch(s[--n]);
}
static int sh_tokenize(const char *raw){
    SHCommand *c=&sh8.cmd;c->n=0;c->args="";c->cmd[0]=0;
    unsigned n=0;
    raw=sh_spaces(raw);
    while(*raw&&!sh_ws(*raw)){
        if(n+1==sizeof c->cmd){c->cmd[0]=0;return sh_fail("Unknown command");}
        c->cmd[n++]=sh_lower(*raw++);
    }
    c->cmd[n]=0;
    raw=c->args=sh_spaces(raw);
    if(str_eq(c->cmd,"echo")||str_eq(c->cmd,"hex")||str_eq(c->cmd,"hexlang")||str_eq(c->cmd,"calc"))return 1;
    char *d=sh8.tokens;
    while(*raw){
        if(c->n>=SH_ARGC)return sh_fail("Too many arguments");
        char *start=d,quote=0;
        c->v[c->n++]=start;
        while(*raw&&(quote||!sh_ws(*raw))){
            char ch=*raw++;
            if(ch=='\\'&&(*raw=='"'||*raw=='\''||*raw=='\\'||sh_ws(*raw)))*d++=*raw++;
            else if(ch==quote)quote=0;
            else if(!quote&&(ch=='"'||ch=='\'')&&d==start)quote=ch;
            else *d++=ch;
        }
        if(quote)return sh_fail("Close the quote around the file name or text");
        *d++=0;raw=sh_spaces(raw);
    }
    return 1;
}
static char *sh_join(unsigned start){
    SHCommand *c=&sh8.cmd;
    if(c->n<=start)return 0;
    for(unsigned i=start+1;i<c->n;i++)c->v[i][-1]=' ';
    return c->v[start];
}
static int sh_permitted(const char *cmd){
    static const char *const allowed[]={"echo","pwd","date","version","about","apps","ps","fsinfo",
        "diagnostics","cat","cd","ls","find","hex","calc","run"};
    for(unsigned i=0;i<sizeof allowed/sizeof allowed[0];i++)if(str_eq(cmd,allowed[i]))return 1;
    return 0;
}
static int sh_protected(const char *s){
    static const char *const names[]={"trash",".trash","profiles",".state",".hx12.key"};
    for(unsigned i=0;i<sizeof names/sizeof names[0];i++){
        unsigned n=lx_len(names[i]);if(lx_prefix(s,names[i])&&(!s[n]||s[n]=='/'))return 1;
    }
    return 0;
}
static int sh_resolve(const char *s,char out[MC_NAME]){
    unsigned n=0;
    if(*s=='~'&&(!s[1]||s[1]=='/'))s++;
    else if(*s!='/'){n=lx_len(sh8.cwd);memcpy(out,sh8.cwd,n);}
    while(*s){
        if(*s=='/'){s++;continue;}
        const char *p=s;while(*s&&*s!='/')s++;
        unsigned len=s-p;
        if(len==1&&*p=='.')continue;
        if(len==2&&p[0]=='.'&&p[1]=='.'){
            while(n&&out[n-1]!='/')n--;
            if(n)n--;
            continue;
        }
        if(n+len+!!n>=MC_NAME)return sh_fail("Path exceeds 63 bytes");
        if(n)out[n++]='/';
        for(unsigned i=0;i<len;i++)out[n++]=sh_ws(p[i])?'_':sh_lower(p[i]);
    }
    out[n]=0;
    if(sh_protected(out)||sh_suffix(out,"/.lite-dir")||str_eq(out,".lite-dir"))return sh_fail("Reserved folder or filename");
    if(n&&!ram_path(out))return sh_fail("Unsupported path characters");
    return 1;
}
static int sh_inside(const char *s,const char *folder){
    return !*folder||(lx_prefix(s,folder)&&s[lx_len(folder)]=='/');
}
static int sh_folder(const char *name){
    if(!*name)return 1;
    for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used&&sh_inside(ramfiles[i].name,name))return 1;
    return 0;
}
static int sh_load(const char *name,char *text,unsigned limit){
    int size=mc_blob_read(name,(uint8_t*)text,limit);
    if(size<0)return sh_fail("File missing or over size limit");
    for(int i=0;i<size;i++)if((uint8_t)text[i]<32&&!sh_ws(text[i]))return sh_fail("Expected a text file");
    text[size]=0;return 1;
}
static int sh_save(const char *name,const char *text,unsigned n){
    if(!*name||!ram_path(name)||ram_index(name)>=0||sh_folder(name))return sh_fail("Choose an unused file name");
    if(n>=MC_DATA){
        if(mc_blob_write(name,(const uint8_t*)text,n)!=(int)n)return sh_fail("Not enough room for the report");
    }else{
        unsigned i=0;while(i<MC_FILES&&ramfiles[i].used)i++;
        if(i==MC_FILES)return sh_fail("No free file slots");
        struct mc_ramfile *f=&ramfiles[i];memset(f,0,sizeof *f);
        memcpy(f->name,name,lx_len(name)+1);
        memcpy(f->data,text,n);f->length=n;f->used=1;
    }
    return 1;
}
static int sh_seen(const char *name,unsigned len){
    for(unsigned i=0;i<sh8.files;i++){
        const char *q=sh8.paths[i];unsigned j=0;
        while(j<len&&q[j]&&q[j]==name[j])j++;
        if(j==len&&!q[j])return 1;
    }
    if(sh8.files<MC_FILES&&len<MC_NAME){
        char *q=sh8.paths[sh8.files++];memcpy(q,name,len);q[len]=0;
    }
    return 0;
}
static void sh_listing(const char *folder,const char *find,int info){
    unsigned count=0,file_count=0;uint64_t bytes=0;sh8.files=0;
    for(unsigned i=0;i<MC_FILES;i++){
        const struct mc_ramfile *f=&ramfiles[i];const char *path=f->name;
        if(!f->used||sh_protected(path)||!sh_inside(path,folder))continue;
        int marker=sh_suffix(path,"/.lite-dir");
        const char *s=path+lx_len(folder)+!!*folder;
        while(*s){
            const char *end=s;while(*end&&*end!='/')end++;
            if(!*end&&marker)break;
            if(!*end){file_count++;bytes+=f->length;}
            if(*end&&sh_seen(path,end-path)){
                if(!find&&!info)break;
                s=end+1;continue;
            }
            unsigned len=end-s;
            if(!info){
                char item[MC_NAME];const char *start=find?path:s;len=end-start;
                memcpy(item,start,len);item[len]=0;
                if(!find||lx_contains(item,find)){
                    if(count++)sh_ch('\n');
                    sh_out(item);if(*end)sh_ch('/');
                }
            }
            if(!*end||(!find&&!info))break;
            s=end+1;
        }
    }
    if(info){sh_num(file_count);sh_out(" files / ");sh_num(sh8.files);sh_out(" folders / ");sh_num(bytes);sh_out(" B");}
    else if(!count)sh_out(find?"No matching entries.":"Empty folder.");
}
/* Capture outputs from the existing expression evaluator. Each HEX command
 * receives a new variable arena. Assignment has no external effects. */
static int sh_eval(const char *source){
    hreset();unsigned printed=0;HValue last={0};unsigned base=sh8.n;
    while(*source){
        unsigned n=0;char quote=0;
        while(*source&&*source!='\n'&&*source!='\r'){
            char c=*source++;
            if(n+2>=sizeof hx.stmt)return sh_fail("HEX statement too long");
            if(quote){
                if(c=='\\'&&*source&&*source!='\n'&&*source!='\r'){hx.stmt[n++]=c;c=*source++;}
                else if(c==quote)quote=0;
            }else if(c=='#'||(c=='/'&&*source=='/'&&!n)){
                while(*source&&*source!='\n'&&*source!='\r')source++;
                break;
            }else if(c==';')break;
            else if(c=='"'||c=='\'')quote=c;
            hx.stmt[n++]=c;
        }
        if(*source=='\r'||*source=='\n')source++;
        hx.stmt[n]=0;hx.p=hx.stmt;hskip();
        if(!*hx.p||lx_prefix(hx.p,"//"))continue;
        char key[64];int assign=0,output=0;
        const char *start=hx.p;
        if(hname(key)){
            if(str_eq(key,"let")||str_eq(key,"var")||str_eq(key,"const")){
                if(!hname(key))return sh_fail("Expected variable name");
            }
            assign=hmatch('=');
            if(!assign&&str_eq(key,"print"))output=1;
            if(!assign&&!output)hx.p=start;
        }
        if(hx.err)return sh_fail(hx.err);
        HValue val=hexpr(1);hskip();
        if(hx.err||*hx.p)return sh_fail(hx.err?hx.err:"Unexpected HEX token");
        if(++hx.count>8192)return sh_fail("HEX statement limit");
        if(assign){
            unsigned i=hv_index(key);
            if(i==256)return sh_fail("HEX variable limit");
            if(i==hx.vars){memcpy(hx.names[i],key,lx_len(key)+1);hx.vars++;}
            hx.val[i]=val;
        }
        last=val;
        if(output){
            if(printed++)sh_ch('\n');
            char text[100]={0};
            if(!val.s&&!calc_result(val.x,text,sizeof text))return sh_fail("HEX number out of range");
            sh_out(val.s?val.s:text);
            if(sh8.error||sh8.n-base>131072)return sh_fail("HEX output too long");
        }
    }
    if(!printed){
        char text[100]={0};
        if(!hx.count)return sh_fail("Enter a HEX expression");
        if(!last.s&&!calc_result(last.x,text,sizeof text))return sh_fail("HEX number out of range");
        sh_out(last.s?last.s:text);
    }
    return !sh8.error;
}
/* Read-only calendar query. Check update-in-progress and repeat the sample
 * to avoid advancing past midnight in the middle of the fields. */
static unsigned sh_cmos(unsigned reg){outb(0x70,(uint8_t)reg);return inb(0x71);}
static void sh_two(unsigned x){if(x<10)sh_ch('0');sh_num(x);}
static void sh_clock(void){
    static const unsigned reg[]={9,8,7,4,2,0};
    unsigned v[6]={0};
    for(unsigned attempt=0;attempt<8;attempt++){
        if(sh_cmos(10)&128)continue;
        unsigned mode=sh_cmos(11);
        for(unsigned k=0;k<6;k++)v[k]=sh_cmos(reg[k]);
        if((sh_cmos(10)&128)||v[5]!=sh_cmos(0))continue;
        unsigned pm=v[3]&0x80;v[3]&=127;
        if(!(mode&4))for(unsigned k=0;k<6;k++)v[k]=10*(v[k]>>4)+(v[k]&15);
        if(!(mode&2))v[3]=v[3]%12+(pm?12:0);
        if(v[0]>99||v[1]<1||v[1]>12||v[2]<1||v[2]>31||v[3]>23||v[4]>59||v[5]>59)continue;
        sh_num(2000+v[0]);sh_ch('-');sh_two(v[1]);sh_ch('-');sh_two(v[2]);sh_ch(' ');
        sh_two(v[3]);sh_ch(':');sh_two(v[4]);sh_ch(':');sh_two(v[5]);sh_out(" RTC");return;
    }
    sh_out("Clock unavailable. Uptime ");sh_num(timer_ticks/100);sh_out(" s");
}
static int sh_query(void){
    SHCommand *c=&sh8.cmd;
#define SH_IS(x) str_eq(c->cmd,x)
    if(SH_IS("echo"))sh_out(c->args);
    else if(SH_IS("hex")||SH_IS("calc")||SH_IS("hexlang"))return sh_eval(c->args);
    else if(SH_IS("date"))sh_clock();
    else if(SH_IS("version"))sh_out("HEX OS Lite / MC-8 R17 Plus");
    else if(SH_IS("about"))sh_out("HEX OS Lite workspace terminal. Commands run locally on MC-8.");
    else if(SH_IS("diagnostics")){
        sh_out("Service uptime  ");sh_num(timer_ticks/100);sh_out(" s\nMemory  ");sh_num(usable_kib);
        sh_out(" KiB usable\nAllocated pages  ");sh_num(allocated_pages);
    }else if(SH_IS("pwd")){sh_ch('/');sh_out(sh8.cwd);}
    else if(SH_IS("ps")){
        unsigned count=0;
        for(unsigned i=1;i<=WINDOWS;i++){
            int info[8]={0};if(!wm_snapshot(i,info))continue;
            if(count++)sh_ch('\n');
            sh_num(i);sh_out("  ");sh_out((unsigned)info[6]<sizeof task_names/sizeof task_names[0]?task_names[info[6]]:"Application");
            if(!info[4])sh_out("  hidden");
        }
        if(!count)sh_out("No open windows.");
    }else if(SH_IS("apps")){
        for(unsigned i=0;i<sizeof shelf/sizeof shelf[0];i++){if(i)sh_ch('\n');sh_out(shelf[i].name);}
    }else if(SH_IS("fsinfo"))sh_listing("",0,1);
    else if(SH_IS("find")){
        char *word=sh_join(0);if(!word||!*word)return sh_fail("Use find NAME");
        sh_listing("",word,0);
    }else{
        int folder=SH_IS("ls")||SH_IS("cd");
        if(c->n>1||(!folder&&!c->n)||(c->n&&!*c->v[0]))return sh_fail("Expected a single path");
        char path[MC_NAME];
        if(!sh_resolve(c->n?c->v[0]:SH_IS("cd")?"~":".",path))return 0;
        if(folder){
            if(!sh_folder(path))return sh_fail("Folder not found");
            if(SH_IS("ls"))sh_listing(path,0,0);else memcpy(sh8.cwd,path,lx_len(path)+1);
        }else if(SH_IS("run")){
            if(!sh_hexpath(path))return sh_fail("Run only HEX programs inside a script");
            if(!sh_load(path,sh8.program,SH_SOURCE))return 0;
            return sh_eval(sh8.program);
        }else if(SH_IS("cat")){
            if(!sh_load(path,sh8.scratch,SH_REPORT))return 0;
            sh_out(lx_prefix(sh8.scratch,"data:image/")?"Image file. Use open to view it.":*sh8.scratch?sh8.scratch:"(empty file)");
        }else return sh_fail("Unknown workspace command");
    }
    return !sh8.error;
}
static int sh_plan(unsigned *line){
    char *s=sh8.script;sh8.count=0;
    for(*line=1;*s;(*line)++){
        char *start=s;
        while(*s&&*s!='\n'&&*s!='\r')s++;
        char *end=s;
        if(*s=='\r')s++;
        if(*s=='\n')s++;
        while(end>start&&sh_ws(end[-1]))end--;
        *end=0;
        while(sh_ws(*start))start++;
        if(!*start||*start=='#')continue;
        if(!sh_tokenize(start))return 0;
        if(!sh_permitted(sh8.cmd.cmd))return sh_fail("Unavailable in scripts. Type help script");
        if(str_eq(sh8.cmd.cmd,"run")&&(!sh8.cmd.n||!sh_hexpath(sh8.cmd.v[0])))return sh_fail("Run only HEX programs inside a script");
        if(sh8.count==SH_LINES)return sh_fail("Use up to 64 commands per script");
        sh8.step[sh8.count++]=(SHStep){start,*line};
    }
    if(!sh8.count)return sh_fail("This script has no commands");
    return 1;
}
static void sh_display(const char *text){
    unsigned i=0;
    for(;text[i]&&i<32000;i++)putc(text[i]);
    if(text[i])print("\nDisplay shortened. Open the report for all output.");
    putc('\n');
}
static int sh_run_script(const char *report){
    char saved[MC_NAME];memcpy(saved,sh8.cwd,sizeof saved);
    if(*report){
        if(!sh_suffix(report,".txt")&&!sh_suffix(report,".md")&&!sh_suffix(report,".log"))return sh_fail("Choose a new .txt, .md or .log report");
        if(ram_index(report)>=0||sh_folder(report))return sh_fail("The report already exists");
    }
    unsigned line=0;
    if(sh_plan(&line)){
        sh8.n=0;
        for(unsigned k=0;k<sh8.count;k++){
            SHStep *step=&sh8.step[k];line=step->line;
            if(k)sh_out("\n\n");
            sh_out("> ");sh_out(step->raw);sh_ch('\n');
            if(sh8.error||!sh_tokenize(step->raw)||!sh_query())break;
        }
        memcpy(sh8.cwd,saved,sizeof saved);
        if(!sh8.error)sh_ch('\n');
    }
    if(sh8.error){print("Script line ");print_num(line);print("  ");return 0;}
    sh8.report[sh8.n]=0;
    if(*report&&!sh_save(report,sh8.report,sh8.n))return 0;
    sh_display(sh8.report);print("Completed ");print_num(sh8.count);print(" commands");
    if(*report){print(" / Saved ~/");print(report);}
    putc('\n');return 1;
}
static int sh_script_command(int draft){
    SHCommand *c=&sh8.cmd;
    char report[MC_NAME]={0},path[MC_NAME];
    if(c->n<(unsigned)!draft||c->n>2u-(unsigned)draft)return sh_fail("Use script FILE.hxs [NEW.txt]");
    if(c->n>(unsigned)!draft&&(!sh_resolve(c->v[c->n-1],report)||!*report))return sh_fail("Choose a report name");
    if(draft){
        Document *d=lx_active();
        if(!sh_suffix(d->path,".hxs"))return sh_fail("Open an HXS draft first");
        memcpy(sh8.script,d->text,lx_len(d->text)+1);
    }else{
        if(!sh_resolve(c->v[0],path)||!sh_suffix(path,".hxs"))return sh_fail("Choose an .hxs script");
        if(!sh_load(path,sh8.script,SH_SOURCE))return 0;
    }
    return sh_run_script(report);
}
static int sh_new_template(SHCommand *c){
    char path[MC_NAME];
    if(c->n>1||!sh_resolve(c->n?c->v[0]:"~/projects/survey.hxs",path)||!sh_suffix(path,".hxs"))
        return sh_fail("Use template [FILE.hxs]");
    if(ram_index(path)<0){
        if(!sh_save(path,sh_template,sizeof sh_template-1))return 0;
        print("Created ~/");print(path);putc('\n');
    }else print("Existing script preserved\n");
    int id=ram_index(path);
    if(id<0||ramfiles[id].binary||ramfiles[id].length>=MC_DATA||!lx_open(path))return sh_fail("Cannot open script in editor");
    print("doc script / doc script NEW.txt\nscript ~/");print(path);putc('\n');return 1;
}
#define SH_LOG_FILE ".state/hxs.history"
static void sh_history_add(const char *s){
    unsigned n=lx_len(s);if(!n||n>1024)return;
    if(sh8.entries&&str_eq(sh8.history[(sh8.first+sh8.entries-1)%SH_HISTORY],s))return;
    if(sh8.entries==SH_HISTORY){sh8.first=(sh8.first+1)%SH_HISTORY;sh8.entries--;}
    memcpy(sh8.history[(sh8.first+sh8.entries++)%SH_HISTORY],s,n+1);
}
static void sh_enter(void){
    const char *profile=lp_current();
    if(str_eq(sh8.profile,profile))return;
    memcpy(sh8.profile,profile,lx_len(profile)+1);
    sh8.cwd[0]=0;sh8.save=sh8.entries=sh8.first=0;
    int i=ram_index(SH_LOG_FILE);
    if(i<0||ramfiles[i].binary||ramfiles[i].length>=MC_DATA||!lx_prefix(ramfiles[i].data,"HXS8\n"))return;
    sh8.save=1;memcpy(sh8.scratch,ramfiles[i].data,ramfiles[i].length+1);
    char *s=sh8.scratch+5;
    while(*s){char *line=s;while(*s&&*s!='\n')s++;if(*s)*s++=0;sh_history_add(line);}
}
static int sh_remember(void){
    int id=ram_index(SH_LOG_FILE);
    if(id>=0&&(ramfiles[id].binary||!lx_prefix(ramfiles[id].data,"HXS8\n")))return 0;
    if(!sh8.save){if(id>=0)memset(&ramfiles[id],0,sizeof ramfiles[id]);return 1;}
    unsigned start=sh8.entries,space=MC_DATA-6;
    while(start){
        unsigned len=lx_len(sh8.history[(sh8.first+start-1)%SH_HISTORY])+1;
        if(len>space)break;
        space-=len;start--;
    }
    char *body=sh8.scratch;unsigned n=5;memcpy(body,"HXS8\n",5);
    for(unsigned j=start;j<sh8.entries;j++){
        const char *cmd=sh8.history[(sh8.first+j)%SH_HISTORY];unsigned m=lx_len(cmd);
        memcpy(body+n,cmd,m);n+=m;body[n++]='\n';
    }
    body[n]=0;
    if(id<0)return sh_save(SH_LOG_FILE,body,n);
    memcpy(ramfiles[id].data,body,n+1);ramfiles[id].length=n;return 1;
}
static int sh_history(SHCommand *c){
    if(c->n>1)return sh_fail("history on|off|clear|QUERY");
    const char *q=c->n?c->v[0]:"";
    if(str_eq(q,"on")||str_eq(q,"off")||str_eq(q,"clear")){
        if(str_eq(q,"clear"))sh8.entries=sh8.first=0;
        else {
            sh8.save=str_eq(q,"on");
            if(sh8.save)sh8.entries=sh8.first=0;
        }
        if(!sh_remember())return sh_fail("Could not update history");
        print(str_eq(q,"clear")?"Command history cleared\n":sh8.save?"Saving future commands in this profile\n":"Profile history disabled and erased\n");
    }else{
        unsigned count=0;
        for(unsigned i=0;i<sh8.entries;i++){
            char *s=sh8.history[(sh8.first+i)%SH_HISTORY];
            if(!lx_contains(s,q))continue;
            print_num(i+1);print("  ");print(s);putc('\n');count++;
        }
        if(!count)print("No matching commands\n");
    }
    return 1;
}
static int sh_change(SHCommand *c){
    char path[MC_NAME],to[MC_NAME];
    if(!c->n||!*c->v[0]||!sh_resolve(c->v[0],path)||!*path)return sh_fail("Choose a workspace path");
    int id=ram_index(path);
    if(SH_IS("mkdir")){
        unsigned n=lx_len(path);
        if(c->n!=1||id>=0||sh_folder(path)||n+11>MC_NAME)return sh_fail("Choose a new folder");
        memcpy(path+n,"/.lite-dir",11);
        if(!sh_save(path,"",0))return 0;
    }else if(SH_IS("write")||SH_IS("append")||SH_IS("touch")){
        int touch=SH_IS("touch");
        if(touch?c->n!=1:c->n<2)return sh_fail("Use write FILE TEXT or touch FILE");
        if(id>=0&&touch){print("File already exists\n");return 1;}
        const char *s=touch?"":sh_join(1);
        if(id<0){
            if(!sh_save(path,s,lx_len(s)))return 0;
        }else{
            if(!SH_IS("append"))return sh_fail("File exists. Edit it or append text");
            struct mc_ramfile *f=&ramfiles[id];
            if(f->binary||f->length>=MC_DATA||f->length+lx_len(s)+2>MC_DATA)return sh_fail("Cannot append in this file");
            if(f->length&&f->data[f->length-1]!='\n')f->data[f->length++]='\n';
            memcpy(f->data+f->length,s,lx_len(s)+1);f->length+=lx_len(s);
        }
    }else{
        if(SH_IS("rm")){
            if(c->n!=1||lx_len(path)+6>=MC_NAME)return sh_fail("Choose a short filename");
            memcpy(to,"trash/",6);memcpy(to+6,path,lx_len(path)+1);
        }else if(c->n!=2||!*c->v[1]||!sh_resolve(c->v[1],to)||!*to)return sh_fail("Choose a target filename");
        if(!lx_transfer(path,to,!SH_IS("cp")))return sh_fail("Cannot transfer tree. Check paths, conflicts and space");
    }
    print("Workspace updated\n");return 1;
}
static int sh_interactive(SHCommand *c,int draft){
    if(SH_IS("help")||SH_IS("shell")){
        print("Lite shell / script FILE.hxs [NEW.txt]\n"
              "template [FILE.hxs]   doc script [REPORT]\n"
              "One command per line. # starts a comment.\n"
              "64 commands / 32768 bytes / 256 KiB report\n"
              "echo pwd date version about apps ps fsinfo\n"
              "diagnostics cat cd ls find hex calc run\n"
              "Scripts run only .hex or .hexlang programs.\n"
              "Interactive only, use shell COMMAND\n"
              "mkdir touch write append cp mv rm history\n"
              "selftest open FILE   command names are local\n");return 1;
    }
    if(SH_IS("history"))return sh_history(c);
    if(SH_IS("template"))return sh_new_template(c);
    if(SH_IS("script")||(SH_IS("run")&&c->n==1&&sh_suffix(c->v[0],".hxs")))return sh_script_command(draft);
    if(SH_IS("selftest")){
        int ok=sh_eval("let x = 2; print(x+3)")&&sh8.n==1&&sh8.report[0]=='5';
        print(ok?"PASS  HEX interpreter\n":"FAIL  HEX interpreter\n");
        print(!sh_permitted("write")&&!sh_permitted("script")?"PASS  Script restrictions\n":"FAIL  Script restrictions\n");
        return 1;
    }
    if(SH_IS("open")){
        char name[MC_NAME];
        if(c->n!=1||!sh_resolve(c->v[0],name))return sh_fail("Use shell open FILE");
        if(sh_folder(name)){memcpy(sh8.cwd,name,lx_len(name)+1);panel=FILES;return 1;}
        int i=ram_index(name);
        if(i<0||ramfiles[i].length>=MC_DATA||!lx_open(name))return sh_fail("Cannot open text file");
        return 1;
    }
    if(SH_IS("mkdir")||SH_IS("touch")||SH_IS("write")||SH_IS("append")||SH_IS("cp")||SH_IS("mv")||SH_IS("rm"))
        return sh_change(c);
    if(!sh_permitted(c->cmd)&&!SH_IS("hexlang"))return sh_fail("Unknown command. Try shell help");
    if(!sh_query())return 0;
    sh8.report[sh8.n]=0;
    if(sh8.n)sh_display(sh8.report);
    return 1;
}
static int lite_shell(const char *line){
    const char *s=take(line,"shell"),*draft=take(line,"doc script");
    int forced=!!s||!!draft;
    if(draft)s=line+4;
    if(!s)s=line;
    if(!*s&&forced)s="help";
    if(lx_len(s)>SH_SOURCE){if(forced)print("Command length limit\n");return forced;}
    sh8.n=0;sh8.error=0;
    SHCommand *c=&sh8.cmd;
    int parsed=sh_tokenize(s);
    if(!forced){
        int run=SH_IS("run")&&(sh_suffix(c->args,".hxs")||sh_hexpath(c->args)||lx_contains(c->args,".hxs\"")||lx_contains(c->args,".hex\""));
        int info=SH_IS("help")&&(str_eq(c->args,"script")||str_eq(c->args,"shell"));
        int hex=SH_IS("hex")&&*c->args&&!take(c->args,"sample")&&!take(c->args,"run")&&!take(c->args,"reset")&&
            !take(c->args,"step")&&!take(c->args,"back")&&!take(c->args,"to");
        if(!run&&!info&&!hex&&!SH_IS("template")&&!SH_IS("script")&&!SH_IS("hexlang")&&
           !SH_IS("pwd")&&!SH_IS("cd")&&!SH_IS("ls")&&!SH_IS("echo")&&!SH_IS("fsinfo")&&
           !SH_IS("diagnostics")&&!SH_IS("version")&&!SH_IS("about")&&!SH_IS("date")&&!SH_IS("find")&&
           !SH_IS("history")&&!SH_IS("mkdir"))return 0;
    }
    sh_enter();
    if(!SH_IS("history")&&parsed&&!SH_IS("help")){
        sh_history_add(s);
        if(sh8.save&&!sh_remember())print("History storage full\n");
    }
    if(!parsed||!sh_interactive(c,!!draft)){
        print(sh8.error?sh8.error:"Workspace command failed");putc('\n');
    }
    return 1;
}
#undef SH_IS
#undef SH_LOG_FILE
#endif
