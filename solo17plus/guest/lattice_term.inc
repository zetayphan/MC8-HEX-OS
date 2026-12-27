/* Terminal V8. Functions are stored as HEX source, never machine addresses.
   Validate all blocks before dispatch. Frames and lists live outside kernel stack. */
#include "lattice_samples.inc"
#include "lattice_term_integer.inc"
#include "lattice_term_scope.inc"
enum { TP_INPUT=1024, TP_CMD=2048, TP_BIND=TP_CMD+3*31 };
static int join_words(char **words,unsigned n,char *expression) {
    unsigned k=0;
    for(unsigned i=0;i<n;i++){
        const char *s=words[i];
        if(i){if(k>=TP_CMD)return 0;expression[k++]=' ';}
        while(*s){if(k>=TP_CMD)return 0;expression[k++]=*s++;}
    }
    expression[k]=0;
    return 1;
}
/* Keep long lines out of the desktop and interpreter stacks. Nested aliases
   have independent text, so arguments survive child commands and tab changes. */
static int tp_tokens(Args *a,const char *s,char *buf){
    unsigned j=0,in=0,protect=0;
    a->n=0;
    while(*s){
        if(j==TP_CMD)return 0;
        char ch=*s++;
        if(ch=='['||ch=='(')protect=1;
        if(ch==' '||ch=='\r'||ch=='\t'||(!protect&&ch==',')){in=0;ch=0;}
        else{
            if(!in){
                if(a->n==32)return 0;
                a->word[a->n++]=buf+j;in=1;
            }
            if(ch>='A'&&ch<='Z')ch+=32;
        }
        buf[j++]=ch;
    }
    buf[j]=0;return 1;
}
static int tp_split(Args *a,const char *s){
    char b[128];unsigned i=0,protect=0;
    for(;s[i];i++){
        if(i>=127)return 0;
        if(s[i]=='('||s[i]=='[')protect=1;
        b[i]=protect&&s[i]==','?1:s[i];
    }
    b[i]=0;if(!split(a,b))return 0;
    for(unsigned j=0;j<i;j++)if(a->buf[j]==1)a->buf[j]=',';
    return 1;
}
static const char *tp_ws(const char *s){while(*s==' '||*s=='\r'||*s=='\t')s++;return s;}
static int tp_isdigit(char c){return c>='0'&&c<='9';}
static int tp_id(const char **p,char *name){
    const char *s=tp_ws(*p);unsigned n=0;
    while((*s>='a'&&*s<='z')||*s=='_'||(n&&tp_isdigit(*s))){
        if(n>=256)return 0;
        name[n++]=*s++;
    }
    name[n]=0;*p=tp_ws(s);return n!=0;
}
static int tp_accept(const char **p,char ch){
    const char *s=tp_ws(*p);
    if(*s!=ch)return 0;
    *p=tp_ws(s+1);return 1;
}
static int tp_header(const char *s,char *name,TScope *params){
    static char arg[257];tp_empty(params);
    if(!tp_id(&s,name)||str_eq(name,"len")||!tp_accept(&s,'('))return 0;
    if(*s!=')')do{
        if(params->n>=16||!tp_id(&s,arg)||tp_slot(params,arg,0)||!tp_slot(params,arg,1))return 0;
    }while(tp_accept(&s,','));
    return tp_accept(&s,')')&&!*s;
}
static int tp_invoke(const char *name,unsigned nargs,TVal *values,unsigned depth,TVal *result);
static const char *const tp_ops[]={"==","!=","|","^","&","<<",">>","+","-","*","//","%",">=","<=",">","<","/"};
static const uint8_t tp_ranks[]={1,1,2,3,4,5,5,6,6,7,7,7,1,1,1,1,7};
/* V8 compares lists in lexical order. Mixed list/integer comparisons
   only support equality and inequality. No implicit array arithmetic. */
static int tp_compare_values(TVal *a,const TVal *b,unsigned op){
    if(tp_ranks[op]!=1)return 0;
    if(a->len<0||b->len<0){
        if(op>1)return 0;
        tp_int(a,op);return 1;
    }
    int cmp=0;
    for(int i=0;!cmp&&i<a->len&&i<b->len;i++){
        const TInt *x=a->v+i,*y=b->v+i;
        cmp=x->neg!=y->neg?(x->neg?-1:1):ti_cmp(x,y)*(x->neg?-1:1);
    }
    if(!cmp)cmp=a->len-b->len;
    tp_int(a,op==0?cmp==0:op==1?cmp!=0:op==12?cmp>=0:op==13?cmp<=0:op==14?cmp>0:cmp<0);
    return 1;
}
static int tp_expr(const char **p,unsigned rank,unsigned depth,TVal *out){
    if(depth>=TP_DEPTH||!tp_cost)return 0;
    tp_cost--;
    const char *s=tp_ws(*p);TVal *b=&tp_scratch[depth];
    if(tp_isdigit(*s)){
        unsigned base=10;tp_int(out,0);
        if(*s=='0'&&(s[1]=='x'||s[1]=='b'||s[1]=='o')){
            base=s[1]=='x'?16:s[1]=='b'?2:8;s+=2;
        }
        const char *begin=s;
        for(;;){
            if(*s=='_'&&(s!=begin||base!=10)){
                s++;
                if(!*s||*s=='_')return 0;
            }
            unsigned d=tp_isdigit(*s)?*s-'0':(*s>='a'&&*s<='f')?*s-'a'+10:16;
            if(d>=base)break;
            if(!ti_mul_digit(out->v,base,d))return 0;
            s++;
        }
        if(s==begin||s[-1]=='_')return 0;
    }else if(tp_accept(&s,'(')){
        if(!tp_expr(&s,1,depth+1,out)||!tp_accept(&s,')'))return 0;
    }else if(tp_accept(&s,'[')){
        out->len=0;
        if(*s!=']')do{
            if(out->len==TP_ARRAY||!tp_expr(&s,1,depth+1,b)||b->len>=0)return 0;
            out->v[out->len++]=b->v[0];
        }while(tp_accept(&s,',')&&*s!=']');
        if(!tp_accept(&s,']'))return 0;
    }else if(*s=='+'||*s=='-'||*s=='~'){
        char op=*s++;if(!tp_expr(&s,8,depth+1,out)||out->len>=0)return 0;
        if(op=='-'){out->v[0].neg^=1;ti_normalize(out->v);}
        if(op=='~'){
            static const TInt minus_one={.w={1},.neg=1};
            if(!ti_op(out->v,&minus_one,3))return 0;
        }
    }else{
        char *name=tp_ident[depth];if(!tp_id(&s,name))return 0;
        if(tp_accept(&s,'(')){
            unsigned n=0;TVal *args=tp_params[depth];
            if(*s!=')')do{
                if(n==16||!tp_expr(&s,1,depth+1,args+n++))return 0;
            }while(tp_accept(&s,',')&&*s!=')');
            if(!tp_accept(&s,')'))return 0;
            if(str_eq(name,"len")&&n==1&&args[0].len>=0)tp_int(out,args[0].len);
            else if(!tp_invoke(name,n,args,depth+1,out))return 0;
        }else{
            if(!tp_get(name,out))return 0;
        }
    }
    if(tp_accept(&s,'[')){
        if(out->len<0||!tp_expr(&s,1,depth+1,b)||b->len>=0||!tp_accept(&s,']')||
           ti_small(b->v)>=(unsigned)out->len)return 0;
        out->v[0]=out->v[ti_small(b->v)];out->len=-1;
    }
    int compared=0;
    for(;;){
        s=tp_ws(s);unsigned i;
        for(i=0;i<17;i++)if(*s==tp_ops[i][0]&&(!tp_ops[i][1]||s[1]==tp_ops[i][1]))break;
        if(i==17||tp_ranks[i]<rank){*p=s;return 1;}
        s+=tp_ops[i][1]?2:1;
        if(tp_ranks[i]==1&&compared++)return 0;
        if(!tp_expr(&s,tp_ranks[i]+1,depth+1,b))return 0;
        if(out->len>=0||b->len>=0){
            if(!tp_compare_values(out,b,i))return 0;
        }else if(!ti_op(out->v,b->v,i))return 0;
    }
}
static int tp_eval(const char *s,unsigned depth,TVal *out){
    unsigned n=0;while(s[n])if(++n>512)return 0;
    return tp_expr(&s,1,depth,out)&&!*s;
}
static int compute(char **words,unsigned n){
    static char line[TP_CMD+1];TVal *out=tp_codes[0].work;
    if(tp_calls)return 0;
    tp_start();
    if(!join_words(words,n,line)||!tp_eval(line,0,out))return 0;
    tp_showval(out);return 1;
}
static int tp_statement(TCode *c,const char *op,const char *s,unsigned depth){
    char *name=c->name;TVal *v=c->work,*a=v+1;int read=str_eq(op,"read");
    if(read||str_eq(op,"let")||str_eq(op,"array")){
        if(!tp_id(&s,name))return 0;
        int idx=-1;
        if(!read&&tp_accept(&s,'[')){
            if(!tp_expr(&s,1,depth,a)||a->len>=0||ti_small(a->v)>=TP_ARRAY||!tp_accept(&s,']'))return 0;
            idx=ti_small(a->v);
        }
        if(!tp_accept(&s,'=')||!tp_eval(s,depth,v))return 0;
        if(read){
            if(v->len>=0||ti_small(v->v)>=apps[1].view.s.count)return 0;
            tp_int(v,lattice_cell(1,ti_small(v->v)));
        }
        if(idx>=0){
            if(!tp_get(name,a)||a->len<=idx||v->len>=0)return 0;
            a->v[idx]=v->v[0];v=a;
        }
        return tp_set(tp_scope(),name,v);
    }
    if(str_eq(op,"print")||str_eq(op,"assert")||str_eq(op,"compute")){
        if(!tp_eval(s,depth,v))return 0;
        if(str_eq(op,"assert"))return v->len<0&&!ti_zero(v->v);
        tp_showval(v);return 1;
    }
    int trans=str_eq(op,"transform");
    if(trans||str_eq(op,"cell")){
        if(trans){
            const char *rest=s;
            if(tp_id(&rest,name)&&(str_eq(name,"add")||str_eq(name,"xor")||str_eq(name,"and")||str_eq(name,"or"))){
                Args *args=&c->args;if(!tp_split(args,c->text)||args->n!=5)return 0;
                TVal *var=v+3;char buf[7]={0};
                if(tp_get(args->word[2],var)){
                    if(var->len>=0||ti_small(var->v)>MASK)return 0;
                    for(unsigned j=0;j<6;j++)buf[5-j]="0123456789abcdef"[(ti_small(var->v)>>(4*j))&15];
                    args->word[2]=buf;
                }
                return execute(1,args->word,5);
            }
            char *index=c->index;unsigned i=0;
            while(*s&&*s!=' '&&*s!='\t'){if(i>=512)return 0;index[i++]=*s++;}
            index[i]=0;if(!tp_eval(index,depth,a))return 0;
        }else if(!tp_expr(&s,1,depth,a)||!tp_accept(&s,'='))return 0;
        if(a->len>=0||ti_small(a->v)>=apps[1].view.s.count)return 0;
        unsigned i=ti_small(a->v);TScope *f=tp_scope();
        unsigned prior=f->n,bytes_before=f->names;
        if(trans){
            TSlot *slot=tp_slot(f,"value",0);
            if(slot)tp_fetch(f,slot,v+2);
            tp_int(v+3,lattice_cell(1,i));
            if(!tp_set(f,"value",v+3))return 0;
        }
        int ok=tp_eval(s,depth,v);
        if(trans){
            if(f->n>prior){f->n=prior;f->names=bytes_before;}
            else if(!tp_set(f,"value",v+2))return 0;
        }
        if(!ok||v->len>=0||ti_small(v->v)>MASK)return 0;
        unsigned val=ti_small(v->v);
        lattice_edit(1,i,val);num("Cell ",i);print(" = ");hex(val);nl();return 1;
    }
    Args *args=&c->args;
    if(!tp_split(args,c->text)||!args->n)return 0;
    if(tp_calls&&(!str_eq(op,"native")||args->n<2))return 0;
    if(str_eq(op,"native")){
        if(args->n<2)return 0;
        const char *verb=args->word[1];
        if(str_eq(verb,"state")||str_eq(verb,"diagnostics"))args->word[1]="status";
        else if(!str_eq(verb,"hex")&&!str_eq(verb,"rgb")&&!str_eq(verb,"step")&&!str_eq(verb,"engines")&&!str_eq(verb,"status"))return 0;
        if(args->n>2&&str_eq(args->word[2],"edit"))return 0;
    }
    return execute(1,args->word,args->n);
}
static int statement(unsigned a,char **v,unsigned n){
    TCode *c=tp_codes;tp_start();
    if(a!=1||!join_words(v,n,c->text))return 0;
    const char *s=c->text;char *op=c->temp;
    return tp_id(&s,op)&&tp_statement(c,op,s,0);
}
enum {TP_SIMPLE,TP_DEF,TP_IF,TP_REPEAT,TP_ELSE,TP_END,TP_RETURN};
static const char *tp_opcode(TCode *c,TRow *r,char *op){
    unsigned n=0;
    for(unsigned j=r->pos;j<r->end;j++){
        char ch=c->src[j];
        if(ch=='#')break;
        if(n==sizeof c->text-1)return 0;
        c->text[n++]=ch>='A'&&ch<='Z'?ch+32:ch;
    }
    while(n&&(c->text[n-1]==' '||c->text[n-1]=='\r'||c->text[n-1]=='\t'))n--;
    if(n&&c->text[n-1]=='{')n--;
    c->text[n]=0;
    const char *s=tp_ws(c->text);
    if(*s=='}'&&!s[1]){memcpy(op,"end",4);return s+1;}
    return tp_id(&s,op)||!*s?s:0;
}
static int tp_parse(TCode *c,const char *src){
    unsigned at=0,line=0,stack[16],depth=0;
    c->count=0;c->src=src;
    while(src[at]){
        tp_fault=++line;if(line>TP_LINES)return 0;
        unsigned i=c->count;TRow *r=c->rows+i;
        *r=(TRow){.line=line,.pos=at};
        while(src[at]&&src[at]!=';'&&src[at]!='\n')at++;
        r->end=at;if(src[at])at++;
        char *op=c->temp;op[0]=0;const char *s=tp_opcode(c,r,op);
        if(!s)return 0;
        if(!op[0])continue;
        c->count++;
        if(str_eq(op,"function")||str_eq(op,"func")){
            static TScope params;
            if(depth||!tp_header(s,op,&params))return 0;
            r->kind=TP_DEF;
        }else if(str_eq(op,"if"))r->kind=TP_IF;
        else if(str_eq(op,"repeat"))r->kind=TP_REPEAT;
        else if(str_eq(op,"return"))r->kind=TP_RETURN;
        else if(str_eq(op,"else")){
            if(!depth||*s)return 0;
            TRow *prev=c->rows+stack[depth-1];
            if(prev->kind!=TP_IF)return 0;
            prev->jump=i+1;r->kind=TP_ELSE;stack[depth-1]=i;
        }else if(str_eq(op,"end")){
            if(!depth||*s)return 0;
            r->back=stack[--depth];c->rows[r->back].jump=i+1;r->kind=TP_END;
        }
        if(r->kind>=TP_DEF&&r->kind<=TP_REPEAT){
            if(depth==16)return 0;
            stack[depth++]=i;
        }
    }
    return depth==0;
}
static int tp_define_func(TCode *c,TRow *r,const char *params){
    /* Redefinition replaces just that function's stored source. */
    if(c!=tp_codes||!tp_id(&params,c->name))return 0;
    TCode *defs=tp_codes+1;
    unsigned count=0,start=0,end=0;
    if(tp_env.nf&&!tp_parse(defs,tp_env.funcs))return 0;
    if(tp_env.nf)for(unsigned k=0;k<defs->count;){
        TRow *fn=defs->rows+k;
        if(fn->kind!=TP_DEF)return 0;
        const char *arg=tp_opcode(defs,fn,defs->temp);
        if(!arg||!tp_id(&arg,defs->name))return 0;
        if(str_eq(c->name,defs->name)){
            start=fn->pos;end=defs->rows[fn->jump-1].end;
            if(tp_env.funcs[end])end++;
        }
        count++;k=fn->jump;
    }
    unsigned len=c->rows[r->jump-1].end-r->pos;
    unsigned keep=tp_env.nf-(end-start);
    if((count>=64&&!end)||len+keep+2>TP_FUNCTIONS)return 0;
    if(end)for(unsigned k=end;k<tp_env.nf;k++)tp_env.funcs[start++]=tp_env.funcs[k];
    memcpy(tp_env.funcs+keep,c->src+r->pos,len);
    tp_env.nf=keep+len;tp_env.funcs[tp_env.nf++]='\n';tp_env.funcs[tp_env.nf]=0;
    return 1;
}
static int tp_advance(TCode *c,unsigned *next,unsigned depth,TVal *result){
        unsigned i=*next;
        TRow *r=c->rows+i++;char *op=c->temp;const char *s=tp_opcode(c,r,op);
        tp_fault=r->line;
        if(!s||!tp_quota)return 0;
        tp_quota--;
        switch(r->kind){
        case TP_DEF:{
            if(!tp_define_func(c,r,s))return 0;
            i=r->jump;break;
        }
        case TP_IF:case TP_REPEAT:{
            TVal *v=c->work;
            if(!tp_eval(s,depth,v)||v->len>=0)return 0;
            if(r->kind==TP_REPEAT){
                if(ti_small(v->v)>100)return 0;
                r->count=ti_small(v->v);
            }
            if(ti_zero(v->v))i=r->jump;
            break;
        }
        case TP_ELSE:i=r->jump;break;
        case TP_END:{
            TRow *prev=c->rows+r->back;
            if(prev->kind==TP_REPEAT&&prev->count&&--prev->count)i=r->back+1;
            break;
        }
        case TP_RETURN:return result&&tp_eval(s,depth,result)?2:0;
        default:if(!tp_statement(c,op,s,depth))return 0;break;
        }
        *next=i;return 1;
}
static int tp_exec(TCode *c,unsigned first,unsigned last,unsigned depth,TVal *result){
    while(first<last){
        int status=tp_advance(c,&first,depth,result);
        if(status!=1)return status==2;
    }
    return !result;
}
static int tp_invoke(const char *name,unsigned nargs,TVal *values,unsigned depth,TVal *result){
    if(tp_calls==TP_CALLS||depth>=TP_DEPTH||tp_cost<tp_env.nf/32)return 0;
    tp_cost-=tp_env.nf/32;
    TCode *c=tp_codes+tp_calls+1;
    if(!tp_parse(c,tp_env.funcs))return 0;
    TScope *f=tp_local+tp_calls;
    for(unsigned i=c->count;i--;){
        TRow *r=c->rows+i;if(r->kind!=TP_DEF)continue;
        char *op=c->temp;const char *s=tp_opcode(c,r,op);
        if(!s||!tp_header(s,op,f)||!str_eq(op,name))continue;
        if(nargs!=f->n)return 0;
        for(unsigned k=0;k<nargs;k++)if(!tp_set(f,f->strings+f->slot[k].name,values+k))return 0;
        tp_calls++;
        int ok=tp_exec(c,i+1,r->jump-1,depth,result);
        tp_calls--;return ok;
    }
    return 0;
}
static int tp_block(unsigned a,Args *args,const char *s,int reset){
    (void)a;(void)args;tp_start();tp_program_ok=0;
    if(!tp_parse(tp_codes,s)){num("Invalid block at line ",tp_fault);nl();return 1;}
    if(reset)tp_reset_vars();
    if(!tp_exec(tp_codes,0,tp_codes->count,0,0)){
        num("Stopped at statement ",tp_fault);print(!tp_quota||!tp_cost?" (budget)\n":"\n");return 1;
    }
    tp_program_ok=1;if(reset)print("Program complete\n");
    return 1;
}
static const char *tp_read_script(const char *name);
static int script(unsigned a,Args *args){
    if(a!=1||!args->n)return 0;
    char **v=args->word;unsigned n=args->n;
    const char *s=examples[0].text;
    if(n==2&&str_eq(v[0],"program")&&str_eq(v[1],"list")){
        for(unsigned j=0;j<sizeof examples/sizeof *examples;j++){print(examples[j].name);nl();}
        return 1;
    }
    if(n==3&&str_eq(v[0],"program")&&str_eq(v[1],"run")){
        s=tp_read_script(v[2]);
        if(!s){print("Need a program text file\n");return 1;}
    }else if(n!=1||!str_eq(v[0],"demo"))return 0;
    return tp_block(a,args,s,1);
}
