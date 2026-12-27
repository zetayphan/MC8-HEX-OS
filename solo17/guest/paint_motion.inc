/* A GIF keeps an independent copy of its source. Only decode one rectangle
   per callback. Two otherwise idle preview slots hold the current composite
   and the backup needed for the restore-to-previous disposal method. */
static struct {
    uint8_t data[5<<20];
    unsigned size,at,start,w,h,colors,frames,repeat,loops,delay,dispose;
    unsigned left,top,width,height,playing;
    PaintRGB background;
    uint64_t deadline;
} movie;
static PaintRGB gif_rgb(const uint8_t *p){return (PaintRGB){p[0],p[1],p[2]};}
static int gif_next(void){
    const uint8_t *p=movie.data;
    unsigned i=movie.at,n=movie.size,delay=10,dispose=0,trans=256;
    int clear=movie.frames==0;
    if(!movie.size)return 0;
    for(;;){
        if(i>=n)return 0;
        if(p[i]==59){
            if(clear||!movie.repeat||(movie.repeat!=~0u&&movie.loops>=movie.repeat))return 0;
            i=movie.start;movie.loops++;clear=1;continue;
        }
        if(p[i]!=33)break;
        if(i+3>n)return 0;
        if(p[i+1]==249){
            if(i+8>n||p[i+2]!=4||p[i+7])return 0;
            dispose=(p[i+3]>>2)&7;delay=pic_le(p+i+4);
            trans=(p[i+3]&1)?p[i+6]:256;
        }else if(p[i+1]==255&&i+19<=n&&p[i+2]==11&&p[i+14]==3&&p[i+15]==1){
            const char *label="NETSCAPE2.0";unsigned j=0;
            while(j<11&&p[i+3+j]==label[j])j++;
            if(j==11){unsigned r=pic_le(p+i+16);movie.repeat=r?r:~0u;}
        }
        i+=2;
        while(i<n&&p[i])i+=1+p[i];
        if(i>=n)return 0;
        i++;
    }
    if(i+11>n||p[i++]!=44)return 0;
    unsigned l=pic_le(p+i),t=pic_le(p+i+2),sw=pic_le(p+i+4),sh=pic_le(p+i+6),flag=p[i+8];i+=9;
    if(!sw||!sh||l+sw>movie.w||t+sh>movie.h||sw*sh>sizeof pic.pixels)return 0;
    unsigned colors=movie.colors,offset=13;
    if(flag&128){colors=2u<<(flag&7);offset=i;i+=3*colors;}
    if(!colors||i>=n)return 0;
    unsigned depth=p[i++],bytes=0;
    while(i<n&&p[i]){
        unsigned m=p[i++];if(m>n-i)return 0;
        while(m--)pic.file[bytes++]=p[i++];
    }
    if(i+1>=n||!pic_lzw(bytes,depth,sw*sh,colors))return 0;
    /* Nothing before this point writes to a live RGB image. */
    if(!movie.frames)hd_new(pic.ow,pic.oh,0);
    PaintRGB *out=hd_pixels(),*previous=hd.frame[1];
    if(clear){
        PaintRGB bg=trans==256?movie.background:hd_rgb(inks[0]);
        for(unsigned a=0;a<hd_area();a++)out[a]=bg;
    }else if(movie.dispose==3)hd_copy(out,previous,hd_area());
    if(!clear&&movie.dispose==2){
        for(unsigned y=0;y<hd.height;y++)for(unsigned x=0;x<hd.width;x++){
            unsigned u=(2*x+1)*movie.w/(2*hd.width),v=(2*y+1)*movie.h/(2*hd.height);
            if(u-movie.left<movie.width&&v-movie.top<movie.height)out[y*hd.width+x]=movie.background;
        }
    }
    if(dispose==3)hd_copy(previous,out,hd_area());
    for(unsigned y=0;y<hd.height;y++)for(unsigned x=0;x<hd.width;x++){
        unsigned u=(2*x+1)*movie.w/(2*hd.width)-l,v=(2*y+1)*movie.h/(2*hd.height)-t;
        if(u>=sw||v>=sh)continue;
        if(flag&64){
            unsigned a=(sh+7)/8,b=(sh+3)/8,c=(sh+1)/4;
            v=(v&1)?a+b+c+v/2:(v&2)?a+b+v/4:(v&4)?a+v/8:v/8;
        }
        unsigned idx=pic.pixels[v*sw+u];
        if(idx!=trans)out[y*hd.width+x]=gif_rgb(p+offset+3*idx);
    }
    movie.at=i+1;movie.frames++;movie.left=l;movie.top=t;movie.width=sw;movie.height=sh;
    movie.dispose=dispose;movie.delay=delay>=2?delay:10;
    return 1;
}
static int gif_open(const char *name){
    int n=picture_source(name);
    if(n<14||pic_be(pic.file)!=0x47494638||(pic.file[4]!='7'&&pic.file[4]!='9')||pic.file[5]!='a')return 0;
    unsigned w=pic_le(pic.file+6),h=pic_le(pic.file+8),colors=pic.file[10]&128?2u<<(pic.file[10]&7):0;
    if(!w||!h||13+3*colors>=(unsigned)n)return 0;
    movie.playing=movie.deadline=0;movie.frames=movie.loops=movie.repeat=0;
    movie.w=w;movie.h=h;movie.colors=colors;movie.size=n;
    movie.at=movie.start=13+3*colors;
    movie.background=pic.file[11]<colors?gif_rgb(pic.file+13+3*pic.file[11]):hd_rgb(inks[0]);
    for(int j=0;j<n;j++)movie.data[j]=pic.file[j];
    pic.full=1;pic_size(w,h);
    if(!gif_next()){movie.size=0;return 0;}
    movie.playing=1;return 1;
}
static int gif_tick(uint64_t now){
    if(!movie.playing||hd.mode!=PHOTO_VIEW)return 0;
    if(!movie.deadline)movie.deadline=now+movie.delay;
    if(now<movie.deadline)return 0;
    if(!gif_next()){movie.playing=0;return 0;}
    movie.deadline=now+movie.delay;return 1;
}
static int gif_command(const char *s){
    const char *name=take(s,"animate"),*arg=take(s,"animation");
    if(name){
        if(!gif_open(name)){print("Could not open animated GIF\n");return 1;}
        panel=PAINT;print("GIF playing. Use animation pause, next or play.\n");return 1;
    }
    if(!arg)return 0;
    if(!movie.size||hd.mode!=PHOTO_VIEW){print("Use animate FILE.gif first\n");return 1;}
    if(str_eq(arg,"pause"))movie.playing=0;
    else if(str_eq(arg,"play")){movie.playing=1;movie.deadline=0;}
    else if(str_eq(arg,"next")){movie.playing=0;if(!gif_next())print("End of GIF or unreadable frame\n");}
    else if(str_eq(arg,"rewind")){movie.frames=movie.loops=movie.playing=0;movie.at=movie.start;pic.full=1;pic_size(movie.w,movie.h);gif_next();}
    print(movie.playing?"Playing frame ":"Still frame ");print_num(movie.frames);
    print("   Delay ms ");print_num(10*movie.delay);print("\n");return 1;
}
