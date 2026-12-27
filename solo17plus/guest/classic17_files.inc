/* R17 single-pane Files. The record catalog, file operations, dialogs,
   keyboard selection and drop targets all belong to the shared Explorer.
   Both layouts use the same folder, clipboard and selection. */
static void classic_preview17(int x,int y,int w,int h){
    rect(x,y,w,h,FM_DARK);
    if(fm17.selected<0){
        const char *hint[]={"Select an item to preview it.","Open a folder to browse it.","Drag an item onto a folder.","Save disk keeps your changes."};
        if(w>=224)text(x+14,y+15,"Preview",2,ICE);
        else gui_text14(x+10,y+13,"Preview",ICE,FM_DARK);
        for(int i=0;i<4&&48+i*24<h-16;i++)if((int)console_len14(hint[i])*8<=w-24)
            gui_text14(x+12,y+46+i*24,hint[i],MUTE,FM_DARK);
        return;
    }
    struct fm_row17 *row=&fm17.row[fm17.selected];
    quick_clip16(x+12,y+10,fm_leaf17(row->name),(w-24)/8,PAPER,FM_DARK);
    if(row->id<0){
        gui_text14(x+12,y+36,"Folder",AMBER,FM_DARK);
        if(w>=211&&h>=99)gui_text14(x+12,y+67,"Choose Open to browse.",MUTE,FM_DARK);
        return;
    }
    const struct mc_ramfile *r=ramfiles+row->id;
    char info[32];int j=quick_num16(info,row->bytes);
    const char *suffix=w>=265?" bytes":" B";
    while(*suffix)info[j++]=*suffix++;
    info[j]=0;
    gui_text14(x+12,y+40,info,ICE,FM_DARK);
    int hex=fm17.hex||r->binary;
    gui_button14(x+w-71,y+32,61,28,r->binary?"Binary":hex?"Text":"Hex",r->binary?MUTE:MINT,r->binary?FM_DARK:FM_ON);
    if(h>85)quick_preview16(x+12,y+69,w-24,h-72,r->data,r->length,hex);
}
static void classic_files17(int x,int y,int w,int h,int px,int py){
    if(w<410||h<198)return;
    int paint=px<0,wide=w>=650,high=h>=300;
    int top=high?64:36,bar=h-(high?74:66),rh=high?30:23,list=wide?w*54/100:w*52/100;
    int rows=(bar-top-3)/rh;
    fm17.x=x;fm17.y=y;fm17.w=w;fm17.h=h;fm17.top=top;fm17.rh=rh;fm17.rows=rows;fm17.list=list;
    if(!paint&&fm17.form){fm_modal17(px,py);return;}
    fm_catalog17();
    int bin=fm_same17(fm17.cwd,"trash"),has=fm17.selected>=0;
    struct fm_row17 *current=has?fm17.row+fm17.selected:0;
#ifndef MC8_OPTICAL17
    /* Match Explorer's read-only export exception for simulation runs. */
    int run=current&&current->id>=0&&fm_suffix17(current->name,".bin")&&
        (fm_prefix17(current->name,"m14/run")||fm_prefix17(current->name,"m13/run"));
    int exportable=current&&current->id>=0&&!bin&&(run||!fm_protect17(current->name));
#endif
    int unit=wide?98:66;
    if(paint){
        gui_button14(x,y,62,30,"Root",*fm17.cwd?PAPER:MINT,*fm17.cwd?FM_BTN:FM_ON);
        gui_button14(x+66,y,52,30,"Up",*fm17.cwd?PAPER:MUTE,FM_BTN);
        gui_button14(x+122,y,56,30,"Bin",bin?AMBER:PAPER,bin?0x503736:FM_BTN);
        int room=w-2*unit-204;
        const char *path=*fm17.cwd?fm17.cwd:"My files";
        int off=console_len14(path)-room/8;if(off<0)off=0;
        if(room>=42)gui_text14(x+189,y+8,path+off,ICE,0x10192c);
#ifdef MC8_OPTICAL17
        gui_button14(x+w-2*unit,y,unit-4,30,"Storage",MINT,FM_ON);
        gui_button14(x+w-unit,y,unit,30,"Save disk",diskready?ICE:MUTE,FM_BTN);
#else
        gui_button14(x+w-2*unit,y,unit-4,30,"Import",MINT,FM_ON);
        gui_button14(x+w-unit,y,unit,30,"Export",exportable?ICE:MUTE,FM_BTN);
#endif
        if(high){
            gui_text14(x+9,y+42,"Name",MUTE,0x10192c);
            gui_text14(x+list-64,y+42,"Type",MUTE,0x10192c);
        }
        int start=fm17.page*rows;
        for(int i=0;i<rows&&i+start<fm17.n;i++){
            const struct fm_row17 *r=fm17.row+i+start;
            int b=r->id>=0&&ramfiles[r->id].binary,sel=i+start==fm17.selected;
            unsigned bg=sel?FM_ON:i%2?FM_CARD:0x20324a;
            int yy=y+top+i*rh;
            rect(x,yy,list,rh-2,bg);
            if(sel)rect(x,yy,3,rh-2,MINT);
            int cy=yy+(rh-2)/2;
            fm_badge17(x+11,cy-8,r->id<0,b,bg);
            quick_clip16(x+37,cy-7,fm_leaf17(r->name),(list-110)/8,sel?MINT:PAPER,bg);
            gui_text14(x+list-64,cy-7,r->id<0?"Folder":b?fm_image17(r->name)?"Image":
                 fm_suffix17(r->name,".mp3")||fm_suffix17(r->name,".wav")?"Audio":"Binary":"Text",MUTE,bg);
        }
        if(!fm17.n)gui_text14(x+12,y+top+14,bin?"Bin is empty":"This folder is empty",MUTE,0x10192c);
        classic_preview17(x+list+8,y+38,w-list-8,bar-44);
    }else{
        if(py<30){
            if(px<62)fm_go17("");
            else if(px>=66&&px<118)fm_up17();
            else if(px>=122&&px<178)fm_go17("trash");
#ifdef MC8_OPTICAL17
            else if(px>=w-unit)gui_disk14();
            else if(px>=w-2*unit&&px<w-unit-4)system_center15(10);
#else
            else if(px>=w-unit)fm_export18(current,exportable);
            else if(px>=w-2*unit&&px<w-unit-4)win_import17();
#endif
            return;
        }
        if(px>=w-71&&px<w-10&&py>=70&&py<98&&has&&current->id>=0&&!ramfiles[current->id].binary){
            fm17.hex=!fm17.hex;return;
        }
        int k=fm_hit17(px,py);
        if(k>=0){
            fm17.held=k==fm17.selected?2:1;
            fm_copy17(fm17.dragname,fm17.row[k].name);
            fm_step17(k);return;
        }
    }
    const char *actions[]={"Open","Copy","Cut","Paste","Rename","Delete",wide?"New folder":"Folder"};
    int cnt=bin?3:7;
    for(int j=0;j<cnt;j++){
        int left=w*j/cnt,bw=w*(j+1)/cnt-left-4;
        int a=bin?(j==0?FM_OPEN:j==1?FM_TRASH:FM_ERASE):j;
        const char *label=bin?(j==0?"Open":j==1?"Restore":"Erase"):actions[j];
        int enabled=a==FM_MKDIR||(a==FM_PASTE?*fm17.clip||fm18.clip.n:has);
        unsigned ink=!enabled?MUTE:a==FM_OPEN||a==FM_MKDIR||(bin&&a==FM_TRASH)?MINT:
            a==FM_ERASE||a==FM_TRASH?AMBER:PAPER;
        if(paint)gui_button14(x+left,y+bar,bw,high?31:28,label,ink,enabled&&ink==MINT?FM_ON:FM_BTN);
        else if(py>=bar&&py<bar+(high?31:28)&&px>=left&&px<left+bw){
            fm_action17(a);return;
        }
    }
    int bottom=h-(high?34:31),pages=fm17.n?(fm17.n-1)/rows+1:1;
    if(paint){
        gui_button14(x,y+bottom,58,31,"Prev",fm17.page?PAPER:MUTE,FM_BTN);
        gui_button14(x+62,y+bottom,58,31,"Next",fm17.page+1<pages?PAPER:MUTE,FM_BTN);
        char count[32];int i=quick_num16(count,fm17.page+1);
        count[i++]='/';quick_num16(count+i,pages);gui_text14(x+132,y+bottom+8,count,MUTE,0x10192c);
        if(fm18.clip.n&&w>=555){
            char batch[32];int n=quick_num16(batch,fm18.clip.n);
            fm_copy17(batch+n,fm17.cut?" to move":" to copy");
            gui_text14(x+232,y+bottom+8,batch,MINT,0x10192c);
        }else if(*fm17.clip&&w>=555){
            gui_text14(x+232,y+bottom+8,fm17.cut?"Cut":"Copy",MINT,0x10192c);
            quick_clip16(x+276,y+bottom+8,fm_leaf17(fm17.clip),(w-448)/8,PAPER,0x10192c);
        }else if(w>=720)gui_text14(x+218,y+bottom+8,bin?"Restore returns items to their old paths.":"Select to preview. Drag into a folder.",MUTE,0x10192c);
        gui_button14(x+w-149,y+bottom,149,31,bin?"Back to files":"+ New text",BASE,MINT);
        if(fm17.form)fm_modal17(-1,-1);
    }else if(py>=bottom&&py<bottom+31){
        if(px>=w-149){if(bin)fm_go17("");else fm_action17(FM_NEW);}
        else if(px<120){
            fm17.page=clamp(fm17.page+(px<58?-1:1),0,pages-1);fm17.sel[0]=0;
        }
    }
}
