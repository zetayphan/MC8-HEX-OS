#ifndef MC8_LATTICE_H
#define MC8_LATTICE_H
#include <stdint.h>
/* All operations are serialized on MC-8's main loop. Never call from an ISR. */
enum { LS_STUDIO, LS_TERMINAL, LS_LAB, LS_COUNT };
void lattice_init(void);
void lattice_cmd(unsigned app,const char *line);
void lattice_plot(unsigned app,int x,int y,int w,int h);
void lattice_pick(unsigned app,int x,int y,int w,int h);
int lattice_update(uint64_t ticks);
unsigned lattice_cell(unsigned app,unsigned index);
void lattice_edit(unsigned app,unsigned index,unsigned value);
int lattice_rotate(unsigned app,int dx,int dy);
int lattice_zoom(unsigned app,int delta);
#endif
