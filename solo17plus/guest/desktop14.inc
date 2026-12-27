/* Shared by the optical desktop and the Solo guest. Buttons dispatch fixed
   operations. Fields supply arguments, never complete shell commands. */
enum {D_HOME=0,D_APPS,D_FILES,D_NEW,D_NOTES,D_BROWSER,D_PAINT,D_CALC,D_CALENDAR,
      D_AUDIO,D_SETTINGS,D_DISK,D_TASKS,D_QUANTUM,D_RESEARCH,D_PICTURES,
      D_STUDIO,D_LAB,D_NEXUS,D_WORLD,D_TERM,D_SAVEAS,D_NOTE,D_URL,D_IMAGE,
      D_SAVE,D_FILTER,D_FINDAPP,D_NOTEPAD,D_ASK,D_NEXT,D_PREV,D_TYPE,
      D_FOLLOW,D_START,D_STOP,D_PRINT,D_MORE,D_WINDOWS,D_MONITOR,D_HISTORY,
      D_TILE,D_LEFT,D_RIGHT,D_MAX,D_CYCLE,D_STATUS,D_GRID,D_STEP,D_MODEL,
      D_MEMORY,D_CLEAR,D_NEWVIEW,D_PLOT,D_COPY,D_PASTE,D_CLOSE,D_TEXT,
      D_REFRESH,D_BOOKMARKS,D_SEARCHPAGE,D_WEBFILE,D_DESK1,D_DESK2,D_DESK3,D_TABS,D_SYSTEM=70,D_ASSIST,D_M11,D_QUICK,D_SELECT=80};
enum {R_TOOLS=200,R_EXPAND,R_CLASSIC,R_WIDGETS,R_LAB,R_AI,R_DEV,R_FILES,R_STORE,R_PROTECT,R_GRAPHICS,R_STORAGE,R_RECOVER};
struct form14 {unsigned id;const char *title,*guide,*example,*button;unsigned cap;};
static const struct form14 fields14[]={
    {120,"Create local account","Use 1 to 10 lowercase letters, digits, - or _.","demo","Create",10},
    {103,"Rename desktop","Enter a name for this workspace.","Workshop","Rename",16},
    {104,"Pin a folder","Type a guest folder path, or - to remove its shortcut.","imports","Pin",47},
    {D_QUICK,"Quick Find","","","Open",63},
    {D_NEW,"New document","Use lowercase letters, digits, dots, dashes, / or _","journal.txt","Create",63},
    {D_SAVEAS,"Save document as","Choose a new file name. The original will stay in Files.","copy.txt","Save as",63},
    {D_NOTE,"Add a note","A new line will be added to notes.txt.","Write a short note","Add note",480},
    {D_URL,"Open a web page","Enter a website. A bare domain opens with HTTPS.","https://example.org/","Go",504},
    {D_IMAGE,"Save picture","Use a new .png name, or .art for an indexed canvas.","landscape.png","Save",63},
    {D_FILTER,"Find files","Enter part of a file name. An empty search shows all files.","report","Search",63},
    {D_FINDAPP,"Find an app","Search by app name. An empty search shows all apps.","Paint","Search",31},
    {D_ASK,"Ask VXi11","Local tools, desktop help and short model replies.","Enter a question","Ask",240},
    {D_SEARCHPAGE,"Find on page","Search the current page for this text.","Find text","Find",240},
    {D_WEBFILE,"Save a local copy","Choose a new file name for the page or audio.","page.html","Save",63}
};
struct action14 {unsigned id;const char *title;};
static struct {
    const struct form14 *field;
    char value[512];
    int n,caret,choice,count;
    const char *error;
    int tabs;
    char names[16][36];
    struct action14 options[16];
} dialog14;
static const char *notice14;
static unsigned notice_fg14;
static uint64_t until14;
static void gui_notify14(const char *msg,int good){
    event17(msg,good);
    notice14=msg;notice_fg14=good?MINT:AMBER;
    until14=timer_ticks+(good?360:650);dirty=1;
}
static void gui_button14(int x,int y,int w,int h,const char *label,unsigned fg,unsigned bg){
    int n=console_len14(label);
    rect(x,y,w,h,bg);
    if(n*8+6<=w)gui_text14(x+(w-n*8)/2,y+(h-14)/2,label,fg,bg);
    else{
        int count=clamp((w-2)/6,0,n);
        for(int j=0;j<count;j++)glyph(x+(w-count*6)/2+j*6,y+(h-7)/2,label[j],1,fg);
    }
}
static void gui_exit14(void){dialog14=(typeof(dialog14)){0};dirty=1;}
static void gui_toggle14(struct window *v){
    if(v->edit.used){gui_notify14("Finish the command or press Ctrl+U to clear it.",0);return;}
    int show=gui_visible14(v);
    if(show)restore_draft15(v);
    v->scroll=v->plot=0;tool_output[v-win]=show;dirty=1;
    if(show&&v->kind==WORKSPACE&&lite_typing14())app_command(5,"doc off");
}
static int gui_lite14(void){
    if(win[active].kind!=WORKSPACE||win[active].edit.used){
        unsigned j=0;
        while(j<WINDOWS&&(!win[j].used||win[j].kind!=WORKSPACE||win[j].edit.used))j++;
        if(j==WINDOWS){
            if(spawn(WORKSPACE)<0){gui_notify14("Close a window or finish a pending command first.",0);return 0;}
            maximize(active);
        }else bring(j);
    }
    tool_output[active]=0;win[active].scroll=win[active].plot=0;
    if(win[active].b.h<218)maximize(active);
    return 1;
}
static void gui_disk14(void){
    if(!diskready||recovery_mode){
        gui_notify14("Save unavailable. Check the data disk or recovery mode.",0);return;
    }
    unsigned before=diskgen;
    if(!lite_desktop14(3,"")){
        gui_notify14("Save stopped. Check document conflicts and free space.",0);return;
    }
    if(lite_session_save())disksave();
    wm_prompt();
    if(before!=diskgen){if(checkpoint_failed17())gui_notify14("Disk saved. Snapshot failed. Check free space.",0);else gui_notify14("SAVED TO MC8 DISK",1);}
    else gui_notify14("Disk save failed. Open Output for details.",0);
}
static void gui_option14(unsigned op,const char *s){
    if(dialog14.count<16)dialog14.options[dialog14.count++]=(struct action14){op,s};
}
static void gui_windows14(void){
    gui_exit14();
    gui_option14(D_NEWVIEW,"New window");gui_option14(D_CYCLE,"Next window");gui_option14(D_MAX,"Maximize / restore");
    gui_option14(D_LEFT,"Snap left");gui_option14(D_RIGHT,"Snap right");gui_option14(D_TILE,"Tile windows");
    gui_option14(D_DESK1,"Desktop 1");gui_option14(D_DESK2,"Desktop 2");gui_option14(D_DESK3,"Desktop 3");
    gui_option14(D_TASKS,"Task manager");gui_option14(D_MONITOR,"Monitor");gui_option14(D_SETTINGS,"Settings");
}
static void gui_tools14(void){
    gui_exit14();
    unsigned kind=win[active].kind;
    if(kind==WORKSPACE){
        switch(lite_mode()){
        case 7:
            gui_option14(D_SAVE,"Save file");gui_option14(D_SAVEAS,"Save as");gui_option14(D_TYPE,"Edit text");
            gui_option14(D_PREV,"Previous tab");gui_option14(D_NEXT,"Next tab");gui_option14(D_CLOSE,"Close saved tab");
            gui_option14(D_COPY,"Copy document");gui_option14(D_PASTE,"Paste");gui_option14(D_NEW,"New document");break;
        case 15:
            gui_option14(D_URL,"Enter address");gui_option14(D_FOLLOW,"Follow redirect");gui_option14(D_START,"Start page");
            gui_option14(D_STOP,"Stop");gui_option14(D_SEARCHPAGE,"Find on page");gui_option14(D_WEBFILE,"Save copy");
            gui_option14(D_BOOKMARKS,"Bookmarks");gui_option14(D_REFRESH,"Reload");gui_option14(D_FILES,"Files");break;
        case 1:case 16:
            gui_option14(D_IMAGE,"Save canvas");gui_option14(D_PAINT,"Paint");gui_option14(D_PICTURES,"Pictures");break;
        case 4:
            gui_option14(D_FILTER,"Find files");gui_option14(D_NEW,"New document");gui_option14(D_TEXT,"Show all files");break;
        case 5:
            gui_option14(D_NOTE,"Add note");gui_option14(D_NOTEPAD,"Edit notes.txt");gui_option14(D_NEW,"New document");break;
        default:
            gui_option14(D_NEW,"New document");gui_option14(D_FILES,"Files");gui_option14(D_NOTE,"Add note");break;
        }
    }else if(kind==ASSISTANT){
        gui_option14(D_ASK,r17_extra()?"Ask VXi11":"Ask VXi9");gui_option14(D_MEMORY,"Memory");gui_option14(D_MODEL,"Model");
    }else if(kind==7){
        gui_option14(D_STATUS,"Status");gui_option14(D_STEP,"Step");gui_option14(D_GRID,"Grid");
    }else{
        gui_option14(D_PRINT,"App help");gui_option14(D_STATUS,"Status");gui_option14(D_FILES,"Files");
    }
    if(dialog14.count<=6){
        gui_option14(D_BROWSER,"Browser");gui_option14(D_AUDIO,"Sound");gui_option14(D_CALC,"Calculator");
        gui_option14(D_SETTINGS,"Settings");gui_option14(D_MONITOR,"Monitor");gui_option14(D_TASKS,"Tasks");
    }
    gui_option14(D_DISK,"Save disk");gui_option14(D_WINDOWS,"Windows");gui_option14(D_APPS,"All apps");
}
/* Use the existing three-column Actions sheet. Every shortcut below is
   also available by mouse. Do not change Home when opening a tool. */
static void tools17(void){
    gui_exit14();notice14=0;
    gui_option14(R_EXPAND,"Expanded controls");
    gui_option14(R_CLASSIC,"R17 controls");
    gui_option14(R_WIDGETS,widgets17?"Original Home":"Home widgets");
    gui_option14(R_LAB,"M14 Lab");
    gui_option14(R_AI,"VXi11");
    gui_option14(R_DEV,"F7 Workbench");
    gui_option14(R_FILES,"File Explorer");
    gui_option14(R_STORE,"App Center");
    gui_option14(R_PROTECT,"Security Center");
    gui_option14(R_GRAPHICS,"Graphics");
    gui_option14(R_STORAGE,"X8 storage");
    gui_option14(R_RECOVER,"Recovery");
}
#include "quick16.inc"
static void gui_event14(unsigned action){
    static const char *const lite_actions[]={
        "home","launcher","files",0,"notes","browser","paint","calculator","calendar","audio",
        "settings",0,"taskmgr","quantum","exchange studio","pictures"
    };
    static const unsigned native_apps[]={0,2,3,4,1};
    gui_exit14();notice14=0;
    if(action==R_TOOLS){tools17();return;}
    if(action>=R_EXPAND&&action<=R_RECOVER){
        r17_setextra(action!=R_CLASSIC);
        if(action==R_EXPAND||action==R_CLASSIC)return;
        if(action==R_WIDGETS){widgets17=!widgets17;action=D_HOME;}
        else if(action==R_AI)action=D_ASSIST;
        else if(action==R_STORE)action=99;
        else if(action==R_PROTECT)action=119;
        else{
            unsigned page=action==R_LAB?7:action==R_DEV?6:action==R_FILES?1:
                action==R_GRAPHICS?3:action==R_STORAGE?10:11;
            system_center15(page);return;
        }
    }
    if(action==119||action==98||action==99||action==100)r17_setextra(1);
    if(action==119){system_center15(5);securityOpen19=1;dirty=1;return;}
    if(action==98){system_center15(3);return;}
    if(action==99){go_store18();return;}
    if(action==100){system_center15(6);return;}
    if(action==101){folder_action18();return;}
    if(action==102){ui18.wide^=1;keep18();return;}
    if(action==74||action==78){system_center15(action==74?9:10);return;}
    if(action>=75&&action<=77){
        wm_desk(action-75);if(gui_lite14())app_command(5,"home");sync_view();dirty=1;return;
    }
    if(action==96||action==97){
        gui_notify14(action==97?"Home updated. Choose Save disk to keep your layout.":"Cannot save Home settings. Check space and files.",action==97);return;
    }
    if(action==D_QUICK){quick16.filter=0;quick_index16();}
    if(action==D_SYSTEM||action==D_M11){system_center15(action==D_M11?7:0);return;}
    if(action==D_ASSIST){wm_open(ASSISTANT);return;}
    if(action==D_FILES){system_center15(1);return;}
    if(action==D_DISK){gui_disk14();return;}
    if(action==D_MORE){gui_tools14();return;}
    if(action==D_WINDOWS){gui_windows14();return;}
    if(action==D_TABS){
        dialog14.tabs=1;
        for(unsigned i=0;i<16;i++)if(lite_tab14(i,dialog14.names[i]))
            gui_option14(D_SELECT+i,dialog14.names[i]);
        if(!dialog14.count)gui_option14(D_NEW,"New document");
        return;
    }
    if(action>=D_SELECT&&action<D_SELECT+16){
        if(gui_lite14()&&lite_tab14(action-D_SELECT,0))sync_view();
        return;
    }
    if(action==D_NEW&&!gui_lite14())return;
    for(unsigned i=0;i<sizeof fields14/sizeof *fields14;i++){
        if(fields14[i].id==action){dialog14.field=fields14+i;return;}
    }
    if(action<=D_PICTURES&&lite_actions[action]){
        if(gui_lite14())app_command(5,lite_actions[action]);
    }else if(action>=D_STUDIO&&action<=D_TERM){
        native_open(native_apps[action-D_STUDIO],"");
    }else switch(action){
    case D_TILE:tile();break;
    case D_LEFT:case D_RIGHT:wm_snap(action==D_RIGHT);break;
    case D_DESK1:case D_DESK2:case D_DESK3:wm_desk(action-D_DESK1);break;
    case D_CYCLE:wm_cycle();break;
    case D_MAX:wm_max();break;
    case D_NEWVIEW:wm_pane("home");break;
    case D_STATUS:
        if(win[active].kind==7)m11_command("status");
        else if(win[active].kind>=FIRST){
            tool_output[active]=1;app_command(win[active].kind-FIRST,"status");
        }
        break;
    case D_PRINT:
        if(win[active].kind>=FIRST){tool_output[active]=1;app_command(win[active].kind-FIRST,"help");}
        break;
    case D_GRID:m11_command("grid");break;
    case D_STEP:m11_command("step");break;
    case D_MEMORY:ai_command("memory");tool_output[active]=1;break;
    case D_MODEL:ai_command("model");tool_output[active]=1;break;
    case D_SAVE:{
        int ok=lite_desktop14(2,"");
        gui_notify14(ok?"File saved in RAM. Choose Save disk to keep it.":"Save failed. Try Actions > Save as with a new name.",ok);break;}
    case D_NOTEPAD:
        if(gui_lite14()){
            app_command(5,"edit notes.txt");
            if(lite_mode()==7)app_command(5,"doc type");
            else gui_notify14("Could not open notes.txt. Check available tabs.",0);
        }
        break;
    default:{
        const char *s=action==D_MONITOR?"monitor":action==D_TYPE?"doc type":action==D_NEXT?"doc right":
            action==D_PREV?"doc left":action==D_COPY?"doc copy":action==D_PASTE?"doc paste":
            action==D_CLOSE?"doc close":action==D_TEXT?"files":action==D_FOLLOW?"web follow":
            action==D_START?"web home":action==D_STOP?"web stop":action==D_REFRESH?"web reload":
            action==D_BOOKMARKS?"web bookmarks":action==D_HISTORY?"calc history":0;
        if(s&&gui_lite14()){app_command(5,s);if(action==D_HISTORY)tool_output[active]=1;}
        break;}
    }
    wm_prompt();sync_view();dirty=1;
}
void gui_launch14(unsigned action){
    if(initialized&&!wm_locked())gui_event14(action);
}
static const char *studio_form19(unsigned,const char *);
static void gui_accept14(void){
    unsigned a=dialog14.field->id;
    char *s=dialog14.value;
    int n=dialog14.n;
    if(!n&&a!=D_FILTER&&a!=D_FINDAPP){dialog14.error="Enter a value to continue.";return;}
    if(a>=190&&a<=199){
        dialog14.error=studio_form19(a,s);
        if(!dialog14.error)gui_exit14();
        return;
    }
    if(a==120){
        extern int vm_add_user19(const char *);
        int ok=vm_add_user19(s);
        if(ok<1){dialog14.error=ok==-1?"Use lowercase letters, digits, - or _.":ok==-2?"Name in use.":ok==-3?"No free account slots.":"Could not save this account.";return;}
        gui_exit14();gui_notify14("Account created. Select it to start a new disk.",1);return;
    }
    if(a==103||a==104){
        if(a==104&&!str_eq(s,"-")&&!ram_path(s)){dialog14.error="Use a valid guest folder name.";return;}
        char *dst=a==103?ui18.desk[present%3]:ui18.folder[present%3];
        if(a==104&&str_eq(s,"-"))n=0;
        for(int j=0;j<n;j++)dst[j]=s[j];dst[n]=0;
        gui_exit14();keep18();return;
    }
    if(a==D_NEW||a==D_SAVEAS||a==D_IMAGE||a==D_NOTE){
        unsigned op=a==D_NEW?1:a==D_SAVEAS?2:a==D_IMAGE?5:4;
        if(!lite_desktop14(op,s)){
            dialog14.error=a==D_NOTE?"Check space and save any edits to notes.txt first.":
                a==D_IMAGE?"Use a new .png or .art name and check free space.":
                "Check the name, open tabs and available space.";
            return;
        }
        gui_notify14(a==D_NEW?"Ready to type. Save disk keeps your document.":"Saved in RAM. Choose Save disk to keep it.",1);
    }else{
        char arg[544];int count=0;
        const char *prefix=a==D_FILTER?(n?"search ":"files"):a==D_FINDAPP?(n?"launcher ":"launcher"):
            a==D_ASK?"ask ":a==D_SEARCHPAGE?"web find ":a==D_WEBFILE?"web save ":"browse ";
        if(a==D_URL){
            for(int i=0;i<n;i++)if(s[i]==' '){dialog14.error="Use a web address without spaces.";return;}
            if(!(n>=7&&s[0]=='h'&&s[1]=='t'&&s[2]=='t'&&s[3]=='p'&&s[4]==':'&&s[5]=='/'&&s[6]=='/')&&
               !(n>=8&&s[0]=='h'&&s[1]=='t'&&s[2]=='t'&&s[3]=='p'&&s[4]=='s'&&s[5]==':'&&s[6]=='/'&&s[7]=='/'))prefix="browse https://";
        }
        while(*prefix)arg[count++]=*prefix++;
        for(int i=0;i<=n;i++)arg[count+i]=s[i];
        if(a==D_ASK){if(provider_contains18(s)){gui_notify14("Remove provider credentials from the prompt.",0);return;}print("\n");print(s);putc('\n');ai_command(arg);}
        else app_command(5,arg);
    }
    wm_prompt();sync_view();gui_exit14();
}
/* Passing negative pointer coordinates paints the controls. Common geometry
   keeps the targets and text aligned on different video modes. */
static int gui_bar14(int px,int py){
    static const struct {int offset,width;unsigned op;const char *label;} bar[]={
        {458,68,D_HOME,"Home"},{384,68,D_APPS,"Apps"},{310,88,D_NEW,"New file"},
        {216,100,D_DISK,"Save disk"}
    };
    int w=fb->width;
    if(px>=0&&(py<6||py>=34))return 0;
    if(px>=191&&px<239&&w>=980){tools17();return 1;}
    if(w>=980&&*soak_state()=='I'){
        int left=w-677;
        if(px<0)gui_button14(left,6,108,28,"Quick Find",ICE,0x1c354c);
        else if(px>=left&&px<left+108){gui_event14(D_QUICK);return 1;}
    }
    for(unsigned i=0;i<sizeof bar/sizeof *bar;i++){
        int x=w-bar[i].offset;
        if(px<0)gui_button14(x,6,bar[i].width,28,bar[i].label,i==3?MINT:PAPER,i==3?0x16413f:0x23344e);
        else if(px>=x&&px<x+bar[i].width){gui_event14(bar[i].op);return 1;}
    }
    if(px<0){
        rect(w-99,17,6,6,diskready?MINT:AMBER);
        gui_text14(w-85,13,diskready?"Disk on":"RAM only",diskready?MINT:AMBER,0x091523);
    }
    return 0;
}
static void gui_footer14(struct window *v,int px){
    int x=v->b.x,y=v->b.y+v->b.h-CMD_H,w=v->b.w;
    unsigned kind=v->kind;
    int expanded=w>=374;
    const char *primary=kind==ASSISTANT?"Home":kind==7?"Report":"Actions";
    if(px>=0){
        if(px>=10&&px<100){
            if(kind==7)center_report15();else gui_event14(kind==ASSISTANT?D_HOME:D_MORE);
        }else if(expanded&&px>=106&&px<196){
            gui_event14(kind==ASSISTANT?D_MORE:D_WINDOWS);
        }else if(px>=w-110&&px<w-20)gui_toggle14(v);
        return;
    }
    unsigned bg=0x0f2034;
    rect(x+1,y,w-2,CMD_H-1,bg);
    gui_button14(x+10,y+4,90,24,primary,MINT,0x1c4048);
    if(expanded)gui_button14(x+106,y+4,90,24,kind==ASSISTANT?"Actions":"Windows",PAPER,0x223451);
    gui_button14(x+w-110,y+4,90,24,parked15[v-win].used?"Draft":"Output",MUTE,0x1c2c42);
    if(w<450)return;
    if(kind==7||kind==ASSISTANT){
        const char *label=kind==7?"F1 - F12   /   Select a tab or press its key":r17_extra()?"VXi11   /   On-device assistant":"VXi9   /   On-device assistant";
        if(w>340+8*console_len14(label))gui_text14(x+212,y+9,label,MUTE,bg);
        return;
    }
    const char *hint=0;
    int mode=console_mode14(v);
    if(mode)hint=mode==2?"Find text   /   Esc to cancel":mode==3?"Orbit controls active":"Editing   /   Ctrl+S saves to RAM";
    else if(kind==WORKSPACE){
        switch(lite_mode()){
        case 0:hint="Quick Find   /   Ctrl+Alt+K";break;
        case 1:hint="Draw with the mouse. Save as creates a picture.";break;
        case 2:hint="Select a date to read or edit its agenda";break;
        case 4:hint="Select a file to open it";break;
        case 5:hint="Add a note or edit the full page";break;
        case 7:hint="Click in the document to type";break;
        case 15:hint="Click the address bar to open a page";break;
        default:break;
        }
    }
    if(hint&&console_len14(hint)*8+330<w)gui_text14(x+213,y+9,hint,MUTE,bg);
}
static int gui_first14(void){
    int start=dialog14.caret-55;return start<0?0:start;
}
static void gui_modal14(int px,int py){
    const struct form14 *f=dialog14.field;
    if(f&&f->id==D_QUICK){quick_panel16(px,py);return;}
    int tabs=dialog14.tabs,cols=tabs?2:3,cell=tabs?291:194;
    int width=f?536:620,height=f?232:tabs?486:314;
    int step=tabs?48:52;
    int x=((int)fb->width-width)/2,y=((int)fb->height-height)/2;
    unsigned bg=0x132339;
    if(px>=0){
        int u=px-x,v=py-y;
        if(u>=width-55&&u<width-12&&v>=10&&v<46){gui_exit14();return;}
        if(f){
            if(u>=24&&u<width-24&&v>=86&&v<128)
                dialog14.caret=clamp(gui_first14()+(u-33)/8,0,dialog14.n);
            if(v>=175&&v<211){
                if(u>=width-132&&u<width-24)gui_accept14();
                else if(u>=width-250&&u<width-142)gui_exit14();
            }
        }else{
            if(u<0||v<0||u>=width||v>=height){gui_exit14();return;}
            for(int i=0;i<dialog14.count;i++){
                int r=u-24-(i%cols)*cell,t=v-68-(i/cols)*step;
                if(r>=0&&r<cell-10&&t>=0&&t<42){gui_event14(dialog14.options[i].id);return;}
            }
        }
        dirty=1;return;
    }
    rect(x+5,y+7,width,height,0x050d17);
    rect(x,y,width,height,0x557397);rect(x+1,y+1,width-2,height-2,bg);
    rect(x+1,y+1,width-2,3,MINT);
    text(x+24,y+22,f?(f->id==D_ASK&&!r17_extra()?"Ask VXi9":f->title):tabs?"Open documents":dialog14.options[0].id==D_NEWVIEW?"Windows":dialog14.options[0].id==R_EXPAND?"R19 tools   /   Ctrl+Alt+R":"Actions",2,PAPER);
    gui_button14(x+width-53,y+13,35,30,"X",PAPER,0x303e5a);
    if(f){
        gui_text14(x+24,y+54,f->guide,MUTE,bg);
        rect(x+24,y+86,width-48,42,ICE);
        rect(x+25,y+87,width-50,40,BASE);
        int left=gui_first14();
        if(!dialog14.n)gui_text14(x+37,y+100,f->example,0x778ba5,BASE);
        for(int i=0;i<58&&i+left<dialog14.n;i++)
            console_char14(x+37+8*i,y+100,dialog14.value[left+i],PAPER,BASE);
        rect(x+36+(dialog14.caret-left)*8,y+97,2,20,MINT);
        if(dialog14.error)gui_text14(x+24,y+140,dialog14.error,AMBER,bg);
        gui_button14(x+width-250,y+175,108,36,"Cancel",PAPER,0x293d5a);
        gui_button14(x+width-132,y+175,108,36,f->button,BASE,MINT);
    }else{
        for(int i=0;i<dialog14.count;i++){
            int current=i==dialog14.choice;
            gui_button14(x+24+(i%cols)*cell,y+68+(i/cols)*step,cell-10,42,dialog14.options[i].title,
                current?MINT:PAPER,current?0x1b444c:0x273959);
        }
        gui_text14(x+24,y+height-32,tabs?"* Unsaved draft     Choose a document or press Esc":dialog14.options[0].id==R_EXPAND?(r17_extra()?"Expanded controls active. Choose R17 controls to return.":"R17 controls active. Open a tool or press Esc to return."):"Choose an action or press Esc to return",MUTE,bg);
    }
}
static int gui_input14(int x,int y){
    if(dialog14.field||dialog14.count){gui_modal14(x,y);return 1;}
    return gui_bar14(x,y);
}
static void gui_overlay14(void){
    if(dialog14.field||dialog14.count){gui_modal14(-1,-1);return;}
    if(notice14&&timer_ticks<until14){
        int width=console_len14(notice14)*8+36;
        int x=((int)fb->width-width)/2,y=fb->height-152;
        /* Leave the window toolbar and its targets unobstructed. */
        if(win[active].maximized&&gui_visible14(win+active)&&width+334<win[active].b.w){
            x+=40;y=fb->height-BOTTOM-34;
            rect(210,y,fb->width-335,33,0x0f2034);
            gui_button14(x,y+2,width,29,notice14,notice_fg14,0x0f2034);
            return;
        }
        rect(x-1,y-1,width+2,36,notice_fg14);
        gui_button14(x,y,width,34,notice14,notice_fg14,0x0d2234);
    }
}
int gui_key14(unsigned scan,unsigned mods,char ch){
    if(!initialized||wm_locked())return 0;
    if(!dialog14.field&&!dialog14.count){
        if(mods==6&&scan==0x13){tools17();return 1;}
        if(mods==2&&scan==0x21&&gui_visible14(win+active)&&win[active].kind==7&&
           (views[active]==2||views[active]==10))r17_setextra(1);
    }
    if(r17_extra()&&gui_visible14(win+active)&&win[active].kind==7&&views[active]==10&&
       !dialog14.field&&!dialog14.count&&log_key19(scan,mods,ch)){dirty=1;return 1;}
    if(r17_extra()&&gui_visible14(win+active)&&win[active].kind==ASSISTANT&&!dialog14.field&&!dialog14.count&&vxi_key18(scan,mods,ch)){dirty=1;return 1;}
    if(dialog14.field||dialog14.count){
        dirty=1;
        if(scan==1){gui_exit14();return 1;}
        if((mods&6)==6&&scan==0x26){gui_exit14();return 0;}
        int finding=dialog14.field&&dialog14.field->id==D_QUICK;
        if(finding&&quick_key16(scan,mods))return 1;
        if(dialog14.count){
            int cols=dialog14.tabs?2:3;
            int delta=scan==0x48?-cols:scan==0x50?cols:scan==0x4b?-1:(scan==0x4d||scan==15)?1:0;
            dialog14.choice=(dialog14.choice+dialog14.count+delta)%dialog14.count;
            if(scan==0x1c||scan==57)gui_event14(dialog14.options[dialog14.choice].id);
            return 1;
        }
        if(scan==0x1c){gui_accept14();return 1;}
        dialog14.error=0;
        int n=dialog14.n,p=dialog14.caret;
        char *s=dialog14.value;
        if((mods&2)&&scan==0x16){p=n=0;s[0]=0;}
        else if(scan==0x4b&&p)p--;
        else if(scan==0x4d&&p<n)p++;
        else if(scan==0x47)p=0;
        else if(scan==0x4f)p=n;
        else if((scan==14&&p)||(scan==0x53&&p<n)){
            if(scan==14)p--;
            for(int i=p;i<n;i++)s[i]=s[i+1];
            n--;
        }else if(!(mods&6)&&ch>=32&&ch<=126){
            if((unsigned)n>=dialog14.field->cap){dialog14.error="Field is full.";return 1;}
            for(int i=n;i>=p;i--)s[i+1]=s[i];
            s[p++]=ch;n++;
        }
        if(finding&&dialog14.n!=n)quick_index16();
        dialog14.caret=p;dialog14.n=n;return 1;
    }
    if(mods==3&&(scan==0x2e||scan==0x2f)){
        extern char mc12_shared_clipboard[200001];
        extern int vm_copy18(const char*),vm_paste18(char*,unsigned);
        extern unsigned vm_policy19(unsigned);
        if(vm_policy19(99)&4){gui_notify14("Windows clipboard blocked in Security Center.",0);return 1;}
        unsigned k=win[active].kind;
        int app=k==WORKSPACE&&lite_typing14()==1?1:k==FIRST+1?2:k==FIRST+3?3:0;
        if(!app){gui_notify14("Choose an editor to exchange Windows text.",0);return 1;}
        if(scan==0x2f&&!vm_paste18(mc12_shared_clipboard,200001)){
            gui_notify14("No supported Windows text. Use plain ASCII.",0);return 1;}
        if(scan==0x2e)mc12_shared_clipboard[0]=0;
        if(app==1)lite_key12(scan,2,ch);
        if(app==2)terminal_key12(scan,2,ch);
        if(app==3)nexus_key(scan,2);
        if(scan==0x2e){
            int ok=vm_copy18(mc12_shared_clipboard);
            gui_notify14(ok?"Copied selection to Windows.":"Select text in an editor first.",ok);
        }
        return 1;
    }
    if(files_key17(scan,mods,ch))return 1;
    if(!mods&&(scan==0x43||scan==0x44||scan==0x57||scan==0x58)){
        struct window *f=win+active;
        if(gui_visible14(f)&&(f->kind==7||f->kind==ASSISTANT||(f->kind==WORKSPACE&&lite_mode()==0))){
            system_center15(scan==0x43?8:scan==0x44?9:scan==0x57?10:11);return 1;
        }
    }
    if(!mods&&scan>=0x3b&&scan<=0x42){system_center15(scan-0x3b);return 1;}
    if((mods&6)==6){
        static const unsigned char bindings[][2]={
            {0x25,D_QUICK},{0x2e,D_SYSTEM},{0x17,D_ASSIST},{0x09,D_M11},{0x1f,D_DISK},{0x31,D_NEW},{0x23,D_HOME},{0x1e,D_APPS},{0x30,D_BROWSER},
            {0x21,D_FILES},{0x19,D_PAINT},{0x18,D_NOTES},{0x22,D_SETTINGS},{0x16,D_AUDIO}
        };
        for(unsigned j=0;j<sizeof bindings/sizeof *bindings;j++)if(scan==bindings[j][0]){
            gui_event14(bindings[j][1]);return 1;
        }
    }
    struct window *v=win+active;
    if(scan==1&&gui_window14(v)&&!gui_visible14(v)&&!v->edit.used&&!console_mode14(v)){
        gui_toggle14(v);return 1;
    }
    if(scan==0x1f&&(mods&6)==2&&gui_visible14(v)&&v->kind==WORKSPACE&&lite_mode()==7&&!lite_typing14()){
        gui_event14(D_SAVE);return 1;
    }
    return 0;
}
