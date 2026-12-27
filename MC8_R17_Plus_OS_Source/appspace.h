#ifndef MC8_APP_SPACE_H
#define MC8_APP_SPACE_H
#include <stdint.h>
enum { A_STUDIO=0,A_TERM,A_LAB,A_NEXUS,A_OMNI,A_LITE,A_SYSTEM,A_BROKER,A_SHARED };
#ifdef MC8_R11
struct app_call {struct app_call *parent;unsigned from,to;void *jump[5];};
int app11_start(void);
int app11_fault(uint64_t address,uint64_t error,uint64_t *frame);
int mc8_memory_check(void);
void app11_command(const char *);
int app11_enter(struct app_call *,unsigned);
void app11_leave(struct app_call *);
void app11_denied(unsigned);
/* Every return path, including an early validation failure, restores
   the caller's page directory. A nested service never inherits a peer's map. */
#define APP11_SCOPE(id,ret) \
    struct app_call a11scope __attribute__((cleanup(app11_leave)))={0}; \
    if(!app11_enter(&a11scope,(id)))return ret; \
    if(__builtin_setjmp(a11scope.jump)){app11_denied(a11scope.to);return ret;}
#define APP11_VOID(id) APP11_SCOPE(id,)
#else
#define APP11_SCOPE(id,ret)
#define APP11_VOID(id)
#endif
#endif
