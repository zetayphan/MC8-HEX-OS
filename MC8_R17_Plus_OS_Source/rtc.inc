/* VM CMOS calendar, interpreted as UTC. A non-UTC guest RTC has a matching
   time zone offset. Return zero on a torn sample or invalid calendar. */
static unsigned rtc_read(unsigned reg){outb(0x70,reg);return inb(0x71);}
uint64_t mc8_utc_ms(void){
#ifndef MC8_RTC_TEST
    unsigned short cs;__asm__ volatile("mov %%cs,%0":"=r"(cs));
    if(cs&3)return 0; /* Host-linked tests have no port privileges. */
#endif
    static const unsigned char regs[]={9,8,7,4,2,0},months[]={31,28,31,30,31,30,31,31,30,31,30,31};
    for(int tries=0;tries<8;tries++){
        if(rtc_read(10)&128)continue;
        unsigned flag=rtc_read(11),v[6];
        for(int i=0;i<6;i++)v[i]=rtc_read(regs[i]);
        if((rtc_read(10)&128)||rtc_read(0)!=v[5])continue;
        unsigned pm=v[3]&128;v[3]&=127;
        if(!(flag&4))for(int i=0;i<6;i++){
            if((v[i]&15)>9||(v[i]>>4)>9)return 0;
            v[i]=10*(v[i]>>4)+(v[i]&15);
        }
        if(!(flag&2)){
            if(!v[3]||v[3]>12)return 0;
            v[3]=v[3]%12+(pm?12:0);
        }else if(pm)return 0;
        if(v[0]>99||!v[1]||v[1]>12||!v[2]||v[3]>23||v[4]>59||v[5]>59)return 0;
        unsigned leap=!(v[0]%4);
        if(v[2]>months[v[1]-1]+(leap&&v[1]==2))return 0;
        uint64_t days=10957+365*v[0]+(v[0]+3)/4+v[2]-1;
        for(unsigned i=1;i<v[1];i++)days+=months[i-1]+(i==2&&leap);
        return (((days*24+v[3])*60+v[4])*60+v[5])*1000;
    }
    return 0;
}
