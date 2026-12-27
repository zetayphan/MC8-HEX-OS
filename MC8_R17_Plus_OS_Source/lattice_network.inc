static unsigned nearest_even(double v){
    unsigned n=(unsigned)v;
    return n+(v-n>.5||(v-n==.5&&(n&1)));
}
static double edge_similarity(unsigned x,unsigned y){
    return 1.0-(absd(x>>16,y>>16)+absd(x>>8&255,y>>8&255)+absd(x&255,y&255))/765.0;
}
static unsigned pair_mix(unsigned x,unsigned y,unsigned w){
    unsigned value=0;
    for(unsigned k=0;k<24;k+=8){
        unsigned u=(x>>k)&255,v=(y>>k)&255;
        value|=nearest_even((u*(100-w)+v*w)/100.0)<<k;
    }
    return value;
}
static void apply_pair(Network *g,Project *p,unsigned l,unsigned r,unsigned strength,int remove){
    if(l>r){unsigned t=l;l=r;r=t;}
    HexState *s=&p->view.s;
    unsigned x=s->cells[l],y=s->cells[r];
    unsigned i=0;while(i<g->n&&(g->pairs[i].left!=l||g->pairs[i].right!=r))i++;
    if(remove){
        if(i==g->n){print("No stored pair\n");return;}
        Paired *pair=&g->pairs[i];
        if(x!=pair->u||y!=pair->v){print("Pair changed. Restore refused\n");return;}
        before(p);s->cells[l]=pair->x;s->cells[r]=pair->y;
        g->pairs[i]=g->pairs[--g->n];
    }else{
        if(i!=g->n||g->n==B_PAIRS){print("Already bonded or full\n");return;}
        before(p);
        unsigned u=pair_mix(x,y,strength),v=pair_mix(y,x,strength);
        s->cells[l]=u;s->cells[r]=v;
        g->pairs[g->n++]=(Paired){l,r,x,y,u,v};
    }
    s->checksum=fold(s);
    plot_point(p,0);
    print(remove?"Pair restored\n":"Pair bonded\n");
    hex(s->cells[l]);print("  ");hex(s->cells[r]);nl();
}
static void graph_scan(Network *g,const HexState *s){
    unsigned d=s->dimension,n=s->count,budget=g->budget<n?g->budget:n;
    g->added=g->removed=0;
    double threshold=g->threshold/100.0;
    for(unsigned k=0;k<budget;k++){
        unsigned i=(g->cursor+k)%n,stride=1;
        for(unsigned axis=0;axis<3;axis++,stride*=d){
            if(i/stride%d==d-1)continue;
            unsigned j=i+stride;double score=edge_similarity(s->cells[i],s->cells[j]);
            if(*link_ptr(g,i,j)){
                if(score<threshold-.42){drop_link(g,i,j);g->removed++;}
            }else if(score>=threshold){
                unsigned strength=nearest_even(score*75);
                g->added+=add_link(g,i,j,strength<10?10:strength,0);
            }
        }
    }
    g->cursor=(g->cursor+budget)%n;
}
static void graph_step(Network *g,HexState *s){
    static double weights[MAX_CELLS][4];
    memset(weights,0,s->count*sizeof weights[0]);g->changed=0;
    for(unsigned i=0;i<g->count;i++){
        Link *edge=&g->edges[i];
        unsigned l=edge->left,r=edge->right,x=s->cells[l],y=s->cells[r];
        int w=(int)edge->strength+(edge_similarity(x,y)>=.65?2:-3);
        edge->age++;edge->strength=w<0?0:w>100?100:w;
        if(!edge->strength)continue;
        double scale=edge->strength/100.;
        weights[l][3]+=scale;weights[r][3]+=scale;
        for(unsigned k=0;k<3;k++){
            weights[l][k]+=scale*((y>>(k*8))&255);
            weights[r][k]+=scale*((x>>(k*8))&255);
        }
    }
    for(unsigned i=g->count;i;i--){
        Link *e=&g->edges[i-1];if(!e->strength)drop_link(g,e->left,e->right);
    }
    for(unsigned i=0;i<s->count;i++)if(weights[i][3]>0){
        unsigned in=s->cells[i],out=0;
        for(unsigned k=0;k<3;k++){
            unsigned v=(in>>(k*8))&255;double mean=weights[i][k]/weights[i][3];
            out|=nearest_even(.88*v+.12*mean)<<(k*8);
        }
        g->changed+=in!=out;s->cells[i]=out;
    }
    s->checksum=fold(s);
}
static void network_export(Network *g){
    if(!g)return;
    emit_string(",\"lab.mc8.network\":{\"dimension\":");emit_number(g->dim);
    emit_string(",\"enabled\":");emit_number(g->enabled);
    emit_string(",\"auto\":");emit_number(g->automatic);
    emit_string(",\"similarity\":");emit_number(g->threshold);
    emit_string(",\"budget\":");emit_number(g->budget);
    emit_string(",\"cursor\":");emit_number(g->cursor);
    emit_string(",\"added\":");emit_number(g->added);
    emit_string(",\"removed\":");emit_number(g->removed);
    emit_string(",\"changed\":");emit_number(g->changed);
    emit_string(",\"timeline\":{");studio_plot_fields(g,0);emit_char('}');
    emit_string(",\"edges\":[");
    for(unsigned i=0;i<g->count;i++){
        Link *e=&g->edges[i];unsigned row[]={e->left,e->right,e->strength,e->age};
        if(i)emit_char(',');
        emit_array(row,4);
    }
    emit_string("],\"pairs\":[");
    for(unsigned i=0;i<g->n;i++){
        Paired *r=&g->pairs[i];unsigned row[]={r->left,r->right,r->x,r->y,r->u,r->v};
        if(i)emit_char(',');
        emit_array(row,6);
    }
    emit_string("]}");
}
static int network_import(Span data,unsigned d){
    Network *g=&incoming_network;
    clear_graph(g,d);
    Span net=jfind(data,"lab.mc8.network");
    if(!net.p)return 1;
    Span plot=jfind(net,"timeline");
    if(plot.p&&!read_plot(plot,g,0))return 0;
    unsigned side,n=d*d*d;
    if(!jget(net,"dimension",32,&side)||side!=d||!jget(net,"enabled",1,&g->enabled)||
       !jget(net,"auto",1,&g->automatic)||!jget(net,"similarity",100,&g->threshold)||
       !jget(net,"budget",MAX_CELLS,&g->budget)||!g->budget||!jget(net,"cursor",n-1,&g->cursor))return 0;
    if((jfind(net,"added").p&&!jget(net,"added",UINT32_MAX,&g->added))||
       (jfind(net,"removed").p&&!jget(net,"removed",UINT32_MAX,&g->removed))||
       (jfind(net,"changed").p&&!jget(net,"changed",UINT32_MAX,&g->changed)))return 0;
    Span edges=jfind(net,"edges"),pairs=jfind(net,"pairs"),row;
    if(!edges.p||*edges.p!='['||!pairs.p||*pairs.p!='[')return 0;
    const char *p=0;
    while(jnext(edges,&p,0,&row)){
        unsigned e[4];
        if(jarray(row,e,4,UINT32_MAX)!=4||e[0]>=e[1]||e[1]>=n||!e[2]||e[2]>100||
           *link_ptr(g,e[0],e[1])||!add_link(g,e[0],e[1],e[2],e[3]))return 0;
    }
    p=0;
    while(jnext(pairs,&p,0,&row)){
        unsigned e[6];
        if(jarray(row,e,6,MASK)!=6||e[0]>=e[1]||e[1]>=n||g->n>=B_PAIRS)return 0;
        for(unsigned k=0;k<g->n;k++)if(g->pairs[k].left==e[0]&&g->pairs[k].right==e[1])return 0;
        g->pairs[g->n++]=(Paired){e[0],e[1],e[2],e[3],e[4],e[5]};
    }
    return 1;
}
static int network_command(unsigned a,char **v,unsigned n){
    unsigned x=0,y=0,z=50;
    int pairs=str_eq(v[0],"pair");
    if(!pairs&&!str_eq(v[0],"network"))return 0;
    Project *p=&apps[a];HexState *s=&p->view.s;
    Network *g=&NETWORK_AT(a==LS_LAB);
    if(g->dim!=s->dimension)clear_graph(g,s->dimension);
    const char *cmd=n>1?v[1]:"status";
    if(n>=4&&(pairs||str_eq(cmd,"add")||str_eq(cmd,"remove"))){
        if(n>5||!address(v[2],s->count,&x)||!address(v[3],s->count,&y)||x==y||
           (n==5&&!parse(v[4],10,100,&z))){print("Choose valid distinct cells\n");return 1;}
        if(pairs){
            if(str_eq(cmd,"bond")||str_eq(cmd,"break"))apply_pair(g,p,x,y,z,str_eq(cmd,"break"));
            else print("pair bond|break I J [strength]\n");
            return 1;
        }
        unsigned l=x<y?x:y,r=x<y?y:x;
        int exists=!!*link_ptr(g,l,r);
        if(str_eq(cmd,"remove")){
            if(exists){before(p);drop_link(g,l,r);}
        }else if(!exists&&g->count>=graph_capacity(g))print("No available edges\n");
        else{before(p);add_link(g,l,r,z?z:1,0);}
    }else if(pairs){
        if(str_eq(cmd,"clear")&&g->n){before(p);g->n=0;}
        num("Stored pairs ",g->n);nl();
        for(unsigned i=0;i<g->n&&i<10;i++){num("",g->pairs[i].left);num(" / ",g->pairs[i].right);nl();}
        print("pair bond|break I J [strength]\n");return 1;
    }else if(str_eq(cmd,"clear")){before(p);memset(g->head,0,sizeof g->head);g->count=g->cursor=g->changed=0;}
    else if(str_eq(cmd,"enable")){if(!g->enabled){before(p);g->enabled=1;}}
    else if(str_eq(cmd,"disable")){if(g->enabled){before(p);g->enabled=0;}}
    else if(str_eq(cmd,"auto")){
        if(n==3&&str_eq(v[2],"off")){if(g->automatic){before(p);g->automatic=0;}}
        else if(n==4&&parse(v[2],10,100,&x)&&parse(v[3],10,MAX_CELLS,&y)&&y){
            before(p);g->enabled=g->automatic=1;g->threshold=x;g->budget=y;
        }else{print("network auto SIM% BUDGET|off\n");return 1;}
    }else if(str_eq(cmd,"scan")){before(p);g->enabled=1;graph_scan(g,s);}
    else if(str_eq(cmd,"step")){
        if(!g->enabled){print("Use network enable first\n");return 1;}
        before(p);if(g->automatic)graph_scan(g,s);graph_step(g,s);
    }else if(str_eq(cmd,"list")){
        for(unsigned i=0;i<g->count&&i<12;i++){
            Link *e=&g->edges[i];num("",e->left);num(" / ",e->right);num("  w ",e->strength);num("  age ",e->age);nl();
        }
    }else if(!str_eq(cmd,"status")){
        print("network add I J [W] | remove I J\nnetwork auto 76 1200\nnetwork scan|step|list|clear\n");return 1;
    }
    print(g->enabled?"Enabled":"Disabled");num("  Bonds ",g->count);num("/",graph_capacity(g));
    num("\nAdded ",g->added);num("  Removed ",g->removed);num("  Changed ",g->changed);nl();
    return 1;
}
