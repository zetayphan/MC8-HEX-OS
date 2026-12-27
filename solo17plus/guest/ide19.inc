/* Workbench project forms share the desktop modal and keyboard handling. */
static const char *builder_field19(unsigned,const char *);
static void studio_prompt19(unsigned id,const char *title,const char *guide,const char *hint,unsigned max){
    static struct form14 form;
    form=(struct form14){id,title,guide,hint,"Apply",max};
    gui_exit14();dialog14.field=&form;
}
static int studio_slug19(const char *s){
    if(!*s)return 0;
    for(;*s;++s)if((*s<'a'||*s>'z')&&(*s<'0'||*s>'9')&&*s!='_'&&*s!='-')return 0;
    return 1;
}
static const char *studio_form19(unsigned id,const char *name){
    if(id!=190&&id!=191)return builder_field19(id,name);
    if(!studio_slug19(name)||console_len14(name)>18)return "Use 1 to 18 lowercase letters, digits, dashes or underscores.";
    char path[MC_NAME]="projects/";
    int at=9;
    if(id==191){
        at=fm_leaf17(bench18.path)-bench18.path;
        if(!at){at=10;wb_copy18(path,"workbench/",MC_NAME);}
        else wb_copy18(path,bench18.path,at+1);
    }
    int n=console_len14(name);
    if(at+n+(id==190?9:4)>=MC_NAME)return "Shorten the folder or file name.";
    wb_copy18(path+at,name,MC_NAME-at);at+=n;
    if(id==190){
        path[at++]='/';path[at]=0;
        for(int i=0;i<MC_FILES;i++)if(ramfiles[i].used){
            int k=0;while(k<at&&ramfiles[i].name[k]==path[k])k++;
            if(k==at)return "Project already exists. Choose a new name.";
        }
    }
    wb_copy18(path+at,id==190?"main.asm":".asm",MC_NAME-at);
    const char *body=id==190?bench18.src:"; New module\nMOV R0, 0\n";
    if(ram_index(path)>=0||m11_draft16(path))return "This file is already in use.";
    if(!ram_binary(path,(const uint8_t*)body,console_len14(body)))return "Check the file budget in Storage.";
    ramfiles[ram_index(path)].binary=0;
    wb_open19(path);
    gui_notify14("Source created. Use Save disk to keep your project.",1);return 0;
}
static void wb_highlight19(int x,int y,const char *s,int cols,unsigned bg){
    int first=1,comment=0;
    unsigned color=PAPER;
    for(int i=0;s[i]&&i<cols;i++){
        char a=s[i];
        if(a==';')comment=1;
        if(comment)color=0x8ca8bf;
        else if(a==' '||a==',')color=MUTE;
        else if(!i||s[i-1]==' '||s[i-1]==','){
            color=first?MINT:((a=='R'||a=='r')?0xc6b0ff:AMBER);
            first=0;
        }
        console_char14(x+8*i,y,a,color,bg);
    }
}
static int wb_tabs19(int x,int y,int w,int h,int px,int py){
    (void)h;
    int draw=px<0;
    const char *cmd[]={"+ Project","+ File","Folder","Reset"};
    for(int i=0;i<4;i++){
        int l=i==0?w-309:i==1?w-220:i==2?w-154:0;
        int width=i==0?84:i==1?61:i==2?71:62;
        int t=0;
        if(i==2||i==3){l=i==2?w-145:w-71;t=78;}
        if(draw)gui_button14(x+l,y+t,width,28,cmd[i],i<2?MINT:ICE,SC_ALT);
        else if(hit18(px,py,l,t,width,28)){
            if(i<2)studio_prompt19(190+i,i?"New ASM file":"Create project",i?
                "Create an ASM file in the current folder. Omit .asm.":
                "Copy the current source into projects/name/main.asm.",i?"filter":"wave",18);
            else if(i==2){
                if(!*bench18.path)fm_go17("projects");
                else files_reveal17(bench18.path);
                system_center15(1);
            }else{
                wb_reset19();
                gui_notify14("Reset registers and execution position. Live M14 state retained.",1);
            }
            return 1;
        }
    }
    int slots=clamp((w-152)/136,3,8);
    int activeId=*bench18.path?ram_index(bench18.path):-1,rank=0;
    for(int i=0;i<=activeId;i++)if(ramfiles[i].used&&!ramfiles[i].binary&&wb_path18(ramfiles[i].name))rank++;
    int start=rank/slots*slots,j=0;
    for(int i=-1;i<MC_FILES&&j<start+slots;i++){
        if(i>=0&&(!ramfiles[i].used||ramfiles[i].binary||!wb_path18(ramfiles[i].name)))continue;
        int idx=j++-start;if(idx<0)continue;
        int l=idx*(w-155)/slots,wide=(idx+1)*(w-155)/slots-l-4,selected=activeId==i;
        if(draw){
            unsigned bg=selected?0x214866:SC_ALT;
            rect(x+l,y+78,wide,28,bg);
            const char *label=i<0?"Example.asm":fm_leaf17(ramfiles[i].name);
            quick_clip16(x+l+7,y+85,label,(wide-14)/8,selected?MINT:PAPER,bg);
            if(selected)rect(x+l,y+104,wide,2,MINT);
        }else if(hit18(px,py,l,78,wide,28)){
            if(selected)wb_action18(1);
            else if(i<0){bench18.path[0]=0;bench18.launched[0]=0;wb_source18(0);}
            else wb_open19(ramfiles[i].name);
            return 1;
        }
    }
    return 0;
}
