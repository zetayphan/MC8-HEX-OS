#ifndef MC8_DESKTOP_H
#define MC8_DESKTOP_H
#include "mc8_types.h"
void desktop_test(void);
void desktop_inspect(const char *name);
void desktop_export(const char *name);
void desktop_stat(void);
void app_launch(const char *);

extern volatile unsigned mb;
extern volatile int mx;
extern volatile int my;
extern volatile unsigned int mpackets;
extern int mouse_ready;
extern int mouse_w;
extern int mouse_h;
extern volatile unsigned int click_head;
extern volatile unsigned int click_tail;
extern volatile unsigned int click_dropped;
extern volatile unsigned int click_received;
extern volatile struct mc_click click_queue[32];
void mouse_init(void);
extern volatile unsigned int mouse_irqs;
#endif
