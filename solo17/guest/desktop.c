#include "lab.h"
#include "m11.h"
#include "desktop.h"
#include "studio.h"
#include "display.h"
#include "exec.h"
#include "kernel.h"
#include "process.h"

/* X.4: separate ELF report programs; scalar-only output broker. */
static unsigned desktop_ok,desktop_fail;
static uint8_t desktop_image[4096];
static unsigned dc;
static unsigned char last_image[4096];
static unsigned last_length, last_id;
static void db(unsigned v){desktop_image[84+dc++]=v;}
static void dw(unsigned v){for(unsigned i=0;i<4;i++)db(v>>(8*i));}
static void dcall(unsigned nr,unsigned arg){db(0xbb);dw(arg);db(0xb8);dw(nr);db(0xcd);db(0x80);}
/* Compact character loop uses immediate pointer to inline text in RX page. */
static void dtext(const char *s){unsigned n=0;while(s[n])n++;db(0xbe);dw(0); /* patched below */
 unsigned patch=dc-4;db(0xeb);db(n);unsigned start=dc;for(unsigned i=0;i<n;i++)db(s[i]);
 unsigned addr=UBASE+start;for(unsigned i=0;i<4;i++)desktop_image[84+patch+i]=addr>>(8*i);
 if(!n)return;db(0xb9);dw(n);db(0x0f);db(0xb6);db(0x1e);db(0xb8);dw(3);db(0xcd);db(0x80);db(0x46);db(0xe2);db(0xf3);
}
static void dnumber(const char *s,unsigned v){dtext(s);dcall(4,v);dcall(3,10);}
static void dfield(unsigned at,unsigned v){for(unsigned i=0;i<4;i++)desktop_image[at+i]=v>>(8*i);}
static int desktop_build(unsigned id){
 static const uint8_t hdr[]={127,69,76,70,1,1,1,0,0,0,0,0,0,0,0,0,2,0,3,0,1,0,0,0,0,0,0,64,52,0,0,0,0,0,0,0,0,0,0,0,52,0,32,0,1,0,0,0,0,0,0,0,1,0,0,0,84,0,0,0,0,0,0,64,0,0,0,64,0,0,0,0,0,0,0,0,5,0,0,0,1,0,0,0};
 for(unsigned i=0;i<84;i++)desktop_image[i]=hdr[i];dc=0;
 switch(id){
 case 0:dtext("[MONITOR]\n");dnumber("TICKS: ",timer_ticks);dnumber("KEYBOARD IRQ: ",keyboard_irqs);
     dtext("M12 TICK: "); dcall(7,0); /* EDX = live M12 tick */
     db(0x89);db(0xd3);db(0xb8);dw(4);db(0xcd);db(0x80);dcall(3,10);break;
 case 1:dtext("[FILES]\n");dnumber("STUDIO CELLS: ",studio_cell_count());for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used){if(dc>3700){dtext("More files in ls\n");break;}dtext(ramfiles[i].name);dcall(3,10);}break;
 case 2:dtext("[MEMORY]\n");dnumber("ALLOCATED PAGES: ",allocated_pages);dnumber("USABLE KIB: ",usable_kib);break;
 case 3:dtext("[GRAPHICS]\n");dnumber("DRAW OPERATIONS: ",graphics_runs);if(fb){dnumber("WIDTH: ",fb->width);dnumber("HEIGHT: ",fb->height);}break;
 case 4:dtext("[JOBS]\n");dnumber("M12 STEPS: ",m11_ticks());dnumber("RESIDENTS: ",resident_count());dnumber("TOTAL SLICES: ",resident_slices());break;
 default:return 0;
 }
 dcall(2,21);dfield(68,dc);dfield(72,dc);
 return 1;
}
void desktop_inspect(const char *name) {
    if (!name && last_length) {
        studio_app(desktop_apps[last_id],last_image,last_length); return;
    }
    if (!name) name="monitor";
    for (unsigned i=0;i<5;i++) if (str_eq(name,desktop_apps[i])) {
        if (desktop_build(i)) studio_app(name,desktop_image,84+dc);
        return;
    }
    print("Choose monitor, files, memory, graphics or jobs.\n");
}
void desktop_export(const char *name) {
    if (!last_length) {print("Run an app first.\n"); return;}
    if (ram_index(name)>=0) {print("Choose a new filename.\n");return;}
    if (ram_binary(name,last_image,last_length)) print("Last app saved as raw ELF in RAM.\n");
}
static int desktop_run(unsigned id,int interactive){
 if (!desktop_build(id)) return 0;
 struct uproc p={{0}};unsigned before=allocated_pages;if(!elf_load(desktop_image,84+dc,&p)){desktop_fail++;return 0;}
 if(interactive){
    last_id=id;last_length=84+dc;
    for(unsigned j=0;j<last_length;++j)last_image[j]=desktop_image[j];
 }
 desktop_session=1;desktop_output=0;unsigned r=urun(&p);if(r==1 && p.exit_code!=21)r=0;desktop_session=0;ufree(&p);
 m11_event(1,0,r==1?8192:-8192);
 if(r==1&&desktop_output&&before==allocated_pages){desktop_ok++;return 1;}desktop_fail++;return 0;
}
void app_launch(const char *name){
 if(str_eq(name,"ai")){ai_command("");return;}
 if(str_eq(name,"tests")){ai_command("test");return;}
 if(str_eq(name,"studio")){studio_route("last");return;}
 if(str_eq(name,"m11")||str_eq(name,"m12")){m11_command("");return;}
 for(unsigned i=0;i<5;i++)if(str_eq(name,desktop_apps[i])){app_launches++;
    int ok=desktop_run(i,1);
    print(ok?"APP EXIT OK\n":"APP FAILED\n");
    if(ok && i==3 && studio_cell_count()) display_plot();
    return;}print("UNKNOWN APP - TYPE APPS\n");}
void desktop_test(void){unsigned ok=0;for(unsigned i=0;i<5;i++)ok+=desktop_run(i,0);check(APPS,ok==5,"FIVE GUEST DESKTOP REPORTS");}
void desktop_stat(void){print("GUEST REPORTS OK: ");print_num(desktop_ok);print(" FAILED: ");print_num(desktop_fail);print("\n");}



volatile int mx=100,my=100;volatile unsigned mb,mpackets;static unsigned mpos;static uint8_t mbytes[3];int mouse_ready; int mouse_w=800,mouse_h=600;
volatile unsigned click_head,click_tail,click_dropped,click_received;

volatile struct mc_click click_queue[32];
static void mouse_byte(uint8_t b){if(!mpos&&!(b&8))return;mbytes[mpos++]=b;if(mpos!=3)return;mpos=0;if(!(mbytes[0]&192)){mx+=(int)mbytes[1]-((mbytes[0]&16)?256:0);my-=(int)mbytes[2]-((mbytes[0]&32)?256:0);if(mx<0)mx=0;if(my<0)my=0;if(mx>=mouse_w)mx=mouse_w-1;if(my>=mouse_h)my=mouse_h-1;} b=mbytes[0]&7;if((b^mb)&1){unsigned next=(click_head+1)&31;if(b&1)click_received++;if(next!=click_tail){click_queue[click_head].x=mx;click_queue[click_head].y=my;click_queue[click_head].down=b&1;click_head=next;}else click_dropped++;}mb=b;mpackets++;}
static int pswait(void){for(unsigned i=0;i<100000;i++)if(!(inb(0x64)&2))return 1;return 0;}
static int msend(unsigned b){if(!pswait())return 0;outb(0x64,0xd4);if(!pswait())return 0;outb(0x60,b);for(unsigned i=0;i<100000;i++){unsigned s=inb(0x64);if(s&1){unsigned v=inb(0x60);if(s&32)return v==0xfa;else enqueue_scancode(v);}}return 0;}
void mouse_init(void){
 if(!pswait())return;outb(0x64,0xa8);
 if(!pswait())return;outb(0x64,0x20);
 unsigned i;for(i=0;i<100000 && !(inb(0x64)&1);i++);if(i==100000)return;
 unsigned cfg=inb(0x60);if(!pswait())return;outb(0x64,0x60);if(!pswait())return;outb(0x60,(cfg|0x43)&~0x30);
 mouse_ready=msend(0xf6)&&msend(0xf4);
}
volatile unsigned mouse_irqs;
void mouse_irq(void){mouse_irqs++;unsigned st=inb(0x64);if((st&33)==33)mouse_byte(inb(0x60));outb(0xa0,0x20);outb(0x20,0x20);}

