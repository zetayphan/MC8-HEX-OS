/* Resolve identifier, property and index paths against a selected VM frame.
   This is data inspection only. Calls, arithmetic and assignments are rejected. */
static unsigned chart_style,chart_point;
static void nx_range(unsigned *begin,unsigned *end){
    unsigned depth=frame_skip>nx.nf?nx.nf:nx.nf-frame_skip;
    *begin=depth?nx.callers[depth-1].vars:0;
    *end=depth<nx.nf?nx.callers[depth].vars:nx.nv;
}
static int nx_identifier(const char **p,char *key){
    if(!alpha(**p))return 0;
    unsigned n=0;
    while(alpha(**p)||digit(**p)){
        if(n==31)return 0;
        key[n++]=*(*p)++;
    }
    key[n]=0;return 1;
}
static int nx_resolve(const char *s,Value *out){
    unsigned first,last;nx_range(&first,&last);char key[128];
    if(!nx_identifier(&s,key))return 0;
    Variable *v=0;
    for(unsigned i=first;i<last;i++)if(str_eq(nx.names[nx.vars[i].id],key))v=nx.vars+i;
    if(!v&&!nx.running)for(unsigned i=0;i<nx.nlast;i++)if(str_eq(nx.names[nx.last[i].id],key))v=nx.last+i;
    unsigned depth=frame_skip>nx.nf?nx.nf:nx.nf-frame_skip;
    if(v)*out=v->v;
    else if(depth&&str_eq(key,"this")&&nx.callers[depth-1].object)
        *out=(Value){.type=OBJECT,.start=nx.callers[depth-1].object};
    else return 0;
    for(unsigned level=0;*s&&level<24;level++){
        if(*s=='.'){
            s++;if(!nx_identifier(&s,key)||out->type!=OBJECT)return 0;
            unsigned j=0;
            for(;j<nx.nfields;j++){
                Field *f=nx.fields+j;
                if(f->obj==out->start&&str_eq(nx.names[f->id],key)){*out=f->value;break;}
            }
            if(j==nx.nfields)return 0;
            continue;
        }
        if(*s!='[')return 0;
        s++;int index=0,text=*s=='\''||*s=='"';
        if(text){
            char quote=*s++;unsigned n=0;
            while(*s&&*s!=quote){
                if(n==sizeof key-1)return 0;
                key[n++]=*s++;
            }
            if(*s!=quote)return 0;
            s++;key[n]=0;
        }else{
            int negative=*s=='-';if(negative)s++;
            if(!digit(*s))return 0;
            while(digit(*s)){index=index*10+*s++-'0';if(index>1000000)return 0;}
            if(negative)index=-index;
        }
        if(*s!=']')return 0;
        s++;
        if(out->type==DICT){
            unsigned j=out->size;
            for(;j;j--){
                unsigned i=out->start+(j-1)*2;Value k=nx.items[i];
                if(text?(k.type==TEXT&&str_eq(strval(k),key)):(k.type==NUMBER&&k.x==index)){
                    *out=nx.items[i+1];break;
                }
            }
            if(!j)return 0;
        }else{
            int n=out->type==MATRIX?out->rows:out->size;
            if(index<0)index+=n;
            if(text||index<0||index>=n)return 0;
            if(out->type==MATRIX)*out=(Value){.type=SERIES,.start=out->start+index*out->cols,.size=out->cols};
            else if(out->type==SERIES)*out=(Value){.x=data(*out)[index]};
            else if(out->type==MIXED)*out=nx.items[out->start+index];
            else return 0;
        }
    }
    return !*s;
}
static void nx_details(Value v,unsigned offset){
    const char *types[]={"number","series","text","boolean","object","super","matrix","list","dictionary","none"};
    print(types[v.type]);print("  ");
    if(v.type==OBJECT){
        print(repr(v,nx_scratch));putc('\n');
        for(unsigned i=0;i<nx.nfields;i++)if(nx.fields[i].obj==v.start){
            print(nx.names[nx.fields[i].id]);print(" = ");show(nx.fields[i].value);putc('\n');
        }
    }else if(v.type==SERIES||v.type==MATRIX){
        if(v.type==MATRIX){print_num(v.rows);putc('x');print_num(v.cols);putc('\n');}
        print_num(v.size);print(" numbers\n");
        if(v.size){
            double *p=data(v),lo=p[0],hi=p[0];
            for(unsigned i=1;i<v.size;i++){if(p[i]<lo)lo=p[i];if(p[i]>hi)hi=p[i];}
            char buf[40];print("Min ");fmt(buf,lo);print(buf);print("  Max ");fmt(buf,hi);print(buf);
            print("  Mean ");fmt(buf,total(p,v.size)/v.size);print(buf);putc('\n');
            for(unsigned i=offset;i<v.size&&i<offset+32;i++){
                print_num(i);print("  ");fmt(buf,p[i]);print(buf);putc((i-offset)%3==2?'\n':' ');
            }
        }
        putc('\n');
    }else if(v.type==TEXT){
        print_num(v.size);print(" bytes  ");
        for(unsigned i=offset;i<v.size&&i<offset+512;i++)putc(strval(v)[i]);
        putc('\n');
    }else{show(v);putc('\n');}
}
static int inspector_command(const char *s){
    const char *a;
    if((a=prefix(s,"inspect"))||(a=prefix(s,"graphvar"))){
        if(!*a){print("inspect NAME [OFFSET] / inspect obj.field\ninspect list[2] / inspect map[\"key\"]\ngraphvar PATH  / frame DEPTH / until LINE\n");return 1;}
        char path[128];unsigned k=0;
        while(*a&&*a!=' '&&k<sizeof path-1)path[k++]=*a++;
        path[k]=0;a=spaces(a);int offset=*a?parse_num(&a):0;Value v;
        if(offset<0||*a||!nx_resolve(path,&v)){print("No such value in this frame\n");return 1;}
        if(*s=='g'){
            if((v.type!=SERIES&&v.type!=MATRIX)||v.size<2)print("Choose a numeric series\n");
            else{chart(data(v),v.size);screen_mode=0;chart_point=0;print("Plot copied\n");}
        }else nx_details(v,offset);
        return 1;
    }
    if((a=prefix(s,"frame"))){
        int n=parse_num(&a);
        if(n<0||(unsigned)n>nx.nf||*a){print("frame 0 for current, 1 for caller\n");return 1;}
        frame_skip=n;unsigned start,end;nx_range(&start,&end);
        print("Frame ");print_num(n);putc('\n');
        for(unsigned i=start;i<end;i++){print(nx.names[nx.vars[i].id]);print(" = ");show(nx.vars[i].v);putc('\n');}
        return 1;
    }
    if((a=prefix(s,"style"))){
        const char *styles[]={"line","bars","points"};
        for(unsigned i=0;i<LEN(styles);i++)if(str_eq(a,styles[i])){
            chart_style=i;screen_mode=0;print(styles[i]);putc('\n');return 1;
        }
        print("style line / bars / points\n");return 1;
    }
    if((a=prefix(s,"until"))){
        int line=parse_num(&a);
        if(line<=0||*a||nx.delay||nx.detached){print("until LINE on ready or paused code\n");return 1;}
        run_until=line;
        if(nx.running)resume_execution(0);
        else run(nx.source,0);
        if(!nx.running)run_until=0;
        return 1;
    }
    return 0;
}
