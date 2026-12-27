#ifndef VM_MACHINE_H
#define VM_MACHINE_H
#include <stdint.h>
#define VM_W 1024u
#define VM_H 768u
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
