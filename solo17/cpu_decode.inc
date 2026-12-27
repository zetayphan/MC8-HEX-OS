/* MC-8's flat binaries and ELF reports need a small integer x86 subset.
 * Every fetch, load and store is relative to active_proc's guest mappings.
 * Unsupported instructions raise a guest fault. This is not a hardware
 * emulator: no guest-controlled host calls, I/O, or privileged state. */
typedef struct {
    uint64_t *f,ip,bad;
    unsigned wide,rex,vector,err;
} Decoder;
typedef struct { unsigned reg,mem,relative; uint64_t addr; } Operand;
static const unsigned frame_reg[16]={11,10,9,8,25,6,5,4,12,13,14,15,16,17,18,19};
enum { CF=1, PF=4, ZF=64, SF=128, OF=2048 };
static uint64_t width_mask(unsigned n){return UINT64_MAX >> (64-8*n);}
static uint64_t sext(uint64_t x,unsigned n){
    uint64_t top=1ull<<(8*n-1);return ((x&width_mask(n))^top)-top;
}
static uint64_t regval(Decoder *d,unsigned nr){return d->f[frame_reg[nr]];}
static void setreg(Decoder *d,unsigned nr,uint64_t val,unsigned n){
    uint64_t *r=&d->f[frame_reg[nr]];
    if(n==1 && !d->rex && nr>=4 && nr<8){
        r=&d->f[frame_reg[nr-4]];*r=(*r&~0xff00ull)|((val&255)<<8);
    }else *r=(n<4?*r&~width_mask(n):0)|(val&width_mask(n));
}
static uint64_t getreg(Decoder *d,unsigned nr,unsigned n){
    if(n==1&&!d->rex&&nr>=4&&nr<8)return (regval(d,nr-4)>>8)&255;
    return regval(d,nr)&width_mask(n);
}
static void invalid_op(Decoder *d){if(!d->vector)d->vector=6;}
static uint8_t *guest_byte(Decoder *d,uint64_t a,unsigned mode){
    if(d->vector)return 0;
    uint8_t *p=(a>>32)?0:uptr(active_proc,(uint32_t)a,mode==1);
    if(p && mode==2){
        unsigned slot=((uint32_t)a-UBASE)>>12;
        uint64_t *t=(slot<512?active_proc->p[1]:active_proc->walk[2]);
        if(!t || (t[slot&511]&((1ull<<63)|7))!=5)p=0;
    }
    if(!p){
        d->bad=a;d->vector=14;
        unsigned present=a<UBASE || (!(a>>32)&&uptr(active_proc,(uint32_t)a,0));
        d->err=4|present|(mode==1?2:mode==2?16:0);
    }
    return p;
}
static uint64_t memread(Decoder *d,uint64_t addr,unsigned n,unsigned fetch){
    uint64_t value=0;
    for(unsigned i=0;i<n;i++){
        const uint8_t *p=guest_byte(d,addr+i,fetch?2:0);
        if(!p)return 0;
        value|=(uint64_t)*p<<(i*8);
    }
    return value;
}
static void memwrite(Decoder *d,uint64_t a,uint64_t x,unsigned n){
    uint8_t *p[8];
    for(unsigned i=0;i<n;i++)if(!(p[i]=guest_byte(d,a+i,1)))return;
    for(unsigned i=0;i<n;i++)*p[i]=(uint8_t)(x>>(8*i));
}
static uint64_t take(Decoder *d,unsigned n){
    if(d->ip-d->f[22]+n>15){invalid_op(d);return 0;}
    uint64_t v=memread(d,d->ip,n,1);
    d->ip+=n;return v;
}
static Operand regop(unsigned reg){return (Operand){reg,0,0,0};}
static Operand modrm(Decoder *d,unsigned b){
    unsigned mod=b>>6,r=(b&7)+((d->rex&1)<<3);
    if(mod==3)return regop(r);
    Operand o={0,1,0,0};
    if((b&7)==4){
        unsigned s=take(d,1),index=((s>>3)&7)+((d->rex&2)<<2);
        if(index!=4)o.addr+=regval(d,index)<<(s>>6);
        r=(s&7)+((d->rex&1)<<3);
    }
    if(!mod&&(r&7)==5){
        o.addr+=sext(take(d,4),4);o.relative=d->wide&&(b&7)!=4;
    }else o.addr+=regval(d,r);
    if(mod==1)o.addr+=sext(take(d,1),1);
    if(mod==2)o.addr+=sext(take(d,4),4);
    return o;
}
static uint64_t effective(Decoder *d,Operand o){
    uint64_t a=o.addr+(o.relative?d->ip:0);return d->wide?a:(uint32_t)a;
}
static uint64_t getop(Decoder *d,Operand o,unsigned n){
    return o.mem?memread(d,effective(d,o),n,0):getreg(d,o.reg,n);
}
static void putop(Decoder *d,Operand o,uint64_t v,unsigned n){
    if(d->vector)return;
    if(o.mem)memwrite(d,effective(d,o),v,n);else setreg(d,o.reg,v,n);
}
static void pushval(Decoder *d,uint64_t v){
    unsigned n=d->wide?8:4;uint64_t sp=regval(d,4)-n;
    memwrite(d,sp,v,n);if(!d->vector)setreg(d,4,sp,n);
}
static uint64_t popval(Decoder *d){
    unsigned n=d->wide?8:4;uint64_t sp=regval(d,4),v=memread(d,sp,n,0);
    if(!d->vector)setreg(d,4,sp+n,n);
    return v;
}
static unsigned cond(uint64_t flags,unsigned c){
    unsigned s=!!(flags&SF),v=!!(flags&OF),z=!!(flags&ZF),b=!!(flags&CF),q;
    switch((c>>1)&7){
    case 0:q=v;break;case 1:q=b;break;case 2:q=z;break;case 3:q=b|z;break;
    case 4:q=s;break;case 5:q=!!(flags&PF);break;case 6:q=s^v;break;default:q=(s^v)|z;
    }
    return q^(c&1);
}
static void result_flags(Decoder *d,uint64_t v,unsigned n,unsigned carry,unsigned ov){
    v&=width_mask(n);unsigned low=v&255;low^=low>>4;
    d->f[24]=(d->f[24]&~(uint64_t)(CF|PF|SF|ZF|OF))|(carry?CF:0)|(ov?OF:0)|
        (!v?ZF:0)|((v>>(8*n-1))?SF:0)|((0x9669u>>(low&15))&1?PF:0);
}
static void alu(Decoder *d,unsigned which,Operand dst,uint64_t b,unsigned n){
    uint64_t a=getop(d,dst,n),v,sign=1ull<<(n*8-1);
    unsigned carry=0,ov=0;b&=width_mask(n);
    switch(which){
    case 0:v=(a+b)&width_mask(n);carry=v<a;ov=!!(~(a^b)&(v^a)&sign);break;
    case 1:v=a|b;break;
    case 4:case 8:v=a&b;break;
    case 5:case 7:v=a-b;carry=a<b;ov=!!((a^b)&(v^a)&sign);break;
    case 6:v=a^b;break;
    default:invalid_op(d);return;
    }
    if(which<7)putop(d,dst,v,n);
    if(!d->vector)result_flags(d,v,n,carry,ov);
}
static void increment(Decoder *d,Operand o,unsigned dec,unsigned n){
    uint64_t saved=d->f[24]&CF;
    alu(d,dec?5:0,o,1,n);d->f[24]=(d->f[24]&~1ull)|saved;
}
/* For the R12 FILD/FIST/FLD1 probes all ST values are exact integers.
 * Store the stack and MOVD lanes in each process's private FPU image. */
static uint64_t lane(unsigned at,unsigned n){
    uint64_t v=0;for(unsigned i=0;i<n;i++)v|=(uint64_t)user_fpu[at+i]<<(8*i);
    return v;
}
static void store_lane(unsigned at,uint64_t v,unsigned n){
    for(unsigned i=0;i<n;i++)user_fpu[at+i]=v>>(8*i);
}
static void x87op(Decoder *d,unsigned op,unsigned mod,Operand o){
    unsigned depth=user_fpu[4],group=(mod>>3)&7;
    if((op==0xd9&&mod==0xe8)||(op==0xdb&&o.mem&&group==0)){
        if(depth>=8){invalid_op(d);return;}
        uint64_t v=op==0xd9?1:getop(d,o,4);
        if(!d->vector){store_lane(32+depth*16,v,4);user_fpu[4]++;}
    }else if(op==0xdb&&o.mem&&(group==2||group==3)&&depth&&depth<=8){
        putop(d,o,lane(32+(depth-1)*16,4),4);
        if(!d->vector&&group==3)user_fpu[4]--;
    }else invalid_op(d);
}
static void shiftop(Decoder *d,Operand o,unsigned g,unsigned count,unsigned n){
    count&=n==8?63:31;
    if(!count)return;
    uint64_t a=getop(d,o,n),v;
    unsigned bits=8*n,carry,overflow;
    if(g==4){v=a<<count;carry=(a>>(bits-count))&1;overflow=((v>>(bits-1))&1)^carry;}
    else if(g==5||g==7){
        v=g==5?a>>count:(uint64_t)((int64_t)sext(a,n)>>count);
        carry=(a>>(count-1))&1;overflow=g==5&&(a>>(bits-1));
    }else{invalid_op(d);return;}
    putop(d,o,v,n);if(!d->vector)result_flags(d,v,n,carry,count==1&&overflow);
}
static int cpu_step(uint64_t *f){
    Decoder state={.f=f,.ip=f[22],.wide=!!active_proc->native64};
    Decoder *d=&state;
    unsigned op=take(d,1),prefix=0;
    if(op==0x66){prefix=1;op=take(d,1);}
    if(d->wide&&(op&0xf0)==0x40){d->rex=op;op=take(d,1);}
    unsigned n=(d->rex&8)?8:4,r=(op&7)+((d->rex&1)<<3);
    if(prefix&&op!=0x0f)invalid_op(d);
    if(d->vector)goto done;
    if(op>=0xb0&&op<=0xbf){
        unsigned bytes=op<0xb8?1:n;uint64_t v=take(d,bytes);
        putop(d,regop(r),v,bytes);
    }else if(op==0xcd){
        unsigned vector=take(d,1);
        if(!d->vector&&vector==128){
            f[22]=d->ip;f[20]=128;f[21]=0;return trap_handle(f,0);
        }
        if(!d->vector)d->vector=13;
    }else if(op>=0x40&&op<0x50)increment(d,regop(r),op&8,4);
    else if(op>=0x50&&op<0x58)pushval(d,regval(d,r));
    else if(op>=0x58&&op<0x60){
        uint64_t v=popval(d);putop(d,regop(r),v,d->wide?8:4);
    }else if(op==0x68||op==0x6a){
        unsigned sz=op==0x68?4:1;pushval(d,sext(take(d,sz),sz));
    }else if(op==0xc3)d->ip=popval(d);
    else if(op==0xc9){
        setreg(d,4,regval(d,5),d->wide?8:4);
        uint64_t v=popval(d);putop(d,regop(5),v,d->wide?8:4);
    }else if(op==0x90&&!d->rex){/* NOP */}
    else if(op==0xe8||op==0xe9||op==0xeb||op==0xe2||(op>=0x70&&op<0x80)){
        unsigned sz=op==0xe8||op==0xe9?4:1;
        uint64_t delta=sext(take(d,sz),sz);
        if(op==0xe8)pushval(d,d->ip);
        if(op==0xe2){
            setreg(d,1,regval(d,1)-1,d->wide?8:4);
            if(regval(d,1))d->ip+=delta;
        }else if(op>=0x80||cond(f[24],op))d->ip+=delta;
    }else if(op>=0xa0&&op<=0xa3){
        Operand o={0,1,0,take(d,d->wide?8:4)};
        if(!(op&1))n=1;
        if(op&2)putop(d,o,getreg(d,0,n),n);else putop(d,regop(0),getop(d,o,n),n);
    }else if(op<=0x3d&&(op&6)==4){
        if(!(op&1))n=1;
        unsigned sz=n==8?4:n;
        alu(d,op>>3,regop(0),sext(take(d,sz),sz),n);
    }else if(op==0x0f){
        unsigned ext=take(d,1);
        if(!prefix&&ext>=0x80&&ext<=0x8f){
            uint64_t delta=sext(take(d,4),4);
            if(cond(f[24],ext))d->ip+=delta;
        }else{
            unsigned b=take(d,1),rg=((b>>3)&7)+((d->rex&4)<<1);
            Operand o=modrm(d,b);
            if(prefix&&(ext==0x6e||ext==0x7e)){
                unsigned at=160+16*rg;
                if(ext==0x6e){
                    uint64_t v=getop(d,o,n);
                    if(!d->vector){store_lane(at,v,8);store_lane(at+8,0,8);}
                }else putop(d,o,lane(at,n),n);
            }else if(!prefix&&(ext==0xb6||ext==0xb7||ext==0xbe||ext==0xbf)){
                unsigned bytes=(ext&1)+1;
                uint64_t v=getop(d,o,bytes);putop(d,regop(rg),ext&8?sext(v,bytes):v,n);
            }else if(!prefix&&ext==0xaf)putop(d,regop(rg),getop(d,o,n)*regval(d,rg),n);
            else if(!prefix&&ext>=0x90&&ext<=0x9f)putop(d,o,cond(f[24],ext),1);
            else invalid_op(d);
        }
    }else{
        unsigned b=take(d,1),g=(b>>3)&7;
        Operand a=modrm(d,b),t=regop(g+((d->rex&4)<<1));
        if(op==0xd9||op==0xdb)x87op(d,op,b,a);
        else if(op==0x8d&&a.mem)putop(d,t,effective(d,a),n);
        else if(op==0x89||op==0x8b||op==0x88||op==0x8a){
            if(!(op&1))n=1;
            if(op&2)putop(d,t,getop(d,a,n),n);else putop(d,a,getop(d,t,n),n);
        }else if(op==0x69||op==0x6b){
            unsigned sz=op==0x69?4:1;uint64_t v=sext(take(d,sz),sz);
            putop(d,t,getop(d,a,n)*v,n);
        }else if((op==0xc7||op==0xc6)&&g==0){
            unsigned sz=op==0xc7?4:1;
            putop(d,a,sext(take(d,sz),sz),op==0xc7?n:1);
        }else if(op==0xff&&g<2)increment(d,a,g,n);
        else if(op==0xff&&(g==2||g==4||g==6)){
            uint64_t v=getop(d,a,d->wide?8:4);
            if(g==2)pushval(d,d->ip);
            if(g==6)pushval(d,v);else d->ip=v;
        }else if(op==0xc1||op==0xd1||op==0xd3){
            unsigned count=op==0xc1?take(d,1):op==0xd1?1:getreg(d,1,1);
            shiftop(d,a,g,count,n);
        }else if(op==0x80||op==0x81||op==0x83){
            unsigned sz=op==0x81?4:1;
            alu(d,g,a,sext(take(d,sz),sz),op==0x80?1:n);
        }else if(op==0x84||op==0x85){
            if(op==0x84)n=1;
            alu(d,8,a,getop(d,t,n),n);
        }else if(op<0x40&&(op&7)<4){
            if(!(op&1))n=1;
            if(op&2)alu(d,op>>3,t,getop(d,a,n),n);else alu(d,op>>3,a,getop(d,t,n),n);
        }else invalid_op(d);
    }
done:
    if(d->vector){
        f[20]=d->vector;f[21]=d->err;
        return trap_handle(f,d->bad);
    }
    f[22]=d->wide?d->ip:(uint32_t)d->ip;
    return 0;
}
