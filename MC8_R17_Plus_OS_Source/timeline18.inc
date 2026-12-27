static int versionPage18,versionCount18=-1,versionSlot18=-1;
static unsigned versionGen18;
static void resetpoint18(void){versionSlot18=-1;versionPage18=0;request17=-1;}
static void history_panel18(int x,int y,int w,int h,int px,int py){
    int paint=px<0;
    int rows=clamp((h-113)/31,2,12);
    int pages=versionCount18>0?(versionCount18+rows-1)/rows:1;
    versionPage18=clamp(versionPage18,0,pages-1);
    if(paint){
        text(x,y+4,"File history",2,MINT);
        sc_num15(x+165,y+5,versionGen18,ICE,SC_BG);
        gui_button14(x+w-120,y,116,30,"Timeline",PAPER,SC_ALT);
        gui_text14(x+4,y+41,"Compare with current guest files",MUTE,SC_BG);
        if(w>=690)gui_text14(x+w-340,y+41,"Copy into recovered/ to keep both versions",ICE,SC_BG);
        if(versionCount18<1)gui_text14(x+8,y+78,versionCount18<0?"Snapshot no longer valid. Refresh.":"Empty checkpoint.",AMBER,SC_BG);
    }else if(hit18(px,py,w-120,0,116,30)){resetpoint18();return;}
    for(int k=0;k<rows&&k+versionPage18*rows<versionCount18;k++){
        struct history18 *r=compare18+k+versionPage18*rows;
        int t=66+k*31,bg=k%2?SC_CARD:SC_ALT;
        if(paint){
            rect(x,y+t,w-4,28,bg);
            quick_clip16(x+8,y+t+7,r->name,(w-315)/8,PAPER,bg);
            sc_num15(x+w-300,y+t+7,r->bytes,MUTE,bg);
            gui_text14(x+w-207,y+t+7,r->status==2?"Missing":r->status?"Changed":"Same",r->status?AMBER:MINT,bg);
            gui_button14(x+w-116,y+t,112,28,"Save copy",BASE,MINT);
        }else if(hit18(px,py,w-116,t,112,28)){
            char out[MC_NAME];
            if(recover_file18(versionSlot18,versionGen18,r->name,out)){
                resetpoint18();system_center15(1);files_reveal17(out);gui_notify14("Copied to recovered/. Save disk to keep the file.",1);
            }else gui_notify14("Copy failed. Refresh and check storage.",0);
            return;
        }
    }
    if(paint){
        gui_button14(x,y+h-35,120,32,"Previous",versionPage18?PAPER:MUTE,SC_ALT);
        gui_button14(x+w-123,y+h-35,120,32,"Next",versionPage18+1<pages?PAPER:MUTE,SC_ALT);
        sc_num15(x+w/2-40,y+h-26,versionPage18+1,ICE,SC_BG);
        gui_text14(x+w/2-6,y+h-26,"/",MUTE,SC_BG);sc_num15(x+w/2+13,y+h-26,pages,PAPER,SC_BG);
    }else if(py>=h-35)versionPage18=clamp(versionPage18+(px<120?-1:px>=w-123?1:0),0,pages-1);
}
