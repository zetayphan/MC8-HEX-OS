/* Hex Terminal Pro X v8 CLI interchange. The reference writer emits compact
   sorted ASCII JSON. Hash exactly the data span it wrote. Detached variables,
   functions and buffers are checked before changing the active tab. */
static int tx_name(char *s){
    if(!*s)return 0;
    for(unsigned i=0;s[i];i++){
        if(s[i]>='A'&&s[i]<='Z')s[i]+=32;
        if(s[i]!='_'&&(s[i]<'a'||s[i]>'z')&&(!i||!tp_isdigit(s[i])))return 0;
    }
    return 1;
}
static int tx_reserved(const char *name){
    static const char *const reserved[]={
        "status","start","stop","step","speed","watch","engines","engine","state","diagnostics",
        "reset","hex","hexedit","memory","batch","binary","workspace","vars","alias","macro","pipes",
        "rgb","visualize","input","cell","transform","auto","trace","compute","hexlang","program",
        "script","v6run","save","snapshot","compare","checkpoint","analyze","v6step","v6transform",
        "undo","redo","replay","v6history","debug","help","history","web","dashboard","clear","exit",
        "quit","eof","editor","tab","tabs","session","panel","v8","transcript","workbench","marks"};
    for(unsigned i=0;i<sizeof reserved/sizeof *reserved;i++)if(str_eq(name,reserved[i]))return 1;
    return 0;
}
#include "lattice_term_web.inc"
static int tx_integer(Span in,TInt *out,int web){
    if(web){
        if(*in.p!='"'||in.end-in.p<3)return 0;
        in.p++;in.end--;
    }
    const char *p=in.p;*out=(TInt){0};
    if(*p=='-'){out->neg=1;p++;}
    if(p==in.end||in.end-p>78)return 0;
    for(;p<in.end;p++)if(!tp_isdigit(*p)||!ti_mul_digit(out,10,*p-'0'))return 0;
    return !out->neg||!ti_zero(out);
}
static int tx_variables(Span vars,TScope *scope,int web){
    Span key,v,item;const char *it=0;
    TVal *value=tp_codes->work;char *name=tp_codes->name;
    if(!vars.p||*vars.p!=(web?'[':'{'))return 0;
    while(tx_entry(vars,&it,&key,&v)){
        if(!jcopy(key,name,257)||!tx_name(name)||tp_slot(scope,name,0))return 0;
        if(*v.p=='['){
            value->len=0;const char *at=0;
            while(jnext(v,&at,0,&item)){
                if(value->len==TP_ARRAY||!tx_integer(item,&value->v[value->len++],web))return 0;
            }
        }else{
            value->len=-1;if(!tx_integer(v,value->v,web))return 0;
        }
        if(!tp_set(scope,name,value))return 0;
    }
    return 1;
}
typedef struct {char name[257];unsigned row;} TxFunc;
static TxFunc tx_functions[64];
static int tx_defs(Span defs,TEnv *e,int web){
    Span key,v;const char *it=0;TCode *c=tp_codes+1;
    if(!defs.p||*defs.p!=(web?'[':'{'))return 0;
    unsigned n=0;
    while(tx_entry(defs,&it,&key,&v)){
        if(n==64)return 0;
        char *name=tx_functions[n].name,*dest=e->funcs+e->nf;
        if(!jcopy(key,name,257)||!tx_name(name))return 0;
        if(web){
            if(!tx_web_func(e,name,v))return 0;
        }else{
            if(!jcopy(v,dest,TP_FUNCTIONS-1-e->nf))return 0;
            e->nf+=tp_len(dest);
        }
        if(!tp_parse(c,dest)||!c->count||
           c->rows[0].kind!=TP_DEF||c->rows[0].jump!=c->count)return 0;
        const char *p=tp_opcode(c,c->rows,c->temp);
        if(!p||!tp_id(&p,c->name)||!str_eq(c->name,name))return 0;
        for(unsigned i=0;i<n;i++)if(str_eq(tx_functions[i].name,name))return 0;
        n++;
        if(!tx_append(e,"\n"))return 0;
    }
    return tp_parse(c,e->funcs);
}
static int tx_line(Span item,char *out,unsigned cap){
    if(!jcopy(item,out,cap)||!*tp_ws(out))return 0;
    for(;*out;out++)if(*out<32||*out>126||*out==';')return 0;
    return 1;
}
static int tx_commands(Span list,TpBinding *bindings,int macro,int web){
    Span key,v,line;const char *it=0;unsigned count=0;
    if(!list.p||*list.p!=(web?'[':'{'))return 0;
    while(tx_entry(list,&it,&key,&v)){
        if(count==64)return 0;
        TpBinding *b=bindings+count;
        if(!jcopy(key,b->key,sizeof b->key)||!tx_name(b->key)||tx_reserved(b->key))return 0;
        for(unsigned i=0;i<count;i++)if(str_eq(bindings[i].key,b->key))return 0;
        count++;
        if(macro){
            if(*v.p!='[')return 0;
            const char *pos=0;unsigned len=0,lines=0;
            while(jnext(v,&pos,0,&line)){
                if(lines++==32)return 0;
                if(len){
                    if(len+3>=sizeof b->body)return 0;
                    memcpy(b->body+len," ; ",3);len+=3;
                }
                if(!tx_line(line,b->body+len,sizeof b->body-len))return 0;
                len+=tp_len(b->body+len);
            }
            if(!len)return 0;
        }else if(!tx_line(v,b->body,sizeof b->body))return 0;
        if(!tp_valid_body(b->body,macro))return 0;
    }
    return 1;
}
static int tx_bytes(Span src,uint8_t *dst,int web){
    if(!src.p||*src.p!='"')return -1;
    unsigned len=src.end-src.p-2;
    if(web&&len>=4&&src.p[1]=='b'&&src.p[2]=='6'&&src.p[3]=='4'&&src.p[4]==':')
        return tx_web_b64(src,dst);
    if((len&1)||len>TP_BYTECAP*2)return -1;
    for(unsigned i=0;i<len;i+=2){
        int a=hex17(src.p[i+1]),b=hex17(src.p[i+2]);
        if(a<0||b<0)return -1;
        dst[i/2]=(a<<4)|b;
    }
    return len/2;
}
static int tx_optional(Span v,unsigned max,unsigned *dest){
    if(!v.p)return 0;
    if(*v.p=='n')return 1;
    uint64_t n;if(!jnum(v,max,&n))return 0;
    *dest=n;return 1;
}

static int tx_restore(Project *p,TpState *d,const char *file,int web){
    if(!doc_read(file)||doc.n>12*1024*1024)return 0;
    const char *start=jwhite(doc.buf),*end=jskip(start,0);
    if(!end||*jwhite(end))return 0;
    Span root={start,end},data=web?root:jfind(root,"data");
    if(!web){
        if(!data.p||!jmatch(jfind(data,"format"),"hex-workspace-8"))return 0;
        char digest[65];lab_digest(digest,data.p,data.end-data.p);
        if(!jmatch(jfind(root,"sha256"),digest))return 0;
    }
    TpState *next=&tp_bundle.state;
    memset(next,0,sizeof *next);
    if(!tx_variables(jfind(data,web?"vars":"variables"),&next->env.scope,web)||
       !tx_defs(jfind(data,"functions"),&next->env,web)||
       !tx_commands(jfind(data,"aliases"),next->alias,0,web)||
       !tx_commands(jfind(data,"macros"),next->macro,1,web))return 0;
    Span bin=jfind(data,"binary"),watch=jfind(data,"watch");
    char label[181];if(!jcopy(jfind(bin,"name"),label,sizeof label))return 0;
    for(unsigned i=0;label[i];i++)if(label[i]<32||label[i]>126)return 0;
    Span original=jfind(bin,"original");
    int size=tx_bytes(jfind(bin,"hex"),jzip,web);
    if(size<0||(size&&!*label))return 0;
    if(web&&!original.p)memcpy(jzip+TP_BYTECAP,jzip,size);
    else if(size!=tx_bytes(original,jzip+TP_BYTECAP,web))return 0;
    TpBank *bank=tp_bank(tp_index);
    if(size>MC_DATA&&!bank){
        for(unsigned i=0;i<TP_BANKS;i++)if(!tp_banks[i].owner){bank=tp_banks+i;break;}
        if(!bank){print("Close a large byte buffer first\n");return 1;}
    }
    Span engine=jfind(data,"engine");unsigned period;
    if(!jmatch(jfind(engine,"format"),"hex-studio-v4-state-1")||!decode_frame(engine,0,0,&period)||
       !tx_optional(jfind(data,web?"breakpoint":"break"),UINT32_MAX,&next->break_at)||
       !tx_optional(watch,MAX_CELLS-1,next->watch))return 0;
    next->watch_count=*watch.p!='n';
    static TpSample log[500];unsigned rows=0;Span h=jfind(engine,"history"),row;
    const char *it=0;
    if(h.p&&*h.p!='[')return 0;
    while(jnext(h,&it,0,&row)){
        if(rows==500)return 0;
        TpSample *m=log+rows++;
        if(!jnum(jfind(row,"tick"),UINT64_MAX,&m->tick)||
           !jget(row,"value",MASK,&m->checksum)||!jget(row,"mean",MASK,&m->mean))return 0;
        m->mean*=100;
    }
    /* No code dispatch above or below this boundary. Preserve the user's draft. */
    before(p);p->view=trial;p->period=period;
    tp_stream.active=tp_stream.advance=0;tp_stream.taken=tp_stream.write=rows;
    memcpy(tp_stream.samples,log,rows*sizeof *log);
    memcpy(next->editor,d->editor,tp_len(d->editor)+1);
    next->line_mode=d->line_mode;next->buffer.size=size;
    if(size>MC_DATA){
        bank->owner=tp_index+1;
        memcpy(bank->data,jzip,size);memcpy(bank->initial,jzip+TP_BYTECAP,size);
    }else{
        memcpy(next->buffer.data,jzip,size);memcpy(next->buffer.original,jzip+TP_BYTECAP,size);
    }
    *d=*next;tp_load(d);tp_fresh12(d);tp_offset[tp_index]=0;
    memcpy(d->binary_name,label,tp_len(label)+1);
    print("V8 workspace loaded. Engine paused, editor rewound\n");
    num("History samples ",rows);num("  binary bytes ",size);nl();
    return 1;
}
/* JSON keys are in lexicographic order to match WorkbenchMixin.json_bytes.
   Keep integer conversion independent from console and pipeline capture. */
static void tx_emit_int(const TInt *x){
    char text[80];unsigned n=0;
    if(x->neg)emit_char('-');
    TInt t=*x;
    do{
        uint64_t rem=0;
        for(int i=7;i>=0;i--){
            rem=(rem<<32)|t.w[i];t.w[i]=rem/10;rem%=10;
        }
        text[n++]='0'+rem;
    }while(!ti_zero(&t));
    while(n)emit_char(text[--n]);
}
static void tx_number(const TInt *x,int web){
    if(web)emit_char('"');
    tx_emit_int(x);
    if(web)emit_char('"');
}
static void tx_emit_vars(TScope *s,int web){
    static unsigned order[TP_VARS];
    for(unsigned i=0;i<s->n;i++){
        unsigned j=i;
        while(j&&tp_precedes(s->strings+s->slot[i].name,s->strings+s->slot[order[j-1]].name)){
            order[j]=order[j-1];j--;
        }
        order[j]=i;
    }
    emit_char(web?'[':'{');
    for(unsigned i=0;i<s->n;i++){
        TSlot *slot=s->slot+order[i];
        if(i)emit_char(',');
        if(web)emit_char('[');
        tp_quote(s->strings+slot->name);emit_char(web?',':':');
        if(slot->len<0)tx_number(&slot->scalar,web);
        else{
            emit_char('[');
            for(int j=0;j<slot->len;j++){
                if(j)emit_char(',');
                tx_number(s->words+slot->offset+j,web);
            }
            emit_char(']');
        }
        if(web)emit_char(']');
    }
    emit_char(web?']':'}');
}
static int tx_word_char(char c){
    return (c>='a'&&c<='z')||c=='_'||tp_isdigit(c);
}
/* The Python TRANSFORM interpreter supplies uppercase VALUE. Restore
   this one special identifier in the value expression after folding. */
static void tx_transform_value(char *arg){
    while(*arg&&*arg!=' '&&*arg!='\t')arg++;
    while(*arg){
        if(!tx_word_char(*arg)){arg++;continue;}
        char *start=arg;
        while(tx_word_char(*arg))arg++;
        if(arg-start==5&&start[0]=='v'&&start[1]=='a'&&start[2]=='l'&&start[3]=='u'&&start[4]=='e')
            memcpy(start,"VALUE",5);
    }
}
static int tx_emit_defs(void){
    TCode *c=tp_codes+1;unsigned order[64],n=0;
    if(!tp_parse(c,tp_env.funcs))return 0;
    for(unsigned i=0;i<c->count;i=c->rows[i].jump){
        if(c->rows[i].kind!=TP_DEF||n==64)return 0;
        TxFunc *fn=tx_functions+n;fn->row=i;
        const char *s=tp_opcode(c,c->rows+i,c->temp);
        if(!s||!tp_id(&s,fn->name))return 0;
        unsigned j=n;
        while(j&&tp_precedes(fn->name,tx_functions[order[j-1]].name)){
            order[j]=order[j-1];j--;
        }
        order[j]=n++;
    }
    emit_char('{');
    for(unsigned k=0;k<n;k++){
        if(k)emit_char(',');
        TxFunc *fn=tx_functions+order[k];tp_quote(fn->name);emit_string(":\"");
        unsigned first=fn->row,end=c->rows[first].jump;
        for(unsigned i=first;i<end;i++){
            const char *arg=tp_opcode(c,c->rows+i,c->temp);
            if(!arg)return 0;
            if(str_eq(c->temp,"transform"))tx_transform_value(c->text+(arg-c->text));
            if(i!=first)emit_string("\\n");
            if(str_eq(c->temp,"end"))emit_string("end");
            else{
                for(char *t=c->text;*t;t++){
                    if(*t=='\t')*t=' ';
                    if(*t<32||*t>126)return 0;
                }
                emit_text(c->text);
            }
        }
        emit_char('"');
    }
    emit_char('}');return 1;
}
static int tx_emit_commands(TpBinding *b,int macro,int web){
    unsigned order[64],n=0;
    for(unsigned i=0;i<64;i++)if(*b[i].key){
        unsigned j=n;
        while(j&&tp_precedes(b[i].key,b[order[j-1]].key)){
            order[j]=order[j-1];j--;
        }
        order[j]=i;n++;
    }
    emit_char(web?'[':'{');
    for(unsigned j=0;j<n;j++){
        TpBinding *v=b+order[j];char key[33];
        memcpy(key,v->key,sizeof key);
        if(!tx_name(key)||tx_reserved(key))return 0;
        if(j)emit_char(',');
        if(web)emit_char('[');
        tp_quote(key);emit_char(web?',':':');
        if(macro)emit_char('[');
        const char *p=v->body;
        unsigned lines=0,total=0;
        do{
            static char line[sizeof v->body];
            unsigned len=0;
            p=tp_ws(p);
            while(*p&&*p!=';'){
                if(*p<32||*p>126)return 0;
                line[len++]=*p++;
            }
            while(len&&line[len-1]==' ')len--;
            total+=len;
            if(!len||total>2048||++lines>32||(*p&&!macro))return 0;
            if(lines>1)emit_char(',');
            line[len]=0;tp_quote(line);
        }while(*p++);
        if(macro)emit_char(']');
        if(web)emit_char(']');
    }
    emit_char(web?']':'}');return 1;
}
static void tx_emit_engine(Project *p){
    Frame *f=&p->view;HexState *s=&f->s;
    emit_string("{\"bonding\":{\"enabled\":false,\"strength\":0,\"threshold\":0},\"cells\":");
    emit_array(s->cells,s->count);
    emit_string(",\"checksum\":");emit_number(s->checksum);
    emit_string(",\"flags\":");emit_number(s->flags);
    emit_string(",\"format\":\"hex-studio-v4-state-1\",\"history\":[");
    unsigned rows=tp_stream.taken<500?tp_stream.taken:500;
    for(unsigned i=0;i<rows;i++){
        TpSample *m=tp_stream.samples+(tp_stream.write+10000-rows+i)%10000;
        if(i)emit_char(',');
        emit_string("{\"mean\":");emit_number(m->mean/100);
        emit_string(",\"tick\":");emit_number(m->tick);
        emit_string(",\"value\":");emit_number(m->checksum);emit_char('}');
    }
    emit_string("],\"interval\":");emit_number(p->period/100);
    unsigned frac=p->period%100;
    if(frac){emit_char('.');emit_number(frac/10);if(frac%10)emit_number(frac%10);}
    emit_string(",\"persistent_network\":{\"autonomous\":{\"enabled\":false,\"scan_budget\":1200,\"similarity\":0.76},\"bonds\":[],\"enabled\":false}");
    emit_string(",\"separation\":{\"amplitude\":");emit_number(f->param[1]);
    emit_string(",\"rate\":");emit_number(f->param[0]);
    emit_string("},\"stage_changes\":");emit_array(s->stage_changes,17);
    emit_string(",\"stages\":");emit_array(s->stages,17);
    emit_string(",\"tick\":");emit_number(s->tick);
    emit_string(",\"unified_dynamics\":{\"bond_rate\":");emit_number(f->param[2]);
    emit_string(",\"flow_rate\":");emit_number(f->param[3]);emit_string("}}");
}
static void tx_emit_bytes(int original){
    const uint8_t *buf=tp_bytes(original);
    const char *digits="0123456789ABCDEF";
    emit_char('"');
    for(unsigned i=0;i<bytes.size;i++){emit_char(digits[buf[i]>>4]);emit_char(digits[buf[i]&15]);}
    emit_char('"');
}
static int tx_export(Project *p,TpState *d,const char *name){
    doc_reset();emit_string("{\"data\":");unsigned start=doc.n;
    emit_string("{\"aliases\":");if(!tx_emit_commands(d->alias,0,0))return 0;
    emit_string(",\"binary\":{\"hex\":");tx_emit_bytes(0);
    emit_string(",\"name\":");tp_quote(bytes.size?(*d->binary_name?d->binary_name:"mc8.bin"):"");
    emit_string(",\"original\":");tx_emit_bytes(1);emit_char('}');
    emit_string(",\"break\":");if(d->break_at)emit_number(d->break_at);else emit_string("null");
    emit_string(",\"engine\":");tx_emit_engine(p);
    emit_string(",\"format\":\"hex-workspace-8\",\"functions\":");if(!tx_emit_defs())return 0;
    emit_string(",\"macros\":");if(!tx_emit_commands(d->macro,1,0))return 0;
    emit_string(",\"variables\":");tx_emit_vars(&tp_env.scope,0);
    emit_string(",\"watch\":");if(d->watch_count)emit_number(d->watch[0]);else emit_string("null");
    emit_char('}');if(doc.full)return 0;
    char digest[65];lab_digest(digest,doc.buf+start,doc.n-start);
    emit_string(",\"sha256\":");tp_quote(digest);emit_char('}');
    if(d->watch_count>1)print("V8 stores the first watch only\n");
    return doc_save(name);
}
#include "lattice_term_journal.inc"
#include "lattice_term_portable.inc"
