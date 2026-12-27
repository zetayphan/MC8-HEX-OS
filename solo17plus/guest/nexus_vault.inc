/* Native project file services corresponding to Alpha 5 and V7. ZIPs contain
   only saved files. Staging avoids replacing a live project on any failure. */
#include "codec.h"
static unsigned vault_order[100];
static void vault_sort(NxArchive *c){
    for(unsigned i=0;i<c->nfiles;i++){
        unsigned j=i;
        while(j&&nx_order(c->files[vault_order[j-1]].name,c->files[i].name)>0){
            vault_order[j]=vault_order[j-1];j--;
        }
        vault_order[j]=i;
    }
}
static void vault_emit(const char *path){
    if(archive_doc.error||mc_blob_write(path,(uint8_t*)archive_doc.buf,archive_doc.size)<0)
        print("Need a fresh output name and enough space\n");
    else{print("Written ");print_num(archive_doc.size);print(" bytes\n");}
}
static int vault_arg(const char **arg,char name[81]){
    unsigned n=0;
    while(**arg&&**arg!=' '&&n<80)name[n++]=*(*arg)++;
    if(**arg&&**arg!=' ')return 0;
    *arg=spaces(*arg);name[n]=0;return n!=0;
}
typedef struct {unsigned off,crc,n,z,method;char name[81];} VaultMember;
static VaultMember members[100];
static unsigned vault_u16(const uint8_t *p){return p[0]|(p[1]<<8);}
static unsigned vault_u32(const uint8_t *p){return vault_u16(p)|(vault_u16(p+2)<<16);}
static void vault_w16(unsigned v){awc(v&255);awc((v>>8)&255);}
static void vault_w32(unsigned v){vault_w16(v);vault_w16(v>>16);}
static void vault_header(VaultMember *e,int directory){
    vault_w32(directory?0x02014b50:0x04034b50);
    if(directory)vault_w16(0x0314);
    vault_w16(20);vault_w16(0);vault_w16(e->method);vault_w16(0);vault_w16(33);
    vault_w32(e->crc);vault_w32(e->z);vault_w32(e->n);
    vault_w16(10+length(e->name));vault_w16(0);
    if(directory){
        vault_w16(0);vault_w16(0);vault_w16(0);vault_w32(0100644u<<16);vault_w32(e->off);
    }
    aws("workspace/");aws(e->name);
}
static int vault_label(const char *s){
    if(!*s||length(s)>32)return 0;
    while(*s){if(!alpha(*s)&&!digit(*s)&&*s!='-')return 0;s++;}
    return 1;
}
static void vault_backup(const char *arg){
    char path[81];NxArchive *c=collection();
    if(!vault_arg(&arg,path)||(*arg&&!vault_label(arg))){
        print("vault backup FILE.zip [LABEL]  1-32 letters, digits, _ or -\n");return;
    }
    if(!*arg)arg="MC8";
    vault_sort(c);
    for(unsigned i=0;i<c->nfiles;i++){
        NxFile *f=c->files+vault_order[i];VaultMember *e=members+i;
        const uint8_t *src=(const uint8_t*)c->code+f->off;
        e->off=archive_doc.size;copy(e->name,f->name);
        e->n=length((const char*)src);e->crc=mc_crc32(src,e->n);e->method=8;
        unsigned at=e->off+40+length(e->name);
        if(at>=sizeof archive_doc.buf){print("Archive too large\n");return;}
        int z=mc_deflate(src,e->n,(uint8_t*)archive_doc.buf+at,sizeof archive_doc.buf-at,MC_RAW);
        if(z<0){print("Compression failed\n");return;}
        e->z=z;vault_header(e,0);archive_doc.size+=z;
    }
    unsigned start=archive_doc.size;
    for(unsigned i=0;i<c->nfiles;i++)vault_header(members+i,1);
    unsigned size=archive_doc.size-start;
    vault_w32(0x06054b50);vault_w32(0);vault_w16(c->nfiles);vault_w16(c->nfiles);
    vault_w32(size);vault_w32(start);vault_w16(length(arg));aws(arg);
    vault_emit(path);
}
static int vault_same(const uint8_t *a,const uint8_t *b,unsigned n){
    for(unsigned i=0;i<n;i++)if(a[i]!=b[i])return 0;
    return 1;
}
static int vault_unpack(const char *path,int restore){
    uint8_t *zip=(uint8_t*)archive_doc.buf;
    int size=mc_blob_read(path,zip,sizeof archive_doc.buf);
    if(size<22||(restore&&nx.running))return 0;
    unsigned end=size-22;
    while(vault_u32(zip+end)!=0x06054b50){
        if(!end||size-22u-end>=32)return 0;
        end--;
    }
    if(end+22+vault_u16(zip+end+20)!=(unsigned)size||vault_u32(zip+end+4))return 0;
    unsigned n=vault_u16(zip+end+10),start=vault_u32(zip+end+16);
    if(start>end||vault_u32(zip+end+12)!=end-start||n>100||vault_u16(zip+end+8)!=n)return 0;
    char label[33];unsigned len=size-end-22;memcpy(label,zip+end+22,len);label[len]=0;
    if(len&&(length(label)!=len||!vault_label(label)))return 0;
    unsigned p=start,total=0,cursor=0;
    for(unsigned i=0;i<n;i++){
        if(end-p<46)return 0;
        uint8_t *a=zip+p;VaultMember *e=members+i;
        if(vault_u32(a)!=0x02014b50||(vault_u16(a+8)&~0x800u)||vault_u16(a+34))return 0;
        unsigned type=(vault_u32(a+38)>>16)&0170000;
        if(type&&type!=0100000)return 0;
        unsigned name=vault_u16(a+28),span=46+name+vault_u16(a+30)+vault_u16(a+32);
        if(name<11||name>90||span>end-p||!vault_same(a+46,(const uint8_t*)"workspace/",10))return 0;
        memcpy(e->name,a+56,name-10);e->name[name-10]=0;
        if(length(e->name)!=name-10||!arc_name(e->name,0))return 0;
        for(unsigned j=0;j<i;j++)if(str_eq(e->name,members[j].name))return 0;
        e->method=vault_u16(a+10);e->n=vault_u32(a+24);e->z=vault_u32(a+20);e->crc=vault_u32(a+16);
        if((e->method!=0&&e->method!=8)||e->n>=NX_MAX_SOURCE||(total+=e->n)>2000000)return 0;
        if(vault_u32(a+42)!=cursor||start-cursor<30+name)return 0;
        uint8_t *b=zip+cursor;
        if(vault_u32(b)!=0x04034b50||!vault_same(a+6,b+4,22)||!vault_same(a+46,b+30,name))return 0;
        e->off=cursor+30+name+vault_u16(b+28);
        if(e->off>start||e->z>start-e->off)return 0;
        cursor=e->off+e->z;p+=span;
    }
    if(p!=end||cursor!=start)return 0;
    pending=*collection();
    if(restore)for(unsigned i=0;i<n;i++){
        int j=arc_file(&pending,members[i].name);if(j>=0)arc_drop_file(&pending,j);
    }
    for(unsigned i=0;i<n;i++){
        VaultMember *e=members+i;uint8_t *src=zip+e->off,*dst=(uint8_t*)nx_scratch;
        if(e->method==8){
            if(mc_inflate(src,e->z,dst,e->n,MC_RAW)!=(int)e->n)return 0;
        }else{
            if(e->z!=e->n)return 0;
            memcpy(dst,src,e->n);
        }
        dst[e->n]=0;
        if(mc_crc32(dst,e->n)!=e->crc||length(nx_scratch)!=e->n||!nx_utf8(nx_scratch))return 0;
        if(restore&&!arc_put_file(&pending,e->name,nx_scratch))return 0;
    }
    if(restore)*collection()=pending;
    print(restore?"Restored ":"Verified ");print_num(n);print(" files  ");print(label);putc('\n');
    return 1;
}
/* Split conventional CR, LF and CRLF project text without altering it. */
static const char *vault_line(const char *p,const char **end){
    while(*p&&*p!='\r'&&*p!='\n')p++;
    *end=p;
    if(*p=='\r')p++;
    if(*p=='\n')p++;
    return p;
}
static char vault_lower(char c){return c>='A'&&c<='Z'?c+32:c;}
static int vault_match(const char *p,const char *end,const char *q){
    for(;p<end;p++){
        unsigned i=0;
        while(q[i]&&p+i<end&&vault_lower(q[i])==vault_lower(p[i]))i++;
        if(!q[i])return 1;
    }
    return 0;
}
static void vault_query(const char *term,const char *path){
    if(!*term||length(term)>100){print("Search term must be 1 to 100 bytes\n");return;}
    NxArchive *c=collection();vault_sort(c);unsigned count=0;
    aws("{\"matches\":[");
    for(unsigned i=0;i<c->nfiles&&count<100;i++){
        NxFile *f=c->files+vault_order[i];const char *p=c->code+f->off;
        if(!nx_utf8(p))continue;
        for(unsigned line=1;*p&&count<100;line++){
            const char *text=p,*end;p=vault_line(p,&end);
            if(!vault_match(text,end,term))continue;
            char snippet[721];unsigned n=0;
            for(unsigned j=0;j<180&&text+n<end;j++)n=char_next(text,n);
            memcpy(snippet,text,n);snippet[n]=0;
            if(count++)awc(',');
            aws("{\"file\":");awq(f->name);aws(",\"line\":");awn(line);aws(",\"preview\":");awq(snippet);awc('}');
            if(!path&&count<=15){print(f->name);print(" L");print_num(line);putc(' ');print(snippet);putc('\n');}
        }
    }
    aws("],\"truncated\":");aws(count==100?"true}":"false}");
    if(path)vault_emit(path);
    else{print_num(count);print(count==100?" matches (limit)\n":" matches\n");}
}
static void vault_issue(unsigned *count,unsigned line,const char *msg,char ch){
    if((*count)++>=100)return;
    if(*count>1)awc(',');
    aws("{\"line\":");awn(line);aws(",\"severity\":");awq(ch?"warning":"info");
    aws(",\"message\":\"");aws(msg);if(ch)awc(ch);aws("\"}");
}
/* Match the original heuristic scanner, including brackets in comments. */
static void vault_lint(const char *path){
    static unsigned open_brackets[100000];
    unsigned depth=0,count=0,chars=0;
    const char *p=nx.source;
    for(unsigned i=0;p[i];i=char_next(p,i))chars++;
    if(chars>LEN(open_brackets)){print("V7 lint accepts up to 100000 characters\n");return;}
    aws("{\"issues\":[");
    for(unsigned line=1;*p;line++){
        const char *text=p,*end;p=vault_line(p,&end);
        unsigned n=0,tab=0;
        for(unsigned i=0;text+i<end;i=char_next(text,i)){n++;if(text[i]=='\t')tab=1;}
        if(n>160)vault_issue(&count,line,"Line exceeds 160 characters",0);
        if(tab)vault_issue(&count,line,"Tab character; consider spaces",0);
        while(text<end){
            char c=*text++;
            if(c=='('||c=='['||c=='{')open_brackets[depth++]=(line<<8)|(unsigned)c;
            else if(c==')'||c==']'||c=='}'){
                unsigned match=c==')'?'(':c==']'?'[':'{';
                if(depth&&(open_brackets[depth-1]&255)==match)depth--;
                else vault_issue(&count,line,"Unmatched closing bracket ",c);
            }
        }
    }
    for(unsigned i=0;i<depth;i++)vault_issue(&count,open_brackets[i]>>8,"Unclosed bracket ",open_brackets[i]&255);
    aws("],\"count\":");awn(count);
    aws(",\"note\":\"Heuristic lint only; brackets inside strings/comments may trigger false positives.\"}");
    print_num(count);print(" lint issues\n");vault_emit(path);
}
typedef struct {const char *action;char name[165];uint64_t time;} VaultEvent;
static VaultEvent activity[NPROJECTS][40];
static unsigned num_events[NPROJECTS];
static void vault_log(const char *action,const char *name,const char *to){
    unsigned *n=num_events+active_project;
    VaultEvent *e=activity[active_project]+((*n)++%40);
    e->action=action;e->time=nx_clock/100;copy(e->name,name);
    if(to){copy(e->name+length(name)," -> ");copy(e->name+length(name)+4,to);}
}
static void vault_stats(const char *path,int list){
    NxArchive *c=collection();
    if(list){
        vault_sort(c);awc('[');
        for(unsigned i=0;i<c->nfiles;i++){
            NxFile *f=c->files+vault_order[i];
            if(i)awc(',');
            aws("{\"name\":");awq(f->name);aws(",\"bytes\":");awn(length(c->code+f->off));awc('}');
        }
        awc(']');
    }else{
        aws("{\"files\":");awn(c->nfiles);aws(",\"workspace_bytes\":");awn(c->used-c->nfiles);
        aws(",\"recent_activity\":[");
        unsigned n=num_events[active_project],begin=n>12?n-12:0;
        for(unsigned i=begin;i<n;i++){
            VaultEvent *e=activity[active_project]+i%40;
            if(i!=begin)awc(',');
            aws("{\"action\":");awq(e->action);aws(",\"name\":");awq(e->name);
            aws(",\"time\":");awn(e->time);awc('}');
        }
        aws("]}");
    }
    if(*path)vault_emit(path);
    else{archive_doc.buf[archive_doc.size]=0;print(archive_doc.buf);putc('\n');}
}
static int vault_command(const char *s){
    const char *arg=prefix(s,"vault"),*a;
    if(!arg)return 0;
    archive_doc.size=archive_doc.error=0;
    NxArchive *c=collection();char file[81];
    if((a=prefix(arg,"backup")))vault_backup(a);
    else if((a=prefix(arg,"verify"))||(a=prefix(arg,"restore"))){
        if(!vault_unpack(a,*arg=='r'))print("Invalid snapshot, workspace full or VM running. Unchanged.\n");
    }else if((a=prefix(arg,"create"))){
        if(arc_file(c,a)>=0||!arc_put_file(c,a,""))print("Check filename, free space or duplicate\n");
        else{vault_log("create",a,0);print("Created\n");}
    }else if((a=prefix(arg,"delete"))){
        int i=arc_file(c,a);
        if(i<0||nx.running)print("Missing file or VM running\n");
        else{arc_drop_file(c,i);vault_log("delete",a,0);print("Deleted\n");}
    }else if((a=prefix(arg,"rename"))&&vault_arg(&a,file)){
        int i=arc_file(c,file);
        if(i<0||arc_file(c,a)>=0||!arc_name(a,0)||nx.running)print("Check names and stop the VM\n");
        else{
            copy(c->files[i].name,a);vault_log("rename",file,a);print("Renamed\n");
            for(unsigned j=0;j<NTABS;j++){
                Document *d=project()->doc+j;
                if(d->base&&str_eq(d->title,file))copy(d->title,a);
            }
        }
    }else if((a=prefix(arg,"list"))||(a=prefix(arg,"stats")))vault_stats(a,*arg=='l');
    else if((a=prefix(arg,"query"))&&vault_arg(&a,file))vault_query(a,file);
    else if((a=prefix(arg,"search")))vault_query(a,0);
    else if((a=prefix(arg,"lint"))&&*a)vault_lint(a);
    else if((a=prefix(arg,"complete"))&&vault_arg(&a,file)&&length(a)<=80){
        editor_suggest(a);aws("{\"suggestions\":[");
        for(unsigned i=0;i<suggest_count;i++){if(i)awc(',');awq(suggestion(i));}
        aws("]}");suggest_count=0;vault_emit(file);
    }else{
        print("vault create NAME / rename OLD NEW\nvault delete NAME / list [FILE] / stats [FILE]\nvault search TERM / query FILE TERM\nvault lint FILE / complete FILE [PREFIX]\nvault backup FILE.zip [LABEL]\nvault verify FILE.zip / restore FILE.zip\n");
    }
    return 1;
}
