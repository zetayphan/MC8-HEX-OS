#define _GNU_SOURCE
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <signal.h>
#include <unistd.h>
#include <sys/mman.h>
#include <ucontext.h>
#include "../handoff.h"
#include "private_fixture.h"
static void page_signal(int n,siginfo_t *s,void *ctx){
    greg_t *regs=((ucontext_t*)ctx)->uc_mcontext.gregs;
    if(regs[REG_RIP]>=IMAGE_BASE&&regs[REG_RIP]<IMAGE_LIMIT&&handle11(s,regs))return;
    dprintf(2,"Unexpected signal %d at %lx address %p\n",n,(unsigned long)regs[REG_RIP],s->si_addr);
    _exit(32);
}
void mount11(uintptr_t create,uintptr_t start,uintptr_t handle,uintptr_t ro,uintptr_t end,uintptr_t bss,uintptr_t nx){
    init11(handle,bss);
    struct sigaction a={.sa_flags=SA_SIGINFO|SA_NODEFER,.sa_sigaction=page_signal};
    assert(!sigaction(SIGSEGV,&a,NULL));
    *(uint64_t*)nx=1ULL<<63;
    assert(((int(*)(uint64_t,uint64_t,uint64_t,uint64_t))create)(0,0,ro,end));
    sync11();
    assert(((int(*)(void))start)());
}
void end11(void){
    assert(pages11&&denials11==120);
    finish11();
}
void deny_once11(uintptr_t v){expected11=v;}
