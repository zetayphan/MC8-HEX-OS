#include "omni_png.inc"
#include "codec.h"
static uint8_t picture[(1280*3+1)*720],photo[3*1024*1024];
static unsigned pw,ph;
static uint8_t encoded[MC_DATA],thumbnail[112*64];
static unsigned palette[256],colors;
static int capture;
static void raster(unsigned x,unsigned y,unsigned b,unsigned h,unsigned color){
    if(!capture){rect(x,y,b,h,color);return;}
    if(capture==2){
        for(unsigned r=y;r<ph&&r<y+h;r++){
            uint8_t *row=picture+(pw*3+1)*r;
            row[0]=0;
            for(unsigned i=x;i<pw&&i<x+b;i++){
                row[1+i*3]=color>>16;row[2+i*3]=color>>8;row[3+i*3]=color;
            }
        }
        return;
    }
    unsigned i=0;
    while(i<colors&&palette[i]!=color)i++;
    if(i==colors){if(i==256)i=0;else palette[colors++]=color;}
    for(unsigned r=y;r<64&&r<y+h;r++)for(unsigned c=x;c<112&&c<x+b;c++)thumbnail[112*r+c]=i;
}
static int save_png(const char *name){
    if(!ram_path(name)||ram_index(name)>=0)return 0;
    colors=0;capture=1;omni_plot(0,0,112,64);capture=0;
    unsigned n=px_encode(encoded,thumbnail,112,64,palette,colors);
    if(!n||!ram_binary(name,encoded,n))return 0;
    print("Saved PNG, 112 x 64 pixels\n");return 1;
}

static int scene_photo(const char *name,int width,int height){
    if(!ram_path(name)||ram_index(name)>=0||!RANGE(width,64,1280)||!RANGE(height,32,720))return 0;
    pw=width;ph=height;capture=2;omni_plot(0,0,width,height);capture=0;
    int n=mc_deflate(picture,(pw*3+1)*ph,photo+41,sizeof photo-57,MC_ZLIB);
    if(n<=0)return 0;
    px_store(photo,0x89504e47);px_store(photo+4,0x0d0a1a0a);
    px_store(photo+16,pw);px_store(photo+20,ph);photo[24]=8;photo[25]=2;
    photo[26]=photo[27]=photo[28]=0;
    px_tag(photo+8,0x49484452,13);px_tag(photo+33,0x49444154,n);px_tag(photo+45+n,0x49454e44,0);
    if(mc_blob_write(name,photo,n+57)<0)return 0;
    num("RGB PNG ",width);num(" x ",height);num("  Bytes ",n+57);nl();return 1;
}
