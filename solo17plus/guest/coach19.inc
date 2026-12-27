/* VXi11 tools run in the serial desktop loop. An explicit button confirms
   each write. Neither model text nor a recalled note enters the dispatcher. */
#include "asm18.h"
extern int wb_open19(const char *);
extern const char *wb_review19(void);
enum { VX_PINS=8,VX_TEXT=832 };
struct vx_notes19 {
    uint32_t magic;
    unsigned count;
    char item[VX_PINS][VX_TEXT];
    uint32_t checksum;
};
static const char vx_file19[]="sys19/pins.bin";
static char vx_next19[VX_TEXT];
static unsigned vx_before19;
static int vx_draft19(const char *name){
    for(unsigned i=0;i<16;i++){
        char path[MC_NAME];if(lite_find16(i,path,0,0)&&str_eq(path,name))return 1;
    }
    return 0;
}
static unsigned vx_hash19(const struct vx_notes19 *v){
    return vx_check17((const uint8_t*)v,sizeof *v-4);
}
static int vx_notes19(struct vx_notes19 *v){
    *v=(struct vx_notes19){.magic=0x31315856u};
    int i=ram_index(vx_file19);
    if(i<0)return 1;
    if(!ramfiles[i].binary||ramfiles[i].length!=sizeof *v)return 0;
    for(unsigned j=0;j<sizeof *v;j++)((uint8_t*)v)[j]=(uint8_t)ramfiles[i].data[j];
    if(v->magic!=0x31315856u||v->count>VX_PINS||v->checksum!=vx_hash19(v))return 0;
    for(unsigned j=0;j<v->count;j++){
        if(!v->item[j][0]||v->item[j][VX_TEXT-1])return 0;
        for(const char *p=v->item[j];*p;p++)if(*p!='\n'&&(*p<32||*p>126))return 0;
    }
    return 1;
}
static int vx_commit19(void){
    struct vx_notes19 v;
    if(!vx_notes19(&v)||vx_hash19(&v)!=vx_before19||vx_draft19(vx_file19))return 0;
    if(offer17==VX_CONFIRM_PIN19){
        if(v.count==VX_PINS||!*vx_next19||provider_contains18(vx_next19))return 0;
        append(v.item[v.count++],VX_TEXT,0,vx_next19);
    }else if(offer17==VX_CONFIRM_FORGET19){
        v=(struct vx_notes19){.magic=0x31315856u};
    }else return 0;
    v.checksum=vx_hash19(&v);
    int i=ram_index(vx_file19);
    if(i<0)return ram_binary(vx_file19,(const uint8_t*)&v,sizeof v);
    for(unsigned j=0;j<sizeof v;j++)ramfiles[i].data[j]=((const char*)&v)[j];
    return 1;
}
static int vx_create19(char *path){
    if(!*vx_next19||provider_contains18(vx_next19))return 0;
    struct program18 p;
    if(!assemble18(&p,vx_next19))return 0;
    for(unsigned k=1;k<=MC_FILES+17;k++){
        unsigned n=append(path,MC_NAME,0,"workbench/generated-");
        n=decimal(path,MC_NAME,n,k);append(path,MC_NAME,n,".asm");
        if(ram_index(path)>=0||vx_draft19(path))continue;
        unsigned len=0;while(vx_next19[len])len++;
        if(!ram_binary(path,(const uint8_t*)vx_next19,len))return 0;
        int i=ram_index(path);
        if(i<0)return 0;
        ramfiles[i].binary=0;
        return wb_open19(path);
    }
    return 0;
}
int vxi_confirm19(void){
    if(!turn_count15||offer17<VX_CONFIRM_CODE19||offer17>VX_CONFIRM_FORGET19)return 0;
    struct vxi_turn15 *turn=&turns15[(next_turn15+VX_HISTORY15-1)%VX_HISTORY15];
    char path[MC_NAME];
    int code=offer17==VX_CONFIRM_CODE19;
    int ok=code?vx_create19(path):vx_commit19();
    if(!ok)append(turn->answer,CALC_CAP,0,"Unable to save. Check for conflicting edits or full storage and try again.");
    else if(code){
        unsigned n=append(turn->answer,CALC_CAP,0,"Created ");
        n=append(turn->answer,CALC_CAP,n,path);
        append(turn->answer,CALC_CAP,n,". Inspect the source and use Step or Run in F7. Save disk to keep this program.");
    }else append(turn->answer,CALC_CAP,0,offer17==VX_CONFIRM_PIN19?
        "Pinned. Select Save disk to keep this note. Ask Recall to read it.":
        "Pins cleared from the active workspace. Select Save disk to commit. Previous backups and chat archives may retain copies.");
    offer17=0;revision17++;
    for(unsigned j=0;j<sizeof vx_next19;j++)vx_next19[j]=0;
    return ok?(code?2:1):0;
}
static const char *vx_preview_pin19(char *out){
    struct vx_notes19 v;
    if(!vx_notes19(&v)){
        append(out,CALC_CAP,0,"The guest memory file is invalid or occupied. No changes made.");
    }else if(v.count>=VX_PINS){
        append(out,CALC_CAP,0,"Memory has eight pins. Review them with Recall. Use Forget pins to clear the active set before pinning again.");
    }else if(!*vx_next19||provider_contains18(vx_next19)){
        append(out,CALC_CAP,0,"Only nonempty notes without provider keys can be pinned.");
    }else{
        unsigned n=append(out,CALC_CAP,0,"Pin this text locally?\n\n");
        n=append(out,CALC_CAP,n,vx_next19);
        append(out,CALC_CAP,n,"\n\nPins are stored in the guest disk when saved. Keep private data out of notes. Providers never receive them automatically.");
        vx_before19=vx_hash19(&v);
        offer17=VX_CONFIRM_PIN19;
    }
    return "Memory preview";
}
int vxi_pin19(unsigned age){
    const struct vxi_turn15 *t=vxi_turn15(age);
    if(offer17||!t||t==waiting17)return 0;
    unsigned n=append(vx_next19,VX_TEXT,0,t->question);
    n=append(vx_next19,VX_TEXT,n,"\n");
    unsigned at=append(vx_next19,VX_TEXT,n,t->answer);
    if(t->answer[at-n])append(vx_next19,VX_TEXT,VX_TEXT-5," ...");
    struct vxi_turn15 *dest=&turns15[next_turn15];
    if(dest==waiting17)waiting17=0;
    append(dest->question,sizeof dest->question,0,"Pin this exchange");
    dest->source=vx_preview_pin19(dest->answer);
    next_turn15=(next_turn15+1)%VX_HISTORY15;
    if(turn_count15<VX_HISTORY15)turn_count15++;
    revision17++;return 1;
}
static const char *vx_memory19(const char *q,const char *original,char *out){
    const char *arg=match(original,"remember");
    if(arg&&*arg){
        append(vx_next19,VX_TEXT,0,arg);
        return vx_preview_pin19(out);
    }
    const char *key=match(q,"recall");
    int forget=str_eq(q,"forget pins")||str_eq(q,"forget all pins");
    if(!key&&!forget&&!str_eq(q,"my pins")&&!str_eq(q,"what do you remember"))return 0;
    struct vx_notes19 v;
    if(!vx_notes19(&v)){
        append(out,CALC_CAP,0,"Memory file invalid. Inspect sys19/pins.bin in Files. No changes made.");
        return "Memory error";
    }
    if(!v.count){
        append(out,CALC_CAP,0,"No pinned memories. Use Pin Q&A on a reply or ask Remember followed by a short note. Pins require confirmation.");
    }else if(forget){
        vx_before19=vx_hash19(&v);offer17=VX_CONFIRM_FORGET19;
        append(out,CALC_CAP,0,"Clear all active pins? Older recovery points, chats and exports will keep their own copies. Save disk afterwards.");
    }else{
        unsigned n=append(out,CALC_CAP,0,"Pinned memory   /   ");
        n=decimal(out,CALC_CAP,n,v.count);
        n=append(out,CALC_CAP,n," of 8 slots\n\n");
        unsigned shown=0;
        for(unsigned j=0;j<v.count;j++){
            if(key&&*key&&!contains(v.item[j],key))continue;
            n=decimal(out,CALC_CAP,n,j+1);n=append(out,CALC_CAP,n,".  ");
            if(provider_contains18(v.item[j]))n=append(out,CALC_CAP,n,"[hidden]");
            else{
                const char *s=v.item[j];unsigned k=0,lim=key&&*key?760:232;
                if(n+lim+180>CALC_CAP)lim=232;
                while(s[k]&&k<lim&&n+1<CALC_CAP)out[n++]=s[k++];
                out[n]=0;
                if(s[k])n=append(out,CALC_CAP,n,"...");
            }
            n=append(out,CALC_CAP,n,"\n\n");shown++;
        }
        if(!shown)n=append(out,CALC_CAP,n,"No matching pins.\n");
        append(out,CALC_CAP,n,"Ask Recall plus a keyword to narrow the list or Forget pins to reset memory. Clearing chat leaves these pins intact.");
    }
    return "Pinned memory";
}
static int vx_u19(const char **src,unsigned *v,unsigned max){
    const char *s=*src;unsigned n=0;
    if(!s||*s<'0'||*s>'9')return 0;
    while(*s>='0'&&*s<='9'){n=n*10+(*s++-'0');if(n>max)return 0;}
    if(*s&&*s!=' ')return 0;
    while(*s==' ')s++;
    *src=s;*v=n;return 1;
}
static const char *vx_asm19(const char *q,char *out){
    const char *s=match(q,"generate asm");
    if(!s)s=match(q,"write asm");
    if(!s)s=match(q,"generate code");
    if(!s)return 0;
    struct m11_metrics m;m11_measure(&m);
    unsigned node=m.peak_word/M11_COMPONENTS,ch=m.peak_word%M11_COMPONENTS,steps=16;
    const char *next;int studio=0;
    if((next=match(s,"studio"))){studio=1;s=next;}
    if((next=match(s,"node"))){s=next;if(!vx_u19(&s,&node,M11_NODES-1))goto bad;}
    if((next=match(s,"channel"))){s=next;if(!vx_u19(&s,&ch,M11_COMPONENTS-1))goto bad;}
    if((next=match(s,"steps"))){s=next;if(!vx_u19(&s,&steps,1024)||!steps)goto bad;}
    if(*s)goto bad;
    char pair[48];unsigned n=decimal(pair,sizeof pair,0,node);
    n=append(pair,sizeof pair,n,", ");decimal(pair,sizeof pair,n,ch);
    n=append(vx_next19,VX_TEXT,0,"READ R0, ");
    n=append(vx_next19,VX_TEXT,n,pair);
    n=append(vx_next19,VX_TEXT,n,studio?"\nSTUDIO R1, 0\nAND R1, 0xFFFF\nADD R1, 16384":"\nMOV R1, 32768");
    n=append(vx_next19,VX_TEXT,n,"\nPULSE ");n=append(vx_next19,VX_TEXT,n,pair);
    n=append(vx_next19,VX_TEXT,n,", R1\nSTEP ");n=decimal(vx_next19,VX_TEXT,n,steps);
    n=append(vx_next19,VX_TEXT,n,"\nREAD R2, ");n=append(vx_next19,VX_TEXT,n,pair);
    n=append(vx_next19,VX_TEXT,n,"\nCOPY R3, R0\nMUL R3, -1\nSUM R3, R2\n");
    unsigned len=append(out,CALC_CAP,0,"MC-8 ASM template   /   R0 before, R2 after, R3 raw change modulo 2^32.\n\n");
    len=append(out,CALC_CAP,len,vx_next19);
    append(out,CALC_CAP,len,"\nCreate a new source in F7? Only Run or Step changes the live experiment.");
    offer17=VX_CONFIRM_CODE19;return "Program preview";
bad:
    append(out,CALC_CAP,0,"Use Generate ASM node 12 channel 5 steps 16 or Generate ASM studio. Nodes are 0 to 511, channels 0 to 63 and steps 1 to 1024.");
    return "Template help";
}
static const char *vx_check19(char *out){
    const char *source=wb_review19();
    struct program18 p;
    if(!source||!*source){append(out,CALC_CAP,0,"No active source in F7. Try Generate ASM.");return "Workbench check";}
    unsigned n=0;
    if(!assemble18(&p,source)){
        n=append(out,CALC_CAP,n,"Assembly stopped on line ");n=decimal(out,CALC_CAP,n,p.errline);
        n=append(out,CALC_CAP,n,". ");n=append(out,CALC_CAP,n,p.error);
        n=append(out,CALC_CAP,n,"\n\n");
        const char *help=contains(p.error,"address")?"Use READ R1, 12, 3 to sample node 12, channel 3. STEP takes 1 to 1024 ticks.":
            contains(p.error,"Unknown")?"Check the opcode. For a constant, try MOV R0, 42. For a register, try COPY R0, R1.":
            contains(p.error,"2048")?"Reduce the total STEP counts. Each PULSE adds one tick.":
            "Check the argument order and bounds. Registers run from R0 to R7, nodes 0 to 511 and channels 0 to 63.";
        append(out,CALC_CAP,n,help);return "Workbench check";
    }
    unsigned before=0,words=0,ticks=0,pulses=0,reads=0,warn=0,cell=0;
    for(unsigned k=0;k<p.count;k++){
        const struct op18 *i=p.ops+k;
        int read=-1;
        if(i->code==7){ticks++;pulses++;read=i->c;}
        else if(i->code==8)ticks+=i->a;
        else{
            if(i->code==6)reads++;
            if(i->code>=9&&i->code<=11)cell++;
            if(i->code==12||i->code==13)read=i->b;
            if((i->code>=1&&i->code<=5)||i->code>=13)if(!(words&(1u<<i->a))&&!warn)warn=i->line;
            before=words;words|=1u<<i->a;
        }
        if(read>=0&&!((i->code==7?words:before)&(1u<<read))&&!warn)warn=i->line;
    }
    n=append(out,CALC_CAP,n,"Workbench source assembled. No code ran.\n\nInstructions   ");
    n=decimal(out,CALC_CAP,n,p.count);
    n=append(out,CALC_CAP,n,"    M14 ticks   ");n=decimal(out,CALC_CAP,n,ticks);
    n=append(out,CALC_CAP,n,"\nPulses   ");n=decimal(out,CALC_CAP,n,pulses);n=append(out,CALC_CAP,n,"    M14 reads   ");n=decimal(out,CALC_CAP,n,reads);
    n=append(out,CALC_CAP,n,"    App cell reads   ");n=decimal(out,CALC_CAP,n,cell);
    if(warn){
        n=append(out,CALC_CAP,n,"\n\nLine ");n=decimal(out,CALC_CAP,n,warn);
        n=append(out,CALC_CAP,n," reads an initial zero. If unintended, initialize that register first.");
    }
    if(ticks)n=append(out,CALC_CAP,n,"\n\nRun changes M14. Save a baseline in F8 before testing.");
    if(pulses&&!reads)n=append(out,CALC_CAP,n," Add READ after the pulse to inspect the result.");
    if(!ticks&&!reads)n=append(out,CALC_CAP,n,"\nTry a breakpoint before the last instruction and inspect each register.");
    return "Workbench check";
}
static const char *coach19(const char *q,const char *original,char *out){
    const char *r=vx_memory19(q,original,out);
    if(r)return r;
    r=vx_asm19(q,out);if(r)return r;
    if(str_eq(q,"debug workbench")||str_eq(q,"review workbench")||str_eq(q,"debug asm"))return vx_check19(out);
    if(str_eq(q,"plan experiment")||str_eq(q,"recommend experiment")){
        struct m11_metrics m;m11_measure(&m);
        unsigned addr=m.anomalies?m.first_anomaly:m.peak_word;
        unsigned n=append(out,CALC_CAP,0,"Proposed experiment   /   Studio to M14 to Nexus\n\n");
        n=append(out,CALC_CAP,n,"Studio has ");n=decimal(out,CALC_CAP,n,studio_cell_count());
        n=append(out,CALC_CAP,n," cells. M14 tick ");n=decimal(out,CALC_CAP,n,m.tick);
        n=append(out,CALC_CAP,n,m.anomalies?" shows flags. Start with the first flagged word.":" has no flags. Start with a peak word.");
        n=append(out,CALC_CAP,n,"\n\n1. Mark a snapshot in F8. Ask me to\nGenerate ASM studio node ");
        n=decimal(out,CALC_CAP,n,addr/M11_COMPONENTS);n=append(out,CALC_CAP,n," channel ");n=decimal(out,CALC_CAP,n,addr%M11_COMPONENTS);
        n=append(out,CALC_CAP,n,m.anomalies?" steps 2":" steps 16");
        n=append(out,CALC_CAP,n,"\n2. Review the preview and create the program. Step through the pulse in F7.\n3. Choose Plot Nexus to compare R0 with R2. Check the signed register values in the CSV.");
        if(!diskready)n=append(out,CALC_CAP,n,"\n\nNo data disk is available. Export results before closing.");
        if(m.peer_changes)n=append(out,CALC_CAP,n,"\nThe control has diverged. Inspect the selected control before adding more pulses.");
        return "Experiment plan";
    }
    return 0;
}
