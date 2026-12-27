/* MC-8 Solo host adaptation. Windows supplies demand-zero backing for
   the image. Guard pages mark the ends of all private data ranges.
   Strict mode also switches the access rights on entry to each app.
   These diagnostics apply within one trusted worker process. */
#include "kernel.h"
#include "appspace.h"
#include "../machine.h"
#define REGION(s) extern unsigned char __##s##11[],__##s##_end11[]
REGION(projects);REGION(studio);REGION(lab);REGION(terminal);
REGION(lattice);REGION(nexus);REGION(omni);REGION(temp);REGION(lite);
extern unsigned app11_project_size(void);
#define PAGE 4096u
#define SLOT 0x200000u
struct span {unsigned char *addr;uint64_t size;unsigned owner,open;};
static struct span span[11];
static unsigned count,strict,active=A_SYSTEM,started;
static struct app_call *call;
static const char *const names[]={"Studio","Terminal","Lab","Nexus","Omniverse","Lite","System","Broker","Lattice"};
static int allow(unsigned id,unsigned owner){
    if(owner==A_SHARED)return id<=A_LAB||id==A_BROKER;
    if(id==A_BROKER)return owner<=A_LAB;
    return id==owner;
}
static int add(unsigned char *a,uint64_t size,unsigned owner){
    uintptr_t va=(uintptr_t)a;
    if(!size||count>=11||(va|size)&4095||va+size+PAGE<=va)return 0;
    for(unsigned i=0;i<count;i++){
        uintptr_t b=(uintptr_t)span[i].addr;
        if(va<b+span[i].size+PAGE&&b<va+size+PAGE)return 0;
    }
    if(!vm_protect(a+size,PAGE,0))return 0;
    span[count++]=(struct span){a,size,owner,1};
    return 1;
}
static void select_app(unsigned id){
    active=id;
    if(!strict)return;
    for(unsigned i=0;i<count;i++){
        struct span *p=span+i;
        unsigned want=allow(id,p->owner);
        if(want==p->open)continue;
        if(!vm_protect(p->addr,p->size,want))vm_fatal();
        p->open=want;
    }
}
static void set_mode(unsigned guard){
    if(guard){strict=1;select_app(A_SYSTEM);return;}
    for(unsigned i=0;i<count;i++)if(!span[i].open){
        if(!vm_protect(span[i].addr,span[i].size,1))vm_fatal();
        span[i].open=1;
    }
    strict=0;active=A_SYSTEM;
}
static int verify(void){
    for(unsigned i=0;i<count;i++){
        struct span *r=span+i;
        unsigned want=!strict||allow(active,r->owner);
        if(want!=r->open||!vm_perms(r->addr,r->size,want)||!vm_perms(r->addr+r->size,PAGE,0))return 0;
    }
    return count==11;
}
int mc8_memory_check(void){
    return started&&active==A_SYSTEM&&!call&&verify();
}
int app11_start(void){
    unsigned bytes=(app11_project_size()+PAGE-1)&~(PAGE-1);
    if(started||bytes>SLOT-PAGE||(uintptr_t)__projects_end11-(uintptr_t)__projects11!=3*SLOT)return 0;
    for(unsigned i=0;i<3;i++)if(!add(__projects11+SLOT*i,bytes,i))return 0;
#define ADD(s,id) if(!add(__##s##11,(uintptr_t)__##s##_end11-(uintptr_t)__##s##11,id))return 0
    ADD(studio,A_STUDIO);ADD(terminal,A_TERM);ADD(lab,A_LAB);
    ADD(lattice,A_SHARED);ADD(nexus,A_NEXUS);ADD(omni,A_OMNI);
    ADD(temp,A_LITE);ADD(lite,A_LITE);
#undef ADD
    started=1;
    return mc8_memory_check();
}
int app11_enter(struct app_call *c,unsigned id){
    if(!started||id>A_BROKER||id==A_SYSTEM)return 0;
    c->parent=call;c->from=active;c->to=id;call=c;
    if(active!=id)select_app(id);
    return 1;
}
void app11_leave(struct app_call *c){
    if(call!=c)return;
    call=c->parent;
    if(active!=c->from)select_app(c->from);
}
static int guard_test(void){
    if(!mc8_memory_check())return 0;
    unsigned old=strict,checks=0;
    set_mode(1);
    for(unsigned app=0;app<6;app++){
        select_app(app);
        if(!verify())break;
        for(unsigned peer=0;peer<6;peer++)if(peer!=app){
            unsigned found=0;
            for(unsigned i=0;i<count;i++)if(span[i].owner==peer){
                if(!vm_perms(span[i].addr,span[i].size,0))break;
                found++;
            }
            checks+=found!=0;
        }
    }
    set_mode(old);
    return checks==30&&mc8_memory_check();
}
int app_guard_check19(void){return guard_test();}
void app11_command(const char *s){
    if(!started||call){print("Use !appmem from the running desktop\n");return;}
    if(str_eq(s,"check")){print(mc8_memory_check()?"APP MAPS OK\n":"APP MAP CHECK FAILED\n");return;}
    if(str_eq(s,"test")){
        print(guard_test()?"SOLO GUARD PASS 30 PEER CHECKS\n":"SOLO GUARD CHECK FAILED\n");return;
    }
    if(str_eq(s,"guard on")||str_eq(s,"guard off"))set_mode(str_eq(s,"guard on"));
    else if(str_eq(s,"trim")){
        if(!mc8_memory_check()){print("APP MAP CHECK FAILED\n");return;}
        print(vm_trim()?"Windows working set trim requested\n":"Host trim unavailable\n");
    }else if(*s){print("!appmem check / test / trim / guard on / guard off\n");return;}
    print("Solo / 11 guard pages / app switching ");
    print(strict?"ON\n":"OFF\n");
    print("Virtual data in KiB / Windows manages resident pages\n");
    for(unsigned j=0;j<=A_SHARED;j++){
        uint64_t bytes=0;
        for(unsigned i=0;i<count;i++)if(span[i].owner==j)bytes+=span[i].size;
        if(bytes){print(names[j]);print("  ");print_num(bytes/1024);print("\n");}
    }
}
