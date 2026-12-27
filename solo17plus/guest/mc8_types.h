#ifndef MC8_TYPES_H
#define MC8_TYPES_H
#include <stdint.h>
#include <stddef.h>
#define RES_MAX 32
#define X1_MAX 32
#define UBASE 0x40000000u
#define SNAP_SECTORS ((sizeof ramfiles+16+511)/512)
#define MC_DATA 8192
#define MC_NAME 64
#define MC_FILES 16384
#define HISTORY_COLS 128u
#define HISTORY_LINES 128u
#define GREEN 0x52ee67
#define BLUE 0x299aff
#define WHITE 0xeeeeee
#define BG 0x000000
#define DIRECT_LIMIT 0x40000000u
#define DIRECT_BASE 0u
#define MAGIC1 0x0a82e883a194f07bULL
#define MAGIC0 0xc7b1dd30df4c8b88ULL
#define U64 uint64_t
struct framebuffer {void *address;U64 width,height,pitch;uint16_t bpp;uint8_t memory_model,red_mask_size,red_mask_shift,green_mask_size,green_mask_shift,blue_mask_size,blue_mask_shift;uint8_t unused[7];U64 edid_size;void *edid;U64 mode_count;void *modes;};
struct fb_response {U64 revision,count;struct framebuffer **items;};
struct fb_request {U64 id[4],revision;volatile struct fb_response *response;};
struct hhdm_response {U64 revision,offset;};
struct hhdm_request {U64 id[4],revision;volatile struct hhdm_response *response;};
struct mmap_entry {U64 base,length,type;};
struct mmap_response {U64 revision,count;struct mmap_entry **entries;};
struct mmap_request {U64 id[4],revision;volatile struct mmap_response *response;};
struct idt_entry{uint16_t low,selector;uint8_t zero,flags;uint16_t high;uint32_t upper,reserved;}__attribute__((packed));
struct idtr{uint16_t limit;uint64_t base;}__attribute__((packed));
struct mc_click {int x,y;unsigned down;};
struct mc_ramfile {char name[MC_NAME];char data[MC_DATA];unsigned used,length,binary;};
struct uproc {void *p[5]; uint32_t entry,sp;void *walk[3]; unsigned native64;uint8_t fpu[512] __attribute__((aligned(16))); unsigned exit_code; uint32_t wake;};
struct bios_mem { U64 base,length; uint32_t type,attr; } __attribute__((packed));
extern char __text_start[], __ro_end[];
extern void irq12_entry(void),irq1_entry(void),irq0_entry(void),irq4_entry(void),irq7_entry(void),irq15_entry(void);
extern void (*const exception_stubs[32])(void);
extern void user_enter(uint32_t),user_syscall_trap(void);
#endif
