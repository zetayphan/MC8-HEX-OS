#ifndef WINDOWS_H
#define WINDOWS_H
#include <stdint.h>
#define WINDOWS 40
#define WM_INPUT 1025
struct editor {char input[WM_INPUT];unsigned used,cursor,overflow;};
void wm_edit(unsigned key);
void wm_insert(unsigned c);
struct editor *active_editor(void);
void wm_open(unsigned kind);
void system_center15(unsigned tab);
unsigned system_tab15(void);
void wm_command(const char *);
void wm_pointer(int x,int y,unsigned down);
void wm_drag(int x,int y);
void wm_cycle(void);
void wm_record(const char *);
void wm_recall(int);
void wm_complete(void);
void wm_max(void);
void wm_pane(const char *);
int wm_layout(void *,unsigned,int);
void wm_lock(void);
int wm_pin_tick(void);
int wm_pin_profile(unsigned,const char *) __attribute__((visibility("hidden")));
void wm_pin_key(unsigned);
int wm_locked(void);
void wm_prompt(void);
int wm_snapshot(unsigned id,int *out);
int wm_private_output(void);
unsigned wm_output(unsigned id);
unsigned wm_focused(void);
void wm_close_job(unsigned id);
void resident_window(const char *name,unsigned id);
#endif
