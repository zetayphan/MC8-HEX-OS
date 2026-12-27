#ifndef MC8_APP_SPACE_H
#define MC8_APP_SPACE_H
#include <stdint.h>
enum { A_STUDIO=0,A_TERM,A_LAB,A_NEXUS,A_OMNI,A_LITE,A_SYSTEM,A_BROKER,A_SHARED };
#ifdef MC8_R11
/* The Solo worker owns the single application call stack. The scope
   restores the pre-call domain on every exit, including validation errors. */
struct app_call {struct app_call *parent;unsigned from,to;};
int app11_start(void);
int mc8_memory_check(void);
void app11_command(const char *);
int app11_enter(struct app_call *,unsigned);
void app11_leave(struct app_call *);
#define APP11_SCOPE(id,ret) \
    struct app_call a11scope __attribute__((cleanup(app11_leave)))={0}; \
    if(!app11_enter(&a11scope,(id)))return ret;
#define APP11_VOID(id) APP11_SCOPE(id,)
#else
#define APP11_SCOPE(id,ret)
#define APP11_VOID(id)
#endif
#endif
