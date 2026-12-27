#ifndef MC8_HTTP13_H
#define MC8_HTTP13_H
/* One incremental GET response, with caller-owned storage.
   cap includes a final NUL. A failed parse clears the output. */
void http13_reset(char *out,unsigned cap);
/* 0 needs input, 1 complete, -1 rejected. Subsequent calls keep that result.
   A redirect with a Location completes at the end of its headers.
   Dispose of the connection after each request. */
int http13_feed(const unsigned char *p,unsigned n);
int http13_eof(void); /* Notify a clean end of the stream, 1 or -1. */
int http13_code(void);
unsigned http13_size(void);
int http13_audio(void); /* 1 WAV or 2 MP3, cleartext and TLS share the parser */
int http13_plain(void); /* 1 text/JSON or no media type, 0 HTML/XHTML */
const char *http13_location(void); /* empty unless complete and redirecting */
const char *http13_error(void); /* empty unless failed */
#endif
