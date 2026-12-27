/* Resolve operands in a local scope, including the offset and extent.
   Expand repeats and check every operation before changing the engine. */
typedef struct { unsigned kind,op,arg,off,count;char name[33]; } TpV6;
static int tp_operand(const char *word,unsigned *x){
    TSlot *slot=tp_slot(tp_local,word,0);
    if(slot){*x=slot->scalar.w[0];return 1;}
    return parse(word,10,MASK,x);
}
static int tp_legacy(Project *p,const char *text){
    static TpV6 plan[500];
    static unsigned line[500];
    static const char *const ops[]={"xor","add","and","or","rol"};
    TCode *c=tp_codes;Args *a=&c->args;char **v=a->word;
    unsigned start[4],times[4],depth=0,n=0;
    if(!tp_parse(c,text)||c->count>300)return 0;
    for(unsigned i=0;i<c->count;i++){
        if(c->rows[i].kind==TP_DEF||c->rows[i].kind==TP_IF)return tp_block(1,0,text,1);
    }
    for(unsigned i=0;i<c->count;i++){
        TRow *r=c->rows+i;
        if(r->kind==TP_REPEAT){
            if(depth==4||!tp_opcode(c,r,c->temp)||!tp_split(a,c->text)||a->n!=2||
               !parse(v[1],10,100,times+depth))return 0;
            start[depth++]=n;
        }else if(r->kind==TP_END){
            if(!depth)return 0;
            depth--;unsigned base=start[depth],size=n-base,rep=times[depth];
            if(base+rep*size>500)return 0;
            if(!rep)n=base;
            else for(unsigned j=1;j<rep;j++){memcpy(line+n,line+base,size*sizeof *line);n+=size;}
        }else{
            if(r->kind!=TP_SIMPLE||n==500)return 0;
            line[n++]=i;
        }
    }
    tp_empty(tp_local);
    for(unsigned i=0;i<n;i++){
        TpV6 *q=plan+i;q->kind=0;
        if(!tp_opcode(c,c->rows+line[i],c->temp)||!tp_split(a,c->text)||!a->n)return 0;
        if(a->n==4&&str_eq(v[0],"let")&&str_eq(v[2],"=")){
            if(!tx_name(v[1])||!tp_operand(v[3],&q->arg))return 0;
            TSlot *slot=tp_slot(tp_local,v[1],1);if(!slot)return 0;
            slot->scalar=(TInt){.w={q->arg}};
        }else if(a->n==5&&str_eq(v[0],"transform")){
            q->kind=1;
            for(q->op=0;q->op<5&&!str_eq(v[1],ops[q->op]);q->op++);
            if(q->op==5||!tp_operand(v[2],&q->arg)||!tp_operand(v[3],&q->off)||
               !tp_operand(v[4],&q->count)||!q->count||q->count>128||
               q->off+q->count>p->view.s.count)return 0;
        }else if(a->n==1&&str_eq(v[0],"step"))q->kind=2;
        else if(a->n==3&&str_eq(v[0],"checkpoint")&&str_eq(v[1],"save")&&tp_name_ok(v[2],0)){
            q->kind=3;memcpy(q->name,v[2],tp_len(v[2])+1);
        }else return 0;
    }
    for(unsigned i=0;i<n;i++){
        TpV6 *q=plan+i;
        if(q->kind==1){
            before(p);p->view.cursor=q->off;
            hex_batch_transform(&p->view.s,q->op,q->arg,q->off,q->count);
        }else if(q->kind==2){before(p);advance(p);}
        else if(q->kind==3&&!remember(1,&p->view,L_CHECK,q->name)){
            num("Checkpoint unavailable at operation ",i+1);nl();return 1;
        }
    }
    num("V6 script completed. Instructions ",n);nl();return 1;
}
