#ifndef MC8_DISPLAY_H
#define MC8_DISPLAY_H
#include "mc8_types.h"
void rect(unsigned x,unsigned y,unsigned w,unsigned h,uint32_t rgb);
void pixel(unsigned x,unsigned y,uint32_t rgb);
void scroll_page(int direction);
void boot_banner(void);
void welcome(void);
void panic_screen(const char *details);
void display_write(char c,uint32_t color);
void display_flush(void);
void display_plot(void);
void dashboard(void);
int display_action(int x,int y);
#endif
