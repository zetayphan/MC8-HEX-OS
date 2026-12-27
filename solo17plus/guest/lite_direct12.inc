static void lx_record12(void *owner,unsigned a,unsigned b,const char *source,unsigned n){
    (void)a;(void)b;(void)source;(void)n;
    lx_remember(owner);
}
static void hrun(Document *,unsigned,unsigned,int);
static int lite_extra(const char *s);
static void lx_type12(Document *d,int on){
    if(!*d->path){print("Start with edit NAME\n");return;}
    d->ed.enabled=on;d->ed.finding=0;
    edbound(&d->ed,d->text);
    print(on?"Editing. Ctrl+S save / Ctrl+F find / Esc commands\n":"Command mode\n");
}
int lite_typing14(void){APP11_SCOPE(A_LITE,0)
    if(panel!=7)return 0;
    const Document *d=lx_active();
    if(!*d->path||!d->ed.enabled)return 0;
    return d->ed.finding?2:1;
}
int lite_key12(unsigned scan,unsigned mods,char ch){APP11_SCOPE(A_LITE,0)
    if(panel!=7)return 0;
    Document *d=lx_active();
    if(!*d->path)return 0;
    Edit12 *e=&d->ed;
    int action=edpress(e,d->text,MC_DATA,scan,mods,ch,lx_record12,d);
    if(!action)return 0;
    if(!e->enabled){d->top=e->top;print("Command mode\n");return 1;}
    switch(action){
    case ED_EDIT:d->pc=0;d->dirty=!d->exists||!str_eq(d->text,d->base);break;
    case ED_FULL:print("Document full. Selection unchanged\n");break;
    case ED_UNDO:case ED_REDO:
        if(!lx_rewind(d,action==ED_REDO))print("End of edit history\n");
        edbound(e,d->text);e->anchor=e->pos;break;
    case ED_SAVE:lx_result(lx_save_doc(d,""));break;
    case ED_STEP:hrun(d,d->pc+1,8192,1);break;
    case ED_BACK:hrun(d,d->pc?d->pc-1:0,8192,1);break;
    case ED_TO:case ED_BREAK:hrun(d,8192,edrow(d->text,e->pos)+1,1);break;
    case ED_RUN:hrun(d,8192,8192,0);break;
    case ED_PREV:case ED_NEXT:
        lite_extra(action==ED_PREV?"doc left":"doc right");lx_active()->ed.enabled=1;break;
    }
    return 1;
}
static int lx_direct12(Document *d,const char *s){
    if(str_eq(s,"type")||str_eq(s,"on")||str_eq(s,"off")){
        lx_type12(d,!str_eq(s,"off"));return 1;
    }
    const char *p=take(s,"goto");
    if(p){
        int line=readval(&p,MC_DATA),col=*p?readval(&p,MC_DATA):1;
        if(*p||line<1||col<1||edrow(d->text,lx_len(d->text))+1<(unsigned)line)print("Use doc goto LINE [COLUMN]\n");
        else{
            d->ed.pos=d->ed.anchor=edwhere(d->text,line-1,col-1);
            lx_type12(d,1);
        }
        return 1;
    }
    if(str_eq(s,"copy")||str_eq(s,"paste")){
        if(*s=='c'){
            memcpy(mc12_shared_clipboard,d->text,lx_len(d->text)+1);
            print("Document copied\n");
        }else{
            if(!*mc12_shared_clipboard){print("Clipboard empty\n");return 1;}
            edbound(&d->ed,d->text);
            int result=edreplace(&d->ed,d->text,MC_DATA,mc12_shared_clipboard,lx_record12,d);
            if(result==ED_EDIT){d->pc=0;d->dirty=!d->exists||!str_eq(d->text,d->base);print("Pasted\n");}
            else print(result==ED_FULL?"Document full\n":"Clipboard empty\n");
        }
        return 1;
    }
    return 0;
}
