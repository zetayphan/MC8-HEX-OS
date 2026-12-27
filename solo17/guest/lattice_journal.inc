/* Studio history-v141. Directory members are packed into a ZIP because the
 * original 64-hex-digit object names plus ".frame" exceed MC_NAME. All
 * objects remain in memory until the entire manifest passes validation. */
enum { VJ_EVENTS=48,VJ_MARKS=24,VJ_OBJECTS=VJ_EVENTS+1+VJ_MARKS };
typedef struct {
    char file[65],digest[65],name[41];
    unsigned offset,size,packed,crc;
} JournalFrame;
static struct {
    JournalFrame object[VJ_OBJECTS+1];
    unsigned count,marks,cursor,central,files;
    char manifest[56*1024];
    unsigned written;
} journal;
static unsigned vj_len(const char *p){unsigned n=0;while(p[n])n++;return n;}
static int vj_eq(const char *p,const char *q,unsigned n){
    for(unsigned i=0;i<n;i++)if(p[i]!=q[i])return 0;
    return 1;
}
static int vj_hash_id(const char *id){
    if(vj_len(id)!=64)return 0;
    for(unsigned i=0;i<64;i++)if(!jdigit(id[i])&&(id[i]<'a'||id[i]>'f'))return 0;
    return 1;
}
static int vj_append(const char *s,unsigned n){
    if(n>sizeof history_workspace.canonical-journal.written)return 0;
    memcpy(history_workspace.canonical+journal.written,s,n);journal.written+=n;return 1;
}
static int vj_put(const char *s){return vj_append(s,vj_len(s));}
static int vj_compare(Span l,Span r){
    const char *x=l.p+1,*y=r.p+1;
    while(x<l.end-1&&y<r.end-1){
        if(*x!=*y)return (uint8_t)*x-(uint8_t)*y;
        x++;y++;
    }
    return (l.end-x)-(r.end-y);
}
/* v12_digest signs a deep key-sorted view of extras with running set to
 * false, followed by the exact compressed native string. The Python server
 * uses compact separators, ASCII identifiers and sorted dictionary keys. */
static int vj_sorted(Span obj,unsigned depth){
    static struct field {Span key,val;} members[10][40];
    const char *p=0;Span key,val;
    if(!obj.p||depth>=10)return 0;
    if(*obj.p=='['){
        if(!vj_put("["))return 0;
        unsigned n=0;
        while(jnext(obj,&p,0,&val)){
            if(n++&&!vj_put(","))return 0;
            if(!vj_sorted(val,depth+1))return 0;
        }
        return vj_put("]");
    }
    if(*obj.p!='{')return vj_append(obj.p,obj.end-obj.p);
    struct field *list=members[depth];
    unsigned n=0;
    while(jnext(obj,&p,&key,&val)){
        if(n>=40)return 0;
        unsigned j=n++;
        while(j&&vj_compare(list[j-1].key,key)>0){list[j]=list[j-1];j--;}
        if(j&&!vj_compare(list[j-1].key,key))return 0;
        list[j]=(struct field){key,val};
    }
    if(!depth){
        static const char *const keys[]={"running","interval","history","file_info","steps_total","errors_total",
            "bond_enabled","bond_strength","bond_threshold","bond_changes","pair_bonds","persistent_bonds",
            "network_enabled","network_changes","auto_enabled","auto_similarity","auto_scan_budget","auto_added",
            "auto_removed","auto_cursor","separation_changes","unified_changes","unified_bond_rate",
            "unified_flow_rate","separation_rate","separation_amplitude"};
        for(unsigned j=0;j<sizeof keys/sizeof keys[0];j++){
            unsigned i=0;while(i<n&&!jmatch(list[i].key,keys[j]))i++;
            if(i==n)return 0;
        }
    }
    if(!vj_put("{"))return 0;
    int running=0;
    for(unsigned i=0;i<n;i++){
        key=list[i].key;val=list[i].val;
        if(i&&!vj_put(","))return 0;
        if(!vj_append(key.p,key.end-key.p)||!vj_put(":"))return 0;
        if(!depth&&jmatch(key,"running")){
            if(!vj_put("false"))return 0;
            running=1;
        }else if(!vj_sorted(val,depth+1))return 0;
    }
    return (depth||running)&&vj_put("}");
}
static int vj_digest(Span frame,char out[65]){
    Span native=jfind(frame,"native"),extras=jfind(frame,"extras");
    if(!native.p||*native.p!='"'||!extras.p||*extras.p!='{')return 0;
    journal.written=0;
    if(!vj_put("{\"extras\":")||!vj_sorted(extras,0)||!vj_put(",\"native\":")||
       !vj_append(native.p,native.end-native.p)||!vj_put("}"))return 0;
    lab_digest(out,history_workspace.canonical,journal.written);return 1;
}
static void vj_u16(unsigned v){emit_char((char)v);emit_char((char)(v>>8));}
static void vj_u32(unsigned v){vj_u16(v);vj_u16(v>>16);}
static unsigned vj_read16(unsigned i){
    const uint8_t *b=(const uint8_t*)doc.buf+i;
    return b[0]|((unsigned)b[1]<<8);
}
static unsigned vj_read32(unsigned i){return vj_read16(i)|(vj_read16(i+2)<<16);}
static void vj_file(const JournalFrame *q,int central){
    unsigned n=*q->file?83:26;
    if(central){vj_u32(0x02014b50);vj_u16(20);}else vj_u32(0x04034b50);
    vj_u16(20);vj_u16(0);vj_u16(q->packed<q->size?8:0);vj_u16(0);vj_u16(33);
    vj_u32(q->crc);vj_u32(q->packed);vj_u32(q->size);vj_u16(n);vj_u16(0);
    if(central){vj_u16(0);vj_u16(0);vj_u16(0);vj_u32(0);vj_u32(q->offset);}
    emit_string("history-v141/");
    if(*q->file){emit_string(q->file);emit_string(".frame");}
    else emit_string("manifest.json");
}
/* Deduplicate exact serialized frames by their SHA-256 object key. */
static int vj_store(unsigned i,const Frame *f,unsigned period,const Network *g){
    JournalFrame *o=&journal.object[i];
    if(doc.n>J_LIMIT-114)return 0;
    o->offset=doc.n;doc.n+=113;
    unsigned start=doc.n;
    emit_native_graph(f,period,g);
    if(doc.full)return 0;
    doc.buf[doc.n]=0;o->size=doc.n-start;
    lab_digest(o->file,doc.buf+start,o->size);
    for(unsigned j=0;j<i;j++){
        JournalFrame *check=&journal.object[j];
        if(!str_eq(o->file,check->file))continue;
        memcpy(o->digest,check->digest,65);o->offset=~0u;
        doc.n=start-113;
        return 1;
    }
    if(!vj_digest((Span){doc.buf+start,doc.buf+doc.n},o->digest))return 0;
    o->crc=mc_crc32((uint8_t*)doc.buf+start,o->size);
    /* ZIP method 8, with method 0 fallback. Integrity, deduplication and
       filenames continue to describe the uncompressed JSON bytes. */
    unsigned cap=o->size-1;
    if(cap>sizeof history_workspace.canonical)cap=sizeof history_workspace.canonical;
    int packed=mc_deflate((uint8_t*)doc.buf+start,o->size,
                         (uint8_t*)history_workspace.canonical,cap,MC_RAW);
    o->packed=o->size;
    if(packed>0){
        o->packed=packed;
        memcpy(doc.buf+start,history_workspace.canonical,o->packed);
    }
    doc.n=o->offset;vj_file(o,0);
    if(doc.n!=start)return 0;
    doc.n+=o->packed;return 1;
}
static void vj_event(const JournalFrame *x,const JournalFrame *y){
    emit_string("{\"kind\":\"mc8_snapshot\",\"parameters\":{},\"before\":\"");
    emit_string(x->file);emit_string("\",\"after\":\"");emit_string(y->file);
    emit_string("\",\"before_hash\":\"");emit_string(x->digest);
    emit_string("\",\"after_hash\":\"");emit_string(y->digest);emit_string("\"}");
}
static int vj_export(unsigned a,const char *name){
    Project *p=&apps[a];
    unsigned undo=count_kind(a,L_UNDO),redo=count_kind(a,L_REDO),marks=count_kind(a,L_CHECK);
    if(undo+redo>VJ_EVENTS||marks>VJ_MARKS)return 0;
    unsigned events=undo+redo,total=events+1+marks;
    memset(journal.object,0,sizeof journal.object);
    doc_reset();
    for(unsigned i=0;i<=events;i++){
        if(i==undo){
            if(!vj_store(i,&p->view,p->period,live_network(a,p->view.s.dimension)))return 0;
        }else{
            int id=i<undo?search_record(a,L_UNDO,0,0,i):search_record(a,L_REDO,1,0,i-undo-1);
            if(!read_record(id,&trial)||!vj_store(i,&trial,archive[id].period,record_network(id,&trial)))return 0;
        }
    }
    for(unsigned i=0;i<marks;i++){
        int id=search_record(a,L_CHECK,0,0,i);
        if(!read_record(id,&trial)||!vj_store(events+1+i,&trial,archive[id].period,record_network(id,&trial)))return 0;
        const char *s=archive[id].name;
        for(unsigned k=0;s[k];k++)if(!jdigit(s[k])&&(s[k]<'a'||s[k]>'z')&&s[k]!='-'&&s[k]!='_')return 0;
        memcpy(journal.object[events+1+i].name,s,vj_len(s)+1);
    }
    JournalFrame *m=&journal.object[total];
    m->offset=doc.n;
    if(doc.n>J_LIMIT-56)return 0;
    unsigned first=doc.n+=56;
    emit_string("{\"format\":\"hex-studio-v141-history-1\",\"cursor\":");emit_number(events?undo:1);
    emit_string(",\"events\":[");
    /* Empty history still needs a cursor target for server recovery. */
    if(!events)vj_event(&journal.object[0],&journal.object[0]);
    for(unsigned i=0;i<events;i++){
        if(i)emit_char(',');
        vj_event(&journal.object[i],&journal.object[i+1]);
    }
    emit_string("],\"branches\":{");
    for(unsigned i=0;i<marks;i++){
        JournalFrame *o=&journal.object[events+1+i];
        if(i)emit_char(',');
        emit_char('"');emit_text(o->name);emit_string("\":\"");emit_string(o->file);emit_char('"');
    }
    emit_string("}}");
    if(doc.full)return 0;
    char integrity[65];lab_digest(integrity,doc.buf+first,doc.n-first);
    doc.n--;emit_string(",\"integrity\":\"");emit_string(integrity);emit_string("\"}");
    if(doc.full)return 0;
    m->packed=m->size=doc.n-first;m->crc=mc_crc32((uint8_t*)doc.buf+first,m->size);
    doc.n=m->offset;vj_file(m,0);if(doc.n!=first)return 0;
    doc.n+=m->size;
    unsigned central=doc.n,count=0;
    for(unsigned i=0;i<=total;i++)if(journal.object[i].offset!=~0u){vj_file(&journal.object[i],1);count++;}
    unsigned length=doc.n-central;
    vj_u32(0x06054b50);vj_u16(0);vj_u16(0);vj_u16(count);vj_u16(count);
    vj_u32(length);vj_u32(central);vj_u16(0);
    if(doc.full||!doc_save(name))return 0;
    num("Journal transitions ",events);num("  Branches ",marks);nl();return 1;
}
static int vj_directory(const char *name){
    doc_reset();int n=mc_blob_read(name,(uint8_t*)doc.buf,J_LIMIT);
    if(n<22)return 0;
    doc.n=n;unsigned pos=n-22;
    if(vj_read32(pos)!=0x06054b50||vj_read32(pos+4)||vj_read16(pos+20))return 0;
    journal.files=vj_read16(pos+10);
    journal.central=vj_read32(pos+16);
    return journal.files>0&&journal.files<=256&&journal.files==vj_read16(pos+8)&&
           journal.central<pos&&vj_read32(pos+12)==pos-journal.central;
}
/* Restrict member lookup to the two expected layouts. No file paths from
 * an imported ZIP are ever used for RAMFS reads or writes. */
static unsigned vj_member(const char *name,char *out,unsigned cap){
    unsigned p=journal.central,end=doc.n-22,n=vj_len(name),got=0;
    for(unsigned i=0;i<journal.files;i++){
        if(p>end||end-p<46||vj_read32(p)!=0x02014b50)return 0;
        unsigned len=vj_read16(p+28),extent=46+len+vj_read16(p+30)+vj_read16(p+32);
        if(extent>end-p)return 0;
        const char *path=doc.buf+p+46;
        if((len==n&&vj_eq(path,name,n))||(len==n+13&&vj_eq(path,"history-v141/",13)&&vj_eq(path+13,name,n))){
            unsigned method=vj_read16(p+10),z=vj_read32(p+20),raw=vj_read32(p+24),h=vj_read32(p+42);
            if(got||!raw||raw>=cap||h>=journal.central||journal.central-h<30||vj_read16(p+8)&1||
               vj_read32(h)!=0x04034b50||vj_read16(h+8)!=method||vj_read16(h+26)!=len)return 0;
            unsigned start=h+30+len+vj_read16(h+28);
            if(start>journal.central||z>journal.central-start||!vj_eq(doc.buf+h+30,path,len))return 0;
            if(!method&&z==raw)memcpy(out,doc.buf+start,raw);
            else if(method!=8||mc_inflate((uint8_t*)doc.buf+start,z,(uint8_t*)out,raw,MC_RAW)!=(int)raw)return 0;
            if(mc_crc32((uint8_t*)out,raw)!=vj_read32(p+16))return 0;
            out[raw]=0;got=raw;
        }
        p+=extent;
    }
    return p==end?got:0;
}
static int vj_controls(Span frame,unsigned dim){
    Span extras=jfind(frame,"extras"),history=jfind(extras,"history"),changes=jfind(extras,"separation_changes"),row;
    if(!history.p||*history.p!='['||!jfind(changes,"conservative").p||!jfind(changes,"transformative").p)return 0;
    unsigned n=0;const char *p=0;
    while(jnext(history,&p,0,&row))if(++n>500||*row.p!='{')return 0;
    return decode_bonds(extras,dim);
}
static int vj_decode(const JournalFrame *o,unsigned *interval){
    if(!vj_hash_id(o->file))return 0;
    char path[71],id[65],digest[65];memcpy(path,o->file,64);memcpy(path+64,".frame",7);
    /* The document tail is separate from the ZIP and its central directory.
     * Leave the staged archive and zlib buffer intact while canonicalizing. */
    if(doc.n>J_LIMIT-sizeof history_workspace.canonical)return 0;
    char *raw=doc.buf+J_LIMIT-sizeof history_workspace.canonical;
    unsigned n=vj_member(path,raw,sizeof history_workspace.canonical);
    if(!n||jskip(raw,0)!=raw+n)return 0;
    lab_digest(id,raw,n);
    if(!str_eq(id,o->file)||!vj_digest((Span){raw,raw+n},digest))return 0;
    if(o->digest[0]&&!str_eq(digest,o->digest))return 0;
    Span frame={raw,raw+n};
    return decode_native(frame,interval)&&vj_controls(frame,trial.s.dimension);
}
static int vj_ref(JournalFrame *o,Span event,int after){
    return jcopy(jfind(event,after?"after":"before"),o->file,65)&&
           jcopy(jfind(event,after?"after_hash":"before_hash"),o->digest,65)&&
           vj_hash_id(o->file)&&vj_hash_id(o->digest);
}
static int vj_manifest(void){
    char *raw=journal.manifest;
    unsigned n=vj_member("manifest.json",raw,sizeof journal.manifest);
    if(!n||jskip(raw,0)!=raw+n)return 0;
    Span obj={raw,raw+n},events=jfind(obj,"events"),branches=jfind(obj,"branches"),integrity=jfind(obj,"integrity");
    if(!jmatch(jfind(obj,"format"),"hex-studio-v141-history-1")||!events.p||*events.p!='['||
       !branches.p||*branches.p!='{'||!jget(obj,"cursor",VJ_EVENTS,&journal.cursor))return 0;
    const char *field=0;Span label,content;unsigned integrity_keys=0;
    while(jnext(obj,&field,&label,&content))integrity_keys+=jmatch(label,"integrity");
    if(integrity_keys>1)return 0;
    if(integrity.p){
        const char *suffix=",\"integrity\":";
        unsigned len=vj_len(suffix);
        if(integrity.end!=raw+n-1||integrity.p<raw+len||!vj_eq(integrity.p-len,suffix,len))return 0;
        char *p=(char*)integrity.p-len,hash[65];*p='}';lab_digest(hash,raw,p-raw+1);*p=',';
        if(!jmatch(integrity,hash))return 0;
    }
    memset(journal.object,0,sizeof journal.object);
    const char *p=0;Span e,key;
    unsigned count=0,marks=0,period;
    while(jnext(events,&p,0,&e)){
        if(count>=VJ_EVENTS)return 0;
        Span kind=jfind(e,"kind"),params=jfind(e,"parameters");
        if(!kind.p||*kind.p!='"'||!params.p||*params.p!='{')return 0;
        JournalFrame before={0};
        if(!vj_ref(&before,e,0)||!vj_ref(&journal.object[count+1],e,1))return 0;
        if(!count)journal.object[0]=before;
        else{
            if(!str_eq(before.digest,journal.object[count].digest))return 0;
            if(!str_eq(before.file,journal.object[count].file)&&!vj_decode(&before,&period))return 0;
        }
        count++;
    }
    if(!count||journal.cursor>count)return 0;
    p=0;
    while(jnext(branches,&p,&key,&e)){
        if(marks>=VJ_MARKS)return 0;
        JournalFrame *o=&journal.object[count+1+marks];
        if(!jcopy(key,o->name,sizeof o->name)||!jcopy(e,o->file,65)||!vj_hash_id(o->file))return 0;
        marks++;
    }
    journal.count=count;journal.marks=marks;return 1;
}
static int vj_import(unsigned a,const char *name,int verify_only){
    if(!vj_directory(name)||!vj_manifest())return 0;
    unsigned count=journal.count,cursor=journal.cursor,period=40;
    ImportSet *u=&unpacked;memset(u,0,sizeof *u);
    for(unsigned i=0;i<cursor;i++){
        if(!vj_decode(&journal.object[i],&period)||!stage_record(a,L_UNDO,0,period))return 0;
    }
    /* Redo is a stack. Its newest entry is the frame immediately after the
     * cursor, so store later entries first. */
    for(unsigned i=count;i>cursor;i--){
        if(!vj_decode(&journal.object[i],&period)||!stage_record(a,L_REDO,0,period))return 0;
    }
    for(unsigned i=0;i<journal.marks;i++){
        JournalFrame *o=&journal.object[count+1+i];
        if(!vj_decode(o,&period)||!stage_record(a,L_CHECK,o->name,period))return 0;
    }
    if(!vj_decode(&journal.object[cursor],&period))return 0;
    if(!verify_only){
        unsigned bytes=u->bytes,sum=u->n,protected=0;
        for(unsigned j=0;j<entries;j++)if(archive[j].owner!=a||archive[j].kind==L_FILM){
            bytes+=archive[j].size;sum++;
            if(archive[j].kind==L_CHECK)protected+=archive[j].size;
        }
        for(unsigned j=0;j<u->n;j++)if(u->spool[j].kind==L_CHECK)protected+=u->spool[j].size;
        if(bytes>sizeof bank||sum>L_LIMIT||protected+HISTORY_RESERVE>sizeof bank)return 0;
        for(unsigned j=entries;j;j--)if(archive[j-1].owner==a&&archive[j-1].kind!=L_FILM)forget(j-1);
        for(unsigned i=0;i<u->n;i++){
            struct spool r=u->spool[i];
            memcpy(bank+used_bank,jzip+r.start,r.size);
            r.start=used_bank;r.owner=a;r.serial=++next_id;archive[entries++]=r;used_bank+=r.size;
        }
        Project *p=&apps[a];
        interrupt_batch(a);ctl[a].play=ctl[a].recording=0;
        p->running=p->history=p->trace_size=p->size=p->head=0;
        p->view=trial;p->period=period;commit_network(a);
    }
    print(verify_only?"Verified journal":"Restored journal");
    num("\nEvents ",count);num("   Cursor ",cursor);num("   Named ",journal.marks);nl();
    if(!verify_only)status(&apps[a]);
    return 1;
}
static int journal_command(unsigned a,char **v,unsigned n){
    int build=str_eq(v[0],"journal"),verify=str_eq(v[0],"checkjournal");
    if(!build&&!verify&&!str_eq(v[0],"recover"))return 0;
    if(n!=2){print("journal NAME.zip\ncheckjournal NAME.zip\nrecover NAME.zip\n");return 1;}
    if(build){
        if(!vj_export(a,v[1]))print("Journal export failed\n");
    }else if(!vj_import(a,v[1],verify))print("Invalid journal or archive full\n");
    return 1;
}
