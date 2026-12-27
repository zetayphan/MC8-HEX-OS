/* Host-only model. Guest code owns the allocator, access checks, tables,
 * fault handler and call recovery. Mirror the guest's supervisor mappings
 * into a private Linux process. A discarded frame keeps its old contents
 * in a memfd, so reuse really does require a kernel zero-fill. */
#define PRIVATE_BASE 0x60000000ul
#define PRIVATE_LENGTH 0x20000000ul
#define MASK11 0x000ffffffffff000ULL
static int backing11;
static uintptr_t trap11, bound11, expected11;
static unsigned pages11,denials11,reloads11;
static uint64_t *present11[256];
static unsigned char populated11[256];
static void init11(uintptr_t handle, uintptr_t end){
    trap11=handle;bound11=(end+4095)&~4095ul;
    pages11=denials11=reloads11=0;
    memset(present11,0,sizeof present11);
    memset(populated11,0,sizeof populated11);
    assert(mmap((void*)PRIVATE_BASE,PRIVATE_LENGTH,PROT_NONE,
                MAP_PRIVATE|MAP_ANONYMOUS|MAP_FIXED_NOREPLACE,-1,0)==(void*)PRIVATE_BASE);
    backing11=memfd_create("mc8-frames",MFD_CLOEXEC);
    assert(backing11>=0&&!ftruncate(backing11,BOOT_LIMIT));
}
static void sync11(void){
    uint64_t *root=(void*)TABLE_BASE,*pdp=(void*)(uintptr_t)(root[0]&MASK11);
    uint64_t *dir=(void*)(uintptr_t)(pdp[1]&MASK11);
    if(++reloads11==2)assert(!mprotect((void*)bound11,BOOT_LIMIT-bound11,PROT_NONE));
    for(unsigned i=0;i<256;i++){
        uint64_t *table=dir?(void*)(uintptr_t)(dir[256+i]&MASK11):NULL;
        if(present11[i]==table)continue;
        present11[i]=table;
        if(!populated11[i])continue;
        uintptr_t base=PRIVATE_BASE+(i<<21);
        if(!table){
            assert(!mprotect((void*)base,1<<21,PROT_NONE));
            continue;
        }
        populated11[i]=0;
        for(unsigned j=0;j<512;){
            if(!(table[j]&1)){j++;continue;}
            unsigned start=j;
            while(j<512&&(table[j]&1))j++;
            assert(!mprotect((void*)(base+4096*start),4096*(j-start),PROT_READ|PROT_WRITE));
            populated11[i]=1;
        }
    }
}
static int handle11(siginfo_t *si,greg_t *r){
    uint8_t *p=(void*)r[REG_RIP];
    uintptr_t v=(uintptr_t)si->si_addr;
    if(v>=PRIVATE_BASE&&v<PRIVATE_BASE+PRIVATE_LENGTH){
        uint64_t f[27]={[20]=14,[21]=r[REG_ERR]&2,[22]=r[REG_RIP],[23]=8,[25]=r[REG_RSP]};
        ((unsigned(*)(uint64_t*,uint64_t))trap11)(f,v);
        if(f[22]!=(uint64_t)r[REG_RIP]){
            denials11++;
            if(v==expected11)expected11=0;
            else if(v<0x7e000000ul){
                dprintf(2,"Unexpected private memory denial at %p for %lx\n",p,(unsigned long)v);
                _exit(31);
            }
        }
        r[REG_RIP]=f[22];
        return 1;
    }
    if(p[0]==15&&p[1]==0x22&&(p[2]&0xf8)==0xd8){
        sync11();r[REG_RIP]+=3;return 1;
    }
    if(p[0]==15&&p[1]==1&&p[2]==0x38){
        v=r[REG_RAX];assert(v>=PRIVATE_BASE&&v<PRIVATE_BASE+PRIVATE_LENGTH&&!(v&4095));
        unsigned i=(v-PRIVATE_BASE)>>21;
        uint64_t *leaf=present11[i];assert(leaf);
        uint64_t e=leaf[(v>>12)&511];uintptr_t frame=e&MASK11;
        assert((e&7)==3&&frame>=bound11&&frame<BOOT_LIMIT);
        assert(mmap((void*)v,4096,PROT_READ|PROT_WRITE,MAP_FIXED|MAP_SHARED,backing11,frame)==(void*)v);
        populated11[i]=1;pages11++;
        r[REG_RIP]+=3;return 1;
    }
    return 0;
}
static void finish11(void){
    printf("PASS guest page tables via host mappings: %u installs, %u CR3 loads, %u intercepted accesses\n",pages11,reloads11,denials11);
    assert(!munmap((void*)PRIVATE_BASE,PRIVATE_LENGTH));
    assert(!close(backing11));
}
