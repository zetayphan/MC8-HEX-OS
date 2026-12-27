/* Write portable.js's Map entries and executable syntax trees. Use the same
   block stack already checked by tp_parse. Keep nesting off the C stack. */
static int tx_web_body(TCode *c,unsigned begin,unsigned end){
    int comma=0;
    emit_char('[');
    for(unsigned i=begin;i<end;i++){
        TRow *r=c->rows+i;
        if(r->kind==TP_END){emit_string("]}");comma=1;continue;}
        if(r->kind==TP_ELSE){emit_string("],\"other\":[");comma=0;continue;}
        char *op=c->temp;
        const char *arg=tp_opcode(c,r,op);
        if(!arg)return 0;
        if(!str_eq(op,"if")&&!str_eq(op,"repeat")&&!str_eq(op,"return")&&
           !str_eq(op,"array")&&!str_eq(op,"let")&&!str_eq(op,"print")&&
           !str_eq(op,"assert")&&!str_eq(op,"native")&&!str_eq(op,"cell")&&
           !str_eq(op,"read")&&!str_eq(op,"transform"))return 0;
        if(str_eq(op,"transform"))tx_transform_value(c->text+(arg-c->text));
        if(comma)emit_char(',');
        emit_string("{\"op\":\"");
        for(;*op;op++)emit_char(*op-'a'+'A');
        emit_string("\",\"text\":");tp_quote(tp_ws(c->text));
        emit_string(",\"no\":");emit_number(r->line);
        emit_string(",\"arg\":");tp_quote(arg);
        if(r->kind==TP_IF||r->kind==TP_REPEAT){emit_string(",\"body\":[");comma=0;}
        else{emit_char('}');comma=1;}
    }
    emit_char(']');return 1;
}
static int tx_portable_defs(void){
    TCode *c=tp_codes+1;
    if(!tp_parse(c,tp_env.funcs))return 0;
    emit_char('[');
    for(unsigned i=0;i<c->count;i=c->rows[i].jump){
        TRow *r=c->rows+i;
        const char *s=tp_opcode(c,r,c->temp);
        if(!s||r->kind!=TP_DEF||!tp_header(s,c->temp,tp_local))return 0;
        if(i)emit_char(',');
        emit_char('[');tp_quote(c->temp);emit_string(",{\"params\":[");
        for(unsigned j=0;j<tp_local->n;j++){
            if(j)emit_char(',');
            tp_quote(tp_local->strings+tp_local->slot[j].name);
        }
        emit_string("],\"body\":");
        if(!tx_web_body(c,i+1,r->jump-1))return 0;
        emit_string(",\"length\":");emit_number(c->rows[r->jump-1].end-r->pos);
        emit_string("}]");
    }
    emit_char(']');return 1;
}
static int tx_portable(Project *p,TpState *d,const char *name){
    if(p->period<5||p->period>500||p->view.s.tick>9007199254740991ULL)return 0;
    doc_reset();
    emit_string("{\"engine\":");tx_live();if(!tx_snapshot(&p->view,p->period,&tx_current))return 0;
    emit_string(",\"vars\":");tx_emit_vars(&tp_env.scope,1);
    emit_string(",\"functions\":");if(!tx_portable_defs())return 0;
    emit_string(",\"aliases\":");if(!tx_emit_commands(d->alias,0,1))return 0;
    emit_string(",\"macros\":");if(!tx_emit_commands(d->macro,1,1))return 0;
    emit_string(",\"binary\":{\"name\":");tp_quote(bytes.size?(*d->binary_name?d->binary_name:"mc8.bin"):"");
    uint8_t *live=tp_bytes(0),*original=tp_bytes(1);
    emit_string(",\"hex\":\"b64:");emit_b64(live,bytes.size);emit_char('"');
    for(unsigned i=0;i<bytes.size;i++)if(live[i]!=original[i]){
        emit_string(",\"original\":\"b64:");emit_b64(original,bytes.size);emit_char('"');break;
    }
    emit_string("},\"watch\":");if(d->watch_count)emit_number(d->watch[0]);else emit_string("null");
    emit_string(",\"breakpoint\":");if(d->break_at)emit_number(d->break_at);else emit_string("null");
    emit_char('}');
    if(d->watch_count>1)print("V8 stores the first watch only\n");
    return !doc.full&&doc_save(name);
}
