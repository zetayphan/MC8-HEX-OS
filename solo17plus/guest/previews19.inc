/* Sample before other windows obscure this one. No provider panel or modal
   is copied. Thumbnails never leave this process. */
static int hoverId19=-1,hoverX19,hoverFrame19;
static uint64_t hoverSince19;
static void tick_hover19(void){
    int k=0,id=-1,cx=0;
    if(!drag&&!mb&&!dialog14.field&&!dialog14.count&&my>=(int)fb->height-BOTTOM){
        for(unsigned i=0;i<WINDOWS;i++)if(win[i].used){
            int left=tray_x(k),right=tray_x(k+1);
            if(mx>=left&&mx<right){id=i;cx=(left+right)/2;break;}
            k++;
        }
    }
    if(hoverId19!=id){
        hoverId19=id;hoverX19=cx;hoverSince19=timer_ticks;hoverFrame19=0;dirty=1;
    }
    if(id>=0&&timer_ticks-hoverSince19>=18){
        int n=ui18.still?9:clamp((int)(timer_ticks-hoverSince19-17),1,9);
        if(hoverFrame19!=n){dirty=1;hoverFrame19=n;}
    }
}
static void capture19(unsigned id){
    if(win[id].kind==ASSISTANT){cached19[id]=0;return;}
    if(cached19[id]&&timer_ticks-lastShot19[id]<20&&hoverId19!=(int)id)return;
    struct box b=win[id].b;
    if(b.w<1||b.h<1)return;
    unsigned stride=fb->pitch/4;
    const volatile uint32_t *p=fb->address;
    for(int j=0;j<96;j++){
        int row=b.y+(2*j+1)*b.h/192;
        for(int i=0;i<160;i++){
            int col=b.x+(2*i+1)*b.w/320;
            thumb19[id][j][i]=(unsigned)row<fb->height&&(unsigned)col<fb->width?p[row*stride+col]:0;
        }
    }
    cached19[id]=1;lastShot19[id]=timer_ticks;
}
static void preview19(void){
    int id=hoverId19;
    if(id<0||id>=WINDOWS||!win[id].used||!hoverFrame19||dialog14.field||dialog14.count)return;
    int x=clamp(hoverX19-87,7,(int)fb->width-181),y=fb->height-BOTTOM-138+9-hoverFrame19;
    rect(x-1,y-1,176,130,MINT);rect(x,y,174,128,BASE);
    quick_clip16(x+7,y+6,window_name(id),20,MINT,BASE);
    if(!cached19[id]){gui_text14(x+11,y+59,"Preview hidden",MUTE,BASE);return;}
    unsigned stride=fb->pitch/4;
    volatile uint32_t *p=fb->address;
    for(int j=0;j<96;j++)for(int i=0;i<160;i++)p[(y+25+j)*stride+x+7+i]=thumb19[id][j][i];
}
