/* MC-8 Paint. One mouse gesture is one undo unit. The indexed clipboard
   before each gesture also serves as the live shape-preview background. */
#include "omni_png.inc"
enum { PENCIL,P_LINE,P_RECT,P_CIRCLE,P_FILL,P_PICK,P_HISTORY=24 };
static struct {
    uint8_t states[P_HISTORY][2048],read[MC_DATA],encoded[MC_DATA],temp[2048];
    uint16_t queue[2048];
    unsigned head,undo,redo,tool;
    int size,held,x0,y0,x,y;
} art;
#include "omni_image.inc"
static const char *const paint_tools[]={"pencil","line","rect","circle","fill","pick"};
#include "paint_photo.inc"
static void art_begin(void){
    copy_art(*back,*canvas);
    copy_art(art.states[art.head],*canvas);
    art.head=(art.head+1)%P_HISTORY;
    if(art.undo<P_HISTORY)art.undo++;
    art.redo=0;
}
static void art_history(int redo){
    if(redo?!art.redo:!art.undo){print(redo?"No redo available\n":"No undo available\n");return;}
    if(!redo){art.head=(art.head+P_HISTORY-1)%P_HISTORY;art.undo--;art.redo++;}
    copy_art(*back,*canvas);
    copy_art(*canvas,art.states[art.head]);
    copy_art(art.states[art.head],*back);
    if(redo){art.head=(art.head+1)%P_HISTORY;art.redo--;art.undo++;}
}
static void art_stamp(int x,int y){
    if(!art.size)art.size=1;
    for(int i=0;i<art.size;i++)for(int j=0;j<art.size;j++){
        int dx=2*i-art.size+1,dy=2*j-art.size+1;
        int px=x+i-(art.size-1)/2,py=y+j-(art.size-1)/2;
        if((unsigned)px<64&&(unsigned)py<32&&dx*dx+dy*dy<=art.size*art.size)canvas[py][px]=pen;
    }
}
static void art_line(int x,int y,int a,int b){
    int dx=a>x?a-x:x-a,dy=b>y?y-b:b-y,signx=a>x?1:-1,signy=b>y?1:-1,e=dx+dy;
    for(;;){
        art_stamp(x,y);if(x==a&&y==b)return;
        int twice=2*e;if(twice>=dy){e+=dy;x+=signx;}if(twice<=dx){e+=dx;y+=signy;}
    }
}
static void art_circle(int a,int b,int radius){
    for(int i=radius,j=0,e=1-radius;j<=i;j++){
        for(int sx=-1;sx<=1;sx+=2)for(int sy=-1;sy<=1;sy+=2){
            art_stamp(a+sx*i,b+sy*j);art_stamp(a+sx*j,b+sy*i);
        }
        if(e<0)e+=2*j+3;else{e+=2*(j-i)+5;i--;}
    }
}
static void art_flood(int x,int y){
    uint8_t src=canvas[y][x];
    if(src==pen)return;
    unsigned first=0,count=1;art.queue[0]=x+y*64;canvas[y][x]=pen;
    while(first<count){
        int q=art.queue[first++];
        for(int k=0;k<4;k++){
            int a=(q%64)+(k==0)-(k==1),b=(q/64)+(k==2)-(k==3);
            if((unsigned)a<64&&(unsigned)b<32&&canvas[b][a]==src){
                canvas[b][a]=pen;art.queue[count++]=a+b*64;
            }
        }
    }
}
static void art_shape(unsigned tool,int x,int y,int a,int b){
    if(tool==P_FILL){art_flood(x,y);return;}
    if(tool==P_CIRCLE){
        int d=(a-x)*(a-x)+(b-y)*(b-y),r=0;
        while((r+1)*(r+1)<=d)r++;
        art_circle(x,y,r);return;
    }
    if(tool==P_RECT){
        art_line(x,y,a,y);art_line(a,y,a,b);art_line(a,b,x,b);art_line(x,b,x,y);return;
    }
    art_line(x,y,a,b);
}
void paint_end(void){APP11_VOID(A_LITE) art.held=0;}
void paint_start(int x,int y,int width,int height){APP11_VOID(A_LITE) 
    paint_end();
    if(hd.mode){hd_pointer(x,y,width,height,1);return;}
    if(panel!=PAINT||width<1||height<=23||x<0||x>=width||y<0||y>=height)return;
    if(y>=height-23){pen=((x+1)*10-1)/width;dashboard();return;}
    art.x=art.x0=((x+1)*64-1)/width;art.y=art.y0=((y+1)*32-1)/(height-23);
    if(art.tool==P_PICK)pen=canvas[art.y][art.x];
    else {
        art_begin();art.held=art.tool!=P_FILL;
        art_shape(art.tool,art.x,art.y,art.x,art.y);
    }
    dashboard();
}
void paint_move(int x,int y,int width,int height){APP11_VOID(A_LITE) 
    if(hd.mode){hd_pointer(x,y,width,height,0);return;}
    if(!art.held||panel!=PAINT||x<0||x>=width||y<0||y>=height-23)return;
    int a=((x+1)*64-1)/width,b=((y+1)*32-1)/(height-23);
    if(a==art.x&&b==art.y)return;
    if(art.tool==PENCIL)art_line(art.x,art.y,a,b);
    else {copy_art(*canvas,*back);art_shape(art.tool,art.x0,art.y0,a,b);}
    art.x=a;art.y=b;dashboard();
}
static int art_save(const char *name,int png){
    const uint8_t *bytes=(const uint8_t *)canvas;unsigned n=sizeof canvas;
    if(png){n=png==2?pic_encode_gif(art.encoded):px_encode(art.encoded,bytes,64,32,inks,10);bytes=art.encoded;}
    return n&&ram_binary(name,bytes,n);
}
static int art_decode(const char *name,unsigned full){
    pic.full=full;
    int n=picture_source(name);
    if(n>=12&&pic_be(pic.file)==0x52494646){if(!pic_webp(n))return 0;}
    else if(n>=4&&jpg16(pic.file)==0xffd8){if(!pic_jpeg(n))return 0;}
    else if(n>=8&&pic_be(pic.file)==0x89504e47){if(!pic_png(n))return 0;}
    else if(n>=6&&pic_be(pic.file)==0x47494638){if(!pic_gif(n))return 0;}
    else{
        if(n!=2048)return 0;
        pic_size(64,32);
        for(int i=0;i<n;i++){
            unsigned idx=pic.file[i];if(idx>=10)return 0;
            if(!full)art.temp[i]=idx;
            else pic_emit(i,inks[idx]>>16,(inks[idx]>>8)&255,inks[idx]&255,255);
        }
    }
    return 1;
}
static int art_load(const char *name){
    if(!art_decode(name,0))return 0;
    hd.mode=0;art_begin();copy_art(*canvas,art.temp);return 1;
}
static int pic_color(const char *arg){
    if(*arg=='#')arg++;
    unsigned rgb=0;
    for(unsigned i=0;i<6;i++){
        char c=*arg++;
        if(c>='A'&&c<='F')c+=32;
        if(c>='0'&&c<='9')rgb=rgb*16+c-'0';
        else if(c>='a'&&c<='f')rgb=rgb*16+c-'a'+10;
        else return 0;
    }
    if(*arg)return 0;
    inks[pen]=rgb;return 1;
}
int paint_extra(const char *s){APP11_SCOPE(A_LITE,0) 
    if(hd_command(s))return 1;
    const char *arg;int kind=-1;
    if(str_eq(s,"paint")||str_eq(s,"paint help")){
        print("Paint   64 x 32    brush 1..9    pen 0..9\n"
              "tool pencil / line / rect / circle / fill / pick\n"
              "undo  redo  blank  png/gif NAME  viewpic NAME\n"
              "animate FILE.gif   animation pause / next / rewind / play\n"
              "paint hd   preview FILE   editphoto FILE   wallphoto FILE\n"
              "paint indexed   ellipse X Y A B (HD)\n"
              "color #RRGGBB   flip x   flip y   eraser\n");
    }else if((arg=take(s,"color"))){if(!pic_color(arg))print("Use color #RRGGBB\n");}
    else if(str_eq(s,"eraser")){pen=0;art.tool=PENCIL;}
    else if(str_eq(s,"flip x")||str_eq(s,"flip y")){
        art_begin();for(int y=0;y<32;y++)for(int x=0;x<64;x++)canvas[y][x]=s[5]=='x'?back[y][63-x]:back[31-y][x];
    }else if((arg=take(s,"tool"))){
        unsigned i=0;for(;i<6;i++)if(str_eq(arg,paint_tools[i]))break;
        if(i==6)return 0;
        art.tool=i;print("Tool  ");print(paint_tools[i]);putc('\n');
    }else if((arg=take(s,"brush"))||(arg=take(s,"pen"))){
        int width=*s=='b',v=readval(&arg,9);
        if(v<width||*arg)print(width?"Use brush 1..9\n":"Use pen 0..9\n");
        else if(width)art.size=v;else pen=v;
    }else if(str_eq(s,"blank")){art_begin();for(int y=0;y<32;y++)for(int x=0;x<64;x++)canvas[y][x]=0;}
    else if(str_eq(s,"undo")||str_eq(s,"redo"))art_history(*s=='r');
    else if((arg=take(s,"picture"))||(arg=take(s,"png"))||(arg=take(s,"savepng"))||(arg=take(s,"gif"))){
        int png=*s=='g'?2:s[0]=='s'||s[1]=='n';
        for(int i=0;arg[i];i++)if(str_eq(arg+i,".png"))png=1;else if(str_eq(arg+i,".gif"))png=2;
        if(art_save(arg,png))print(png==2?"Picture saved in RAM (GIF)\n":png?"Picture saved in RAM (PNG)\n":"Picture saved in RAM\n");
    }else if((arg=take(s,"loadpng"))||(arg=take(s,"viewpic"))||(arg=take(s,"loadgif"))||(arg=take(s,"loadjpg"))){
        print(art_load(arg)?"Picture loaded\n":"Use PNG, GIF, JPEG, lossless WebP or raw Paint.\n");
    }else{
        if((arg=take(s,"dot")))kind=PENCIL;
        else for(int i=1;i<6;i++)if((arg=take(s,paint_tools[i]))){kind=i;break;}
        if(kind==-1)return 0;
        int x=readval(&arg,63),y=readval(&arg,31),a=x,b=y;
        if(kind==P_CIRCLE)a=readval(&arg,70);
        if(kind==P_LINE||kind==P_RECT){a=readval(&arg,63);b=readval(&arg,31);}
        if(x<0||y<0||a<0||b<0||*arg)print("Use X Y, line/rect X Y A B, circle X Y R.\n");
        else if(kind==P_PICK)pen=canvas[y][x];
        else {art_begin();if(kind==P_CIRCLE)art_circle(x,y,a);else art_shape(kind,x,y,a,b);}
    }
    paint_end();panel=PAINT;return 1;
}
