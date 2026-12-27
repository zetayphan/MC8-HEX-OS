#ifndef MC8_INTERRUPTS_H
#define MC8_INTERRUPTS_H
#include "mc8_types.h"
struct fault_frame { uint64_t vector,error,eip,cs,flags; };
void serial_init(void);
void serial_enable_irq(void);
void serial_irq(void);
void serial_char(char);
void serial_text(const char *);
int serial_take(void);
void serial_status(void);
void pic_irq7(void);
void pic_irq15(void);
void fault_status(void);
void record_user_fault(const struct fault_frame *,uint64_t);
void kernel_panic(const struct fault_frame *,uint64_t) __attribute__((noreturn));
#endif
