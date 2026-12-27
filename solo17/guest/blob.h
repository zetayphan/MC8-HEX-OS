#ifndef MC8_BLOB_H
#define MC8_BLOB_H
#include <stdint.h>
/* Files spanning multiple RAMFS records use NAME, NAME.001, NAME.002 ...
   A short final record ends the stream. New names only. -1 signals failure. */
int mc_blob_name(char *path,const char *name,unsigned part);
int mc_blob_size(const char *name);
int mc_blob_read(const char *name,uint8_t *dest,unsigned cap);
int mc_blob_write(const char *name,const uint8_t *src,unsigned len);
#endif
