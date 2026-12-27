#include "mc8_types.h"
/* BIOS only. Runs on the bootstrap stack before C globals are initialized.
   Require complete usable coverage and reject overlapping reserved intervals. */
int bios_covers(const volatile struct bios_mem *m,unsigned count, uint64_t end){
    uint64_t start=0x100000;
    if(!count||count>128||end<=start)return 0;
    for(unsigned i=0;i<count;i++){
        uint64_t base=m[i].base,n=m[i].length;
        if(!n||!(m[i].attr&1))continue;
        if(n>UINT64_MAX-base)return 0;
        if(m[i].type!=1&&base<end&&base+n>start)return 0;
    }
    for(unsigned tries=0;tries<count&&start<end;tries++){
        uint64_t next=start;
        for(unsigned i=0;i<count;i++){
            if(m[i].type!=1||!(m[i].attr&1))continue;
            uint64_t base=m[i].base,limit=base+m[i].length;
            if(base<=start&&limit>next)next=limit;
        }
        if(next==start)return 0;
        start=next;
    }
    return start>=end;
}
