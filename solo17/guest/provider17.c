/* Optional Windows loopback client. The job owns its data, issues one POST
   after a separate Send click, and never touches guest files or the screen.
   A blocked server does not hold up the desktop thread or window shutdown. */
#include "../common.h"
extern H WinHttpOpen(const W*,U,const W*,const W*,U);
extern H WinHttpConnect(H,const W*,W,U);
extern H WinHttpOpenRequest(H,const W*,const W*,const W*,const W*,const W*const*,U);
extern int WinHttpSetTimeouts(H,int,int,int,int);
extern int WinHttpSetOption(H,U,void*,U);
extern int WinHttpSendRequest(H,const W*,U,void*,U,U,Q);
extern int WinHttpReceiveResponse(H,void*);
extern int WinHttpQueryHeaders(H,U,const W*,void*,U*,U*);
extern int WinHttpReadData(H,void*,U,U*);
extern int WinHttpCloseHandle(H);
extern int QueueUserWorkItem(U(*)(void*),void*,U);
extern U GetTickCount(void);

static struct {
    unsigned state;
    char request[1024],wire[32769],reply[2800];
    unsigned size;
} vxjob17;
static unsigned add17(char *to,unsigned pos,const char *s){
    while(*s)to[pos++]=*s++;
    to[pos]=0;return pos;
}
static int extract17(unsigned size){
    const char *s=vxjob17.wire;
    unsigned i=0;
    while(i+10<size){
        if(s[i++]!='"')continue;
        const char *k="response\"";
        while(*k&&i<size&&s[i]==*k){k++;i++;}
        if(*k)continue;
        while(i<size&&(s[i]==' '||s[i]=='\n'||s[i]=='\r'||s[i]=='\t'))i++;
        if(i>=size||s[i++]!=':')continue;
        while(i<size&&(s[i]==' '||s[i]=='\n'||s[i]=='\r'||s[i]=='\t'))i++;
        if(i>=size||s[i++]!='"')continue;
        unsigned n=0;
        while(i<size){
            unsigned char c=s[i++];
            if(c=='"'){vxjob17.reply[n]=0;return n!=0;}
            if(c=='\\'){
                if(i>=size)return 0;
                c=s[i++];
                if(c=='n'||c=='r')c='\n';
                else if(c=='u'){
                    unsigned value=0;
                    for(int d=0;d<4;d++){
                        if(i>=size)return 0;
                        unsigned t=s[i++];
                        if(t>='0'&&t<='9')value=value*16+t-'0';
                        else if((t|32)>='a'&&(t|32)<='f')value=value*16+(t|32)-'a'+10;
                        else return 0;
                    }
                    c=value>126?'?':value;
                }else if(c=='t'||c=='b'||c=='f')c=' ';
                else if(c!='"'&&c!='/'&&c!='\\')return 0;
            }
            if(n>=2770){add17(vxjob17.reply,n,"\n[Reply clipped]");return 1;}
            if((c&0xc0)==0x80)continue;
            vxjob17.reply[n++]=c=='\n'||(c>=32&&c<127)?c:'?';
        }
        return 0;
    }
    return 0;
}
static U vx_worker17(void *unused){
    (void)unused;
    const char *error="Ollama did not respond. Check the local server on 127.0.0.1 port 11434, then try again.";
    U begin=GetTickCount(),total=0,code=0,bytes=sizeof code;
    H session=WinHttpOpen(L"MC8-VXi9/17",1,0,0,0),connection=0,request=0;
    if(!session||!WinHttpSetTimeouts(session,1000,1500,2500,20000))goto done;
    connection=WinHttpConnect(session,L"127.0.0.1",11434,0);
    if(!connection)goto done;
    request=WinHttpOpenRequest(connection,L"POST",L"/api/generate",0,0,0,0);
    /* WINHTTP_OPTION_DISABLE_FEATURES. No cookies, redirects or auth. */
    U disable=1u|2u|4u;
    if(!request||!WinHttpSetOption(request,63,&disable,sizeof disable))goto done;
    if(!WinHttpSendRequest(request,L"Content-Type: application/json\r\n",~0u,
            vxjob17.request,vxjob17.size,vxjob17.size,0)||!WinHttpReceiveResponse(request,0))goto done;
    if(!WinHttpQueryHeaders(request,0x20000013,0,&code,&bytes,0))goto done;
    if(code!=200){error=code==404?"Ollama could not find that model. Use an installed local model name.":
        "Ollama returned an error. Check your local model name and server. Redirects are disabled.";goto done;}
    for(;;){
        U got=0;
        if(GetTickCount()-begin>30000)goto done;
        if(total>=32768){error="The Ollama response exceeded 32 KiB. Try a shorter prompt.";goto done;}
        if(!WinHttpReadData(request,vxjob17.wire+total,32768-total,&got)||got>32768-total)goto done;
        if(!got)break;
        total+=got;
    }
    error=extract17(total)?0:"No readable text in the local server reply. Try a shorter question.";
done:
    if(request)WinHttpCloseHandle(request);
    if(connection)WinHttpCloseHandle(connection);
    if(session)WinHttpCloseHandle(session);
    if(error)add17(vxjob17.reply,0,error);
    __atomic_store_n(&vxjob17.state,error?3u:2u,__ATOMIC_RELEASE);
    return 0;
}
int provider_send17(const char *model,const char *prompt){
    if(__atomic_load_n(&vxjob17.state,__ATOMIC_ACQUIRE))return 0;
    if(!*model||!*prompt)return 0;
    char *to=vxjob17.request;
    unsigned n=add17(to,0,"{\"model\":\"");
    for(unsigned j=0;model[j];j++){
        unsigned c=model[j];
        if(j>=72||!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||
                     c=='-'||c=='_'||c=='.'||c==':'))return 0;
        to[n++]=c;
    }
    n=add17(to,n,"\",\"stream\":false,\"options\":{\"num_predict\":160},\"prompt\":\"");
    for(unsigned j=0;prompt[j];j++){
        unsigned c=prompt[j];
        if(j>=240||c<32||c>126)return 0;
        if(c=='"'||c=='\\')to[n++]='\\';
        to[n++]=c;
    }
    vxjob17.size=add17(to,n,"\"}");
    __atomic_store_n(&vxjob17.state,1u,__ATOMIC_RELEASE);
    if(QueueUserWorkItem(vx_worker17,0,0))return 1;
    __atomic_store_n(&vxjob17.state,0u,__ATOMIC_RELEASE);return 0;
}
unsigned provider_read17(char *out){
    unsigned state=__atomic_load_n(&vxjob17.state,__ATOMIC_ACQUIRE);
    if(state<2)return 0;
    add17(out,0,vxjob17.reply);
    __atomic_store_n(&vxjob17.state,0u,__ATOMIC_RELEASE);return state;
}
