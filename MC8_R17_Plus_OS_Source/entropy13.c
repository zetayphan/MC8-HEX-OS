#include <stdint.h>
/* No timer, MAC, boot counter or pseudo-random fallback for TLS secrets. */
int secure_bytes13(unsigned char *dst,unsigned len){
    unsigned a,b,c,d;
    __asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1u),"c"(0u));
    if(!(c&(1u<<30)))return 0;
    while(len){
        unsigned long long sample;unsigned char ok;
        for(unsigned retry=0;retry<16;retry++){
            __asm__ volatile("rdrand %0;setc %1":"=r"(sample),"=qm"(ok)::"cc");
            if(ok)break;
        }
        if(!ok)return 0;
        for(int n=0;n<8&&len;n++,len--){*dst++=(unsigned char)sample;sample>>=8;}
    }
    return 1;
}
