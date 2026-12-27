/* Studio sample history, counters and file uploads. Keep the 500 newest
   rows of the original plot and use the guest's blob store as the source. */
static void book_string(const char *);
static void studio_points(const StudioTimeline *t){
    emit_char('[');
    for(unsigned i=0;i<t->count;i++){
        const StudioPoint *r=t->points+i;
        if(i)emit_char(',');
        emit_string("{\"tick\":");emit_number(r->tick);
        emit_string(",\"value\":");emit_number(r->value);
        emit_string(",\"mean\":");emit_number(r->mean);emit_char('}');
    }
    emit_char(']');
}
static void studio_plot_fields(const Network *g,int quick){
    static const StudioTimeline empty={.strength=48,.threshold=25};
    const StudioTimeline *t=g?&g->plot:&empty;
    emit_string("\"history\":");studio_points(t);
    emit_string(quick?",\"file\":":",\"file_info\":");
    if(t->file_size){
        emit_string("{\"name\":");book_string(t->filename);
        emit_string(",\"size\":");emit_number(t->file_size);emit_char('}');
    }else emit_string("null");
    emit_string(",\"steps_total\":");emit_number(t->steps);
    emit_string(",\"errors_total\":");emit_number(t->errors);
    emit_string(",\"separation_changes\":{\"conservative\":");emit_number(t->changes[0]);
    emit_string(",\"transformative\":");emit_number(t->changes[1]);
    emit_string("},\"unified_changes\":");emit_number(t->changes[2]);
    emit_string(quick?",\"bonding\":{\"enabled\":":",\"bond_enabled\":");
    emit_string(t->enabled?"true":"false");
    emit_string(quick?",\"strength\":":",\"bond_strength\":");emit_number(t->strength);
    emit_string(quick?",\"threshold\":":",\"bond_threshold\":");emit_number(t->threshold);
    if(quick)emit_char('}');
    emit_string(",\"bond_changes\":");emit_number(t->bond);
}
static int read_plot(Span obj,Network *g,int quick){
    StudioTimeline *t=&g->plot;
    Span history=jfind(obj,"history"),row,file=jfind(obj,quick?"file":"file_info");
    Span counts=jfind(obj,"separation_changes"),bonds=quick?jfind(obj,"bonding"):obj;
    if(history.p&&*history.p!='[')return 0;
    const char *at=0;
    while(jnext(history,&at,0,&row)){
        if(t->count==500)return 0;
        StudioPoint *r=t->points+t->count++;
        if(!jnum(jfind(row,"tick"),UINT64_MAX,&r->tick)||
           !jget(row,"value",MASK,&r->value)||!jget(row,"mean",MASK,&r->mean))return 0;
    }
    if(file.p&&*file.p!='n'&&(!jcopy(jfind(file,"name"),t->filename,sizeof t->filename)||
       !jget(file,"size",1048576,&t->file_size)||!t->file_size))return 0;
    t->steps=trial.s.tick;
    Span steps=jfind(obj,"steps_total"),errs=jfind(obj,"errors_total"),flag=jfind(bonds,quick?"enabled":"bond_enabled");
    if((steps.p&&!jnum(steps,UINT64_MAX,&t->steps))||(errs.p&&!jnum(errs,UINT64_MAX,&t->errors))||
       (flag.p&&!bond_switch(flag,&t->enabled)))return 0;
    const char *keys[]={"conservative","transformative","unified_changes","bond_changes",quick?"strength":"bond_strength",quick?"threshold":"bond_threshold"};
    unsigned *values[]={t->changes,t->changes+1,t->changes+2,&t->bond,&t->strength,&t->threshold};
    for(unsigned i=0;i<6;i++){
        Span src=i<2?counts:i<4?obj:bonds;
        if(jfind(src,keys[i]).p&&!jget(src,keys[i],i<4?UINT32_MAX:100,values[i]))return 0;
    }
    return 1;
}
static int studio_seed_file(Project *p,const char *name,int text){
    unsigned *words=old,n=0;
    int extent=mc_blob_read(name,jzip,1048576);
    if(extent<=0)return 0;
    if(text){
        for(int i=0;i<extent;){
            char c=jzip[i];
            if(c==' '||c==','||c=='\n'||c=='\r'||c=='\t'){i++;continue;}
            if(i+1<extent&&c=='0'&&(jzip[i+1]=='x'||jzip[i+1]=='X'))i+=2;
            unsigned x=0,k=0;
            while(i<extent&&hex17(jzip[i])>=0){
                if(++k>6)return 0;
                x=x*16+hex17(jzip[i++]);
            }
            if(!k||n==10000)return 0;
            words[n++]=x;
        }
    }else{
        for(int i=0;i<extent&&i<1536;i+=3){
            unsigned x=jzip[i]<<16;
            if(i+1<extent)x|=jzip[i+1]<<8;
            if(i+2<extent)x|=jzip[i+2];
            words[n++]=x;
        }
    }
    if(!n)return 0;
    before(p);
    unsigned d=p->view.s.dimension;
    hex_init(&p->view.s,words,n,d);p->view.cursor=0;
    reset_network(0,d);
    if(!text){
        StudioTimeline *t=&live_network(0,d)->plot;
        for(unsigned i=0;i<MC_NAME&&name[i];i++)t->filename[i]=name[i];
        t->file_size=extent;
    }
    num("Loaded seed words ",n);nl();status(p);return 1;
}
static int studio12_command(Project *p,char **v,unsigned n){
    HexState *s=&p->view.s;
    if(n==2&&(str_eq(v[0],"seedfile")||str_eq(v[0],"hexfile"))){
        if(!studio_seed_file(p,v[1],str_eq(v[0],"hexfile")))print("Invalid seed file. No changes\n");
        return 1;
    }
    if(str_eq(v[0],"guardset")){
        unsigned i,d,x,y;
        if(n!=5||!address(v[1],s->count,&i)||!parse(v[2],10,32,&d)||!word24(v[3],&x)||!word24(v[4],&y)){
            print("guardset I DIM OLDHEX NEWHEX\n");return 1;
        }
        if(p->running||s->dimension!=d||s->cells[i]!=x){print("Stale cell or running. No changes\n");return 1;}
        lattice_edit(0,i,y);inspect(&p->view);return 1;
    }
    if(!str_eq(v[0],"samples"))return 0;
    StudioTimeline *t=&live_network(0,s->dimension)->plot;
    if(n==3&&(str_eq(v[1],"json")||str_eq(v[1],"csv"))){
        doc_reset();
        if(str_eq(v[1],"json"))studio_points(t);
        else{
            emit_string("tick,value,mean\n");
            for(unsigned i=0;i<t->count;i++){
                StudioPoint *r=t->points+i;emit_number(r->tick);emit_char(',');
                emit_number(r->value);emit_char(',');emit_number(r->mean);emit_char('\n');
            }
        }
        doc_save(v[2]);return 1;
    }
    if(n==2&&str_eq(v[1],"clear")){before(p);t->count=0;}
    num("Studio samples ",t->count);num("/500   Steps ",t->steps);nl();
    if(t->file_size){print(t->filename);num("  Bytes ",t->file_size);nl();}
    num("Flux ",t->changes[0]);num("  Wave ",t->changes[1]);num("  Unified ",t->changes[2]);nl();
    for(unsigned i=t->count>6?t->count-6:0;i<t->count;i++){
        StudioPoint *r=t->points+i;num("Tick ",r->tick);print("  ");hex(r->value);num("  Mean ",r->mean);nl();
    }
    print("samples csv|json FILE   samples clear\n");return 1;
}
