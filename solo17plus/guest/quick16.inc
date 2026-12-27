/* Quick Find uses typed actions, never a command line. Each entry carries
   its actual index so two open windows with the same title stay distinct. */
enum {Q_APP=1,Q_FILE,Q_WIN,Q_ACTION,Q_DOC,Q_TAB};
struct quick_tool16 {unsigned type,id;const char *name,*keys,*hint;};
static const struct quick_tool16 quick_tools16[]={
    {Q_APP,D_SYSTEM,"System Center","health F1 overview","View system health and save a report."},
    {Q_APP,D_ASSIST,"VXi9","assistant AI chat local ask","Ask a question or inspect M12 changes."},
    {Q_APP,D_M11,"M12","F8 pulse saved runs trace snapshots","Compare, save or restore a run."},
    {Q_ACTION,D_NEW,"New document","text write create file","Name a document and begin typing."},
    {Q_APP,D_FILES,"Files","browse open folders","Browse files on the guest disk."},
    {Q_ACTION,D_NOTE,"Quick note","journal add","Append a line to notes.txt."},
    {Q_APP,D_NOTES,"Notes","journal","View the notes page."},
    {Q_APP,D_PAINT,"Paint","drawing canvas image","Draw, paint or edit an image."},
    {Q_APP,D_PICTURES,"Pictures","images gallery photos","Browse artwork and saved images."},
    {Q_APP,D_BROWSER,"Browser","https web internet","Read a static web page."},
    {Q_APP,D_AUDIO,"Sound","record audio volume mixer","Mix audio or record a WAV file."},
    {Q_APP,D_CALENDAR,"Calendar","agenda dates","Open the monthly agenda."},
    {Q_APP,D_CALC,"Calculator","math arithmetic","Work with numbers and expressions."},
    {Q_APP,D_QUANTUM,"Quantum","circuits","Explore quantum circuits."},
    {Q_APP,D_RESEARCH,"Research","data samples","Explore sample data."},
    {Q_APP,D_TASKS,"Tasks","process manager windows","Manage open windows."},
    {Q_APP,D_SETTINGS,"Settings","theme color resume preferences","Set the theme and startup options."},
    {Q_APP,D_STUDIO,"Hex Studio Pro X","studio workspace","Open the Studio workspace."},
    {Q_APP,D_LAB,"Hex Lab X","experiment lab","Run a laboratory experiment."},
    {Q_APP,D_NEXUS,"HEX Nexus X","program debug editor","Work on a program in Nexus."},
    {Q_APP,D_WORLD,"Hex Omniverse X","world simulation","Explore a simulation."},
    {Q_APP,D_TERM,"Hex Terminal Pro X","shell scripts console","Open the Terminal workspace."},
    {Q_APP,D_HOME,"Home","desktop lite","Return to MC-8 Home."},
    {Q_ACTION,D_TABS,"Open documents","tabs drafts files","Choose a document tab."},
    {Q_ACTION,D_DISK,"Save disk","commit changes","Keep files on the attached X8 disk."},
    {Q_ACTION,D_TILE,"Tile windows","arrange","Arrange visible windows side by side."},
    {Q_ACTION,D_WINDOWS,"Window controls","snap desktop switch","Choose a layout or another desktop."},
    {Q_ACTION,D_APPS,"All apps","launcher library","Browse the application list."},
    {Q_APP,99,"App Center","apps packages install remove","Install and run MC-8 packages."},
    {Q_APP,119,"Security Center","permissions network lock vault accounts","Check apps, switch profiles and lock the screen."},
    {Q_APP,100,"Workbench","studio source asm m14","Program M14 and inspect live results."},
    {Q_APP,98,"Customize Home","wallpaper colors taskbar view","Change workspace and display settings."},
    {Q_ACTION,R_TOOLS,"R19 tools","plus expanded advanced","Open tools or return to the R17 controls."},
    {Q_APP,R_LAB,"M14 Lab","simulation grid","Use the full grid, sequencer and comparisons."},
    {Q_APP,R_AI,"VXi11","provider chat memory","Open planning, memory and provider controls."},
    {Q_APP,R_WIDGETS,"Home widgets","layout","Switch between the original and widget Home."},
    {Q_APP,R_FILES,"File Explorer","split zip","Open the expanded file manager."},
    {Q_TAB,0,"F1   Monitor","health system report metrics","View health and export a text report."},
    {Q_TAB,1,"F2   Files","records","See guest file sizes and types."},
    {Q_TAB,2,"F3   Memory","pages allocation ram","Inspect guest memory usage."},
    {Q_TAB,3,"F4   Graphics","display screen","Check resolution and display modes."},
    {Q_TAB,4,"F5   Jobs","windows tasks","Inspect running jobs."},
    {Q_TAB,5,"F6   Tests","diagnostics checks","Run checks and inspect the results."},
    {Q_TAB,6,"F7   Studio","bytes map","View a report or M14 byte map."},
    {Q_TAB,7,"F8   M12","coprocessor","View nodes and restore saved runs."},
    {Q_TAB,8,"F9   Network","connection internet","Check the virtual network."},
    {Q_TAB,9,"F10  System log","events notification","Review recent activity."},
    {Q_TAB,10,"F11  Storage","import export windows disk","Manage files and Windows transfers."},
    {Q_TAB,11,"F12  Recovery","restore snapshot backup","Recover an earlier disk generation."}
};
struct quick_entry16 {unsigned kind,index;};
static struct {
    unsigned filter;
    int sel,count;
    struct quick_entry16 hits[MC_FILES+WINDOWS+16+sizeof quick_tools16/sizeof *quick_tools16];
    char docs[16][MC_NAME];
    int status[16];
    char preview[768];
} quick16;

static const char *quick_name16(struct quick_entry16 q){
    if(q.kind==Q_WIN)return window_name(q.index);
    if(q.kind==Q_DOC)return quick16.docs[q.index];
    if(q.kind==Q_FILE)return ramfiles[q.index].name;
    return quick_tools16[q.index].name;
}
static unsigned quick_lower16(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
static int quick_has16(const char *s,const char *word,int n){
    for(;*s;s++){
        int i=0;
        while(i<n&&s[i]&&quick_lower16(s[i])==quick_lower16(word[i]))i++;
        if(i==n)return 1;
    }
    return 0;
}
static void quick_add16(unsigned kind,unsigned index,const char *more){
    unsigned f=quick16.filter,cat=kind==Q_DOC?Q_FILE:kind==Q_TAB?Q_ACTION:kind;
    if(f&&f!=cat)return;
    if(!f&&kind==Q_TAB&&quick_tools16[index].id==7)return;
    struct quick_entry16 e={kind,index};
    const char *name=quick_name16(e),*q=dialog14.value;
    while(*q){
        if(*q==' '){q++;continue;}
        int n=0;while(q[n]&&q[n]!=' ')n++;
        if(!quick_has16(name,q,n)&&!quick_has16(more,q,n))return;
        q+=n;
    }
    quick16.hits[quick16.count++]=e;
}
static void quick_index16(void){
    quick16.count=quick16.sel=0;
    for(unsigned i=0;i<sizeof quick_tools16/sizeof *quick_tools16;i++)
        quick_add16(quick_tools16[i].type,i,quick_tools16[i].keys);
    if(!quick16.filter||quick16.filter==Q_FILE){
        for(unsigned i=0;i<16;i++){
            quick16.status[i]=lite_find16(i,quick16.docs[i],0,0);
            if(quick16.status[i])quick_add16(Q_DOC,i,quick16.status[i]==2?"unsaved draft":"open document");
        }
        for(unsigned i=0;i<MC_FILES;i++){
            if(!ramfiles[i].used)continue;
            unsigned j=0;
            for(;j<16;j++)if(quick16.status[j]&&str_eq(quick16.docs[j],ramfiles[i].name))break;
            if(j==16)quick_add16(Q_FILE,i,ramfiles[i].binary?"binary":"text");
        }
    }
    for(unsigned i=nz;i;i--)quick_add16(Q_WIN,z[i-1],win[z[i-1]].visible?"open":"minimized");
    dirty=1;
}
static int quick_rows16(void){return fb->height>=680?8:6;}
static void quick_move16(int delta){
    if(quick16.count)quick16.sel=clamp(quick16.sel+delta,0,quick16.count-1);
    dirty=1;
}
static void quick_open16(void){
    if(!quick16.count)return;
    struct quick_entry16 q=quick16.hits[quick16.sel];
    if(q.kind==Q_FILE&&ramfiles[q.index].binary)return;
    gui_exit14();
    if(q.kind==Q_WIN){bring(q.index);return;}
    if(q.kind==Q_DOC){gui_event14(D_SELECT+q.index);return;}
    if(q.kind==Q_FILE){
        if(gui_lite14()){
            if(!lite_open_record15(q.index))gui_notify14("Close a document tab and try again.",0);
            sync_view();
        }
        return;
    }
    unsigned id=quick_tools16[q.index].id;
    if(q.kind==Q_TAB)system_center15(id);
    else gui_event14(id);
}
static int quick_key16(unsigned scan,unsigned mods){
    if(scan>=0x3b&&scan<=0x44&&!mods){gui_exit14();system_center15(scan-0x3b);return 1;}
    if((scan==0x57||scan==0x58)&&!mods){gui_exit14();system_center15(scan==0x57?10:11);return 1;}
    if(scan==15){
        quick16.filter=(quick16.filter+(mods&1?4:1))%5;
        quick_index16();return 1;
    }
    if(scan==0x1c){quick_open16();return 1;}
    if(scan==0x48||scan==0x50||scan==0x49||scan==0x51){
        int step=(scan==0x49||scan==0x51)?quick_rows16():1;
        quick_move16(scan==0x48||scan==0x49?-step:step);return 1;
    }
    return 0;
}
static void quick_clip16(int x,int y,const char *s,int max,unsigned fg,unsigned bg){
    char line[90];int i=0;
    while(s[i]&&i<max&&i<86){line[i]=s[i];i++;}
    if(s[i]&&i>=3)line[i-3]=line[i-2]=line[i-1]='.';
    line[i]=0;gui_text14(x,y,line,fg,bg);
}
static int quick_num16(char *s,unsigned n){
    int i=n>9?quick_num16(s,n/10):0;
    s[i++]='0'+n%10;s[i]=0;return i;
}
static void quick_preview16(int x,int y,int w,int h,const char *s,unsigned size,int hex){
    static const char digits[]="0123456789ABCDEF";
    for(int r=0;size&&r+16<=h;r+=18){
        char line[64];int i=0,cols=clamp(w/8,1,62);
        if(hex){
            while(size&&i+3<=cols){
                unsigned b=(unsigned char)*s++;size--;
                line[i++]=digits[b>>4];line[i++]=digits[b&15];line[i++]=' ';
            }
        }else{
            while(size&&i<cols){
                unsigned char c=*s++;size--;
                if(c=='\n')break;
                if(c=='\r')continue;
                line[i++]=c>=32&&c<=126?c:c=='\t'?' ':'.';
            }
        }
        line[i]=0;gui_text14(x,y+r,line,hex?ICE:0xd7e4fa,0x101d32);
    }
}
static void quick_panel16(int px,int py){
    const unsigned base=0x101d32,back=0x16253e,btn=0x263955;
    const char *filters[]={"All","Apps","Files","Windows","Actions"};
    const char *tags[]={"","APP","FILE","WINDOW","ACTION","OPEN","TAB"};
    int rows=quick_rows16(),w=clamp((int)fb->width-72,588,844),h=204+40*rows;
    int x=((int)fb->width-w)/2,y=((int)fb->height-h)/2;
    int a=px-x,b=py-y,split=w/2,first=quick16.sel/rows*rows;
    int left=x+20,right=x+split+8,rw=w-split-28,top=y+148;
    int count=quick16.count,sel=quick16.sel;
    int position=dialog14.caret-(w-100)/8;if(position<0)position=0;
    if(px>=0){
        if(a<0||a>=w||b<0||b>=h||(a>=w-58&&b<46)){gui_exit14();return;}
        if(b>=50&&b<90)dialog14.caret=clamp(position+(a-54)/8,0,dialog14.n);
        if(a>=20&&a<w-20&&b>=102&&b<134){
            for(unsigned i=0;i<5;i++){
                int l=20+(w-40)*i/5;
                if(a>=l&&a<l+(w-40)/5-5){quick16.filter=i;quick_index16();break;}
            }
        }
        if(a>=20&&a<split-8&&b>=148&&b<148+rows*40){
            int i=first+(b-148)/40;
            if(i<count){if(sel==i)quick_open16();else quick16.sel=i;}
        }
        if(b>=h-48&&b<h-14){
            if(a>=20&&a<80)quick_move16(-rows);
            if(a>=86&&a<146)quick_move16(rows);
            if(a>=split+8&&a<w-20)quick_open16();
        }
        dirty=1;return;
    }
    rect(x+6,y+8,w,h,0x070d19);rect(x,y,w,h,0x49658b);
    rect(x+1,y+1,w-2,h-2,back);rect(x+1,y+1,w-2,3,MINT);
    text(left,y+20,"Quick Find",2,PAPER);
    gui_text14(left+148,y+20,"Tab to filter   /   Arrows to select",MUTE,back);
    gui_button14(x+w-56,y+12,36,30,"X",PAPER,btn);
    rect(left,y+50,w-40,40,ICE);rect(left+1,y+51,w-42,38,base);
    rect(left+13,y+63,12,12,MINT);rect(left+15,y+65,8,8,base);
    for(int i=0;i<6;i++)rect(left+23+i,y+73+i,2,2,MINT);
    if(!dialog14.n)gui_text14(left+42,y+63,"Search apps, file names, windows and actions",MUTE,base);
    for(int i=0;i<(w-80)/8&&position+i<dialog14.n;i++)
        console_char14(left+38+i*8,y+63,dialog14.value[position+i],PAPER,base);
    rect(left+37+8*(dialog14.caret-position),y+60,2,20,MINT);
    for(unsigned i=0;i<5;i++){
        int factor=(w-40)*i/5;
        gui_button14(left+factor,y+102,(w-40)/5-5,32,filters[i],quick16.filter==i?MINT:PAPER,quick16.filter==i?0x1b464e:btn);
    }
    rect(right,top,rw,40*rows-4,base);
    if(!count){
        gui_text14(left+8,top+14,"No matches",PAPER,back);
        gui_text14(left+8,top+40,"Try All or use fewer letters.",MUTE,back);
        gui_text14(right+16,top+14,"Ctrl+U clears the search.",MUTE,base);
    }
    for(int i=first;i<first+rows&&i<count;i++){
        struct quick_entry16 q=quick16.hits[i];
        const char *label=quick_name16(q);
        int yy=top+40*(i-first),cw=split-28;
        unsigned bg=i==sel?0x204352:btn;
        rect(left,yy,cw,36,bg);
        if(i==sel)rect(left,yy,3,36,MINT);
        const char *tag=q.kind==Q_DOC&&quick16.status[q.index]==2?"DRAFT":
            q.kind==Q_FILE&&ramfiles[q.index].binary?"BINARY":tags[q.kind];
        gui_text14(left+12,yy+11,tag,q.kind==Q_APP?0xcbb4ff:q.kind==Q_WIN?ICE:MINT,bg);
        quick_clip16(left+76,yy+11,label,(cw-84)/8,PAPER,bg);
        if(i!=sel)continue;
        int tx=right+16,ty=top+16;
        quick_clip16(tx,ty,label,(rw-32)/8,PAPER,base);
        rect(tx,ty+28,rw-32,1,0x2b425e);
        if(q.kind==Q_DOC||q.kind==Q_FILE){
            const char *data=0;unsigned n=0;int bin=0;
            if(q.kind==Q_FILE){
                const struct mc_ramfile *r=&ramfiles[q.index];
                n=r->length<MC_DATA?r->length:MC_DATA;
                data=r->data;bin=r->binary;
                char info[25];int k=quick_num16(info,n);
                const char *unit=bin?" B   /   Hex preview":" B   /   Text file";
                while(*unit)info[k++]=*unit++;
                info[k]=0;gui_text14(tx,ty+42,info,ICE,base);
            }else{
                int state=lite_find16(q.index,0,quick16.preview,sizeof quick16.preview);
                gui_text14(tx,ty+42,state==2?"Unsaved draft":"Open document",state==2?AMBER:MINT,base);
                data=quick16.preview;n=console_len14(data);
            }
            if(n)quick_preview16(tx,ty+74,rw-32,rows*40-108,data,n,bin);
            else gui_text14(tx,ty+74,"Empty document",MUTE,base);
        }else if(q.kind==Q_WIN){
            gui_text14(tx,ty+44,"Window",ICE,base);
            char id[16];quick_num16(id,q.index+1);gui_text14(tx+64,ty+44,id,PAPER,base);
            gui_text14(tx,ty+74,win[q.index].visible?"Open":"Minimized",MINT,base);
            gui_text14(tx,ty+106,"Bring this window forward.",MUTE,base);
        }else{
            const char *s=quick_tools16[q.index].hint;
            gui_text14(tx,ty+44,q.kind==Q_APP?"Application":q.kind==Q_TAB?"System Center":"Desktop action",ICE,base);
            quick_preview16(tx,ty+78,rw-32,72,s,console_len14(s),0);
        }
    }
    gui_button14(left,y+h-48,60,34,"Prev",first?PAPER:MUTE,btn);
    gui_button14(left+66,y+h-48,60,34,"Next",first+rows<count?PAPER:MUTE,btn);
    char info[30];int k=quick_num16(info,count?sel+1:0);
    info[k++]=' ';info[k++]='/';info[k++]=' ';quick_num16(info+k,count);
    gui_text14(left+140,y+h-38,info,MUTE,back);
    int binary=count&&quick16.hits[sel].kind==Q_FILE&&ramfiles[quick16.hits[sel].index].binary;
    gui_button14(right,y+h-48,rw,34,binary?"Binary preview only":count?"Open   /   Enter":"Open",
                 count&&!binary?base:MUTE,count&&!binary?MINT:btn);
}
