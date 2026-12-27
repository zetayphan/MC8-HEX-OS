/* Paint imports complete frames into art.temp. Commit to the canvas only on success.
   Keep a single copy of compressed IDAT/sub-block streams at the front of file. */
#include "blob.h"
#include "codec.h"
enum { HD_W=960,HD_H=540,HD_PIXELS=HD_W*HD_H,HD_SLOTS=9 };
typedef struct {uint8_t r,g,b;} PaintRGB;
static struct {
    PaintRGB frame[HD_SLOTS][HD_PIXELS],stage[HD_PIXELS],wall[HD_PIXELS];
    unsigned width,height,wall_w,wall_h,mode,slot,undo,redo,brush,erasing,ellipse;
} hd;
static struct {
    unsigned full,ow,oh;
    uint8_t file[5<<20],stack[4097],suffix[4096];
    union { uint8_t pixels[12<<20]; int16_t coefficients[6<<20]; unsigned queue[HD_PIXELS],argb[3<<20]; };
    uint16_t prefix[4096];
} pic;
static unsigned pic_be(const uint8_t *p){return ((unsigned)p[0]<<24)|(p[1]<<16)|(p[2]<<8)|p[3];}
static unsigned pic_le(const uint8_t *p){return p[0]+256*p[1];}
static unsigned pic_match(int r,int g,int b,int a){
    int best=10000000;unsigned ix=0;
    r=(r*a+(255-a)*(inks[0]>>16))/255;
    g=(g*a+(255-a)*((inks[0]>>8)&255))/255;
    b=(b*a+(255-a)*(inks[0]&255))/255;
    for(unsigned i=0;i<10;i++){
        int x=r-(int)(inks[i]>>16),y=g-(int)((inks[i]>>8)&255),z=b-(int)(inks[i]&255);
        int d=3*x*x+5*y*y+2*z*z;
        if(d<best){best=d;ix=i;}
    }
    return ix;
}
static void pic_size(unsigned w,unsigned h){
    pic.ow=64;pic.oh=32;
    if(!pic.full)return;
    if(w<=HD_W&&h<=HD_H){pic.ow=w;pic.oh=h;}
    else if(w*HD_H>=h*HD_W){
        pic.ow=HD_W;pic.oh=(h*HD_W+w/2)/w;if(!pic.oh)pic.oh=1;
    }else{
        pic.oh=HD_H;pic.ow=(w*HD_H+h/2)/h;if(!pic.ow)pic.ow=1;
    }
}
static void pic_emit(unsigned at,unsigned r,unsigned g,unsigned b,unsigned a){
    if(pic.full){
        hd.stage[at]=(PaintRGB){(r*a+(255-a)*(inks[0]>>16))/255,
                                (g*a+(255-a)*((inks[0]>>8)&255))/255,
                                (b*a+(255-a)*(inks[0]&255))/255};
    }else art.temp[at]=pic_match(r,g,b,a);
}
#include "paint_sources.inc"
#include "paint_jpeg.inc"
static int pic_abs(int x){return x<0?-x:x;}
#include "paint_webp.inc"
static int pic_paeth(int a,int b,int c){
    int x=pic_abs(b-c),y=pic_abs(a-c),z=pic_abs(a+b-2*c);
    return x<=y&&x<=z?a:y<=z?b:c;
}
static int pic_png(unsigned len){
    uint8_t *p=pic.file,pal[768],alpha[256];unsigned width,height,depth,type,adam,channels;
    unsigned ncol=0,trns=0,compressed=0,end=0;
    if(len<45||pic_be(p+4)!=0x0d0a1a0a||pic_be(p+8)!=13||pic_be(p+12)!=0x49484452)return 0;
    width=pic_be(p+16);height=pic_be(p+20);depth=p[24];type=p[25];adam=p[28];
    if(!width||!height||width>8192||height>8192||p[26]||p[27]||adam>1)return 0;
    if(type>6||type==1||type==5||(depth!=1&&depth!=2&&depth!=4&&depth!=8&&depth!=16))return 0;
    if((type==3&&depth==16)||(type!=0&&type!=3&&depth<8))return 0;
    channels=type==6?4:type==4?2:type==2?3:1;
    for(unsigned i=8;i+12<=len;){
        unsigned n=pic_be(p+i),tag=pic_be(p+i+4);
        if(n>len-i-12||px_crc(p+i+4,n+4)!=pic_be(p+i+n+8))return 0;
        uint8_t *data=p+i+8;
        if(tag==0x504c5445){
            if(!n||n>768||n%3||ncol||compressed)return 0;
            for(unsigned j=0;j<n;j++)pal[j]=data[j];
            ncol=n/3;
        }else if(tag==0x74524e53){
            if(!n||trns||compressed||!(type==0?n==2:type==2?n==6:type==3&&n<=ncol))return 0;
            for(unsigned j=0;j<n;j++)alpha[j]=data[j];
            trns=n;
        }else if(tag==0x49444154){
            for(unsigned j=0;j<n;j++)p[compressed++]=data[j];
        }else if(tag==0x49454e44){end=!n&&i+12==len;break;}
        else if(i!=8&&!(tag&0x20000000))return 0;
        i+=12+n;
    }
    if(!end||!compressed||(type==3&&(!ncol||ncol>(1u<<depth))))return 0;
    pic_size(width,height);
    int got=mc_inflate(p,compressed,pic.pixels,sizeof pic.pixels,MC_ZLIB);
    if(got<=0)return 0;
    static const uint8_t pass[][4]={{0,0,8,8},{4,0,8,8},{0,4,4,8},{2,0,4,4},
                                      {0,2,2,4},{1,0,2,2},{0,1,1,2},{0,0,1,1}};
    unsigned off=0,bytes=(depth*channels+7)/8;
    for(int k=adam?0:7;k<(adam?7:8);k++){
        unsigned x0=pass[k][0],y0=pass[k][1],dx=pass[k][2],dy=pass[k][3];
        if(x0>=width||y0>=height)continue;
        unsigned cols=(width-x0+dx-1)/dx,rows=(height-y0+dy-1)/dy;
        unsigned pitch=(cols*channels*depth+7)/8;
        if(off+rows*(pitch+1)>(unsigned)got)return 0;
        for(unsigned j=0;j<rows;j++){
            uint8_t *line=pic.pixels+off+1+j*(pitch+1);
            int filter=line[-1];if(filter>4)return 0;
            for(unsigned i=0;i<pitch;i++){
                int a=i>=bytes?line[i-bytes]:0,b=j?line[(int)i-(int)pitch-1]:0;
                int c=j&&i>=bytes?line[(int)i-(int)pitch-1-(int)bytes]:0;
                line[i]+=filter==0?0:filter==1?a:filter==2?b:filter==3?(a+b)/2:pic_paeth(a,b,c);
            }
            if(type==3)for(unsigned i=0;i<cols;i++)
                if(((line[i*depth/8]>>(8-depth-i*depth%8))&((1u<<depth)-1))>=ncol)return 0;
        }
        for(unsigned y=0;y<pic.oh;y++)for(unsigned x=0;x<pic.ow;x++){
            unsigned sx=(2*x+1)*width/(2*pic.ow),sy=(2*y+1)*height/(2*pic.oh);
            if(sx%dx!=x0||sy%dy!=y0)continue;
            unsigned at=(sx-x0)/dx;
            const uint8_t *line=pic.pixels+off+1+(sy-y0)/dy*(pitch+1);
            unsigned v[4]={0},a=255;
            for(unsigned c=0;c<channels;c++){
                unsigned z=(at*channels+c)*depth;
                v[c]=depth==16?line[z/8]*256+line[z/8+1]:
                    (line[z/8]>>(8-depth-z%8))&((1u<<depth)-1);
            }
            if(type==3){
                unsigned idx=v[0];
                pic_emit(y*pic.ow+x,pal[3*idx],pal[3*idx+1],pal[3*idx+2],idx<trns?alpha[idx]:255);
                continue;
            }
            if(trns){
                a=0;for(unsigned c=0;c<channels;c++)if(v[c]!=alpha[2*c]*256u+alpha[2*c+1])a=255;
            }
            for(unsigned c=0;c<channels;c++)v[c]=v[c]*255/((1u<<depth)-1);
            if(type==4||type==6)a=v[channels-1];
            if(type==0||type==4)v[1]=v[2]=v[0];
            pic_emit(y*pic.ow+x,v[0],v[1],v[2],a);
        }
        off+=rows*(pitch+1);
    }
    return off==(unsigned)got;
}
static int pic_lzw(unsigned n,unsigned depth,unsigned count,unsigned colors){
    if(depth<2||depth>8||count>sizeof pic.pixels)return 0;
    unsigned clear=1u<<depth,next=clear+2,width=depth+1,prev=4096,first=0,out=0;
    for(unsigned pos=0;pos+width<=n*8;){
        unsigned code=0;
        for(unsigned k=0;k<width;k++,pos++)code|=((pic.file[pos/8]>>(pos%8))&1)<<k;
        if(code==clear){width=depth+1;next=clear+2;prev=4096;continue;}
        if(code==clear+1)return out==count;
        if(code>next||(code==next&&prev==4096))return 0;
        unsigned j=code,top=0;
        if(j==next){pic.stack[top++]=first;j=prev;}
        while(j>=clear){
            if(j<clear+2||j>=next||top>=4096)return 0;
            pic.stack[top++]=pic.suffix[j];j=pic.prefix[j];
        }
        if(j>=colors)return 0;
        first=j;pic.stack[top++]=j;
        if(out+top>count)return 0;
        while(top)pic.pixels[out++]=pic.stack[--top];
        if(prev!=4096&&next<4096){
            pic.prefix[next]=prev;pic.suffix[next++]=first;
            if(next==(1u<<width)&&width<12)width++;
        }
        prev=code;
    }
    return 0;
}
static int pic_gif(unsigned len){
    uint8_t *p=pic.file;PaintRGB table[256];
    if(len<14||p[3]!='8'||(p[4]!='7'&&p[4]!='9')||p[5]!='a')return 0;
    unsigned w=pic_le(p+6),h=pic_le(p+8),colors=0,i=13,trans=256;
    if(!w||!h)return 0;
    pic_size(w,h);
    if(p[10]&128){
        colors=2u<<(p[10]&7);if(i+3*colors>len)return 0;
        for(unsigned j=0;j<colors;j++,i+=3)table[j]=(PaintRGB){p[i],p[i+1],p[i+2]};
    }
    while(i<len&&p[i]==0x21){
        if(i+2>=len)return 0;
        if(p[i+1]==249&&i+7<len&&p[i+2]==4&&(p[i+3]&1))trans=p[i+6];
        i+=2;
        while(i<len&&p[i])i+=1+p[i];
        i++;
    }
    if(i+11>len||p[i++]!=44)return 0;
    unsigned left=pic_le(p+i),top=pic_le(p+i+2),sw=pic_le(p+i+4),sh=pic_le(p+i+6),flag=p[i+8];i+=9;
    if(!sw||!sh||sw+left>w||sh+top>h)return 0;
    if(flag&128){
        colors=2u<<(flag&7);if(i+3*colors>=len)return 0;
        for(unsigned j=0;j<colors;j++,i+=3)table[j]=(PaintRGB){p[i],p[i+1],p[i+2]};
    }
    unsigned depth=p[i++],n=0;
    while(i<len&&p[i]){
        unsigned m=p[i++];if(m>len-i)return 0;
        while(m--)p[n++]=p[i++];
    }
    if(i+1>=len||!colors||!pic_lzw(n,depth,sw*sh,colors))return 0;
    for(unsigned y=0;y<pic.oh;y++)for(unsigned x=0;x<pic.ow;x++){
        unsigned u=(2*x+1)*w/(2*pic.ow)-left,v=(2*y+1)*h/(2*pic.oh)-top;
        unsigned idx=256;
        if(u<sw&&v<sh){
            if(flag&64){
                unsigned a=(sh+7)/8,b=(sh+3)/8,c=(sh+1)/4;
                v=(v&1)?a+b+c+v/2:(v&2)?a+b+v/4:(v&4)?a+v/8:v/8;
            }
            idx=pic.pixels[v*sw+u];
        }
        if(idx>=colors||idx==trans)pic_emit(y*pic.ow+x,0,0,0,0);
        else pic_emit(y*pic.ow+x,table[idx].r,table[idx].g,table[idx].b,255);
    }
    return 1;
}
static unsigned pic_encode_gif(uint8_t *p){
    static const uint8_t head[]={'G','I','F','8','9','a',64,0,32,0,0xf3,0,0};
    static const uint8_t image[]={44,0,0,0,0,64,0,32,0,0,4};
    unsigned i=0;for(unsigned j=0;j<sizeof head;j++)p[i++]=head[j];
    for(int j=0;j<16;j++){
        unsigned c=j<10?inks[j]:0;p[i++]=c>>16;p[i++]=c>>8;p[i++]=c;
    }
    for(unsigned j=0;j<sizeof image;j++)p[i++]=image[j];
    /* Twelve literals per reset keep the LZW width fixed at five bits. */
    unsigned acc=0,bits=0,start=i++;p[start]=0;
    for(unsigned j=0;j<=2048;j++){
        for(int k=!(j%12)?0:1;k<2;k++){
            unsigned code=!k?16:j==2048?17:canvas[j/64][j%64];
            acc|=code<<bits;bits+=5;
            if(bits>=8){
                if(p[start]==255){start=i++;p[start]=0;}
                p[i++]=acc;p[start]++;bits-=8;acc>>=8;
            }
        }
    }
    if(bits){if(p[start]==255){start=i++;p[start]=0;}p[i++]=acc;p[start]++;}
    p[i++]=0;p[i++]=59;return i;
}
