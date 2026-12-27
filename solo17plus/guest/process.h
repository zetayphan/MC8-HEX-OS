#ifndef MC8_PROCESS_H
#define MC8_PROCESS_H
#include "mc8_types.h"
extern unsigned int uresult;
extern unsigned int ucalls;
void user_init(void);
extern struct uproc * active_proc;
uint32_t uphys(void *);
void ufree(struct uproc *);
int uinit(struct uproc *);
int umap(struct uproc *, unsigned int, unsigned int);
uint8_t *uptr(struct uproc *, uint32_t, int);
int ucopy(struct uproc *, uint32_t, uint8_t *, unsigned int, int);
int umake(struct uproc *, const uint8_t *, unsigned int);
unsigned int urun(struct uproc *);
void user_test(void);
void chip_abi_test(void);

unsigned user_pause(uint32_t *r, unsigned delay);
unsigned resident_count(void);
unsigned resident_slices(void);
void batch16(unsigned int);

void resident_stop(void);
void resident_start(const char *);
void resident_step(void);
void resident_status(void);
void resident_pid(const char *, int);
void selftest_all(void);
void resident_demo(void);
#endif
