#ifndef MC8_SHELL_H
#define MC8_SHELL_H
/* Destructively split a writable NUL-terminated line. */
void shell_dispatch(char *line);
void shell_toggle_key(void);
/* Caller must keep dispatch and other app reads paused until restore. */
unsigned shell_mark_input(void);
void shell_restore_input(unsigned mark);
int shell_forward_key(unsigned char key);
#define MACHINE_COMMANDS(X) \
    X(health) X(services) X(mem) X(alloc) X(free) \
    X(heap) X(paging) X(ticks) X(uptime) X(apps) \
    X(irqstats) X(mouse) X(gfxdemo) X(gfxstat) X(diskstat) \
    X(userstat) X(reboot)
#define DECLARE(name) void cmd_##name(const char *unused);
MACHINE_COMMANDS(DECLARE)
#undef DECLARE
#endif
