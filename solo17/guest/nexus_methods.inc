/* Object and exception opcodes run against per-machine bounded arrays.
 * A frame owns its return address and the sizes of the handler/binding stacks. */
static Field *member(Value object,unsigned id,int create){
    if(object.type!=OBJECT){fail("Expected object");return 0;}
    for(unsigned i=0;i<nx.nfields;i++){
        Field *f=&nx.fields[i];if(f->obj==object.start&&f->id==id)return f;
    }
    if(!create){fail("Unknown property");return 0;}
    if(nx.nfields>=LEN(nx.fields)){fail("Object field limit");return 0;}
    Field *f=&nx.fields[nx.nfields++];
    f->obj=object.start;f->id=id;return f;
}
static Method *resolve(unsigned cls,unsigned id,int init){
    for(unsigned level=0;cls&&level<SYMBOLS;level++){
        for(unsigned i=0;i<nx.nm;i++){
            Method *m=&nx.methods[i];
            if(m->cls==cls&&(init?str_eq(nx.names[m->id],"init"):m->id==id))return m;
        }
        cls=nx.classes[cls-1].parent;
    }
    return 0;
}
static void invoke(const Function *f,unsigned argc,unsigned receiver,unsigned owner,int construct){
    if(nx.nf==FRAMES||f->arity!=argc){fail("Nesting or argument count");return;}
    unsigned bottom=nx.sp-argc;
    nx.callers[nx.nf++]=(Frame){nx.ip,nx.nv,bottom-(!!receiver&&!construct),receiver,owner,construct,nx.nh,nx.nb,nx.depth,nx.mark};
    nx.ip=f->code;
    for(unsigned i=0;i<argc;i++){
        Variable *v=lookup(f->params[i],1);
        if(v)v->v=nx.stack[bottom+i];
    }
    nx.sp=nx.callers[nx.nf-1].top;
}
static void send_method(unsigned id,unsigned argc){
    if(argc>=nx.sp){fail("Missing receiver");return;}
    Value obj=nx.stack[nx.sp-argc-1];
    if(obj.type!=OBJECT&&obj.type!=SUPER){fail("Expected method receiver");return;}
    Method *m=resolve(obj.type==SUPER?obj.size:nx.instances[obj.start],id,0);
    if(!m){fail("Unknown method");return;}
    invoke(&m->func,argc,obj.start,m->cls,0);
}
static void call(unsigned id,unsigned argc){
    if(argc>nx.sp){fail("Missing arguments");return;}
    Function *f=&nx.functions[id];
    if(f->code){invoke(f,argc,0,0,0);return;}
    if(nx.classes[id].defined){
        if(nx.no+1>=LEN(nx.instances)){fail("Object limit");return;}
        unsigned obj=++nx.no;nx.instances[obj]=id+1;
        Method *m=resolve(id+1,0,1);
        if(m)invoke(&m->func,argc,obj,m->cls,1);
        else if(argc)fail("Constructor takes no arguments");
        else push((Value){.type=OBJECT,.start=obj});
        return;
    }
    nx.sp-=argc;Value v=builtin(nx.names[id],nx.stack+nx.sp,argc);
    if(!nx.err)push(v);
}
static void bind_exception(unsigned id){
    if(nx.nb>=LEN(nx.bindings)){fail("Exception binding limit");return;}
    unsigned previous=nx.nv;Variable *v=lookup(id,1);
    if(!v)return;
    Binding *b=&nx.bindings[nx.nb++];
    b->pos=v-nx.vars;b->created=nx.nv>previous;
    if(!b->created)b->old=v->v;
    v->v=nx.thrown;
}
static void unbind(void){
    if(!nx.nb){fail("Missing catch binding");return;}
    Binding b=nx.bindings[--nx.nb];
    if(b.pos>=nx.nv){fail("Invalid catch scope");return;}
    if(!b.created)nx.vars[b.pos].v=b.old;
    else{
        for(unsigned i=b.pos+1;i<nx.nv;i++)nx.vars[i-1]=nx.vars[i];
        --nx.nv;
    }
}
static void rescue(void){
    Handler h=nx.traps[--nx.nh];
    const char *reason=nx.err;nx.err=0;
    if(!nx.throwing)nx.thrown=string(reason,length(reason));
    nx.throwing=0;
    while(nx.nf>h.frame){
        Frame caller=nx.callers[--nx.nf];
        nx.nv=caller.vars;nx.nb=caller.bindings;nx.depth=caller.depth;nx.mark=caller.mark;
    }
    while(nx.nb>h.bindings)unbind();
    nx.ip=h.ip;nx.sp=h.top;
}
