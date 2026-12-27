/* 8-bit baseline and progressive JPEG. Huffman scans with optional
   restart intervals. Fully decode into bounded planar storage before any
   conversion, so truncated or malformed streams never touch the artwork. */
typedef struct {
    unsigned used,first[17],amount[17],index[17];
    uint8_t value[256];
} JpegTree;
typedef struct {
    unsigned id,x,y,quant,dc,ac,offset,stride,rows;
    int predictor;
} JpegPlane;
static struct {
    unsigned width,height,n,mx,my,restart,qt[4][64],next,last,bits,byte;
    JpegPlane plane[3];
    JpegTree tree[2][4];
} jpg;
static const uint8_t jpg_order[]={
     0, 1, 8,16, 9, 2, 3,10,17,24,32,25,18,11, 4, 5,
    12,19,26,33,40,48,41,34,27,20,13, 6, 7,14,21,28,
    35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,
    58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63
};
static unsigned jpg16(const uint8_t *p){return p[0]*256+p[1];}
static unsigned jpg_clamp(int v){return v<0?0:v>255?255:(unsigned)v;}
static int jpg_tables(const uint8_t *p,unsigned n,int huffman){
    while(n){
        unsigned tag=*p++,id=tag&15,type=tag>>4;n--;
        if(id>3)return 0;
        if(!huffman){
            if(type||n<64)return 0;
            for(unsigned i=0;i<64;i++){
                if(!p[i])return 0;
                jpg.qt[id][jpg_order[i]]=p[i];
            }
            p+=64;n-=64;
        }else{
            if(type>1||n<16)return 0;
            JpegTree *t=&jpg.tree[type][id];
            unsigned code=0,size=0;
            for(int i=1;i<=16;i++){
                unsigned count=*p++;t->first[i]=code;t->amount[i]=count;t->index[i]=size;
                size+=count;code+=count;if(code>=(1u<<i))return 0;
                code*=2;
            }
            n-=16;
            if(!size||size>n||size>256)return 0;
            for(unsigned i=0;i<size;i++)t->value[i]=p[i];
            p+=size;n-=size;t->used=1;
        }
    }
    return 1;
}
static int jpg_bit(void){
    if(!jpg.bits){
        if(jpg.next>=jpg.last)return -1;
        jpg.byte=pic.file[jpg.next++];
        if(jpg.byte==255&&(jpg.next==jpg.last||pic.file[jpg.next++]!=0))return -1;
        jpg.bits=8;
    }
    return (jpg.byte>>--jpg.bits)&1;
}
static int jpg_symbol(const JpegTree *tree){
    unsigned code=0;
    for(int i=1;i<=16;i++){
        int bit=jpg_bit();if(bit<0)return -1;
        code=code*2+bit;
        unsigned offset=code-tree->first[i];
        if(offset<tree->amount[i])return tree->value[tree->index[i]+offset];
    }
    return -1;
}
static int jpg_receive(int n,int *out){
    if(n<0||n>11)return 0;
    int value=0;
    for(int i=0;i<n;i++){
        int bit=jpg_bit();if(bit<0)return 0;
        value=2*value+bit;
    }
    if(n&&value<(1<<(n-1)))value-=(1<<n)-1;
    *out=value;return 1;
}
static double jpg_basis[8][8];
static void jpg_transform(const int block[64],uint8_t *dest,unsigned stride,int dc){
    if(dc){
        uint8_t v=jpg_clamp((int)(128.5+block[0]*.125));
        for(unsigned y=0;y<8;y++)for(unsigned x=0;x<8;x++)dest[y*stride+x]=v;
        return;
    }
    double tmp[8][8];
    for(int y=0;y<8;y++)for(int x=0;x<8;x++){
        double s=0;
        for(int k=0;k<8;k++)s+=jpg_basis[x][k]*block[y*8+k];
        tmp[y][x]=s;
    }
    for(int y=0;y<8;y++)for(int x=0;x<8;x++){
        double s=128.5;
        for(int k=0;k<8;k++)s+=jpg_basis[y][k]*tmp[k][x];
        dest[y*stride+x]=jpg_clamp((int)s);
    }
}
static int jpg_block(JpegPlane *c,uint8_t *dest){
    int block[64]={0},value;
    int size=jpg_symbol(&jpg.tree[0][c->dc]);
    if(!jpg_receive(size,&value))return 0;
    c->predictor+=value;
    if(c->predictor< -8192||c->predictor>8192)return 0;
    block[0]=c->predictor*(int)jpg.qt[c->quant][0];
    unsigned k=1;
    while(k<64){
        int rs=jpg_symbol(&jpg.tree[1][c->ac]);
        if(rs<0)return 0;
        if(!rs)break;
        if(rs==240){k+=16;if(k>64)return 0;continue;}
        k+=rs>>4;size=rs&15;
        if(!size||size>10||k>=64||!jpg_receive(size,&value))return 0;
        unsigned index=jpg_order[k++];block[index]=value*(int)jpg.qt[c->quant][index];
    }
    jpg_transform(block,dest,c->stride,k==1);return 1;
}
static int jpg_frame(const uint8_t *p,unsigned n){
    if(n<9||p[0]!=8||jpg.n)return 0;
    jpg.height=jpg16(p+1);jpg.width=jpg16(p+3);jpg.n=p[5];
    if(!jpg.height||!jpg.width||jpg.width>8192||jpg.height>8192||
        (jpg.n!=1&&jpg.n!=3)||n!=6+3*jpg.n)return 0;
    unsigned total=0;
    for(unsigned i=0;i<jpg.n;i++){
        JpegPlane *c=&jpg.plane[i];c->id=p[6+i*3];c->x=p[7+i*3]>>4;c->y=p[7+i*3]&15;c->quant=p[8+i*3];
        if(!c->x||!c->y||c->x>4||c->y>4||c->quant>3)return 0;
        if(jpg.n==1)c->x=c->y=1;
        if(c->x>jpg.mx)jpg.mx=c->x;
        if(c->y>jpg.my)jpg.my=c->y;
        total+=c->x*c->y;
    }
    return total<=10;
}
static int jpg_marker(unsigned *at,unsigned n){
    if(*at>=n||pic.file[*at]!=255)return -1;
    while(*at<n&&pic.file[*at]==255)(*at)++;
    if(*at>=n)return -1;
    return pic.file[(*at)++];
}
static int jpg_scan(const uint8_t *p,unsigned n,unsigned at,unsigned len){
    if(!jpg.n||n!=4+2*jpg.n||p[0]!=jpg.n||p[n-1]||p[n-2]!=63||p[n-3])return 0;
    unsigned mx=(jpg.width+8*jpg.mx-1)/(8*jpg.mx),my=(jpg.height+8*jpg.my-1)/(8*jpg.my),size=0;
    for(unsigned i=0;i<jpg.n;i++){
        JpegPlane *c=&jpg.plane[i];if(c->id!=p[1+2*i])return 0;
        c->dc=p[2+2*i]>>4;c->ac=p[2+2*i]&15;
        if(c->dc>3||c->ac>3||!jpg.tree[0][c->dc].used||!jpg.tree[1][c->ac].used||!jpg.qt[c->quant][0])return 0;
        c->stride=mx*c->x*8;c->rows=my*c->y*8;c->offset=size;
        size+=c->stride*c->rows;
        if(size>sizeof pic.pixels)return 0;
    }
    jpg.next=at;jpg.last=len;unsigned marker=0;
    for(unsigned y=0;y<my;y++)for(unsigned x=0;x<mx;x++){
        unsigned m=y*mx+x;
        if(jpg.restart&&m&&m%jpg.restart==0){
            jpg.bits=0;
            if(jpg_marker(&jpg.next,len)!=208+(int)(marker++%8))return 0;
            for(unsigned i=0;i<jpg.n;i++)jpg.plane[i].predictor=0;
        }
        for(unsigned i=0;i<jpg.n;i++){
            JpegPlane *c=&jpg.plane[i];
            for(unsigned j=0;j<c->y;j++)for(unsigned k=0;k<c->x;k++){
                unsigned off=c->offset+8*((y*c->y+j)*c->stride+x*c->x+k);
                if(!jpg_block(c,pic.pixels+off))return 0;
            }
        }
    }
    return jpg_marker(&jpg.next,len)==217;
}
/* Center-aligned triangle interpolation for chroma upsampling. */
static unsigned jpg_sample(unsigned component,unsigned x,unsigned y){
    const JpegPlane *c=&jpg.plane[component];
    const uint8_t *base=pic.pixels+c->offset;
    if(c->x==jpg.mx&&c->y==jpg.my)return base[y*c->stride+x];
    int u=(int)((2*x+1)*c->x*128/jpg.mx)-128,v=(int)((2*y+1)*c->y*128/jpg.my)-128;
    unsigned mx=(jpg.width*c->x-1)/jpg.mx,my=(jpg.height*c->y-1)/jpg.my;
    unsigned ix=u>0?(unsigned)u:0,iy=v>0?(unsigned)v:0;
    unsigned ax=ix>>8,ay=iy>>8,bx=ax<mx?ax+1:ax,by=ay<my?ay+1:ay;
    unsigned fx=ix&255,fy=iy&255;
    const uint8_t *a=base+ay*c->stride,*b=base+by*c->stride;
    unsigned first=(256-fx)*a[ax]+fx*a[bx],second=(256-fx)*b[ax]+fx*b[bx];
    return ((256-fy)*first+fy*second+32768)>>16;
}
#include "paint_progressive.inc"
/* Read only the scalar orientation tag from the first TIFF directory.
   Ancillary metadata that does not fit the APP1 segment is ignored. */
static unsigned ex_word(const uint8_t *p,int le){return le?pic_le(p):jpg16(p);}
static unsigned ex_long(const uint8_t *p,int le){
    return le?pic_le(p)+((unsigned)pic_le(p+2)<<16):pic_be(p);
}
static unsigned ex_orientation(const uint8_t *p,unsigned n){
    if(n<16||pic_be(p)!=0x45786966||p[4]||p[5])return 1;
    p+=6;n-=6;
    int le=p[0]=='I';
    if((!le&&p[0]!='M')||p[1]!=p[0]||ex_word(p+2,le)!=42)return 1;
    unsigned off=ex_long(p+4,le);
    if(off<8||off>n-2)return 1;
    unsigned count=ex_word(p+off,le);off+=2;
    if(count>(n-off)/12)return 1;
    for(unsigned i=0;i<count;i++,off+=12)if(ex_word(p+off,le)==274&&
       ex_word(p+off+2,le)==3&&ex_long(p+off+4,le)==1){
        unsigned v=ex_word(p+off+8,le);return v>=1&&v<=8?v:1;
    }
    return 1;
}
static int pic_jpeg(unsigned len){
    if(len<4||jpg16(pic.file)!=0xffd8)return 0;
    for(unsigned i=0;i<sizeof jpg;i++)((uint8_t *)&jpg)[i]=0;
    for(int x=0;x<8;x++)for(int k=0;k<8;k++){
        double arg=(2*x+1)*k*(3.14159265358979323846/16.),cs;
        __asm__("fcos":"=t"(cs):"0"(arg));
        jpg_basis[x][k]=k?.5*cs:.3535533905932738;
    }
    unsigned at=2,progressive=0,orient=1;
    while(at<len){
        int marker=jpg_marker(&at,len);
        if(progressive&&marker==217){
            if(!jp_render())return 0;
            goto output;
        }
        if(marker<0||at+2>len)return 0;
        unsigned size=jpg16(pic.file+at);if(size<2||size>len-at)return 0;
        const uint8_t *p=pic.file+at+2;at+=size;size-=2;
        if(marker==0xe1&&size>=6&&pic_be(p)==0x45786966)orient=ex_orientation(p,size);
        else if(marker==0xdb||marker==0xc4){
            if(!jpg_tables(p,size,marker==0xc4))return 0;
        }else if(marker==0xc0||marker==0xc2){
            if(!jpg_frame(p,size))return 0;
            progressive=marker==0xc2;
            if(progressive&&!jp_prepare())return 0;
        }
        else if(marker==0xdd){if(size!=2)return 0;jpg.restart=jpg16(p);}
        else if(marker==0xda){
            if(progressive){
                if(!jp_scan(p,size,at,len))return 0;
                at=jpg.next;continue;
            }
            if(!jpg_scan(p,size,at,len))return 0;
output:
            if(orient>=5)pic_size(jpg.height,jpg.width);else pic_size(jpg.width,jpg.height);
            int rgb=jpg.n==3&&jpg.plane[0].id=='R'&&jpg.plane[1].id=='G'&&jpg.plane[2].id=='B';
            for(unsigned y=0;y<pic.oh;y++)for(unsigned x=0;x<pic.ow;x++){
                unsigned u=orient>=5?(2*y+1)*jpg.width/(2*pic.oh):(2*x+1)*jpg.width/(2*pic.ow);
                unsigned v=orient>=5?(2*x+1)*jpg.height/(2*pic.ow):(2*y+1)*jpg.height/(2*pic.oh);
                if(orient==2||orient==3||orient==7||orient==8)u=jpg.width-1-u;
                if(orient==3||orient==4||orient==6||orient==7)v=jpg.height-1-v;
                int light=jpg_sample(0,u,v),r=light,g=light,b=light;
                if(jpg.n==3){
                    int cb=jpg_sample(1,u,v),cr=jpg_sample(2,u,v);
                    if(rgb){g=cb;b=cr;}
                    else{
                        cb-=128;cr-=128;
                        r=jpg_clamp(light+((91881*cr+32768)>>16));
                        g=jpg_clamp(light-((22554*cb+46802*cr+32768)>>16));
                        b=jpg_clamp(light+((116130*cb+32768)>>16));
                    }
                }
                pic_emit(y*pic.ow+x,r,g,b,255);
            }
            return 1;
        }else if((marker<224||marker>239)&&marker!=254)return 0;
    }
    return 0;
}
