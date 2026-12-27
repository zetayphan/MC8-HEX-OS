#ifndef MC8_TLS13_H
#define MC8_TLS13_H
#ifdef MC8_SOLO13
#define BOARD_ABI __attribute__((ms_abi))
#else
#define BOARD_ABI
#endif
int BOARD_ABI tls13_begin(const char *host);
int BOARD_ABI tls13_handshake(void);
int BOARD_ABI tls13_begin12(const char *host);
int BOARD_ABI tls13_retry12(void);
int BOARD_ABI tls13_send(const unsigned char *,unsigned);
int BOARD_ABI tls13_recv(unsigned char *,unsigned);
void BOARD_ABI tls13_end(void);
const char * BOARD_ABI tls13_status(void);
int BOARD_ABI tls13_error(void);
#endif
