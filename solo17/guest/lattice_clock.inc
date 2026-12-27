/* The optional RTC adapter returns UTC milliseconds. Missing or invalid clocks
 * are represented by an empty ISO string and a zero numeric timestamp. */
extern uint64_t mc8_utc_ms(void) __attribute__((visibility("hidden")));
static uint64_t lab_ms(void){
    uint64_t ms=mc8_utc_ms?mc8_utc_ms():0;
    return ms<253402300800000ull?ms:0;
}
static void lab_iso(char *out,uint64_t ms){
    if(!ms||ms>=253402300800000ull){*out=0;return;}
    unsigned days=ms/86400000,y=1970,m=1;
    unsigned months[]={31,28,31,30,31,30,31,31,30,31,30,31};
    for(;;y++){
        unsigned leap=y%4==0&&(y%100!=0||y%400==0);
        if(days<365+leap){months[1]+=leap;break;}
        days-=365+leap;
    }
    while(days>=months[m-1]){days-=months[m-1];m++;}
    unsigned fields[]={y,m,days+1,ms/3600000%24,ms/60000%60,ms/1000%60,ms%1000};
    for(unsigned i=0;i<7;i++){
        for(unsigned d=i==0?1000:i==6?100:10;d;d/=10)*out++='0'+fields[i]/d%10;
        *out++="--T::.Z"[i];
    }
    *out=0;
}
