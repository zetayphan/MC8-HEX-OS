#ifndef MC8_EXEC_H
#define MC8_EXEC_H
#include "mc8_types.h"
int elf_load(const uint8_t *, unsigned int, struct uproc *);
int native_probe(void);
void native_test(void);
void install64(void);
void elf_test(void);
void extended_test(void);

int hex17(char);
void exec17(const char *);
void apptest17(void);
void execstat17(void);
#endif
