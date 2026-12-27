#ifndef MC8_RAMFS_H
#define MC8_RAMFS_H
#include "mc8_types.h"
extern struct mc_ramfile ramfiles[MC_FILES];
int str_eq(const char *,const char *);
unsigned quota18(void);
void quota_set18(unsigned);
int ram_index(const char *);
int ram_path(const char *);
void ram_touch(const char *);
void ram_write(const char *);
void ram_list(void);
void ram_cat(const char *);
void ram_append(const char *);
/* Raw creation never overwrites. Reads accept both raw bytes and legacy hex. */
int ram_binary(const char *name, const uint8_t *data, unsigned length);
int ram_bytes(const char *name, uint8_t *out, unsigned capacity);
void ram_import(const char *args);
void ram_size(const char *name);
#endif
