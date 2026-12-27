/* A named desktop preset records appearance only. Desktop programs and
   files remain shared, just as they do when changing virtual desktops. */
static struct {
    uint8_t art[32][64];
    unsigned enabled;
} backdrop;
static uint64_t focus_end;
static unsigned focus_done;
void lite_wall(int width,int height){APP11_VOID(A_LITE) 
#ifdef HAVE_PAINT_PREVIEW
    if(paint_preview(0,0,width,height,1))return;
#endif
    if(!backdrop.enabled)return;
    for(int y=0;y<32;y++)for(int x=0;x<64;x++){
        unsigned rgb=inks[backdrop.art[y][x]];
        rect(x*width/64,y*height/32,(x+1)*width/64-x*width/64,
             (y+1)*height/32-y*height/32,(rgb&0xfefefe)>>1);
    }
}
void lite_clock(int x,int y){APP11_VOID(A_LITE) 
    uint64_t now=timer_ticks;
    if(focus_end&&focus_end<=now){focus_end=0;focus_done=1;}
    if(focus_end){
        native_text(x,y,"FOCUS",1,MUTED);
        native_num(x+38,y,(unsigned)((focus_end-now+99)/100),1,AQUA);
    }else if(focus_done)native_text(x,y,"FOCUS DONE",1,FRUIT);
}
static int lx_prefs(const char *s){
    const char *a;
    if(str_eq(s,"wallpaper")){
#ifdef HAVE_PAINT_PREVIEW
        paint_wall_clear();
#endif
        copy_art(*backdrop.art,*canvas);backdrop.enabled=1;print("Paint canvas applied\n");
    }else if(str_eq(s,"wallpaper off")){
#ifdef HAVE_PAINT_PREVIEW
        paint_wall_clear();
#endif
        backdrop.enabled=0;print("Default desktop background\n");
    }else if((a=take(s,"focus"))){
        if(str_eq(a,"stop")){focus_end=0;focus_done=0;print("Timer cleared\n");}
        else if(!*a){
            uint64_t now=timer_ticks;
            if(focus_end>now){print_num((focus_end-now+99)/100);print(" seconds remaining\n");}
            else print(focus_end||focus_done?"Focus complete\n":"focus MINUTES (1..1440)\n");
        }else{
            int m=readval(&a,1440);
            if(m<1||*a)print("focus MINUTES (1..1440)\n");
            else{focus_end=timer_ticks+6000ull*m;focus_done=0;print("Focus timer started\n");}
        }
    }else if((a=take(s,"preset save"))){
        uint8_t b[2056]={'M','C','P','6',theme,pen,backdrop.enabled,0};
        memcpy(b+8,backdrop.art,2048);
        if(ram_binary(a,b,sizeof b))print("Desktop preset saved\n");
        else print("Choose a fresh file\n");
    }else if((a=take(s,"preset load"))){
        uint8_t b[2056];
        int ok=ram_bytes(a,b,sizeof b)==sizeof b&&b[0]=='M'&&b[1]=='C'&&b[2]=='P'&&b[3]=='6'
               &&b[4]<3&&b[5]<10&&b[6]<2;
        for(int j=8;ok&&j<2056;j++)if(b[j]>9)ok=0;
        if(ok){
            theme=b[4];pen=b[5];backdrop.enabled=b[6];
            memcpy(backdrop.art,b+8,2048);print("Desktop preset loaded\n");
        }else print("Invalid preset\n");
    }else if(str_eq(s,"settings")){
        print("theme / wallpaper / wallpaper off / focus 25 / focus stop\n"
              "preset save FILE / preset load FILE / win desk 1..3\n");
    }else return 0;
    return 1;
}
