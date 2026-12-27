#ifndef HANDOFF_H
#define HANDOFF_H
#include <stdint.h>
#define IMAGE_BASE 0x200000u
#define IMAGE_LIMIT 0x600000u
#define TABLE_BASE 0x610000u
#define INFO_ADDR 0x710000u
#define KERNEL_BSS 0x800000u
#define EFI_MAGIC 0x3349434d
#define BOOT_LIMIT 0x18000000u
/* Firmware-independent representation of a linear framebuffer and usable RAM. */
struct info64 {
    uint32_t magic,count;
    uint64_t screen;
    uint32_t width,height,pitch,bits;
    uint8_t size[3],shift[3];
    struct {uint64_t base,bytes;} region[192];
};
#endif
