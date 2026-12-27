#ifndef MC8_AUDIO14_H
#define MC8_AUDIO14_H
#include <stdint.h>
#define AUDIO14_MAX 8192000u
void audio14_start(void);
int audio14_tick(uint64_t now);
void audio14_notify(void);
int audio14_recording(void);
int audio14_cmd(const char *s);
void audio14_panel(int x,int y,int w,int h,int click);
void audio14_badge(int x,int y);
unsigned char *audio14_web_buffer(void);
int audio14_web_play(unsigned bytes);
void audio14_web_stop(void);
void audio14_web_pause(void);
const char *audio14_web_state(void);
#endif
