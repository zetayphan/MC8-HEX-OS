#include "windows.h"
#include "soak.h"
#include "shell.h"
#include "native.h"
#include "kernel.h"
#include "interrupts.h"
#include "lab.h"
#include "storage.h"
#include "exec.h"
#include "m11.h"
#include "desktop.h"
#include "display.h"
#include "process.h"

/* Only explicitly forwarded input is visible to apps. The shell and user
 * dispatch run sequentially, and the PS/2 ISR only queues scancodes. */
static uint8_t appkeys[128];
static unsigned app_head,app_tail,send_next_key;
unsigned shell_mark_input(void){return app_tail;}
void shell_restore_input(unsigned mark){app_tail=mark&127u;}
int app_key_read(void) {
    if(app_head==app_tail)return -1;
    int c=appkeys[app_tail];app_tail=(app_tail+1)&127u;return c;
}
static void send_one(uint8_t c){
    send_next_key=0;
    unsigned next=(app_head+1)&127u;
    if(next==app_tail){print("APP KEY QUEUE FULL\n");return;}
    appkeys[app_head]=c;app_head=next;
}
static void send_keys(const char *s) {
    unsigned len=0;
    while(s[len])++len;
    if(len>127u-((app_head-app_tail)&127u)){print("APP KEY QUEUE FULL\n");return;}
    while(*s)send_one(*s++);
    print("QUEUED APP KEYS: ");print_num(len);print("\n");
}
static void remove_file(const char *name){
    int i=ram_index(name);
    if(i<0){print("NOT FOUND\n");return;}
    for(unsigned j=0;j<sizeof ramfiles[i];j++)((uint8_t*)&ramfiles[i])[j]=0;
    print("REMOVED. SAVE TO COMMIT\n");
}

void shell_toggle_key(void){send_next_key=!send_next_key;}
int shell_forward_key(unsigned char key){
    if(!send_next_key)return 0;
    send_one(key);
    return 1;
}
struct shell_command {
    const char *name,*args;
    void (*run)(const char *);
};
static void help(const char *name);
static void show_map(const char *s){resident_pid(s,0);}
static void kill_job(const char *s){resident_pid(s,1);}
static void echo(const char *s){print(s);print("\n");}
#define SIMPLE(tag,body) static void cmd_##tag(const char *arg){(void)arg;body;}
SIMPLE(clear,boot_banner())
SIMPLE(info,print("MC-8 HEX OS   R17 Plus   x86-64   System Center / VXi11 / M14\n"))
SIMPLE(selftest,lab_run("all"))
SIMPLE(vmprobe,lab_run("vm"))
SIMPLE(serial,serial_status())
SIMPLE(fault,fault_status())
SIMPLE(ls,ram_list())
SIMPLE(fs3stat,fs3stat())
SIMPLE(save,if(recovery_mode)print("RECOVERY: SAVE DISABLED\n");else if(lite_session_save())disksave())
SIMPLE(recovery,recovery_mode=1;recovery_status())
SIMPLE(recoverload,if(recovery_mode)recover_load();else print("ENTER RECOVERY FIRST\n"))
SIMPLE(recoveryexit,recovery_mode=0;print("RECOVERY EXIT\n"))
SIMPLE(installdemo,install_demo();resident_demo();install64())
SIMPLE(execstat,execstat17())
SIMPLE(ps,resident_status())
SIMPLE(stop,resident_stop())
#undef SIMPLE

/* A blank signature forbids arguments. A leading '[' is optional. */
#define NOARG(tag) {#tag,"",cmd_##tag}
static const struct shell_command commands[]={
    {"suite","[list|NAME COMMAND]",native_suite},
#ifdef MC8_R11
    {"appmem","[check|test|trim]",app11_command},
#endif
    {"soak","[start MINUTES|extended MINUTES|status|stop|save FILE]",soak_command},
    {"help","[NAME]",help},{"win","[list|terminal|ai|tile|help]",wm_command},{"ai","[test|ask TEXT|next|help]",ai_command},
    {"studio","[help]",studio_route},{"hex","[help]",studio_route},
    {"m14","[help]",m11_command},{"m13","[help]",m11_command},{"m12","[help]",m11_command},{"m11","[help]",m11_command},NOARG(selftest),NOARG(vmprobe),
    NOARG(apps),{"app","NAME",app_launch},NOARG(clear),NOARG(info),
    NOARG(health),NOARG(services),NOARG(mouse),{"desktopstat","",cmd_mouse},
    NOARG(gfxdemo),NOARG(gfxstat),NOARG(serial),NOARG(irqstats),NOARG(fault),
    NOARG(ls),{"size","FILE",ram_size},{"touch","FILE",ram_touch},
    {"cat","FILE",ram_cat},{"write","FILE TEXT",ram_write},
    {"append","FILE TEXT",ram_append},{"import","FILE HEX or +FILE HEX",ram_import},
    {"rm","FILE",remove_file},NOARG(save),NOARG(diskstat),{"storagestat","",cmd_diskstat},
    NOARG(fs3stat),NOARG(recovery),NOARG(recoverload),NOARG(recoveryexit),
    NOARG(installdemo),{"exec","FILE",exec17},{"elf","FILE",disk_elf},
    {"run","FILE",resident_start},{"sendkey","TEXT",send_keys},NOARG(ps),
    {"jobs","",cmd_ps},{"tasks","",cmd_ps},{"jobstat","",cmd_ps},{"schedstat","",cmd_ps},
    {"memmap","PID",show_map},{"kill","PID",kill_job},NOARG(stop),
    NOARG(execstat),NOARG(userstat),NOARG(mem),NOARG(alloc),NOARG(free),
    NOARG(heap),NOARG(paging),NOARG(ticks),NOARG(uptime),{"echo","TEXT",echo},NOARG(reboot)
};
#undef NOARG
static unsigned text_len(const char *s){unsigned n=0;while(s[n])++n;return n;}
static const struct shell_command *lookup(const char *name) {
    for(unsigned i=0;i<sizeof commands/sizeof commands[0];++i)
        if(str_eq(commands[i].name,name))return &commands[i];
    return 0;
}
static void help(const char *name){
    if(*name){
        const struct shell_command *c=lookup(name);
        if(!c){print("UNKNOWN COMMAND - TYPE HELP\n");return;}
        print("Usage   ");print(c->name);
        if(*c->args){print(" ");print(c->args);}print("\n");return;
    }
    color_print("MC-8 HEX OS   /   help NAME for usage\n",0x6cc8ff);
    /* Keep a predictable grid on both the desktop and an 80-column COM1. */
    unsigned count=sizeof commands/sizeof commands[0];
    for(unsigned i=0;i<count;i++){
        const char *name=commands[i].name;
        print(name);
        if(i%4==3||i+1==count)putc('\n');
        else for(unsigned col=text_len(name);col<15;col++)putc(' ');
    }
    color_print("ai quick    ai next    ai ask hi    studio last    m14 grid\n",0x6cc8ff);
    print("Alt+1..6 apps   System Center F1..12   Ctrl+Alt+K Quick Find\n");
}
void shell_dispatch(char *cmd){
    while(*cmd==' ')++cmd;
    if(*cmd=='!'){cmd++;while(*cmd==' ')cmd++;}
    else if(native_input(cmd))return;
    char *arg=cmd;
    while(*arg&&*arg!=' '){if(*arg>='A'&&*arg<='Z')*arg+=32;++arg;}
    if(*arg){*arg++=0;while(*arg==' ')++arg;}
    if(*cmd){
        const struct shell_command *c=lookup(cmd);
        if(!c)print("UNKNOWN COMMAND - TYPE HELP\n");
        else if((!*c->args && *arg)||(*c->args && *c->args!='[' && !*arg))help(cmd);
        else c->run(arg);
    }
}
