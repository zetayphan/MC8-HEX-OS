#ifndef MC8_NATIVE_H
#define MC8_NATIVE_H
void gui_text14(int x,int y,const char *s,unsigned fg,unsigned bg);
void gui_launch14(unsigned action);
int gui_key14(unsigned scan,unsigned mods,char ch);
int lite_desktop14(unsigned op,const char *text);
int lite_find16(unsigned tab,char *name,char *preview,unsigned cap);
int lite_tab14(unsigned tab,char *label);
int lite_open_record15(unsigned index);
#include <stdint.h>
#include "appspace.h"
int lattice_rotate(unsigned,int,int);
int lattice_zoom(unsigned,int);
/* Keyboard destination for the visible editor. 0 commands, 1 source, 2 find. */
int lite_typing14(void);
int terminal_typing14(void);
int nexus_typing14(void);
int lite_key12(unsigned scan,unsigned mods,char ch);
int terminal_expanded12(void);
int terminal_panel14(void);
void terminal_show14(unsigned panel);
int terminal_key12(unsigned scan,unsigned mods,char ch);
int nexus_key(unsigned scan,unsigned modifiers);
int nexus_tick(uint64_t);
int omni_focus(void);
int omni_key(unsigned key);
void omni_pick(int,int,int,int);
void omni_drag(int,int,int,int);
#include "kernel.h"
#include "display.h"
void lattice_cmd(unsigned app, const char *line);
void lattice_plot(unsigned app,int x,int y,int w,int h);
void lattice_pick(unsigned app,int x,int y,int w,int h);
unsigned lattice_cell(unsigned app,unsigned index);
void lattice_edit(unsigned app,unsigned index,unsigned value);
int lattice_update(uint64_t ticks);
int terminal_tick(uint64_t);
void nexus_cmd(const char *line);
void nexus_plot(int x,int y,int w,int h);
void nexus_pick(int,int,int,int);
int lite_link_cmd(const char *line);
void omni_cmd(const char *line);
void omni_plot(int x,int y,int w,int h);
int omni_animate(void);
void native_open(unsigned app,const char *op);
void native_suite(const char *arg);
int native_input(char *line);
void native_tick(uint64_t ticks);
int lite_io(uint64_t now);
int lite_sample(uint64_t now);
void lite_profile_resume(const char *);
int lite_cmd(const char *line);
int lite_hex_active(void);
void lite_plot(int x,int y,int w,int h);
void lite_pick(int x,int y,int w,int h);
unsigned lite_mode(void);
unsigned lite_view(void);
void lite_select_view(unsigned);
const char *lite_view_title(unsigned);
int lite_session_save(void);
void lite_session_start(void);
unsigned lite_theme(void);
void lite_wall(int width,int height);
void lite_clock(int x,int y);
void lattice_init(void);
void native_text(int x,int y,const char *s,int scale,uint32_t color);
void native_icon(unsigned id,int x,int y,int scale);
void native_num(int x,int y,unsigned n,int scale,uint32_t color);
void native_click(unsigned app,const char *op);
void nexus_series(const double *values,unsigned count);
void omni_speeds(double *values,unsigned count);
void paint_end(void);
void lite_stroke(int x,int y,int w,int h);
#endif
