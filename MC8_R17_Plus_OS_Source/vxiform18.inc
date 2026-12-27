/* Native search uses keyboard input and the guest disk only. */
static struct {
    int mode;
    char query[81],preview[VX_PROMPT15+1];
    unsigned visited,id;
    const char *error;
} vxform18;
static void vx_close18(void){vxform18=(typeof(vxform18)){0};}
static void vx_search18(unsigned before){
    vxform18.id=vxi_search18(vxform18.query,before,vxform18.preview,sizeof vxform18.preview);
    vxform18.visited=1;
    vxform18.error=vxform18.id?0:before?"No earlier match. Choose Search to start again.":"No saved chat matches this search.";
}
static void vx_open18(int mode){
    vx_close18();
    vxi_cancel17();
    vx_sheet17=0;
    vxform18.mode=mode;
    if(mode==2){vxform18.query[0]=0;vx_search18(0);}
}
int vxi_key18(unsigned scan,unsigned mods,char ch){
    if(!vxform18.mode)return 0;
    if(scan==1){vx_close18();return 1;}
    if(scan==0x1c||scan==15){vx_search18(0);return 1;}
    char *dst=vxform18.query;int n=console_len14(dst);
    if((mods&2)&&scan==0x16)dst[0]=0;
    else if(scan==14&&n)dst[--n]=0;
    else if(!(mods&6)&&ch>=32&&ch<=126){
        if(n+1>=sizeof vxform18.query){vxform18.error="Field is full.";return 1;}
        dst[n]=ch;dst[n+1]=0;
    }else return 1;
    vxform18.error=0;vxform18.visited=0;return 1;
}
static void vx_box18(int x,int y,int w,const char *val,const char *hint,int active,int hidden){
    int count=console_len14(val),max=clamp((w-24)/8,4,152);
    rect(x,y,w,34,0x111c32);rect(x,y+32,w,2,active?MINT:0x384864);
    if(!count){vx_preview15(x+10,y+9,hint,max,active?ICE:MUTE,0x111c32);return;}
    if(hidden){
        char stars[24];int j=0;
        while(j<count&&j<20){stars[j]='*';j++;}stars[j]=0;
        vx_preview15(x+10,y+9,stars,max,MINT,0x111c32);
    }else vx_preview15(x+10,y+9,count>max?val+count-max:val,max,PAPER,0x111c32);
}
static void vx_form18(int x,int y,int w,int h,int px,int py){
    int draw=px<0,search=vxform18.mode==2;
    unsigned bg=0x10192c,button=0x273852;
    if(draw){
        rect(x,y,w,h,bg);
        text(x+16,y+16,"Search saved chats",2,PAPER);
        gui_button14(x+w-110,y+10,96,30,"Back",ICE,button);
    }else if(vx_inside15(px,py,w-110,10,96,30)){vx_close18();return;}
    if(w<500||h<390){
        if(draw)vx_center15(x,y+95,w,"Expand this window to continue.",MUTE,bg);
        return;
    }
    int bottom=h-48;
    if(search){
        if(draw){
            gui_text14(x+16,y+62,"Search saved questions and replies on this disk",MUTE,bg);
            vx_box18(x+16,y+88,w-156,vxform18.query,"Type words or leave empty for all archives",1,0);
            gui_button14(x+w-129,y+88,113,34,"Search",BASE,MINT);
            if(vxform18.visited&&vxform18.id){
                rect(x+16,y+143,w-32,119,0x1a2a46);
                gui_text14(x+32,y+161,"Saved chat",ICE,0x1a2a46);
                number(x+128,y+164,vxform18.id,1,MINT);
                vx_lines15(x+32,y+186,clamp((w-68)/8,8,150),vxform18.preview,0,3,1,PAPER,0x1a2a46);
                gui_text14(x+16,y+278,"Resuming replaces the current chat.",AMBER,bg);
                gui_button14(x+16,y+bottom,135,34,"Older match",ICE,button);
                gui_button14(x+w-182,y+bottom,166,34,"Resume chat",BASE,MINT);
            }
        }else if(vx_inside15(px,py,w-129,88,113,34))vx_search18(0);
        else if(vxform18.visited&&vxform18.id){
            if(vx_inside15(px,py,16,bottom,135,34))vx_search18(vxform18.id);
            else if(vx_inside15(px,py,w-182,bottom,166,34)){
                vx_history_id17=vxform18.id;
                vx_close18();vx_sheet17=2;
            }
        }
    }
    if(draw&&vxform18.error)vx_preview15(x+16,y+bottom-22,vxform18.error,clamp((w-36)/8,6,150),AMBER,bg);
}
