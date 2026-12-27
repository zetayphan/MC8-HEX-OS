/* Retained views in the MC-8 compositor. The built-ins never leave the guest. */
#include "assets/sprites.inc"
#ifdef MC8_NET13
#include "browser13.h"
#endif
void native_icon(unsigned id,int x,int y,int scale){
    if(id>=sizeof sprites/sizeof *sprites)return;
    const uint8_t *px=sprites[id];
    for(int j=0;j<24;j++)for(int i=0;i<24;i++,px++)
        if(*px)rect(x+i*scale,y+j*scale,scale,scale,colors[*px]);
}
void native_text(int x,int y,const char *s,int scale,uint32_t color){text(x,y,s,scale,color);}
void native_num(int x,int y,unsigned n,int scale,uint32_t color){number(x,y,n,scale,color);}


static const unsigned menu[]={16,11,12,13,14,15,1,7,9,8};
static const unsigned art[]={5,0,1,2,3,4,6,7,8,9};
static const char *const tabname[]={"OS Lite","Studio","Terminal","Lab","Nexus","Omniverse","Files","System","VXi11","Console"};
static const char *const appnames[]={"studio","terminal","lab","nexus","omniverse","lite"};
static const char *const shortcuts[][6][2]={
    {{"Step","step"},{"3D","3d"},{"Bond","bond 65 25"},{"Desk","desk"},{"Trends","trends"},{"Help","help"}},
    {{0}}, /* Terminal uses term_tools below. */
    {{"Step","step"},{"Trace","trace 0"},{"Desk","desk"},{"Tools","tools 1"},{"To CLI","send terminal"},{"Help","help"}},
    {{"Run","run"},{"Code","screen editor"},{"Step","step"},{"Debug","screen debug"},{"Plot","screen plot"},{"Help","help"}},
    {{"Play","resume"},{"Pause","pause"},{"Step","step"},{"Sandbox","universe mode sandbox"},{"Life","view life"},{"Help","help"}},
    {{"Documents","@65"},{"Quick note","@22"},{"Recent apps","recent"},{"New window","@52"},{"Monitor","monitor"},{"Lock","lock"}},
    {{"Home","home"},{"Undo","undo"},{"Blue","pen 6"},{"Gold","pen 2"},{"Erase","pen 0"},{"Save as","@24"}},
    {{"Home","home"},{"Prev","prev"},{"Next","next"},{"Notes","notes"},{"Files","files"},{"Tools","tools"}},
    {{"Home","home"},{"Reset","q r"},{"Bell","q r h0 c01"},{"GHZ","q r h0 c01 c12"},{"Shots","q shots 1000"},{"Tools","tools"}},
    {{"Home","home"},{"Studio","exchange studio"},{"CLI","exchange terminal"},{"Lab","exchange lab"},{"World","exchange world"},{"Graph","graph"}},
    {{"Home","home"},{"Prev","prev"},{"Next","next"},{"Name","sort name"},{"Size","sort size"},{"Search","@26"}},
    {{"Home","home"},{"Type","doc type"},{"Redo","doc redo"},{"Undo","doc undo"},{"Save","doc save"},{"Tabs","doc tabs"}},
    {{"Home","home"},{"Left","pan left"},{"Right","pan right"},{"In","zoom in"},{"Out","zoom out"},{"Reset","plotreset"}},
    {{"Home","home"},{"Prev","prev"},{"Next","next"},{"Tasks","taskmgr"},{"System","system"},{"Help","tools"}},
    {{"Home","home"},{"1 sec","rate 1"},{"5 sec","rate 5"},{"Tasks","taskmgr"},{"System","system"},{"Apps","launcher"}},
    {{"Home","home"},{"Prev","prev"},{"Next","next"},{"Tile","tile"},{"Live","monitor"},{"Apps","launcher"}},
    {{"Home","home"},{"Erase","erasecalc"},{"Clear","clearcalc"},{"History","@40"},{"Files","files"},{"Apps","launcher"}},
    {{"Home","home"},{"Colors","theme"},{"Sound","@09"},{"Lock","lock"},{"Live","monitor"},{"Apps","launcher"}},
    {{"Apps","launcher"},{"Play","orbit play"},{"Pause","orbit pause"},{"Step","orbit step"},{"Merge","orbit merge"},{"Stats","orbit stats"}},
    {{"Type","doc type"},{"Back","hex back"},{"Step","hex step"},{"Run","hex run"},{"Save","doc save"},{"Tabs","doc right"}},
    {{"All","launcher"},{"Prev","prev"},{"Next","next"},{"Starred","favorites"},{"Recent","recent"},{"Search","@27"}},
    {{"Back","web back"},{"Fwd","web forward"},{"Reload","web reload"},{"Up","web up"},{"Down","web down"},{"Address","@23"}},
    {{"Test","audio test"},{"Pause","audio hold"},{"Stop","audio stop"},{"Record","audio take"},{"Last","audio last"},{"Files","audio files"}},
    {{"Home","home"},{"Add note","@22"},{"Edit","@28"},{"New file","@03"},{"Files","files"},{"Save disk","@11"}},
    {{"Home","home"},{"Prev","prev"},{"Next","next"},{"Paint","paint"},{"Files","files"},{"Apps","launcher"}}
};
static unsigned actions_for(unsigned app){
    unsigned mode=lite_mode();
#ifdef MC8_NET13
    if(app==5&&mode==15)return 21;
#endif
#ifdef MC8_AUDIO14
    if(app==5&&mode==18)return 22;
#endif
    if(app==5&&mode==5)return 23;
    if(app==5&&mode==16)return 24;
    if(app==5&&mode==9)return 20;
    if(app==5&&mode==17)return 18;
    if(app==5&&mode>=9)return mode==10?14:mode==11?15:mode==12?16:mode==13||mode==14?17:13;
    if(app==5&&mode==6)return 9;
    if(app==5&&mode==4)return 10;
    if(app==5&&mode==7)return lite_hex_active()?19:11;
    if(app==5&&mode==8)return 12;
    return app==5&&mode>=1&&mode<=3?5+mode:app;
}
static void app_command(unsigned a,const char *s){
    /* Stage arguments on the shared call stack before switching maps. */
    char parameters[1025];
    if((uintptr_t)s>=0x60000000u&&(uintptr_t)s<0x80000000u){
        unsigned n=0;while(n<1024&&s[n]){parameters[n]=s[n];n++;}
        if(s[n])return;
        parameters[n]=0;s=parameters;
    }
    if(a<3)lattice_cmd(a,s);
    if(a==3&&!lite_link_cmd(s))nexus_cmd(s);
    if(a==4)omni_cmd(s);
    if(a==5&&!lite_cmd(s))print("Use tools for Lite commands.\n");
    dirty=1;
}
void native_click(unsigned a,const char *op){
    if(a>5)return;
    wm_prompt();color_print("> ",MINT);color_print(op,ICE);putc('\n');app_command(a,op);
    wm_prompt();
}
static int named(const char *s,const char *word){
    while(*word&&*word==*s){s++;word++;}
    return !*word&&(!*s||*s==' ');
}
void native_open(unsigned app,const char *op){
    if(app>=6)return;
    unsigned i=0;
    while(i<WINDOWS&&(!win[i].used||win[i].kind!=FIRST+app))i++;
    if(i==WINDOWS){
        int w=fb->width*82/100,h=fb->height-TOPBAR-BOTTOM-26;
        int x=(fb->width-w)/2-40+20*(int)(nz%5);
        int id=create(FIRST+app,(struct box){x,TOPBAR+6+4*(int)(nz%5),w,h});
        if(id<0){print("WINDOW LIMIT 40. Close one first.\n");return;}
    }else{
        bring(i);
        if(!*op)return;  /* Refocusing by mouse or Alt+number is silent. */
    }
    ++app_launches;
    m11_event(1+app,0,M11_Q/4);
    if(current()->rows[current()->line].len)putc('\n');
    if(app==1&&!*op){
        color_print("Hex Terminal Pro X   /   Type workbench for commands.\n",ICE);
        return;
    }
    color_print("NATIVE  /  ",MINT);print(labels[app+FIRST]);putc('\n');
    app_command(app,*op?op:"status");
}
void native_suite(const char *s){
    if(!*s||str_eq(s,"list")){
        color_print("MC-8 NATIVE DESKTOP\n",MINT);
        print("lite  studio  terminal  lab  nexus  omniverse\n"
              "suite NAME [command]   /   Alt+1 to Alt+6\n"
              "help in app   !help for OS   F10 console\n");
        return;
    }
    if(str_eq(s,"apps"))s="lite";
    if(str_eq(s,"dashboard"))s="terminal";
    for(int a=0;a<6;a++)if(named(s,appnames[a])){
        while(*s&&*s!=' ')s++;
        while(*s==' ')s++;
        native_open(a,*s?s:"status");return;
    }
    if(str_eq(s,"files")){wm_open(1);return;}
    if(str_eq(s,"m11")||str_eq(s,"m12")||str_eq(s,"m13")||str_eq(s,"m14")){wm_open(7);return;}
    if(str_eq(s,"vxi")||str_eq(s,"assistant")){wm_open(9);return;}
    if(str_eq(s,"exchange")){native_open(5,"exchange");return;}
    print("UNKNOWN DESKTOP APP. TYPE SUITE LIST\n");
}
/* A leading '!' bypasses the current app. Never lowercase HexLang source. */
int native_input(char *s){
    if(!initialized||!*s)return 0;
    unsigned k=current()->kind;
    if(named(s,"win")||named(s,"suite")||str_eq(s,"clear"))return 0;
    if(k==WORKSPACE)return lite_cmd(s);
    if(k<FIRST||k>LAST)return 0;
    if(str_eq(s,"exit")){hide(active,1);return 1;}
    app_command(k-FIRST,s);
    return 1;
}
void native_tick(uint64_t now){
#ifdef MC8_AUDIO14
    if(audio14_tick(now))dirty=1;
#endif
#ifdef MC8_NET13
    if(browser13_tick(now))dirty=1;
#endif
    if(lite_sample(now))dirty=1;
    if(lite_io(now))dirty=1;
    static uint64_t prev;
    if(!initialized||now-prev<10)return;
    prev=now;
    if(nexus_tick(now))dirty=1;
    if(lattice_update(now))dirty=1;
    if(terminal_tick(now))dirty=1;
    for(unsigned i=0;i<WINDOWS;i++)
        if(win[i].used&&win[i].kind==FIRST+4&&win[i].visible&&omni_animate())dirty=1;
}
static struct box app_area(struct window *v){
    if(gui_visible14(v)){
        int available=v->b.h-100;
        if(available<118)available=0;
        return (struct box){v->b.x+10,v->b.y+36,v->b.w-20,available};
    }
    int h=v->b.h-175;
    if(v->kind==FIRST+1)h=v->b.h*47/100;
    if(v->kind==WORKSPACE)h=v->b.h*53/100;
    else if(v->kind==FIRST+4)h=v->b.h*56/100;
    if(v->b.h<260)h=v->b.h-146;
    if(v->scroll||h<52||(v->kind==WORKSPACE&&h<118))h=0;
    if(h>v->b.h-146)h=v->b.h-146;
    if(h>v->b.w-22)h=v->b.w-22;
    if(h>0&&v->kind<FIRST+3&&h>v->b.w/2)h=v->b.w/2-16;
    if(h>0&&v->kind==FIRST+3&&h>v->b.h*37/100)h=v->b.h*37/100;
#ifdef MC8_NET13
    if(v->kind==WORKSPACE&&(lite_mode()==15||lite_mode()==18)&&!v->scroll&&v->b.h>=230)h=v->b.h-146;
#endif
    /* Leave the prompt and latest response within reach in unsplit mode. */
    if(v->kind==FIRST+1){
        if(terminal_panel14()==7)h=0;
        else if(!v->scroll&&v->b.h>=210&&terminal_expanded12())h=v->b.h-136;
    }
    if(v->kind==FIRST+4&&omni_focus()&&!v->scroll&&v->b.h>=210)h=v->b.h-136;
    return (struct box){v->b.x+10,v->b.y+(v->kind==FIRST+1?72:36),v->b.w-20,h};
}
/* The Terminal toolbar offers a way back to the full transcript from
   every panel, including a source editor that currently owns the keys. */
static const struct {const char *label,*compact,*command;int view;} term_tools[]={
    {"Shell","CLI","panel shell",7},{"Step","Step","step",-1},
    {"Editor","Edit","panel editor",1},{"Bytes","Hex","panel bytes",2},
    {"Watch","Vars","panel watch",3},{"Cube","Cube","panel cube",0},
    {"Help","Help","help",-1}
};
static void hit_app(struct window *v,int x,int y){
    unsigned a=v->kind-FIRST;
    struct box b=app_area(v);
    x-=b.x;y-=b.y;
    if(x<0||x>=b.w)return;
    if(a==1&&y>=-32&&y< -8){
        int id=((x+1)*7-1)/b.w;
        if(x>=(id+1)*b.w/7-3)return;
        int panel=term_tools[id].view;
        if(panel>=0){
            terminal_show14(panel);
            dirty=1;
        }else{
            if(id==6)terminal_show14(7);
            native_click(a,term_tools[id].command);
        }
        return;
    }
    if(y<0)return;
    if(a==5&&gui_visible14(v)&&lite_mode()==15&&y>=5&&y<22){gui_event14(23);return;}
    if(a!=1&&y>=b.h+4&&y<b.h+28){
        int id=((x+1)*6-1)/b.w;
        const char *op=shortcuts[actions_for(a)][id][1];
        if(*op=='@')gui_event14((unsigned)((op[1]-'0')*10+op[2]-'0'));
        else if(gui_visible14(v)&&(str_eq(op,"tools")||str_eq(op,"help")))gui_tools14();
        else if(gui_visible14(v)&&str_eq(op,"doc save"))gui_event14(25);
        else if(gui_visible14(v)&&str_eq(op,"doc tabs"))gui_event14(65);
        else native_click(a,op);
    }else if(y<b.h){
        if(a<3){
            if(lattice_rotate(a,0,0)){drag=5;dx=x;dy=y;}
            wm_prompt();lattice_pick(a,x,y,b.w,b.h);wm_prompt();
        }else if(a==3){nexus_pick(x,y,b.w,b.h);dirty=1;
        }else if(a==4){
            drag=4;omni_pick(x,y,b.w,b.h);dirty=1;
        }else if(a==5){
            if(lite_mode()==1&&y<b.h-23)drag=3;
            lite_pick(x,y,b.w,b.h);
        }
    }
}
static int draw_app(struct window *v){
    unsigned a=v->kind-FIRST;
    struct box b=app_area(v);
    if(gui_visible14(v)&&!b.h){
        gui_button14(b.x,b.y+4,b.w,26,"Expand window",MINT,0x173848);
        return b.y+36;
    }
    if(b.h){
        rect(b.x,b.y,b.w,b.h,0x101628);
        if(a<3)lattice_plot(a,b.x,b.y,b.w,b.h);
        else if(a==3)nexus_plot(b.x,b.y,b.w,b.h);
        else if(a==4)omni_plot(b.x,b.y,b.w,b.h);
        else lite_plot(b.x,b.y,b.w,b.h);
    }
    if(a==1){
        int view=terminal_panel14();
        for(int i=0;i<7;i++){
            int x=b.x+i*b.w/7,y=b.y-32,w=(i+1)*b.w/7-i*b.w/7-3;
            int selected=view==term_tools[i].view;
            rect(x,y,w,24,selected?0x163e43:0x192d41);
            if(selected)rect(x,y+22,w,2,MINT);
            const char *name=w>=54?term_tools[i].label:term_tools[i].compact;
            int n=0;while(name[n])n++;
            if(w>=54)console_text14(x+(w-n*8)/2,y+5,name,selected?MINT:PAPER,selected?0x163e43:0x192d41);
            else text(x+(w-n*6)/2,y+8,name,1,selected?MINT:PAPER);
        }
        return b.y+b.h+(b.h?5:1);
    }
    for(int i=0;i<6;i++){
        int x=b.x+i*b.w/6,y=b.y+b.h+4,w=(i+1)*b.w/6-i*b.w/6-3;
        rect(x,y,w,24,i==5?0x383363:0x202e49);
        const char *s=shortcuts[actions_for(a)][i][0];
#ifdef MC8_AUDIO14
        if(i==3&&a==5&&lite_mode()==18&&audio14_recording())s="Finish";
#endif
        if(gui_visible14(v)){
            if(str_eq(s,"Help")||str_eq(shortcuts[actions_for(a)][i][1],"tools"))s="More";
            gui_button14(x,y,w,24,s,i==0?MINT:PAPER,i==5?0x383363:0x202e49);
            continue;
        }
        int n=0;while(s[n]&&6*(n+1)<w)n++;
        for(int j=0;j<n;j++)glyph(x+(w-n*6)/2+j*6,y+8,s[j],1,i==0?MINT:PAPER);
    }
    return b.y+b.h+37;
}
