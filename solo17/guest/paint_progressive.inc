/* Progressive JPEG spectral selection and successive approximation.
   Each plane is in block order until all scans have been verified. */
typedef struct {
    unsigned ss,se,high,low,eob,scans;
    uint8_t bits[3][64];
    unsigned quant[3][64];
} JpegProgress;
static JpegProgress jp;
static int jp_prepare(void){
    unsigned mx=(jpg.width+8*jpg.mx-1)/(8*jpg.mx),my=(jpg.height+8*jpg.my-1)/(8*jpg.my);
    unsigned ns=0;
    for(unsigned i=0;i<jpg.n;i++){
        JpegPlane *c=jpg.plane+i;
        for(unsigned j=0;j<i;j++)if(c->id==jpg.plane[j].id)return 0;
        c->stride=mx*c->x*8;c->rows=my*c->y*8;c->offset=ns;
        ns+=c->rows*c->stride;
        if(ns>sizeof pic.coefficients/sizeof(int16_t))return 0;
        for(unsigned j=0;j<64;j++)jp.bits[i][j]=255;
    }
    for(unsigned i=0;i<ns;i++)pic.coefficients[i]=0;
    jp.scans=0;return 1;
}
static int jp_correction(int16_t *x){
    int b=jpg_bit();if(b<0)return 0;
    int bit=1<<jp.low;
    if(b&&!(*x&bit)){
        int v=*x+(*x>0?bit:-bit);
        if(v< -32767||v>32767)return 0;
        *x=v;
    }
    return 1;
}
static int jp_block(JpegPlane *c,int16_t *d){
    int bit=1<<jp.low;
    if(!jp.ss){
        if(!jp.high){
            int value;
            if(!jpg_receive(jpg_symbol(&jpg.tree[0][c->dc]),&value))return 0;
            c->predictor+=value;
            int dc=c->predictor*bit;if(dc< -32767||dc>32767)return 0;
            d[0]=dc;
        }else{
            int b=jpg_bit();if(b<0)return 0;
            if(b)d[0]|=bit;
        }
        return 1;
    }
    unsigned k=jp.ss;
    while(!jp.eob&&k<=jp.se){
        int rs=jpg_symbol(&jpg.tree[1][c->ac]);if(rs<0)return 0;
        unsigned run=rs>>4,n=rs&15;
        int add=0;
        if(n){
            int val;
            if(n>(jp.high?1u:10u)||!jpg_receive(n,&val))return 0;
            add=val*bit;if(add< -32767||add>32767)return 0;
        }else if(run!=15){
            jp.eob=1;
            for(unsigned i=0;i<run;i++){
                int b=jpg_bit();if(b<0)return 0;
                jp.eob=jp.eob*2+b;
            }
            break;
        }
        /* A ZRL consumes 16 zero coefficients. Refinement bits for
           existing coefficients are interleaved with the run. */
        for(;;){
            if(k>jp.se)return 0;
            int16_t *v=d+jpg_order[k++];
            if(*v){if(!jp.high||!jp_correction(v))return 0;}
            else if(!run){*v=add;break;}
            else run--;
        }
    }
    if(jp.eob){
        if(jp.high)for(;k<=jp.se;k++){
            int16_t *v=d+jpg_order[k];
            if(*v&&!jp_correction(v))return 0;
        }
        jp.eob--;
    }
    return 1;
}
static int jp_scan(const uint8_t *p,unsigned n,unsigned at,unsigned len){
    if(!jpg.n||n<6||!p[0]||p[0]>jpg.n||n!=4+2*p[0]||++jp.scans>128)return 0;
    unsigned count=p[0],seen=0;
    jp.ss=p[n-3];jp.se=p[n-2];jp.high=p[n-1]>>4;jp.low=p[n-1]&15;jp.eob=0;
    if(jp.ss>jp.se||jp.se>63||(!jp.ss&&jp.se)||(jp.ss&&count!=1)||jp.low>13||
       (jp.high&&(jp.high>13||jp.high!=jp.low+1)))return 0;
    JpegPlane *order[3];
    for(unsigned i=0;i<count;i++){
        unsigned id=0;while(id<jpg.n&&jpg.plane[id].id!=p[1+i*2])id++;
        if(id==jpg.n||(seen&(1u<<id)))return 0;
        seen|=1u<<id;
        JpegPlane *c=order[i]=jpg.plane+id;
        c->predictor=0;c->ac=p[2+i*2]&15;c->dc=p[2+i*2]>>4;
        if(c->dc>3||c->ac>3||!jpg.qt[c->quant][0])return 0;
        if(jp.ss){
            if(jp.bits[id][0]==255||!jpg.tree[1][c->ac].used)return 0;
        }else if(!jp.high){
            if(!jpg.tree[0][c->dc].used)return 0;
            for(unsigned k=0;k<64;k++)jp.quant[id][k]=jpg.qt[c->quant][k];
        }
        for(unsigned k=jp.ss;k<=jp.se;k++){
            if(jp.bits[id][k]!=(jp.high?jp.high:255))return 0;
            jp.bits[id][k]=jp.low;
        }
    }
    unsigned nx=1+(jpg.width*(count==1?order[0]->x:1)-1)/(8*jpg.mx);
    unsigned ny=1+(jpg.height*(count==1?order[0]->y:1)-1)/(8*jpg.my);
    jpg.next=at;jpg.last=len;jpg.bits=0;unsigned marker=0;
    for(unsigned y=0;y<ny;y++)for(unsigned x=0;x<nx;x++){
        unsigned unit=y*nx+x;
        if(unit&&jpg.restart&&unit%jpg.restart==0){
            if(jp.eob||jpg_marker(&jpg.next,len)!=208+(int)(marker++%8))return 0;
            jpg.bits=0;
            for(unsigned i=0;i<count;i++)order[i]->predictor=0;
        }
        for(unsigned i=0;i<count;i++){
            JpegPlane *c=order[i];
            unsigned sx=count==1?1:c->x,sy=count==1?1:c->y;
            for(unsigned j=0;j<sy;j++)for(unsigned k=0;k<sx;k++){
                unsigned idx=c->offset+(y*sy+j)*8*c->stride+(x*sx+k)*64;
                if(!jp_block(c,pic.coefficients+idx))return 0;
            }
        }
    }
    return !jp.eob;
}
static int jp_render(void){
    /* The sample plane occupies half as much space as its coefficients.
       Finish each whole block row before reusing the front of the arena. */
    static uint8_t row[8*8224];
    if(!jp.scans)return 0;
    for(unsigned i=0;i<jpg.n;i++){
        JpegPlane *c=jpg.plane+i;
        if(jp.bits[i][0]==255||c->stride>sizeof row/8)return 0;
        for(unsigned y=0;y<c->rows;y+=8){
            unsigned start=c->offset+y*c->stride;
            for(unsigned x=0;x<c->stride;x+=8){
                int block[64],dc=1;
                for(unsigned k=0;k<64;k++){
                    block[k]=pic.coefficients[start+8*x+k]*(int)jp.quant[i][k];
                    if(k&&block[k])dc=0;
                }
                jpg_transform(block,row+x,c->stride,dc);
            }
            for(unsigned j=0;j<8*c->stride;j++)pic.pixels[start+j]=row[j];
        }
    }
    return 1;
}
