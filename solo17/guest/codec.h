#ifndef MC8_CODEC_H
#define MC8_CODEC_H
#include <stdint.h>
/* Raw DEFLATE, zlib, or gzip. Complete stream or -1. Bounded output.
   Single desktop thread only. Do not overlap input and output buffers. */
enum { MC_RAW=0, MC_ZLIB=1, MC_GZIP=2 };
int mc_inflate(const uint8_t *src,unsigned len,uint8_t *dst,unsigned cap,int format);
int mc_deflate(const uint8_t *src,unsigned len,uint8_t *dst,unsigned cap,int format);
uint32_t mc_crc32(const uint8_t *p,unsigned n);
#endif
