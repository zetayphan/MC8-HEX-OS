#ifndef MC8_KERNEL_H
#define MC8_KERNEL_H
#include "mc8_types.h"
#include "ramfs.h"
int app_key_read(void);
extern struct framebuffer * fb;
uint8_t inb(uint16_t);
void outb(uint16_t, uint8_t);
extern uint64_t usable_kib;
extern uint64_t region_count;
extern uint64_t allocated_pages;
extern volatile uint64_t keyboard_irqs;
extern volatile uint64_t timer_ticks;
void *alloc_page(void);
extern uint64_t *const pd;
extern char __text_start[];
uint32_t read_cr0(void);
uint64_t read_cr3(void);
uint64_t pte(uint64_t);
uint64_t *page_leaf(uint64_t *,uint64_t);
extern uint64_t nx_mask;
int translate(uint64_t, uint64_t *);
int free_page(void *);
void *kmalloc(size_t);
extern struct idt_entry idt[256];
void irq0_entry(void);

void set_gate(unsigned int, void (*)(void));
void enqueue_scancode(uint8_t);
extern unsigned int serial_ready;
void putc(char);
void print(const char *);
void color_print(const char *,uint32_t);
void print_num(uint64_t);
extern struct mc_ramfile ramfiles[MC_FILES];
int str_eq(const char *, const char *);
int ram_index(const char *);
void ram_touch(const char *);
void ram_write(const char *);
void ram_list(void);
void ram_cat(const char *);
void ram_append(const char *);

void kmain(void) __attribute__((visibility("hidden")));
extern uint64_t graphics_runs;
extern uint64_t app_launches;
extern const char * desktop_apps[5];
extern unsigned int desktop_session;
extern unsigned int desktop_output;
#endif
