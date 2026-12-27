#ifndef MC8_STORAGE_H
#define MC8_STORAGE_H
#include "mc8_types.h"
#include "ramfs.h"
void fs3stat(void);
void install_demo(void);
void disk_elf(const char *);

extern uint8_t diskbuf[SNAP_SECTORS*512];
extern unsigned disk_span;
extern unsigned int diskgen;
extern unsigned int diskslot;
extern unsigned int diskready;
int ata_sector(unsigned int, int, void *);
int ata_flush(void);
int diskread(unsigned int);
int diskmagic(void);
unsigned generation17(unsigned);
unsigned files_at17(unsigned);
int checkpoint_failed17(void);
void scan_points17(void);
int restore_point17(unsigned,unsigned);
void diskload(void);
void disksave(void);

extern unsigned int recovery_mode;
void recovery_status(void);
void recover_load(void);
void hardening_test(void);
#endif
