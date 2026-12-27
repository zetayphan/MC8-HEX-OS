/* Lite 10's 960x540 drawing surface. Independent from the small indexed
   scratchpad. One complete pointer gesture advances the RGB undo ring. */
#define HAVE_PAINT_PREVIEW 1
enum { PHOTO_VIEW=1, PHOTO_EDIT=2 };
static PaintRGB hd_rgb(unsigned color){return (PaintRGB){color>>16,color>>8,color};}
static unsigned hd_value(PaintRGB c){return ((unsigned)c.r<<16)|(c.g<<8)|c.b;}
static PaintRGB *hd_pixels(void){return hd.frame[hd.slot];}
static unsigned hd_area(void){return hd.width*hd.height;}
static void hd_copy(PaintRGB *out,const PaintRGB *src,unsigned count){
    for(unsigned i=0;i<count;i++)out[i]=src[i];
}
static void paint_wall_clear(void){hd.wall_w=hd.wall_h=0;}
static void movie_clear(void);
static void paint_preview_clear(void){
    movie_clear();
    paint_wall_clear();hd.mode=hd.width=hd.height=hd.undo=hd.redo=hd.slot=0;
    art.held=art.head=art.undo=art.redo=0;
}
static void hd_new(unsigned width,unsigned height,int edit){
    hd.mode=edit?PHOTO_EDIT:PHOTO_VIEW;
    hd.width=width;hd.height=height;hd.slot=hd.undo=hd.redo=hd.erasing=hd.ellipse=0;
    hd.brush=4;art.held=0;art.tool=PENCIL;
}
#include "paint_motion.inc"
static void movie_clear(void){movie.playing=movie.size=0;}
static void hd_begin(void){
    unsigned old=hd.slot;
    hd.slot=(hd.slot+1)%HD_SLOTS;hd_copy(hd_pixels(),hd.frame[old],hd_area());
    if(hd.undo<HD_SLOTS-1)hd.undo++;
    hd.redo=0;
}
static void hd_history(unsigned redo){
    if(redo?hd.redo:hd.undo){
        hd.slot=(hd.slot+(redo?1:HD_SLOTS-1))%HD_SLOTS;
        if(redo){hd.undo++;hd.redo--;}else{hd.redo++;hd.undo--;}
    }else print(redo?"No redo available\n":"No undo available\n");
}
typedef struct {int x,y,w,h;} PhotoBox;
static PhotoBox hd_box(int w,int h){
    int space=h-(hd.mode==PHOTO_EDIT?23:0);
    PhotoBox fit={0,0,w,space};
    if(!hd.width||!hd.height||w<=0||space<=0)return (PhotoBox){0};
    if((unsigned)w*hd.height>(unsigned)space*hd.width)fit.w=space*hd.width/hd.height;
    else fit.h=w*hd.height/hd.width;
    if(!fit.w)fit.w=1;
    if(!fit.h)fit.h=1;
    fit.x=(w-fit.w)/2;fit.y=(space-fit.h)/2;return fit;
}
static int paint_preview(int x,int y,int w,int h,int wallpaper){
    if(w<=0||h<=0||x<0||y<0)return 0;
    if(wallpaper?!hd.wall_w:!hd.mode)return 0;
    unsigned sw=wallpaper?hd.wall_w:hd.width,sh=wallpaper?hd.wall_h:hd.height;
    const PaintRGB *src=wallpaper?hd.wall:hd_pixels();
    PhotoBox box=wallpaper?(PhotoBox){0,0,w,h}:hd_box(w,h);
    if(!wallpaper)rect(x,y,w,h,0x101628);
    if(box.w<1||box.h<1||!sw||!sh)return 1;
    for(int j=0;j<box.h;j++){
        unsigned sy=(2*j+1)*sh/(2*box.h),color=0;
        int left=0;
        for(int i=0;i<box.w;i++){
            unsigned sx=(2*i+1)*sw/(2*box.w);
            unsigned raw=hd_value(src[sy*sw+sx]);
            unsigned c=wallpaper?(raw&0xfefefe)>>1:raw;
            if(i&&c!=color){
                rect(x+box.x+left,y+box.y+j,i-left,1,color);left=i;
            }
            color=c;
        }
        rect(x+box.x+left,y+box.y+j,box.w-left,1,color);
    }
    if(!wallpaper&&hd.mode==PHOTO_EDIT&&w>=40&&h>=24){
        for(unsigned i=0;i<10;i++){
            int left=i*w/10,b=(i+1)*w/10-left;
            rect(x+left,y+h-19,b-2,17,inks[i]);
            if(i==pen)rect(x+left,y+h-23,b-2,2,0xe8f4ff);
        }
    }
    return 1;
}
static int hd_map(int x,int y,int w,int h,int *u,int *v){
    PhotoBox b=hd_box(w,h);
    x-=b.x;y-=b.y;
    if(x<0||y<0||x>=b.w||y>=b.h)return 0;
    *u=(2*x+1)*hd.width/(2*b.w);*v=(2*y+1)*hd.height/(2*b.h);return 1;
}
static PaintRGB hd_ink(void){return hd_rgb(hd.erasing?0xffffff:inks[pen]);}
static void hd_stamp(int x,int y){
    int diameter=hd.brush?hd.brush:1;
    PaintRGB color=hd_ink();
    for(int i=0;i<diameter;i++)for(int j=0;j<diameter;j++){
        int dx=i*2+1-diameter,dy=j*2+1-diameter;
        int a=x+i-(diameter-1)/2,b=y+j-(diameter-1)/2;
        if((unsigned)a<hd.width&&(unsigned)b<hd.height&&dx*dx+dy*dy<=diameter*diameter)
            hd_pixels()[b*hd.width+a]=color;
    }
}
static void hd_line(int x,int y,int a,int b){
    int dx=pic_abs(a-x),dy=-pic_abs(b-y),sx=a>x?1:-1,sy=b>y?1:-1,e=dx+dy;
    for(;;){
        hd_stamp(x,y);if(x==a&&y==b)return;
        int t=2*e;if(t>=dy){x+=sx;e+=dy;}if(t<=dx){y+=sy;e+=dx;}
    }
}
static int hd_sqrt(double v){
    if(!(v>0))return 0;
    double value;__asm__("sqrtsd %1,%0":"=x"(value):"x"(v));return (int)(value+.5);
}
static void hd_ellipse(int x,int y,int rx,int ry){
    if(!rx||!ry){hd_line(x-rx,y-ry,x+rx,y+ry);return;}
    for(int k=-rx;k<=rx;k++){
        int dy=hd_sqrt((double)ry*ry*(rx*rx-k*k)/(rx*rx));
        hd_stamp(x+k,y+dy);hd_stamp(x+k,y-dy);
    }
    for(int k=-ry;k<=ry;k++){
        int dx=hd_sqrt((double)rx*rx*(ry*ry-k*k)/(ry*ry));
        hd_stamp(x+dx,y+k);hd_stamp(x-dx,y+k);
    }
}
static void hd_fill(int x,int y){
    PaintRGB *pixels=hd_pixels(),dest=hd_ink();
    unsigned origin=y*hd.width+x,source=hd_value(pixels[origin]);
    if(source==hd_value(dest))return;
    /* Reuse the decoder workspace. Each pixel is recolored on enqueue. */
    unsigned *queue=pic.queue,first=0,count=1;
    queue[0]=origin;pixels[origin]=dest;
    while(first<count){
        unsigned at=queue[first++];
        for(int k=0;k<4;k++){
            int a=(int)(at%hd.width)+(k==0)-(k==1),b=(int)(at/hd.width)+(k==2)-(k==3);
            if((unsigned)a>=hd.width||(unsigned)b>=hd.height)continue;
            unsigned j=b*hd.width+a;
            if(hd_value(pixels[j])==source){pixels[j]=dest;queue[count++]=j;}
        }
    }
}
static void hd_shape(unsigned tool,int x,int y,int a,int b){
    if(tool==P_FILL)hd_fill(x,y);
    else if(tool==P_RECT){
        hd_line(x,y,a,y);hd_line(a,y,a,b);hd_line(a,b,x,b);hd_line(x,b,x,y);
    }else if(tool==P_CIRCLE){
        if(hd.ellipse)hd_ellipse((x+a)/2,(y+b)/2,pic_abs(x-a)/2,pic_abs(y-b)/2);
        else{int r=hd_sqrt((a-x)*(a-x)+(b-y)*(b-y));hd_ellipse(x,y,r,r);}
    }else hd_line(x,y,a,b);
}
static void hd_pointer(int x,int y,int w,int h,int start){
    if(hd.mode!=PHOTO_EDIT||panel!=PAINT||x<0||y<0||x>=w||y>=h)return;
    if(start&&y>=h-23){
        pen=((x+1)*10-1)/w;hd.erasing=0;dashboard();return;
    }
    int a,b;if(!hd_map(x,y,w,h,&a,&b))return;
    if(start){
        art.x0=art.x=a;art.y0=art.y=b;
        if(art.tool==P_PICK){inks[pen]=hd_value(hd_pixels()[b*hd.width+a]);dashboard();return;}
        hd_begin();art.held=art.tool!=P_FILL;
    }else if(!art.held||(a==art.x&&b==art.y))return;
    if(art.tool==PENCIL)hd_line(art.x,art.y,a,b);
    else{
        hd_copy(hd_pixels(),hd.frame[(hd.slot+HD_SLOTS-1)%HD_SLOTS],hd_area());
        hd_shape(art.tool,art.x0,art.y0,a,b);
    }
    art.x=a;art.y=b;dashboard();
}
static int hd_save(const char *name){
    if(!hd.width||!hd.height||!ram_path(name)||ram_index(name)>=0)return 0;
    unsigned pitch=hd.width*3+1;
    const uint8_t *src=(const uint8_t *)hd_pixels();
    for(unsigned y=0;y<hd.height;y++){
        uint8_t *row=pic.pixels+y*pitch;row[0]=0;
        for(unsigned k=1;k<pitch;k++)row[k]=*src++;
    }
    uint8_t *out=pic.file;
    int n=mc_deflate(pic.pixels,pitch*hd.height,out+41,sizeof pic.file-57,MC_ZLIB);
    if(n<=0)return 0;
    px_store(out,0x89504e47);px_store(out+4,0x0d0a1a0a);
    px_store(out+16,hd.width);px_store(out+20,hd.height);
    out[24]=8;out[25]=2;out[26]=out[27]=out[28]=0;
    px_tag(out+8,0x49484452,13);px_tag(out+33,0x49444154,n);px_tag(out+45+n,0x49454e44,0);
    return mc_blob_write(name,out,n+57)==n+57;
}
static int art_decode(const char *name,unsigned full);
static int pic_color(const char *arg);
static int hd_command(const char *s){
    const char *arg;
    if(gif_command(s))return 1;
    if(str_eq(s,"paint hd")){
        movie_clear();
        hd_new(HD_W,HD_H,1);
        for(unsigned i=0;i<hd_area();i++)hd_pixels()[i]=hd_rgb(0xffffff);
        print("960 x 540 RGB canvas. Use tool, brush, color or png NAME.\n");
    }else if(str_eq(s,"preview off")||str_eq(s,"paint indexed")){
        movie_clear();hd.mode=0;print("Indexed canvas\n");
    }else if(str_eq(s,"editphoto")&&hd.width){
        movie_clear();hd.mode=PHOTO_EDIT;print("RGB editing enabled\n");
    }else if(str_eq(s,"wallphoto off")){
        paint_wall_clear();print("Photo wallpaper removed\n");
    }else if(str_eq(s,"wallphoto")&&hd.width){
        hd_copy(hd.wall,hd_pixels(),hd_area());hd.wall_w=hd.width;hd.wall_h=hd.height;
        print("RGB wallpaper applied\n");
    }else if((arg=take(s,"preview"))||(arg=take(s,"editphoto"))||(arg=take(s,"wallphoto"))){
        if(!art_decode(arg,1))print("Unsupported, damaged or oversized image.\n");
        else if(s[0]=='w'){
            hd_copy(hd.wall,hd.stage,pic.ow*pic.oh);hd.wall_w=pic.ow;hd.wall_h=pic.oh;
            print("RGB wallpaper applied\n");
        }else{
            movie_clear();hd_new(pic.ow,pic.oh,s[0]=='e');hd_copy(hd_pixels(),hd.stage,hd_area());
            print_num(hd.width);print(" x ");print_num(hd.height);
            print(hd.mode==PHOTO_EDIT?" RGB editor\n":" RGB preview. Type editphoto to draw.\n");
        }
    }else if(!hd.mode)return 0;
    else if((arg=take(s,"png"))||(arg=take(s,"savepng"))||(arg=take(s,"picture"))){
        print(hd_save(arg)?"RGB PNG saved in RAM\n":"Choose a fresh filename and check space\n");
    }else if(take(s,"gif"))print("Use png NAME in RGB mode\n");
    else if(hd.mode!=PHOTO_EDIT)return 0;
    else if(str_eq(s,"undo")||str_eq(s,"redo"))hd_history(*s=='r');
    else if(str_eq(s,"blank")){
        hd_begin();for(unsigned i=0;i<hd_area();i++)hd_pixels()[i]=hd_rgb(0xffffff);
    }else if((arg=take(s,"brush"))||(arg=take(s,"pen"))){
        int brush=s[0]=='b',v=readval(&arg,brush?48:9);
        if(v<brush||*arg)print("Use brush 1..48 or pen 0..9\n");
        else if(brush)hd.brush=v;
        else{pen=v;hd.erasing=0;}
    }else if((arg=take(s,"color"))){
        if(!pic_color(arg))print("Use color #RRGGBB\n");else hd.erasing=0;
    }else if(str_eq(s,"eraser")||str_eq(s,"tool eraser")){
        art.tool=PENCIL;hd.erasing=1;
    }else if((arg=take(s,"tool"))){
        if(str_eq(arg,"brush"))arg="pencil";
        if(str_eq(arg,"rectangle"))arg="rect";
        int ellipse=str_eq(arg,"ellipse");
        if(ellipse)arg="circle";
        unsigned k=0;while(k<6&&!str_eq(arg,paint_tools[k]))k++;
        if(k==6)return 0;
        hd.ellipse=ellipse;art.tool=k;hd.erasing=0;
    }else if(str_eq(s,"flip x")||str_eq(s,"flip y")){
        PaintRGB *before=hd_pixels();hd_begin();
        for(unsigned y=0;y<hd.height;y++)for(unsigned x=0;x<hd.width;x++)
            hd_pixels()[y*hd.width+x]=before[s[5]=='x'?y*hd.width+hd.width-1-x:(hd.height-y-1)*hd.width+x];
    }else{
        int kind=-1;
        if((arg=take(s,"dot")))kind=PENCIL;
        else if((arg=take(s,"ellipse")))kind=6;
        else for(int i=1;i<6;i++)if((arg=take(s,paint_tools[i]))){kind=i;break;}
        if(kind<0)return 0;
        int x=readval(&arg,hd.width-1),y=readval(&arg,hd.height-1),a=x,b=y;
        if(kind==P_CIRCLE)a=readval(&arg,1102);
        else if(kind==6||kind==P_LINE||kind==P_RECT){a=readval(&arg,hd.width-1);b=readval(&arg,hd.height-1);}
        if(x<0||y<0||a<0||b<0||*arg)print("Check coordinates within this image.\n");
        else if(kind==P_PICK)inks[pen]=hd_value(hd_pixels()[y*hd.width+x]);
        else{
            hd_begin();
            if(kind==P_CIRCLE)hd_ellipse(x,y,a,a);
            else if(kind==6)hd_ellipse((x+a)/2,(y+b)/2,pic_abs(x-a)/2,pic_abs(y-b)/2);
            else hd_shape(kind,x,y,a,b);
        }
    }
    art.held=0;panel=PAINT;return 1;
}
