/* Compiler facilities shared by top-level code and imported modules.
 * One scanner runs at a time. A module is parsed once per compilation. */
typedef struct {int file;unsigned state;uint8_t exports[SYMBOLS];} Module;
static Module modules[20];
static unsigned module_count,import_depth;
static int module_id;
static void reset_imports(void){module_id=-1;module_count=import_depth=0;}
static void mark_export(unsigned id){if(module_id>=0)modules[module_id].exports[id]=1;}
static void compile_function(Function *f){
    need('(');f->arity=0;
    if(lex.tok!=')')do{
        if(f->arity>=MAX_ARGS){fail("Too many parameters");break;}
        unsigned arg=symbol();
        for(unsigned i=0;i<f->arity;++i)if(f->params[i]==arg)fail("Duplicate parameter");
        f->params[f->arity++]=arg;
    }while(take(',')&&!nx.err);
    need(')');unsigned after=emit(JMP,0,0);f->code=nx.ni;
    block(1);silent_op(emit(EMPTYVAL,0,0));emit(RET,0,0);fix(after);skip();
}
static int source_file(int index){
    if(index<0||index>=MC_FILES)return 0;
    struct mc_ramfile *f=&ramfiles[index];
    if(!f->used||f->binary||f->length>=MC_DATA||f->data[f->length])return 0;
    for(unsigned i=0;i<f->length;i++){
        unsigned char c=f->data[i];
        if((c<32&&c!='\n'&&c!='\r'&&c!='\t')||c>126)return 0;
    }
    return 1;
}
static int import_name(const char *name){
    unsigned n=length(name);
    if(n<5||n>44||!str_eq(name+n-4,".hex"))return 0;
    for(unsigned i=0;i<n-4;i++)
        if(!alpha(name[i])&&!digit(name[i])&&name[i]!='-')return 0;
    return ram_path(name);
}
static const char *archive_module(const char *name,int *file);
static void import_source(void){
    uint16_t names[24];unsigned count=0;
    if(take('{')){
        do{
            if(count==LEN(names)){fail("Import list too long");return;}
            unsigned id=symbol();
            for(unsigned i=0;i<count;i++)if(names[i]==id){fail("Duplicate named import");return;}
            names[count++]=id;
        }while(take(',')&&!nx.err);
        need('}');if(!keyword("from"))fail("Expected from");
    }
    if(nx.err||lex.tok!=STR||!import_name(nx.strings+lex.sid)){fail("Expected filename.hex");return;}
    int file=-1;
    const char *src=archive_module(nx.strings+lex.sid,&file);
    if(!src){
        file=ram_index(nx.strings+lex.sid);
        if(source_file(file))src=ramfiles[file].data;
    }
    scan();
    if(!src){fail("Missing or invalid module");return;}
    if(import_depth>=8){fail("Import depth exceeded");return;}
    unsigned index=0;
    while(index<module_count&&modules[index].file!=file)index++;
    if(index==module_count){
        if(index==LEN(modules)){fail("Too many modules");return;}
        modules[index].file=file;modules[index].state=1;
        for(unsigned i=0;i<SYMBOLS;i++)modules[index].exports[i]=0;
        module_count++;
        Scanner saved=lex;int old=module_id;unsigned ln=nx.line;
        module_id=index;import_depth++;
        lex=(Scanner){.s=src,.line=1};
        scan();statements(0,0);
        if(lex.tok)fail("Unexpected module brace");
        lex=saved;module_id=old;import_depth--;
        if(nx.err)return;
        nx.line=ln;modules[index].state=2;
    }else if(modules[index].state==1){fail("Circular module import");return;}
    for(unsigned i=0;i<count;i++)if(!modules[index].exports[names[i]])fail("Not exported by module");
}
