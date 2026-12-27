/* Optional Windows client with fixed service destinations. The job owns its data, issues one POST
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
    unsigned size,service;
    char key[385];
} vxjob17;
/* Session-only credentials. They never enter ramfiles, console commands,
   chat storage, job output or the request body. The worker owns a private
   copy of the selected credential while a request is running. */
static char keys18[2][385];
static void erase18(void *p,unsigned n){volatile unsigned char *q=p;while(n--)*q++=0;}
void provider_forget18(unsigned service){
    if(service>=1&&service<=2)erase18(keys18[service-1],sizeof keys18[0]);
}
int provider_set18(unsigned service,const char *secret){
    if(service<1||service>2)return 0;
    unsigned n=0;
    while(secret[n]){
        unsigned c=(unsigned char)secret[n++];
        if(n>384||!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||
            c=='_'||c=='-'||c=='.'||c=='+'||c=='/'||c=='='))return 0;
    }
    if(n<8)return 0;
    provider_forget18(service);
    for(unsigned j=0;j<n;j++)keys18[service-1][j]=secret[j];
    return 1;
}
int provider_ready18(unsigned service){
    return !service||(service<3&&keys18[service-1][0]);
}
static int has18(const char *text,const char *needle){
    if(!*needle)return 0;
    for(;*text;text++){
        unsigned i=0;
        while(needle[i]&&text[i]==needle[i])i++;
        if(!needle[i])return 1;
    }
    return 0;
}
int provider_contains18(const char *text){
    return has18(text,keys18[0])||has18(text,keys18[1]);
}
static unsigned add17(char *to,unsigned pos,const char *s){
    while(*s)to[pos++]=*s++;
    to[pos]=0;return pos;
}
static int extract17(unsigned size){
    const char *s=vxjob17.wire;
    unsigned i=0;
    while(i+9<size){
        if(s[i++]!='"')continue;
        const char *k=vxjob17.service?"content\"":"response\"";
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
    unsigned serv=vxjob17.service;
    const W *host=serv==1?L"api.openai.com":serv==2?L"router.huggingface.co":L"127.0.0.1";
    const char *error=serv?"Could not reach the service. Check the Windows network and HTTPS settings.":
        "Ollama did not respond. Check the local server on 127.0.0.1 port 11434, then try again.";
    W hdr[512]={0};unsigned h=0;
    const W *prefix=serv?L"Content-Type: application/json\r\nAuthorization: Bearer ":L"Content-Type: application/json";
    while(*prefix)hdr[h++]=*prefix++;
    if(serv)for(unsigned i=0;vxjob17.key[i];i++)hdr[h++]=(unsigned char)vxjob17.key[i];
    hdr[h++]='\r';hdr[h++]='\n';
    U begin=GetTickCount(),total=0,code=0,bytes=sizeof code;
    H session=WinHttpOpen(L"MC8-VXi11/19",1,0,0,0),connection=0,request=0;
    if(!session||!WinHttpSetTimeouts(session,2000,3000,4500,20000))goto done;
    connection=WinHttpConnect(session,host,serv?443:11434,0);
    if(!connection)goto done;
    request=WinHttpOpenRequest(connection,L"POST",serv?L"/v1/chat/completions":L"/api/generate",0,0,0,serv?0x00800000u:0);
    /* WINHTTP_OPTION_DISABLE_FEATURES. No cookies, redirects or automatic auth. */
    U disable=1u|2u|4u;
    if(!request||!WinHttpSetOption(request,63,&disable,sizeof disable))goto done;
    if(!WinHttpSendRequest(request,hdr,h,vxjob17.request,vxjob17.size,vxjob17.size,0)||
       !WinHttpReceiveResponse(request,0))goto done;
    erase18(hdr,sizeof hdr);
    if(!WinHttpQueryHeaders(request,0x20000013,0,&code,&bytes,0))goto done;
    if(code!=200){
        error=code==401||code==403?"Access denied. Check the key, its permissions and model access in Providers.":
            code==429?"Request limit reached. Check your provider usage or wait before retrying.":
            code==404?(serv?"Model unavailable. Verify your model ID and account access.":"Ollama could not find that model. Use an installed local model name."):
            code==400?"Request rejected. Check your model ID and support for chat completions.":
            "The provider returned an error. Redirects are disabled.";
        goto done;
    }
    for(;;){
        U got=0;
        if(GetTickCount()-begin>30000)goto done;
        if(total>=32768){error="The model response exceeded 32 KiB. Try a shorter prompt.";goto done;}
        if(!WinHttpReadData(request,vxjob17.wire+total,32768-total,&got)||got>32768-total)goto done;
        if(!got)break;
        total+=got;
    }
    error=extract17(total)?0:"No readable text in the server reply. Try a shorter question or a different model.";
    if(!error&&has18(vxjob17.reply,vxjob17.key))error="The response contained a credential and was discarded.";
done:
    if(request)WinHttpCloseHandle(request);
    if(connection)WinHttpCloseHandle(connection);
    if(session)WinHttpCloseHandle(session);
    erase18(vxjob17.key,sizeof vxjob17.key);
    erase18(hdr,sizeof hdr);
    erase18(vxjob17.request,sizeof vxjob17.request);
    erase18(vxjob17.wire,sizeof vxjob17.wire);
    if(error){erase18(vxjob17.reply,sizeof vxjob17.reply);add17(vxjob17.reply,0,error);}
    __atomic_store_n(&vxjob17.state,error?3u:2u,__ATOMIC_RELEASE);
    return 0;
}
int provider_valid18(unsigned service,const char *model){
    if(service>2||!*model||provider_contains18(model)||(!service&&has18(model,"cloud")))return 0;
    for(unsigned j=0;model[j];j++){
        unsigned c=model[j];
        if(j>=95||!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||
                     c=='-'||c=='_'||c=='.'||c==':'||c=='/'))return 0;
    }
    return 1;
}
int provider_send18(unsigned service,const char *model,const char *prompt){
#ifdef MC8_SOLO13
    extern int provider_allowed19(void);
    if(!provider_allowed19())return 0;
#endif
    if(__atomic_load_n(&vxjob17.state,__ATOMIC_ACQUIRE))return 0;
    if(!provider_valid18(service,model)||!provider_ready18(service)||!*prompt||provider_contains18(prompt))return 0;
    char *to=vxjob17.request;
    unsigned n=add17(to,0,"{\"model\":\"");
    n=add17(to,n,model);
    n=add17(to,n,service==1?"\",\"stream\":false,\"max_completion_tokens\":512,\"messages\":[{\"role\":\"user\",\"content\":\"":
        service==2?"\",\"stream\":false,\"max_tokens\":256,\"messages\":[{\"role\":\"user\",\"content\":\"":
        "\",\"stream\":false,\"options\":{\"num_predict\":160},\"prompt\":\"");
    for(unsigned j=0;prompt[j];j++){
        unsigned c=prompt[j];
        if(j>=240||c<32||c>126)return 0;
        if(c=='"'||c=='\\')to[n++]='\\';
        to[n++]=c;
    }
    vxjob17.size=add17(to,n,service?"\"}]}":"\"}");
    vxjob17.service=service;
    if(service)add17(vxjob17.key,0,keys18[service-1]);
    __atomic_store_n(&vxjob17.state,1u,__ATOMIC_RELEASE);
    if(QueueUserWorkItem(vx_worker17,0,0))return 1;
    erase18(vxjob17.key,sizeof vxjob17.key);
    __atomic_store_n(&vxjob17.state,0u,__ATOMIC_RELEASE);return 0;
}
unsigned provider_read17(char *out){
    unsigned state=__atomic_load_n(&vxjob17.state,__ATOMIC_ACQUIRE);
    if(state<2)return 0;
    if(provider_contains18(vxjob17.reply))add17(out,0,"Credential removed.");
    else add17(out,0,vxjob17.reply);
    erase18(vxjob17.reply,sizeof vxjob17.reply);
    __atomic_store_n(&vxjob17.state,0u,__ATOMIC_RELEASE);return state;
}
