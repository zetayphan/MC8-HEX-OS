#ifndef MC8_MP314_H
#define MC8_MP314_H
/* One guest-owned streaming decoder. Keep compressed input unchanged and
   readable until close. All APIs run on the serialized desktop thread. */
int mp314_open(const unsigned char *p,unsigned n); /* 1 ready, 0 invalid */
unsigned mp314_rate(void); /* source sample rate in Hz, 0 if closed */
int mp314_read(short *stereo,unsigned maxframes); /* frames, 0 EOF, -1 error */
void mp314_close(void);
#endif
