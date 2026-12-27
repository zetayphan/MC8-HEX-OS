/* MC-8 R13 Solo user-mode virtual Ethernet adapter.
   One guest-owned connection on a private link. Host networking uses only
   nonblocking sockets. All DNS parsing, HTTP and TLS remain in the guest. */
#include "net13.h"
#include "nic13_win.inc"
extern volatile uint64_t timer_ticks;
enum { M13=1200, Q13=16384, DNS13=0x0a000203u };
enum { FIN13=1,SYN13=2,RST13=4,PSH13=8,ACK13=16 };
enum { CLOSED13,CONNECT13,SYNACK13,OPEN13,FINWAIT13,RESET13 };
typedef struct {
    Word13 guest,remote,source,dest;
} Four13;
typedef struct {
    N13Socket fd;
    Four13 flow;
    Word13 incoming,initial,base,window,mss;
    unsigned phase,dirty,eof,synsent,peerclosed,finack;
    uint64_t last,progress;
    unsigned txhead,txlen,rxlen,flight;
    Byte13 tx[Q13],rx[Q13];
} Tcp13;
typedef struct {
    N13Socket fd;
    Four13 flow;
    unsigned pending,len;
    uint64_t started;
    Byte13 query[512],answer[1472];
} Dns13;
static Tcp13 tcp13;
static Dns13 dns13;
static struct {
    unsigned running,arp,ipid,serial,dnsIndex;
    uint64_t startup[64];
    uint64_t params[2048];
    Byte13 arpreply[60];
} nic13;
static const Byte13 guest13[6]={0x02,0x4d,0x43,0x38,0x13,0x01};
static const Byte13 gateway13[6]={0x02,0x4d,0x43,0x38,0x13,0x02};
static void copy13(Byte13 *out,const Byte13 *in,unsigned n){
    /* Also permits compacting a buffer toward its beginning. */
    for(unsigned i=0;i<n;i++)out[i]=in[i];
}
static int eq13(const Byte13 *a,const Byte13 *b,unsigned n){
    for(unsigned i=0;i<n;i++)if(a[i]!=b[i])return 0;
    return 1;
}
static unsigned word13(const Byte13 *p){return (p[0]<<8)|p[1];}
static Word13 dword13(const Byte13 *p){return ((Word13)word13(p)<<16)|word13(p+2);}
static void put16(Byte13 *p,Word13 v){p[0]=v>>8;p[1]=v;}
static void put32(Byte13 *p,Word13 v){put16(p,v>>16);put16(p+2,v);}
static Word13 sum13(const Byte13 *p,unsigned n){
    Word13 sum=0;
    for(;n>1;n-=2,p+=2)sum+=word13(p);
    if(n)sum+=(unsigned)*p<<8;
    return sum;
}
static unsigned check13(Word13 sum){
    while(sum>>16)sum=(sum&65535)+(sum>>16);
    return 65535-sum;
}
static unsigned transport13(const Byte13 *ip,const Byte13 *p,unsigned n){
    return check13(sum13(ip+12,8)+ip[9]+n+sum13(p,n));
}
static int same13(Four13 a,Four13 b){
    return a.guest==b.guest&&a.remote==b.remote&&a.source==b.source&&a.dest==b.dest;
}
static int remote13(Word13 ip){
    unsigned first=ip>>24;
    return first&&first!=127&&first<224&&(ip>>16)!=0xa9feu;
}
static int parse_dns13(const Byte13 *p,Word13 *out){
    unsigned next=0;
    Word13 value=0;
    for(unsigned j=0;j<4;j++){
        unsigned begin=next,part=0;
        while(next<16&&p[next]>='0'&&p[next]<='9'){
            part=10*part+p[next++]-'0';
            if(part>255||next-begin>3)return 0;
        }
        if(next==begin||next>=16||p[next++]!=(j==3?0:'.'))return 0;
        value=(value<<8)|part;
    }
    /* A local DNS proxy is permitted only when configured by Windows. */
    if(!value||value>>24>=224)return 0;
    *out=value;return 1;
}
static Word13 resolver13(void){
    Word13 length=sizeof nic13.params,servers[16],count=0;
    if(GetNetworkParams(nic13.params,&length)!=0)return 0;
    N13Params *params=(void *)nic13.params;
    uintptr_t start=(uintptr_t)params;
    N13Dns *p=&params->first;
    for(unsigned i=0;p&&i<16;i++,p=p->next){
        uintptr_t at=(uintptr_t)p;
        if(at<start||at-start>sizeof nic13.params-sizeof *p||at%_Alignof(N13Dns))break;
        if(parse_dns13(p->addr,&servers[count]))count++;
    }
    if(!count)return 0;
    return servers[nic13.dnsIndex++%count];
}
static void release13(N13Socket *s){
    if(*s!=N13BAD)closesocket(*s);
    *s=N13BAD;
}
static void end13(unsigned phase){
    release13(&tcp13.fd);
    tcp13.phase=phase;
}
static int socket13(N13Socket *fd,Word13 ip,Word13 port,int udp){
    N13Addr address={.family=2};
    Word13 on=1;
    put32(address.addr,ip);put16(address.port,port);
    /* WSA_FLAG_NO_HANDLE_INHERIT. No raw sockets or inbound listeners. */
    *fd=WSASocketW(2,udp?2:1,udp?17:6,0,0,0x80);
    if(*fd==N13BAD)return -1;
    if(!ioctlsocket(*fd,N13NONBLOCK,&on)){
        if(!WSAConnect(*fd,&address,sizeof address,0,0,0,0))return 1;
        if(!udp&&WSAGetLastError()==N13WOULD)return 0;
    }
    release13(fd);return -1;
}
/* Returns bytes, -1 would block, -2 failure. A zero receive is EOF. */
static int bytes13(N13Socket fd,Byte13 *p,unsigned n,int writing){
    N13Buf buf={n,p};
    Word13 flags=0,got=0;
    int result=writing?WSASend(fd,&buf,1,&got,0,0,0):WSARecv(fd,&buf,1,&got,&flags,0,0);
    if(result)return WSAGetLastError()==N13WOULD?-1:-2;
    if(got>n||flags)return -2;
    return (int)got;
}
static Byte13 *packet13(Byte13 *out,const Four13 *f,unsigned protocol,unsigned len){
    copy13(out,guest13,6);copy13(out+6,gateway13,6);put16(out+12,0x0800);
    Byte13 *ip=out+14;
    ip[0]=0x45;ip[1]=0;put16(ip+2,20+len);put16(ip+4,++nic13.ipid);
    put16(ip+6,0x4000);ip[8]=64;ip[9]=protocol;put16(ip+10,0);
    put32(ip+12,f->remote);put32(ip+16,f->guest);
    put16(ip+10,check13(sum13(ip,20)));
    put16(ip+20,f->dest);put16(ip+22,f->source);
    return ip+20;
}
static int pad13(Byte13 *p,unsigned n){while(n<60)p[n++]=0;return (int)n;}
static void respond_arp13(const Byte13 *f,unsigned len){
    if(len<42||word13(f+14)!=1||word13(f+16)!=0x0800||
       word13(f+18)!=0x0604||word13(f+20)!=1||!eq13(f+22,guest13,6))return;
    Word13 who=dword13(f+38),from=dword13(f+28);
    if(who==from||!remote13(who))return;
    Byte13 *p=nic13.arpreply;
    copy13(p,guest13,6);copy13(p+6,gateway13,6);copy13(p+12,f+12,8);put16(p+20,2);
    copy13(p+22,gateway13,6);put32(p+28,who);
    copy13(p+32,guest13,6);put32(p+38,from);
    nic13.arp=1;
}
static void query13(Four13 flow,const Byte13 *q,unsigned len){
    if(flow.dest!=53||len<12||len>sizeof dns13.query||q[2]&0xf8||word13(q+4)!=1)return;
    release13(&dns13.fd);
    Word13 host=flow.remote==DNS13?resolver13():flow.remote;
    if(!host||socket13(&dns13.fd,host,53,1)!=1)return;
    dns13.started=timer_ticks;dns13.flow=flow;
    copy13(dns13.query,q,len);dns13.len=len;dns13.pending=1;
}
static int dnsreply13(Byte13 *out){
    Dns13 *u=&dns13;
    if(u->fd==N13BAD)return 0;
    if(timer_ticks-u->started>1000){release13(&u->fd);return 0;}
    if(u->pending){
        int n=bytes13(u->fd,u->query,u->len,1);
        if(n==-1)return 0;
        if(n!=(int)u->len){release13(&u->fd);return 0;}
        u->pending=0;
    }
    int n=bytes13(u->fd,u->answer,sizeof u->answer,0);
    if(n==-1)return 0;
    if(n<0){release13(&u->fd);return 0;}
    if(n<12||word13(u->answer)!=word13(u->query)||!(u->answer[2]&128))return 0;
    release13(&u->fd);
    Byte13 *p=packet13(out,&u->flow,17,8+n);
    put16(p+4,8+n);put16(p+6,0);copy13(p+8,u->answer,n);
    unsigned c=transport13(out+14,p,8+n);
    put16(p+6,c?c:65535);
    return pad13(out,42+n);
}
static unsigned mss13(const Byte13 *p,unsigned head){
    for(unsigned i=20;i<head;){
        unsigned kind=p[i++];
        if(!kind)break;
        if(kind==1)continue;
        if(i>=head||p[i]<2||i+p[i]-1>head)break;
        if(kind==2&&p[i]==4){
            unsigned v=word13(p+i+1);
            return v>=64&&v<M13?v:M13;
        }
        i+=p[i]-1;
    }
    return 536;
}
static void syn13(Four13 f,Word13 seq,unsigned mss,unsigned window){
    Tcp13 *t=&tcp13;
    if(t->phase&&same13(t->flow,f)&&t->initial==seq){
        if(t->phase==SYNACK13)t->synsent=0;
        else if(t->phase==OPEN13)t->dirty=1;
        return;
    }
    end13(CLOSED13);
    release13(&dns13.fd);
    t->flow=f;t->initial=seq;t->incoming=seq+1;
    /* Sequence numbers are confined to this in-process virtual link. */
    t->base=0x13130000u+(++nic13.serial*65537u)+(Word13)timer_ticks;
    t->window=window;t->mss=mss;
    t->txlen=t->txhead=t->rxlen=t->flight=0;
    t->eof=t->dirty=t->synsent=t->peerclosed=t->finack=0;
    t->progress=t->last=timer_ticks;
    if((f.dest!=80&&f.dest!=443)||f.remote==f.guest||!remote13(f.remote)){
        t->phase=RESET13;return;
    }
    int ok=socket13(&t->fd,f.remote,f.dest,0);
    t->phase=ok<0?RESET13:ok?SYNACK13:CONNECT13;
}
static void incoming13(Four13 flow,const Byte13 *tcp,unsigned n){
    if(n<20)return;
    unsigned head=(tcp[12]>>4)*4;
    if(head<20||head>n)return;
    unsigned len=n-head,flags=tcp[13],window=word13(tcp+14);
    Word13 seq=dword13(tcp+4),ack=dword13(tcp+8);
    Tcp13 *t=&tcp13;
    if((flags&(SYN13|ACK13|RST13|FIN13))==SYN13){
        syn13(flow,seq,mss13(tcp,head),window);return;
    }
    if(!t->phase||!same13(t->flow,flow))return;
    if(flags&RST13){end13(CLOSED13);return;}
    if(!(flags&ACK13)||(flags&SYN13)||t->phase==CONNECT13||t->phase==RESET13)return;
    if(t->phase==SYNACK13){
        if(!t->synsent||ack!=t->base+1||seq!=t->incoming)return;
        t->base++;t->phase=OPEN13;t->progress=timer_ticks;
    }
    if(t->phase==FINWAIT13&&ack==t->base+1){t->finack=1;}
    else{
        Word13 delta=ack-t->base;
        if(delta>t->flight){t->dirty=1;return;}
        if(delta){
            t->base+=delta;t->rxlen-=delta;t->flight-=delta;
            copy13(t->rx,t->rx+delta,t->rxlen);
            t->progress=t->last=timer_ticks;
        }
    }
    t->window=window;
    if(!len&&!(flags&FIN13))return;
    t->dirty=1;
    Word13 skip=t->incoming-seq;
    if(skip>len||t->peerclosed)return; /* future or duplicate segment */
    unsigned useful=len-skip;
    if(useful>Q13-t->txlen)return;
    if(t->txhead+t->txlen+useful>Q13){
        copy13(t->tx,t->tx+t->txhead,t->txlen);t->txhead=0;
    }
    copy13(t->tx+t->txhead+t->txlen,tcp+head+skip,useful);
    t->incoming+=useful;t->txlen+=useful;
    if(flags&FIN13){t->incoming++;t->peerclosed=1;}
    t->progress=timer_ticks;
}
static int segment13(Byte13 *out,unsigned flags,unsigned offset,unsigned len){
    Tcp13 *t=&tcp13;
    unsigned head=flags&SYN13?24:20;
    Byte13 *p=packet13(out,&t->flow,6,len+head);
    put32(p+4,t->base+offset);put32(p+8,t->incoming);
    p[12]=head<<2;p[13]=flags;
    put16(p+14,Q13-t->txlen);put32(p+16,0);
    if(head==24){p[20]=2;p[21]=4;put16(p+22,M13);}
    if(len)copy13(p+head,t->rx+offset,len);
    put16(p+16,transport13(out+14,p,len+head));
    t->dirty=0;
    return pad13(out,34+head+len);
}
static int tcpout13(Byte13 *out){
    Tcp13 *t=&tcp13;uint64_t now=timer_ticks;
    if(t->phase==CLOSED13)return 0;
    if(now-t->progress>9000)goto reset;
    if(t->phase==CONNECT13){
        N13Poll p={t->fd,N13WRITE,0};
        int rc=WSAPoll(&p,1,0);
        if(rc<0||(p.revents&7))goto reset;
        if(!rc||!(p.revents&N13WRITE))return 0;
        t->phase=SYNACK13;
    }
    if(t->phase==RESET13)goto reset;
    if(t->phase==SYNACK13){
        if(t->synsent&&now-t->last<50)return 0;
        t->synsent=1;t->last=now;
        return segment13(out,SYN13|ACK13,0,0);
    }
    if(t->txlen){
        int n=bytes13(t->fd,t->tx+t->txhead,t->txlen,1);
        if(n==-2||n==0)goto reset;
        if(n>0){
            t->txlen-=n;t->txhead+=n;t->dirty=1;
            if(!t->txlen)t->txhead=0;
            t->progress=now;
        }
    }
    if(t->phase==FINWAIT13){
        if(t->peerclosed&&t->finack&&!t->txlen){
            end13(CLOSED13);return segment13(out,ACK13,1,0);
        }
        if(!t->finack&&now-t->last>=50){
            t->last=now;return segment13(out,FIN13|ACK13,0,0);
        }
        return t->dirty?segment13(out,ACK13,1,0):0;
    }
    if(t->peerclosed&&!t->txlen){
        /* The browser actively closed after receiving the requested body.
           Detach from any outstanding HTTP keepalive and finish the virtual
           half-close even if the upstream server remains open. */
        t->eof=1;t->rxlen=t->flight;
        release13(&t->fd);
    }
    if(!t->rxlen&&!t->eof&&t->window){
        int n=bytes13(t->fd,t->rx,sizeof t->rx,0);
        if(n==-2)goto reset;
        if(n==0)t->eof=1;
        if(n>0){t->rxlen=n;t->progress=now;}
    }
    if(!t->rxlen&&t->eof&&!t->txlen){
        t->phase=FINWAIT13;t->last=now;
        return segment13(out,FIN13|ACK13,0,0);
    }
    if(t->flight&&now-t->last>=50){
        unsigned length=t->flight<t->mss?t->flight:t->mss;
        t->last=now;return segment13(out,ACK13|PSH13,0,length);
    }
    if(t->flight<t->rxlen&&t->flight<t->window){
        unsigned room=t->window-t->flight,n=t->rxlen-t->flight;
        if(n>room)n=room;
        if(n>t->mss)n=t->mss;
        unsigned start=t->flight;
        if(!start)t->last=now;
        t->flight+=n;
        return segment13(out,ACK13|PSH13,start,n);
    }
    return t->dirty?segment13(out,ACK13,t->flight,0):0;
reset:
    end13(CLOSED13);return segment13(out,ACK13|RST13,t->flight,0);
}
int nic13_start(Byte13 mac[6]){
    if(!mac)return 0;
    if(!nic13.running){
        if(WSAStartup(0x0202,nic13.startup))return 0;
        tcp13.fd=dns13.fd=N13BAD;
        nic13.running=1;nic13.arp=nic13.dnsIndex=0;
    }
    copy13(mac,guest13,6);return 1;
}
void nic13_stop(void){
    if(!nic13.running)return;
    end13(CLOSED13);release13(&dns13.fd);
    WSACleanup();nic13.running=0;
}
int nic13_send(const Byte13 *f,unsigned size){
    if(!nic13.running||!f||size<14||size>1518)return -1;
    if(!eq13(f+6,guest13,6))return 1;
    if(word13(f+12)==0x0806){respond_arp13(f,size);return 1;}
    if(word13(f+12)!=0x0800||!eq13(f,gateway13,6)||size<34)return 1;
    const Byte13 *ip=f+14;
    unsigned bytes=word13(ip+2),head=(ip[0]&15)*4;
    if((ip[0]>>4)!=4||head<20||bytes<head+8||bytes>1500||bytes>size-14||
       (word13(ip+6)&0xbfff)||!ip[8]||check13(sum13(ip,head)))return 1;
    const Byte13 *p=ip+head;
    unsigned len=bytes-head;
    Four13 flow={dword13(ip+12),dword13(ip+16),word13(p),word13(p+2)};
    if(!flow.source||!remote13(flow.guest))return 1;
    if(ip[9]==6){
        if(!transport13(ip,p,len))incoming13(flow,p,len);
    }else if(ip[9]==17&&remote13(flow.remote)&&word13(p+4)==len&&
             (!word13(p+6)||!transport13(ip,p,len)))query13(flow,p+8,len-8);
    return 1;
}
int nic13_recv(Byte13 *out,unsigned capacity){
    if(!nic13.running||!out)return -1;
    Byte13 buf[1514];
    int len=0;
    if(nic13.arp){copy13(buf,nic13.arpreply,60);nic13.arp=0;len=60;}
    if(!len)len=dnsreply13(buf);
    if(!len)len=tcpout13(buf);
    if(len<0||(unsigned)len>capacity)return -1;
    if(len)copy13(out,buf,len);
    return len;
}
