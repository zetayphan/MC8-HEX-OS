/* Original portable.js stores Maps as arrays of key/value pairs and
   functions as syntax trees. Reconstruct checked HEX source without
   dispatching any imported commands or trusting a stored byte count. */
static int tx_entry(Span map,const char **cursor,Span *key,Span *value){
    if(*map.p=='{')return jnext(map,cursor,key,value);
    Span pair,extra;const char *it=0;
    if(!jnext(map,cursor,0,&pair))return 0;
    if(*pair.p!='['||!jnext(pair,&it,0,key)||!jnext(pair,&it,0,value)||jnext(pair,&it,0,&extra))
        *key=(Span){0};
    return 1;
}
static int tx_append(TEnv *e,const char *s){
    unsigned n=tp_len(s);
    if(n>=TP_FUNCTIONS-e->nf)return 0;
    memcpy(e->funcs+e->nf,s,n+1);e->nf+=n;
    return 1;
}
static int tx_web_nodes(TEnv *e,Span nodes,unsigned depth){
    if(!nodes.p||*nodes.p!='['||depth>16)return 0;
    const char *it=0;Span node;
    while(jnext(nodes,&it,0,&node)){
        Span op=jfind(node,"op"),body=jfind(node,"body"),alt=jfind(node,"other");
        static char line[8192];
        if(!jcopy(jfind(node,"text"),line,sizeof line)||!*line)return 0;
        for(unsigned i=0;line[i];i++)
            if((line[i]<32&&line[i]!='\t')||line[i]>126||line[i]==';'||line[i]=='#')return 0;
        unsigned n=0;
        while(line[n]&&line[n]!=' '&&line[n]!='\t')n++;
        if(!op.p||*op.p!='"'||op.end-op.p!=n+2)return 0;
        for(unsigned i=0;i<n;i++){
            char upper=line[i]>='a'&&line[i]<='z'?line[i]-32:line[i];
            if(op.p[1+i]!=upper)return 0;
        }
        /* Portable execution uses arg, while local reconstruction uses text.
           Never import a tree whose displayed and executable operands differ. */
        static char argument[8192];
        if(!jcopy(jfind(node,"arg"),argument,sizeof argument)||!str_eq(tp_ws(line+n),argument))return 0;
        int branch=jmatch(op,"IF"),loop=jmatch(op,"REPEAT");
        if(!branch&&!loop&&!jmatch(op,"LET")&&!jmatch(op,"ARRAY")&&!jmatch(op,"RETURN")&&
           !jmatch(op,"PRINT")&&!jmatch(op,"ASSERT")&&!jmatch(op,"NATIVE")&&!jmatch(op,"CELL")&&
           !jmatch(op,"READ")&&!jmatch(op,"TRANSFORM"))return 0;
        if(!tx_append(e,line)||!tx_append(e,"\n"))return 0;
        if(branch||loop){
            if(!tx_web_nodes(e,body,depth+1))return 0;
            if(alt.p&&(!branch||!tx_append(e,"ELSE\n")||!tx_web_nodes(e,alt,depth+1)))return 0;
            if(!tx_append(e,"END\n"))return 0;
        }else if(body.p||alt.p)return 0;
    }
    return 1;
}
static int tx_web_func(TEnv *e,const char *name,Span fn){
    Span params=jfind(fn,"params"),value;const char *it=0;
    if(!params.p||*params.p!='['||!tx_append(e,"FUNCTION ")||!tx_append(e,name)||!tx_append(e,"("))return 0;
    unsigned n=0;
    while(jnext(params,&it,0,&value)){
        static char param[257];
        if(n>=16||!jcopy(value,param,sizeof param)||!tx_name(param))return 0;
        if(n++&&!tx_append(e,","))return 0;
        if(!tx_append(e,param))return 0;
    }
    return tx_append(e,")\n")&&tx_web_nodes(e,jfind(fn,"body"),1)&&tx_append(e,"END");
}
static int tx_web_b64(Span text,uint8_t *out){
    /* Replace the final prefix colon with an opening quote for the existing
       bounded decoder, then restore the raw document before the next scan. */
    char *start=doc.buf+(text.p-doc.buf)+4;
    *start='"';
    int n=read_b64((Span){start,text.end},out,TP_BYTECAP);
    *start=':';return n;
}
