/* Terminal HEX integers follow the V8 bit_length limit. Magnitudes have
   eight little-endian limbs and a separate sign. Only bitwise operations
   use a two's-complement view, including the sign extension above bit 255. */
typedef struct {uint32_t w[8];unsigned neg;} TInt;
static int ti_zero(const TInt *a){
    for(unsigned i=0;i<8;i++)if(a->w[i])return 0;
    return 1;
}
static void ti_normalize(TInt *a){if(ti_zero(a))a->neg=0;}
static unsigned ti_small(const TInt *a){
    if(a->neg)return UINT32_MAX;
    for(unsigned i=1;i<8;i++)if(a->w[i])return UINT32_MAX;
    return a->w[0];
}
static int ti_cmp(const TInt *a,const TInt *b){
    for(int i=7;i>=0;i--)if(a->w[i]!=b->w[i])return a->w[i]>b->w[i]?1:-1;
    return 0;
}
static int ti_add(TInt *a,const TInt *b){
    uint64_t carry=0;
    for(unsigned i=0;i<8;i++){
        carry+=(uint64_t)a->w[i]+b->w[i];a->w[i]=carry;carry>>=32;
    }
    return !carry;
}
static int ti_mul_digit(TInt *a,unsigned factor,unsigned d){
    uint64_t carry=d;
    for(unsigned i=0;i<8;i++){
        carry+=(uint64_t)a->w[i]*factor;a->w[i]=carry;carry>>=32;
    }
    return !carry;
}
/* a >= b for ordinary subtraction. Borrow wraps when discarding a high limb. */
static void ti_sub(TInt *a,const TInt *b){
    uint64_t borrow=0;
    for(unsigned i=0;i<8;i++){
        uint64_t z=(uint64_t)a->w[i]-b->w[i]-borrow;
        a->w[i]=z;borrow=z>>63;
    }
}
static int ti_mul(TInt *a,const TInt *b){
    TInt z={.neg=a->neg^b->neg};
    for(unsigned i=0;i<8;i++)if(a->w[i]){
        uint64_t carry=0;
        for(unsigned j=0;j<8;j++){
            if(i+j>=8){if(b->w[j]||carry)return 0;continue;}
            carry+=(uint64_t)a->w[i]*b->w[j]+z.w[i+j];
            z.w[i+j]=carry;carry>>=32;
        }
        if(carry)return 0;
    }
    *a=z;return 1;
}
static int ti_shift(TInt *a,unsigned count,int right){
    if(count>256)return 0;
    unsigned discarded=0;
    for(unsigned j=0;j<count;j++){
        unsigned carry=0;
        for(unsigned k=0;k<8;k++){
            unsigned i=right?7-k:k;uint32_t val=a->w[i];
            a->w[i]=right?(val>>1)|carry:(val<<1)|carry;
            carry=right?val<<31:val>>31;
        }
        if(carry&&!right)return 0;
        discarded|=carry;
    }
    if(a->neg&&discarded)return ti_mul_digit(a,1,1);
    return 1;
}
static int ti_div(TInt *x,const TInt *y,int remainder){
    if(ti_zero(y))return 0;
    TInt r={0},q={.neg=x->neg^y->neg};
    for(int bit=255;bit>=0;bit--){
        unsigned i=(unsigned)bit/32,mask=1u<<(bit%32);
        int high=!ti_mul_digit(&r,2,!!(x->w[i]&mask));
        if(high||ti_cmp(&r,y)>=0){ti_sub(&r,y);q.w[i]|=mask;}
    }
    /* Floor quotient, with a remainder having the divisor's sign. */
    if(q.neg&&!ti_zero(&r)){
        if(!ti_mul_digit(&q,1,1))return 0;
        TInt adjusted=*y;ti_sub(&adjusted,&r);r=adjusted;
    }
    r.neg=y->neg;*x=remainder?r:q;return 1;
}
static int ti_complement(TInt *x){
    for(unsigned i=0;i<8;i++)x->w[i]=~x->w[i];
    return ti_mul_digit(x,1,1);
}
static int ti_logic(TInt *x,const TInt *y,unsigned op){
    TInt b=*y;
    if(x->neg)ti_complement(x);
    if(b.neg)ti_complement(&b);
    for(unsigned i=0;i<8;i++){
        unsigned a=x->w[i],v=b.w[i];
        x->w[i]=op==2?a|v:op==3?a^v:a&v;
    }
    x->neg=op==2?x->neg|b.neg:op==3?x->neg^b.neg:x->neg&b.neg;
    return !x->neg||ti_complement(x);
}
static int ti_op(TInt *x,const TInt *y,unsigned op){
    if(op<2||(op>=12&&op<=15)){
        int c=x->neg!=y->neg?(x->neg?-1:1):ti_cmp(x,y)*(x->neg?-1:1);
        unsigned yes=op==0?c==0:op==1?c!=0:op==12?c>=0:op==13?c<=0:op==14?c>0:c<0;
        *x=(TInt){.w={yes}};return 1;
    }
    int ok=1;
    if(op<=4)ok=ti_logic(x,y,op);
    else if(op<=6)ok=ti_shift(x,ti_small(y),op==6);
    else if(op<=8){
        unsigned sign=y->neg^(op==8);
        if(x->neg==sign)ok=ti_add(x,y);
        else if(ti_cmp(x,y)>=0)ti_sub(x,y);
        else{TInt r=*y;ti_sub(&r,x);r.neg=sign;*x=r;}
    }else if(op==9)ok=ti_mul(x,y);
    else ok=ti_div(x,y,op==11);
    ti_normalize(x);return ok;
}
static void ti_decimal(const TInt *x){
    if(x->neg)putc('-');
    char text[80];unsigned n=0;TInt t=*x;
    do{
        uint64_t rem=0;
        for(int i=7;i>=0;i--){
            rem=(rem<<32)|t.w[i];t.w[i]=rem/10;rem%=10;
        }
        text[n++]='0'+rem;
    }while(!ti_zero(&t));
    while(n)putc(text[--n]);
}
static void ti_hex(const TInt *x){
    print(x->neg?"  -0x":"  0x");
    int i=7;while(i&&!x->w[i])i--;
    for(;i>=0;i--)digits(x->w[i],8);
}
