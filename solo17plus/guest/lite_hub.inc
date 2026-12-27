/* Native application grid and live utility views. Window IDs are resolved
   at click time and never stored in documents or configuration records. */
enum { LP_APPS=9,LP_MONITOR,LP_TASKS,LP_CALC,LP_SYSTEM,LP_SETTINGS,LP_BROWSER,LP_PICS };
struct tile {const char *name,*action;unsigned icon;};
static const struct tile shelf[]={
    {"Studio","@studio desk",0},{"Terminal","@terminal",1},{"Lab","@lab desk",2},
    {"Nexus","@nexus",3},{"Omniverse","@omniverse",4},{"Files","@files",6},
    {"Editor","edit draft.txt",2},{"Paint","paint",10},{"Pictures","pictures",18},
    {"Notes","notes",12},{"Calendar","calendar",13},{"Calculator","calculator",11},
    {"Plotter","plot",3},{"Quantum","quantum",14},{"Research","exchange studio",15},
    {"Exchange","inbox",15},{"Assistant","@assistant",8},{"Browser","browser",9},
    {"Monitor","monitor",9},{"Tasks","taskmgr",17},{"Settings","settings",16},
    {"System","system",7},{"Gravity","orbit solar",5},{"Lock","lock",16},{"Sound","audio",9}
};
static unsigned hub_page;
#include "lite_personal.inc"
extern int r17_extra(void);
static const char *const task_names[]={"Monitor","Files","Memory","Graphics","Jobs","Tests","Studio 6.2","System Center","Console","VXi11","Process","Studio","Terminal","Lab","Nexus","Omniverse","Lite"};
static struct {
    unsigned pages[80],records[80],keys[80],index,used,period,prior;
    uint64_t previous;
} activity;
static unsigned used_files(void){
    unsigned n=0;for(unsigned j=0;j<MC_FILES;j++)n+=ramfiles[j].used;
    return n;
}
int lite_sample(uint64_t now){APP11_SCOPE(A_LITE,0) 
    int orbit_dirty=orb_tick(now)|gif_tick(now);
    unsigned period=activity.period?activity.period:100;
    if(now-activity.previous<period)return orbit_dirty;
    activity.previous=now;
    unsigned n=activity.index;
    activity.pages[n]=(unsigned)allocated_pages;
    activity.records[n]=used_files();
    activity.keys[n]=(unsigned)keyboard_irqs-activity.prior;
    activity.prior=keyboard_irqs;
    if(activity.used<80)activity.used++;
    activity.index=(n+1)%80;
    return panel==LP_MONITOR||orbit_dirty;
}
static void hub_graph(int x,int y,int w,int h,const char *label,unsigned *values,unsigned color){
    rect(x,y,w,h,0x1b2942);
    native_text(x+8,y+6,label,1,MUTED);
    unsigned peak=1;
    for(unsigned i=0;i<80;i++)if(values[i]>peak)peak=values[i];
    native_num(x+w-51,y+6,values[(activity.index+79)%80],1,color);
    for(unsigned j=0;j<80;j++){
        int a=6+(w-12)*j/80,b=6+(w-12)*(j+1)/80;
        int size=1+(uint64_t)values[(activity.index+j)%80]*(h-22)/peak;
        rect(x+a,y+h-4-size,b-a>1?b-a-1:1,size,color);
    }
}
static void hub_grid(int x,int y,int w,int h,int click){
    int cols=w>=520?4:w>=340?3:2,rows=(h-26)/31;
    if(rows>6)rows=6;
    if(rows<1)rows=1;
    unsigned order[25],n=hub_order(order);
    unsigned entries=rows*cols,pages=n?(n+entries-1)/entries:1;
    hub_page%=pages;
    if(!click){
        native_text(x+7,y+7,hub_list==1?"FAVORITES":hub_list==2?"RECENT":"APPLICATIONS",1,AQUA);
        if(!n)native_text(x+7,y+36,hub_list==1?"Use favorite NAME":"No matches",1,MUTED);
        native_num(x+w-60,y+7,hub_page+1,1,LIGHT);native_text(x+w-42,y+7,"/",1,MUTED);
        native_num(x+w-24,y+7,pages,1,LIGHT);
    }
    for(unsigned i=0;i<entries&&hub_page*entries+i<n;i++){
        const struct tile *t=&shelf[order[hub_page*entries+i]];
        int col=i%cols,row=i/cols;
        int left=col*w/cols,top=24+row*(h-24)/rows;
        int bw=(col+1)*w/cols-left-3,bh=24+(row+1)*(h-24)/rows-top-3;
        if(click){
            if(x>=left&&x<left+bw&&y>=top&&y<top+bh){
                hub_mark(2,order[hub_page*entries+i],0);
                if(str_eq(t->action,"@terminal")){native_open(1,"");wm_prompt();}
                else if(t->action[0]=='@'){native_suite(t->action+1);wm_prompt();}
                else if(str_eq(t->action,"lock"))native_click(5,t->action);
                else wm_pane(t->action);
                dashboard();return;
            }
        }else{
            int cy=y+top+bh/2,cx=x+left;
            rect(cx,y+top,bw,bh,0x202e49);
            if(bh>=26)native_icon(t->icon,cx+7,cy-12,1);
            lx_label(cx+36,cy-4,t->name,bw-39,LIGHT);
        }
    }
}
static int hub_picture(const char *name){
    unsigned n=lx_len(name);
    if(n<5)return 0;
    return str_eq(name+n-4,".jpg")||str_eq(name+n-5,".jpeg")||str_eq(name+n-5,".webp")||str_eq(name+n-4,".png")||str_eq(name+n-4,".gif")||str_eq(name+n-4,".art");
}
static void hub_rows(int x,int y,int w,int h,int click){
    unsigned row=0,limit=panel==LP_TASKS?WINDOWS:MC_FILES;
    unsigned cols=(w>440&&panel==LP_TASKS)?2:1;
    unsigned rows=(h-25)/20;
    if(!click)native_text(x+8,y+7,panel==LP_TASKS?"WINDOWS   /   FOCUS OR MINIMIZE":panel==LP_PICS?"PICTURES   /   OPEN IN PAINT":"BOOKMARKS   /   OPEN IN MC-8",1,AQUA);
    unsigned offset=hub_page*rows*cols;
    for(unsigned i=0;i<limit;i++){
        int state[8]={0};
        const char *name;
        if(panel==LP_TASKS){
            if(!wm_snapshot(i+1,state))continue;
            name=state[6]==9&&!r17_extra()?"VXi9":task_names[(unsigned)state[6]<=16?state[6]:10];
        }else{
            if(!ramfiles[i].used)continue;
            name=ramfiles[i].name;
            if(panel==LP_PICS?!hub_picture(name):!(!ramfiles[i].binary&&
                (lx_prefix(ramfiles[i].data,"https://")||lx_prefix(ramfiles[i].data,"http://"))))continue;
        }
        unsigned j=row++;
        if(j<offset||j>=offset+rows*cols)continue;
        j-=offset;
        int left=(j/rows)*(w/cols),top=24+j%rows*20,bw=w/cols-3;
        if(!click){
            rect(x+left,y+top,bw,18,j%2?0x1d2741:0x22314c);
            if(panel==LP_TASKS){
                native_num(x+left+5,y+top+5,i+1,1,MUTED);
                lx_label(x+left+29,y+top+5,name,bw-102,LIGHT);
                native_text(x+left+bw-57,y+top+5,state[4]?"MINIMIZE":"RESTORE",1,AQUA);
            }else lx_label(x+left+8,y+top+5,name,bw-12,LIGHT);
        }else if(x>=left&&x<left+bw&&y>=top&&y<top+18){
            if(panel==LP_TASKS){
                char op[20];const char *key=(state[4]&&x>left+bw-68)?"min ":"focus ";
                unsigned k=lx_len(key);memcpy(op,key,k);
                if(i>=9)op[k++]='0'+(i+1)/10;
                op[k++]='0'+(i+1)%10;op[k]=0;
                wm_command(op);wm_prompt();
            }else{
                char op[90];const char *key=panel==LP_PICS?(str_eq(name+lx_len(name)-4,".art")?"viewpic ":"preview "):"browse ";
                unsigned k=lx_len(key);memcpy(op,key,k);memcpy(op+k,name,lx_len(name)+1);
                native_click(5,op);
            }
            return;
        }
    }
    if(!row&&!click)native_text(x+8,y+38,panel==LP_PICS?"Use png NAME.png from Paint":"bookmark NAME.url https://example.org",1,MUTED);
    if(offset&&offset>=row)hub_page=0;
}
static const char calc_pad[]="789/456*123-0.=+";
static char calc_line[94];
static void hub_calc(int x,int y,int w,int h,int click){
    if(!click){
        rect(x,y,w,30,0x233457);
        lx_label(x+8,y+11,*calc_line?calc_line:lx_calc_n?lx_answers[(lx_calc_n-1)%12]:"0",w-14,AQUA);
    }
    for(int i=0;i<16;i++){
        int j=i%4,k=i/4,left=j*w/4,top=33+k*(h-33)/4;
        int bw=(j+1)*w/4-left-3,bh=33+(k+1)*(h-33)/4-top-3;
        char key[2]={calc_pad[i],0};
        if(!click){
            rect(x+left,y+top,bw,bh,j==3||i==14?0x3c3975:0x212f4d);
            native_text(x+left+bw/2-3,y+top+bh/2-4,key,1,LIGHT);
        }else if(x>=left&&x<left+bw&&y>=top&&y<top+bh){
            unsigned n=lx_len(calc_line);
            if(i==14&&n){
                char cmd[104]="calc ";memcpy(cmd+5,calc_line,n+1);calc_line[0]=0;native_click(5,cmd);
            }else if(i!=14&&n+1<sizeof calc_line){calc_line[n]=key[0];calc_line[n+1]=0;}
            dashboard();return;
        }
    }
}
/* Defined later in the same Lite translation unit. Settings shares Home's
   controls and the session service's authoritative restore flag. */
static int session_enabled(void);
static void home_text14(int,int,const char *,unsigned,unsigned);
static void home_icon14(unsigned,int,int,int);
static void home_box14(int,int,int,int,unsigned);

static void hub_settings14(int x,int y,int w,int h,int click){
    if(w<224||h<96)return;
    static uint64_t failed_until;
    int resume=session_enabled(),running=focus_end>timer_ticks;
    const char *title[]={
        theme==1?"Theme  Lagoon":theme==2?"Theme  Ember":"Theme  Iris",
        resume?"Resume on":"Resume off","Sound",running?"Stop timer":"Focus 25 min",
        "Monitor","Task Manager","System","Lock screen"
    };
    const char *action[]={"theme",resume?"session off":"session on","audio",
        running?"focus stop":"focus 25","monitor","taskmgr","system","lock"};
    const char *detail[]={"Switch desktop colors","Restore windows at startup",
        "Volume and recording",running?"End this focus session":"Start a focus timer",
        "Memory, files and keyboard","Manage open windows","Workspace and memory","Open the PIN screen"};
    int gap=w>=580&&h>=340?10:w>=360&&h>=200?6:3;
    int pad=gap==3?3:gap+4;
    int head=w>=440&&h>=260?62:h>=155?26:17;
    int error=timer_ticks<failed_until;
    if(!click){
        const char *hint=error?"Resume unchanged. Check session files and free space.":
            "Turn on Resume and choose Save disk to keep your layout.";
        if(head==62){
            native_text(x+pad,y+10,"Desktop settings",2,LIGHT);
            if(w>=600){
                const char *name=lp_current();
                home_text14(x+w-pad-8*(int)lx_len(name),y+10,name,AQUA,0x141930);
            }
            if(w>=492)home_text14(x+pad,y+36,hint,error?FRUIT:MUTED,0x141930);
            else native_text(x+pad,y+39,hint,1,error?FRUIT:MUTED);
        }else{
            const char *short_hint=error?"Resume unchanged. Check free space.":"Choose Save disk after changes.";
            if(head==26&&w>=330)home_text14(x+pad,y+6,short_hint,error?FRUIT:MUTED,0x141930);
            else native_text(x+pad,y+5,short_hint,1,error?FRUIT:MUTED);
        }
    }
    int span=w-2*pad+gap,body=h-head-pad+gap;
    for(int i=0;i<8;i++){
        int col=i%2,row=i/2;
        int left=pad+col*span/2,top=head+row*body/4;
        int bw=pad+(col+1)*span/2-left-gap,bh=head+(row+1)*body/4-top-gap;
        if(click){
            if(x>=left&&x<left+bw&&y>=top&&y<top+bh){
                native_click(5,action[i]);
                failed_until=i==1&&resume==session_enabled()?timer_ticks+500:0;
                dashboard();return;
            }
            continue;
        }
        int cx=x+left,cy=y+top+bh/2;
        unsigned face=(i==1&&resume)||(i==3&&running)?0x143e47:0x212b49;
        home_box14(cx,y+top,bw,bh,face);
        int icons=bw>=172&&bh>=32;
        if(icons){
            int ix=cx+12;
            if(i==0){
                static const unsigned tints[]={0xb7a0ff,0x64f5cc,0xffa487};
                for(int j=0;j<3;j++)rect(ix+9*j,cy-(j==(int)theme?11:7),6,j==(int)theme?22:14,tints[j]);
            }else if(i==1){
                home_box14(ix-1,cy-7,26,14,resume?AQUA:0x536084);
                home_box14(ix+(resume?12:2),cy-5,10,10,resume?0x163042:LIGHT);
            }else{
                static const unsigned symbols[]={0,0,20,13,3,17,7,16};
                home_icon14(symbols[i],ix,cy-12,1);
            }
        }
        int full=bw>=272&&bh>=52,tx=cx+(icons?48:8);
        int n=lx_len(title[i]);
        if(!icons)tx=cx+(bw-8*n)/2;
        if(full&&bw>=304)native_text(tx,cy-18,title[i],2,LIGHT);
        else if(bh<18||bw-6<8*n)native_text(cx+(bw-6*n)/2,cy-3,title[i],1,LIGHT);
        else home_text14(tx,cy-(full?18:7),title[i],LIGHT,face);
        if(full)home_text14(tx,cy+4,detail[i],MUTED,face);
        if(icons&&bw>=206&&i>=2&&i!=3)home_text14(cx+bw-21,cy-7,">",AQUA,face);
    }
}
static void hub_panel(int x,int y,int w,int h,int click){
    if(panel==LP_SETTINGS){hub_settings14(x,y,w,h,click);return;}
#ifdef MC8_NET13
    if(panel==LP_BROWSER&&browser13_panel(x,y,w,h,click))return;
#endif
#ifdef MC8_AUDIO14
    if(panel==18){audio14_panel(x,y,w,h,click);return;}
#endif
    if(panel==GRAVITY_PANEL){orb_draw(x,y,w,h,click);return;}
    if(panel==LP_APPS)hub_grid(x,y,w,h,click);
    if(panel==LP_TASKS||panel==LP_BROWSER||panel==LP_PICS)hub_rows(x,y,w,h,click);
    if(panel==LP_CALC)hub_calc(x,y,w,h,click);
    if(click)return;
    if(panel==LP_MONITOR){
        int step=h/3;
        hub_graph(x,y,w,step-3,"ALLOCATED PAGES",activity.pages,AQUA);
        hub_graph(x,y+step,w,step-3,"FILE RECORDS",activity.records,FRUIT);
        hub_graph(x,y+step*2,w,step-3,"KEYBOARD IRQ DELTA",activity.keys,0x9daaff);
    }
    if(panel==LP_SYSTEM){
        native_icon(7,x+10,y+9,1);
        native_text(x+44,y+16,"MC-8 R17    /    X86-64",1,AQUA);
        native_text(x+12,y+43,"Workspace",1,MUTED);lx_label(x+104,y+43,lp_current(),w-110,LIGHT);
        native_text(x+12,y+60,"File records",1,MUTED);native_num(x+104,y+60,used_files(),1,LIGHT);
        native_text(x+12,y+77,"Usable KiB",1,MUTED);native_num(x+104,y+77,usable_kib,1,LIGHT);
        native_text(x+12,y+94,"Uptime (s)",1,MUTED);native_num(x+104,y+94,timer_ticks/100,1,LIGHT);
    }
}
static int hub_cmd(const char *s){
    const char *v;
    if((v=take(s,"open"))){
        for(unsigned j=0;j<25;j++)if(lx_len(v)==lx_len(shelf[j].name)&&lx_contains(shelf[j].name,v)){
            const char *a=shelf[j].action;
            if(*a=='@')native_suite(a+1);else if(str_eq(a,"lock"))wm_lock();else wm_pane(a);
            return 1;
        }
        print("Use open followed by an application name. See launcher.\n");return 1;
    }
    if(hub_personal(s))return 1;
    else if(str_eq(s,"monitor"))panel=LP_MONITOR;
    else if((v=take(s,"rate"))&&panel==LP_MONITOR){
        int period=readval(&v,60);if(*v||period<1)print("rate SECONDS (1..60)\n");
        else activity.period=100*period;
    }else if(str_eq(s,"taskmgr"))panel=LP_TASKS;
    else if(str_eq(s,"pictures"))panel=LP_PICS;
    else if(str_eq(s,"browser")){panel=LP_BROWSER;aux_cmd(s);}
    else if(str_eq(s,"system"))panel=LP_SYSTEM;
    else if(str_eq(s,"settings")){panel=LP_SETTINGS;lx_prefs(s);}
    else if(str_eq(s,"calculator")){panel=LP_CALC;print("Click a key or enter calc EXPR\n");}
    else if(str_eq(s,"clearcalc"))calc_line[0]=0;
    else if(str_eq(s,"erasecalc")){unsigned n=lx_len(calc_line);if(n)calc_line[n-1]=0;}
    else if(str_eq(s,"tile"))wm_command("tile");
    else if(panel>=LP_APPS&&(str_eq(s,"prev")||str_eq(s,"next"))){
        if(s[0]=='n')hub_page++;else if(hub_page)hub_page--;
        dashboard();return 1;
    }else return 0;
    hub_page=0;dashboard();return 1;
}
