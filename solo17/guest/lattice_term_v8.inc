static const char *tp_read_script(const char *name){
    static char source[TP_FUNCTIONS];
    int len=mc_blob_read(name,(uint8_t*)source,TP_FUNCTIONS-1);
    if(len>=0){source[len]=0;return tp_len(source)==(unsigned)len?source:0;}
    const char *shortname=name,*prefix="experiments/";
    while(*prefix&&*prefix==*shortname){prefix++;shortname++;}
    if(*prefix)shortname=name;
    for(unsigned j=0;j<sizeof examples/sizeof *examples;j++)
        if(str_eq(examples[j].name,shortname))return examples[j].text;
    return 0;
}
/* Browser V8 interchange. The editor is a per-terminal draft. The project
   file set is shared, and imports stage both scripts and the cube first. */
typedef struct {char name[61],code[TP_SRC];} TpSource;
typedef struct {char title[33];unsigned n,current;TpSource src[48];} TpFiles;
static TpFiles tp_files,tp_pending;
static unsigned tp_view=7; /* Shell, with no graphics panel */
int terminal_panel14(void){APP11_SCOPE(A_TERM,7)
    return tp_view;
}
/* Clicking a panel is navigation. Keep it out of command recall and logs. */
void terminal_show14(unsigned panel){APP11_VOID(A_TERM)
    if(panel<=7)tp_view=panel;
}
static char tp_undo[8][TP_SRC];
static int tp_name_ok(const char *s,int script){
    unsigned n=tp_len(s);
    if(!n||n>(script?60:32))return 0;
    for(unsigned i=0;i<n;i++){
        char c=s[i];
        if((c>='a'&&c<='z')||(c>='A'&&c<='Z')||tp_isdigit(c)||c=='_'||c=='-'||(script&&i&&c=='.'))continue;
        return 0;
    }
    if(!script)return 1;
    return n>4&&s[n-4]=='.'&&(s[n-3]|32)=='h'&&(s[n-2]|32)=='e'&&(s[n-1]|32)=='x';
}
static void tp_quote(const char *s){
    emit_char('"');
    for(;*s;s++){
        if(*s=='\n')emit_string("\\n");
        else if(*s=='\r')emit_string("\\r");
        else if(*s=='\t')emit_string("\\t");
        else if(*s=='\f')emit_string("\\f");
        else if(*s=='\b')emit_string("\\b");
        else{
            if(*s=='"'||*s=='\\')emit_char('\\');
            emit_char((unsigned char)*s<32?' ':*s);
        }
    }
    emit_char('"');
}
static int tp_fileid(TpFiles *collection,const char *name){
    for(unsigned i=0;i<collection->n;i++)if(str_eq(collection->src[i].name,name))return (int)i;
    return -1;
}
static int tp_files_read12(Span root,TpFiles *tmp){
    Span scripts=jfind(root,"project"),files=jfind(scripts,"files"),key,val;
    char current[61];const char *it=0;
    if(!jcopy(jfind(scripts,"current"),current,sizeof current)||!files.p||*files.p!='{')return 0;
    tmp->n=0;
    while(jnext(files,&it,&key,&val)){
        if(tmp->n==48)return 0;
        TpSource *f=tmp->src+tmp->n;
        if(!jcopy(key,f->name,sizeof f->name)||!tp_name_ok(f->name,1)||
           tp_fileid(tmp,f->name)>=0||!jcopy(val,f->code,TP_SRC))return 0;
        tmp->n++;
    }
    int index=tp_fileid(tmp,current);
    if(index<0)return 0;
    tmp->current=index;return 1;
}
static unsigned tp_generation12=1;
static void tp_fresh12(TpState *);
static void tp_link12(TpState *);
static int tp_v8_decode(const char *path,Project *p){
    if(!doc_read(path))return 0;
    const char *start=jwhite(doc.buf),*end=jskip(start,0),*it=0;
    if(!end||*jwhite(end))return 0;
    Span root={start,end};TpFiles *tmp=&tp_pending;
    if(!jmatch(jfind(root,"format"),"hex-project-8")||
       !jcopy(jfind(root,"name"),tmp->title,sizeof tmp->title)||!tp_name_ok(tmp->title,0)||!tp_files_read12(root,tmp))return 0;
    unsigned period;Span snapshot=jfind(root,"snapshot");
    if(!jmatch(jfind(snapshot,"format"),"hex-studio-v4-state-1")||
       !decode_frame(snapshot,0,0,&period))return 0;
    tp_generation12++;
    before(p);p->view=trial;p->period=period;tp_files=*tmp;
    return 1;
}
static void tp_editor_load(TpState *s,const char *code){
    memcpy(tp_undo[tp_index],s->editor,tp_len(s->editor)+1);
    memcpy(s->editor,code,tp_len(code)+1);
    tp_rewind(s,1);tp_view=1;tp_fresh12(s);tp_link12(s);
}
#include "lattice_term_edit12.inc"
static int tp_v8(Project *p,TpState *s,char **v,unsigned n){
    TpFiles *f=&tp_files;
    int extra=tp_collection12(s,v,n);if(extra>=0)return extra;
    if(!n||str_eq(*v,"list")){
        print("Project ");print(*f->title?f->title:"mc8");nl();
        for(unsigned i=0;i<f->n;i++){
            num(i==f->current?"* ":"  ",i+1);print("  ");print(f->src[i].name);
            num("  bytes ",tp_len(f->src[i].code));nl();
        }
        if(!n)print("v8 new NAME / put FILE.hex / open N / drop N\nv8 export FILE / import FILE / list\n");
        return 1;
    }
    if(n!=2)return 0;
    if(str_eq(*v,"new")&&tp_name_ok(v[1],0)){
        memcpy(f->title,v[1],tp_len(v[1])+1);f->n=f->current=0;tp_generation12++;
        print("New project\n");return 1;
    }
    if(str_eq(*v,"put")&&tp_name_ok(v[1],1)){
        int i=tp_fileid(f,v[1]);if(i<0){if(f->n==48)return 0;i=f->n++;}
        f->current=i;memcpy(f->src[i].name,v[1],tp_len(v[1])+1);
        memcpy(f->src[i].code,s->editor,tp_len(s->editor)+1);
        tp_link12(s);tp_sync12(s);print("Stored script\n");return 1;
    }
    if(str_eq(*v,"open")||str_eq(*v,"drop")){
        unsigned i;if(!parse(v[1],10,f->n,&i)||!i)return 0;
        if(str_eq(*v,"open")){f->current=i-1;tp_editor_load(s,f->src[i-1].code);print("Editor loaded\n");}
        else{for(unsigned j=i;j<f->n;j++)f->src[j-1]=f->src[j];f->n--;f->current=0;tp_generation12++;print("Dropped\n");}
        return 1;
    }
    if(str_eq(*v,"import")){
        if(!tp_v8_decode(v[1],p)){print("Invalid V8 project\n");return 1;}
        tp_editor_load(s,f->src[f->current].code);print("V8 project loaded. Scripts idle\n");return 1;
    }
    if(str_eq(*v,"export")&&f->n){
        doc_reset();emit_string("{\"format\":\"hex-project-8\",\"name\":");
        tp_quote(*f->title?f->title:"mc8");
        emit_string(",\"project\":{\"current\":");tp_quote(f->src[f->current].name);
        emit_string(",\"files\":{");
        for(unsigned i=0;i<f->n;i++){
            if(i)emit_char(',');
            tp_quote(f->src[i].name);emit_char(':');tp_quote(f->src[i].code);
        }
        emit_string("}},\"snapshot\":");emit_frame(&p->view,p->period,2);emit_char('}');
        return doc_save(v[1]);
    }
    return 0;
}
static int tp_edit_more(TpState *s,char **v,unsigned n){
    char *code=s->editor,*undo=tp_undo[tp_index];
    if(n==1&&(str_eq(*v,"type")||str_eq(*v,"on")||str_eq(*v,"off"))){
        if(str_eq(*v,"off")){tp_edit12[tp_index].ed.enabled=0;print("Command mode\n");}
        else {tp_focus12(s);print("Editing. Ctrl+Enter run / Esc commands\n");}
        return 1;
    }
    if(n==1&&str_eq(*v,"redo")){tp_reverse12(s,1);return 1;}
    if(n==1&&str_eq(v[0],"undo")){
        if(tp_edit12[tp_index].count&&tp_edit12[tp_index].signature==tp_sig12(code)){tp_reverse12(s,0);return 1;}
        static char swapbuf[TP_SRC];memcpy(swapbuf,code,TP_SRC);
        memcpy(code,undo,TP_SRC);memcpy(undo,swapbuf,TP_SRC);
        tp_apply12(s);print("Draft swapped\n");return 1;
    }
    if(n==2&&str_eq(*v,"save")&&tp_len(code)>=MC_DATA){
        print(mc_blob_write(v[1],(uint8_t*)code,tp_len(code))>=0?"Source saved\n":"Use a new filename\n");return 1;
    }
    if(n==1&&str_eq(*v,"check")){
        if(tp_parse(tp_codes,code))print("Block structure OK\n");
        else{num("Invalid block at line ",tp_fault);nl();}
        return 1;
    }
    if(n>=2&&(str_eq(*v,"edit")||str_eq(*v,"del")||str_eq(*v,"insert"))){
        unsigned i,line=1,from=0;
        if(!parse(v[1],10,500,&i)||!i)return 0;
        while(code[from]&&line<i)if(code[from++]=='\n')line++;
        if(line!=i)return 0;
        unsigned to=from,len=0;static char text[TP_CMD+2];
        if(!str_eq(*v,"insert")){
            while(code[to]&&code[to]!='\n')to++;
            if(code[to])to++;
        }
        if(!str_eq(*v,"del")){
            if(!join_words(v+2,n-2,text))return 0;
            len=tp_len(text);text[len++]='\n';
        }
        if(from+len+tp_len(code+to)>=TP_SRC)return 0;
        memcpy(undo,code,tp_len(code)+1);memcpy(code+from,text,len);
        memcpy(code+from+len,undo+to,tp_len(undo+to)+1);tp_rewind(s,0);
        print("Edited\n");return 1;
    }
    if(n&&(str_eq(*v,"add")||str_eq(*v,"new")||str_eq(*v,"open")))memcpy(undo,code,tp_len(code)+1);
    return -1;
}
#include "lattice_term_cli.inc"
#include "lattice_term_panel.inc"
/* Keep the first data row at y+22 so the mouse grid and text agree. */
static void tp_panel_hint(int x,int y,int w,const char *command){
    if(w>=42+6*(int)tp_len(command)){
        native_text(x+6,y+22,"Try",1,0x8ba8c5);
        x+=26;
    }
    native_text(x+6,y+22,command,1,0xb6d3ec);
}
static int tp_panel(int x,int y,int w,int h){
    if(!tp_view||tp_view==7||w<120||h<40)return 0;
    rect(x,y,w,h,0x081726);
    rect(x,y,w,17,0x152e45);
    if(tp_view==6){
        tp_mark_draw(x,y,w,h);
        if(!tp_marks.n)tp_panel_hint(x,y,w,"marks capture");
        return 1;
    }
    if(tp_view==5){tp_inspector(x,y,w,h);return 1;}
    if(tp_view==4){
        tp_stream_draw(x,y,w,h);
        if(!tp_stream.taken&&!tp_stream.active)tp_panel_hint(x,y,w,"watch 1 10");
        return 1;
    }
    TpState *s=&tp_tab()->data;
    TpEdit12 *edit=tp_edit12+tp_index;
    if(tp_view==1&&edit->ed.enabled){
        const char *name=tp_bound12(edit)?tp_files.src[edit->slot-1].name:"HEX draft";
        char title[8+sizeof tp_files.src[0].name]="Tab 1 / ";
        title[4]+=(char)tp_index;
        memcpy(title+8,name,tp_len(name)+1);
        edpaint(&edit->ed,s->editor,x,y,w,h,w>=166?title:name,s->breaks,TP_LINES);
        return 1;
    }
    native_text(x+w-37,y+5,"Tab",1,0x9cbad5);
    native_num(x+w-13,y+5,tp_index+1,1,0xe0efff);
    if(tp_view==1){
        native_text(x+5,y+5,"HEX source",1,0x60dbca);
        if(w>=206)native_text(x+78,y+5,"Click to edit",1,0x9cbad5);
        if(!*s->editor){tp_panel_hint(x,y,w,"editor type");return 1;}
    }else if(tp_view==2){
        native_text(x+5,y+5,w>=139?"Offset":"Bytes",1,0x60dbca);
        if(w>=139)native_text(x+56,y+5,"Bytes",1,0x60dbca);
        if(w>=194)native_text(x+101,y+5,"Changed",1,0xffaf83);
        if(!bytes.size){tp_panel_hint(x,y,w,"binary fromcells");return 1;}
    }else{
        native_text(x+5,y+5,w>=140?"Watch":"Watch / hex",1,0x60dbca);
        if(w>=140)native_text(x+69,y+5,"Hex",1,0x60dbca);
        if(!s->watch_count){tp_panel_hint(x,y,w,"debug watch 0");return 1;}
    }
    unsigned line=tp_line_number(s->editor,s->pc),start=tp_first_line(s),i=1;
    const char *src=s->editor;
    while(*src&&i<start){if(*src=='\n'||*src==';')i++;src++;}
    unsigned offset=tp_first_byte(w);
    uint8_t *live=tp_bytes(0),*oldbytes=tp_bytes(1);
    for(int row=0,top=y+22;top+11<=y+h;row++,top+=13){
        if(tp_view==1){
            if(!*src)break;
            if(i==line)rect(x+2,top-2,w-4,12,0x164368);
            native_num(x+5,top,i,1,i<=TP_LINES&&s->breaks[i]?0xff7573:0x8ba8c5);
            char text[128];unsigned col=0;
            while(*src&&*src!='\n'&&*src!=';'){
                if(43+col*6u<(unsigned)w&&col<127)text[col++]=*src;
                src++;
            }
            text[col]=0;native_text(x+34,top,text,1,0xd7e6fa);
            if(*src)src++;
            i++;
        }else if(tp_view==2){
            if(offset>=bytes.size)break;
            native_num(x+5,top,offset,1,0x80a3bf);
            for(int tx=x+56;tx+15<=x+w&&offset<bytes.size;tx+=19,offset++){
                const char *d="0123456789ABCDEF";uint8_t b=live[offset];
                char text[3]={d[b>>4],d[b&15],0};
                if(offset==tp_offset[tp_index])rect(tx-1,top-2,15,12,0x164368);
                native_text(tx,top,text,1,b!=oldbytes[offset]?0xff966f:0xd7e6fa);
            }
        }else{
            if((unsigned)row>=s->watch_count)break;
            unsigned index=s->watch[row];
            native_num(x+5,top,index,1,0x80a3bf);
            if(index<apps[1].view.s.count){
                unsigned value=apps[1].view.s.cells[index];
                rect(x+48,top,16,8,value);tp_hex_label(x+69,top,value,0xd7e6fa);
            }else native_text(x+39,top,"Outside grid",1,0xffaf83);
        }
    }
    return 1;
}
