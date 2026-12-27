#ifdef MC8_AUDIO14
#include "audio14.h"
#endif
#include "native.h"
#include "windows.h"
#include "soak.h"
#include "shell.h"
#include "interrupts.h"
#include "lab.h"
#include "display.h"
#include "studio.h"
#include "m11.h"
#include "desktop.h"
#include "exec.h"
#include "storage.h"
#include "kernel.h"
#include "process.h"
#include "vmprobe.h"
#include <stdint.h>
#include <stddef.h>

#include "video.h"
struct framebuffer *fb;
/* Explicit guest clipboard shared by the native editors. Never serialized. */
char mc12_shared_clipboard[200001];
static unsigned extended_key;
uint8_t inb(uint16_t p);void outb(uint16_t p,uint8_t v);
#include "rtc.inc"
U64 usable_kib=0,region_count=0;
U64 next_page=0,end_page=0,hhdm_offset=0,allocated_pages=0;
static void *free_pages[4096]; static unsigned free_count=0;
static U64 chosen_region_bytes=0;
volatile U64 keyboard_irqs=0, dropped_keys=0;volatile U64 timer_ticks=0;
void *alloc_page(void){if(free_count){void *v=free_pages[--free_count];allocated_pages++;uint8_t *b=v;for(unsigned i=0;i<4096;i++)b[i]=0;return v;}if(next_page==0||next_page+4096>end_page)return 0;U64 p=next_page;next_page+=4096;allocated_pages++;uint8_t *v=(uint8_t*)(uintptr_t)(p+hhdm_offset);for(unsigned i=0;i<4096;i++)v[i]=0;return v;}
static void *last_alloc=0;
int free_page(void *v){if(!allocated_pages||!v||((uintptr_t)v&4095)||free_count>=4096|| (U64)(uintptr_t)v<hhdm_offset+end_page-chosen_region_bytes || (U64)(uintptr_t)v>=hhdm_offset+next_page)return 0;for(unsigned i=0;i<free_count;i++)if(free_pages[i]==v)return 0;free_pages[free_count++]=v;if(allocated_pages)allocated_pages--;return 1;}
static uint8_t *heap_cur=0;static size_t heap_left=0;
void *kmalloc(size_t n){if(!n||n>4096)return 0;n=(n+15u)&~(size_t)15u;if(!n||n>4096)return 0;if(n>heap_left){heap_cur=alloc_page();heap_left=heap_cur?4096:0;}if(n>heap_left)return 0;void *p=heap_cur;heap_cur+=n;heap_left-=n;return p;}

struct idt_entry idt[256];

void set_gate(unsigned n,void (*handler)(void)){
    uintptr_t a=(uintptr_t)handler;
    idt[n]=(struct idt_entry){a,8,n==8?1:0,0x8e,a>>16,a>>32,0};
}
static volatile unsigned key_head=0,key_tail=0;static volatile uint8_t key_queue[128];
static volatile U64 heartbeat=0, poll_checks=0; static volatile U64 polled_keys=0, received_scancodes=0; static volatile uint8_t last_scancode=0;
static volatile U64 consumed_scancodes=0, decoded_chars=0; static volatile uint8_t last_consumed=0;
void enqueue_scancode(uint8_t sc){received_scancodes++;last_scancode=sc;unsigned next=(key_head+1)&127u;if(next!=key_tail){key_queue[key_head]=sc;key_head=next;}else dropped_keys++;}
static void poll_keyboard(void){poll_checks++;/* PS/2 status bit 0 indicates pending output. Avoid reading port 0x60 otherwise. */
 for(unsigned n=0;n<16 && (inb(0x64)&1u);n++){unsigned st=inb(0x64);if(st&32)break;uint8_t sc=inb(0x60);enqueue_scancode(sc);polled_keys++;}
}
static volatile unsigned sleeping17,load17=101,busy17;
unsigned vm_cpu17(void){return load17;}
void timer_irq(void){timer_ticks++;
    if(!sleeping17)busy17++;
    if(timer_ticks%100==0){load17=busy17;busy17=0;}
    outb(0x20,0x20);}
void keyboard_irq(void){keyboard_irqs++;unsigned st=inb(0x64);if((st&33)==1)enqueue_scancode(inb(0x60));outb(0x20,0x20);}
static void timer_keyboard_init(void){
  __asm__ volatile("cli" ::: "memory");
  /* Remap the PIC before unmasking the active device lines. */
  outb(0x21,0xff);outb(0xa1,0xff);
  outb(0x20,0x11);outb(0xa0,0x11);
  outb(0x21,0x20);outb(0xa1,0x28);
  outb(0x21,0x04);outb(0xa1,0x02);
  outb(0x21,0x01);outb(0xa1,0x01);
  
  set_gate(0x24,irq4_entry);
  set_gate(0x27,irq7_entry);
  set_gate(0x2f,irq15_entry);
  set_gate(0x20,irq0_entry);
  set_gate(0x21,irq1_entry);set_gate(0x2c,irq12_entry);
  /* Preserve the SysV red zone in precompiled TLS routines. Interrupt gates
     keep IF cleared through iretq. IST1 is reserved for double faults. */
  idt[0x20].zero=idt[0x21].zero=idt[0x24].zero=2;
  idt[0x27].zero=idt[0x2c].zero=idt[0x2f].zero=2;
  struct idtr d={(uint16_t)(sizeof(idt)-1),(U64)(uintptr_t)idt};
  __asm__ volatile("lidt %0"::"m"(d):"memory");
  /* PIT divisor 11932: approximately 100 Hz. */
  outb(0x43,0x36);outb(0x40,0x9c);outb(0x40,0x2e);
  serial_enable_irq();
  unsigned mask=mouse_ready?0xf8:0xfc;
  if(serial_ready) mask&=~(1u<<4);
  outb(0x21,mask);outb(0xa1,mouse_ready?0xef:0xff);
  __asm__ volatile("sti" ::: "memory");
}

uint8_t inb(uint16_t p){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
void outb(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static uint32_t ink=0xe1ecf5;
void putc(char c){if(!wm_private_output())serial_char(c);display_write(c,ink);}
void print(const char *s){while(*s)putc(*s++);}
void color_print(const char *s,uint32_t color){uint32_t old=ink;ink=color;print(s);ink=old;}
static void prompt(void){wm_prompt();serial_text("mc8> ");}
void print_num(U64 n){char b[24];unsigned i=0;do{b[i++]=(char)('0'+n%10);n/=10;}while(n&&i<23);while(i)putc(b[--i]);}

#define line (active_editor()->input)
#define llen (active_editor()->used)
static unsigned shift_down=0,caps_lock=0,caps_pressed=0;
/* Hex Studio framebuffer view. */
U64 graphics_runs=0;
static void graphics(void){
 if(!fb || fb->bpp!=32){print("GRAPHICS UNAVAILABLE: NEED 32-BIT FRAMEBUFFER\n");return;}
 unsigned w=(unsigned)fb->width,h=(unsigned)fb->height;
 if(w<160 || h<120){print("GRAPHICS UNAVAILABLE: FRAMEBUFFER TOO SMALL\n");return;}
 if (!studio_cell_count()) studio_route("gen 4x4 3 demo");
 display_plot();
 print("Hex Studio public bytes. Type to return.\n");
}
static void graphics_status(void){
 print("GRAPHICS: ");print(screen_bits?"FRAMEBUFFER AVAILABLE\n":"SERIAL ONLY\n");
 if(fb){print("WIDTH: ");print_num(fb->width);print(" HEIGHT: ");print_num(fb->height);print(" SCANOUT BPP: ");print_num(screen_bits);print("\n");}
 print("DRAW OPERATIONS: ");print_num(graphics_runs);print("\n");
}
static void storage_status(void){
 print(diskready?"STORAGE: MC8 SNAPSHOT DISK READY\n":"STORAGE: RAM ONLY\n");
 print("SAVED GENERATION: ");print_num(diskgen);print("\nUSE SAVE TO COMMIT FILES\n");
}
U64 app_launches=0;
static void app_list(void){
 print("NATIVE SUITE   lite  studio  terminal  lab  nexus  omniverse\n");
 print("ISOLATED DESKTOP APPLICATIONS\n");
 print(" monitor - kernel and timer status\n");
 print(" files   - RAM filesystem listing\n");
 print(" memory  - allocator and paging report\n");
 print(" graphics - framebuffer demonstration\n");
 print(" jobs    - resident process statistics\n");
 print("App services   ai   tests   studio   m14\n");
 print("app NAME     studio last     studio export image.elf\n");
}

static unsigned clicks;
static void launch(unsigned i) {
    wm_open(i);
    prompt();dashboard();
}
static void service_status(void){
 print("MC-8 HEX OS / R17 SERVICES\n");
 print("DISPLAY: ");print(screen_bits?"READY\n":"SERIAL ONLY\n");
 print("INPUT: PS/2 IRQ + POLLING\n");
 print(boot_efi?"FIRMWARE: UEFI\n":"FIRMWARE: BIOS\n");
 graphics_status();
 storage_status();
 print("SCHEDULER: RESIDENT PIT SLICES + YIELD + SLEEP\n");
 print("APPLICATION LAUNCHES: ");print_num(app_launches);print("\n");
 print("USER-MODE EXECUTION: BOUNDED RING3 JOBS\n");
 ai_command("sys"); ai_command("model");
}
unsigned desktop_session, desktop_output;
static void desktop_click(void){
    for(unsigned n=0;n<31;n++){
        __asm__ volatile("cli":::"memory");
        if(click_tail==click_head){__asm__ volatile("sti":::"memory");break;}
        struct mc_click e=click_queue[click_tail];
        click_tail=(click_tail+1)&31;
        __asm__ volatile("sti":::"memory");
        if(e.down)clicks++;
        wm_pointer(e.x,e.y,e.down);
    }
    if(mb&1)wm_drag(mx,my);
    else wm_pointer(mx,my,0);
}
static void mouse_stat(void){print(mouse_ready?"PS2 MOUSE READY ":"PS2 MOUSE NOT READY ");print_num(mx);print(" ");print_num(my);print(" IRQ12 ");print_num(mouse_irqs);print(" PACKETS ");print_num(mpackets);print(" CLICKS ");print_num(clicks);print(" PRESSES ");print_num(click_received);print(" DROPPED ");print_num(click_dropped);print("\n");}
static void alloc_probe(void){
    void *p=alloc_page();
    if(!p){print("OUT OF PAGES\n");return;}
    if(last_alloc)free_page(last_alloc);
    last_alloc=p;
    print("ALLOCATED PAGE. TOTAL: ");print_num(allocated_pages);print("\n");
}
static void free_probe(void){
    if(free_page(last_alloc)){last_alloc=0;print("FREED LAST PAGE\n");}
    else print("NO PAGE TO FREE\n");
}
static void stat_num(const char *name,U64 n){print(name);print_num(n);print("\n");}
static void memory_status(void){
    stat_num("USABLE MEMORY KIB: ",usable_kib);stat_num("REGIONS: ",region_count);
    stat_num("ALLOCATOR REGION KIB: ",chosen_region_bytes/1024);
    stat_num("ALLOCATED PAGES: ",allocated_pages);
}
static void health_status(void){
    U64 pa=0;print("MC-8 HEX OS HEALTH CHECK\nFRAMEBUFFER: ");print(screen_bits?"READY\n":"SERIAL ONLY\n");
    print("PAGING: 4 LEVEL   NX: ");print(nx_mask?"ACTIVE\n":"UNAVAILABLE\n");
    stat_num("ALLOCATOR REGION KIB: ",chosen_region_bytes/1024);
    print("KERNEL MAPPED: ");print(translate((U64)(uintptr_t)&kmain,&pa)?"YES\n":"NO\n");
    stat_num("IRQ TIMER TICKS: ",timer_ticks);
}
static void irq_status(void){
    stat_num("HEARTBEAT: ",heartbeat);stat_num("POLL CHECKS: ",poll_checks);
    stat_num("TIMER IRQ: ",timer_ticks);stat_num("KEYBOARD IRQ: ",keyboard_irqs);
    stat_num("KEYS DROPPED: ",dropped_keys);stat_num("POLLED SCANCODES: ",polled_keys);
    stat_num("LAST SCANCODE: ",last_scancode);serial_status();
}

#define SIMPLE(tag,body) void cmd_##tag(const char *arg){(void)arg;body;}
SIMPLE(health,health_status())
SIMPLE(services,service_status())
SIMPLE(mem,memory_status())
SIMPLE(alloc,alloc_probe())
SIMPLE(free,free_probe())
SIMPLE(heap,void *p=alloc_page();if(p)free_page(p);print(p?"HEAP PROBE PASSED (PAGE RELEASED)\n":"HEAP ALLOCATION FAILED\n"))
SIMPLE(paging,U64 pa=0;print("KERNEL ADDRESS MAPPED: ");print(translate((U64)(uintptr_t)&kmain,&pa)?"YES\n":"NO\n");stat_num("CR3 TABLE PHYS: ",read_cr3()))
SIMPLE(ticks,stat_num("TIMER TICKS: ",timer_ticks))
SIMPLE(uptime,stat_num("UPTIME SECONDS APPROX: ",timer_ticks/100))
SIMPLE(apps,app_list())
SIMPLE(irqstats,irq_status())
SIMPLE(mouse,mouse_stat();desktop_stat())
SIMPLE(gfxdemo,graphics())
SIMPLE(gfxstat,graphics_status())
SIMPLE(diskstat,storage_status())
SIMPLE(userstat,stat_num("RING3 PRIVATE ADDRESS SPACES / SYSCALLS: ",ucalls))
SIMPLE(reboot,outb(0x64,0xfe);print("REBOOT REQUESTED\n"))
#undef SIMPLE
static void command(void){
    char pending[WM_INPUT];
    struct editor *e=active_editor();
    if(e->overflow){
        serial_text("\n");wm_prompt();color_print("Line exceeded 1024 bytes. Command cancelled.\n",0xffc279);
        e->input[0]=0;e->used=e->cursor=e->overflow=0;prompt();display_flush();return;
    }
    for(unsigned i=0;i<llen;i++)pending[i]=line[i];
    pending[llen]=0;wm_record(pending);llen=0;e->cursor=0;line[0]=0;
    serial_text("\n");wm_prompt();display_flush();
    unsigned prior=wm_focused();
    shell_dispatch(pending);
    if(prior!=wm_focused()){
        wm_output(prior);
        if(wm_private_output())wm_prompt();
        wm_output(0);
    }
    line[llen]=0;prompt();serial_text(line);dashboard();display_flush();
}
/* Serial and PS/2 share the existing bounded command line. */
static void serial_drain(void){
 static unsigned last_cr;
 if(!serial_ready)return;
 for(unsigned n=0;n<32;n++){
  int c=serial_take();if(c<0)break;
  if(c=='\n' && last_cr){last_cr=0;continue;}
  last_cr=(c=='\r');
  if(wm_locked()){wm_pin_key(c);continue;}
  if(c=='\r'||c=='\n'){command();continue;}
  if(c==8||c==127){wm_edit(14);continue;}
  if(c==21)wm_edit(0);else if(c>=32&&c<=126)wm_insert(c);
 }
}
static const char keys[128]={ [0x02]='1',[0x03]='2',[0x04]='3',[0x05]='4',[0x06]='5',[0x07]='6',[0x08]='7',[0x09]='8',[0x0a]='9',[0x0b]='0',[0x0c]='-',[0x0d]='=',[0x10]='q',[0x11]='w',[0x12]='e',[0x13]='r',[0x14]='t',[0x15]='y',[0x16]='u',[0x17]='i',[0x18]='o',[0x19]='p',[0x1e]='a',[0x1f]='s',[0x20]='d',[0x21]='f',[0x22]='g',[0x23]='h',[0x24]='j',[0x25]='k',[0x26]='l',[0x2c]='z',[0x2d]='x',[0x2e]='c',[0x2f]='v',[0x30]='b',[0x31]='n',[0x32]='m',[0x1a]='[',[0x1b]=']',[0x27]=';',[0x28]=39,[0x29]=96,[0x2b]=92,[0x33]=',',[0x34]='.',[0x35]='/',[0x39]=' '};
static const char shifted[128]={[2]='!',[3]='@',[4]='#',[5]='$',[6]='%',[7]='^',[8]='&',[9]='*',[10]='(',[11]=')',[12]='_',[13]='+',[26]='{',[27]='}',[39]=':',[40]=34,[41]='~',[43]='|',[51]='<',[52]='>',[53]='?'};
void kmain(void);
static struct info64 machine;
extern int activate_tables(uint64_t,uint64_t);
static void halt(const char *s) __attribute__((noreturn));
static void halt(const char *s){
    serial_text(s);serial_text(" HALTED\n");
    for(;;)__asm__ volatile("cli; hlt");
}
static void bios_info(void){
    volatile uint8_t *v=(void *)0x700;
    machine.screen=*(volatile uint32_t *)(v+40);
    machine.width=*(volatile uint16_t *)(v+18);
    machine.height=*(volatile uint16_t *)(v+20);
    machine.bits=v[25];
    unsigned linear=*(volatile uint16_t*)0x504>=0x300 && *(volatile uint16_t*)(v+50) && v[54]&&v[56]&&v[58];
    machine.pitch=*(volatile uint16_t *)(v+(linear?50:16));
    for(unsigned i=0;i<3;i++){
        unsigned pos=(linear?54:31)+2*i;
        machine.size[i]=v[pos];machine.shift[i]=v[pos+1];
    }
    volatile struct bios_mem *map=(void *)0x900;
    unsigned n=*(volatile uint16_t*)0x8f0;
    for(unsigned i=0;i<n&&i<128;i++)if(map[i].type==1 && (map[i].attr&1) && map[i].length){
        unsigned j=machine.count++;
        machine.region[j].base=map[i].base;
        machine.region[j].bytes=map[i].length;
    }
}
void offline_main(unsigned efi){
    serial_init();boot_efi=efi;
    serial_text("MC-8 HEX OS R17 / X86-64 LONG MODE / ");
    serial_text(efi?"UEFI\n":"BIOS\n");
    if(efi){
        machine=*(struct info64 *)(uintptr_t)INFO_ADDR;
        if(machine.magic!=EFI_MAGIC || machine.count>192)halt("UEFI MAP");
    }else bios_info();
    int has_screen=video_valid(&machine);
    if(!has_screen){
        machine.screen=0;machine.bits=0;machine.width=800;machine.height=600;machine.pitch=0;
        serial_text("SERIAL ONLY / NO COMPATIBLE LINEAR DISPLAY\n");
    }
    region_count=machine.count;
    for(unsigned i=0;i<machine.count;i++){
        U64 base=machine.region[i].base,bytes=machine.region[i].bytes;
        if(base>=DIRECT_LIMIT || base+bytes<base)continue;
        U64 a=(base+4095)&~4095ULL,b=(base+bytes)&~4095ULL;
        if(a<BOOT_LIMIT)a=BOOT_LIMIT;
        if(b>DIRECT_LIMIT)b=DIRECT_LIMIT;
        if(b<=a)continue;
        usable_kib+=(b-a)>>10;
        if(b-a>chosen_region_bytes){next_page=a;end_page=b;chosen_region_bytes=b-a;}
    }
    U64 canvas=(machine.width*machine.height*4ULL+4095)&~4095ULL;
    if(chosen_region_bytes<canvas+0x200000)halt("INSUFFICIENT CONTIGUOUS RAM");
    void *buffer=(void *)(uintptr_t)next_page;
    next_page+=canvas;chosen_region_bytes-=canvas;
    /* Protect the six private workspaces. Keep M14 trace and session
       snapshots outside their low-memory page reserve. */
    extern unsigned trace_bind19(void *,U64);
    extern U64 disk_pool17(void *,U64);
    U64 m12len=trace_bind19((void *)(uintptr_t)next_page,chosen_region_bytes);
    if(chosen_region_bytes<m12len+0x200000)halt("M14 TRACE / ADD RAM");
    next_page+=m12len;chosen_region_bytes-=m12len;
    U64 snapshots=disk_pool17((void *)(uintptr_t)next_page,chosen_region_bytes);
    next_page+=snapshots;chosen_region_bytes-=snapshots;
    for(unsigned i=0;i<32;i++)set_gate(i,exception_stubs[i]);
    struct idtr early={sizeof(idt)-1,(uintptr_t)idt};
    __asm__ volatile("lidt %0"::"m"(early):"memory");
    if(!activate_tables(machine.screen,(U64)machine.pitch*machine.height))halt("PAGE TABLES");
    if(!app11_start())halt("APP PAGE POOL");
    video_attach(&machine,buffer,has_screen?(void *)(uintptr_t)(0x100000000ULL+(machine.screen&4095)):0);
    serial_text("FOUR LEVEL PAGING / WP ACTIVE\n");
    kmain();
    halt("WORK LOOP EXIT");
}
void kmain(void){
    m11_init();m11_event(0,0,M11_Q);
    boot_banner();
    for(unsigned n=0;n<32 && (inb(0x64)&1u);n++)(void)inb(0x60);
    mouse_w=fb->width;mouse_h=fb->height;mouse_init();
    user_init();
    timer_keyboard_init();
    diskload();scan_points17();
    if(diskready)lite_session_start();
    dashboard();welcome();
#ifdef MC8_AUDIO14
    audio14_start();
#endif
 U64 last_hud_tick=timer_ticks;
 for(;;){
 
 heartbeat++;
 if(timer_ticks-last_hud_tick>=100){last_hud_tick=timer_ticks;dashboard();}
 /* Polling fallback: do not sleep indefinitely when the guest PS/2 IRQ is absent. */
 __asm__ volatile("cli" ::: "memory");poll_keyboard();__asm__ volatile("sti" ::: "memory");
 serial_drain();
 resident_step();
 soak_step();
 desktop_click();native_tick(timer_ticks);if(!wm_locked())m12_tick17(timer_ticks);int checking=wm_pin_tick();display_flush();
 if(checking&&key_tail==key_head)continue;
 if(key_tail==key_head){video_cursor(mx,my);if(!(inb(0x21)&1)){sleeping17=1;__asm__ volatile("sti; hlt" ::: "memory");sleeping17=0;}continue;}
 uint8_t scan=key_queue[key_tail];key_tail=(key_tail+1)&127u;consumed_scancodes++;last_consumed=scan;
 if(scan==0xe0){extended_key=1;continue;}
 static unsigned alt,control;
 if(wm_locked()){
    alt=control=shift_down=extended_key=0;
    if(!(scan&0x80))wm_pin_key(scan==1?27:scan==0x0e?8:scan==0x1c?13:keys[scan]);
    continue;
 }
 if(scan<128&&scan!=0x1d&&scan!=0x38&&scan!=0x2a&&scan!=0x36&&scan!=0x3a){
    unsigned modifiers=(shift_down?1:0)|(control?2:0)|(alt?4:0);
    char keychar=keys[scan];
    if(keychar>='a'&&keychar<='z'&&((!!shift_down)^caps_lock))keychar-=32;
    if(shift_down&&shifted[scan])keychar=shifted[scan];
    if(gui_key14(scan,modifiers,keychar)){extended_key=0;dashboard();continue;}
 }
 if(alt&&control&&scan==0x26){wm_lock();continue;}
 if(control&&scan==0x25){native_open(5,"launcher");wm_prompt();continue;}
 int view[8];int editing=lite_mode()==7&&wm_snapshot(wm_focused(),view)&&view[6]==16;
#ifdef MC8_NET13
 if(!alt&&!llen&&extended_key&&(scan==0x49||scan==0x51||scan==0x47||scan==0x4f)&&
    lite_mode()==15&&wm_snapshot(wm_focused(),view)&&view[6]==16){
    native_click(5,scan==0x49?"web up":scan==0x51?"web down":scan==0x47?"web top":"web end");
    extended_key=0;continue;
 }
#endif
 if(!alt&&!llen&&scan<128&&wm_snapshot(wm_focused(),view)&&(view[6]==12||editing)){
    unsigned code=scan+(extended_key?256:0),mods=(shift_down?1:0)|(control?2:0)|(caps_lock?4:0);
    char typed=keys[scan];
    if(typed>='a'&&typed<='z'&&((!!shift_down)^caps_lock))typed-=32;
    if(shift_down&&shifted[scan])typed=shifted[scan];
    if(editing?lite_key12(code,mods,typed):terminal_key12(code,mods,typed)){
        extended_key=0;dashboard();continue;
    }
 }
 if(!alt&&!llen&&wm_snapshot(wm_focused(),view)&&view[6]==14){
    if(nexus_key(scan+(extended_key?256:0),(shift_down?1:0)|(control?2:0)|(caps_lock?4:0))){extended_key=0;dashboard();continue;}
 }
 if(!alt&&!llen&&wm_snapshot(wm_focused(),view)&&view[6]==15){
    if(control&&scan==0x21){native_click(4,"focus");extended_key=0;continue;}
    if(!control&&omni_focus()&&omni_key(scan+(extended_key?256:0))){
        extended_key=0;dashboard();continue;
    }
 }
 if(editing&&!llen&&!alt){
    const char *action=0;
    if(control&&scan==0x1f)action="doc save";
    if(control&&scan==0x1c)action="hex run";
    if(scan==0x44)action=shift_down?"hex back":"hex step";
    if(extended_key&&control&&(scan==0x49||scan==0x51))action=scan==0x49?"doc left":"doc right";
    if(action){extended_key=0;native_click(5,action);continue;}
 }
 if(extended_key){
    extended_key=0;
    if(scan==0x49)scroll_page(1);
    else if(scan==0x51)scroll_page(-1);
    else if(scan==0x48)wm_recall(1);
    else if(scan==0x50)wm_recall(-1);
    else if(control&&alt&&(scan==0x4b||scan==0x4d))wm_command(scan==0x4b?"left":"right");
    else if(scan==0x47||scan==0x4f||scan==0x4b||scan==0x4d||scan==0x53)wm_edit(scan);
    else if(scan==0x1d||scan==0x9d)control=scan==0x1d;
    else if(scan==0x38||scan==0xb8)alt=scan==0x38;
    continue;
 }
 if(scan==0x1d||scan==0x9d){control=scan==0x1d;continue;}
 if(scan==0x0f){wm_complete();continue;}
 if(control&&alt){
    if(scan==0x20){wm_command("desktop");continue;}
    if(scan>=2&&scan<=4){wm_command(scan==2?"desk 1":scan==3?"desk 2":"desk 3");wm_prompt();continue;}
    if(scan==0x14){native_open(1,"tab new");wm_prompt();continue;}
    if(scan==0x32||scan==0x10){wm_command(scan==0x32?"min":"close");wm_prompt();continue;}
 }
 if(control&&!alt&&scan==0x26){boot_banner();continue;}
 if(control&&scan==0x13){wm_recall(2);continue;}
 if(control&&(scan==0x2e||scan==0x16)){wm_edit(0);continue;}
 if(scan==0x38||scan==0xb8){alt=scan==0x38;continue;}
 if(alt&&scan>=2&&scan<=7){
    native_open(scan==2?5:scan-3,"");prompt();dashboard();continue;
 }
 if(scan==0x44){launch(8);continue;}
 if(scan==0x57){wm_cycle();continue;}
 if(scan==0x58){wm_max();continue;}
 if(scan==0x43){shell_toggle_key();continue;}
 /* Unmodified F1 through F8 are handled by gui_key14 before app editors. */
 if(scan==0x2a||scan==0x36){shift_down|=scan==0x2a?1:2;continue;}if(scan==0xaa||scan==0xb6){shift_down&=~(scan==0xaa?1u:2u);continue;}if(scan==0x3a){if(!caps_pressed)caps_lock=!caps_lock;caps_pressed=1;continue;}if(scan==0xba){caps_pressed=0;continue;}if(scan&0x80)continue;if(scan==0x1c){if(!shell_forward_key('\n'))command();continue;}
 if(scan==0x0e){if(shell_forward_key(8))continue;wm_edit(14);continue;}
 if(scan<128&&keys[scan]){char c=keys[scan];if(c>='a'&&c<='z'&&((!!shift_down)^caps_lock))c=(char)(c-'a'+'A');if(shift_down&&shifted[scan])c=shifted[scan];if(!shell_forward_key(c)){wm_insert(c);decoded_chars++;}}
 }
}

