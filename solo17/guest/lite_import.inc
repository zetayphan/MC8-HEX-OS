/* Read the Lite 10 desktop store and layout JSON as data only. Preserve
   unknown browser settings on export. File installation is staged in RAM. */
#include "wm_layout.h"
static int lp_hex_digit(char c){return c>='0'&&c<='9'?c-'0':(c|32)-'a'+10;}
#define hd lp_hex_digit
#include "nexus_json.inc"
#undef hd
static char ljson[4194305],lout[4194305];
static unsigned lp_pos,lp_bad;
static Span lread(const char *name){
    int n=mc_blob_read(name,(uint8_t*)ljson,sizeof ljson-1);
    if(n<=0)return (Span){0};
    ljson[n]=0;const char *s=jwhite(ljson),*end=jskip(s,0);
    if(!end||jwhite(end)!=ljson+n)return (Span){0};
    return (Span){s,end};
}
static char *lp_dest=lout;
static unsigned lp_limit=sizeof lout-1;
static void lp_put(char c){if(lp_pos<lp_limit)lp_dest[lp_pos++]=c;else lp_bad=1;}
static void lp_str(const char *s){while(*s)lp_put(*s++);}
static void lp_emit(Span v){for(const char *p=v.p;p<v.end;p++)lp_put(*p);}
static void lp_uint(unsigned v){if(v>=10)lp_uint(v/10);lp_put('0'+v%10);}
static void lp_quote_text(const char *s,unsigned n){
    const char *hex="0123456789abcdef";
    lp_put('"');
    for(unsigned i=0;i<n;i++){
        unsigned c=(uint8_t)s[i];
        if(c<32){lp_str("\\u00");lp_put(hex[c>>4]);lp_put(hex[c&15]);}
        else {if(c=='"'||c=='\\')lp_put('\\');lp_put(c);}
    }
    lp_put('"');
}
static void lp_quote(const char *s){lp_quote_text(s,lx_len(s));}
static void lp_reset(void){lp_pos=lp_bad=0;}
static int lp_end(const char *name){
    lout[lp_pos]=0;
    return !lp_bad&&*name&&mc_blob_write(name,(uint8_t*)lout,lp_pos)==(int)lp_pos;
}
static int ltrue(Span x){return x.p&&*x.p=='t';}
static int lstring(Span s,char *out,unsigned cap){
    /* Literal UTF-8 plus escaped scalar values, including surrogate pairs. */
    if(!cap||!s.p||*s.p!='"')return 0;
    unsigned n=0;
    for(const char *p=s.p+1;p<s.end-1;p++){
        unsigned c=(uint8_t)*p;
        if(c=='\\'){
            c=*++p;
            if(c=='u'){
                c=0;for(int j=0;j<4;j++)c=c*16+lp_hex_digit(*++p);
                if(c>=0xd800&&c<=0xdbff){
                    if(s.end-p<8||p[1]!='\\'||p[2]!='u')return 0;
                    p+=2;unsigned lo=0;for(int j=0;j<4;j++)lo=lo*16+lp_hex_digit(*++p);
                    if(lo<0xdc00||lo>0xdfff)return 0;
                    c=0x10000+((c-0xd800)<<10)+(lo-0xdc00);
                }
                if(!c||(c>=0xd800&&c<=0xdfff))return 0;
                unsigned size=c<128?1:c<2048?2:c<65536?3:4;
                if(n+size>=cap)return 0;
                if(size>1){
                    out[n++]=(size==2?192:size==3?224:240)|(c>>(6*(size-1)));
                    for(unsigned j=size-2;j;j--)out[n++]=128|((c>>(6*j))&63);
                    c=128|(c&63);
                }
            }else if(c=='t')c=9;else if(c=='n')c=10;else if(c=='r')c=13;else if(c=='f')c=12;else if(c=='b')c=8;
        }
        if(n+1>=cap)return 0;
        out[n++]=(char)c;
    }
    out[n]=0;return 1;
}
static const char *const app_key[]={"studio","terminal","research","nexus","omniverse","files","editor","paint","pictures","notes","calendar","calculator","nexus","quantum","research","exchange","assistant","browser","monitor","tasks","settings","system","omniverse","settings","sound"};
static const char *const pane_key[]={"files","paint","calendar","quantum","files","notes","research","editor","nexus","files","monitor","tasks","calculator","system","settings","browser","pictures","omniverse","sound"};
static int lw_alias(const char *,char [MC_NAME]);
static int sh_protected(const char *);
static struct box layout_region(unsigned mode){
    int w=(fb->width-18)/2,h=(fb->height-131)/2;
    if(mode==1)return (struct box){6,85,fb->width-12,fb->height-121};
    if(mode<4)return (struct box){mode==3?w+12:6,85,w,fb->height-121};
    return (struct box){(mode&1)?w+12:6,87+(mode>=6?h+5:0),w,h};
}
static const char *const layout_modes[]={"","max","left","right","nw","ne","sw","se"};
static unsigned layout_detect(const struct stored_window *win){
    if(win->full)return 1;
    for(unsigned i=2;i<8;i++){
        struct box b=layout_region(i);
        if(b.x==win->b.x&&b.y==win->b.y&&b.w==win->b.w&&b.h==win->b.h)return i;
    }
    return 0;
}
static int layout_export(const char *dest){
    struct layout_record r;
    if(!wm_layout(&r,sizeof r,0))return 0;
    lp_reset();lp_str("{\"format\":\"hex-layout-10\",\"windows\":[");
    for(unsigned i=0;i<r.count;i++){
        struct stored_window *w=&r.row[i];unsigned k=w->kind;
        const char *id=k==16?pane_key[(w->view&255)<19?w->view&255:0]:
          k>=11&&k<=15?app_key[k-11]:k==1?"files":k==9?"assistant":k==8?"terminal":k==7?"system":"monitor";
        struct layout_args *a=r.args+i;
        int same=a->imported&&a->kind==k&&(k!=16||a->view==w->view||((w->view&255)!=7&&(a->view&255)==(w->view&255)));
        unsigned desk=a->imported?a->origin:r.desk;
        if(desk!=r.desk&&w->desk[desk].known){
            struct layout *saved=w->desk+desk;
            w->visible=saved->visible;w->b=saved->b;w->full=saved->full;
        }
        if(same)id=a->app;
        if(i)lp_put(',');
        lp_str("{\"app\":");lp_quote(id);lp_str(",\"rect\":[");
        lp_uint(w->b.x);lp_put(',');lp_uint(w->b.y);lp_put(',');lp_uint(w->b.w);lp_put(',');lp_uint(w->b.h);
        lp_str("],\"desk\":");lp_uint(desk);lp_str(",\"min\":");lp_str(w->visible?"false":"true");
        lp_str(",\"mode\":");lp_quote(layout_modes[layout_detect(w)]);
        if(same&&a->draft[0]){lp_str(",\"draftId\":");lp_quote(a->draft);}
        lp_str(",\"args\":{\"fresh\":");lp_str(same&&a->fresh?"true":"false");
        if(same&&a->date[0]){lp_str(",\"date\":");lp_quote(a->date);}
        if(k==16&&(w->view&255)==7){
            const char *path=lx_docs[(w->view>>8)&15].path;char native[MC_NAME];
            if(same&&a->path[0]&&lw_alias(a->path,native)&&str_eq(native,path))path=a->path;
            lp_str(",\"path\":");lp_quote(path);
        }else if(same&&a->path[0]){lp_str(",\"path\":");lp_quote(a->path);}
        lp_str("}}");
    }
    lp_str("]}");return lp_end(dest);
}
static int layout_import(Span src){
    Span format=jfind(src,"format"),list=jfind(src,"windows"),obj;
    if(!jmatch(format,"hex-layout-9")&&!jmatch(format,"hex-layout-10"))return 0;
    if(!list.p||*list.p!='['||lp_dirty())return 0;
    struct layout_record r={0};const char *cursor=0;char edit[WINDOWS][MC_NAME]={{0}};
    while(jnext(list,&cursor,0,&obj)){
        if(r.count==WINDOWS)return 0;
        struct stored_window *w=&r.row[r.count++];
        Span key=jfind(obj,"app"),mode=jfind(obj,"mode"),geo=jfind(obj,"rect"),field;
        unsigned desk;
        if(!jget(obj,"desk",2,&desk)||!geo.p||*geo.p!='[')return 0;
        if(!jmatch(mode,"")&&!jmatch(mode,"max")&&!jmatch(mode,"left")&&!jmatch(mode,"right")&&
           !jmatch(mode,"nw")&&!jmatch(mode,"ne")&&!jmatch(mode,"sw")&&!jmatch(mode,"se"))return 0;
        int g[4];const char *p=0;
        for(int j=0;j<4;j++){
            uint64_t v;if(!jnext(geo,&p,0,&field)||!jnum(field,16384,&v))return 0;g[j]=v;
        }
        if(jnext(geo,&p,0,&field))return 0;
        w->b=(struct box){g[0],g[1],g[2],g[3]};w->restore=w->b;
        for(unsigned m=1;m<8;m++)if(jmatch(mode,layout_modes[m])){w->full=m==1;w->b=layout_region(m);}
        Span args=jfind(obj,"args");
        if(args.p&&*args.p!='{'&&*args.p!='n')return 0;
        struct layout_args *a=r.args+r.count-1;
        a->origin=desk;a->imported=1;
        Span draft=jfind(obj,"draftId"),path=jfind(args,"path"),date=jfind(args,"date"),fresh=jfind(args,"fresh");
        if(!lstring(key,a->app,sizeof a->app)||(draft.p&&!lstring(draft,a->draft,sizeof a->draft))||
           (path.p&&*path.p!='n'&&!lstring(path,a->path,sizeof a->path))||
           (date.p&&*date.p!='n'&&!lstring(date,a->date,sizeof a->date))||
           (fresh.p&&*fresh.p!='t'&&*fresh.p!='f'))return 0;
        a->fresh=ltrue(fresh);
        if(jmatch(key,"editor")&&*a->path&&!lw_alias(a->path,edit[r.count-1]))return 0;
        if(jmatch(key,"studio"))w->kind=11;
        else if(jmatch(key,"terminal"))w->kind=12;
        else if(jmatch(key,"assistant"))w->kind=9;
        else if(jmatch(key,"exchange")){w->kind=16;w->view=6;}
        else{
            unsigned k=1;while(k<19&&!jmatch(key,pane_key[k]))k++;
            if(k==19)return 0;
            w->kind=16;w->view=k;
        }
        a->kind=w->kind;a->view=w->view;
        if(!ltrue(jfind(obj,"min"))||r.count==1)r.desk=desk;
        w->desk[desk]=(struct layout){w->b,w->restore,1,!ltrue(jfind(obj,"min")),w->full,1};
    }
    for(unsigned i=0;i<r.count;i++)r.row[i].visible=r.row[i].desk[r.desk].visible;
    if(!wm_layout(&r,sizeof r,1))return 0;
    /* Reserve tabs only after every window and editor argument is valid. */
    unsigned old_tab=lx_doc,old_panel=panel;
    memcpy(az_plain,lx_docs,sizeof lx_docs);
    for(unsigned i=0;i<r.count;i++)if(*edit[i]){
        int file=ram_index(edit[i]);
        if((file>=0&&(ramfiles[file].binary||ramfiles[file].length>=MC_DATA))||!lx_open(edit[i])){
            memcpy(lx_docs,az_plain,sizeof lx_docs);lx_doc=old_tab;panel=old_panel;return 0;
        }
        r.args[i].view=r.row[i].view=7|(lx_doc<<8);
    }
    lx_doc=old_tab;panel=old_panel;
    return wm_layout(&r,sizeof r,2);
}
static void numbered_path(char *path,const char *prefix,int id,const char *suffix){
    unsigned n=lx_len(prefix);memcpy(path,prefix,n);
    for(int i=3;i>=0;i--){path[n+i]='0'+id%10;id/=10;}
    memcpy(path+n+4,suffix,lx_len(suffix)+1);
}
static int lstage_line(const char *path,const char *s){
    unsigned n=lx_len(s);
    for(unsigned i=0;i<az_count;i++)if(str_eq(az_stage[i].name,path)){
        struct mc_ramfile *r=az_stage+i;
        if(r->length+n>=MC_DATA||r->binary)return 0;
        memcpy(r->data+r->length,s,n+1);r->length+=n;return 1;
    }
    return n<MC_DATA&&az_stage_add(path,(uint8_t*)s,n,0);
}
static int personal_read(Span src){
    if(!src.p||*src.p!='{')return 0;
    static char line[MC_DATA],title[1024],body[MC_DATA];
    char path[64];Span obj;unsigned idx=0;
    az_count=0;
    for(int k=0;k<3;k++){
        Span list=jfind(src,k==0?"notes":k==1?"events":"bookmarks");
        if(!list.p)continue;
        if(*list.p!='[')return 0;
        const char *cur=0;idx=0;
        while(jnext(list,&cur,0,&obj)){
            if(++idx>4096)return 0;
            if(!k){
                if(!lstring(jfind(obj,"title"),title,sizeof title)||!lstring(jfind(obj,"content"),body,sizeof body))return 0;
                if(lx_len(title)+lx_len(body)+4>=MC_DATA||lx_contains(title,"\n"))return 0;
                numbered_path(path,ltrue(jfind(obj,"pinned"))?"memos/p":"memos/n",idx,".txt");
                if(!lstage_line(path,title)||!lstage_line(path,"\n")||!lstage_line(path,body))return 0;
                if(!lstage_line("notes.txt",*title?title:body)||!lstage_line("notes.txt","\n"))return 0;
            }else if(k==1){
                char date[11],time[6];if(!lstring(jfind(obj,"date"),date,sizeof date)||lx_len(date)!=10||
                    date[4]!='-'||date[7]!='-'||!lstring(jfind(obj,"time"),time,sizeof time)||
                    !lstring(jfind(obj,"text"),line,sizeof line)||!*line||lx_contains(line,"\n"))return 0;
                unsigned n=0;for(int i=0;i<10;i++)if(i!=4&&i!=7){
                    if(!jdigit(date[i]))return 0;
                    n=n*10+date[i]-'0';
                }
                unsigned m=n/100%100,d=n%100;
                if(n<10000101||m<1||m>12||!d||d>days(n/10000,m))return 0;
                memcpy(path,"agenda/",7);
                for(int i=14;i>=7;i--){path[i]='0'+n%10;n/=10;}path[15]=0;
                if(*time&&(lx_len(time)!=5||time[2]!=':'||!jdigit(time[0])||!jdigit(time[1])||
                   !jdigit(time[3])||!jdigit(time[4])||time[0]>'2'||(time[0]=='2'&&time[1]>'3')||
                   time[3]>'5'||!lstage_line(path,time)||!lstage_line(path," ")))return 0;
                if(!lstage_line(path,line)||!lstage_line(path,"\n"))return 0;
            }else{
                if(!lstring(jfind(obj,"name"),title,sizeof title)||!lstring(jfind(obj,"href"),body,sizeof body)||
                   (!lx_prefix(body,"https://")&&!lx_prefix(body,"http://")))return 0;
                numbered_path(path,"links/",idx,".url");if(!lstage_line(path,body))return 0;
                numbered_path(path,"links/",idx,".txt");if(!lstage_line(path,title))return 0;
            }
        }
    }
    Span fav=jfind(src,"favourites");
    if(fav.p&&*fav.p=='['){
        unsigned t=0;const char *cur=0;
        while(jnext(fav,&cur,0,&obj)&&t<25){
            for(int k=0;k<25;k++)if(jmatch(obj,app_key[k])){line[t++]='a'+k;break;}
        }
        line[t]=0;if(!lstage_line("desktop.fav",line))return 0;
    }
    for(unsigned i=0;i<az_count;i++)if(str_eq(az_stage[i].name,"notes.txt")){
        if(!lstage_line("desktop.noteindex",az_stage[i].data))return 0;
        break;
    }
    if(!az_count||!az_commit())return 0;
    print_num(az_count);print(" personal records installed\n");return 1;
}
static int personal_export(const char *name,int backup){
    Span original=lread(".state/desktop10.json"),k,v;
    static Span dates[MC_FILES];
    Span source_notes=jfind(original,"notes");
    const char *cur=0;unsigned nd=0;
    if(source_notes.p&&*source_notes.p=='[')
        while(nd<MC_FILES&&jnext(source_notes,&cur,0,&v))dates[nd++]=jfind(v,"time");
    cur=0;lp_reset();lp_put('{');
    while(jnext(original,&cur,&k,&v)){
        if(!k.p)return 0;
        if(jmatch(k,"coreVersionMC8")||jmatch(k,"notes")||jmatch(k,"bookmarks")||jmatch(k,"events")||jmatch(k,"favourites"))continue;
        lp_emit(k);lp_put(':');lp_emit(v);lp_put(',');
    }
    lp_str("\"coreVersionMC8\":8,\"notes\":[");unsigned n=0;
    for(unsigned i=0;i<MC_FILES;i++){
        struct mc_ramfile *r=ramfiles+i;
        if(!r->used||r->binary||!lx_prefix(r->name,"memos/"))continue;
        unsigned a=0;while(a<r->length&&r->data[a]!='\n')a++;
        if(n++)lp_put(',');
        lp_str("{\"title\":");lp_quote_text(r->data,a);lp_str(",\"content\":");lp_quote(r->data+a+(a<r->length));
        unsigned serial=0;
        if(lx_len(r->name)==15)for(int j=7;j<11&&jdigit(r->name[j]);j++)serial=10*serial+r->name[j]-'0';
        lp_str(",\"time\":");uint64_t ms;
        if(serial&&serial<=nd&&jnum(dates[serial-1],UINT64_C(8640000000000000),&ms))lp_emit(dates[serial-1]);
        else lp_put('0');
        lp_str(",\"pinned\":");lp_str(r->name[6]=='p'?"true}":"false}");
    }
    int noteid=ram_index("notes.txt");
    if(noteid>=0&&!ramfiles[noteid].binary){
        const char *extra=ramfiles[noteid].data;
        int base=ram_index("desktop.noteindex");
        if(n&&base>=0&&!ramfiles[base].binary&&lx_prefix(extra,ramfiles[base].data))
            extra+=ramfiles[base].length;
        if(*extra){
            if(n)lp_put(',');
            lp_str("{\"title\":\"Notes\",\"content\":");lp_quote(extra);
            lp_str(",\"time\":0,\"pinned\":false}");
        }
    }
    lp_str("],\"events\":[");n=0;
    for(unsigned i=0;i<MC_FILES;i++){
        struct mc_ramfile *r=ramfiles+i;
        if(!r->used||r->binary||!lx_prefix(r->name,"agenda/")||lx_len(r->name)!=15)continue;
        const char *d=r->name+7;unsigned z=0;while(z<8&&jdigit(d[z]))z++;
        if(z!=8)continue;
        const char *p=r->data;
        while(*p){
            unsigned a=0;while(p[a]&&p[a]!='\n')a++;
            if(a){
                if(n++)lp_put(',');
                lp_str("{\"date\":\"");for(int j=0;j<8;j++){if(j==4||j==6)lp_put('-');lp_put(d[j]);}
                lp_str("\",\"time\":");
                unsigned t=a>6&&jdigit(p[0])&&jdigit(p[1])&&p[2]==':'&&jdigit(p[3])&&jdigit(p[4])&&p[5]==' '?6:0;
                lp_quote_text(p,t?5:0);lp_str(",\"text\":");lp_quote_text(p+t,a-t);lp_put('}');
            }
            p+=a+!!p[a];
        }
    }
    lp_str("],\"bookmarks\":[");n=0;
    for(unsigned i=0;i<MC_FILES;i++){
        struct mc_ramfile *r=ramfiles+i;unsigned len=lx_len(r->name);
        if(!r->used||r->binary||len<5||!str_eq(r->name+len-4,".url")||
           (!lx_prefix(r->data,"https://")&&!lx_prefix(r->data,"http://")))continue;
        if(n++)lp_put(',');
        char path[MC_NAME];memcpy(path,r->name,len+1);memcpy(path+len-3,"txt",4);
        int j=ram_index(path);lp_str("{\"name\":");
        if(j>=0&&!ramfiles[j].binary)lp_quote(ramfiles[j].data);else lp_quote_text(r->name,len-4);
        lp_str(",\"href\":");lp_quote(r->data);lp_put('}');
    }
    lp_str("],\"favourites\":[");n=0;
    for(const char *p=hub_set(1);*p;p++)if(*p>='a'&&*p<='y'){
        if(n++)lp_put(',');
        lp_quote(app_key[*p-'a']);
    }
    lp_str("]}");
    if(backup)return !lp_bad&&zname(name)&&!lx_prefix(name,LP_ROOT)&&ram_index(name)<0&&
        lp_pack(0,(const uint8_t*)lout,lp_pos)&&mc_blob_write(name,zip_buf,az_at)==(int)az_at;
    return lp_end(name);
}
#include "lite_portable.inc"
static int lite_import(const char *s){
    const char *arg;int ok;
    if((arg=take(s,"workspace import")))ok=lw_command(arg,1);
    else if((arg=take(s,"workspace export")))ok=lw_command(arg,0);
    else if(str_eq(s,"workspace")){
        print("workspace import FILE.json NEWFOLDER / workspace export NEW.json [FOLDER]\n");
        return 1;
    }else if((arg=take(s,"layout export")))ok=layout_export(arg);
    else if((arg=take(s,"layout import")))ok=layout_import(lread(arg));
    else if((arg=take(s,"personal import")))ok=personal_read(lread(*arg?arg:".state/desktop10.json"));
    else if((arg=take(s,"personal export")))ok=personal_export(arg,0);
    else if((arg=take(s,"personal backup")))ok=personal_export(arg,1);
    else if(str_eq(s,"personal")||str_eq(s,"layout")){
        print("personal import [desktop10.json] / personal export NAME\npersonal backup NEW.zip / layout import NAME / layout export NAME\n");
        return 1;
    }else return 0;
    print(ok?"Transfer complete\n":"Transfer cancelled. Check format, names and space\n");return 1;
}
