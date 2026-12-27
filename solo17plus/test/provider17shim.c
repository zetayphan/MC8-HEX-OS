/* Microsoft ABI imports used only in the Linux test harness. This fixture
   never opens a socket. It enforces the endpoint and wire policy. */
#include "../common.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define API __attribute__((ms_abi))
static int on(const W *a,const char *b){
    while(*a&&*b&&*a==*b){a++;b++;}
    return !*a&&!*b;
}
static unsigned delivered,disabled,provider;
static const char *mode;
API U GetTickCount(void){return 100;}
API int QueueUserWorkItem(U (API *run)(void*),void *arg,U flags){assert(!flags);run(arg);return 1;}
API H WinHttpOpen(const W *u,U access,const W*p,const W*b,U f){
    assert(access==1&&!p&&!b&&!f&&on(u,"MC8-VXi11/19"));mode=getenv("MC8_OLLAMA_TEST");
    fprintf(stderr,"[Ollama explicit request]\n");
    disabled=delivered=0;
    return mode?(H)1:0;
}
API int WinHttpSetTimeouts(H h,int a,int b,int c,int d){
    assert(h==(H)1&&a>0&&b>0&&c>0&&d>0&&d<=20000);return 1;
}
API H WinHttpConnect(H h,const W*host,W port,U flags){
    provider=on(host,"api.openai.com")?1:on(host,"router.huggingface.co")?2:0;
    assert(h==(H)1&&(provider?port==443:on(host,"127.0.0.1")&&port==11434)&&!flags);
    return (H)2;
}
API H WinHttpOpenRequest(H h,const W*v,const W*p,const W*t,const W*r,const W*const*a,U f){
    assert(h==(H)2&&on(v,"POST")&&!t&&!r&&!a);
    if(provider)assert(f==0x00800000&&on(p,"/v1/chat/completions"));
    else assert(!f&&on(p,"/api/generate"));
    return (H)3;
}
API int WinHttpSetOption(H h,U opt,void*p,U n){
    assert(h==(H)3&&opt==63&&n==4&&*(U*)p==7);disabled=1;return 1;
}
API int WinHttpSendRequest(H h,const W*hdr,U n,void*p,U size,U total,Q context){
    assert(h==(H)3&&disabled&&size==total);
    const char *expected=provider?"Content-Type: application/json\r\nAuthorization: Bearer demo_test_secret\r\n":"Content-Type: application/json\r\n";
    assert(n==strlen(expected)&&on(hdr,expected)&&!strstr(p,"demo_test_secret"));
    assert(strlen(p)==size&&size<1024&&strstr(p,"\"stream\":false"));
    fprintf(stderr,"[Ollama body] %s\n",(char*)p);return 1;
}
API int WinHttpReceiveResponse(H h,void *p){return h==(H)3&&!p;}
API int WinHttpQueryHeaders(H h,U f,const W*n,void*out,U*size,U*i){
    assert(h==(H)3&&f==0x20000013&&!n&&*size==4&&!i);*(U*)out=atoi(mode);return 1;
}
API int WinHttpReadData(H h,void*p,U n,U*got){
    const char *s="{\"model\":\"test\",\"response\":\"Open Paint\\nReply \\u0026 \\\"quoted\\\" text\",\"done\":true}";
    if(provider)s=provider==1?"{\"choices\":[{\"message\":{\"role\":\"assistant\",\"content\":\"OpenAI test reply\"}}]}":"{\"choices\":[{\"message\":{\"role\":\"assistant\",\"content\":\"HF test reply\"}}]}";
    if(provider&&getenv("MC8_PROVIDER_REDACT"))s="{\"choices\":[{\"message\":{\"content\":\"demo_test_secret\"}}]}";
    assert(h==(H)3);U len=strlen(s)-delivered;if(len>8)len=8;
    assert(n>=len);memcpy(p,s+delivered,len);*got=len;delivered+=len;return 1;
}
API int WinHttpCloseHandle(H h){return h!=0;}
