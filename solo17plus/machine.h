#ifndef VM_MACHINE_H
#define VM_MACHINE_H
#include <stdint.h>
#define VM_W 1024u
#define VM_H 768u
#define MAX_PIX18 (1920u*1080u)
#define FRAME_ALLOC18 ((MAX_PIX18*4u+4095u)&~4095u)
_Static_assert(!(FRAME_ALLOC18&4095),"page aligned display pool");
void vm_size18(unsigned,unsigned);
unsigned vm_dims18(void);
void vm_run(void);
void vm_request_stop(void);
void vm_backup(void);
void vm_restart(void);
void vm_key(unsigned char scan);
void vm_mouse(int x,int y,int buttons);
unsigned *vm_pixels(void);
unsigned vm_frame(void);
void vm_dirty(void);
void vm_publish(void);
void *vm_ram(void);
void *vm_page(uint64_t physical);
void *vm_scanout(void);
int vm_protect(void *,uint64_t,int);
int vm_perms(const void *,uint64_t,int);
int vm_trim(void);
int vm_poll(void);
void vm_idle(void);
void vm_fatal(void) __attribute__((noreturn));
#endif
