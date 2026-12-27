#ifndef MC8_NET13_H
#define MC8_NET13_H
#include <stdint.h>
/* One nonblocking stream. Times in 10 ms guest ticks. Only start on explicit request.
   Choose 10.0.2.15/24, next hop .2 and DNS .3 by default. */
int net13_start(void); /* idempotent, 1 available */
void net13_stop(void);
void net13_tick(uint64_t now);
int net13_dial(const char *hostname,unsigned port); /* also accepts dotted ipv4, 1 queued */
int net13_state(void); /* 0 idle, 1 resolving/connecting, 2 active, 3 EOF, -1 error */
int net13_send(const unsigned char *data,unsigned len); /* >0 count, 0 would block, -1 error */
int net13_recv(unsigned char *data,unsigned len); /* positive count, 0 would block, -1 error or EOF after buffered data */
void net13_close(void); /* drop stream and reset for next dial */
const char *net13_status(void); /* short diagnostic e.g. NIC unavailable, DNS timeout */
int net13_config(const char *ip,const char *mask,const char *gw,const char *dns); /* 1 on success */
void net13_info(void); /* print info to kernel prompt */
int nic13_start(unsigned char mac[6]); /* return 1 on success, fills guest MAC */
void nic13_stop(void);
int nic13_send(const unsigned char *frame,unsigned size); /* 1 accepted, 0 busy, -1 failure */
int nic13_recv(unsigned char *frame,unsigned capacity); /* >0 bytes, 0 empty, -1 failure. Called regularly while enabled */
#endif
