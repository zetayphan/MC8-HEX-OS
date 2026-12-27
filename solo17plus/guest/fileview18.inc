static void fm_storage18(int x,int y,int w,const char *folder){
    unsigned used=0,records=0,bytes=0;
    for(unsigned i=0;i<MC_FILES;i++){
        struct mc_ramfile *r=ramfiles+i;
        if(!r->used)continue;
        used++;
        if(!*folder||fm_below17(r->name,folder)){bytes+=r->length;records++;}
    }
    char line[64];
    unsigned cap=quota18();
    int n=quick_num16(line,records);
    line[n++]='/';n+=quick_num16(line+n,cap);fm_copy17(line+n," records   ");n+=11;
    n+=quick_num16(line+n,(bytes+1023)/1024);fm_copy17(line+n," KiB");
    quick_clip16(x,y,line,w/8,MUTE,FM_DARK);
    rect(x,y+23,w,6,0x33445e);
    unsigned a=used>=cap?w:w*used/cap,b=records>=cap?w:w*records/cap;
    if(used)rect(x,y+23,a?a:1,6,0x706193);
    if(records)rect(x,y+23,b?b:1,6,MINT);
}
static void fm_drawlist18(int x,int y,int list,int secondary){
    int start=fm17.page*fm17.rows;
    int multi=!secondary&&fm18.multi;
    for(int i=0;i<fm17.rows&&i+start<fm17.n;i++){
        const struct fm_row17 *r=fm17.row+i+start;
        int b=r->id>=0&&ramfiles[r->id].binary;
        int sel=multi?fm_marked18(r->name)>=0:i+start==fm17.selected;
        unsigned bg=sel?FM_ON:secondary?(i%2?FM_DARK:0x182842):i%2?FM_CARD:0x20324a;
        int yy=y+fm17.top+i*fm17.rh;
        rect(x,yy,list,fm17.rh-2,bg);
        if(sel)rect(x,yy,3,fm17.rh-2,MINT);
        int cy=yy+(fm17.rh-2)/2;
        if(multi){
            rect(x+11,cy-7,14,14,sel?MINT:MUTE);
            rect(x+13,cy-5,10,10,bg);
            if(sel)rect(x+15,cy-3,6,6,MINT);
        }else fm_badge17(x+11,cy-8,r->id<0,b,bg);
        quick_clip16(x+37,cy-7,*fm18.query?r->name:fm_leaf17(r->name),(list-106)/8,sel?MINT:PAPER,bg);
        gui_text14(x+list-61,cy-7,r->id<0?"Folder":fm_suffix17(r->name,".zip")?"ZIP":
            b?fm_image17(r->name)?"Image":fm_sound18(r->name)?"Audio":"Binary":"Text",MUTE,bg);
    }
    if(!fm17.n)gui_text14(x+10,y+fm17.top+10,*fm18.query?"No matches":
        fm_same17(fm17.cwd,"trash")?"Bin is empty":"This folder is empty",MUTE,0x10192c);
}
static void fm_other18(int x,int y,int w,int h){
    char was=fm18.query[0];fm18.query[0]=0;
    fm_swap18();fm_catalog17();
    fm_drawlist18(x,y,w,1);
    fm_swap18();fm18.query[0]=was;fm_catalog17();
}
static void fm_tools18(int x,int y,int w,int px,int py,int bin,int has){
    const char *labels[]={*fm18.query?"Clear":"Find",fm18.multi?"Done":"Select","ZIP","Extract",
        w>=600?"Open with":"Viewer",fm18.split?(w>=600?"Preview":"Single"):"Split","Swap"};
    int count=fm18.split?7:6;
    int screen=w>=760?w-170:w;
    for(int i=0;i<count;i++){
        int left=i*screen/count,bw=(i+1)*screen/count-left-4;
        int enabled=(i==0||i==1)?!bin:i==2?!bin&&has:
            i==3||i==4?!bin&&has&&!fm18.multi:1;
        int on=(i==0&&*fm18.query)||(i==1&&fm18.multi)||(i==5&&fm18.split);
        if(px<0)gui_button14(x+left,y+35,bw,24,labels[i],!enabled?MUTE:on?MINT:ICE,on?FM_ON:0x1b3049);
        else if(px>=left&&px<left+bw&&py>=35&&py<59){
            dirty=1;
            if(!enabled){gui_notify14("Choose a user file first.",0);return;}
            if(i==0)fm_action17(FM_SEARCH);
            else if(i==1){fm18.multi=!fm18.multi;fm18.chosen.n=0;fm17.sel[0]=0;}
            else if(i==2)fm_action17(FM_PACK);
            else if(i==3)fm_action17(FM_UNZIP);
            else if(i==4)fm_action17(FM_WITH);
            else if(i==5)fm18.split=!fm18.split;
            else {fm_clear18();fm_swap18();}
            return;
        }
    }
    if(px<0&&w>=760){
        const char *s=fm18.split?(*fm18.other.cwd?fm18.other.cwd:"My files"):fm18.multi?"Select up to 64":"Explorer";
        quick_clip16(x+screen+6,y+40,s,(w-screen-8)/8,MUTE,0x10192c);
    }
}
static void fm_export18(const struct fm_row17 *current,int exportable){
    if(vm_policy19(99)&8){gui_notify14("Windows file transfers blocked in Security Center.",0);return;}
    if(!exportable){gui_notify14("Select a user file or folder.",0);return;}
    if(!fm18.multi&&current&&current->id>=0){win_export17(current->id);return;}
    unsigned bytes=0;
    const char *err=fm_pack18(0,&bytes);
    if(err){gui_notify14(err,0);return;}
    int ok=vm_export17(transfer17,bytes,"selection.zip");
    if(ok)gui_notify14(ok>0?"Exported selection as a ZIP.":"Choose a new writable name.",ok>0);
}
