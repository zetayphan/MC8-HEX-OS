#include "kernel.h"
#include "interrupts.h"
#include "display.h"

/* COM1, 115200 baud, 8N1. Only the ISR produces bytes. It never calls the
 * shell or touches the display. The foreground loop is the sole consumer. */
enum { COM=0x3f8, RX_SIZE=4096 };
unsigned serial_ready;
static volatile unsigned rx_head,rx_tail;
static volatile uint8_t rx_ring[RX_SIZE];
static volatile unsigned rx_total,rx_full,rx_bad,rx_irqs,spurious7,spurious15;
static unsigned tx_total,tx_full;

void serial_init(void) {
    outb(COM+1,0);outb(COM+3,0x80);outb(COM,1);outb(COM+1,0);
    outb(COM+3,3);
    outb(COM+2,7);         /* clear both FIFOs, receive trigger one byte */
    outb(COM+4,3);
    serial_ready=inb(COM+5)!=255;
}
void serial_enable_irq(void) {
    if(serial_ready) {
        outb(COM+4,0x0b);  /* DTR, RTS, OUT2 connects the IRQ line */
        outb(COM+1,1);     /* received data available */
    }
}
void serial_irq(void) {
    ++rx_irqs;
    for(unsigned i=0;i<256;i++) {
        unsigned status=inb(COM+5);
        if(status==255 || !(status&1)) break;
        uint8_t byte=inb(COM);
        ++rx_total;
        if(status&0x1e) ++rx_bad;
        if(status&0x1c) continue;
        unsigned next=(rx_head+1)&(RX_SIZE-1);
        if(next==rx_tail) ++rx_full;
        else {rx_ring[rx_head]=byte;rx_head=next;}
    }
    outb(0x20,0x20);
}
int serial_take(void) {
    if(rx_head==rx_tail) return -1;
    uint8_t c=rx_ring[rx_tail];
    rx_tail=(rx_tail+1)&(RX_SIZE-1);
    return c;
}
static void serial_raw(char c) {
    if(!serial_ready)return;
    for(unsigned i=0;i<10000;i++)if(inb(COM+5)&0x20) {
        outb(COM,(uint8_t)c); ++tx_total; return;
    }
    ++tx_full;
}
void serial_char(char c){if(c=='\n')serial_raw('\r');serial_raw(c);}
void serial_text(const char *s){while(*s)serial_char(*s++);}
void serial_status(void) {
    print(serial_ready?"COM1 115200 8N1   IRQ4 ":"COM1 ABSENT   IRQ4 ");
    print_num(rx_irqs);print("\nRX BYTES ");print_num(rx_total);
    print("  QUEUED ");print_num((rx_head-rx_tail)&(RX_SIZE-1));
    print("  RX DROPS ");print_num(rx_full);print("  ERRORS ");print_num(rx_bad);
    print("\nTX BYTES ");print_num(tx_total);print("  TX DROPS ");print_num(tx_full);
    print("\nSPURIOUS IRQ7 ");print_num(spurious7);print("  IRQ15 ");print_num(spurious15);print("\n");
}

/* Read ISR bit 7 before acknowledging a possible spurious interrupt.
 * A genuine IRQ15 needs both PICs. The master always saw the cascade. */
static int in_service(uint16_t port) {
    outb(port,0x0b);
    int active=inb(port)&0x80;
    outb(port,0x0a);
    return active;
}
void pic_irq7(void) {
    if(in_service(0x20)) outb(0x20,0x20);
    else ++spurious7;
}
void pic_irq15(void) {
    if(in_service(0xa0)) outb(0xa0,0x20);
    else ++spurious15;
    outb(0x20,0x20);
}

static unsigned fault_count;
static uint64_t last[4];
static volatile int reporting;
static void hex32(char *s,uint32_t v) {
    for(unsigned i=0;i<8;i++) s[i]="0123456789ABCDEF"[(v>>(28-4*i))&15];
}
static void describe(char *out,const uint64_t *v) {
    static const char label[]="VECTOR 00000000  ERROR 00000000\nRIP    0000000000000000\nCR2    0000000000000000\n";
    for(unsigned i=0;i<sizeof label;i++)out[i]=label[i];
    hex32(out+7,v[0]);hex32(out+23,v[1]);
    for(unsigned i=0;i<2;i++){
        hex32(out+39+24*i,v[2+i]>>32);
        hex32(out+47+24*i,v[2+i]);
    }
}
void record_user_fault(const struct fault_frame *f,uint64_t addr) {
    ++fault_count;
    last[0]=f->vector;last[1]=f->error;last[2]=f->eip;last[3]=addr;
}
void fault_status(void) {
    if(!fault_count){print("No recorded app faults.\n");return;}
    char details[96];describe(details,last);
    print("LAST APP FAULT   COUNT ");print_num(fault_count);print("\n");print(details);
}
void kernel_panic(const struct fault_frame *f,uint64_t addr) {
    extern void vm_fatal(void) __attribute__((noreturn));
    if(!reporting) {
        reporting=1;
        uint64_t values[4]={f->vector,f->error,f->eip,addr};
        char details[96];
        describe(details,values);
        serial_text("\nMC-8 KERNEL PANIC\n");
        serial_text(details);
        serial_text("HALTED\n");
        panic_screen(details);
    }
    vm_fatal();
}
