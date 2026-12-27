#include "nexus_encode.inc"
/* Bounded JSON scanner shared in design with the native lattice importer. */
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
static int jcopy(Span in,char *out,unsigned cap){
    if(!cap||!in.p||*in.p!='"')return 0;
    unsigned n=0;
    for(const char *p=in.p+1;p<in.end-1;p++){
        char c=*p;
        if(c=='\\'){
            c=*++p;
            if(c=='u'){
                unsigned code=0;
                for(int j=0;j<4;j++)code=code*16+hd(*++p);
                if(!code||(code>=0xdc00&&code<=0xdfff))return 0;
                if(code>=0xd800&&code<=0xdbff){
                    if(in.end-p<8||p[1]!='\\'||p[2]!='u')return 0;
                    p+=2;unsigned low=0;
                    for(int j=0;j<4;j++)low=low*16+hd(*++p);
                    if(low<0xdc00||low>0xdfff)return 0;
                    code=65536+((code-0xd800)<<10)+(low-0xdc00);
                }
                int bytes=nx_encode(out+n,cap-n,code);
                if(!bytes)return 0;
                n+=bytes;
                continue;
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
