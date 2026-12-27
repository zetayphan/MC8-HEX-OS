/* Linux unit harness. Link cpu.c and probes.S with address, syscalls,
   exec and desktop from the R12 source tree. Never include in the VM.
   gcc -DMC8_CPU_TEST -ffreestanding -O2 -ffunction-sections -fdata-sections \
     -Wl,--gc-sections -Iguest cpu.c probes.S cpu_test.c guest/address.c \
     guest/syscalls.c guest/exec.c guest/desktop.c -o cpu_test */
#ifdef MC8_CPU_TEST
#include "kernel.h"
#include "process.h"
#include "interrupts.h"
#include "exec.h"
#include "desktop.h"
#include "windows.h"
#include "lab.h"
#include <stdlib.h>
#include <string.h>
extern int printf(const char *,...);
static uint64_t pt[512] __attribute__((aligned(4096))),system_pt[512] __attribute__((aligned(4096)));
uint64_t *const pd=pt;
uint64_t nx_mask=1ull<<63,allocated_pages,usable_kib=1048576,graphics_runs;
volatile uint64_t timer_ticks,keyboard_irqs;
unsigned desktop_session,desktop_output,errors,cases;
struct mc_ramfile ramfiles[MC_FILES];
struct framebuffer *fb;
void *alloc_page(void){void *p=aligned_alloc(4096,4096);if(!p)abort();allocated_pages++;return memset(p,0,4096);}
int free_page(void *p){allocated_pages--;free(p);return 1;}
void vm_task_wait(void){++timer_ticks;}
void print(const char *s){printf("%s",s);}
static unsigned last_num,track_pulse,pulse_lines;
void print_num(uint64_t n){last_num=n;if(!track_pulse)printf("%lu",n);}
void putc(char c){
    if(track_pulse){if(c=='\n'&&last_num==pulse_lines+1)pulse_lines++;}
    else printf("%c",c);
}
void record_user_fault(const struct fault_frame *f,uint64_t addr){
    printf("Guest exception %lu at ip %lx addr %lx\n",f->vector,f->eip,addr);
}
unsigned check(unsigned domain,int result,const char *name){
    (void)domain;printf("[%s] %s\n",result?"OK":"FAIL",name);
    cases++;if(!result)errors++;return !!result;
}
unsigned studio_cell_count(void){return 0;}
void m11_event(unsigned x,unsigned y,int z){(void)x;(void)y;(void)z;}
int m11_read(unsigned a){return a==0?42:0;}
unsigned m11_ticks(void){return 7;}
unsigned wm_output(unsigned id){return id;}
unsigned shell_mark_input(void){return 0;}
void shell_restore_input(unsigned k){(void)k;}
int app_key_read(void){return -1;}
int ram_index(const char *s){
    for(int i=0;i<MC_FILES;i++)if(ramfiles[i].used&&!strcmp(s,ramfiles[i].name))return i;
    return -1;
}
extern const uint8_t pulse_image[],pulse_end[];
int ram_bytes(const char *name,uint8_t *out,unsigned capacity){
    unsigned n=(uintptr_t)pulse_end-(uintptr_t)pulse_image;
    if(strcmp(name,"apps/pulse.elf")||n>capacity)return -1;
    memcpy(out,pulse_image,n);
    return n;
}
static void cpu_extra_tests(void){
    static const uint8_t invalid[]={0x0f,0x0b};
    static const uint8_t write_code[]={0xa3,0,0,0,0x40};
    static const uint8_t goto_rw[]={0xe9,0xfb,0xf,0,0};
    static const uint8_t cross[]={0xa3,0xfe,0x2f,0,0x40};
    static const uint8_t yielding[]={0xb8,8,0,0,0,0xcd,0x80,0xeb,0xf7};
    static const uint8_t arithmetic[]={0x6a,3,0x5b,0x83,0xc3,4,0x6b,0xdb,6,0xb8,2,0,0,0,0xcd,0x80};
    struct uproc p={0};
    check(1,umake(&p,invalid,sizeof invalid)&&urun(&p)==5,"REJECT UNSUPPORTED OPCODE");ufree(&p);
    check(1,umake(&p,write_code,sizeof write_code)&&urun(&p)==5,"REJECT CODE WRITE");ufree(&p);
    check(1,umake(&p,goto_rw,sizeof goto_rw)&&urun(&p)==5,"REJECT DATA EXECUTION");ufree(&p);
    if(!umake(&p,cross,sizeof cross))abort();
    uint8_t *q=uptr(&p,UBASE+0x2ffe,1);*q=55;
    check(1,urun(&p)==5 && *q==55,"NO PARTIAL PAGE WRITE");ufree(&p);
    check(1,umake(&p,yielding,sizeof yielding)&&urun(&p)==3,"BOUNDED YIELD LOOP");ufree(&p);
    check(1,umake(&p,arithmetic,sizeof arithmetic)&&urun(&p)==1&&p.exit_code==42,"STACK AND ARITHMETIC");ufree(&p);
    track_pulse=1;
    resident_window("apps/pulse.elf",1);
    for(unsigned i=0;i<121;i++){timer_ticks+=100;resident_step();}
    track_pulse=0;
    check(1,!resident_count()&&last_num==120&&pulse_lines==120,"ELF64 PULSE R12 AND XMM6");
}
int main(void){
    pd[0]=(uintptr_t)system_pt|3;
    user_init();user_test();batch16(32);native_test();apptest17();elf_test();extended_test();
    chip_abi_test();desktop_test();cpu_extra_tests();
    check(1,!allocated_pages,"NO LEAKS");
    printf("%u cases, %u failed\n",cases,errors);
    return errors?1:0;
}
#endif
