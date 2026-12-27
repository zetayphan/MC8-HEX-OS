/* UDP DNS, one IN A question. Each compressed name has bounded label,
   pointer and output lengths. Only answers for the verified chain count. */
static int lower(int ch){return ch>='A'&&ch<='Z'?ch+'a'-'A':ch;}
static int label_char(unsigned x){
    return (x>='a'&&x<='z')||(x>='0'&&x<='9')||x=='-';
}
static int dns_name(const char *s){
    unsigned len=0,label=0,alpha=0;
    for(;*s;s++){
        unsigned x=lower((Byte)*s);
        if(x=='.'){
            if(!label||c.name[len-1]=='-')return 0;
            if(!s[1])break;
            label=0;
        }else{
            if(!label_char(x)||(!label&&x=='-')||++label>63)return 0;
            if(x<'0'||x>'9')alpha++;
        }
        if(len>=sizeof c.name-1)return 0;
        c.name[len++]=(char)x;
    }
    c.name[len]=0;
    return alpha&&label&&c.name[len-1]!='-';
}
static int dns_query(void){
    unsigned k=0;
    while(c.name[k])k++;
    unsigned len=8+12+k+2+4;
    Byte *udp=ipv4(cfg.resolver,17,len);
    put16(udp,c.localport);put16(udp+2,53);put16(udp+4,len);put16(udp+6,0);
    Byte *d=udp+8;
    put16(d,c.queryid);put16(d+2,0x0100);put16(d+4,1);
    for(unsigned i=6;i<12;i++)d[i]=0;
    unsigned label=12;
    for(unsigned i=0;i<=k;i++){
        if(!c.name[i]||c.name[i]=='.'){
            d[label]=(Byte)(i+12-label);label=i+13;
        }else d[i+13]=(Byte)c.name[i];
    }
    d[label++]=0;put16(d+label,1);put16(d+label+2,1);
    unsigned x=checksum(udp,len,pseudo(cfg.local,cfg.resolver,17,len));
    put16(udp+6,x?x:0xffff);
    return wire(ETH+20+len);
}
static int decode_name(const Byte *d,unsigned size,unsigned *start,char out[254]){
    unsigned i=*start,pos=0,jumps=0,end=0,limit=size;
    while(i<limit){
        unsigned len=d[i++];
        if(!len){
            out[pos]=0;*start=end?end:i;return pos!=0;
        }
        if(len>=192){
            if(i>=limit||++jumps>20)return 0;
            unsigned ptr=((len&63)<<8)|d[i];
            if(ptr<12||ptr>=i-1)return 0;
            if(!end)end=i+1;
            limit=i-1;i=ptr;continue;
        }
        if(len>63||len>limit-i||pos+len+(pos>0)>253)return 0;
        if(pos)out[pos++]='.';
        for(unsigned j=0;j<len;j++){
            unsigned ch=lower(d[i++]);
            if(!label_char(ch)||(ch=='-'&&(!j||j+1==len)))return 0;
            out[pos++]=(char)ch;
        }
    }
    return 0;
}
static int same_name(const char *a,const char *b){
    while(*a&&*a==*b){a++;b++;}
    return *a==*b;
}
static int dns_reply(const Byte *udp,unsigned length){
    if(length<20||be16(udp)!=53||be16(udp+2)!=c.localport||be16(udp+4)!=length)return 0;
    if(be16(udp+6)&&checksum(udp,length,pseudo(cfg.resolver,cfg.local,17,length)))return 0;
    const Byte *d=udp+8;
    unsigned n=length-8,flag=be16(d+2),count=be16(d+6),pos=12;
    if(be16(d)!=c.queryid||(flag&0xf800)!=0x8000||be16(d+4)!=1)return 0;
    char owner[254],alias[254];
    if(!decode_name(d,n,&pos,owner)||!same_name(owner,c.name)||pos+4>n||be32(d+pos)!=0x00010001)return 0;
    if(flag&0x0200)return fail("DNS response truncated");
    if(flag&15)return fail((flag&15)==3?"DNS name not found":"DNS resolver error");
    if(count>80)return fail("Too many DNS records");
    unsigned records=pos+4;
    const char *wanted=c.name;
    for(unsigned depth=0;depth<9;depth++){
        unsigned changed=0;
        pos=records;
        for(unsigned i=0;i<count;i++){
            if(!decode_name(d,n,&pos,owner)||pos+10>n)return 0;
            unsigned type=be16(d+pos),klass=be16(d+pos+2),len=be16(d+pos+8);
            pos+=10;
            if(len>n-pos)return 0;
            if(klass==1&&same_name(owner,wanted)){
                if(type==1&&len==4&&target(be32(d+pos))){
                    route(be32(d+pos),0);return 1;
                }
                if(type==5){
                    unsigned end=pos+len;
                    if(!decode_name(d,n,&pos,alias)||pos!=end||same_name(owner,alias))return 0;
                    wanted=alias;changed=1;break;
                }
            }
            pos+=len;
        }
        if(!changed){
            if(depth&&c.aliases+depth<=8){
                c.aliases+=depth;
                if(!dns_name(alias))return fail("Invalid DNS alias");
                c.queryid=nonce()&65535;
                phase(DNS,"Resolving DNS alias");return 1;
            }
            return fail("DNS has no usable IPv4 address");
        }
    }
    return fail("DNS alias chain too long");
}
