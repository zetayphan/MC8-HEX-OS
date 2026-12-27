/* Interchange with Studio's named V12.4 branch registry. Import stages
 * every frame and graph before replacing the project's named checkpoints. */
static int branch_label(const char *s){
    unsigned i=0;
    for(;s[i];i++){
        char c=s[i];
        if(i>=40||(!jdigit(c)&&!(c>='a'&&c<='z')&&!(c>='A'&&c<='Z')&&c!='_'&&c!='-'))return 0;
    }
    return i>0;
}
static void branch_metrics(struct spool *save,const HexState *x,const HexState *y,unsigned steps){
    unsigned n=x->count<y->count?x->count:y->count,changed=0,bits=0;
    uint64_t sum=0;
    for(unsigned i=0;i<n;i++){
        unsigned u=x->cells[i],v=y->cells[i];
        changed+=u!=v;bits+=bitcount(u^v);sum+=absd(u,v);
    }
    doc_reset();emit_string("{\"changed_cells\":");emit_number(changed);
    emit_string(",\"changed_bits\":");emit_number(bits);
    if(save){
        emit_string(",\"operations\":");emit_number(steps);
        emit_string(",\"mean_abs_difference\":");
        /* Python round(mean, 3) uses ties to even. */
        uint64_t milli=sum*1000/n,twice=sum*1000%n*2;
        if(twice>n||(twice==n&&(milli&1)))milli++;
        emit_number(milli/1000);
        if(milli%1000)emit_char('.');
        for(unsigned d=100;d&&milli%(d*10);d/=10)emit_char('0'+milli/d%10);
        emit_char('}');doc.buf[doc.n]=0;
        memcpy(save->metrics,doc.buf,doc.n+1);save->steps=steps;
    }else{
        Sample m={0};grid_entropy(&m,y);
        emit_string(",\"mean_absolute_difference\":");emit_number(sum/n);emit_char('.');
        uint64_t rem=sum%n;
        for(unsigned i=0;i<25;i++){rem*=10;emit_char('0'+rem/n);rem%=n;if(!rem)break;}
        emit_string(",\"equal_value_pairs\":");emit_number(m.equal);
        emit_string(",\"unique_values\":");emit_number(m.unique);
        emit_string(",\"count\":");emit_number(n);emit_char('}');
    }
}
static int branches_write(unsigned a,const char *file){
    if(count_kind(a,L_CHECK)>16){print("Studio V12.4 allows 16 branches\n");return 0;}
    doc_reset();emit_string("{\"format\":\"hex-v124-branches-1\",\"branches\":{");
    unsigned k=0;
    for(unsigned i=0;i<entries;i++){
        struct spool *r=&archive[i];
        if(r->owner!=a||r->kind!=L_CHECK)continue;
        if(!branch_label(r->name)){print("Use 1..40 letters, digits, _ or -\n");return 0;}
        if(k++)emit_char(',');
        emit_char('"');emit_string(r->name);emit_string("\":{\"frame\":");
        if(!read_record(i,&trial))return 0;
        unsigned start=doc.n;
        emit_native_graph(&trial,r->period,record_network(i,&trial));
        char digest[65];doc.buf[doc.n]=0;
        if(doc.full||!vj_digest((Span){doc.buf+start,doc.buf+doc.n},digest))return 0;
        emit_string(",\"hash\":\"");emit_string(digest);emit_string("\",\"tick\":");
        emit_number(trial.s.tick);emit_branch_info(r,0);emit_char('}');
    }
    emit_string("}}");return doc_save(file);
}
static int branches_read(unsigned a,const char *file,int check){
    if(!doc_read(file))return 0;
    const char *start=jwhite(doc.buf),*end=jskip(start,0);
    if(!end||*jwhite(end))return 0;
    Span root={start,end},map=jfind(root,"branches"),key,item;
    if(!jmatch(jfind(root,"format"),"hex-v124-branches-1")||!map.p||*map.p!='{')return 0;
    ImportSet *u=&unpacked;memset(u,0,sizeof *u);
    const char *cursor=0;
    while(jnext(map,&cursor,&key,&item)){
        char name[41],digest[65];unsigned period;uint64_t tick;
        Span frame=jfind(item,"frame");
        if(u->n>=16||!jcopy(key,name,sizeof name)||!branch_label(name)||
           !jnum(jfind(item,"tick"),UINT64_MAX,&tick)||!vj_digest(frame,digest)||
           !jmatch(jfind(item,"hash"),digest)||!decode_native(frame,&period)||
           trial.s.tick!=tick||!vj_controls(frame,trial.s.dimension)||
           !stage_record(a,L_CHECK,name,period)||!read_branch_info(item,&u->spool[u->n-1]))return 0;
    }
    unsigned protected=HISTORY_RESERVE+u->bytes,total=u->bytes,n=u->n;
    for(unsigned i=0;i<entries;i++){
        struct spool *r=&archive[i];
        if(r->kind==L_CHECK){if(r->owner==a)continue;protected+=r->size;}
        total+=r->size;n++;
    }
    if(protected>sizeof bank||total>sizeof bank||n>L_LIMIT)return 0;
    if(!check){
        forget_kind(a,L_CHECK);
        for(unsigned i=0;i<u->n;i++){
            struct spool r=u->spool[i];
            memcpy(bank+used_bank,jzip+r.start,r.size);r.start=used_bank;r.owner=a;r.serial=++next_id;
            archive[entries++]=r;used_bank+=r.size;
        }
    }
    num(check?"Verified branches ":"Loaded branches ",u->n);nl();return 1;
}
static int branches_command(unsigned a,char **v,unsigned n){
    if(n==3&&str_eq(v[1],"export")){
        if(!branches_write(a,v[2]))print("Branch export failed\n");
    }else if(n==3&&(str_eq(v[1],"import")||str_eq(v[1],"check"))){
        if(!branches_read(a,v[2],str_eq(v[1],"check")))print("Invalid archive or full. Unchanged\n");
    }else print("branches export|check FILE\nbranches import FILE replaces names\nbranch compare NAME NAME [FILE]\n");
    return 1;
}
