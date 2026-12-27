int hex17(char);
#include "lattice_hash.h"
#include "codec.h"
#include "blob.h"
enum { J_LIMIT=16*1024*1024, PART_SIZE=MC_DATA };
static uint8_t jzip[6*1024*1024];
static struct {char buf[J_LIMIT+1];unsigned n,full;} doc;
static void emit_char(char c){if(doc.n>=J_LIMIT)doc.full=1;else doc.buf[doc.n++]=c;}
static void emit_string(const char *s){while(*s)emit_char(*s++);}
static void emit_number(uint64_t x){
    char q[22];unsigned k=0;
    do{q[k++]='0'+x%10;x/=10;}while(x);
    while(k)emit_char(q[--k]);
}
static void emit_text(const char *s){
    while(*s){
        if(*s=='"'||*s=='\\')emit_char('\\');
        emit_char((unsigned char)*s<32?' ':*s);s++;
    }
}
static void doc_reset(void){doc.n=doc.full=0;}
static int doc_save(const char *name){
    if(doc.full||!doc.n){print("Document size limit\n");return 0;}
    if(ram_index(name)>=0){print("Choose a new short filename\n");return 0;}
    int n=mc_blob_write(name,(const uint8_t*)doc.buf,doc.n);
    if(n!=(int)doc.n){print("Check free slots and filename\n");return 0;}
    print("Wrote ");print(name);num("  Parts ",(doc.n+MC_DATA-1)/MC_DATA);nl();return 1;
}
static int doc_read(const char *name) {
    doc_reset();
    int n=mc_blob_read(name,(uint8_t*)doc.buf,J_LIMIT);
    if(n<=0)return 0;
    doc.n=n;
    if(doc.n==MC_DATA-1){
        /* R6 text continuations used 8191 bytes and a two-digit suffix. */
        for(unsigned i=1;i<100;i++){
            char path[MC_NAME];
            if(!chunk_name(path,name,i))break;
            int id=ram_index(path);if(id<0)break;
            const struct mc_ramfile *file=&ramfiles[id];
            if(file->length>MC_DATA-1)return 0;
            memcpy(doc.buf+doc.n,file->data,file->length);doc.n+=file->length;
            if(file->length<MC_DATA-1)break;
        }
    }
    for(unsigned j=0;j<doc.n;j++)if(!doc.buf[j])return 0;
    doc.buf[doc.n]=0;return 1;
}
static void emit_array(const unsigned *v,unsigned count){
    emit_char('[');
    for(unsigned i=0;i<count;i++){if(i)emit_char(',');emit_number(v[i]);}
    emit_char(']');
}
static char notebook[2][1024];
static void studio_plot_fields(const Network *,int);
static void emit_frame(Frame *f,unsigned period,int format){
    HexState *s=&f->s;
    emit_char('{');
    if(format==2)emit_string("\"format\":\"hex-studio-v4-state-1\",");
    if(format==3)emit_string("\"format\":\"MC8-Lattice-1\",");
    emit_string("\"dimension\":");emit_number(s->dimension);
    emit_string(",\"tick\":");emit_number(s->tick);
    emit_string(",\"cells\":");emit_array(s->cells,s->count);
    if(format!=3){
        emit_string(",\"mc8_cursor\":");emit_number(f->cursor);
        emit_string(",\"stages\":");emit_array(s->stages,17);
        emit_string(",\"stage_changes\":");emit_array(s->stage_changes,17);
        emit_string(",\"checksum\":");emit_number(s->checksum);
        emit_string(",\"flags\":");emit_number(s->flags);
        emit_string(",\"interval\":");emit_number(period/100);
        unsigned frac=period%100;
        if(frac){emit_char('.');emit_number(frac/10);if(frac%10)emit_number(frac%10);}
        emit_string(",\"groups\":[],\"running\":false,\"single\":false,\"target\":0,\"error\":null,");
        if(f==&apps[LS_STUDIO].view)studio_plot_fields(live_network(0,s->dimension),1);
        else {emit_string("\"history\":[],\"errors_total\":0,\"steps_total\":");emit_number(s->tick);}
        emit_string(",\"separation\":{\"rate\":");emit_number(f->param[0]);
        emit_string(",\"amplitude\":");emit_number(f->param[1]);
        emit_string(",\"conservative_changed\":0,\"transformative_changed\":0},\"unified_dynamics\":{\"bond_rate\":");
        emit_number(f->param[2]);emit_string(",\"flow_rate\":");emit_number(f->param[3]);
        emit_string(",\"changed_cells\":0}");
    }
    emit_char('}');
}
/* JSON scanner bounds recursive nesting and keeps offsets in the document.
 * Deserialize only after the whole outer document passes syntax checks. */
typedef struct {const char *p,*end;} Span;
static const char *jwhite(const char *s) {
    while(*s==' '||*s=='\r'||*s=='\n'||*s=='\t')s++;
    return s;
}
static const char *jstring(const char *s) {
    if(*s!='"')return 0;
    for(s++;*s;s++){
        if(*s=='"')return s+1;
        if((uint8_t)*s<32)return 0;
        if(*s=='\\'){
            char c=*++s;
            if(c=='u'){
                for(unsigned i=0;i<4;i++){char d=*++s;if(!(d>='0'&&d<='9')&&!(d>='A'&&d<='F')&&!(d>='a'&&d<='f'))return 0;}
            }else if(c!='"'&&c!='\\'&&c!='/'&&c!='b'&&c!='t'&&c!='f'&&c!='r'&&c!='n')return 0;
        }
    }
    return 0;
}
static int jdigit(char c){return c>='0'&&c<='9';}
static const char *jskip(const char *s,unsigned d){
    if(d>32)return 0;
    if(*s=='"')return jstring(s);
    if(*s=='{'||*s=='['){
        char end=*s=='{'?'}':']';
        s=jwhite(s+1);
        if(*s==end)return s+1;
        for(;;){
            if(end=='}'){
                s=jstring(s);if(!s)return 0;
                s=jwhite(s);if(*s!=':')return 0;
                s=jwhite(s+1);
            }
            s=jskip(s,d+1);if(!s)return 0;
            s=jwhite(s);
            if(*s==end)return s+1;
            if(*s!=',')return 0;
            s=jwhite(s+1);
        }
    }
    if(*s=='t'||*s=='f'||*s=='n'){
        const char *literal=*s=='t'?"true":*s=='f'?"false":"null";
        while(*literal)if(*s++!=*literal++)return 0;
        return s;
    }
    if(*s=='-')s++;
    if(!jdigit(*s))return 0;
    if(*s=='0')s++;else while(jdigit(*s))s++;
    if(*s=='.'){s++;if(!jdigit(*s))return 0;while(jdigit(*s))s++;}
    if(*s=='e'||*s=='E'){
        s++;if(*s=='+'||*s=='-')s++;
        if(!jdigit(*s))return 0;
        while(jdigit(*s))s++;
    }
    return s;
}
static int jmatch(Span f,const char *key){
    if(!f.p||*f.p!='"')return 0;
    const char *q=f.p+1;
    while(q<f.end-1&&*key&&*q==*key){q++;key++;}
    return !*key&&q==f.end-1;
}
static Span jfind(Span in,const char *key){
    Span none={0},result={0};
    if(!in.p||*in.p!='{')return none;
    const char *p=jwhite(in.p+1);
    while(p<in.end&&*p!='}'){
        const char *key_end=jstring(p);
        if(!key_end)return none;
        int hit=jmatch((Span){p,key_end},key);
        p=jwhite(jwhite(key_end)+1);
        const char *end=jskip(p,0);
        if(!end)return none;
        if(hit){
            if(result.p)return none;
            result=(Span){p,end};
        }
        p=jwhite(end);
        if(*p==',')p=jwhite(p+1);
    }
    return result;
}
static int jnum(Span in,uint64_t cap,uint64_t *out){
    if(!in.p||in.p==in.end)return 0;
    uint64_t v=0;
    for(const char *p=in.p;p<in.end;p++){
        unsigned digit=(unsigned)(*p-'0');
        if(digit>9||digit>cap||v>(cap-digit)/10)return 0;
        v=v*10+digit;
    }
    *out=v;return 1;
}
static int jget(Span obj,const char *key,unsigned cap,unsigned *out){
    uint64_t v;
    if(!jnum(jfind(obj,key),cap,&v))return 0;
    *out=v;return 1;
}
static unsigned jarray(Span in,unsigned *out,unsigned cap,unsigned max){
    if(!in.p||*in.p!='[')return 0;
    const char *p=jwhite(in.p+1);unsigned n=0;
    while(p<in.end&&*p!=']'){
        const char *end=jskip(p,0);
        uint64_t v;
        if(!end||n>=cap||!jnum((Span){p,end},max,&v))return 0;
        out[n++]=v;
        p=jwhite(end);if(*p==',')p=jwhite(p+1);
    }
    return n;
}
static int decode_frame(Span root,int raw,int lab,unsigned *period){
    fresh(&trial,8);HexState *s=&trial.s;
    unsigned n=jarray(jfind(root,"cells"),s->cells,MAX_CELLS,MASK);
    Span format=jfind(root,"format");
    int v2=!raw&&!lab&&jmatch(format,"hex-studio-v2-state-1");
    int legacy=v2||(!raw&&!lab&&jmatch(format,"hex-studio-v3-state-1"));
    int expand=v2&&n==24;
    if(expand){
        unsigned seed[24];memcpy(seed,s->cells,sizeof seed);
        hex_init(s,seed,24,8);n=s->count;
    }
    unsigned dim=0;
    for(unsigned i=8;i<=32;i++)if(side_ok(i)&&i*i*i==n)dim=i;
    if(!dim)return 0;
    unsigned declared;
    if(!expand&&(lab||raw||jfind(root,"dimension").p)&&(!jget(root,"dimension",32,&declared)||declared!=dim))return 0;
    s->count=n;s->dimension=dim;s->checksum=fold(s);
    unsigned interval=legacy?25:40;
    if(!raw){
        unsigned expected;
        Span changes=jfind(root,"stage_changes");
        /* A 24-seed save predates the 512-cell lattice checksum. Keep the
         * recomputed fold of the expanded grid rather than a stale value. */
        if(!jget(root,"checksum",MASK,&expected)||(!expand&&expected!=s->checksum)||
            !jget(root,"flags",1,&s->flags)||!jnum(jfind(root,"tick"),UINT64_MAX,&s->tick)||
            jarray(jfind(root,"stages"),s->stages,17,MASK)!=17||
            ((!legacy||changes.p)&&jarray(changes,s->stage_changes,17,n)!=17))return 0;
        Span sep=jfind(root,"separation"),dyn=jfind(root,"unified_dynamics");
        if((sep.p&&*sep.p!='{')||(dyn.p&&*dyn.p!='{'))return 0;
        const char *const keys[]={"rate","amplitude","bond_rate","flow_rate"};
        for(unsigned i=0;i<4;i++){
            Span ctrl=i<2?sep:dyn;
            if(legacy&&!jfind(ctrl,keys[i]).p)continue;
            if(!jget(ctrl,keys[i],100,&trial.param[i]))return 0;
        }
        Span seconds=jfind(root,"interval");
        if(seconds.p){
            const char *p=seconds.p;
            if(!jdigit(*p))return 0;
            interval=(*p++-'0')*100;
            if(p<seconds.end&&*p=='.'){
                p++;if(!jdigit(*p))return 0;
                interval+=(*p++-'0')*10;
                if(p<seconds.end&&jdigit(*p))interval+=*p++-'0';
                while(p<seconds.end&&jdigit(*p))p++;
            }
            if(p!=seconds.end||interval<5||interval>500)return 0;
        }
    }
    if(jfind(root,"mc8_cursor").p&&!jget(root,"mc8_cursor",n-1,&trial.cursor))return 0;
    *period=interval;return 1;
}
static int jcopy(Span in,char *out,unsigned cap){
    if(!cap||!in.p||*in.p!='"')return 0;
    unsigned n=0;
    for(const char *p=in.p+1;p<in.end-1;p++){
        char c=*p;
        if(c=='\\'){
            c=*++p;
            if(c=='u'){
                unsigned code=0;
                for(int j=0;j<4;j++)code=code*16+hex17(*++p);
                if(!code||code>127)return 0;
                c=code;
            }else if(c=='n')c='\n';else if(c=='r')c='\r';else if(c=='t')c='\t';
            else if(c=='f')c='\f';else if(c=='b')c='\b';
        }
        if(n+1>=cap)return 0;
        out[n++]=c;
    }
    out[n]=0;return 1;
}
/* Iterator over an already syntax-checked object or array. */
static int jnext(Span in,const char **cursor,Span *key,Span *value){
    if(!in.p||(*in.p!='{'&&*in.p!='['))return 0;
    const char *p=*cursor?*cursor:jwhite(in.p+1);
    if(p>=in.end-1)return 0;
    if(*in.p=='{'){
        const char *end=jstring(p);
        if(!end)return 0;
        if(key)*key=(Span){p,end};
        p=jwhite(jwhite(end)+1);
    }
    const char *end=jskip(p,0);
    if(!end)return 0;
    *value=(Span){p,end};
    p=jwhite(end);
    *cursor=*p==','?jwhite(p+1):p;
    return 1;
}
static const char lab64[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static void emit_b64(const uint8_t *src,unsigned n){
    for(unsigned i=0;i<n;i+=3){
        unsigned a=src[i]<<16;
        if(i+1<n)a|=src[i+1]<<8;
        if(i+2<n)a|=src[i+2];
        emit_char(lab64[a>>18]);emit_char(lab64[(a>>12)&63]);
        emit_char(i+1<n?lab64[(a>>6)&63]:'=');
        emit_char(i+2<n?lab64[a&63]:'=');
    }
}
static int read_b64(Span in,uint8_t *out,unsigned cap){
    if(!in.p||*in.p!='"'||(in.end-in.p-2)%4)return -1;
    unsigned k=0;
    for(const char *p=in.p+1;p<in.end-1;p+=4){
        unsigned a=0,pad=0;
        for(int j=0;j<4;j++){
            char c=p[j];int v=0;
            if(c=='='&&p+4==in.end-1&&j>=2)pad++;
            else if(pad)return -1;
            else if(c>='A'&&c<='Z')v=c-'A';
            else if(c>='a'&&c<='z')v=c-'a'+26;
            else if(c>='0'&&c<='9')v=c-'0'+52;
            else if(c=='+')v=62;
            else if(c=='/')v=63;
            else return -1;
            a=(a<<6)|v;
        }
        if(k+3-pad>cap||(pad&&((1u<<(pad*8))-1)&a))return -1;
        out[k++]=a>>16;
        if(pad<2)out[k++]=a>>8;
        if(!pad)out[k++]=a;
    }
    return k;
}
/* A Studio V12 frame stores the original C ABI (including all unused cells)
 * wrapped in zlib + base64 with the Python worker's required settings. */
#include "lattice_bonds.inc"
#include "lattice_plot12.inc"
static void emit_native_graph(const Frame *f,unsigned period,const Network *graph){
    int n=mc_deflate((const uint8_t*)&f->s,sizeof f->s,jzip,sizeof jzip,MC_ZLIB);
    if(n<1){doc.full=1;return;}
    emit_string("{\"native\":\"");emit_b64(jzip,n);
    emit_string("\",\"extras\":{\"running\":false,\"interval\":");
    emit_number(period/100);if(period%100){emit_char('.');emit_number((period/10)%10);if(period%10)emit_number(period%10);}
    emit_char(',');studio_plot_fields(graph,0);
    emit_bonds(graph);
    emit_string(",\"separation_rate\":");
    emit_number(f->param[0]);emit_string(",\"separation_amplitude\":");emit_number(f->param[1]);
    emit_string(",\"unified_bond_rate\":");emit_number(f->param[2]);
    emit_string(",\"unified_flow_rate\":");emit_number(f->param[3]);
    emit_string("},\"mc8_cursor\":");emit_number(f->cursor);emit_char('}');
}
static void emit_native(const Frame *f,unsigned period){emit_native_graph(f,period,0);}
static int decode_native(Span root,unsigned *period){
    uint8_t *scratch=jzip+sizeof bank;
    int n=read_b64(jfind(root,"native"),scratch,sizeof jzip-sizeof bank);
    if(n<=0||mc_inflate(scratch,n,(uint8_t*)&trial.s,sizeof trial.s,MC_ZLIB)!=(int)sizeof trial.s)return 0;
    HexState *s=&trial.s;unsigned d=s->dimension;
    if(!side_ok(d)||s->count!=d*d*d||s->flags>1||s->checksum!=fold(s))return 0;
    for(unsigned i=0;i<s->count;i++)if(s->cells[i]>MASK)return 0;
    for(unsigned i=0;i<17;i++)if(s->stages[i]>MASK||s->stage_changes[i]>s->count)return 0;
    trial.cursor=0;
    if(jfind(root,"mc8_cursor").p&&!jget(root,"mc8_cursor",s->count-1,&trial.cursor))return 0;
    Span extras=jfind(root,"extras"),interval=jfind(extras,"interval");
    if(!interval.p||!jdigit(*interval.p))return 0;
    const char *p=interval.p;
    *period=(*p++-'0')*100;
    if(p<interval.end&&*p=='.'){
        p++;
        if(p<interval.end&&jdigit(*p))*period+=(*p++-'0')*10;
        if(p<interval.end&&jdigit(*p))*period+=*p++-'0';
        while(p<interval.end&&jdigit(*p))p++;
    }
    return p==interval.end&&*period>=5&&*period<=500&&
        jget(extras,"separation_rate",100,&trial.param[0])&&jget(extras,"separation_amplitude",100,&trial.param[1])&&
        jget(extras,"unified_bond_rate",100,&trial.param[2])&&jget(extras,"unified_flow_rate",100,&trial.param[3]);
}
