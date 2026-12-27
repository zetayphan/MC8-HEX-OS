#ifndef MC8_LAB_H
#define MC8_LAB_H
/* Test outcomes are recorded by the checks themselves, never by parsing text. */
enum outcome { FAILED, PASSED, SKIPPED };
enum domain { CORE, VM, APPS, MODEL, FIELD, CHIP, MATH, DEVICES, DOMAINS };
unsigned check(unsigned domain, int result, const char *name);
void lab_run(const char *which);
unsigned lab_count(unsigned status);
const char *lab_suite(void);
const char *lab_result15(unsigned index,unsigned *status);
void studio_route(const char *args);
void ai_command(const char *args);
enum {VX_CONFIRM_PROVIDER17=100,VX_CONFIRM_PLAN18=101,VX_CONFIRM_CODE19=102,VX_CONFIRM_PIN19=103,VX_CONFIRM_FORGET19=104};
int vxi_confirm19(void);
int vxi_pin19(unsigned age);
void vxi_poll17(void);
void vxi_send17(void);
int vxi_key18(unsigned scan,unsigned mods,char ch);
unsigned vxi_plan18(unsigned index);
int vxi_search18(const char *key,unsigned before,char *preview,unsigned cap);
int vxi_compose18(unsigned service,const char *model,const char *prompt);
int provider_set18(unsigned service,const char *secret);
int provider_ready18(unsigned service);
int provider_contains18(const char *text);
void provider_forget18(unsigned service);

/* VXi11 messages, newest first. Pointers remain valid until
   the next request. The guest desktop and shell share one serialized loop. */
enum { VX_HISTORY15=16, VX_PROMPT15=240 };
struct vxi_turn15 {
    const char *source;
    char question[VX_PROMPT15+1];
    char answer[2800];
};
unsigned vxi_count15(void);
const struct vxi_turn15 *vxi_turn15(unsigned age);
void vxi_clear15(void);
/* Copy a displayed turn into a fresh text file. The returned path remains
   valid until the next export. NULL indicates no turn or no free record. */
const char *vxi_save16(unsigned age);
const char *vxi_ans16(void);
unsigned vxi_revision17(void);
unsigned vxi_offer17(void);
void vxi_cancel17(void);
const char *vxi_store17(void);
int vxi_archive17(unsigned before);
int vxi_resume17(unsigned id);
#endif
