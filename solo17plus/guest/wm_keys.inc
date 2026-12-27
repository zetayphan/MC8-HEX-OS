/* Three saved window arrangements. Application data and the minimized tray
   are shared, while desktop placement, visibility and focus are independent. */
static void wm_desk(unsigned desk){
    if(desk>2)return;
    if(desk!=present){
        unsigned home=active;
        for(unsigned j=0;j<WINDOWS;j++)if(win[j].used){
            struct window *v=win+j;
            places[present][j]=(struct layout){v->b,v->restore,1,v->visible,v->maximized,j==active};
            if(v->kind==WORKSPACE)home=j;
        }
        present=desk;drag=0;paint_end();
        unsigned target=home;
        for(unsigned j=0;j<WINDOWS;j++)if(win[j].used){
            struct layout saved=places[present][j];
            struct window *v=win+j;
            v->visible=0;
            if(saved.known){
                v->b=saved.b;v->restore=saved.restore;v->maximized=saved.full;
                v->visible=saved.visible;
                if(saved.focus&&v->visible)target=j;
            }
        }
        bring(target);
    }
    print("Desktop ");print_num(present+1);putc('\n');
}
static void wm_snap(int right){
    struct window *v=win+active;
    int w=((int)fb->width-18)/2;
    v->maximized=0;v->b=(struct box){right?w+12:6,TOPBAR,w,fb->height-TOPBAR-BOTTOM};
    fit(&v->b);dirty=1;
}
/* Serial users still see incremental edits. Framebuffer users see only
   the editor, so a recall or a deletion can never erase application output. */
static void wm_suffix(unsigned at,unsigned old){
    struct editor *e=active_editor();
    if(e->used)tool_output[active]=1;
    while(old>at){old--;serial_text("\b \b");}
    serial_text(e->input+at);
    current()->scroll=current()->plot=0;dirty=1;
}
static void wm_replace(const char *s){
    struct editor *e=active_editor();
    unsigned old=e->used;
    e->used=0;
    while(*s&&e->used<WM_INPUT-1)e->input[e->used++]=*s++;
    e->input[e->used]=0;e->cursor=e->used;e->overflow=0;
    wm_suffix(0,old);
}
void wm_record(const char *s){
    struct recall *r=&recalled[active];r->offset=0;
    if(!*s)return;
    tool_output[active]=1;
    wm_prompt();
    for(const char *p="mc8> ";*p;p++)display_write(*p,MINT);
    for(const char *p=s;*p;p++)display_write(*p,PAPER);
    if(str_eq(s,"history clear")){*r=(struct recall){0};return;}
    unsigned i=0;while(s[i]&&i<WM_INPUT-1){r->entries[r->next][i]=s[i];i++;}
    r->entries[r->next][i]=0;
    r->next=(r->next+1)%48;
    if(r->size<48)r->size++;
}
void wm_recall(int direction){
    restore_draft15(win+active);
    struct recall *r=&recalled[active];
    if(!r->offset){
        struct editor *e=active_editor();
        for(unsigned i=0;i<e->used;i++)r->draft[i]=e->input[i];
        r->draft[e->used]=0;
    }
    if(direction==2){
        for(unsigned j=r->offset+1;j<=r->size;j++){
            char *p=r->entries[(r->next+48-j)%48];unsigned n=0;
            while(r->draft[n]&&r->draft[n]==p[n])n++;
            if(!r->draft[n]){r->offset=j;break;}
        }
    }else if(direction>0){if(r->offset<r->size)r->offset++;}
    else if(r->offset)r->offset--;
    wm_replace(r->offset?r->entries[(r->next+48-r->offset)%48]:r->draft);
}
void wm_complete(void){
    static const char *const verbs[]={
        "suite studio","suite lab","suite terminal","suite lite","suite nexus","suite omniverse",
        "win list","win tile","win desk","win left","win right","win max","win next",
        "help","status","tools","more","files","edit","doc save","doc add","doc find","doc tabs",
        "plot","plotcsv","quantum","calendar","paint","notes","exchange","research","assistant",
        "graph","history","workbench","panel shell","panel cube","panel editor","panel watch","panel bytes","program run","program list","macro save","macro run",
        "binary open","binary diff","binary write","memory inspect","engine status","compute",
        "checkpoint save","checkpoint restore","workspace","debug watch","debug run","timeline",
        "stats","histogram","trace","verify","batch","inspect","send lab","send terminal","send studio",
        "extension","dimension","step","stop","resume","pause","sandbox","projects","science","plugins",
        "run","jobs","tabs","show","save","load","!save","!help","!ls","!diskstat","!ai ask"
    };
    struct editor *e=active_editor();if(!e->used)return;
    char word[128];unsigned common=0,count=0,skip=0;
    for(unsigned pass=0;pass<2&&!count;pass++){
        unsigned total=pass?MC_FILES:sizeof verbs/sizeof *verbs;
        if(pass)for(unsigned i=0;i<e->used;i++)if(e->input[i]==' ')skip=i+1;
        for(unsigned j=0;j<total;j++){
            if(pass&&!ramfiles[j].used)continue;
            const char *s=pass?ramfiles[j].name:verbs[j];
            unsigned i=0;
            while(i<e->used-skip&&s[i]&&s[i]==e->input[skip+i])i++;
            if(i!=e->used-skip)continue;
            if(!count){while(s[common]){word[common]=s[common];common++;}}
            else {i=0;while(i<common&&word[i]==s[i])i++;common=i;}
            count++;
        }
    }
    unsigned old=e->used;
    for(unsigned j=e->used-skip;j<common&&e->used<WM_INPUT-1;j++){
        e->input[e->used++]=word[j];
    }
    e->input[e->used]=0;e->cursor=e->used;
    if(old!=e->used)e->overflow=0;
    wm_suffix(old,old);
}

void wm_edit(unsigned key){
    struct editor *e=active_editor();
    unsigned at=e->cursor;
    current()->scroll=0;dirty=1;
    if(!key){
        unsigned old=e->used;e->input[0]=0;e->used=e->cursor=e->overflow=0;
        wm_suffix(0,old);return;
    }
    if(key==0x47)e->cursor=0;
    if(key==0x4f)e->cursor=e->used;
    if(key==0x4b&&at)e->cursor--;
    if(key==0x4d&&at<e->used)e->cursor++;
    if(key==14||key==0x53){
        if(key==14){if(!at)return;at--;}
        if(at>=e->used)return;
        for(unsigned i=at;i<e->used;i++)e->input[i]=e->input[i+1];
        e->used--;e->cursor=at;e->overflow=0;
        wm_suffix(at,e->used+1);
    }
}
void wm_insert(unsigned c){
    restore_draft15(win+active);
    struct editor *e=active_editor();unsigned at=e->cursor;
    if(e->used>=WM_INPUT-1){e->overflow=1;dirty=1;return;}
    for(unsigned i=e->used;i>at;i--)e->input[i]=e->input[i-1];
    e->input[at]=c;e->input[++e->used]=0;e->cursor++;
    wm_suffix(at,e->used-1);
}
