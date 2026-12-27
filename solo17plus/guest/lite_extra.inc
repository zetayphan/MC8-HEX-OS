/* Local data tools, shared through RAMFS. Text edits commit explicitly and
   compare the opened version first, so a second application can't lose work. */
static unsigned lx_len(const char *s){unsigned n=0;while(s[n])n++;return n;}
static int lx_prefix(const char *s,const char *p){
    while(*p&&*p==*s){p++;s++;}
    return !*p;
}
static int lx_contains(const char *s,const char *p){
    if(!*p)return 1;
    while(*s){
        unsigned j=0;
        while(s[j]&&p[j]){
            char a=s[j],b=p[j];
            if(a>='A'&&a<='Z')a+=32;
            if(b>='A'&&b<='Z')b+=32;
            if(a!=b)break;
            j++;
        }
        if(!p[j])return 1;
        s++;
    }
    return 0;
}
static int lx_arg(const char **s,char *dest){
    unsigned n=0;
    while(**s&&**s!=' '){
        if(n==MC_NAME-1)return 0;
        dest[n++]=*(*s)++;
    }
    while(**s==' ')(*s)++;
    dest[n]=0;return n>0;
}
static int lx_new(const char *name,const char *text,int replace){
    if(!ram_path(name)||lx_len(text)>=MC_DATA)return 0;
    int i=ram_index(name);
    if(i>=0&&(!replace||ramfiles[i].binary))return 0;
    if(i<0){ram_touch(name);i=ram_index(name);}
    if(i<0)return 0;
    struct mc_ramfile *f=&ramfiles[i];
    f->length=lx_len(text);
    memcpy(f->data,text,f->length+1);return 1;
}
static void lx_result(int ok){
    print(ok?"Updated in RAM\n":"Check name, space or file type. No change.\n");
}
#include "lite_archive.inc"
static unsigned lx_sort,lx_page,lx_rows=8;
static char lx_filter[MC_NAME];
static int lx_order[MC_FILES];
static int lx_before(int a,int b){
    if(lx_sort==2)return ramfiles[a].length>ramfiles[b].length;
    if(!lx_sort)return a<b;
    const char *s=ramfiles[a].name,*t=ramfiles[b].name;
    while(*s&&*s==*t){s++;t++;}
    return *s<*t;
}
static unsigned lx_files(void){
    unsigned n=0;
    for(unsigned i=0;i<MC_FILES;i++){
        const struct mc_ramfile *f=ramfiles+i;
        if(!f->used||!lx_contains(f->name,lx_filter))continue;
        unsigned j=n++;
        while(j&&lx_before(i,lx_order[j-1])){lx_order[j]=lx_order[j-1];j--;}
        lx_order[j]=i;
    }
    if(lx_page*lx_rows>=n)lx_page=n?(n-1)/lx_rows:0;
    return n;
}
#include "lite_tree.inc"
static int lx_move(const char *s,int op){
    char name[MC_NAME],to[MC_NAME];
    if(!lx_arg(&s,name))return 0;
    if(op==2||op==3){
        if(*s||lx_len(name)+6>=MC_NAME||lx_prefix(name,"trash/"))return 0;
        memcpy(to,"trash/",6);memcpy(to+6,name,lx_len(name)+1);
        if(op==3){
            char tmp[MC_NAME];memcpy(tmp,to,sizeof tmp);
            memcpy(to,name,sizeof name);memcpy(name,tmp,sizeof name);
        }
    }else if(!lx_arg(&s,to)||*s)return 0;
    return lx_transfer(name,to,op!=0);
}
#include "editor12.h"
enum { LX_UNDO=24 };
typedef struct {uint16_t size,raw;uint32_t crc;} LxRevision;
typedef struct {
    char path[MC_NAME],text[MC_DATA],base[MC_DATA],undo[MC_DATA];
    unsigned dirty,exists,history,top,pc,redo;
    LxRevision revisions[LX_UNDO];
    Edit12 ed;
} Document;
static Document lx_docs[16];
static unsigned lx_doc;
static unsigned recent_serial17[16],file_clock17;
static Document *lx_active(void){return lx_docs+lx_doc;}
static int lx_open(const char *name){
    if(!ram_path(name))return 0;
    int empty=-1,i=ram_index(name);
    if(i>=0&&(ramfiles[i].binary||ramfiles[i].length>=MC_DATA))return 0;
    for(int j=0;j<16;j++){
        if(str_eq(name,lx_docs[j].path)){lx_doc=j;recent_serial17[j]=++file_clock17;panel=7;return 1;}
        if(empty<0&&!*lx_docs[j].path)empty=j;
    }
    if(empty<0)return 0;
    lx_doc=empty;recent_serial17[empty]=++file_clock17;Document *d=lx_active();memset(d,0,sizeof *d);
    memcpy(d->path,name,lx_len(name)+1);
    if(i>=0){
        d->exists=1;memcpy(d->base,ramfiles[i].data,ramfiles[i].length+1);
        memcpy(d->text,d->base,sizeof d->text);
    }
    panel=7;return 1;
}
/* Validate a save without mutating the tab or its underlying file. */
static int lx_writable(Document *d,const char *name){
    if(!*d->path||!ram_path(name))return 0;
    int i=ram_index(name);
    if(d->exists&&str_eq(name,d->path)){
        if(i<0||ramfiles[i].binary||!str_eq(d->base,ramfiles[i].data)){
            print("Source changed. Use doc save NEWNAME\n");return 0;
        }
    }else if(i>=0)return 0;
    for(unsigned j=0;j<16;j++)if(lx_docs+j!=d&&str_eq(name,lx_docs[j].path))return 0;
    return 1;
}
static int lx_save_doc(Document *d,const char *name){
    if(!*name)name=d->path;
    if(!lx_writable(d,name))return 0;
    int same=str_eq(name,d->path);
    if(!lx_new(name,d->text,same&&d->exists))return 0;
    if(!same)memcpy(d->path,name,lx_len(name)+1);
    d->dirty=0;d->exists=1;memcpy(d->base,d->text,sizeof d->base);return 1;
}
/* The desktop serializes these operations. Preflight every draft and
   available record before committing any tab, without changing focus. */
static int lx_flush_docs14(void){
    unsigned free=0,needed=0;
    for(unsigned i=0;i<MC_FILES;i++)free+=!ramfiles[i].used;
    for(Document *d=lx_docs;d<lx_docs+16;d++)if(d->dirty){
        if(!lx_writable(d,d->path)){
            print("Cannot save draft  ");print(d->path);putc('\n');return 0;
        }
        needed+=!d->exists;
    }
    if(needed>free){print("Insufficient room for drafts.\n");return 0;}
    for(Document *d=lx_docs;d<lx_docs+16;d++)
        if(d->dirty&&!lx_save_doc(d,""))return 0;
    return 1;
}
static int lx_note14(const char *line){
    unsigned n=lx_len(line);
    if(!n||n>MC_DATA-2)return 0;
    for(unsigned i=0;i<n;i++)if((unsigned char)line[i]<32)return 0;
    int id=ram_index("notes.txt");
    unsigned old=id<0?0:ramfiles[id].length;
    if(id>=0&&(ramfiles[id].binary||old>MC_DATA-n-2))return 0;
    Document *tab=0;
    for(unsigned i=0;i<16;i++)if(str_eq(lx_docs[i].path,"notes.txt"))tab=lx_docs+i;
    if(tab&&tab->dirty){print("Save your notes.txt draft first.\n");return 0;}
    note(line);id=ram_index("notes.txt");
    if(id<0||ramfiles[id].length!=old+n+1)return 0;
    /* Keep a clean editor tab synchronized with the Notes app. */
    if(tab){
        memcpy(tab->text,ramfiles[id].data,old+n+2);
        memcpy(tab->base,tab->text,old+n+2);
        tab->exists=1;tab->history=tab->redo=tab->pc=0;
        edbound(&tab->ed,tab->text);
    }
    panel=NOTES;return 1;
}
/* Copy tab labels back to shared memory before leaving the Lite map.
   A null buffer selects the tab and starts the direct editor. */
/* No editor pointer crosses the app boundary. Include dirty drafts that
   do not have a backing RAM record yet. */
int lite_find16(unsigned tab,char *name,char *preview,unsigned cap){APP11_SCOPE(A_LITE,0)
    if(tab>=16||!*lx_docs[tab].path)return 0;
    const Document *d=lx_docs+tab;
    if(name){
        unsigned j=0;
        while(j+1<MC_NAME&&d->path[j]){name[j]=d->path[j];j++;}
        name[j]=0;
    }
    if(preview&&cap){
        unsigned j=0;
        while(j+1<cap&&j<MC_DATA&&d->text[j]){preview[j]=d->text[j];j++;}
        preview[j]=0;
    }
    return d->dirty?2:1;
}
int lite_tab14(unsigned tab,char *label){APP11_SCOPE(A_LITE,0)
    if(tab>=16||!*lx_docs[tab].path)return 0;
    Document *d=lx_docs+tab;
    if(!label){lx_doc=tab;recent_serial17[tab]=++file_clock17;panel=7;d->ed.enabled=1;d->ed.finding=0;return 1;}
    unsigned n=0;
    if(d->dirty){label[n++]='*';label[n++]=' ';}
    const char *p=d->path;
    if(lx_len(p)>30){label[n++]='.';label[n++]='.';p+=lx_len(p)-28;}
    while(*p)label[n++]=*p++;
    label[n]=0;return 1;
}
int lite_desktop14(unsigned op,const char *text){APP11_SCOPE(A_LITE,0)
    if(op==3)return lx_flush_docs14();
    if(!text)return 0;
    if(op==4)return lx_note14(text);
    if(op==2&&!*text)return lx_save_doc(lx_active(),"");
    if(!zname(text)||ram_index(text)>=0)return 0;
    for(unsigned i=0;i<16;i++)if(str_eq(lx_docs[i].path,text))return 0;
    if(op==1){
        if(!lx_open(text))return 0;
        Document *d=lx_active();
        d->dirty=d->ed.enabled=1;
        return 1;
    }
    if(op==2)return lx_save_doc(lx_active(),text);
    if(op==5){
        unsigned n=lx_len(text);
        if(n<=4||text[n-5]=='/')return 0;
        if(str_eq(text+n-4,".png"))return hd.mode?hd_save(text):art_save(text,1);
        if(!hd.mode&&str_eq(text+n-4,".art"))return art_save(text,0);
    }
    return 0;
}
static unsigned lx_offset(const char *s,unsigned line){
    unsigned i=0;
    while(line&&s[i]){if(s[i]=='\n')line--;i++;}
    return line?MC_DATA:i;
}
/* Each tab reserves virtual space for 24 incompressible revisions.
   Only the packed prefix is touched. Short edits no longer fault in an
   8 KiB slot each. Revision metadata is reset along with its document. */
static uint8_t lx_history[16][LX_UNDO*MC_DATA],lx_compressed[MC_DATA];
_Static_assert(MC_DATA<=65535,"revision size field");
static unsigned lx_history_bytes(Document *d,unsigned count){
    unsigned bytes=0;
    for(unsigned i=0;i<count;i++)bytes+=d->revisions[i].size;
    return bytes;
}
static LxRevision lx_encode_text(const char *text){
    unsigned n=lx_len(text)+1;
    const uint8_t *src=(const uint8_t *)text;
    int z=n>4?mc_deflate(src,n,lx_compressed,n-1,MC_RAW):-1;
    if(z<=0){memcpy(lx_compressed,src,n);z=n;}
    return (LxRevision){z,n,mc_crc32(src,n)};
}
static void lx_remember(Document *d){
    uint8_t *data=lx_history[d-lx_docs];
    unsigned bytes=lx_history_bytes(d,d->history);
    if(d->history==LX_UNDO){
        unsigned drop=d->revisions[0].size;
        bytes-=drop;
        for(unsigned i=0;i<bytes;i++)data[i]=data[i+drop];
        for(unsigned i=1;i<LX_UNDO;i++)d->revisions[i-1]=d->revisions[i];
        d->history--;
    }
    /* An edit after undo replaces the discarded redo suffix. */
    LxRevision entry=lx_encode_text(d->text);
    memcpy(data+bytes,lx_compressed,entry.size);
    d->revisions[d->history++]=entry;d->redo=0;
}
static int lx_rewind(Document *d,int redo){
    if(redo?!d->redo:!d->history)return 0;
    unsigned index=redo?d->history:d->history-1;
    unsigned pos=lx_history_bytes(d,index),total=lx_history_bytes(d,d->history+d->redo);
    LxRevision old=d->revisions[index];
    if(!old.size||old.size>old.raw||old.raw>MC_DATA||total>LX_UNDO*MC_DATA)return 0;
    uint8_t *data=lx_history[d-lx_docs]+pos;
    if(old.size==old.raw)memcpy(d->undo,data,old.raw);
    else if(mc_inflate(data,old.size,(uint8_t*)d->undo,old.raw,MC_RAW)!=old.raw)return 0;
    if(d->undo[old.raw-1]||mc_crc32((uint8_t*)d->undo,old.raw)!=old.crc)return 0;
    /* The selected revision becomes the inverse operation. Move only
       the packed suffix and commit after validation. Each record is
       bounded by MC_DATA, so even 24 raw versions always fit. */
    LxRevision next=lx_encode_text(d->text);
    unsigned tail=total-pos-old.size;
    if(next.size>old.size){
        for(unsigned i=tail;i;i--)data[next.size+i-1]=data[old.size+i-1];
    }else if(next.size<old.size){
        for(unsigned i=0;i<tail;i++)data[next.size+i]=data[old.size+i];
    }
    memcpy(data,lx_compressed,next.size);d->revisions[index]=next;
    memcpy(d->text,d->undo,old.raw);
    if(redo){d->history++;d->redo--;}
    else {d->history--;d->redo++;}
    d->pc=d->top=0;d->dirty=!str_eq(d->text,d->base);return 1;
}
static void lx_history_report(Document *d){
    unsigned count=d->history+d->redo,raw=0;
    for(unsigned i=0;i<count;i++)raw+=d->revisions[i].raw;
    print("Undo ");print_num(d->history);print("  Redo ");print_num(d->redo);
    print("\nStored bytes ");print_num(lx_history_bytes(d,count));
    print("  Raw bytes ");print_num(raw);putc('\n');
}
static int lx_change(Document *d,const char *s,unsigned which){
    char *text=d->text;unsigned len=lx_len(text),a=len,b=len;
    if(which!=0){
        int line=readval(&s,8191);
        if(line<=0||(a=lx_offset(text,line-1))>len)return 0;
        b=a;
        if(which!=1){
            if(a>=len)return 0;
            while(b<len&&text[b]!='\n')b++;
            if(b<len)b++;
        }
    }
    if(which==3&&*s)return 0;
    unsigned pad=which==0&&len&&text[len-1]!='\n';
    unsigned need=pad+(which==3?0:lx_len(s)+1);
    if(len-(b-a)+need>=MC_DATA)return 0;
    lx_remember(d);memcpy(d->undo,text,len+1);
    unsigned pos=a;
    if(pad)text[pos++]='\n';
    if(which!=3){memcpy(text+pos,s,lx_len(s));pos+=lx_len(s);text[pos++]='\n';}
    memcpy(text+pos,d->undo+b,len+1-b);d->dirty=1;d->pc=0;
    d->top=0;for(unsigned j=0;j<pos;j++)d->top+=text[j]=='\n';
    d->ed.pos=d->ed.anchor=pos;d->top=d->top>5?d->top-5:0;
    return 1;
}
#include "lite_direct12.inc"
static void lx_editor(const char *s){
    const char *v;
    Document *d=lx_active();
    if(str_eq(s,"tabs")){
        for(unsigned i=0;i<16;i++)if(*lx_docs[i].path){
            print_num(i+1);print(i==lx_doc?" * ":"   ");print(lx_docs[i].path);
            print(lx_docs[i].dirty?" (draft)\n":"\n");
        }
        return;
    }
    if((v=take(s,"tab"))){
        int id=readval(&v,16);
        if(*v||id<=0||!*lx_docs[id-1].path)print("No such tab\n");
        else {lx_doc=id-1;panel=7;}
        return;
    }
    if(!*d->path){print("Start with edit NAME\n");return;}
    panel=7;
    if(lx_direct12(d,s))return;
    if((v=take(s,"add")))lx_result(lx_change(d,v,0));
    else if((v=take(s,"insert")))lx_result(lx_change(d,v,1));
    else if((v=take(s,"set")))lx_result(lx_change(d,v,2));
    else if((v=take(s,"delete")))lx_result(lx_change(d,v,3));
    else if((v=take(s,"save")))lx_result(lx_save_doc(d,v));
    else if(str_eq(s,"history"))lx_history_report(d);
    else if(str_eq(s,"undo")||str_eq(s,"redo")){
        if(!lx_rewind(d,*s=='r'))print("End of edit history\n");
    }else if(str_eq(s,"close")){
        if(d->dirty){print("Save the draft before closing\n");return;}
        memset(d,0,sizeof *d);panel=FILES;
    }else if((v=take(s,"find"))&&*v){
        unsigned line=1;const char *x=d->text;
        while(*x){
            unsigned k=0;while(x[k]&&x[k]!='\n')k++;
            char part[MC_DATA];memcpy(part,x,k);part[k]=0;
            if(lx_contains(part,v)){print("Line ");print_num(line);print("  ");print(part);putc('\n');d->top=line-1;return;}
            x+=k+!!x[k];line++;
        }
        print("No match\n");
    }else if(str_eq(s,"next")||str_eq(s,"prev")){
        if(s[0]=='p')d->top=d->top>4?d->top-4:0;
        else if(lx_offset(d->text,d->top+4)<lx_len(d->text))d->top+=4;
    }else if(!*s||str_eq(s,"show")){print(d->text);putc('\n');}
    else print("doc type / goto LINE COL / copy / paste\ndoc add TEXT / set N TEXT / insert N TEXT / delete N\n"
               "doc save [NAME] / find TERM / undo / redo / history / tabs / tab N / close\n");
}
static void lx_label(int x,int y,const char *s,int width,unsigned color){
    char text[128];int n=0;
    while(*s&&*s!='\n'&&n<127&&6*(n+1)<=width){
        char c=*s++;text[n++]=c>=32&&c<=126?c:' ';
    }
    text[n]=0;native_text(x,y,text,1,color);
}
static void lx_draw_doc(int x,int y,int w,int h){
    Document *d=lx_active();
    if(d->ed.enabled){edpaint(&d->ed,d->text,x,y,w,h,d->path,0,0);return;}
    native_icon(12,x+6,y+4,1);
    lx_label(x+40,y+13,d->path,w-112,LIGHT);
    native_text(x+w-60,y+13,d->dirty?"DRAFT":"EDITOR",1,d->dirty?FRUIT:AQUA);
    unsigned pos=lx_offset(d->text,d->top);
    int row=0;
    while(pos<MC_DATA&&d->text[pos]&&row*15+47<=h){
        native_num(x+8,y+36+row*15,d->top+row+1,1,MUTED);
        lx_label(x+42,y+36+row*15,d->text+pos,w-50,AQUA);
        while(d->text[pos]&&d->text[pos]!='\n')pos++;
        if(d->text[pos])pos++;
        row++;
    }
}
static void home_text14(int,int,const char *,unsigned,unsigned);
static void lx_draw_files(int x,int y,int w,int h){
    native_icon(6,x+6,y+5,1);
    native_text(x+40,y+13,"FILES",1,LIGHT);
    lx_rows=(h-34)/24;
    if(!lx_rows)lx_rows=1;
    unsigned n=lx_files();
    native_num(x+82,y+13,n,1,AQUA);
    native_text(x+w-86,y+13,"PAGE",1,MUTED);native_num(x+w-52,y+13,lx_page+1,1,LIGHT);
    if(!n)native_text(x+10,y+44,"No files in this view",1,MUTED);
    for(unsigned j=0;j<lx_rows&&lx_page*lx_rows+j<n;j++){
        struct mc_ramfile *r=&ramfiles[lx_order[lx_page*lx_rows+j]];
        int yy=y+34+24*j;
        unsigned bg=j%2?0x1a253e:0x212f4d;
        rect(x+4,yy,w-8,22,bg);
        char title[MC_NAME];unsigned t=0;
        while(t<MC_NAME-1&&r->name[t]&&8*(int)t<w-128){title[t]=r->name[t];t++;}
        title[t]=0;
        home_text14(x+12,yy+4,title,r->binary?FRUIT:AQUA,bg);
        native_text(x+w-102,yy+8,r->binary?"RAW":"TEXT",1,MUTED);
        native_num(x+w-48,yy+8,r->length,1,LIGHT);
    }
}
static void lx_pick_file(int y){
    if(y<34)return;
    unsigned row=(y-34)/24,n=lx_files();
    if(row>=lx_rows||row+lx_page*lx_rows>=n)return;
    struct mc_ramfile *f=&ramfiles[lx_order[row+lx_page*lx_rows]];
    putc('\n');
    if(f->binary){
        unsigned n=lx_len(f->name);
        if(n>4&&str_eq(f->name+n-4,".art")){
            if(art_load(f->name)){paint_end();panel=PAINT;}
            else print("Invalid picture.\n");
        }else if(f->length>=8&&(((uint8_t)f->data[0]==137&&f->data[1]=='P')||(f->data[0]=='G'&&f->data[1]=='I'&&f->data[2]=='F')||
            ((uint8_t)f->data[0]==255&&(uint8_t)f->data[1]==216)||(f->length>=12&&f->data[0]=='R'&&f->data[8]=='W'&&f->data[9]=='E'))){
            char cmd[80]="preview ";memcpy(cmd+8,f->name,lx_len(f->name)+1);paint_extra(cmd);
        }else ram_size(f->name);
    }else if(lx_open(f->name))lx_type12(lx_active(),1);
    else print("No free editor tab\n");
    wm_prompt();
}
static char lx_calpath[18]="agenda/00000000";
static const char *lx_day(unsigned day){
    unsigned n=year*10000+month*100+day;
    for(int i=14;i>=7;i--){lx_calpath[i]='0'+n%10;n/=10;}
    return lx_calpath;
}
static void lx_agenda(const char *s,int write){
    int day=*s?readval(&s,days(year,month)):0;
    if(day<0||(write&&(!day||!*s))||(!write&&*s)){
        print("event DAY TEXT / agenda [DAY]\n");return;
    }
    panel=CALENDAR;
    if(write){
        const char *path=lx_day(day);int i=ram_index(path);
        if(i<0){ram_touch(path);i=ram_index(path);}
        if(i<0)return;
        struct mc_ramfile *f=&ramfiles[i];unsigned n=lx_len(s);
        if(f->binary||f->length+n+2>MC_DATA){print("Event file unavailable\n");return;}
        memcpy(f->data+f->length,s,n);f->length+=n;
        f->data[f->length++]='\n';f->data[f->length]=0;
    }
    int found=0;
    for(unsigned i=1;i<=days(year,month);i++)if(!day||i==(unsigned)day){
        const char *path=lx_day(i);int j=ram_index(path);
        if(j>=0&&!ramfiles[j].binary){
            print(path);print("  ");print(ramfiles[j].data);found=1;
        }
    }
    if(!found)print("No scheduled events\n");
}
static struct {unsigned n;double values[256],mean;} lx_pinned;
static void lx_research(const char *a){
    if(!sample_count){print("Use exchange studio first\n");return;}
    if(str_eq(a,"pin")){
        lx_pinned.n=sample_count;lx_pinned.mean=total/sample_count;
        memcpy(lx_pinned.values,samples,sample_count*sizeof(double));print("Sample set pinned\n");
    }else if(str_eq(a,"compare")&&lx_pinned.n==sample_count){
        double d=0;
        for(unsigned j=0;j<sample_count;j++){
            double delta=samples[j]-lx_pinned.values[j];d+=delta<0?-delta:delta;
        }
        result("Previous mean ",lx_pinned.mean);result("  Mean change (absolute) ",d/sample_count);putc('\n');
    }else if((a=take(a,"report"))){
        static char html[MC_DATA];char *p=html;
        const char *prefix="<!doctype html><meta charset=utf-8><title>MC-8 Research</title><style>body{max-width:44em;margin:auto;font:16px system-ui}meter{width:50%}</style><h1>HEX Research</h1><h2>";
        while(*prefix)*p++=*prefix++;
        for(const char *q=dataset;*q;) *p++=*q++;
        const char *sub="</h2>Mean ";while(*sub)*p++=*sub++;
        p+=decimal(p,total/sample_count);
        sub="<pre>";while(*sub)*p++=*sub++;
        for(unsigned i=0;i<sample_count;i++){
            p+=decimal(p,i);*p++='\t';p+=decimal(p,samples[i]);*p++='\n';
        }
        memcpy(p,"</pre>",7);lx_result(lx_new(a,html,0));
    }else print("Use research pin / compare (same size) / report FILE\n");
}
static char lx_calcs[12][128],lx_answers[12][CALC_CAP];
static unsigned lx_calc_n;
static void lx_calc_store(const char *a,const char *ans){
    unsigned i=lx_calc_n++%12;
    if(lx_len(a)<128)memcpy(lx_calcs[i],a,lx_len(a)+1);
    memcpy(lx_answers[i],ans,lx_len(ans)+1);
}
static int lite_extra(const char *s){
    const char *a;
    if((a=take(s,"edit"))){
        if(lx_open(a))print("Editor open. Use doc add TEXT and doc save or doc type\n");
        else print("Check filename, text type or free tabs\n");
    }else if(str_eq(s,"doc right")||str_eq(s,"doc left")){
        for(unsigned n=1;n<=16;n++){
            unsigned i=(lx_doc+(s[4]=='r'?n:16-n))%16;
            if(*lx_docs[i].path){lx_doc=i;panel=7;break;}
        }
    }else if((a=take(s,"doc")))lx_editor(a);
    else if((a=take(s,"copy")))lx_result(lx_move(a,0));
    else if((a=take(s,"move")))lx_result(lx_move(a,1));
    else if((a=take(s,"trash"))&&*a)lx_result(lx_move(a,2));
    else if((a=take(s,"recover")))lx_result(lx_move(a,3));
    else if((a=take(s,"zip")))print(pack_lite(a)?"ZIP created\n":"Check new name, record space and 4 MiB input limit\n");
    else if((a=take(s,"unzip")))print(unpack_lite(a)?"ZIP extracted\n":"Check archive, empty destination and free space\n");
    else if((a=take(s,"search"))||str_eq(s,"trash")){
        if(!a)a="trash/";
        if(lx_len(a)>=MC_NAME){print("Search term too long\n");return 1;}
        panel=FILES;lx_page=0;memcpy(lx_filter,a,lx_len(a)+1);
        unsigned count=lx_files();
        for(unsigned j=0;j<count;j++)ram_size(ramfiles[lx_order[j]].name);
        print_num(count);print(" matches\n");
    }else if((a=take(s,"sort"))){
        if(str_eq(a,"name"))lx_sort=1;
        else if(str_eq(a,"size"))lx_sort=2;
        else if(str_eq(a,"reset"))lx_sort=0;
        else {print("sort name / size / reset\n");return 1;}
        lx_page=0;panel=FILES;
    }else if(panel==FILES&&(str_eq(s,"next")||str_eq(s,"prev"))){
        if(s[0]=='n')lx_page++;else if(lx_page)lx_page--;
        lx_files();
    }else if((a=take(s,"event")))lx_agenda(a,1);
    else if((a=take(s,"agenda")))lx_agenda(a,0);
    else if((a=take(s,"research")))lx_research(a);
    else if((a=take(s,"bookmark"))){
        char name[MC_NAME];if(!lx_arg(&a,name)||(!lx_prefix(a,"https://")&&!lx_prefix(a,"http://"))){
            print("bookmark FILE https://address  /  web bookmarks\n");return 1;
        }
        lx_result(lx_new(name,a,0));
    }else if(str_eq(s,"calc history")){
        for(unsigned j=lx_calc_n<12?lx_calc_n:12;j;j--){
            unsigned i=(lx_calc_n-j)%12;print(lx_calcs[i]);print(" = ");print(lx_answers[i]);putc('\n');
        }
    }else if((a=take(s,"assistant"))){
        const char *b;
        if((b=take(a,"calculate"))){
            char ans[CALC_CAP]={0};hcalc(b,ans,sizeof ans);print(ans);putc('\n');lx_calc_store(b,ans);
        }else if((b=take(a,"agenda")))lx_agenda(b,0);
        else if((b=take(a,"find"))){
            unsigned n=0;
            for(unsigned i=0;i<MC_FILES;i++){
                struct mc_ramfile *f=&ramfiles[i];
                if(f->used&&(lx_contains(f->name,b)||(!f->binary&&lx_contains(f->data,b)))){ram_size(f->name);n++;}
            }
            print_num(n);print(" matches\n");
        }else if((b=take(a,"open")))native_suite(b);
        else print("assistant calculate EXPR / find TEXT / agenda / open APP\n");
    }else if(str_eq(s,"more")){
        print("edit NAME / doc help / doc tabs / doc tab N\n"
              "copy SOURCE TARGET / move SOURCE TARGET\n"
              "search TEXT / sort name|size / trash NAME / recover NAME\n"
              "zip ARCHIVE A B / unzip ARCHIVE FOLDER\n"
              "event DAY TEXT / agenda / edit agenda/YYYYMMDD\n"
              "plot sin(x) / slope 0 / plotcsv FILE / q help\n"
              "exchange studio / research pin / compare / report FILE\n"
              "assistant find TEXT / calc history / bookmark FILE URL\n"
              "win desk 1..3 / win left / win right / win tile\n");
    }else return 0;
    return 1;
}
