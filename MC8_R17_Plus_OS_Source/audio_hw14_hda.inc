/* Intel HDA MMIO driver. We poll the immediate-command register interface,
   leaving both command DMA rings disabled. No codec node number is assumed.
   Select a short analog route, allowing selectors and mixers in the path. */
typedef struct {
    unsigned type,cap,pincap;
    unsigned char next[16],count;
} Widget;
typedef struct {
    unsigned char node[5],choice[5];
    unsigned count,rank;
} Path;
static Widget widget[128];
static Path route[2];
static int h_wait(unsigned reg,unsigned mask,unsigned value){
    for(unsigned i=0;i<16000;i++)if((mread32(reg)&mask)==value)return 1;
    return 0;
}
static int verb(unsigned node,unsigned request,uint32_t *result){
    unsigned n=16000;
    while(mread16(0x68)&1)if(!--n)return 0;
    mwrite16(0x68,2);
    mwrite32(0x60,(hw.codec<<28)|(node<<20)|request);
    mwrite16(0x68,1);
    for(n=0;n<16000;n++){
        unsigned v=mread16(0x68);
        if((v&3)==2){
            if(result)*result=mread32(0x64);
            mwrite16(0x68,2);return 1;
        }
    }
    return 0;
}
static unsigned query(unsigned node,unsigned cmd){
    unsigned result=0;
    return verb(node,cmd,&result)?result:0;
}
static unsigned param(unsigned node,unsigned id){return query(node,0xf0000|id);}
static int connections(unsigned id,Widget *w){
    unsigned info=param(id,0xe),count=info&127,bits=info&128?16:8;
    unsigned per=32/bits,packed=0,prev=0;
    if(count>32)return 0;
    for(unsigned i=0;i<count&&w->count<16;i++){
        if(!(i%per))packed=query(id,0xf0200|i);
        unsigned v=(packed>>(i%per*bits))&((1u<<bits)-1);
        unsigned span=v>>(bits-1),end=v&((1u<<(bits-1))-1);
        if(!end||end>127||(span&&(!prev||end<=prev)))return 0;
        for(unsigned j=span?prev+1:end;j<=end&&w->count<16;j++)w->next[w->count++]=j;
        prev=end;
    }
    return 1;
}
/* NIDs are connection sources. An output route goes pin to DAC, an input
   route goes ADC to pin. Bound both depth and total traversal cost. */
static int walk(Path *p,unsigned id,unsigned dir,unsigned *budget){
    if(!*budget||!id||p->count>=5)return 0;
    (*budget)--;
    Widget *w=widget+id;
    for(unsigned k=0;k<p->count;k++)if(p->node[k]==id)return 0;
    if(p->count){
        if(dir==OUT&&w->type==0&&(w->cap&1)){p->node[p->count++]=id;return 1;}
        if(dir==IN&&w->type==4&&(w->pincap&0x20)){p->node[p->count++]=id;return 1;}
        if(w->type!=2&&w->type!=3)return 0;
    }
    unsigned at=p->count++;
    p->node[at]=id;
    for(unsigned i=0;i<w->count;i++){
        p->choice[at]=i;
        if(walk(p,w->next[i],dir,budget))return 1;
    }
    p->count=at;
    return 0;
}
static int h_widgets(unsigned fg){
    unsigned range=param(fg,4),start=(range>>16)&255,end=start+(range&255);
    if(!start||end>128||end<=start)return 0;
    hw.group=fg;
    if(!verb(fg,0x70500,0))return 0;
    settle(1000);
    for(unsigned i=0;i<128;i++)widget[i]=(Widget){.type=15};
    route[OUT]=(Path){0};route[IN]=(Path){0};
    for(unsigned id=start;id<end;id++){
        unsigned c=param(id,9),type=(c>>20)&15;
        if(!c||type>4||(c&0x200))continue; /* no digital routes */
        Widget *w=widget+id;
        w->type=type;w->cap=c;
        if(type==4)w->pincap=param(id,12);
        if(((c&0x100)||type==1||(type==4&&(w->pincap&0x10)))&&
           !connections(id,w))w->count=0;
    }
    unsigned budget=2048;
    for(unsigned id=start;id<end;id++){
        Widget *w=widget+id;
        unsigned dir;
        if(w->type==4&&(w->pincap&0x10))dir=OUT;
        else if(w->type==1&&(w->cap&1))dir=IN;
        else continue;
        Path p={0};
        if(!walk(&p,id,dir,&budget))continue;
        unsigned pin=dir==OUT?id:p.node[p.count-1];
        unsigned def=query(pin,0xf1c00),dev=(def>>20)&15;
        if((def>>30)==1)continue; /* disconnected */
        p.rank=dir==OUT?(dev==1?4:dev==0?3:dev==2?2:1):(dev==10?4:dev==8?3:1);
        if(p.rank>route[dir].rank)route[dir]=p;
    }
    return route[OUT].count>0;
}
static int h_codec(void){
    unsigned groups=param(0,4),first=(groups>>16)&255,last=first+(groups&255);
    if(!first||last>128||last-first>16)return 0;
    for(unsigned i=first;i<last;i++)if((param(i,5)&255)==1&&h_widgets(i))return 1;
    return 0;
}
static int h_amp(unsigned id,unsigned index,int output){
    unsigned src=(widget[id].cap&8)?id:hw.group;
    unsigned gain=param(src,output?0x12:0x0d);
    unsigned zero=gain&127,steps=(gain>>8)&127;
    if(zero>steps)zero=steps;
    /* Device capability offset is the gain step nearest zero dB. */
    return verb(id,0x30000|(output?0xb000:0x7000)|(index<<8)|zero,0);
}
static int h_bind(unsigned dir,int enable){
    Path *p=&route[dir];if(!p->count)return 0;
    unsigned pin=p->node[dir==OUT?0:p->count-1],converter=p->node[dir==OUT?p->count-1:0];
    if(!enable){
        int detached=verb(converter,0x70600,0);
        verb(pin,0x70700,0);return detached;
    }
    for(unsigned i=0;i<p->count;i++){
        unsigned id=p->node[i],idx=p->choice[i];Widget *w=widget+id;
        if((w->cap&0x400)&&!verb(id,0x70500,0))return 0;
        if(w->count>1&&w->type!=2&&!verb(id,0x70100|idx,0))return 0;
        if((w->cap&2)&&!h_amp(id,idx,0))return 0;
        if((w->cap&4)&&!h_amp(id,0,1))return 0;
    }
    unsigned caps=widget[pin].pincap;
    unsigned ctl=dir==OUT?(0x40|((caps&8)?0x80:0)):(0x20|((caps&0x1000)?4:0));
    if((caps&0x10000)&&!verb(pin,0x70c02,0))return 0;
    return verb(pin,0x70700|ctl,0)&&verb(converter,0x20011,0)&&
           verb(converter,0x70600|((dir+1)<<4),0);
}
static int h_halt(unsigned dir){
    unsigned r=hw.s[dir].descriptor;if(!r)return 1;
    /* The running stream must stop with its old tag still selected. */
    mwrite32(r,mread32(r)&0x00fffffdu);return h_wait(r,2,0);
}
static int h_prepare(unsigned dir){
    unsigned r=hw.s[dir].descriptor;
    if(!r||!h_halt(dir))return 0;
    mwrite32(r,1);if(!h_wait(r,1,1))return 0;
    mwrite32(r,0);if(!h_wait(r,1,0))return 0;
    mwrite8(r+3,0x1c);
    mwrite32(r+8,H_SLOTS*BLOCK);
    mwrite16(r+12,H_SLOTS-1);
    mwrite16(r+18,0x11);
    mwrite32(r+24,(uint32_t)(uintptr_t)ring.h[dir]);mwrite32(r+28,0);
    mwrite32(r,(dir+1)<<20);
    return h_bind(dir,1);
}
static int h_init(void){
    uint16_t gcap=mread16(0);
    unsigned ins=(gcap>>8)&15,outs=gcap>>12;
    if(!outs||gcap==65535)return 0;
    mwrite32(0x20,0);
    mwrite32(8,0);if(!h_wait(8,1,0))return 0;
    settle(200);
    mwrite32(8,1);if(!h_wait(8,1,1))return 0;
    settle(1500);
    mwrite32(0x20,0);mwrite8(0x4c,0);mwrite8(0x5c,0);
    unsigned present=mread16(0x0e)&0x7fff;
    for(unsigned i=0;i<15;i++)if(present&(1u<<i)){
        hw.codec=i;
        if(!h_codec())continue;
        hw.s[OUT].descriptor=0x80+32*ins;
        hw.capture_possible=ins&&route[IN].count;
        if(ins)hw.s[IN].descriptor=0x80;
        descriptors();
        return h_prepare(OUT);
    }
    return 0;
}
static void h_stop(void){
    h_halt(OUT);h_halt(IN);
    if(hw.s[IN].started)h_bind(IN,0);
    if(hw.s[OUT].descriptor)h_bind(OUT,0);
}
static int h_run(unsigned dir){
    unsigned r=hw.s[dir].descriptor;
    mwrite32(r,((dir+1)<<20)|2);
    return h_wait(r,2,2);
}
static int h_position(unsigned dir){
    unsigned r=hw.s[dir].descriptor;
    unsigned status=mread8(r+3);
    if(status&0x18)return -1;
    if(status&4)mwrite8(r+3,4);
    unsigned pos=mread32(r+4);
    if(pos>H_SLOTS*BLOCK)return -1;
    return (int)(pos/FRAME_BYTES%hw.size);
}
