/* RFC 9649 section 3. Lossless WebP, bounded software decoder.
   Integer colors use 0xAARRGGBB. Metadata image decoding never recurses
   beyond the entropy map, and all map storage comes from one small arena. */
enum { WP_ALPHABET=280+2048,WP_GROUPS=512 };
typedef struct {
    uint16_t count[16],first[16],offset[16],single;
    const uint16_t *values;
} WPCode;
typedef struct {WPCode tree[5];uint16_t values[WP_ALPHABET+3*256+40];} WPGroup;
typedef struct {unsigned type,width,bits,stride,size,*map;} WPFilter;
static struct {
    unsigned bit,end,error,used;
    unsigned arena[1<<20],cache[2048];
    uint8_t lengths[WP_ALPHABET];
    WPGroup group[WP_GROUPS];
} webp;
static unsigned wp_bits(unsigned n){
    if(webp.error||n>24||webp.bit+n>webp.end){webp.error=1;return 0;}
    unsigned v=0;
    for(unsigned i=0;i<n;i++,webp.bit++){
        v|=((pic.file[webp.bit>>3]>>(webp.bit&7))&1u)<<i;
    }
    return v;
}
static unsigned *wp_alloc(unsigned size){
    if(size>(1u<<20)-webp.used)return 0;
    unsigned *out=webp.arena+webp.used;webp.used+=size;return out;
}
static unsigned wp_blocks(unsigned n,unsigned power){return (n+(1u<<power)-1)>>power;}
static int wp_build(WPCode *tree,uint16_t *values,unsigned n,const uint8_t *lengths){
    unsigned count=0,last=0;
    for(unsigned k=0;k<16;k++)tree->count[k]=0;
    for(unsigned i=0;i<n;i++)if(lengths[i]){
        if(lengths[i]>15)return 0;
        tree->count[lengths[i]]++;count++;last=i;
    }
    if(!count)return 0;
    tree->single=count==1?last+1:0;tree->values=values;
    if(count==1)return 1;
    unsigned next[16],code=0,index=0;
    for(unsigned k=1;k<16;k++){
        tree->first[k]=code;tree->offset[k]=index;next[k]=index;
        code+=tree->count[k];index+=tree->count[k];
        if(code>(1u<<k))return 0;
        code*=2;
    }
    if(code!=65536)return 0;
    for(unsigned i=0;i<n;i++)if(lengths[i])values[next[lengths[i]]++]=i;
    return 1;
}
static unsigned wp_symbol(const WPCode *tree){
    if(tree->single)return tree->single-1;
    unsigned code=0;
    for(unsigned k=1;k<=15;k++){
        code=2*code+wp_bits(1);
        unsigned offset=code-tree->first[k];
        if(offset<tree->count[k])return tree->values[tree->offset[k]+offset];
    }
    webp.error=1;return 0;
}
static int wp_table(WPCode *tree,uint16_t *values,unsigned n){
    uint8_t *lengths=webp.lengths;
    for(unsigned i=0;i<n;i++)lengths[i]=0;
    if(wp_bits(1)){
        unsigned two=wp_bits(1);
        unsigned a=wp_bits(wp_bits(1)?8:1);
        if(a>=n)return 0;
        lengths[a]=1;
        if(two){unsigned b=wp_bits(8);if(b>=n)return 0;lengths[b]=1;}
    }else{
        static const uint8_t order[]={17,18,0,1,2,3,4,5,16,6,7,8,9,10,11,12,13,14,15};
        uint8_t widths[19]={0};uint16_t codes[19];WPCode tree_lengths;
        unsigned m=4+wp_bits(4);
        for(unsigned i=0;i<m;i++)widths[order[i]]=wp_bits(3);
        if(!wp_build(&tree_lengths,codes,19,widths))return 0;
        unsigned symbols=n;
        if(wp_bits(1))symbols=2+wp_bits(2+2*wp_bits(3));
        if(symbols>n)return 0;
        unsigned at=0,prior=8;
        for(unsigned i=0;i<symbols&&at<n&&!webp.error;i++){
            unsigned len=wp_symbol(&tree_lengths);
            if(len<16){lengths[at++]=len;if(len)prior=len;}
            else{
                unsigned run=(len==18?11:3)+wp_bits(len==16?2:len==17?3:7);
                if(at+run>n)return 0;
                while(run--)lengths[at++]=len==16?prior:0;
            }
        }
    }
    return !webp.error&&wp_build(tree,values,n,lengths);
}
static unsigned wp_value(unsigned code){
    if(code<4)return code+1;
    unsigned n=(code-2)/2;
    return ((2+(code&1))<<n)+1+wp_bits(n);
}
static unsigned wp_distance(unsigned code,unsigned width){
    /* Packed offsets in the standardized near-distance order.
       The high nibble is dy. The low nibble is eight minus dx. */
    static const uint8_t near[120]={
        0x18,0x07,0x17,0x19,0x28,0x06,0x27,0x29,0x16,0x1a,0x26,0x2a,0x38,0x05,0x37,
        0x39,0x15,0x1b,0x36,0x3a,0x25,0x2b,0x48,0x04,0x47,0x49,0x14,0x1c,0x35,0x3b,
        0x46,0x4a,0x24,0x2c,0x58,0x45,0x4b,0x34,0x3c,0x03,0x57,0x59,0x13,0x1d,0x56,
        0x5a,0x23,0x2d,0x44,0x4c,0x55,0x5b,0x33,0x3d,0x68,0x02,0x67,0x69,0x12,0x1e,
        0x66,0x6a,0x22,0x2e,0x54,0x5c,0x43,0x4d,0x65,0x6b,0x32,0x3e,0x78,0x01,0x77,
        0x79,0x53,0x5d,0x11,0x1f,0x64,0x6c,0x42,0x4e,0x76,0x7a,0x21,0x2f,0x75,0x7b,
        0x31,0x3f,0x63,0x6d,0x52,0x5e,0x00,0x74,0x7c,0x41,0x4f,0x10,0x20,0x62,0x6e,
        0x30,0x73,0x7d,0x51,0x5f,0x40,0x72,0x7e,0x61,0x6f,0x50,0x71,0x7f,0x60,0x70
    };
    if(code>120)return code-120;
    unsigned d=near[code-1];
    int dist=(int)((d>>4)*width)+8-(int)(d&15);
    return dist>0?(unsigned)dist:1;
}
static int wp_decode(unsigned *out,unsigned width,unsigned height,int main_image){
    unsigned num=width*height,cachebits=0,bits=0,step=0,*indices=0,groups=1;
    if(wp_bits(1)){
        cachebits=wp_bits(4);if(!cachebits||cachebits>11)return 0;
    }
    if(main_image&&wp_bits(1)){
        bits=wp_bits(3)+2;step=wp_blocks(width,bits);
        unsigned rows=wp_blocks(height,bits);
        indices=wp_alloc(step*rows);
        if(!indices||!wp_decode(indices,step,rows,0))return 0;
        for(unsigned i=0;i<step*rows;i++){
            indices[i]=(indices[i]>>8)&65535;
            if(indices[i]>=WP_GROUPS)return 0;
            if(indices[i]>=groups)groups=indices[i]+1;
        }
    }
    unsigned cache=cachebits?1u<<cachebits:0;
    for(unsigned i=0;i<cache;i++)webp.cache[i]=0;
    for(unsigned i=0;i<groups;i++){
        WPGroup *g=webp.group+i;
        unsigned offset=0;
        for(unsigned k=0;k<5;k++){
            unsigned n=k==0?280+cache:k==4?40:256;
            if(!wp_table(g->tree+k,g->values+offset,n))return 0;
            offset+=n;
        }
    }
    unsigned pos=0;
    while(pos<num&&!webp.error){
        unsigned id=indices?indices[((pos/width)>>bits)*step+((pos%width)>>bits)]:0;
        const WPCode *group=webp.group[id].tree;
        unsigned green=wp_symbol(group),pixel=0,length=1,back=0;
        if(green<256){
            unsigned r=wp_symbol(group+1),b=wp_symbol(group+2),a=wp_symbol(group+3);
            pixel=(a<<24)|(r<<16)|(green<<8)|b;
        }else if(green<280){
            length=wp_value(green-256);
            unsigned index=wp_symbol(group+4);
            back=wp_distance(wp_value(index),width);
            if(back>pos||length>num-pos)return 0;
        }else{
            if(green-280>=cache)return 0;
            pixel=webp.cache[green-280];
        }
        while(length--){
            if(back)pixel=out[pos-back];
            if(cache)webp.cache[(0x1e35a7bdu*pixel)>>(32-cachebits)]=pixel;
            out[pos++]=pixel;
        }
    }
    return !webp.error&&pos==num;
}
static unsigned wp_add(unsigned x,unsigned y){
    return (((x&0xff00ff)+(y&0xff00ff))&0xff00ff)|
           (((x&0xff00ff00)+(y&0xff00ff00))&0xff00ff00);
}
static unsigned wp_avg(unsigned x,unsigned y){return (x&y)+(((x^y)&0xfefefefe)>>1);}
static unsigned wp_predict(unsigned mode,unsigned left,unsigned above,unsigned lt,unsigned rt){
    switch(mode){
        case 0:return 0xff000000;
        case 1:return left;
        case 2:return above;
        case 3:return rt;
        case 4:return lt;
        case 5:return wp_avg(wp_avg(left,rt),above);
        case 6:return wp_avg(left,lt);
        case 7:return wp_avg(left,above);
        case 8:return wp_avg(lt,above);
        case 9:return wp_avg(above,rt);
        case 10:return wp_avg(wp_avg(left,lt),wp_avg(above,rt));
    }
    if(mode>13){webp.error=1;return 0;}
    unsigned argb=0;
    int cost=0;
    for(unsigned shift=0;shift<32;shift+=8){
        int l=(left>>shift)&255,t=(above>>shift)&255,corner=(lt>>shift)&255;
        if(mode==11){cost+=pic_abs(t-corner)-pic_abs(l-corner);continue;}
        int average=(l+t)/2;
        int prediction=mode==12?l+t-corner:average+(average-corner)/2;
        argb|=jpg_clamp(prediction)<<shift;
    }
    return mode==11?(cost<0?left:above):argb;
}
static int wp_delta(unsigned scale,unsigned value){return ((int8_t)scale*(int8_t)value)>>5;}
static int wp_reverse(const WPFilter *f,unsigned *image,unsigned height){
    unsigned width=f->width;
    if(f->type==3){
        unsigned bits=8>>f->bits,mask=(1u<<bits)-1;
        for(unsigned row=height;row;row--)for(unsigned col=width;col;col--){
            unsigned x=col-1,y=row-1;
            unsigned packed=image[y*f->stride+(x>>f->bits)];
            unsigned index=(packed>>(8+((x*bits)&7)))&mask;
            image[y*width+x]=index<f->size?f->map[index]:0;
        }
        return 1;
    }
    for(unsigned y=0;y<height;y++)for(unsigned x=0;x<width;x++){
        unsigned i=y*width+x,raw=image[i];
        unsigned t=f->map?f->map[(y>>f->bits)*f->stride+(x>>f->bits)]:0;
        if(f->type==0){
            unsigned pred=!y?(x?image[i-1]:0xff000000):!x?image[i-width]:
                wp_predict((t>>8)&255,image[i-1],image[i-width],image[i-width-1],image[i-width+1]);
            image[i]=wp_add(raw,pred);
        }else{
            int green=(raw>>8)&255,r=(raw>>16)&255,b=raw&255;
            if(f->type==2){r+=green;b+=green;}
            else{
                r+=wp_delta(t,green);
                b+=wp_delta(t>>8,green)+wp_delta(t>>16,r);
            }
            image[i]=(raw&0xff00ff00)|((r&255)<<16)|(b&255);
        }
    }
    return !webp.error;
}
static int wp_frame(unsigned at,unsigned len){
    if(len<6||pic.file[at]!=0x2f)return 0;
    webp.bit=(at+1)*8;webp.end=(at+len)*8;webp.error=webp.used=0;
    unsigned original=1+wp_bits(14),height=1+wp_bits(14),width=original;
    wp_bits(1);
    if(wp_bits(3)||width*height>sizeof pic.argb/sizeof pic.argb[0])return 0;
    WPFilter filters[4]={0};unsigned used=0,mask=0;
    while(wp_bits(1)){
        unsigned type=wp_bits(2);
        if(mask&(1u<<type))return 0;
        mask|=1u<<type;
        WPFilter *f=filters+used++;f->type=type;f->width=width;
        if(type<=1){
            f->bits=wp_bits(3)+2;f->stride=wp_blocks(width,f->bits);
            unsigned rows=wp_blocks(height,f->bits);
            f->map=wp_alloc(f->stride*rows);
            if(!f->map||!wp_decode(f->map,f->stride,rows,0))return 0;
        }else if(type==3){
            f->size=1+wp_bits(8);f->bits=f->size<=2?3:f->size<=4?2:f->size<=16?1:0;
            f->map=wp_alloc(f->size);
            if(!f->map||!wp_decode(f->map,f->size,1,0))return 0;
            for(unsigned i=1;i<f->size;i++)f->map[i]=wp_add(f->map[i-1],f->map[i]);
            width=f->stride=wp_blocks(width,f->bits);
        }
    }
    if(!wp_decode(pic.argb,width,height,1))return 0;
    while(used)if(!wp_reverse(filters+--used,pic.argb,height))return 0;
    pic_size(original,height);
    for(unsigned y=0;y<pic.oh;y++)for(unsigned x=0;x<pic.ow;x++){
        unsigned u=(2*x+1)*original/(2*pic.ow),v=(2*y+1)*height/(2*pic.oh);
        unsigned argb=pic.argb[v*original+u];
        pic_emit(y*pic.ow+x,(argb>>16)&255,(argb>>8)&255,argb&255,argb>>24);
    }
    return 1;
}
static unsigned wp_u32(const uint8_t *p){return pic_le(p)|(pic_le(p+2)<<16);}
static int pic_webp(unsigned len){
    if(len<20||wp_u32(pic.file+4)!=len-8||pic_be(pic.file+8)!=0x57454250)return 0;
    unsigned image=0,size=0,i=12;
    while(i+8<=len){
        unsigned id=pic_be(pic.file+i),n=wp_u32(pic.file+i+4);i+=8;
        if(n>len-i)return 0;
        if(id==0x5650384c){
            if(image)return 0;
            image=i;size=n;
        }else if(id==0x414e494d||id==0x414e4d46||id==0x56503820)return 0;
        i+=n+(n&1);
    }
    return image&&i==len&&wp_frame(image,size);
}
