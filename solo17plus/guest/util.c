#include <stddef.h>
/* GCC may lower aggregate assignments to these freestanding primitives. */
void *memcpy(void *out,const void *in,size_t n){
    unsigned char *d=out;const unsigned char *s=in;
    while(n--)*d++=*s++;
    return out;
}
void *memset(void *out,int c,size_t n){
    unsigned char *p=out;
    while(n--)*p++=(unsigned char)c;
    return out;
}
