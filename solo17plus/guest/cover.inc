/* Local screen cover. A profile may opt into a persistent verifier.
   The app and disk model is shared. This gates normal UI transitions only. */
#include "lattice_hash.h"
enum { SESSION, ENROLL, ACCESS, REMOVE, SWITCH, ROUNDS=600000 };
static struct {
    unsigned mode,n,length,fail,op,progress;
    char entered[12],pin[12],name[25],path[64];
    uint64_t retry;
    uint8_t record[48],message[32];
    char ip[96],opad[96];
} cover;
static void pin_wipe(void *p,unsigned n){volatile char *s=p;while(n--)*s++=0;}
static int pin_record(const char *name,char *out){
    const char *prefix="profiles/pin-";
    unsigned n=0,j=0;
    while(*prefix)out[n++]=*prefix++;
    while(*name&&j++<24)out[n++]=*name++;
    out[n]=0;return ram_index(out);
}
static const char *pin_current(void){
    int k=ram_index("profiles/current");
    return k>=0&&!ramfiles[k].binary&&ramfiles[k].length<=24?ramfiles[k].data:"main";
}
int wm_pin_profile(unsigned op,const char *name){
    if(cover.mode)return 1;
    char path[64];int id=pin_record(name,path);
    if(id<0&&op!=ENROLL){
        if(op==REMOVE)print("No profile PIN to remove\n");
        return 0;
    }
    if(id>=0&&op==ENROLL){print("Use profile unpin before changing the PIN\n");return 1;}
    pin_wipe(&cover,sizeof cover);
    for(unsigned i=0;name[i]&&i<24;i++)cover.name[i]=name[i];
    pin_record(name,cover.path);
    cover.op=op;cover.mode=op==ENROLL?1:3;drag=0;dirty=1;
    return 1;
}
void wm_lock(void){
    if(!cover.mode&&!wm_pin_profile(ACCESS,pin_current())){
        cover.mode=cover.length?3:1;cover.n=0;drag=0;dirty=1;
    }
}
int wm_locked(void){return !!cover.mode;}
static void pin_sha(uint8_t *out,const char *input,unsigned bytes){
    char tmp[65];lab_digest(tmp,input,bytes);
    for(unsigned i=0;i<32;i++){
        int a=tmp[i*2],b=tmp[i*2+1];
        out[i]=16*(a>='a'?a-'a'+10:a-'0')+(b>='a'?b-'a'+10:b-'0');
    }
    pin_wipe(tmp,sizeof tmp);
}
static void pin_start(void){
    if(cover.op==ENROLL){
        /* Unique salt only. The clock fallback carries no secrecy guarantee. */
        unsigned a,b,c,d;__asm__ volatile("cpuid":"=a"(a),"=b"(b),"=c"(c),"=d"(d):"a"(1),"c"(0));
        for(unsigned n=0;n<2;n++){
            uint64_t v=0;unsigned char ok=0;
            if(c&(1u<<30))__asm__ volatile("rdrand %0; setc %1":"=r"(v),"=qm"(ok));
            if(!ok){unsigned lo,hi;__asm__ volatile("rdtsc":"=a"(lo),"=d"(hi));v=((uint64_t)hi<<32|lo)^timer_ticks^(keyboard_irqs<<20);}
            for(unsigned j=0;j<8;j++)cover.record[n*8+j]=(uint8_t)(v>>(8*j));
        }
    }else{
        int id=ram_index(cover.path);
        if(id<0||!ramfiles[id].binary||ramfiles[id].length!=48){cover.mode=4;return;}
        for(unsigned i=0;i<16;i++)cover.record[i]=(uint8_t)ramfiles[id].data[i];
    }
    for(unsigned i=0;i<64;i++){
        unsigned v=i<cover.n?cover.entered[i]:0;
        cover.ip[i]=v^0x36;cover.opad[i]=v^0x5c;
    }
    for(unsigned i=0;i<16;i++)cover.ip[i+64]=cover.record[i];
    for(unsigned i=0;i<4;i++)cover.ip[i+80]=i==3;
    pin_wipe(cover.record+16,32);pin_wipe(cover.pin,12);
    cover.progress=1;
}
static void pin_incorrect(void){
    if(++cover.fail>=3)cover.retry=timer_ticks+500;
}
int wm_pin_tick(void){
    if(!cover.progress)return 0;
    unsigned first=cover.progress;
    /* Advance PBKDF2-HMAC-SHA256 without blocking the desktop loop. */
    for(unsigned k=0;k<256&&cover.progress<=ROUNDS;k++){
        pin_sha((uint8_t*)cover.opad+64,cover.ip,cover.progress==1?84:96);
        pin_sha(cover.message,cover.opad,96);
        for(unsigned i=0;i<32;i++){
            cover.record[16+i]^=cover.message[i];cover.ip[64+i]=cover.message[i];
        }
        cover.progress++;
    }
    if(first/10000!=cover.progress/10000)dirty=1;
    if(cover.progress<=ROUNDS)return 1;
    cover.progress=0;dirty=1;
    pin_wipe(cover.ip,sizeof cover.ip);pin_wipe(cover.opad,sizeof cover.opad);pin_wipe(cover.message,sizeof cover.message);
    unsigned action=cover.op;
    if(action==ENROLL){
        print(ram_binary(cover.path,cover.record,48)?"Profile PIN set. Choose Save disk to keep it.\n":"No space for PIN\n");
    }else{
        int id=ram_index(cover.path);
        if(id<0||ramfiles[id].length!=48){cover.mode=4;return 0;}
        unsigned diff=0;for(unsigned i=0;i<48;i++)diff|=cover.record[i]^(uint8_t)ramfiles[id].data[i];
        pin_wipe(cover.record,sizeof cover.record);
        if(diff){pin_incorrect();return 0;}
        if(action==REMOVE){pin_wipe(ramfiles+id,sizeof *ramfiles);print("PIN removed. Choose Save disk to keep this change.\n");}
        if(action==SWITCH)lite_profile_resume(cover.name);
    }
    pin_wipe(&cover,sizeof cover);if(action!=ACCESS)wm_prompt();return 0;
}
void wm_pin_key(unsigned c){
    if(!cover.mode||timer_ticks<cover.retry||cover.progress)return;
    dirty=1;
    if(c==27&&(cover.mode<3||cover.op==REMOVE||cover.op==SWITCH)){
        pin_wipe(&cover,sizeof cover);return;
    }
    if(cover.mode==4)return;
    if(c==8||c==127){if(cover.n)cover.entered[--cover.n]=0;return;}
    if(c>='0'&&c<='9'&&cover.n<12){cover.entered[cover.n++]=c;return;}
    if(c!=10&&c!=13)return;
    if(cover.mode==1){
        if(cover.n<4)return;
        for(unsigned i=0;i<cover.n;i++)cover.pin[i]=cover.entered[i];
        cover.length=cover.n;cover.mode=2;
    }else if(cover.mode==3&&cover.op!=SESSION){
        if(cover.n<4)return;
        pin_start();
    }else{
        unsigned diff=cover.length^cover.n;
        for(unsigned i=0;i<12;i++)diff|=cover.pin[i]^cover.entered[i];
        if(cover.mode==2){
            if(diff){unsigned op=cover.op;pin_wipe(cover.pin,12);cover.length=0;cover.mode=1;cover.op=op;}
            else if(cover.op==ENROLL)pin_start();
            else cover.mode=3;
        }else if(!diff){cover.mode=0;cover.fail=0;cover.retry=0;}
        else pin_incorrect();
    }
    pin_wipe(cover.entered,12);cover.n=0;
}
static void wm_cover_draw(void){
    int w=fb->width,h=fb->height,x=w/2-178,y=h/2-80;
    rect(0,0,w,h,0x0a1326);rect(x,y,356,160,0x1b2640);
    rect(x,y,356,3,MINT);
    text(x+22,y+24,cover.op?"MC-8   /   PROFILE PIN":"MC-8   /   SCREEN LOCK",2,PAPER);
    if(cover.progress){
        text(x+22,y+62,cover.op==ENROLL?"Storing profile verifier":"Checking PIN",1,ICE);
        rect(x+22,y+88,312,6,0x354765);rect(x+22,y+88,312*cover.progress/ROUNDS,6,MINT);return;
    }
    text(x+22,y+62,cover.mode==4?"PIN record damaged. Check data disk":cover.mode==1?"Choose 4-12 digits":cover.mode==2?"Confirm PIN":
         cover.op==REMOVE?"Enter current PIN to remove":"Enter PIN to continue",1,ICE);
    for(unsigned i=0;i<12;i++)rect(x+22+25*i,y+88,17,6,i<cover.n?MINT:0x354765);
    if(cover.op)text(x+22,y+106,cover.name,1,ICE);
    text(x+22,y+128,cover.retry>timer_ticks?"Wait five seconds":cover.fail?"PIN did not match":cover.mode==3&&cover.op!=REMOVE&&cover.op!=SWITCH?
         "Enter to unlock":"Enter to continue, Esc to cancel",1,MUTE);
}
