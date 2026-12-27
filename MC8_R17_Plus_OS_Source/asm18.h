#ifndef MC8_ASM18_H
#define MC8_ASM18_H
#include <stdint.h>
/* A small bounded register machine. Cells and M13 addresses are validated
   as literals before any action can touch live application state. */
struct op18 {unsigned code,a,b,c,line;};
struct program18 {
    struct op18 ops[256];
    unsigned count,errline;
    const char *error;
};
int assemble18(struct program18 *,const char *);
void execute18(const struct op18 *,uint32_t *);
#endif
