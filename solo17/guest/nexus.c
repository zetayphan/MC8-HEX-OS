/* HEX Nexus X for the MC-8 kernel. Native compiler, register-independent bytecode,
 * debugger, workspace editor and plot. There are no hosted runtime dependencies.
 * The starter and language conventions follow the supplied Nexus X v12 sources. */
#include "native.h"
#include "blob.h"
void *memset(void *,int,size_t);
void *memcpy(void *,const void *,size_t);

static const char starter[] =
"// Analyze a signal\nmodule nexus;\n\n"
"func average(data) {\n  return sum(data) / len(data);\n}\n\n"
"func main() {\n  let wave = [2,5,3,6,5,8,6,9];\n  let mean = average(wave);\n"
"  print(\"Samples: \" + len(wave));\n  print(\"Average: \" + mean);\n"
"  print(\"Peak: \" + max(wave));\n}\nmain();";

#define LEN(x) (sizeof(x)/sizeof((x)[0]))
enum { NX_MAX_SOURCE=200001, SYMBOLS=384, STACK=768, FRAMES=32,
       LIMIT=60000, MAX_ARGS=16, CHART=10000 };
enum {NUMBER, SERIES, TEXT, BOOL, OBJECT, SUPER, MATRIX, MIXED, DICT, NX_NONE};
typedef struct {double x; uint16_t start,size; uint8_t type,rows,cols;} Value;
typedef struct {uint16_t id; Value v;} Variable;
typedef struct {uint16_t code,params[MAX_ARGS],arity;} Function;
typedef struct {uint16_t code,vars,top,object,owner,constructor,handlers,bindings,depth,mark;} Frame;
typedef struct {uint16_t parent,defined;} Class;
typedef struct {uint16_t cls,id;Function func;} Method;
typedef struct {uint16_t obj,id;Value value;} Field;
typedef struct {uint16_t frame,ip,top,bindings;} Handler;
typedef struct {uint16_t pos,created; Value old;} Binding;
typedef struct {uint16_t op,arg,aux;unsigned line;} Insn;
typedef struct {
    char source[NX_MAX_SOURCE],names[SYMBOLS][32],strings[65535];
    Insn ins[8192];
    /* V12 counts expression nodes on entry, before entering nested calls.
       The bytecode evaluator also needs the enclosing control-flow depth. */
    uint16_t prefix_cost[8192];
    unsigned text_at[4096],nmarks,ntext,mark,depth,step_mode,step_depth;
    unsigned scope_mark,scope_name,scope_class,stopped,debug_active;
    uint64_t began,ended;
    char excerpts[256*1024];
    double constants[2048],pool[32000],chart[CHART];
    Function functions[SYMBOLS];
    Frame callers[FRAMES];
    Variable vars[384],last[64];
    Value stack[STACK],items[2048];unsigned nitems;
    const char *err;
    unsigned ns,nstr,nc,ni,nv,nlast,np,chart_n,sp,ip,nf,steps,line;
    Class classes[SYMBOLS];Method methods[96];
    Field fields[256];uint16_t instances[96];
    Handler traps[32];Binding bindings[32];
    Value thrown;
    unsigned nm,no,nh,nb,nfields,throwing;
    unsigned started,running,bp,output,work;
    char log[MC_DATA];unsigned used,capture,overflow,detached;
    uint64_t wake;unsigned delay;
    unsigned trace[256],traced,held,debug_steps,printed;
} Machine;
static Machine interactive,background[3];
static char nx_scratch[NX_MAX_SOURCE];
static Machine *current=&interactive;
#define nx (*current)
static uint64_t nx_clock;
static unsigned nx_async;
static unsigned frame_skip;
static int run_until;
/* A bounded, independent display sink for immutable debugger value previews. */
static struct {unsigned active,n;char buf[161];} preview;
static void nputc(char c){
    if(preview.active){
        if(preview.n<160)preview.buf[preview.n++]=c;
        else preview.buf[157]=preview.buf[158]=preview.buf[159]='.';
        return;
    }
    if(nx.capture){
        if(nx.running&&++nx.printed>500000)return;
        if(nx.used<sizeof(nx.log)-1){nx.log[nx.used++]=c;nx.log[nx.used]=0;}
        else nx.overflow=1;
    }
    if(!nx_async)putc(c);
}
static void nprint(const char *s){
    if(!preview.active&&!nx.capture&&!nx_async){print(s);return;}
    while(*s)nputc(*s++);
}
static void nnum(uint64_t n){
    char digits[21];unsigned m=0;
    do{digits[m++]='0'+n%10;n/=10;}while(n);
    while(m)nputc(digits[--m]);
}
#define print nprint
#undef putc
#define putc nputc
#define print_num nnum


static unsigned length(const char *s){unsigned i=0;while(s[i]) ++i;return i;}
static void copy(char *d,const char *s){while((*d++=*s++));}
static const char *spaces(const char *s){while(*s==' '||*s=='\t'||*s=='\r')++s;return s;}
static int digit(char c){return c>='0'&&c<='9';}
static int alpha(char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_';}
#include "nexus_utf.inc"
static int hd(char c){
    if(digit(c))return c-'0';
    if(c>='a'&&c<='f')return c-'a'+10;
    if(c>='A'&&c<='F')return c-'A'+10;
    return -1;
}
static void fail(const char *why){if(!nx.err)nx.err=why;}
static void report(void){
    print("Nexus error L");print_num(nx.line);print("  ");print(nx.err);putc('\n');
    nx.running=0;
}
static double mag(double x){return x<0?-x:x;}
static double checked(double x){
    if(!(x>=-1e12&&x<=1e12)){fail("Number outside +/-1e12");return 0;}
    return x;
}
static Value num(double x){return (Value){.x=checked(x)};}
static Value boolean(int x){return (Value){.x=!!x,.type=BOOL};}
static int truth(Value v){return v.type==OBJECT||v.type==SUPER?1:v.type==NUMBER||v.type==BOOL?v.x!=0:v.size!=0;}
static double scalar(Value v){if(v.type!=NUMBER)fail("Expected number");return v.x;}
static int whole(Value v,int min,int max){
    double x=scalar(v);
    if(x<min||x>max||x!=(int)x){fail("Integer out of range");return min;}
    return (int)x;
}
static Value series(unsigned n){
    if(n>10000||n>LEN(nx.pool)-nx.np){fail("List arena full");return num(0);}
    Value r={.start=nx.np,.size=n,.type=SERIES};nx.np+=n;return r;
}
static Value string(const char *s,unsigned n){
    if(n+1>LEN(nx.strings)-nx.nstr){fail("Text arena full");return num(0);}
    Value v={.start=nx.nstr,.size=n,.type=TEXT};
    for(unsigned i=0;i<n;i++)nx.strings[nx.nstr++]=s[i];
    nx.strings[nx.nstr++]=0;
    return v;
}
static char *strval(Value v){return nx.strings+v.start;}
static double *data(Value v){return nx.pool+v.start;}
static long long floor64(double x){long long i=(long long)x;return i-(x<i);}
static long long rounded(double x){long long a=floor64(x);double f=x-a;return a+(f>0.5||(f==0.5&&(a&1)));}

/* Bounded conversion for ordinary binary64 values. Always fits 40 bytes. */
static void fmt(char *out,double x){
    if(x<0){*out++='-';x=-x;}
    int exp=0;
    if(x&&x<0.0001)while(x<1){x*=10;++exp;}
    uint64_t integer=(uint64_t)x;
    unsigned f=(unsigned)rounded((x-integer)*1000000000.);
    if(f==1000000000){++integer;f=0;}
    char r[20];int n=0;
    do{r[n++]='0'+integer%10;integer/=10;}while(integer);
    while(n)*out++=r[--n];
    if(f){
        *out++='.';
        for(unsigned k=100000000;k;k/=10)*out++='0'+(f/k)%10;
        while(out[-1]=='0')--out;
    }
    if(exp){*out++='e';*out++='-';if(exp>=100)*out++='0'+exp/100;*out++='0'+exp/10%10;*out++='0'+exp%10;}
    *out=0;
}
static const char *repr(Value v,char *buf){
    if(v.type==OBJECT||v.type==SUPER)return nx.names[nx.instances[v.start]-1];
    if(v.type==TEXT)return strval(v);
    if(v.type==NX_NONE)return "None";
    if(v.type==BOOL)return v.x?"True":"False";
    if(v.type==DICT)return "{...}";
    if(v.type==MIXED)return "[...]";
    if(v.type==SERIES||v.type==MATRIX){fail("Use print(list)");return "";}
    fmt(buf,v.x);return buf;
}
static void show_value(Value v,unsigned depth,unsigned *left){
    if(depth>=8||!*left){print("...");return;}
    --*left;
    if(v.type==DICT||v.type==MIXED){
        int dict=v.type==DICT;putc(dict?'{':'[');
        for(unsigned i=0;i<v.size;i++){
            if(i)print(", ");
            if(i>=40||!*left){print("...");break;}
            unsigned k=v.start+i*(1+dict);
            if(dict){show_value(nx.items[k++],depth+1,left);print(": ");}
            show_value(nx.items[k],depth+1,left);
        }
        putc(dict?'}':']');return;
    }
    if(depth&&v.type==TEXT){
        putc('\'');
        for(unsigned i=0;i<v.size&&i<96;i++)putc(strval(v)[i]);
        if(v.size>96)print("...");
        putc('\'');return;
    }
    char buf[40];
    if(v.type==MATRIX){
        putc('[');
        for(unsigned i=0;i<v.rows;i++){
            if(i)print(", ");
            show_value((Value){.type=SERIES,.start=v.start+i*v.cols,.size=v.cols},depth+1,left);
        }
        putc(']');return;
    }
    if(v.type!=SERIES){print(repr(v,buf));return;}
    putc('[');
    for(unsigned i=0;i<v.size;i++){
        if(i)print(", ");
        if(i>=(depth||preview.active?40u:200u)){print("...");break;}
        fmt(buf,data(v)[i]);print(buf);
    }
    putc(']');
}
static void show(Value v){unsigned left=128;show_value(v,0,&left);}
static void chart(const double *a,unsigned n){
    if(n<2)return;
    nx.chart_n=n>CHART?CHART:n;
    for(unsigned i=0;i<nx.chart_n;i++)nx.chart[i]=a[i*(n-1)/(nx.chart_n-1)];
}

/* The scanner never allocates. Lexical spans point into the immutable input
 * during compilation. The executable retains only copied names and values. */
enum {ID=256,REAL,STR,LE,GE,NE,EQ,AND,OR,QUOT,INC,DEC,CONST,LOAD,DEF,SET,NEG,
      MARK,CALL,RET,JMP,JF,JT,LIST,INDEX,PRINT,POP,YES,NO,ASBOOL,GETPROP,SETPROP,METHOD,SELF,PARENT,TRAP,UNTRAP,BIND,UNBIND,RAISE,CHAIN,EMPTYVAL};
typedef struct {const char *s,*begin;unsigned tok,line,depth,n,sid;double x;} Scanner;
static Scanner lex;
static int at(const char *word){
    unsigned i=0;
    while(i<lex.n&&word[i]&&lex.begin[i]==word[i])++i;
    return lex.tok==ID&&i==lex.n&&!word[i];
}
static void scan(void){
    if(nx.err){lex.tok=0;return;}
    const char *p=spaces(lex.s);
    if(*p=='/'&&p[1]=='/'&&(lex.tok==0||lex.tok==';'||lex.tok=='{'||lex.tok=='}'))
        while(*p&&*p!='\n')++p;
    lex.begin=p;lex.n=0;lex.tok=(unsigned char)*p;nx.line=lex.line;
    if(!*p){lex.s=p;return;}
    char c=*p++;
    if(c=='\n'){lex.line++;lex.tok=';';}
    else if(alpha(c)){
        while(alpha(*p)||digit(*p))++p;
        lex.n=p-lex.begin;lex.tok=ID;
        if(lex.n>=sizeof(nx.names[0]))fail("Identifier too long");
        else if(at("and"))lex.tok=AND;
        else if(at("or"))lex.tok=OR;
        else if(at("not"))lex.tok='!';
    }else if(c=='\''||c=='"'){
        lex.tok=STR;lex.sid=nx.nstr;
        while(*p&&*p!=c&&*p!='\n'){
            char t=*p++;
            if(t=='\\'&&*p){t=*p++;if(t=='n')t='\n';else if(t=='t')t='\t';
                else if(t=='r')t='\r';
                else if(t=='u'||t=='U'||t=='x'){
                    unsigned code=0;
                    unsigned digits=t=='u'?4:t=='U'?8:2;
                    for(unsigned j=0;j<digits;j++){
                        int v=hd(*p);if(v<0){fail("Invalid Unicode escape");break;}
                        code=code*16+v;p++;
                    }
                    int bytes=nx_encode(nx.strings+nx.nstr,LEN(nx.strings)-nx.nstr,code);
                    if(!bytes||nx.err){fail("Invalid Unicode escape or text arena full");break;}
                    nx.nstr+=bytes;continue;
                }
            }
            if(nx.nstr+1>=LEN(nx.strings)){fail("Text arena full");break;}
            nx.strings[nx.nstr++]=t;
        }
        if(*p!=c)fail("Unclosed string");else ++p;
        if(nx.nstr<LEN(nx.strings))nx.strings[nx.nstr++]=0;
    }else if(c=='0'&&(*p=='x'||*p=='X')){
        p++;lex.x=0;lex.tok=REAL;
        if(hd(*p)<0)fail("Bad hexadecimal number");
        while(hd(*p)>=0){lex.x=16*lex.x+hd(*p);p++;}
        checked(lex.x);
    }else if(digit(c)||(c=='.'&&digit(*p))){
        double x=0;int expo=0;p--;
        while(digit(*p))x=10*x+(*p++-'0');
        if(*p=='.'){p++;while(digit(*p)){x=10*x+(*p++-'0');--expo;}}
        if(*p=='e'||*p=='E'){
            p++;int neg=*p=='-';if(neg||*p=='+')p++;
            if(!digit(*p))fail("Bad exponent");
            int d=0;while(digit(*p)){if(d<=400)d=d*10+*p-'0';p++;}
            if(d>324)fail("Exponent out of range");
            expo+=neg?-d:d;
        }
        while(expo>0){x*=10;--expo;}
        while(expo<0){x/=10;++expo;}
        lex.tok=REAL;lex.x=checked(x);
    }else if(*p=='='&&(c=='!'||c=='='||c=='<'||c=='>')){
        lex.tok=c=='!'?NE:c=='='?EQ:c=='<'?LE:GE;p++;
    }else if(c==*p&&(c=='+'||c=='-'||c=='&'||c=='|'||c=='/')){
        lex.tok=c=='+'?INC:c=='-'?DEC:c=='&'?AND:c=='|'?OR:QUOT;p++;
    }
    lex.s=p;
}
static int take(unsigned t){if(lex.tok!=t)return 0;scan();return 1;}
static void need(unsigned t){if(!take(t))fail("Unexpected token or missing delimiter");}
static int keyword(const char *s){if(!at(s))return 0;scan();return 1;}
static void skip(void){while(take(';')){}}
static unsigned symbol(void){
    if(lex.tok!=ID||lex.n>=32){fail("Expected name");return 0;}
    char name[32];
    for(unsigned j=0;j<lex.n;j++)name[j]=lex.begin[j];
    name[lex.n]=0;scan();
    for(unsigned i=0;i<nx.ns;i++)if(str_eq(name,nx.names[i]))return i;
    if(nx.ns==SYMBOLS){fail("Too many names");return 0;}
    copy(nx.names[nx.ns],name);return nx.ns++;
}
/* Excerpts are copied at compile time. Edited modules may disappear while paused. */
static unsigned recording;
static const char *mark_text(unsigned marker){
    if(!marker||marker>nx.ni)return "";
    unsigned tag=nx.ins[marker-1].aux;
    return !tag||tag>nx.nmarks?"...":nx.excerpts+nx.text_at[tag-1];
}
static unsigned mark_statement(unsigned line,const char *src);
static unsigned emit(unsigned op,unsigned arg,unsigned aux){
    if(nx.ni>=LEN(nx.ins)){fail("Program too complex");return 0;}
    nx.prefix_cost[nx.ni]=0;
    nx.ins[nx.ni]=(Insn){op,op==MARK?lex.depth:arg,aux,op==MARK?arg:nx.line};
    return nx.ni++;
}
static unsigned mark_statement(unsigned line,const char *src){
    unsigned tag=0;
    if(nx.nmarks<LEN(nx.text_at)&&nx.ntext+201<=LEN(nx.excerpts)){
        char *out=nx.excerpts+nx.ntext;
        nx.text_at[nx.nmarks++]=nx.ntext;tag=nx.nmarks;
        unsigned n=0,quoted=0,escape=0,paren=0,brace=0;
        int control=at("class")||at("if")||at("while")||at("for")||at("try");
        while(*src&&*src!='\n'&&n<200){
            unsigned c=(unsigned char)*src++;
            if(quoted){
                if(escape)escape=0;
                else if(c=='\\')escape=1;
                else if(c==quoted)quoted=0;
            }else if(c=='"'||c=='\'')quoted=c;
            else if(c=='(')paren++;
            else if(c==')'&&paren)paren--;
            else if(!paren&&c=='{'&&!control)brace++;
            else if(!paren&&c=='}'&&brace)brace--;
            else if(!paren&&(c==';'||c=='}'||c=='{'))break;
            out[n++]=c;
        }
        while(n&&out[n-1]==' ')n--;
        out[n]=0;
        while(n&&!nx_utf8(out))out[--n]=0;
        nx.ntext+=n+1;
    }
    return emit(MARK,line,tag);
}
enum {NO_STEP=0x8000};
static void silent_op(unsigned i){
    if(i<nx.ni)nx.ins[i].op|=NO_STEP;
}
/* Lift an expression's tick to its first instruction. A paused callee
   therefore sees the same step number as the tree-walking interpreter. */
static void preordered(unsigned start,unsigned last){
    if(!nx.err&&last<nx.ni&&last>=start){
        silent_op(last);nx.prefix_cost[start]++;
    }
}
static void constant(double v){
    if(nx.nc>=LEN(nx.constants)){fail("Too many constants");return;}
    nx.constants[nx.nc]=v;emit(CONST,nx.nc++,0);
}
static void fix(unsigned pc){nx.ins[pc].arg=nx.ni;}
static int prec(unsigned op){
    switch(op){
    case OR:return 1;
    case AND:return 2;
    case LE:case GE:case EQ:case NE:case '<':case '>':return 3;
    case '+':case '-':return 4;
    case '*':case '/':case QUOT:case '%':return 5;
    default:return 0;
    }
}
static int deeper(void){
    if(nx.err)return 0;
    if(lex.depth>=24){fail("Nesting too deep");return 0;}
    lex.depth++;return 1;
}
static void expr(int p){
    if(!deeper())return;
    unsigned t=lex.tok,first=nx.ni,bool_kind=0;
    if(t==REAL){constant(lex.x);scan();}
    else if(t==STR){emit(STR,lex.sid,0);scan();}
    else if(take('(')){expr(1);need(')');}
    else if(take('-')||take('!')||take('+')){expr(t=='!'?3:6);if(t!='+')preordered(first,emit(t=='-'?NEG:'!',0,0));else if(!nx.err&&first<nx.ni)nx.prefix_cost[first]++;}
    else if(take('[')){
        unsigned n=0;
        if(lex.tok!=']')do{expr(1);n++;}while(take(',')&&lex.tok!=']'&&!nx.err);
        need(']');preordered(first,emit(LIST,n,0));
    }else if(take('{')){
        unsigned n=0;
        if(lex.tok!='}')do{expr(1);need(':');expr(1);n+=2;}while(take(',')&&lex.tok!='}'&&!nx.err);
        need('}');preordered(first,emit(LIST,n,1));
    }else if(keyword("true")||keyword("True"))emit(YES,0,0);
    else if(keyword("false")||keyword("False"))emit(NO,0,0);
    else if(keyword("this"))emit(SELF,0,0);
    else if(keyword("super"))emit(PARENT,0,0);
    else if(t==ID){
        unsigned id=symbol(),n=0;
        if(take('(')){
            if(lex.tok!=')')do{expr(1);n++;}while(take(',')&&!nx.err);
            need(')');preordered(first,emit(CALL,id,n));
        }else emit(LOAD,id,0);
    }else fail("Expected expression");
    while(!nx.err){
        if(take('[')){expr(1);need(']');preordered(first,emit(INDEX,0,0));continue;}
        if(take('.')){
            unsigned id=symbol(),n=0;
            if(nx.names[id][0]=='_')fail("Invalid member name");
            if(take('(')){
                if(lex.tok!=')')do{expr(1);n++;}while(take(',')&&!nx.err);
                need(')');preordered(first,emit(METHOD,id,n));
            }else preordered(first,emit(GETPROP,id,0));
            continue;
        }
        unsigned op=lex.tok;int level=prec(op);
        if(level<p)break;
        scan();
        if(op==AND||op==OR){
            unsigned out=emit(op==AND?JF:JT,0,1);
            if(bool_kind==op)silent_op(out);
            else preordered(first,out);
            bool_kind=op;
            expr(level+1);emit(ASBOOL,0,0);fix(out);
        }else if(level==3){
            /* Each successful link leaves the middle operand for the next
               test. Patch every failure to the first instruction after it. */
            unsigned links=0;
            for(;;){
                expr(level+1);
                if(nx.err||prec(lex.tok)!=3){preordered(first,emit(op,0,0));break;}
                unsigned id=emit(CHAIN,links,op);
                if(nx.err)break;
                links=id+1;op=lex.tok;scan();
            }
            while(links){
                unsigned id=links-1;links=nx.ins[id].arg;fix(id);
            }
        }else{expr(level+1);preordered(first,emit(op,0,0));}
    }
    lex.depth--;
}
static void statements(int nested,int function);
static void block(int func){
    skip();need('{');
    if(!deeper())return;
    statements(1,func);need('}');lex.depth--;
}
static void assign(void){
    int declaration=keyword("let")||keyword("var");
    if(!declaration&&lex.tok==ID&&*spaces(lex.s)=='.'){
        Scanner old=lex;unsigned self=at("this");
        unsigned id=symbol();need('.');unsigned prop=symbol();
        if(take('=')){
            if(nx.names[prop][0]=='_')fail("Invalid member name");
            silent_op(emit(self?SELF:LOAD,id,0));expr(1);emit(SETPROP,prop,0);return;
        }
        lex=old;nx.line=old.line;
    }
    if(declaration||(lex.tok==ID&&*spaces(lex.s)=='='&&spaces(lex.s)[1]!='=')){
        unsigned id=symbol();need('=');expr(1);emit(declaration?DEF:SET,id,0);
    }else if(lex.tok==ID&&((*spaces(lex.s)=='+'&&spaces(lex.s)[1]=='+')||
                            (*spaces(lex.s)=='-'&&spaces(lex.s)[1]=='-'))){
        unsigned id=symbol();int inc=take(INC);if(!inc)need(DEC);
        emit(LOAD,id,0);constant(1);emit(inc?'+':'-',0,0);emit(SET,id,0);
    }else{expr(1);emit(POP,0,0);}
}
#include "nexus_language.inc"
static void statements(int nested,int function){
    skip();
    while(lex.tok&&lex.tok!='}'&&!nx.err){
        unsigned ln=nx.line;
        if(!nested&&keyword("import")){import_source();skip();continue;}
        int exported=!nested&&keyword("export");
        if(!nested&&at("class")){
            mark_statement(ln,lex.begin);scan();
            unsigned id=symbol();if(exported)mark_export(id);
            if(nx.classes[id].defined||nx.functions[id].code)fail("Duplicate class");
            unsigned parent=0;
            if(keyword("extends")){
                parent=symbol()+1;
                if(!nx.classes[parent-1].defined)fail("Unknown parent");
            }
            nx.classes[id]=(Class){parent,1};
            skip();need('{');skip();
            while(!nx.err&&keyword("func")){
                unsigned method=symbol();
                if(nx.names[method][0]=='_')fail("Invalid method");
                for(unsigned j=0;j<nx.nm;j++)
                    if(nx.methods[j].cls==id+1&&nx.methods[j].id==method)fail("Duplicate method");
                if(nx.nm==LEN(nx.methods)){fail("Too many methods");break;}
                Method *m=&nx.methods[nx.nm++];m->cls=id+1;m->id=method;
                compile_function(&m->func);
            }
            need('}');skip();continue;
        }
        if(!nested&&keyword("func")){
            unsigned id=symbol();if(exported)mark_export(id);
            Function *f=&nx.functions[id];
            if(f->code||nx.classes[id].defined)fail("Duplicate function");
            compile_function(f);continue;
        }
        if(exported){fail("Export a class or function");return;}
        if(!nested&&at("module")){mark_statement(ln,lex.begin);scan();symbol();skip();continue;}
        const char *stmt=lex.begin;
        mark_statement(ln,stmt);
        if(keyword("try")){
            unsigned start=emit(TRAP,0,0);
            block(function);skip();emit(UNTRAP,0,0);
            unsigned done=emit(JMP,0,0);fix(start);
            if(!keyword("catch"))fail("Expected catch");
            need('(');unsigned err=symbol();need(')');
            emit(BIND,err,0);block(function);emit(UNBIND,0,0);fix(done);skip();continue;
        }
        if(keyword("if")){
            need('(');expr(1);need(')');unsigned other=emit(JF,0,0);
            block(function);skip();
            if(keyword("else")){
                unsigned end=emit(JMP,0,0);fix(other);block(function);fix(end);skip();
            }else fix(other);
            continue;
        }
        if(at("while")||at("for")){
            int counted=at("for");scan();need('(');
            if(counted){assign();need(';');}
            unsigned start=nx.ni;
            expr(1);
            if(counted&&start+1<nx.ni&&nx.ins[start].op==LOAD){
                unsigned cmp=nx.ins[nx.ni-1].op&~NO_STEP;
                if(cmp=='<'||cmp=='>'||cmp==LE||cmp==GE){silent_op(start);nx.prefix_cost[start]=0;silent_op(nx.ni-1);}
            }
            unsigned end=emit(JF,0,0);
            unsigned update=start;
            if(counted){
                need(';');unsigned jump=emit(JMP,0,0);
                update=nx.ni;assign();
                for(unsigned j=update;j<nx.ni;j++){silent_op(j);nx.prefix_cost[j]=0;}
                emit(JMP,start,0);fix(jump);
            }
            need(')');block(function);emit(JMP,update,0);fix(end);skip();continue;
        }
        if(keyword("print")){need('(');expr(1);need(')');emit(PRINT,0,0);}
        else if(keyword("throw")){
            if(lex.tok==';'||lex.tok=='}'){
                Value v=string("Error",5);emit(STR,v.start,0);
            }else expr(1);
            emit(RAISE,0,0);
        }
        else if(keyword("return")){
            if(!function)fail("Return outside function");
            if(lex.tok==';'||lex.tok=='}')silent_op(emit(EMPTYVAL,0,0));else expr(1);
            emit(RET,0,0);
        }else assign();
        if(lex.tok&&lex.tok!='}'&&lex.tok!=';')fail("Expected ; or line break");
        skip();
    }
}

/* Numeric library. The kernel enables SSE2 and x87 at entry. */
#define PI 3.14159265358979323846
static double root(double a){
    if(a<0){fail("Negative square root");return 0;}
    double b;__asm__("sqrtsd %1,%0":"=x"(b):"x"(a));return b;
}
static double sine(double a){double b;__asm__("fsin":"=t"(b):"0"(a));return b;}
static double cosine(double a){double b;__asm__("fcos":"=t"(b):"0"(a));return b;}
static double angle(double y,double x){
    double b;__asm__("fpatan":"=t"(b):"0"(x),"u"(y):"st(1)");return b;
}
static double ln(double x){
    if(x<=0){fail("Log domain");return 0;}
    double b;__asm__("fyl2x":"=t"(b):"0"(x),"u"(0.6931471805599453):"st(1)");return b;
}
static double exponential(double a){
    if(a>28){fail("Exponential too large");return 0;}
    if(a< -746)return 0;
    double f=a/0.6931471805599453,r;long long power=floor64(f);
    __asm__("f2xm1":"=t"(r):"0"(f-power));
    r+=1;
    while(power<0){r*=.5;power++;}
    while(power>0){r*=2;power--;}
    return r;
}
static int charge(unsigned n){
    if(n>500000-nx.work){fail("Numeric work limit");return 0;}
    nx.work+=n;return 1;
}
typedef struct {double s,err;} Sum;
static double accumulate(Sum *v,double x){
    double r=v->s+x;
    v->err+=mag(v->s)>=mag(x)?(v->s-r)+x:(x-r)+v->s;
    v->s=r;return r+v->err;
}
static double total(const double *a,unsigned n){
    Sum v={0};for(unsigned i=0;i<n;i++)accumulate(&v,a[i]);
    return v.s+v.err;
}
static void sink(double *a,unsigned n,unsigned i){
    while(2*i+1<n){
        unsigned k=2*i+1;if(k+1<n&&a[k+1]>a[k])k++;
        if(a[k]<=a[i])return;
        double t=a[k];a[k]=a[i];a[i]=t;i=k;
    }
}
static void sort(double *a,unsigned n){
    for(unsigned i=n/2;i;i--)sink(a,n,i-1);
    for(unsigned i=n-1;i;i--){double t=a[0];a[0]=a[i];a[i]=t;sink(a,i,0);}
}
#include "nexus_decimal.inc"
#include "nexus_quantum.inc"
#define IS(q) str_eq(name,q)
#include "nexus_science.inc"
static Value stats(const char *name,Value *args,unsigned argc){
    Value z=args[0];
    if(IS("root_find")||IS("evaluate")||IS("integrate")||IS("differentiate"))return numerical(name,args,argc);
    if(IS("quadratic")||IS("cubic"))return fit_curve(IS("quadratic")?2:3,args,argc);
    if(IS("histogram"))return distribution(args,argc);
    if(z.type!=SERIES||!z.size){fail("Need a numeric list");return num(0);}
    unsigned n=z.size;
    if(!charge(n))return num(0);
    double *a=data(z);
    int pair=IS("dot")||IS("corr")||IS("fit");
    if(argc!=(unsigned)(1+(pair||IS("percentile")||IS("moving_mean")))){
        fail("Wrong list argument count");return num(0);
    }
    if(IS("plot")){chart(a,n);return num(n);}
    if(IS("mean"))return num(total(a,n)/n);
    if(IS("sum"))return num(total(a,n));
    if(IS("min")||IS("max")){
        int hi=IS("max");double x=a[0];for(unsigned i=1;i<n;i++)if(hi?a[i]>x:a[i]<x)x=a[i];
        return num(x);
    }
    if(pair){
        if(args[1].type!=SERIES||args[1].size!=n){fail("Unequal lists");return num(0);}
        double *b=data(args[1]);Sum s={0};
        if(IS("dot")){
            for(unsigned i=0;i<n;i++)accumulate(&s,a[i]*b[i]);
            return num(s.s+s.err);
        }
        double x=total(a,n)/n,y=total(b,n)/n,xx=0,xy=0,yy=0;
        for(unsigned i=0;i<n;i++){
            double u=a[i]-x,v=b[i]-y;xx+=u*u;yy+=v*v;xy+=u*v;
        }
        if(!xx||!yy){fail("Constant series");return num(0);}
        double r=xy/root(xx*yy);
        if(IS("corr"))return num(r);
        Value v=series(3);
        if(!nx.err){data(v)[0]=checked(xy/xx);data(v)[1]=checked(y-x*xy/xx);data(v)[2]=r*r;}
        return v;
    }
    if(IS("variance")||IS("stdev")||IS("pstdev")){
        unsigned d=n-(!IS("pstdev"));if(!d){fail("Need two samples");return num(0);}
        Sum squares={0};double m=total(a,n)/n;
        for(unsigned i=0;i<n;i++)accumulate(&squares,(a[i]-m)*(a[i]-m));
        double v=(squares.s+squares.err)/d;return num(IS("variance")?v:root(v));
    }
    if(IS("diff")||IS("cumsum")||IS("moving_mean")){
        int diff=IS("diff"),window=argc==2?whole(args[1],1,n):0;
        Value r=series(diff?n-1:window?n+1-window:n);if(nx.err)return num(0);
        Sum s={0};
        for(unsigned i=0;i<n;i++){
            if(diff){if(i)data(r)[i-1]=checked(a[i]-a[i-1]);continue;}
            if(window&&i>=(unsigned)window)accumulate(&s,-a[i-window]);
            double v=accumulate(&s,a[i]);
            if(!window)data(r)[i]=checked(v);
            else if(i+1>=(unsigned)window)data(r)[i+1-window]=checked(v/window);
        }
        return r;
    }
    if(IS("sorted")||IS("median")||IS("percentile")){
        if(!charge(n*14))return num(0);
        Value sorted=series(n);if(nx.err)return num(0);
        double *b=data(sorted);
        for(unsigned i=0;i<n;i++)b[i]=a[i];
        sort(b,n);if(IS("sorted"))return sorted;
        double p=argc==2?scalar(args[1]):50;
        if(p<0||p>100){fail("Percentile from 0 to 100");return num(0);}
        double f=(n-1)*p/100;
        unsigned i=(unsigned)f;
        nx.np-=n;
        return num(i+1<n?b[i]+(f-i)*(b[i+1]-b[i]):b[n-1]);
    }
    fail("Unknown list function");return num(0);
}
static Value builtin(const char *name,Value *a,unsigned n){
    if(IS("decimal_add")||IS("decimal_sub")||IS("decimal_mul")||IS("decimal_div")||IS("decimal_sqrt"))
        return decimal_fn(name,a,n);
    if(IS("quantum")&&n==2&&a[1].type==TEXT)
        return circuit(whole(a[0],1,5),strval(a[1]));
    if(n==1&&IS("wait_ms")){
        int ms=whole(a[0],0,1000);
        if(!nx.err&&ms){
            nx.wake=nx_clock+(ms+9)/10;
            nx.delay=1;
        }
        return num(ms);
    }
    if(n==1&&IS("len")&&a[0].type==MATRIX)return num(a[0].rows);
    if(n&&a[0].type==MATRIX)return matrix_fn(name,a,n);
    if(IS("grover"))return grover(a,n);
    if(IS("ode")||IS("oscillator")||IS("pendulum")||IS("flight")||IS("projectile"))return simulation(name,a,n);
    if(!n&&IS("pi"))return num(PI);
    if(n==1&&IS("len")&&a[0].type==TEXT)return num(charge(a[0].size)?nx_chars(strval(a[0])):0);
    if(n==1&&IS("len")&&(a[0].type==SERIES||a[0].type==DICT||a[0].type==MIXED))return num(a[0].size);
    if(IS("sum")&&(n==1||n==2)&&a[0].type==SERIES){
        Sum sum={.s=n==2?scalar(a[1]):0};
        if(!charge(a[0].size)||nx.err)return num(0);
        for(unsigned i=0;i<a[0].size;i++)accumulate(&sum,data(a[0])[i]);
        return num(sum.s+sum.err);
    }
    if(n&&a[0].type==SERIES)return stats(name,a,n);
    if((IS("cell")&&n==2)||(IS("paint")&&n==3)){
        unsigned app=whole(a[0],0,2),idx=whole(a[1],0,32767);
        unsigned word=n==3?whole(a[2],0,0xffffff):0;
        if(nx.err)return num(0);
        if(n==3&&charge(8000))lattice_edit(app,idx,word);
        return num(lattice_cell(app,idx));
    }
    if(IS("range")&&n>=1&&n<=3){
        int i=n==1?0:whole(a[0],-1000000000,1000000000);
        int stop=whole(a[n==1?0:1],-1000000000,1000000000);
        int step=n==3?whole(a[2],-1000000000,1000000000):1;
        if(!step){fail("Zero step");return num(0);}
        int size=((stop>i&&step>0)||(stop<i&&step<0))?(stop-i-(step>0?1:-1))/step+1:0;
        Value r=series(size);if(nx.err)return num(0);
        for(int j=0;j<size;j++,i+=step)data(r)[j]=i;
        return r;
    }
    if(IS("linspace")&&n==3){
        int count=whole(a[2],2,10000);
        double x=scalar(a[0]),y=scalar(a[1]);
        Value r=series(count);if(nx.err)return num(0);
        for(int j=0;j<count;j++)data(r)[j]=j==count-1?y:x+(y-x)*j/(count-1);
        return r;
    }
    if((IS("min")||IS("max"))&&n>=2){
        double x=scalar(a[0]);int hi=IS("max");
        for(unsigned i=1;i<n;i++){double y=scalar(a[i]);if(hi?y>x:y<x)x=y;}
        return num(x);
    }
    double x=n?scalar(a[0]):0,y=n>1?scalar(a[1]):0;
    if(IS("round")&&(n==1||n==2)){
        int p=n==1?0:whole(a[1],-6,6);double factor=1;
        while(p>0){factor*=10;p--;}while(p<0){factor/=10;p++;}
        return num(rounded(x*factor)/factor);
    }
    if(IS("log")&&(n==1||n==2)){
        if(n==2&&y==1){fail("Base cannot be 1");return num(0);}
        return num(ln(x)/(n==2?ln(y):1));
    }
    if(n==2&&IS("hypot"))return num(root(x*x+y*y));
    if(n==2&&IS("atan2"))return num(angle(x,y));
    if(n==1){
        if(IS("abs"))return num(mag(x));
        if(IS("sqrt"))return num(root(x));
        if(IS("exp"))return num(exponential(x));
        if(IS("log10"))return num(ln(x)/ln(10));
        if(IS("sin"))return num(sine(x));
        if(IS("cos"))return num(cosine(x));
        if(IS("tan"))return num(sine(x)/cosine(x));
        if(IS("asin"))return num(angle(x,root(1-x*x)));
        if(IS("acos"))return num(angle(root(1-x*x),x));
        if(IS("atan"))return num(angle(x,1));
        if(IS("degrees"))return num(x*180/PI);
        if(IS("radians"))return num(x*PI/180);
        if(IS("floor"))return num(floor64(x));
        if(IS("ceil"))return num(-floor64(-x));
    }
    fail("Unknown function or wrong arity");return num(0);
}
#undef IS
static Value binary(unsigned op,Value a,Value b){
    if(op==INDEX){
        if(a.type==DICT){
            int index=nx_dict_index(a,b);
            if(index>=0)return nx.items[index];
            return bad("Unknown dictionary key");
        }
        if(a.type==TEXT){
            if(!charge(a.size))return num(0);
            const char *s=strval(a);int size=nx_chars(s);
            int i=whole(b,-size,size-1);
            if(nx.err)return num(0);
            if(i<0)i+=size;
            unsigned pos=0;while(i-->0)pos=char_next(s,pos);
            return string(s+pos,char_next(s,pos)-pos);
        }
        if(!nx_sequence(a)||!nx_extent(a))return bad("Not indexable");
        int n=nx_extent(a),i=whole(b,-n,n-1);if(i<0)i+=n;
        return nx.err?num(0):nx_at(a,i);
    }
    if(prec(op)==3){
        int c=nx_compare(a,b,op!=EQ&&op!=NE,0);
        return boolean(op==EQ?c==0:op==NE?c!=0:op==LE?c<=0:op==GE?c>=0:op=='<'?c<0:c>0);
    }
    if(op=='+'&&a.type==SERIES&&b.type==SERIES){
        Value out=series(a.size+b.size);if(nx.err)return num(0);
        for(unsigned i=0;i<a.size;i++)data(out)[i]=data(a)[i];
        for(unsigned i=0;i<b.size;i++)data(out)[i+a.size]=data(b)[i];
        return out;
    }
    if(op=='+'&&nx_sequence(a)&&nx_sequence(b))return mixed_join(a,b,1,0);
    if(op=='*'&&(a.type==TEXT||b.type==TEXT||nx_sequence(a)||nx_sequence(b))){
        if(a.type==NUMBER){Value tmp=b;b=a;a=tmp;}
        int k=whole(b,-10000,10000);if(k<0)k=0;
        if(nx.err)return num(0);
        if(a.type==MIXED||a.type==MATRIX)return mixed_join(a,b,k,1);
        unsigned len=(unsigned)k*a.size;
        if(nx.err||(a.type==TEXT?nx_chars(strval(a))*(unsigned)k:len)>10000)return bad("Sequence too long");
        if(a.type==SERIES){
            Value out=series(len);if(nx.err)return num(0);
            for(unsigned i=0;i<len;i++)data(out)[i]=data(a)[i%a.size];
            return out;
        }
        if(a.type!=TEXT||len+1>LEN(nx.strings)-nx.nstr||!charge(len))return bad("Text arena full");
        Value out={.type=TEXT,.size=len,.start=nx.nstr};
        for(unsigned i=0;i<len;i++)nx.strings[nx.nstr++]=strval(a)[i%a.size];
        nx.strings[nx.nstr++]=0;return out;
    }
    if(op=='+'&&(a.type==TEXT||b.type==TEXT))return nx_join_text(a,b);
    double x=scalar(a),y=scalar(b);
    if(nx.err)return num(0);
    switch(op){
        case '+':return num(x+y);case '-':return num(x-y);case '*':return num(x*y);
        default:break;
    }
    if(!y){fail("Division by zero");return num(0);}
    double q=checked(x/y);
    if(op=='/')return num(q);
    if(op==QUOT)return num(floor64(q));
    if(op=='%')return num(x-y*floor64(q));
    fail("Unknown operator");return num(0);
}

/* VM state remains in BSS while paused. A program never uses the kernel call
 * stack for HexLang function calls and cannot address native memory. */
static void push(Value v){
    if(nx.sp==STACK){fail("Value stack full");return;}
    nx.stack[nx.sp++]=v;
}
static Value pop(void){
    if(!nx.sp){fail("Missing operand");return num(0);}
    return nx.stack[--nx.sp];
}
static unsigned base(void){return nx.nf?nx.callers[nx.nf-1].vars:0;}
static Variable *lookup(unsigned id,int create){
    for(unsigned i=base();i<nx.nv;i++)if(nx.vars[i].id==id)return &nx.vars[i];
    if(!create)fail("Undefined variable");
    else if(nx.nv==LEN(nx.vars))fail("Variables full");
    else{nx.vars[nx.nv].id=id;return &nx.vars[nx.nv++];}
    return 0;
}
#include "nexus_methods.inc"
static void position(void){
    print("Line ");print_num(nx.line);print("  steps ");print_num(nx.steps);
    print("  scope ");print_num(nx.nf);print("  debug ");print_num(nx.debug_steps);putc('\n');
}
static int breakpoint(unsigned);
static int statement_stop(Insn);
static void live_remember12(void);
static void update_execution(int stopped);
/* V12 debug step numbers count statements and expression nodes. Bytecode
   stack management and generated for-loop updates are not source nodes. */
static unsigned debug_cost(Insn k){
    if(k.op&NO_STEP)return 0;
    switch(k.op){
    case JF:case JT:return !!k.aux;
    case SET:case DEF:case PRINT:case POP:case JMP:case ASBOOL:case SETPROP:
    case CHAIN:case PARENT:case TRAP:case UNTRAP:case BIND:case UNBIND:case RAISE:case RET:return 0;
    default:return 1;
    }
}
static void execute(int stepping){
    nx.held=0;
    int advanced=nx.running;frame_skip=0;
    unsigned slice=nx.steps+256;
    if(!nx_async){
        nx.step_mode=stepping;
        nx.step_depth=stepping==3?nx.nf:nx.depth;
    }
    nx.running=1;
    while(nx.ip<nx.ni&&!nx.err){
        if(nx.delay||(nx_async&&nx.steps>=slice))return;
        if(++nx.steps>LIMIT){fail("Instruction limit");break;}
        Insn k=nx.ins[nx.ip++];
        nx.debug_steps+=nx.prefix_cost[nx.ip-1]+debug_cost(k);k.op&=~NO_STEP;
        if(k.op==MARK){
            nx.line=k.line;nx.mark=nx.ip;
            nx.depth=k.arg+(nx.nf?nx.callers[nx.nf-1].depth:0);
            nx.trace[nx.traced++%LEN(nx.trace)]=nx.line;
            if(current==&interactive&&(statement_stop(k)||(run_until>0&&(unsigned)run_until==nx.line)||breakpoint(nx.line)||(nx.step_mode==4||(advanced&&(nx.step_mode==1||(nx.step_mode==2&&nx.depth<=nx.step_depth)||(nx.step_mode==3&&nx.nf<nx.step_depth)))))){
                run_until=0;nx.held=1;nx.step_mode=0;if(nx.debug_active)live_remember12();nx.capture=0;position();nx.capture=1;return;
            }
            advanced=1;continue;
        }
        Value a,b;Variable *var;
        switch(k.op){
        case EMPTYVAL:push((Value){.type=NX_NONE});break;
        case CONST:push(num(nx.constants[k.arg]));break;
        case YES:case NO:push(boolean(k.op==YES));break;
        case STR:push((Value){.type=TEXT,.start=k.arg,.size=length(nx.strings+k.arg)});break;
        case LOAD:
            var=lookup(k.arg,0);if(var)push(var->v);break;
        case SET:case DEF:
            var=lookup(k.arg,k.op==DEF);if(var){
                var->v=pop();
                if(var->v.type==SERIES)chart(data(var->v),var->v.size);
            }break;
        case PRINT:
            a=pop();
            if(++nx.output>500||(a.type==TEXT&&a.size>10000&&nx_chars(strval(a))>10000)){fail("Output limit");break;}
            if(a.type==SERIES)chart(data(a),a.size);
            show(a);putc('\n');break;
        case POP:pop();break;
        case NEG:push(num(-scalar(pop())));break;
        case '!':push(boolean(!truth(pop())));break;
        case ASBOOL:push(boolean(truth(pop())));break;
        case LIST:
            if(k.arg>nx.sp){fail("Missing list element");break;}
            nx.sp-=k.arg;a=k.aux?container(nx.stack+nx.sp,k.arg,DICT):literal(nx.stack+nx.sp,k.arg);if(!nx.err)push(a);break;
        case CHAIN:
            b=pop();a=pop();
            if(truth(binary(k.aux,a,b)))push(b);
            else{push(boolean(0));nx.ip=k.arg;}
            break;
        case JMP:nx.ip=k.arg;break;
        case JF:case JT:
            if(truth(pop())==(k.op==JT)){nx.ip=k.arg;if(k.aux)push(boolean(k.op==JT));}
            break;
        case CALL:call(k.arg,k.aux);break;
        case SELF:case PARENT:{
            if(!nx.nf||!nx.callers[nx.nf-1].object){fail("Expected method context");break;}
            Frame *f=&nx.callers[nx.nf-1];
            if(k.op==PARENT&&!nx.classes[f->owner-1].parent){fail("No parent class");break;}
            push((Value){.type=k.op==PARENT?SUPER:OBJECT,.start=f->object,
                         .size=k.op==PARENT?nx.classes[f->owner-1].parent:0});break;
        }
        case GETPROP:
            a=pop();{Field *prop=member(a,k.arg,0);if(prop)push(prop->value);}break;
        case SETPROP:
            b=pop();a=pop();{Field *prop=member(a,k.arg,1);if(prop)prop->value=b;}break;
        case METHOD:send_method(k.arg,k.aux);break;
        case TRAP:
            if(nx.nh==LEN(nx.traps))fail("Exception nesting limit");
            else nx.traps[nx.nh++]=(Handler){nx.nf,k.arg,nx.sp,nx.nb};
            break;
        case UNTRAP:if(nx.nh)nx.nh--;else fail("Bad catch");break;
        case BIND:bind_exception(k.arg);break;
        case UNBIND:unbind();break;
        case RAISE:nx.thrown=pop();nx.throwing=1;fail("Uncaught throw");break;
        case RET:{
            if(!nx.nf){fail("Bad return");break;}
            a=pop();
            unsigned begin=base();nx.nlast=0;
            for(unsigned i=begin;i<nx.nv&&nx.nlast<LEN(nx.last);i++)
                nx.last[nx.nlast++]=nx.vars[i];
            Frame caller=nx.callers[--nx.nf];
            nx.scope_mark=nx.mark;
            nx.scope_name=caller.constructor?0:nx.ins[caller.code-1].arg+1;
            nx.scope_class=caller.owner;
            nx.depth=caller.depth;nx.mark=caller.mark;
            if(nx.mark)nx.line=nx.ins[nx.mark-1].line;
            nx.nh=caller.handlers;nx.nb=caller.bindings;
            if(caller.constructor)a=(Value){.type=OBJECT,.start=caller.object};
            nx.ip=caller.code;nx.nv=caller.vars;nx.sp=caller.top;push(a);break;
        }
        default:b=pop();a=pop();push(binary(k.op,a,b));break;
        }
        if(nx.printed>500000){fail("Output character limit");break;}
        if(nx.err&&nx.nh)rescue();
        if(nx.delay&&!nx.err)return;
    }
    nx.ended=nx_clock;nx.running=nx.step_mode=0;
    if(nx.err&&nx.throwing){show(nx.thrown);putc('\n');}
    if(nx.err)report();
    else if(!nx.output){print("Done  ");position();}
}
static int compile(const char *s){
    if(current==&interactive){
        if(nx.running)update_execution(1);
    }
    nx.ntext=nx.nmarks=nx.mark=nx.depth=nx.step_mode=nx.step_depth=0;
    nx.scope_mark=nx.scope_name=nx.scope_class=nx.stopped=nx.debug_active=0;
    nx.began=nx.ended=nx_clock;
    nx.printed=nx.debug_steps=0;
    nx.ns=nx.ni=nx.nstr=nx.nc=nx.steps=nx.nf=nx.ip=nx.sp=nx.np=nx.nv=nx.nlast=nx.output=nx.work=nx.running=0;
    nx.err=0;
    nx.nitems=nx.detached=nx.delay=nx.traced=nx.nm=nx.no=nx.nh=nx.nb=nx.nfields=nx.throwing=0;
    for(unsigned i=0;i<SYMBOLS;i++){nx.functions[i].code=0;nx.classes[i].defined=0;}
    reset_imports();
    lex.s=s;lex.line=1;lex.tok=0;lex.depth=0;
    scan();statements(0,0);
    if(lex.tok)fail("Unexpected brace");
    if(nx.err){report();return 0;}
    return 1;
}
static void record_execution(const char *s);
static void resume_execution(int step){
    nx.capture=1;execute(step);nx.capture=0;
    if(current==&interactive)update_execution(0);
}
static unsigned editor_run;
static void run(const char *s,int step){
    if(nx.running){update_execution(1);nx.running=0;}
    recording=step==-1;editor_run=s==nx.source;
    nx.capture=1;nx.used=nx.overflow=0;nx.log[0]=0;
    int built=compile(s);nx.debug_active=step==4;
    if(built)execute(recording?0:step);
    nx.capture=0;
    record_execution(s);
    if(nx.running&&nx.delay)print("Waiting. Use result for output.\n");
}
static void inspect(void){
    unsigned start=base();Variable *v=nx.vars+start;unsigned n=nx.nv-start;
    if(!n&&!nx.running&&nx.nlast){print("Last function locals\n");v=nx.last;n=nx.nlast;}
    if(!n){print("No variables. Try run.\n");return;}
    for(unsigned i=0;i<n;i++){
        print(nx.names[v[i].id]);print(" = ");show(v[i].v);putc('\n');
    }
}
static const char *prefix(const char *s,const char *cmd){
    while(*cmd&&*s==*cmd){cmd++;s++;}
    return !*cmd&&(!*s||*s==' ')?spaces(s):0;
}
static int parse_num(const char **s){
    const char *p=*s;int value=0;if(!digit(*p))return -1;
    while(digit(*p)){value=10*value+*p++-'0';if(value>200000)return -1;}
    if(*p&&*p!=' ')return -1;
    *s=spaces(p);return value;
}
static void source_changed(void);
static void edited(void){
    source_changed();
    if(nx.running)update_execution(1);
    recording=0;
    run_until=0;frame_skip=0;
    nx.nv=nx.nf=nx.nlast=nx.steps=nx.running=nx.delay=0;
    nx.detached=nx.debug_active=nx.mark=nx.scope_mark=nx.stopped=nx.held=nx.debug_steps=0;nx.err=0;
    print_num(length(nx.source));print(" bytes in editor\n");
}
static void edit(const char *arg,int mode){
    unsigned start=0,end=0,n=length(nx.source);
    if(mode){
        int line=parse_num(&arg);
        if(line<=0||(mode==2&&*arg)){print("Use edit N text or del N\n");return;}
        while(line>1&&nx.source[start])if(nx.source[start++]=='\n')--line;
        if(line!=1||!nx.source[start]){print("No such line\n");return;}
        end=start;while(nx.source[end]&&nx.source[end]!='\n')end++;
        if(mode==2&&nx.source[end])end++;
    }else start=end=n;
    unsigned extra=(!mode&&n&&nx.source[n-1]!='\n');
    if(n-(end-start)+length(arg)+extra>=NX_MAX_SOURCE){print("Editor full\n");return;}
    for(unsigned i=0;i<start;i++)nx_scratch[i]=nx.source[i];
    if(extra)nx_scratch[start++]='\n';
    copy(nx_scratch+start,arg);copy(nx_scratch+start+length(arg),nx.source+end);
    copy(nx.source,nx_scratch);edited();
}
static void source(void){
    const char *p=nx.source;unsigned n=1;
    while(*p){
        print_num(n++);print("  ");
        unsigned cols=0;
        while(*p&&*p!='\n'){
            if(cols++<160)putc(*p);
            p++;
        }
        if(cols>160)print("...");
        if(n>100&&*p){print("\nUse screen editor LINE to navigate\n");return;}
        if(*p)p++;
        putc('\n');
    }
    if(n==1)print("Empty. Use add <line>.\n");
}
static void file(const char *name,int write){
    if(!ram_path(name)){print("Choose a file such as wave.hex\n");return;}
    int i=ram_index(name);
    if(write&&i>=0){print("Exists. Save under a new name.\n");return;}
    if(write&&length(nx.source)>=MC_DATA){
        if(mc_blob_write(name,(uint8_t*)nx.source,length(nx.source))<0)print("Check file name or free space\n");
        else print("Multipart source saved. Use !save for disk.\n");
        return;
    }
    if(!write&&i>=0&&ramfiles[i].binary){
        int size=mc_blob_read(name,(uint8_t*)nx_scratch,NX_MAX_SOURCE-1);
        if(size<0){print("Expected up to 200000 source bytes\n");return;}
        for(int j=0;j<size;j++){
            unsigned char c=nx_scratch[j];
            if(c<32&&c!='\n'&&c!='\r'&&c!='\t'){print("Expected source text\n");return;}
        }
        nx_scratch[size]=0;copy(nx.source,nx_scratch);edited();return;
    }
    if(write){ram_touch(name);i=ram_index(name);if(i<0)return;}
    if(i<0||ramfiles[i].binary||ramfiles[i].length>=MC_DATA){print("Expected text file\n");return;}
    if(write){
        copy(ramfiles[i].data,nx.source);ramfiles[i].length=length(nx.source);
        print("Saved in RAM. Use system save for disk.\n");
    }else{
        unsigned n=ramfiles[i].length;
        for(unsigned j=0;j<n;j++){
            unsigned char c=ramfiles[i].data[j];
            if((c<32&&c!='\r'&&c!='\t'&&c!='\n')||c>126){print("Only ASCII text supported\n");return;}
        }
        for(unsigned j=0;j<n;j++)nx.source[j]=ramfiles[i].data[j];
        nx.source[n]=0;edited();
    }
}
static void init(void){
    if(nx.started)return;
    nx.started=1;copy(nx.source,starter);
    const double v[]={2,5,3,6,5,8,6,9};chart(v,LEN(v));
}
#include "nexus_jobs.inc"
#include "nexus_workspace.inc"
#include "nexus_tools.inc"
#include "nexus_json.inc"
#include "nexus_archive.inc"
#include "nexus_debug.inc"
#include "nexus_plans.inc"
#include "nexus_recovery.inc"
#include "nexus_vault.inc"
void nexus_cmd(const char *line){APP11_VOID(A_NEXUS) 
    init();
    line=spaces(line);const char *a;
    if(settings_command12(line)||live12_command(line)||job_command(line)||workspace_command(line)||editor_command(line)||vault_command(line)||tool_command(line)||archive_command(line)||debug_command(line)||chat_command(line)||plan_command(line)||recovery_command(line))return;
    if(!*line||str_eq(line,"status")||str_eq(line,"version")){
        print("HEX Nexus X 12 / MC-8 native\n");
        print_num(length(nx.source));print(" bytes  ");print_num(nx.chart_n);print(" plotted\n");
        if(nx.running)position();else print("Run the signal demo or type help.\n");
    }else if(str_eq(line,"help")){
        print("run [source]   eval expr   code\n");
        print("new   add line   edit N text   del N\n");
        print("check   break N   step   resume   vars\nlive start   live help   observe   prefs\n");
        print("files   save name   load name   demo\n");
        print("plot expr   functions   stop   jobs\nworkspace    tabs   science   plugins\n");
        print("archive  library  breaks  watch  screen\nchat  assistant review  plan  persist\ninspect  frame  recovery  dataset\nblocks   record   replay   breakstep\nsymbols  jump  lab  console\neditor on   vault   editor help\n");
    }else if(str_eq(line,"functions")){
        print("sum mean median percentile stdev\n");
        print("pstdev variance sorted diff cumsum\n");
        print("moving_mean dot range linspace plot\n");
        print("fit corr len min max abs round sqrt\n");
        print("exp log log10 floor ceil hypot pi\n");
        print("sin cos tan asin acos atan atan2\n");
        print("degrees radians cell paint quantum\n");
        print("decimal_add decimal_sub decimal_mul\n");
        print("decimal_div decimal_sqrt\n");
    }else if(str_eq(line,"code")||str_eq(line,"list"))source();
    else if(str_eq(line,"new")){nx.source[0]=0;edited();}
    else if(str_eq(line,"demo"))run(starter,0);
    else if(str_eq(line,"starter")){copy(nx.source,starter);edited();}
    else if((a=prefix(line,"add")))edit(a,0);
    else if((a=prefix(line,"edit")))edit(a,1);
    else if((a=prefix(line,"del")))edit(a,2);
    else if((a=prefix(line,"save")))file(a,1);
    else if((a=prefix(line,"load")))file(a,0);
    else if((a=prefix(line,"cat")))ram_cat(a);
    else if(str_eq(line,"files"))ram_list();
    else if(str_eq(line,"vars"))inspect();
    else if(str_eq(line,"stop")){if(nx.running){update_execution(1);nx.stopped=1;nx.ended=nx_clock;}recording=run_until=0;nx.running=nx.delay=nx.detached=0;print("Stopped\n");}
    else if(str_eq(line,"step")||str_eq(line,"over")||str_eq(line,"out")||str_eq(line,"resume")){
        int step=str_eq(line,"step")?1:str_eq(line,"over")?2:str_eq(line,"out")?3:0;
        if(nx.running){
            if(nx.delay||nx.detached){print("Waiting. Use result or stop.\n");return;}
            resume_execution(step);
        }else if(step)run(nx.source,step);
        else print("Use step first\n");
    }
    else if(str_eq(line,"check")){if(compile(nx.source)){print_num(nx.ni);print(" instructions compiled\n");}}
    else if((a=prefix(line,"run")))run(*a?a:nx.source,0);
    else if((a=prefix(line,"eval"))||(a=prefix(line,"plot"))){
        if(length(a)>MC_DATA-10){print("Expression too long\n");return;}
        copy(nx_scratch,line[0]=='p'?"plot(":"print(");
        copy(nx_scratch+length(nx_scratch),a);
        copy(nx_scratch+length(nx_scratch),");");
        run(nx_scratch,0);
    }else run(line,0);
}

static void segment(int x,int y,int u,int v,uint32_t color){
    int dx=u-x,dy=v>=y?y-v:v-y,sy=y<v?1:-1,err=dx+dy;
    for(;;){
        rect(x,y,1,1,color);if(x==u&&y==v)return;
        int next=2*err;
        if(next>=dy){err+=dy;x++;}
        if(next<=dx){err+=dx;y+=sy;}
    }
}
void nexus_plot(int x,int y,int w,int h){APP11_VOID(A_NEXUS) 
    if(w<12||h<12)return;
    if(debug_draw(x,y,w,h))return;
    rect(x,y,w,h,0x0b1d31);
    for(int i=1;i<5;i++)rect(x,y+h*i/5,w,1,0x193452);
    for(int i=1;i<8;i++)rect(x+w*i/8,y,1,h,0x193452);
    static const double defaults[]={2,5,3,6,5,8,6,9};
    const double *a=nx.chart_n?nx.chart:defaults;
    int n=nx.chart_n?nx.chart_n:8;
    double lo=a[0],hi=a[0];
    for(int i=1;i<n;i++){if(a[i]<lo)lo=a[i];if(a[i]>hi)hi=a[i];}
    int lx=x,ly=y,columns=n>w-8?w-8:n;
    for(int i=0;i<columns;i++){
        int first=i*n/columns,last=(i+1)*n/columns;
        int p=x+4+i*(w-9)/(columns-1);
        double a0=a[first],a1=a[first];
        for(int j=first+1;j<last;j++){if(a[j]<a0)a0=a[j];if(a[j]>a1)a1=a[j];}
        int q=y+(hi==lo?h/2:4+(int)(((hi-a1)/(hi-lo))*(h-9)));
        int bottom=y+(hi==lo?h/2:4+(int)(((hi-a0)/(hi-lo))*(h-9)));
        if(chart_style==1)rect(p,q,1,y+h-3-q,0x71dbff);
        else if(chart_style==2)rect(p-1,q-1,3,3,0xffc77a);
        else{
            if(i)segment(lx,ly,p,q,0x71dbff);
            if(n<=w/6)rect(p-1,q-1,3,3,0xf8bd65);
        }
        if(bottom>q)rect(p,q,1,bottom-q+1,0x8cd1df);
        lx=p;ly=bottom;
    }
    if(chart_point&&chart_point<=(unsigned)n&&w>=110&&h>=40){
        unsigned i=chart_point-1;char buf[40];
        int p=x+4+i*(w-9)/(n-1);
        rect(p,y+3,1,h-6,0xffbf61);rect(x+2,y+2,w-4,13,0x153453);
        native_num(x+6,y+5,i,1,0xffbf61);fmt(buf,a[i]);nx_label(x+44,y+5,w-50,buf,0xf4fbff);
    }
}

/* Exchange updates the graph without running source or clearing a draft. */
void nexus_series(const double *values,unsigned count){APP11_VOID(A_NEXUS) 
    init();
    chart(values,count);
}
