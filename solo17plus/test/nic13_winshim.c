/* POSIX adapter for Linux tests. Unset ports are unavailable. Never contacts
   any address other than 127.0.0.1, including for guest DNS queries. */
#define _GNU_SOURCE
#include "../nic13_win.inc"
#include <errno.h>
#include <poll.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <string.h>
static int wsa_error;
static int translate13(void){
    wsa_error=(errno==EAGAIN||errno==EWOULDBLOCK||errno==EINPROGRESS||errno==EINTR)?N13WOULD:10061;
    return -1;
}
static unsigned number13(const char *key){
    const char *s=getenv(key);
    unsigned v=0;
    if(!s)return 0;
    while(*s){if(*s<'0'||*s>'9')return 0;v=10*v+*s++-'0';if(v>65535)return 0;}
    return v;
}
static unsigned piece13(unsigned n,int udp){
    unsigned size=number13("MC8_TEST_NET_SLICE");
    return !udp&&size&&size<n?size:n;
}
N13API int WSAStartup(uint16_t ver,void *data){(void)data;return ver==0x202?0:10092;}
N13API int WSACleanup(void){return 0;}
N13API int WSAGetLastError(void){return wsa_error;}
N13API N13Socket WSASocketW(int af,int type,int proto,void *info,Word13 g,Word13 flags){
    (void)info;(void)g;(void)flags;
    if(af!=2||!((type==1&&proto==6)||(type==2&&proto==17)))return N13BAD;
    int fd=socket(AF_INET,type|SOCK_CLOEXEC,proto);
    if(fd<0)return N13BAD;
    return fd;
}
N13API int ioctlsocket(N13Socket s,Word13 cmd,Word13 *value){
    if(cmd!=N13NONBLOCK||!*value)return -1;
    return fcntl((int)s,F_SETFL,fcntl((int)s,F_GETFL)|O_NONBLOCK);
}
N13API int closesocket(N13Socket s){return close((int)s);}
N13API int WSAConnect(N13Socket s,const N13Addr *dest,int n,N13Buf *a,N13Buf *b,void *c,void *d){
    (void)a;(void)b;(void)c;(void)d;
    unsigned v=(dest->port[0]<<8)+dest->port[1];
    unsigned port=v==53?number13("MC8_TEST_DNS_PORT"):v==80?number13("MC8_TEST_HTTP_PORT"):
                  v==443?number13("MC8_TEST_HTTPS_PORT"):0;
    if(!port||n!=16||dest->family!=2){wsa_error=10061;return -1;}
    struct sockaddr_in addr={.sin_family=AF_INET,.sin_addr.s_addr=htonl(INADDR_LOOPBACK),.sin_port=htons(port)};
    return connect((int)s,(void *)&addr,sizeof addr)==0?0:translate13();
}
N13API int WSAPoll(N13Poll *fd,Word13 count,int timeout){
    if(count!=1||timeout||fd->events!=N13WRITE)return -1;
    struct pollfd p={(int)fd->socket,POLLOUT,0};
    int ok=poll(&p,1,0);
    if(ok<=0)return ok;
    fd->revents=(p.revents&POLLOUT)?N13WRITE:0;
    if(p.revents&(POLLERR|POLLHUP|POLLNVAL))fd->revents|=1;
    return ok;
}
static int udp13(int fd){
    int kind=0;socklen_t size=sizeof kind;
    return !getsockopt(fd,SOL_SOCKET,SO_TYPE,&kind,&size)&&kind==SOCK_DGRAM;
}
N13API int WSARecv(N13Socket s,N13Buf *b,Word13 count,Word13 *n,Word13 *flags,void *overlap,void *completion){
    if(count!=1||*flags||overlap||completion)return -1;
    ssize_t r=recv((int)s,b->ptr,piece13(b->size,udp13(s)),0);
    if(r<0)return translate13();
    *n=(unsigned)r;return 0;
}
N13API int WSASend(N13Socket s,N13Buf *b,Word13 count,Word13 *n,Word13 flags,void *overlap,void *completion){
    if(count!=1||flags||overlap||completion)return -1;
    ssize_t r=send((int)s,b->ptr,piece13(b->size,udp13(s)),MSG_NOSIGNAL);
    if(r<0)return translate13();
    *n=(unsigned)r;return 0;
}
N13API Word13 GetNetworkParams(void *buf,Word13 *n){
    if(*n<640){*n=640;return 111;}
    memset(buf,0,640);
    memcpy(((N13Params *)buf)->first.addr,"192.0.2.53",11);return 0;
}
