#ifndef NEXUS_ENCODE_INC
#define NEXUS_ENCODE_INC
static int nx_encode(char *out,unsigned cap,unsigned code){
    if(!code||(code>=0xd800&&code<=0xdfff)||code>0x10ffff)return 0;
    unsigned size=1+(code>=128)+(code>=2048)+(code>=65536);
    if(size>=cap)return 0;
    if(size==1)*out=code;
    else{
        unsigned bits=(size-1)*6;
        *out++=(size==2?192:size==3?224:240)|(code>>bits);
        while(bits){bits-=6;*out++=128|((code>>bits)&63);}
    }
    return size;
}
#endif
