/* End-to-end native Ethernet test driver. This translation unit uses SysV,
   the adapter and the guest IPv4 stack use Microsoft's x64 calling convention. */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include <unistd.h>
#if defined(NIC13_SANITIZE)
#define CALL13
#else
#define CALL13 __attribute__((ms_abi))
#endif
extern CALL13 int net13_start(void),net13_state(void),net13_dial(const char *,unsigned);
extern CALL13 void net13_stop(void),net13_close(void),net13_tick(uint64_t),net13_info(void);
extern CALL13 int net13_send(const unsigned char *,unsigned),net13_recv(unsigned char *,unsigned);
extern CALL13 const char *net13_status(void);
extern CALL13 int nic13_send(const unsigned char *,unsigned),nic13_recv(unsigned char *,unsigned);
CALL13 void print(const char *s){fputs(s,stderr);}
CALL13 void print_num(uint64_t n){fprintf(stderr,"%llu",(unsigned long long)n);}
volatile uint64_t timer_ticks;
static void tick(void){net13_tick(++timer_ticks);usleep(200);}
static void check(int ok){
    if(!ok){net13_info();fprintf(stderr,"state %d at tick %llu\n",net13_state(),(unsigned long long)timer_ticks);abort();}
}
static void transfer(const char *host,unsigned port,unsigned total,unsigned reply,int wait_eof){
    check(net13_dial(host,port));
    for(unsigned i=0;i<2000&&net13_state()==1;i++)tick();
    check(net13_state()==2);
    unsigned sent=0,read=0;
    unsigned char data[4096];
    while(sent<total){
        unsigned n=total-sent;
        if(n>sizeof data)n=sizeof data;
        for(unsigned k=0;k<n;k++)data[k]=(unsigned char)((sent+k)*37u+53u);
        int res=net13_send(data,n);check(res>=0);sent+=res;
        tick();check(net13_state()>=2&&timer_ticks<8000);
    }
    /* Backpressure tests. Hold a full receive queue for a few polls, then
       consume partial chunks with an odd size. */
    for(unsigned i=0;i<80;i++)tick();
    while(read<reply){
        int res=net13_recv(data,717);
        check(res>=0);
        for(int k=0;k<res;k++)check(data[k]==(unsigned char)((read+k)*17u+147u));
        read+=res;tick();
        check(net13_state()>=2&&timer_ticks<8000);
    }
    check(read==reply);
    if(wait_eof){
        for(unsigned i=0;i<1000&&net13_state()==2;i++)tick();
        check(net13_state()==3&&net13_recv(data,1)==-1);
    }
    net13_close();
    for(unsigned i=0;i<6;i++)tick();
    check(net13_state()==0);
    check(strcmp(net13_status(),"Network ready")==0);
}
int main(void){
    check(net13_start());
    check(nic13_send(NULL,1)<0);
    unsigned char f[1520]={0};
    check(nic13_send(f,13)<0&&nic13_send(f,1519)<0);
    const unsigned char mac[]={2,0x4d,0x43,0x38,0x13,1};
    memcpy(f+6,mac,6);
    f[12]=8;f[13]=6;
    check(nic13_send(f,60)==1&&nic13_recv(f,sizeof f)==0);
    check(net13_dial("192.0.2.48",4020));
    for(unsigned k=0;k<8&&net13_state()==1;k++)tick();
    check(net13_state()==-1);
    printf("PASS malformed frames and unsupported destination port\n");
    transfer("TEST.example",80,130037,220191,1);
    printf("PASS configured DNS, ARP, TCP, 130037 outgoing and 220191 incoming bytes, window reopening and server FIN\n");
    transfer("192.168.23.9",443,32971,751,0);
    printf("PASS intranet direct address, port 443 stream and client-initiated FIN\n");
    net13_stop();
    check(net13_start());
    transfer("10.0.2.71",80,918,7125,1);
    net13_stop();
    printf("PASS guest adapter restart, on-link ARP and second transfer\n");
}
