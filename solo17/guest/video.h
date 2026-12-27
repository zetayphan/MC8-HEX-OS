#ifndef VIDEO_H
#define VIDEO_H
#include "handoff.h"
int video_valid(const struct info64 *);
void video_attach(struct info64 *,void *,void *);
void video_present(void);
void video_cursor(int x,int y);
void video_emergency(unsigned x,unsigned y,int white);
extern unsigned screen_bits;
extern int boot_efi;
#endif
