/* Studio's native checkpoint extras contain ordered [endpoints, value]
 * records. A reversible pair stores the two old and two applied words. */
static void emit_bonds(const Network *g){
    emit_string(",\"pair_bonds\":[");
    for(unsigned i=0;g&&i<g->n;i++){
        const Paired *p=&g->pairs[i];
        unsigned ij[]={p->left,p->right},words[]={p->x,p->y,p->u,p->v};
        if(i)emit_char(',');
        emit_char('[');emit_array(ij,2);emit_char(',');emit_array(words,4);emit_char(']');
    }
    emit_string("],\"persistent_bonds\":[");
    for(unsigned i=0;g&&i<g->count;i++){
        const Link *e=&g->edges[i];unsigned ij[]={e->left,e->right};
        if(i)emit_char(',');
        emit_char('[');emit_array(ij,2);
        emit_string(",{\"strength\":");emit_number(e->strength);
        emit_string(",\"age\":");emit_number(e->age);emit_string("}]");
    }
    emit_string("],\"network_enabled\":");emit_string(g&&g->enabled?"true":"false");
    emit_string(",\"network_changes\":");emit_number(g?g->changed:0);
    emit_string(",\"auto_enabled\":");emit_string(g&&g->automatic?"true":"false");
    emit_string(",\"auto_similarity\":");
    unsigned t=g?g->threshold:76;
    emit_number(t/100);emit_char('.');emit_number(t/10%10);
    if(t%10)emit_number(t%10);
    emit_string(",\"auto_scan_budget\":");emit_number(g?g->budget:1200);
    emit_string(",\"auto_added\":");emit_number(g?g->added:0);
    emit_string(",\"auto_removed\":");emit_number(g?g->removed:0);
    emit_string(",\"auto_cursor\":");emit_number(g?g->cursor:0);
}
static int bond_switch(Span value,unsigned *flag){
    if(!value.p)return 0;
    unsigned n=value.end-value.p;
    if(n==4&&value.p[0]=='t'){*flag=1;return 1;}
    if(n==5&&value.p[0]=='f'){*flag=0;return 1;}
    return 0;
}
/* Only exact whole percentages can be represented in the editor. */
static int bond_threshold(Span value,unsigned *out){
    if(!value.p||(*value.p!='0'&&*value.p!='1'))return 0;
    unsigned v=(*value.p-'0')*100;
    const char *p=value.p+1;
    if(p<value.end){
        if(*p++!='.')return 0;
        unsigned weight=10;
        while(p<value.end){
            if(!jdigit(*p)||(!weight&&*p!='0'))return 0;
            v+=weight*(*p++-'0');weight/=10;
        }
    }
    *out=v;return v<=100;
}
static int read_plot(Span,Network *,int);
static int decode_bonds(Span obj,unsigned dim){
    Network *g=&incoming_network;
    clear_graph(g,dim);
    if(!read_plot(obj,g,0))return 0;
    unsigned count=dim*dim*dim;
    if(!bond_switch(jfind(obj,"network_enabled"),&g->enabled)||
       !bond_switch(jfind(obj,"auto_enabled"),&g->automatic)||
       !bond_threshold(jfind(obj,"auto_similarity"),&g->threshold)||
       !jget(obj,"auto_scan_budget",MAX_CELLS,&g->budget)||!g->budget||
       !jget(obj,"auto_cursor",count-1,&g->cursor)||
       !jget(obj,"auto_added",UINT32_MAX,&g->added)||
       !jget(obj,"auto_removed",UINT32_MAX,&g->removed)||
       !jget(obj,"network_changes",UINT32_MAX,&g->changed))return 0;
    for(unsigned k=0;k<2;k++){
        Span items=jfind(obj,k?"persistent_bonds":"pair_bonds"),row;
        if(!items.p||*items.p!='[')return 0;
        const char *p=0;
        while(jnext(items,&p,0,&row)){
            const char *it=0;Span ends,val,extra;unsigned pair[2];
            if(*row.p!='['||!jnext(row,&it,0,&ends)||!jnext(row,&it,0,&val)||jnext(row,&it,0,&extra)||
               jarray(ends,pair,2,count-1)!=2||pair[0]>=pair[1])return 0;
            unsigned l=pair[0],r=pair[1];
            if(k){
                unsigned w,age;
                if(!jget(val,"strength",100,&w)||!w||!jget(val,"age",UINT32_MAX,&age)||
                   *link_ptr(g,l,r)||!add_link(g,l,r,w,age))return 0;
            }else{
                unsigned v[4];
                if(g->n>=B_PAIRS||jarray(val,v,4,MASK)!=4)return 0;
                for(unsigned j=0;j<g->n;j++)if(g->pairs[j].left==l&&g->pairs[j].right==r)return 0;
                g->pairs[g->n++]=(Paired){l,r,v[0],v[1],v[2],v[3]};
            }
        }
    }
    return 1;
}
