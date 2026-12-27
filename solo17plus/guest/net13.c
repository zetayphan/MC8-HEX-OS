/* MC-8 R13 browser transport. Single nonblocking IPv4 client, one owner
   in the desktop loop. No network activity before an explicit request.
   All packet decoders use wire lengths and unaligned network byte order. */
#include "net13.h"

typedef uint8_t Byte;
typedef uint32_t IP;
extern void print(const char *);
extern void print_num(uint64_t);
#define MSS 1200u
#define CAP 32768u
#define IDX(seq) ((seq)&(CAP-1u))
#define ETH 14u
#define FIN 1u
#define SYN 2u
#define RST 4u
#define PSH 8u
#define ACK 16u
enum stage { IDLE, ARP_DNS, DNS, ARP_TCP, OPENING, OPEN, CLOSING, ERROR };
static struct {IP local,mask,router,resolver;} cfg={0x0a00020f,0xffffff00,0x0a000202,0x0a000203};
static struct {
    Byte mac[6];unsigned up;
    uint64_t now,sent,received,ignored,retries;
    unsigned ipid,rng;
} link;
static struct {
    enum stage stage;
    char name[254];Byte mac[6];
    IP remote,hop;
    unsigned localport,port,queryid,aliases,bounces,backoff,ack_pending;
    uint64_t since,progress,idle;
    uint32_t first,una,sent,end,read,next,fin;
    unsigned mss,window,fin_pending,eof,fin_sent,fin_acked;
} c;
static Byte rx[CAP],arrived[CAP],tx[CAP],input[1518],output[1518];
static const char *status="Network off";
static int equal(const Byte *a,const Byte *b,unsigned n){
    while(n--)if(*a++!=*b++)return 0;
    return 1;
}
static void copy(Byte *a,const Byte *b,unsigned n){while(n--)*a++=*b++;}
static unsigned be16(const Byte *p){return 256u*p[0]+p[1];}
static uint32_t be32(const Byte *p){return (be16(p)<<16)|be16(p+2);}
static void put16(Byte *p,unsigned v){p[0]=(Byte)(v>>8);p[1]=(Byte)v;}
static void put32(Byte *p,uint32_t v){put16(p,v>>16);put16(p+2,v);}
static unsigned checksum(const Byte *p,unsigned n,unsigned sum){
    for(;n>=2;n-=2,p+=2)sum+=be16(p);
    if(n)sum+=*p<<8;
    while(sum>>16)sum=(sum&0xffff)+(sum>>16);
    return (uint16_t)~sum;
}
static unsigned pseudo(IP from,IP to,unsigned proto,unsigned length){
    return (from>>16)+(from&0xffff)+(to>>16)+(to&0xffff)+proto+length;
}
/* Sequence and UDP transaction diversity. Never used as a TLS RNG. */
static unsigned nonce(void){
    unsigned low,high,feature,d;
    __asm__ volatile("cpuid":"=a"(low),"=b"(high),"=c"(feature),"=d"(d):"a"(1),"c"(0));
    if(feature&(1u<<30)){
        unsigned ok;
        __asm__ volatile("rdrand %0; setc %b1":"=r"(low),"=&q"(ok)::"cc");
        if(ok&1)return low;
    }
    __asm__ volatile("rdtsc":"=a"(low),"=d"(high));
    unsigned v=link.rng^high^low^be32(link.mac+2)^0x1847cae3u;
    v^=v<<13;v^=v>>17;v^=v<<5;
    return link.rng=v;
}
static int address(const char *s,IP *v){
    if(!s)return 0;
    IP ip=0;
    for(unsigned part=0;part<4;part++){
        unsigned n=0,k=0;
        if(*s=='0'&&s[1]>='0'&&s[1]<='9')return 0;
        while(*s>='0'&&*s<='9'){
            if(++k>3)return 0;
            n=n*10+(*s++-'0');
        }
        if(!k||n>255||(part<3?*s++!='.':*s!=0))return 0;
        ip=(ip<<8)|n;
    }
    *v=ip;return 1;
}
static int unicast(IP ip){return (ip>>24)&&ip<0xe0000000u&&(ip>>24)!=127;}
static int host_on(IP a,IP mask){return unicast(a)&&(a&~mask)&&(a&~mask)!=~mask;}
static int nearby(IP a){return !((cfg.local^a)&cfg.mask);}
static int target(IP a){return a!=cfg.local&&(nearby(a)?host_on(a,cfg.mask):unicast(a));}
static int fail(const char *reason){status=reason;c.stage=ERROR;return 0;}
static int wire(unsigned length){
    while(length<60)output[length++]=0;
    int result=nic13_send(output,length);
    if(result<0)return fail("Network transmit failed");
    if(result)link.sent++;
    return result!=0;
}
static Byte *ether(const Byte *dest,unsigned type){
    copy(output,dest,6);copy(output+6,link.mac,6);put16(output+12,type);
    return output+ETH;
}
static int arp(unsigned op,const Byte *dest,IP peer){
    static const Byte broadcast[6]={255,255,255,255,255,255},empty[6]={0};
    Byte *a=ether(op==1?broadcast:dest,0x806);
    put16(a,1);put16(a+2,0x800);a[4]=6;a[5]=4;put16(a+6,op);
    copy(a+8,link.mac,6);put32(a+14,cfg.local);
    copy(a+18,op==1?empty:dest,6);put32(a+24,peer);
    return wire(ETH+28);
}
static Byte *ipv4(IP dst,unsigned proto,unsigned len){
    Byte *ip=ether(c.mac,0x800);
    ip[0]=0x45;ip[1]=0;put16(ip+2,20+len);put16(ip+4,++link.ipid);
    put16(ip+6,0x4000);ip[8]=64;ip[9]=proto;
    put16(ip+10,0);put32(ip+12,cfg.local);put32(ip+16,dst);
    put16(ip+10,checksum(ip,20,0));
    return ip+20;
}
static void phase(enum stage next,const char *label){
    c.stage=next;status=label;c.bounces=0;c.backoff=100;
    c.since=c.progress=c.idle=link.now;
}
static void route(IP dest,int resolve){
    c.hop=nearby(dest)?dest:cfg.router;
    if(!resolve)c.remote=dest;
    phase(resolve?ARP_DNS:ARP_TCP,"Resolving Ethernet next hop");
}

#include "net13_dns.inc"
#include "net13_tcp.inc"

static int receive(unsigned n){
    if(n<ETH||n>1514)return 0;
    const Byte *p=input+ETH;
    n-=ETH;
    if(be16(input+12)==0x806){
        if(n<28||be32(p)!=0x00010800||be16(p+4)!=0x0604||be32(p+24)!=cfg.local||
           (p[8]&1)||!equal(p+8,input+6,6)||!target(be32(p+14)))return 0;
        if(be16(p+6)==1)return arp(2,p+8,be32(p+14));
        if(be16(p+6)!=2||!equal(p+18,link.mac,6)||be32(p+14)!=c.hop||
           (c.stage!=ARP_DNS&&c.stage!=ARP_TCP))return 0;
        copy(c.mac,p+8,6);
        if(c.stage==ARP_DNS)phase(DNS,"Resolving DNS A record");
        else phase(OPENING,"TCP connecting");
        return 1;
    }
    if(be16(input+12)!=0x800||!equal(input,link.mac,6)||n<20||p[0]>>4!=4)return 0;
    unsigned h=(p[0]&15)*4,len=be16(p+2);
    if(h<20||h>len||len>n||!p[8]||(be16(p+6)&0xbfff)||
       be32(p+16)!=cfg.local||checksum(p,h,0))return 0;
    IP source=be32(p+12);
    const Byte *payload=p+h;len-=h;
    if(p[9]==17&&source==cfg.resolver&&c.stage==DNS)return dns_reply(payload,len);
    if(p[9]==6&&source==c.remote&&c.stage>=OPENING&&c.stage<=CLOSING)
        return tcp_reply(payload,len);
    return 0;
}
void net13_tick(uint64_t now){
    link.now=now;
    if(!link.up)return;
    for(unsigned i=0;i<80;i++){
        int n=nic13_recv(input,sizeof input);
        if(n<0){net13_stop();fail("Network receive failed");return;}
        if(!n)break;
        link.received++;if(!receive((unsigned)n))link.ignored++;
    }
    if(c.stage==OPEN||c.stage==CLOSING){tcp_pump();return;}
    if(c.stage==IDLE||c.stage==ERROR)return;
    if(now-c.progress>=1500||(c.bounces>=5&&now-c.since>=c.backoff)){
        fail(c.stage==DNS?"DNS timeout":c.stage==OPENING?"TCP connection timeout":"ARP timeout");
        return;
    }
    if(c.bounces&&now-c.since<c.backoff)return;
    int ok=c.stage==DNS?dns_query():c.stage==OPENING?tcp_packet(c.first,SYN,0):arp(1,0,c.hop);
    if(ok){
        if(c.bounces++){link.retries++;if(c.backoff<400)c.backoff*=2;}
        c.since=now;
    }
}
int net13_start(void){
#ifdef MC8_SOLO13
    extern unsigned vm_policy19(unsigned) __attribute__((weak));
    if(vm_policy19&&(vm_policy19(99)&2))return fail("Network paused in Security Center");
#endif
    if(link.up)return 1;
    if(!nic13_start(link.mac))return fail("Network adapter unavailable");
    link.up=1;
    phase(IDLE,"Network ready");
    return 1;
}
void net13_close(void){
    if(c.stage==CLOSING)return;
    if(link.up&&c.stage==OPEN){
        if(c.sent==c.end&&c.read==c.next){
            phase(CLOSING,"Closing connection");
            tcp_pump();
            return;
        }
        tcp_packet(c.sent,RST|ACK,0);
    }else if(link.up&&c.stage==OPENING&&c.bounces)tcp_packet(c.first+1,RST,0);
    phase(IDLE,link.up?"Network ready":"Network off");
}
void net13_stop(void){
    if(link.up){net13_close();nic13_stop();}
    link.up=0;phase(IDLE,"Network off");
}
int net13_config(const char *ip,const char *mask,const char *gw,const char *dns){
    IP a,m,r,d;
    if(!address(ip,&a)||!address(mask,&m)||!address(gw,&r)||!address(dns,&d))return 0;
    if(!m||(~m&(~m+1u))||!host_on(a,m)||!host_on(r,m)||a==r||((a^r)&m)||
       !unicast(d)||a==d||(!((a^d)&m)&&!host_on(d,m)))return 0;
    net13_close();cfg.local=a;cfg.mask=m;cfg.router=r;cfg.resolver=d;
    phase(IDLE,link.up?"Network ready":"Network off");return 1;
}
int net13_dial(const char *name,unsigned port){
    net13_close();
    if(!name||!*name||!port||port>65535)return fail("Invalid network destination");
    if(!net13_start())return 0;
    unsigned prior=c.localport;
    c=(__typeof__(c)){0};
    for(unsigned i=0;i<CAP;i++)arrived[i]=0;
    c.port=port;c.localport=49152+(nonce()&16383);
    if(c.localport==prior)c.localport=49152+((prior+1)&16383);
    c.first=nonce();c.queryid=nonce()&65535;
    IP ip;
    if(address(name,&ip)){
        if(!target(ip))return fail("Invalid IPv4 destination");
        route(ip,0);
    }else{
        if(!dns_name(name))return fail("Invalid DNS hostname");
        route(cfg.resolver,1);
    }
    return 1;
}
int net13_state(void){
    if(c.stage==ERROR)return -1;
    if(c.stage==IDLE||c.stage==CLOSING)return 0;
    if(c.stage!=OPEN)return 1;
    return c.eof&&c.read==c.next?3:2;
}
const char *net13_status(void){return status;}
static void display_ip(IP ip){
    for(unsigned i=0;i<4;i++){
        if(i)print(".");
        print_num((ip>>(24-i*8))&255);
    }
}
void net13_info(void){
    print("Network / ");print(status);print("\nIPv4 ");display_ip(cfg.local);
    print("  mask ");display_ip(cfg.mask);
    print("\nGateway ");display_ip(cfg.router);print("  DNS ");display_ip(cfg.resolver);
    if(link.up){
        print("\nEthernet ");
        for(unsigned k=0;k<6;k++){
            const char *hex="0123456789abcdef";
            char v[3]={hex[link.mac[k]>>4],hex[link.mac[k]&15],0};
            if(k)print(":");
            print(v);
        }
    }
    if(c.remote){print("\nLast peer ");display_ip(c.remote);print("  port ");print_num(c.port);}
    print("\nTX ");print_num(link.sent);print("  RX ");print_num(link.received);
    print("  ignored ");print_num(link.ignored);print("  retries ");print_num(link.retries);print("\n");
}
uint64_t net_metric17(unsigned n){
    switch(n){
    case 0:return link.up;
    case 1:return link.sent;
    case 2:return link.received;
    case 3:return link.ignored;
    case 4:return link.retries;
    case 5:return cfg.local;
    case 6:return cfg.router;
    case 7:return cfg.resolver;
    default:return 0;
    }
}
