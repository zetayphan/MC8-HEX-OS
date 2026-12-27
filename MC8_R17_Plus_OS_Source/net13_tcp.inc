/* Single client stream. Sequence arithmetic is modulo 2^32. Neither
   the receive window nor the outstanding send queue exceeds 32 KiB. */
static uint32_t ack_number(void){return c.next+c.eof;}
static unsigned window(void){return CAP-(c.next-c.read);}
static int tcp_packet(uint32_t seq,unsigned flags,unsigned count){
    unsigned h=flags&SYN?24:20,len=h+count;
    Byte *p=ipv4(c.remote,6,len);
    put16(p,c.localport);put16(p+2,c.port);put32(p+4,seq);
    put32(p+8,flags&ACK?ack_number():0);p[12]=(Byte)(h<<2);p[13]=(Byte)flags;
    put16(p+14,window());put16(p+16,0);put16(p+18,0);
    if(flags&SYN){p[20]=2;p[21]=4;put16(p+22,MSS);}
    for(unsigned i=0;i<count;i++)p[h+i]=tx[IDX(seq+i)];
    put16(p+16,checksum(p,len,pseudo(cfg.local,c.remote,6,len)));
    int ok=wire(ETH+20+len);
    if(ok&&(flags&ACK))c.ack_pending=0;
    return ok;
}
static void acknowledge(void){
    c.ack_pending=1;
    tcp_packet(c.sent+c.fin_sent,ACK,0);
}
static unsigned peer_mss(const Byte *segment,unsigned h){
    unsigned mss=536;
    for(unsigned i=20;i<h;){
        unsigned option=segment[i++];
        if(!option)break;
        if(option==1)continue;
        if(i>=h)return 0;
        unsigned size=segment[i++];
        if(size<2||size-2>h-i)return 0;
        if(option==2){
            if(size!=4)return 0;
            mss=be16(segment+i);
            if(mss<64)return 0;
        }
        i+=size-2;
    }
    return mss>MSS?MSS:mss;
}
static int tcp_reply(const Byte *p,unsigned len){
    if(len<20||be16(p)!=c.port||be16(p+2)!=c.localport||
       checksum(p,len,pseudo(c.remote,cfg.local,6,len)))return 0;
    unsigned h=(p[12]>>4)*4,flags=p[13];
    if(h<20||h>len)return 0;
    uint32_t seq=be32(p+4),ack=be32(p+8);
    unsigned n=len-h;
    if(c.stage==OPENING){
        if(!c.bounces||!(flags&ACK)||ack!=c.first+1)return 0;
        if(flags&RST)return fail("TCP connection refused");
        if(!(flags&SYN)||(flags&FIN)||n)return 0;
        c.mss=peer_mss(p,h);
        if(!c.mss)return 0;
        c.una=c.sent=c.end=ack;
        c.read=c.next=seq+1;
        c.window=be16(p+14);
        phase(OPEN,"TCP connected");
        acknowledge();return 1;
    }
    if(flags&RST){
        if(seq!=ack_number()){acknowledge();return 0;}
        if(c.stage==CLOSING){phase(IDLE,"Network ready");return 1;}
        if(c.eof)return 1;
        return fail("TCP connection reset");
    }
    if(!(flags&ACK))return 0;
    if(flags&SYN){acknowledge();return 0;}
    uint32_t offset=seq-ack_number();
    if(offset&&offset>=window()&&!(n&&(ack_number()-seq)<=n)){
        acknowledge();return 0;
    }
    uint32_t sent_end=c.sent+c.fin_sent;
    if((int32_t)(ack-sent_end)>0){acknowledge();return 0;}
    if((int32_t)(ack-c.una)>=0){
        c.window=be16(p+14);
        if(ack!=c.una){
            c.progress=c.since=link.now;c.bounces=0;c.backoff=100;
            if(c.fin_sent&&ack==sent_end)c.fin_acked=1;
            c.una=c.fin_acked?c.sent:ack;
        }
    }
    c.idle=link.now;
    if(!n&&!(flags&FIN))return 1;
    if(c.eof){acknowledge();return 1;}
    if((flags&FIN)&&(seq+n-c.next)<window()){
        c.fin=seq+n;c.fin_pending=1;
    }
    /* Keep bytes from reordered segments and acknowledge only the
       consecutive prefix. A duplicated byte cannot replace earlier data. */
    for(unsigned i=0;i<n;i++){
        uint32_t at=seq+i;
        if((at-c.next)>=window()||arrived[IDX(at)])continue;
        arrived[IDX(at)]=1;rx[IDX(at)]=p[h+i];
    }
    while(c.next-c.read<CAP&&arrived[IDX(c.next)]&&(!c.fin_pending||c.fin!=c.next)){
        arrived[IDX(c.next)]=0;c.next++;
    }
    if(c.fin_pending&&c.next==c.fin){
        c.eof=1;if(c.stage==OPEN)status="TCP end of stream";
    }
    if(c.stage==CLOSING)c.read=c.next;
    acknowledge();return 1;
}
static void tcp_pump(void){
    if(c.stage==CLOSING){
        if(c.fin_acked&&c.eof&&!c.ack_pending){phase(IDLE,"Network ready");return;}
        if(link.now-c.idle>500||link.now-c.progress>1000){
            tcp_packet(c.sent+c.fin_sent,RST|ACK,0);phase(IDLE,"Network ready");return;
        }
        if(!c.fin_acked&&(!c.fin_sent||link.now-c.since>=100)){
            if(tcp_packet(c.sent,FIN|ACK,0)){
                if(c.fin_sent)link.retries++;
                c.fin_sent=1;c.since=link.now;
            }
        }else if(c.ack_pending)acknowledge();
        return;
    }
    if(c.ack_pending)acknowledge();
    if(c.stage!=OPEN||c.eof)return;
    if(link.now-c.idle>12000){fail("TCP idle timeout");return;}
    if(c.una==c.end)return;
    unsigned flight=c.sent-c.una;
    /* Bound outstanding data conservatively. Back off on timeout and
       probe a closed window with a single byte until the peer reopens. */
    if(link.now-c.progress>=3000){fail("TCP send timeout");return;}
    if((flight||!c.window)&&link.now-c.since>=c.backoff){
        unsigned n=flight>c.mss?c.mss:flight;
        if(!c.window)n=1;
        if(tcp_packet(c.una,ACK|PSH,n)){
            if(!flight)c.sent++;
            c.since=link.now;c.bounces++;link.retries++;
            if(c.backoff<800)c.backoff*=2;
        }
        return;
    }
    unsigned limit=(c.bounces?1u:4u)*c.mss;
    if(limit>c.window)limit=c.window;
    for(unsigned k=0;k<4&&flight<limit&&c.sent!=c.end;k++){
        unsigned n=c.end-c.sent;
        if(n>c.mss)n=c.mss;
        if(n>limit-flight)n=limit-flight;
        if(!tcp_packet(c.sent,ACK|PSH,n))break;
        if(!flight)c.since=link.now;
        c.sent+=n;flight+=n;
    }
}
int net13_send(const unsigned char *data,unsigned len){
    if(c.stage!=OPEN||c.eof||(!data&&len))return -1;
    unsigned room=CAP-(c.end-c.una);
    if(len>room)len=room;
    if(!len)return 0;
    if(c.end==c.una){c.since=c.progress=link.now;c.bounces=0;c.backoff=100;}
    for(unsigned i=0;i<len;i++)tx[IDX(c.end++)]=data[i];
    tcp_pump();
    return c.stage==ERROR?-1:(int)len;
}
int net13_recv(unsigned char *data,unsigned len){
    if(c.stage!=OPEN||(!data&&len))return -1;
    unsigned have=c.next-c.read;
    if(!have)return c.eof?-1:0;
    if(len>have)len=have;
    for(unsigned i=0;i<len;i++)data[i]=rx[IDX(c.read++)];
    if(len&&!c.eof)c.ack_pending=1;
    return (int)len;
}
