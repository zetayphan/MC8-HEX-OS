/* A V8 shell script runs the workbench parser on each line, retaining its
   tab's values. A private source copy survives commands that load other files.
   Structured R9 files continue to run as a single checked HEX program. */
static unsigned tp_in_script;
static int tp_shell_script(Project *p,const char *name){
    static char file[TP_FUNCTIONS],input[TP_CMD+1],token[TP_CMD+1];
    static Args row;
    const char *src=tp_read_script(name);
    if(!src||tp_len(src)>=sizeof file)return 0;
    memcpy(file,src,tp_len(src)+1);
    if(tp_parse(tp_codes,file)){
        for(unsigned i=0;i<tp_codes->count;i++){
            unsigned kind=tp_codes->rows[i].kind;
            if(kind==TP_DEF||kind==TP_REPEAT||kind==TP_IF)return tp_block(1,0,file,1);
        }
    }
    unsigned line=0,width=0;
    for(char *at=file;*at;at++){
        if(*at=='\n'){line++;width=0;continue;}
        if(line>=500||++width>TP_CMD){print("Script limit 500 lines, 2048 bytes per line\n");return 0;}
    }
    tp_in_script=1;tp_budget=500;
    char *at=file;line=0;
    int ok=1;
    while(*at){
        line++;
        char *raw=at;
        while(*at&&*at!='\n')at++;
        if(*at)*at++=0;
        const char *s=tp_ws(raw);
        if(!*s||*s=='#')continue;
        num("[",line);print("] ");print(s);nl();
        if(!tp_line_tokens(&row,s,input,token)||!tp_child(p,&row,1)||tp_buf[tp_capture-1].overflow){
            num("Script stopped at line ",line);nl();ok=0;break;
        }
    }
    tp_in_script=0;
    if(ok)print("Script complete\n");
    return ok;
}
