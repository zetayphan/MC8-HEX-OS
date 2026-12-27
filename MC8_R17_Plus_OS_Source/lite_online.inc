/* Optional MC-8 COM2 link. Explicit user commands only. Serial responses
   are untrusted text, never source code or window manager commands. */
enum { AUX=0x2f8 };
static struct {
    unsigned ready,request,service,done,sent,len,received;
    uint64_t since;
    char query[240],reply[4096],model[72];
} uplink;
static int aux_word(char *p,const char *text,unsigned cap){
    unsigned n=lx_len(text);if(n>=cap)return -1;
    memcpy(p,text,n+1);return n;
}
static void aux_note(const char *s){aux_word(uplink.reply,s,sizeof uplink.reply);}
static int aux_send(const char *cmd,const char *arg){
    if(!uplink.ready){print("Start tools/online.py on the host and type link on\n");return 1;}
    if(uplink.request){print("Request pending. Use link off to reset\n");return 1;}
    unsigned p=lx_len(cmd),n=lx_len(arg);
    if(!n||n+p+16>=sizeof uplink.query){print("Check request length\n");return 1;}
    for(unsigned i=0;i<n;i++)if(arg[i]<' '||arg[i]>'~')return 1;
    char *q=uplink.query;
    memcpy(q,"MC8/1 ",6);
    unsigned seq=++uplink.sent;
    for(unsigned i=0;i<8;i++)q[6+i]="0123456789ABCDEF"[(seq>>(28-4*i))&15];
    q[14]=' ';memcpy(q+15,cmd,p);q[15+p]=' ';memcpy(q+16+p,arg,n);
    q[16+p+n]='\n';uplink.len=17+p+n;
    uplink.request=1;uplink.done=uplink.received=0;uplink.since=timer_ticks;
    aux_note("Waiting for the host console");
    print("Request queued. Confirm in host terminal. Use reply for result\n");return 1;
}
int lite_io(uint64_t now){APP11_SCOPE(A_LITE,0) 
    if(!uplink.ready||!uplink.request)return 0;
    if(now-uplink.since>=12000){
        uplink.request=0;aux_note("Timed out. Check the host bridge.");return 1;
    }
    for(unsigned j=0;j<128;j++){
        unsigned st=inb(AUX+5);
        if(st==255)break;
        if(uplink.done<uplink.len&&(st&32))outb(AUX,uplink.query[uplink.done++]);
        else if(st&1){
            char c=inb(AUX);
            if(c=='\n'){
                int match=uplink.received>=15;
                for(unsigned i=0;match&&i<15;i++)if(uplink.reply[i]!=uplink.query[i])match=0;
                if(!match){uplink.received=0;continue;}
                unsigned at=0;
                for(unsigned i=15;i<uplink.received;i++)uplink.reply[at++]=uplink.reply[i];
                uplink.reply[at]=0;uplink.request=0;return 1;
            }
            if(c>=32&&c<127&&uplink.received<sizeof uplink.reply-1){
                uplink.reply[uplink.received++]=c;uplink.reply[uplink.received]=0;
            }
        }else break;
    }
    return 0;
}
static int aux_cmd(const char *s){
    const char *a;
    if(str_eq(s,"link on")){
        if(inb(AUX+5)==255){print("COM2 unavailable\n");return 1;}
        outb(AUX+1,0);outb(AUX+3,0x80);outb(AUX,1);outb(AUX+1,0);
        outb(AUX+3,3);outb(AUX+2,7);outb(AUX+4,3);
        uplink.ready=1;uplink.request=0;
        print("COM2 enabled. Host confirmation required for each request\n");
    }else if(str_eq(s,"link off")){
        memset(&uplink,0,sizeof uplink);print("Offline\n");
    }else if(str_eq(s,"reply")){
        print(uplink.request?"Waiting for host":*uplink.reply?uplink.reply:"No response");putc('\n');
    }else if((a=take(s,"browse"))){
        if(ram_path(a)){
            int id=ram_index(a);
            if(id>=0&&!ramfiles[id].binary)a=ramfiles[id].data;
        }
        if(!lx_prefix(a,"https://")&&!lx_prefix(a,"http://"))print("browse URL or bookmark file\n");
        else return aux_send("OPEN",a);
    }else if((a=take(s,"provider"))){
        char service[MC_NAME];unsigned k=0;
        if(lx_arg(&a,service))k=str_eq(service,"openai")?1:str_eq(service,"huggingface")?2:0;
        if(!k||!*a||lx_len(a)>=sizeof uplink.model||lx_contains(a," ")){
            print("provider openai MODEL / provider huggingface MODEL\n");return 1;
        }
        uplink.service=k;memcpy(uplink.model,a,lx_len(a)+1);print("Model selected. API key stays on the host\n");
    }else if((a=take(s,"ask"))){
        if(!uplink.service){print("Choose a provider and model first\n");return 1;}
        char cmd[96];const char *provider=uplink.service==1?"OPENAI ":"HUGGINGFACE ";
        unsigned n=lx_len(provider);memcpy(cmd,provider,n);memcpy(cmd+n,uplink.model,lx_len(uplink.model)+1);
        return aux_send(cmd,a);
    }else if(str_eq(s,"link")||str_eq(s,"browser")){
#ifdef MC8_SOLO13
        print("Use browse URL for the MC-8 browser. Solo has no COM2 bridge.\n");
#else
        print("Host browser and AI use tools/online.py on the host\n"
              "link on / link off / hostbrowse https://example.org\n"
              "bookmark docs.url https://example.org / browse docs.url\n"
              "provider openai MODEL / provider huggingface MODEL\n"
              "ask MESSAGE / reply / use !ai ask hi for local VXi8\n");
#endif
    }else return 0;
    return 1;
}
