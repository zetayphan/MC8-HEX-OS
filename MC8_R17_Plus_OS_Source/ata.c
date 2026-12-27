#include "kernel.h"
#include "storage.h"

/* Primary master, LBA28, PIO. Save ordering is handled in storage.c. */
enum { DATA=0x1f0, DRIVE=0x1f6, STATUS=0x1f7, ALT=0x3f6 };
enum { IDLE, TRANSFER, COMPLETE };
static void settle(void) {
    for (unsigned i=0; i<4; ++i) (void)inb(ALT);
}

static int wait_for(unsigned phase,unsigned ticks) {
    /* IRQ0 is 100 Hz. Use low-word unsigned differences across rollover.
       A stopped PIT or a caller with interrupts disabled still has a bound.
       The fallback budget resets on every actual clock tick. */
    unsigned begin=(unsigned)timer_ticks,last=begin,stalled=0;
    for (;;) {
        unsigned s=inb(STATUS);
        if (!s || s==255) return 0;
        if (!(s&0x80)) {
            /* ERR can remain set from an earlier command until a new one. */
            if (phase!=IDLE && (s&0x21)) return 0;
            if (!!(s&8)==(phase==TRANSFER)) return 1;
        }
        unsigned now=(unsigned)timer_ticks;
        if (now-begin>=ticks) return 0;
        if (now!=last) { last=now; stalled=0; }
        else if (++stalled>=8000000u) return 0;
    }
}
int ata_sector(unsigned lba,int wr,void *buf) {
    if (lba>=0x10000000u) return 0;
    outb(DRIVE,0xe0 | (lba>>24)); settle();
    if (!wait_for(IDLE,500)) return 0;
    outb(0x1f2,1); outb(0x1f3,lba); outb(0x1f4,lba>>8); outb(0x1f5,lba>>16);
    outb(STATUS,wr?0x30:0x20); settle();
    if (!wait_for(TRANSFER,500)) return 0;
    uint16_t *p=buf;
    for (unsigned i=0; i<256; ++i) {
        if (wr) __asm__ volatile("outw %0,%%dx"::"a"(p[i]),"d"(DATA));
        else __asm__ volatile("inw %%dx,%0":"=a"(p[i]):"d"(DATA));
    }
    settle();
    return wait_for(COMPLETE,500);
}
int ata_flush(void) {
    if (!wait_for(COMPLETE,500)) return 0;
    outb(STATUS,0xe7); settle();
    return wait_for(COMPLETE,3000);
}
