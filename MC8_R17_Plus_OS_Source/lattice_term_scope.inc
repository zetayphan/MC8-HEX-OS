/* One bounded arena per language frame. Scalars need no list space.
   Arrays are packed in slot order so replacing a list reclaims its storage.
   Arena offsets are serialized, never pointers into another session. */
enum { TP_LINES=500, TP_VARS=2048, TP_ARRAY=256, TP_CALLS=16, TP_SRC=32769,
       TP_DEPTH=25, TP_NAMES=131072, TP_FUNCTIONS=131073, TP_ARRAY_POOL=4096 };
typedef struct {TInt v[TP_ARRAY];int len;} TVal;
typedef struct {unsigned name,offset;int len;TInt scalar;} TSlot;
typedef struct {
    TSlot slot[TP_VARS];unsigned n,names,used;
    char strings[TP_NAMES];
    TInt words[TP_ARRAY_POOL];
} TScope;
typedef struct {TScope scope;char funcs[TP_FUNCTIONS];unsigned nf;} TEnv;
static TEnv tp_env;
typedef struct {unsigned pos,end,jump,back,count,line;int kind;} TRow;
typedef struct {
    const char *src;TRow rows[TP_LINES];unsigned count;
    char text[8192],name[257],temp[257],index[513];Args args;TVal work[4];
} TCode;
static TCode tp_codes[TP_CALLS+1];
static TScope tp_local[TP_CALLS];
static TVal tp_scratch[TP_DEPTH+1],tp_params[TP_DEPTH+1][16];
static char tp_ident[TP_DEPTH+1][257];
static unsigned tp_calls,tp_quota,tp_fault,tp_cost;
static int tp_program_ok;
static int execute(unsigned a,char **v,unsigned n);
static void tp_reset_vars(void){memset(&tp_env,0,sizeof tp_env);}
static void tp_start(void){tp_calls=tp_fault=0;tp_quota=2000;tp_cost=50000;}
static void tp_int(TVal *v,unsigned x){v->len=-1;v->v[0]=(TInt){.w={x}};}
static void tp_showval(const TVal *v){
    if(v->len>=0){
        putc('[');
        for(int i=0;i<v->len;i++){if(i)print(", ");ti_decimal(&v->v[i]);}
        putc(']');
    }else{ti_decimal(v->v);ti_hex(v->v);}
    nl();
}
static TScope *tp_scope(void){return tp_calls?tp_local+tp_calls-1:&tp_env.scope;}
static void tp_empty(TScope *f){f->n=f->names=f->used=0;}
static TSlot *tp_slot(TScope *f,const char *name,int create){
    for(unsigned i=0;i<f->n;i++)if(str_eq(name,f->strings+f->slot[i].name))return f->slot+i;
    if(!create||f->n==TP_VARS)return 0;
    unsigned n=0;while(name[n])n++;
    if(!n||n>256||n+1>TP_NAMES-f->names)return 0;
    TSlot *s=&f->slot[f->n++];
    *s=(TSlot){.name=f->names,.offset=f->used,.len=-1};
    memcpy(f->strings+f->names,name,n+1);f->names+=n+1;
    return s;
}
static void tp_fetch(TScope *f,TSlot *s,TVal *dest){
    dest->len=s->len;
    if(s->len<0)dest->v[0]=s->scalar;
    else if(s->len)memcpy(dest->v,f->words+s->offset,s->len*sizeof(TInt));
}
static int tp_get(const char *name,TVal *dest){
    TScope *f=tp_scope();TSlot *s=tp_slot(f,name,0);
    if(!s&&tp_calls){f=&tp_env.scope;s=tp_slot(f,name,0);}
    if(!s)return 0;
    tp_fetch(f,s,dest);return 1;
}
static int tp_set(TScope *f,const char *name,const TVal *v){
    TSlot *s=tp_slot(f,name,0);
    int prior=s&&s->len>0?s->len:0;
    int delta=(v->len>0?v->len:0)-prior;
    if((int)f->used+delta>TP_ARRAY_POOL)return 0;
    if(!s)s=tp_slot(f,name,1);
    if(!s)return 0;
    if(delta){
        int from=(int)s->offset+prior;
        if(delta>0)for(int i=(int)f->used-1;i>=from;i--)f->words[i+delta]=f->words[i];
        if(delta<0)for(int i=from;i<(int)f->used;i++)f->words[i+delta]=f->words[i];
        f->used+=delta;
        for(TSlot *later=s+1;later<f->slot+f->n;later++)later->offset+=delta;
    }
    s->len=v->len;
    if(v->len<0)s->scalar=v->v[0];
    else if(v->len)memcpy(f->words+s->offset,v->v,v->len*sizeof(TInt));
    return 1;
}
