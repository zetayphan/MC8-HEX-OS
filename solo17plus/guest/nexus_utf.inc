static unsigned char_next(const char *s,unsigned at){
    if(!s[at])return at;
    do{at++;}while(((uint8_t)s[at]&192)==128);
    return at;
}
static unsigned char_prev(const char *s,unsigned at){
    if(at)do{at--;}while(at&&((uint8_t)s[at]&192)==128);
    return at;
}
static int nx_utf8(const char *s){
    while(*s){
        unsigned c=(uint8_t)*s++;
        if(c<128)continue;
        if(c<194||c>244)return 0;
        unsigned d=(uint8_t)*s;
        if((c==224&&d<160)||(c==237&&d>=160)||(c==240&&d<144)||(c==244&&d>=144))return 0;
        for(unsigned i=0;i<1+(c>=224)+(unsigned)(c>=240);i++)if(((uint8_t)*s++&192)!=128)return 0;
    }
    return 1;
}
static int nx_order(const char *s,const char *t){
    while(*s&&*s==*t){s++;t++;}
    return (uint8_t)*s-(uint8_t)*t;
}
static unsigned nx_chars(const char *s){
    unsigned n=0;for(unsigned i=0;s[i];i=char_next(s,i))n++;
    return n;
}
#include "nexus_encode.inc"
