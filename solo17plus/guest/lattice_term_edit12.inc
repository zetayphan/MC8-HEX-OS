/* Terminal Pro X 8 script collection, local-storage draft and page state.
   The typed source belongs to this tab. Only an explicitly bound script
   can be updated in the active project. */
#include "editor12.h"
typedef struct {
    Edit12 ed;
    unsigned begin,count,at,revision,slot,signature;
    struct {unsigned off,where,old,n,anchor,pos;} journal[96];
    char pool[2*TP_SRC];
} TpEdit12;
static TpEdit12 tp_edit12[8];
static unsigned tp_divided12=1;
int terminal_expanded12(void){APP11_SCOPE(A_TERM,0)
    return !tp_divided12&&tp_view&&tp_view!=7;
}
int terminal_typing14(void){APP11_SCOPE(A_TERM,0)
    const Edit12 *e=&tp_edit12[tp_index].ed;
    if(tp_view!=1||!e->enabled)return 0;
    return e->finding?2:1;
}
static const char *const tp_pages12[]={"terminal","editor","bytes","terminal","terminal","inspector","timeline"};
static unsigned tp_sig12(const char *src){
    unsigned hash=2166136261u;
    for(;*src;src++)hash=(hash^(unsigned char)*src)*16777619u;
    return hash;
}
static void tp_link12(TpState *d){
    TpEdit12 *e=tp_edit12+tp_index;
    e->revision=tp_generation12;e->slot=tp_files.current+1;
    e->signature=tp_sig12(d->editor);
}
static int tp_bound12(TpEdit12 *e){
    return e->revision==tp_generation12&&e->slot&&e->slot<=tp_files.n;
}
static void tp_fresh12(TpState *d){
    TpEdit12 *e=tp_edit12+tp_index;
    e->ed=(Edit12){0};e->count=e->at=e->slot=0;e->signature=tp_sig12(d->editor);
}
static void tp_sync12(TpState *d){
    TpEdit12 *e=tp_edit12+tp_index;
    if(!tp_bound12(e))return;
    TpSource *s=tp_files.src+e->slot-1;
    memcpy(s->code,d->editor,tp_len(d->editor)+1);
    tp_files.current=e->slot-1;
    for(unsigned i=0;i<8;i++)if(i!=tp_index&&tp_edit12[i].slot==e->slot)tp_edit12[i].slot=0;
}
static void tp_record12(void *owner,unsigned a,unsigned b,const char *insert,unsigned n){
    TpState *d=owner;TpEdit12 *e=tp_edit12+tp_index;
    unsigned off=0;
    if(e->at){__typeof__(e->journal[0]) *p=e->journal+e->at-1;off=p->off+p->old+p->n;}
    while(e->at&&(e->at==96||off+b-a+n>sizeof e->pool)){
        unsigned bytes=e->journal[0].old+e->journal[0].n;
        for(unsigned j=bytes;j<off;j++)e->pool[j-bytes]=e->pool[j];
        for(unsigned j=1;j<e->at;j++){
            e->journal[j-1]=e->journal[j];e->journal[j-1].off-=bytes;
        }
        off-=bytes;e->at--;
    }
    e->journal[e->at++]=(__typeof__(e->journal[0])){off,a,b-a,n,e->ed.anchor,e->ed.pos};
    memcpy(e->pool+off,d->editor+a,b-a);memcpy(e->pool+off+b-a,insert,n);
    e->count=e->at;
    memcpy(tp_undo[tp_index],d->editor,tp_len(d->editor)+1);
}
static void tp_apply12(TpState *d){
    tp_rewind(d,0);
    tp_edit12[tp_index].signature=tp_sig12(d->editor);
    tp_sync12(d);
}
static void tp_reverse12(TpState *d,int redo){
    TpEdit12 *e=tp_edit12+tp_index;
    if(e->signature!=tp_sig12(d->editor)){tp_fresh12(d);return;}
    if(redo?e->at>=e->count:!e->at){print("End of edit history\n");return;}
    __typeof__(e->journal[0]) *r=e->journal+e->at-!redo;
    unsigned from=r->where,drop=redo?r->old:r->n,put=redo?r->n:r->old,len=tp_len(d->editor);
    if(from+drop>len||len-drop+put>=TP_SRC)return;
    char *tmp=tp_undo[tp_index];
    memcpy(tmp,d->editor,len+1);
    memcpy(d->editor+from,e->pool+r->off+(redo?r->old:0),put);
    memcpy(d->editor+from+put,tmp+from+drop,len-from-drop+1);
    if(redo){e->at++;e->ed.anchor=e->ed.pos=from+put;}
    else {e->at--;e->ed.pos=r->pos;e->ed.anchor=r->anchor;}
    tp_apply12(d);
}
static void tp_focus12(TpState *d){
    TpEdit12 *e=tp_edit12+tp_index;
    if(e->signature!=tp_sig12(d->editor))tp_fresh12(d);
    e->ed.enabled=1;e->ed.finding=0;tp_view=1;
}
static void tp_toggle12(TpState *d,unsigned line){
    if(line&&line<=TP_LINES){
        d->breaks[line]^=1;d->stopped=0;
        num(d->breaks[line]?"Break line ":"Cleared line ",line);nl();
    }
}
int terminal_key12(unsigned scan,unsigned mods,char ch){APP11_SCOPE(A_TERM,0)
    if(tp_view!=1||!tp_edit12[tp_index].ed.enabled)return 0;
    TpState *d=&tp_tab()->data;
    TpEdit12 *e=tp_edit12+tp_index;
    if(e->signature!=tp_sig12(d->editor))tp_focus12(d);
    int action=edpress(&e->ed,d->editor,TP_SRC,scan,mods,ch,tp_record12,d);
    if(!action)return 0;
    if(!e->ed.enabled){print("Command mode\n");return 1;}
    switch(action){
    case ED_EDIT:tp_apply12(d);break;
    case ED_FULL:print("Source limit 32768 bytes\n");break;
    case ED_UNDO:case ED_REDO:tp_reverse12(d,action==ED_REDO);break;
    case ED_STEP:tp_step(d,1,0);break;
    case ED_BACK:tp_rewind(d,0);break;
    case ED_TO:case ED_BREAK:tp_toggle12(d,tp_line_number(d->editor,e->ed.pos));break;
    case ED_RUN:tp_step(d,2000,1);break;
    case ED_SAVE:
        if(tp_bound12(e)){tp_sync12(d);print("Stored script in project\n");}
        else print("Use Esc then v8 put NAME.hex or editor save FILE\n");
        break;
    case ED_PREV:case ED_NEXT:
        if(tp_files.n){
            unsigned n=tp_files.n;
            tp_files.current=(tp_files.current+(action==ED_NEXT?1:n-1))%n;
            tp_editor_load(d,tp_files.src[tp_files.current].code);
            tp_focus12(d);
        }
        break;
    }
    return 1;
}
static int tp_script_json12(const char *path,int load,int cache,TpState *d){
    TpFiles *f=&tp_files;
    if(!load){
        if(!f->n||f->current>=f->n)return 0;
        doc_reset();emit_char('{');
        if(cache){
            emit_string("\"mode\":");tp_quote(tp_pages12[tp_view<7?tp_view:0]);
            emit_string(",\"divided\":");emit_string(tp_divided12?"true":"false");
            emit_string(",\"planeMode\":");emit_string(ctl[1].mode==1?"false":"true");
        }else{emit_string("\"name\":");tp_quote(*f->title?f->title:"default");}
        emit_string(",\"project\":{\"current\":");tp_quote(f->src[f->current].name);
        emit_string(",\"files\":{");
        for(unsigned i=0;i<f->n;i++){
            if(i)emit_char(',');
            tp_quote(f->src[i].name);emit_char(':');tp_quote(f->src[i].code);
        }
        emit_string("}}}");return doc_save(path);
    }
    if(!doc_read(path))return 0;
    const char *p=jwhite(doc.buf),*end=jskip(p,0);
    if(!end||*jwhite(end))return 0;
    Span root={p,end};
    unsigned page=1,split=tp_divided12,plane=0;
    TpFiles *tmp=&tp_pending;
    if(cache){
        Span mode=jfind(root,"mode"),di=jfind(root,"divided"),pl=jfind(root,"planeMode");
        if(!di.p||!pl.p||(*di.p!='t'&&*di.p!='f')||(*pl.p!='t'&&*pl.p!='f'))return 0;
        split=*di.p=='t';plane=*pl.p=='t';
        for(page=0;page<7;page++)if(jmatch(mode,tp_pages12[page]))break;
        if(page==7)return 0;
        memcpy(tmp->title,f->title,sizeof tmp->title);
    }else if(!jcopy(jfind(root,"name"),tmp->title,sizeof tmp->title)||!tp_name_ok(tmp->title,0))return 0;
    if(!tp_files_read12(root,tmp))return 0;
    *f=*tmp;tp_generation12++;
    tp_editor_load(d,f->src[f->current].code);
    if(cache){char *args[]={plane?"2d":"3d"};view_command(1,args,1);}
    tp_view=page;tp_divided12=split;
    print("Script collection restored. No execution\n");return 1;
}
static int tp_collection12(TpState *d,char **v,unsigned n){
    TpFiles *f=&tp_files;
    if(n==2&&(str_eq(*v,"draft")||str_eq(*v,"recover")||str_eq(*v,"cache")||str_eq(*v,"restore"))){
        int ok=tp_script_json12(v[1],str_eq(*v,"recover")||str_eq(*v,"restore"),
                              str_eq(*v,"cache")||str_eq(*v,"restore"),d);
        if(!ok)print("Check project, filename or browser data. No changes\n");
        return 1;
    }
    if(n==2&&str_eq(*v,"split")&&(str_eq(v[1],"on")||str_eq(v[1],"off"))){
        tp_divided12=str_eq(v[1],"on");print(tp_divided12?"Split on\n":"Split off\n");return 1;
    }
    if((n==2&&(str_eq(*v,"create")||str_eq(*v,"rename")))||(n==3&&str_eq(*v,"read"))){
        char name[61];unsigned len=tp_len(v[1]);
        if(len>60)return 0;
        memcpy(name,v[1],len+1);
        if(!tp_name_ok(name,1)&&len<=56)memcpy(name+len,".hex",5);
        if(!tp_name_ok(name,1)||tp_fileid(f,name)>=0){print("Invalid or duplicate script name\n");return 1;}
        if(str_eq(*v,"rename")){
            if(!f->n)return 0;
            memcpy(f->src[f->current].name,name,tp_len(name)+1);
            print("Renamed script\n");return 1;
        }
        if(f->n==48)return 0;
        const char *code=n==3?tp_read_script(v[2]):"";
        if(!code||tp_len(code)>=TP_SRC)return 0;
        f->current=f->n++;
        TpSource *s=f->src+f->current;
        memcpy(s->name,name,tp_len(name)+1);
        unsigned k=0;
        for(unsigned i=0;code[i];i++){
            if(code[i]=='\r'){if(code[i+1]=='\n')i++;s->code[k++]='\n';}
            else s->code[k++]=code[i];
        }
        s->code[k]=0;tp_editor_load(d,s->code);print("Script ready. Use editor type\n");return 1;
    }
    return -1;
}
