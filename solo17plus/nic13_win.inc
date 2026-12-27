/* Minimal Win64 socket boundary. Only the Solo board touches Winsock.
   The linked Linux fixture implements the same calls for loopback tests. */
#include <stdint.h>
#include <stddef.h>
typedef uint64_t N13Socket;
typedef uint8_t Byte13;
typedef uint32_t Word13;
typedef struct { uint16_t family; Byte13 port[2],addr[4],zero[8]; } N13Addr;
typedef struct { Word13 size; Byte13 *ptr; } N13Buf;
typedef struct { N13Socket socket; int16_t events,revents; } N13Poll;
typedef struct N13Dns {
    struct N13Dns *next;
    Byte13 addr[16],mask[16];
    Word13 context;
} N13Dns;
/* Prefix through DnsServerList of FIXED_INFO on Win64. */
typedef struct { Byte13 host[132],domain[132]; N13Dns *current; N13Dns first; } N13Params;
_Static_assert(sizeof(N13Addr)==16 && sizeof(N13Buf)==16 && offsetof(N13Buf,ptr)==8 &&
               sizeof(N13Poll)==16 && offsetof(N13Params,first)==272 &&
               sizeof(N13Dns)==48,"Win64 network ABI");
#define N13API __attribute__((ms_abi))
#define N13BAD UINT64_MAX
#define N13WOULD 10035
#define N13WRITE 0x10
#define N13NONBLOCK 0x8004667eu
extern N13API int WSAStartup(uint16_t,void *);
extern N13API int WSACleanup(void);
extern N13API int WSAGetLastError(void);
extern N13API N13Socket WSASocketW(int,int,int,void *,Word13,Word13);
extern N13API int WSAConnect(N13Socket,const N13Addr *,int,N13Buf *,N13Buf *,void *,void *);
extern N13API int ioctlsocket(N13Socket,Word13,Word13 *);
extern N13API int closesocket(N13Socket);
extern N13API int WSAPoll(N13Poll *,Word13,int);
extern N13API int WSARecv(N13Socket,N13Buf *,Word13,Word13 *,Word13 *,void *,void *);
extern N13API int WSASend(N13Socket,N13Buf *,Word13,Word13 *,Word13,void *,void *);
extern N13API Word13 GetNetworkParams(void *,Word13 *);
