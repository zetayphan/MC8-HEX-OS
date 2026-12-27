/* Hex Lab X journal.js. Saved entries are newest-first. The draft can
 * refer to a saved entry but editing never writes through to that entry. */
enum { BOOK_LIMIT=64 };
typedef struct {
    uint64_t created,updated,tick;
    unsigned kind;
    char id[33],title[111],body[12001],link[39],checksum[7];
} LabNote;
typedef struct {
    LabNote saved[BOOK_LIMIT],edit;
    unsigned count,active;
    /* Imported inspection and parallel run context for linked notes.
     * These fields remain read-only, separate from MC-8's job queue. */
    char check[4608],context[384*1024];
    unsigned offsets[7],length;
} LabBook;
static LabBook book_stage;
#ifdef MC8_R11
static LabBook studio_book11,lab_book11;
#define BOOK_AT(i) (*((i)?&lab_book11:&studio_book11))
#else
static LabBook books[2];
#define BOOK_AT(i) books[i]
#endif
static const char *const kinds[]={"Observation","Question","Hypothesis","Equation","Conclusion"};
static const char *const context_keys[]={"inspect.verification","pipeline.batch","pipeline.history",
                                        "pipeline.plan","pipeline.sweep","pipeline.runs","prefs.journal"};
static unsigned book_len(const char *s){unsigned n=0;while(s[n])n++;return n;}
static int book_prefix(const char *s,const char *p){
    while(*p){if(*s++!=*p++)return 0;}
    return 1;
}
static char lowercase_book(char c){return c>='A'&&c<='Z'?c+32:c;}
static int book_has(const char *s,const char *query){
    if(!*query)return 1;
    for(;*s;s++){
        unsigned i=0;
        while(query[i]&&lowercase_book(s[i])==lowercase_book(query[i]))i++;
        if(!query[i])return 1;
    }
    return 0;
}
static unsigned book_kind(const char *s){
    for(unsigned j=0;j<5;j++)if(book_len(s)==book_len(kinds[j])&&book_has(kinds[j],s))return j;
    return 5;
}
static unsigned book_index(LabBook *b,const char *id){
    for(unsigned j=0;j<b->count;j++)if(str_eq(id,b->saved[j].id))return j;
    return b->count;
}
static void book_string(const char *s){
    emit_char('"');
    for(;*s;s++){
        unsigned char c=*s;
        if(c=='"'||c=='\\'){emit_char('\\');emit_char(c);}
        else if(c=='\n')emit_string("\\n");
        else if(c=='\r')emit_string("\\r");
        else if(c=='\t')emit_string("\\t");
        else if(c<32){emit_string("\\u00");emit_char('0'+(c>>4));emit_char("0123456789abcdef"[c&15]);}
        else emit_char(c);
    }
    emit_char('"');
}
static void book_emit_row(const LabNote *q,int draft){
    emit_string("{\"id\":");book_string(q->id);
    emit_string(",\"title\":");book_string(q->title);
    emit_string(",\"kind\":");book_string(kinds[q->kind]);
    emit_string(",\"body\":");book_string(q->body);
    if(draft){emit_string(",\"link\":");book_string(q->link);}
    else{
        emit_string(",\"created\":");emit_number(q->created);
        emit_string(",\"updated\":");emit_number(q->updated);
        emit_string(",\"tick\":");emit_number(q->tick);
        emit_string(",\"checksum\":");book_string(q->checksum);
        if(*q->link){
            int run=q->link[0]=='r';emit_string(run?",\"run\":":",\"batch\":");
            book_string(q->link+(run?4:6));
        }
    }
    emit_char('}');
}
static void book_emit(unsigned a){
    LabBook *b=&BOOK_AT(a==LS_LAB);
    emit_string(",\"lab.draft\":");
    if(b->active){
        book_emit_row(&b->edit,1);
        emit_string(",\"lab.mc8memo\":");book_string(notebook[a==LS_LAB]);
    }else if(notebook[a==LS_LAB][0]){
        emit_string("{\"title\":\"MC8\",\"body\":");book_string(notebook[a==LS_LAB]);emit_char('}');
    }else emit_string("null");
    emit_string(",\"lab.notes\":[");
    for(unsigned i=0;i<b->count;i++){if(i)emit_char(',');book_emit_row(&b->saved[i],0);}
    emit_char(']');
    for(unsigned i=0;i<7;i++)if(b->offsets[i]||(!i&&b->check[0])){
        if(a==LS_LAB&&p_handled(i,0))continue;
        emit_char(',');book_string(context_keys[i]);emit_char(':');
        emit_string(!i&&b->check[0]?b->check:b->context+b->offsets[i]);
    }
    if(a==LS_LAB)p_project_emit();
}
static int book_row(Span row,LabNote *q,int draft){
    char kind[16];Span id=jfind(row,"id");
    if(!jcopy(jfind(row,"title"),q->title,sizeof q->title)||
       !jcopy(jfind(row,"body"),q->body,sizeof q->body))return 0;
    if(jfind(row,"kind").p&&(!jcopy(jfind(row,"kind"),kind,sizeof kind)||(q->kind=book_kind(kind))>=5))return 0;
    if(id.p&&!jcopy(id,q->id,sizeof q->id))return 0;
    if(draft){
        Span link=jfind(row,"link");
        if(link.p&&!jcopy(link,q->link,sizeof q->link))return 0;
        return (!*q->id||valid_id(q->id))&&(!*q->link||
            (book_prefix(q->link,"run-")&&valid_id(q->link+4))||
            (book_prefix(q->link,"batch-")&&valid_id(q->link+6)));
    }
    if(!valid_id(q->id)||!jnum(jfind(row,"created"),UINT64_MAX,&q->created)||
       !jnum(jfind(row,"tick"),UINT64_MAX,&q->tick)||
       !jcopy(jfind(row,"checksum"),q->checksum,sizeof q->checksum)||book_len(q->checksum)!=6)return 0;
    for(unsigned i=0;i<6;i++)if(hex17(q->checksum[i])<0)return 0;
    q->updated=q->created;
    if(jfind(row,"updated").p&&!jnum(jfind(row,"updated"),UINT64_MAX,&q->updated))return 0;
    Span run=jfind(row,"run"),batch=jfind(row,"batch");
    if(run.p&&batch.p)return 0;
    if(run.p||batch.p){
        unsigned k=run.p?4:6;memcpy(q->link,run.p?"run-":"batch-",k);
        if(!jcopy(run.p?run:batch,q->link+k,33)||!valid_id(q->link+k))return 0;
    }
    return 1;
}
static int book_read(unsigned app,Span data,char *memo){
    LabBook *b=&book_stage;memset(b,0,sizeof *b);
    Span rows=jfind(data,"lab.notes"),draft=jfind(data,"lab.draft"),small=jfind(data,"lab.mc8memo"),row;
    if(rows.p&&*rows.p!='[')return 0;
    const char *cursor=0;
    while(jnext(rows,&cursor,0,&row)){
        if(b->count>=BOOK_LIMIT)return 0;
        LabNote *q=&b->saved[b->count];
        if(!book_row(row,q,0)||book_index(b,q->id)!=b->count)return 0;
        b->count++;
    }
    if(draft.p&&*draft.p!='n'){
        if(!jfind(draft,"kind").p&&jmatch(jfind(draft,"title"),"MC8")&&!small.p){
            if(!jcopy(jfind(draft,"body"),memo,1024))return 0;
        }else{
            if(!book_row(draft,&b->edit,1))return 0;
            b->active=1;
        }
    }
    if(small.p&&!jcopy(small,memo,1024))return 0;
    b->length=1;
    for(unsigned i=0;i<7;i++){
        if(app==LS_LAB&&p_handled(i,1))continue;
        Span ctx=jfind(data,context_keys[i]);if(!ctx.p||*ctx.p=='n')continue;
        if(i==0){
            Span list=jfind(ctx,"records"),r;cursor=0;
            if(!list.p||*list.p!='[')return 0;
            while(jnext(list,&cursor,0,&r)){
                Span name=jfind(r,"name");if(!name.p||*name.p!='"')return 0;
            }
        }
        unsigned len=ctx.end-ctx.p;
        if(b->length+len+1>sizeof b->context)return 0;
        b->offsets[i]=b->length;
        memcpy(b->context+b->length,ctx.p,len);b->length+=len+1;
    }
    return 1;
}
static void book_state(unsigned a){
    static Series scratch;
    scratch.n=scratch.head=0;record_measurement(&scratch,a,timer_ticks);
    Measurement *m=&scratch.rows[0];
    emit_string("Tick ");emit_number(m->tick);emit_string(" / ");emit_number(m->d);
    emit_string("^3 / ");emit_word(m->checksum);emit_string("\nRGB totals ");
    for(unsigned j=0;j<3;j++){if(j)emit_string(", ");emit_number(m->rgb[j]);}
    emit_string(" / Distinct values ");emit_number(m->metric[0]);
    emit_string(" / Gradient ");emit_number(m->metric[2]);
}
static int book_verify(LabBook *b){
    if(!b->offsets[0]&&!b->check[0])return 0;
    const char *p=b->check[0]?b->check:b->context+b->offsets[0],*cursor=0;
    Span ctx={p,p+book_len(p)},list=jfind(ctx,"records"),row;
    uint64_t tick=0;jnum(jfind(ctx,"tick"),UINT64_MAX,&tick);
    emit_string("Verification at tick ");emit_number(tick);
    while(jnext(list,&cursor,0,&row)){
        char name[240],detail[240];Span ok=jfind(row,"ok");
        if(!jcopy(jfind(row,"name"),name,sizeof name))continue;
        emit_string(ok.p&&*ok.p=='t'?"\nPASS  ":"\nFAIL  ");emit_string(name);
        if(jcopy(jfind(row,"detail"),detail,sizeof detail)){emit_string(" / ");emit_string(detail);}
    }
    return 1;
}
static void book_report(unsigned a){
    LabBook *b=&BOOK_AT(a==LS_LAB);
    emit_string("\n\n## Lattice at export\n\n");book_state(a);
    if(b->offsets[0]||b->check[0]){emit_string("\n\n## Last verification\n\n");book_verify(b);}
    emit_string("\n\n## Research notes\n");
    for(unsigned j=b->count;j;j--){
        LabNote *q=&b->saved[j-1];char when[32];lab_iso(when,q->created);
        emit_string("\n### ");emit_string(q->title);
        emit_string("\n\n> ");emit_string(kinds[q->kind]);emit_string(" / ");
        emit_string(*when?when:"Date unavailable");emit_string(" / Tick ");emit_number(q->tick);
        emit_string(" / ");emit_string(q->checksum);
        if(*q->link){
            int run=q->link[0]=='r';emit_string(run?"\n\n> Recording ":"\n\n> Batch ");
            emit_string(q->link+(run?4:6));
        }
        emit_string("\n\n");emit_string(q->body);emit_char('\n');
    }
}
static void book_trim(char *s){
    unsigned i=0,k=0;
    while(s[i]&&(unsigned char)s[i]<=32)i++;
    while(s[i])s[k++]=s[i++];
    while(k&&(unsigned char)s[k-1]<=32)k--;
    s[k]=0;
}
static void book_save(unsigned a,LabBook *b){
    LabNote *q=&b->edit;unsigned i=book_index(b,q->id);
    book_trim(q->body);book_trim(q->title);
    if(!*q->title||!*q->body){print("Enter a title and body\n");return;}
    uint64_t now=lab_ms();
    if(i==b->count){
        if(i>=BOOK_LIMIT){print("Notebook full\n");return;}
        do lab_id(q->id,a);while(book_index(b,q->id)!=b->count);
        b->count++;
        const HexState *s=&apps[a].view.s;
        q->tick=s->tick;q->created=now;
        for(unsigned j=0;j<6;j++)q->checksum[j]="0123456789ABCDEF"[(s->checksum>>(20-4*j))&15];
        q->checksum[6]=0;
    }else{
        const LabNote *old=&b->saved[i];
        q->created=old->created;q->tick=old->tick;
        memcpy(q->checksum,old->checksum,sizeof q->checksum);
        if(!now)now=old->updated;
    }
    q->updated=now;
    while(i){b->saved[i]=b->saved[i-1];i--;}
    b->saved[0]=*q;b->active=0;memset(q,0,sizeof *q);print("Entry saved\n");
}
static void book_show(const LabNote *q){
    print(kinds[q->kind]);print(" / ");print(q->title);nl();
    if(*q->id){num("Tick ",q->tick);print("  ");print(q->checksum);nl();}
    if(*q->link){print(q->link);nl();}
    print(q->body);nl();
}
static void book_line(unsigned a,const char *op,const char *arg){
    LabBook *b=&BOOK_AT(a==LS_LAB);LabNote *q=&b->edit;
    unsigned i=0;
#define BOOK(x) str_eq(op,x)
    if(BOOK("list")||BOOK("find")){
        for(unsigned j=0;j<b->count;j++){
            LabNote *row=&b->saved[j];
            if(!book_has(row->body,arg)&&!book_has(row->title,arg)&&!book_has(kinds[row->kind],arg))continue;
            num("",j+1);print(" ");print(kinds[row->kind]);print(" / ");print(row->title);nl();i++;
        }
        num("Matches ",i);nl();return;
    }
    if(BOOK("show")||BOOK("drop")||BOOK("edit")){
        if(!parse(arg,10,b->count,&i)||!i){print("Use book list for entries\n");return;}
        LabNote *s=&b->saved[--i];
        if(BOOK("show"))book_show(s);
        else if(BOOK("edit")){*q=*s;b->active=1;book_show(q);}
        else{
            if(str_eq(q->id,s->id)){memset(q,0,sizeof *q);b->active=0;}
            b->count--;
            for(;i<b->count;i++)b->saved[i]=b->saved[i+1];
            print("Entry removed\n");
        }
        return;
    }
    if(BOOK("new")||BOOK("kind")||BOOK("clear")){
        i=*arg?book_kind(arg):0;
        if(i>=5){print("Observation Question Hypothesis\nEquation Conclusion\n");return;}
        if(!BOOK("kind"))memset(q,0,sizeof *q);
        q->kind=i;b->active=!BOOK("clear");print(b->active?"Draft ready\n":"Draft cleared\n");return;
    }
    if(BOOK("draft")){if(b->active)book_show(q);else print("No draft\n");return;}
    if(BOOK("save")){book_save(a,b);return;}
    if(BOOK("link")){
        Recording *r=0;
        if(str_eq(arg,"none"))q->link[0]=0;
        else if(parse(arg,10,R_SLOTS,&i)&&i&&(r=recent(a,i-1))){
            memcpy(q->link,"run-",4);memcpy(q->link+4,r->id,33);
        }else{print("Use book link TAKE or none\n");return;}
    }else if(BOOK("batch")){
        if(book_len(arg)!=32||!valid_id(arg)){print("Use the 32-digit batch ID\n");return;}
        memcpy(q->link,"batch-",6);memcpy(q->link+6,arg,33);
    }else if(BOOK("title")){
        unsigned n=book_len(arg);
        if(n>=sizeof q->title){print("Title limit 110 bytes\n");return;}
        memcpy(q->title,arg,n+1);
    }else if(BOOK("state")||BOOK("verify")||BOOK("add")||BOOK("body")){
        if(BOOK("state")||BOOK("verify")){
            doc_reset();
            if(BOOK("state"))book_state(a);
            else if(!book_verify(b)){print("Run verifyframe first\n");return;}
            doc.buf[doc.n]=0;arg=doc.buf;
        }
        unsigned start=BOOK("body")?0:book_len(q->body),n=book_len(arg);
        if(start+(start>0)+n>=sizeof q->body){print("Body limit 12000 bytes\n");return;}
        if(start)q->body[start++]='\n';
        memcpy(q->body+start,arg,n+1);
    }else{
        print("book new [KIND]   book title TEXT\nbook add TEXT     book body TEXT\nbook link TAKE    book batch ID\nbook state        book verify\nbook draft        book clear\nbook save         book find TEXT\nbook list         book show N\nbook edit N       book drop N\n");
        return;
    }
    b->active=1;print("Draft updated\n");
#undef BOOK
}
/* Preserve punctuation, repeated spaces and case after the verb. */
static int book_input(unsigned a,const char *line){
    if(a==LS_TERMINAL)return 0;
    while(*line==' '||*line=='\t')line++;
    for(unsigned i=0;i<4;i++)if(lowercase_book(line[i])!="book"[i])return 0;
    line+=4;
    if(*line&&*line!=' '&&*line!='\t')return 0;
    while(*line==' '||*line=='\t')line++;
    char op[16];unsigned k=0;
    while(*line&&*line!=' '&&*line!='\t'&&k<15)op[k++]=lowercase_book(*line++);
    op[k]=0;
    while(*line==' '||*line=='\t')line++;
    book_line(a,op,line);return 1;
}
