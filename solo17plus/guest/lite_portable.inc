/* Browser Lite 10 workspace backups. Preserve the source spelling of paths
   in a scoped sidecar. Aliases never influence the destination root. */
static int sh_protected(const char *);
static int sh_folder(const char *);
typedef struct {char key[MC_NAME],display[MC_NAME];unsigned dir,seen,emitted;} LWPath;
static LWPath lw_names[MC_FILES];
static unsigned lw_count,lw_emitted;
static int lw_utf8(const uint8_t *p,unsigned n){
    for(unsigned i=0;i<n;){
        unsigned a=p[i++];if(!a)return 0;
        if(a<128)continue;
        if(a<194||a>244)return 0;
        unsigned k=a<224?1:a<240?2:3;
        if(i+k>n||(a==224&&p[i]<160)||(a==237&&p[i]>=160)||
           (a==240&&p[i]<144)||(a==244&&p[i]>=144))return 0;
        while(k--)if((p[i++]&192)!=128)return 0;
    }
    return 1;
}
static int lw_alias(const char *path,char key[MC_NAME]){
    unsigned j=0;
    if(!lw_utf8((const uint8_t*)path,lx_len(path)))return 0;
    for(unsigned i=0;path[i];i++){
        unsigned c=(uint8_t)path[i];
        if(c<32||c==127||c=='<'||c=='>'||c=='"'||c=='|'||c=='?'||c=='*'||c==':'||c=='\\')return 0;
        if(c==' '&&(!i||path[i-1]=='/'||!path[i+1]||path[i+1]=='/'))return 0;
        if(c>='A'&&c<='Z')c+=32;
        if(c==' ')c='_';
        if(j>=MC_NAME-1)return 0;
        if((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='/'||c=='.'||c=='_'||c=='-')key[j++]=c;
        else{
            const char *hex="0123456789abcdef";
            if(j+3>=MC_NAME)return 0;
            key[j++]='_';key[j++]=hex[c>>4];key[j++]=hex[c&15];
        }
    }
    key[j]=0;
    if(!zname(key)||sh_protected(key))return 0;
    for(const char *p=key;*p;p++)if(p==key||p[-1]=='/'){
        if(lx_prefix(p,".lite-")||lx_prefix(p,".hx12.key"))return 0;
    }
    return 1;
}
static LWPath *lw_lookup(const char *k){
    for(unsigned i=0;i<lw_count;i++)if(str_eq(lw_names[i].key,k))return lw_names+i;
    return 0;
}
/* Insert implicit parents as well, disallow ambiguous case folding, duplicate
   records and file/directory overlaps, independent of input order. */
static LWPath *lw_index(const char *display,int dir,int explicit_entry){
    char key[MC_NAME],path[MC_NAME];
    if(!lw_alias(display,key))return 0;
    unsigned j=0;
    for(unsigned i=0;;i++){
        if(display[i]&&display[i]!='/')continue;
        while(key[j]&&key[j]!='/')j++;
        char sep=key[j];key[j]=0;
        memcpy(path,display,i);path[i]=0;
        LWPath *r=lw_lookup(key);
        int folder=sep?1:dir;
        if(!r){
            if(lw_count>=MC_FILES-1)return 0;
            r=lw_names+lw_count++;memset(r,0,sizeof *r);
            memcpy(r->key,key,j+1);memcpy(r->display,path,i+1);r->dir=folder;
        }else if(!str_eq(path,r->display)||r->dir!=(unsigned)folder)return 0;
        if(!sep){
            if(explicit_entry&&r->seen)return 0;
            r->seen|=explicit_entry;return r;
        }
        key[j++]=sep;
    }
}
static int lw_join(char *out,const char *root,const char *key,const char *extra){
    unsigned n=lx_len(root),m=lx_len(key),l=lx_len(extra);
    if(n+!!n+m+l>=MC_NAME)return 0;
    memcpy(out,root,n);if(n)out[n++]='/';
    memcpy(out+n,key,m);memcpy(out+n+m,extra,l+1);return 1;
}
static int lw_import(const char *file,const char *root){
    if(!*root||sh_protected(root)||!lx_available_tree(root))return 0;
    int bytes=mc_blob_read(file,az_plain,MC_DATA*1000);
    if(bytes<=0)return 0;
    az_plain[bytes]=0;
    const char *start=jwhite((char *)az_plain),*end=jskip(start,0),*cursor=0;
    if(!end||*start!='{'||jwhite(end)!=(char *)az_plain+bytes)return 0;
    Span top={start,end},key={0},item;
    int legacy=!jmatch(jfind(top,"format"),"hex-workspace-9");
    Span records=legacy?top:jfind(top,"records");
    if(!records.p||(!legacy&&*records.p!='['))return 0;
    az_count=lw_count=0;
    char dest[MC_NAME],path[MC_NAME];
    static char ends[MC_FILES][MC_NAME];unsigned end_count=0;
    char *text=(char*)az_plain+MC_DATA*1000+1;
    while(jnext(records,&cursor,&key,&item)){
        if(!legacy&&*item.p!='{')return 0;
        Span dir=legacy?(Span){0}:jfind(item,"dir");
        if(dir.p&&*dir.p!='t'&&*dir.p!='f')return 0;
        int folder=ltrue(dir);
        if(!lstring(legacy?key:jfind(item,"path"),path,sizeof path))return 0;
        LWPath *p=lw_index(path,folder,1);
        if(!p||!lw_join(dest,root,p->key,folder?"/.lite-dir":""))return 0;
        Span content=legacy?item:jfind(item,"content");
        unsigned n=0;
        if(folder){if(content.p)return 0;}
        else{
            if(!lstring(content,text,MC_DATA*1000+1))return 0;
            n=lx_len(text);if(!lw_utf8((uint8_t*)text,n))return 0;
        }
        if(!az_stage_add(dest,(uint8_t*)text,n,0))return 0;
        if(n&&n%MC_DATA==0&&mc_blob_name(ends[end_count],dest,n/MC_DATA))end_count++;
    }
    if(!lw_count)return 0;
    /* Reject logical aliases of continuation blocks even for exact multiples. */
    for(unsigned i=0;i<end_count;i++)for(unsigned j=0;j<az_count;j++)
        if(str_eq(az_stage[j].name,ends[i]))return 0;
    /* A generated part must not also be an implicit directory. */
    for(unsigned i=0;i<az_count;i++){
        const char *rel=az_stage[i].name+lx_len(root)+1;
        LWPath *entry=lw_lookup(rel);
        if(entry&&entry->dir)return 0;
    }
    unsigned len=0;
    for(unsigned i=0;i<lw_count;i++){
        LWPath *e=lw_names+i;
        if(str_eq(e->key,e->display))continue;
        zip_buf[len++]=e->dir?'D':'F';
        unsigned n=lx_len(e->display);
        memcpy(zip_buf+len,e->display,n);len+=n;zip_buf[len++]='\n';
    }
    if(len&&(!lw_join(dest,root,".lite-paths","")||!az_stage_add(dest,zip_buf,len,0)))return 0;
    return az_commit();
}
static int lw_map(const char *root){
    lw_count=lw_emitted=0;
    char name[MC_NAME];
    if(!lw_join(name,root,".lite-paths","")||ram_index(name)<0)return 1;
    int n=mc_blob_read(name,zip_buf,MC_FILES*(MC_NAME+1));
    if(n<=0||!lw_utf8(zip_buf,n))return 0;
    for(int i=0;i<n;){
        int dir=zip_buf[i]=='D';if(!dir&&zip_buf[i]!='F')return 0;
        int start=++i;while(i<n&&zip_buf[i]!='\n')i++;
        if(i==n||i-start>=MC_NAME)return 0;
        zip_buf[i++]=0;
        if(!lw_index((char *)zip_buf+start,dir,1))return 0;
    }
    return 1;
}
static void lw_image(const char *mime,const uint8_t *p,unsigned n){
    const char *table="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    lp_str("\"data:image/");lp_str(mime);lp_str(";base64,");
    for(unsigned i=0;i<n;i+=3){
        unsigned v=(p[i]<<16)|(i+1<n?p[i+1]<<8:0)|(i+2<n?p[i+2]:0);
        lp_put(table[v>>18]);lp_put(table[(v>>12)&63]);
        lp_put(i+1<n?table[(v>>6)&63]:'=');lp_put(i+2<n?table[v&63]:'=');
    }
    lp_put('"');
}
static int lw_content(const char *name){
    int n=mc_blob_read(name,zip_buf,sizeof zip_buf);
    if(n<0)return 0;
    const char *mime=0;
    if(n>=12){
        unsigned h=zread32(zip_buf);
        if(h==0x474e5089&&zread32(zip_buf+4)==0x0a1a0a0d)mime="png";
        else if((h&0xffffff)==0xffd8ff)mime="jpeg";
        else if(h==0x38464947)mime="gif";
        else if(h==0x46464952&&zread32(zip_buf+8)==0x50424557)mime="webp";
    }
    if(mime)lw_image(mime,zip_buf,n);
    else if(lw_utf8(zip_buf,n))lp_quote_text((char *)zip_buf,n);
    else return 0;
    return !lp_bad;
}
static int lw_export_records(const char *root){
    if((*root&&!zname(root))||sh_protected(root)||!lw_map(root))return 0;
    /* Index entire streams once so a 1000-record export stays linear in
       chain length. A numbered filename without a base is an ordinary file. */
    static uint8_t continuation[MC_FILES];memset(continuation,0,sizeof continuation);
    for(unsigned i=0;i<MC_FILES;i++){
        const struct mc_ramfile *f=ramfiles+i;
        if(!f->used||f->length!=MC_DATA)continue;
        for(unsigned j=1;j<1000;j++){
            char part[MC_NAME];if(!mc_blob_name(part,f->name,j))break;
            int k=ram_index(part);if(k<0)break;
            continuation[k]=1;if(ramfiles[k].length<MC_DATA)break;
        }
    }
    lp_str("{\"format\":\"hex-workspace-9\",\"records\":[");
    for(unsigned i=0;i<MC_FILES;i++){
        const struct mc_ramfile *f=ramfiles+i;
        const char *name=f->name;
        if(!f->used||(*root&&!lx_under(name,root))||sh_protected(name)||continuation[i]||
           lx_end(name,"/.lite-paths")||lx_end(name,"/.hx12.key"))continue;
        const char *rel=name+(*root?lx_len(root)+1:0);
        if(str_eq(rel,".lite-dir"))continue;
        int marker=lx_end(rel,"/.lite-dir");
        char key[MC_NAME],spelling[MC_NAME]="";
        unsigned n=lx_len(rel)-(marker?10:0),last=0;
        for(unsigned j=0;j<=n;j++)if(j==n||rel[j]=='/'){
            int dir=j<n||marker;
            memcpy(key,rel,j);key[j]=0;
            LWPath *e=lw_lookup(key);
            if(!e){
                unsigned pos=lx_len(spelling);
                if(pos+!!pos+j-last>=MC_NAME)return 0;
                if(pos)spelling[pos++]='/';
                memcpy(spelling+pos,rel+last,j-last);spelling[pos+j-last]=0;
                e=lw_index(spelling,dir,0);
            }
            if(!e||e->dir!=(unsigned)dir)return 0;
            memcpy(spelling,e->display,lx_len(e->display)+1);last=j+1;
            if(e->emitted)continue;
            e->emitted=1;
            if(lw_emitted++)lp_put(',');
            lp_str("{\"path\":");lp_quote(spelling);
            if(dir)lp_str(",\"dir\":true");
            else {lp_str(",\"content\":");if(!lw_content(name))return 0;}
            lp_put('}');
        }
    }
    lp_str("]}");return lw_emitted&&!lp_bad;
}
static int lw_command(const char *args,int input){
    char file[MC_NAME],root[MC_NAME]="";
    if(!lx_arg(&args,file)||!zname(file)||sh_protected(file))return 0;
    if(*args&&(!lx_arg(&args,root)||*args))return 0;
    if(input)return lw_import(file,root);
    lp_reset();lp_dest=(char *)az_plain;lp_limit=MC_DATA*1000;
    int ok=lw_export_records(root);
    lp_dest=lout;lp_limit=sizeof lout-1;
    return ok&&mc_blob_write(file,az_plain,lp_pos)==(int)lp_pos;
}
