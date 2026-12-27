#ifdef MC8_AUDIO14
#include "audio14.h"
#endif
#include "lab.h"
#include "m11.h"
#include "exec.h"
#include "storage.h"
#include "kernel.h"
#include "process.h"

void fs3stat(void) {
    unsigned n=0;
    for (unsigned i=0;i<MC_FILES;i++) n+=ramfiles[i].used;
    print("FILES: "); print_num(n); print("/4096   TEXT 8191   RAW 8192 BYTES\n");
    print("SNAPSHOT SECTORS: "); print_num(disk_span); print("\n");
}
void install_demo(void) {
    static const uint8_t demo[]={
        0x7f,0x45,0x4c,0x46,0x01,0x01,0x01,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x02,0x00,0x03,0x00,0x01,0x00,0x00,0x00,
        0x00,0x00,0x00,0x40,0x34,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x34,0x00,0x20,0x00,0x01,0x00,0x00,0x00,
        0x00,0x00,0x00,0x00,0x01,0x00,0x00,0x00,0x54,0x00,0x00,0x00,
        0x00,0x00,0x00,0x40,0x00,0x00,0x00,0x40,0x0c,0x00,0x00,0x00,
        0x0c,0x00,0x00,0x00,0x05,0x00,0x00,0x00,0x01,0x00,0x00,0x00,
        0xbb,0x15,0x00,0x00,0x00,0xb8,0x02,0x00,0x00,0x00,0xcd,0x80,
    };
    if (ram_binary("apps/demo.elf",demo,sizeof demo)) print("DEMO INSTALLED; SAVE TO COMMIT\n");
}
void disk_elf(const char *name) {
    static uint8_t b[MC_DATA];
    int n=ram_bytes(name,b,sizeof b);
    if (n<0) { print("FILE NOT FOUND OR INVALID ELF HEX\n"); return; }
    struct uproc p={0};
    if (!elf_load(b,(unsigned)n,&p)) { print("ELF REJECTED\n"); return; }
    unsigned r=urun(&p);
    if (r==1) { print("ELF EXIT: "); print_num(p.exit_code); print("\n"); }
    else if (r==3) print("ELF TIMEOUT\n");
    else print("ELF FAULT\n");
    ufree(&p);
}

/* Dedicated primary-master disk. X3 and X4 records both fit 259 sectors.
 * X3 media keep their original sector zero. Versioning the individual slots
 * permits a single safe upgrade commit with the old slot intact. */
unsigned disk_span=SNAP_SECTORS;
/* X7 stores a bounded record span in the high 24 bits of the format
 * word. The low byte is the on-disk version. Slot offsets stay fixed.
 * Only sectors up to the highest active record are hashed and written. */
static unsigned disk_slots=MC_FILES,committed_slots,active_sectors;
static unsigned slot_sectors(unsigned records){
    return (16+records*sizeof(struct mc_ramfile)+511)/512;
}
enum { X3_RECORD=MC_NAME+MC_DATA+4, X4_VERSION=4, SLOT_MAGIC=0x4d433846 };
_Static_assert(SNAP_SECTORS==66145 && sizeof(struct mc_ramfile)==8268,"X7 layout changed");
_Static_assert(sizeof ramfiles+16<=SNAP_SECTORS*512,"snapshot overflow");
uint8_t diskbuf[SNAP_SECTORS*512] __attribute__((aligned(4)));
unsigned diskgen,diskslot,diskready,recovery_mode;

static unsigned get32(const uint8_t *p) {
    return p[0] | (unsigned)p[1]<<8 | (unsigned)p[2]<<16 | (unsigned)p[3]<<24;
}
static void put32(uint8_t *p,unsigned x) {
    for (unsigned i=0;i<4;++i) p[i]=(uint8_t)(x>>(i*8));
}
static unsigned diskhash(void) {
    unsigned h=2166136261u;
    for (unsigned i=0;i<active_sectors*512;++i) if (i<8 || i>=12) h=(h^diskbuf[i])*16777619u;
    return h;
}
static unsigned text_length(const uint8_t *p) {
    unsigned n=0;
    while (n<MC_DATA && p[n]) ++n;
    return n;
}
static int valid_records(void) {
    unsigned format=get32(diskbuf+12);
    if (disk_slots==MC_FILES ? format!=(7u|(committed_slots<<8)) : disk_slots==1024 ? format!=6 : disk_slots==128 ? format!=5 : (format!=0 && format!=X4_VERSION)) return 0;
    unsigned stride=format?sizeof(struct mc_ramfile):X3_RECORD;
    for (unsigned i=0;i<committed_slots;++i) {
        const uint8_t *p=diskbuf+16+i*stride;
        const uint8_t *data=p+MC_NAME,*meta=data+MC_DATA;
        unsigned used=get32(meta);
        if (used>1 || p[MC_NAME-1]!=0) return 0;
        if (!used) continue;
        if (!ram_path((const char*)p)) return 0;
        for (unsigned j=0;j<i;++j) {
            const uint8_t *q=diskbuf+16+j*stride;
            if (get32(q+MC_NAME+MC_DATA) && str_eq((const char*)q,(const char*)p)) return 0;
        }
        if (!format) {
            if (data[MC_DATA-1]) return 0;
        } else {
            unsigned len=get32(meta+4),raw=get32(meta+8);
            if (raw>1 || len>MC_DATA) return 0;
            if (!raw && (len==MC_DATA || text_length(data)!=len)) return 0;
        }
    }
    return 1;
}
/* Preserve a read failure separately from a structurally invalid slot.
 * Do not overwrite a newer generation that could not be read on boot. */
static int read_error;
int diskread(unsigned slot) {
    if (slot>1) return 0;
    committed_slots=disk_slots;active_sectors=disk_span;
    for (unsigned i=0;i<active_sectors;++i) {
        if (!ata_sector(1+slot*disk_span+i,0,diskbuf+512*i)) {
            read_error=1;
            return 0;
        }
        if(!i&&disk_slots==MC_FILES){
            if(get32(diskbuf)!=SLOT_MAGIC||diskbuf[12]!=7)return 0;
            committed_slots=get32(diskbuf+12)>>8;
            if(committed_slots>disk_slots)return 0;
            active_sectors=slot_sectors(committed_slots);
        }
    }
    return get32(diskbuf)==SLOT_MAGIC && get32(diskbuf+4) &&
           get32(diskbuf+8)==diskhash() && valid_records();
}
int diskmagic(void) {
    const char prefix[]="MC8-DATA-X";
    for (unsigned i=0;i<sizeof prefix-1;++i) if (diskbuf[i]!=(uint8_t)prefix[i]) return 0;
    if (diskbuf[11] || diskbuf[10]<'3' || diskbuf[10]>'7') return 0;
    disk_span=diskbuf[10]=='7' ? SNAP_SECTORS : diskbuf[10]=='6' ? 16537 : diskbuf[10]=='5' ? 2068 : 259;
    disk_slots=diskbuf[10]=='7' ? MC_FILES : diskbuf[10]=='6' ? 1024 : diskbuf[10]=='5' ? 128 : 16;
    return 1;
}
static void restore(void) {
    unsigned format=get32(diskbuf+12);
    unsigned stride=format?sizeof(struct mc_ramfile):X3_RECORD;
    for (unsigned i=0;i<MC_FILES;++i) {
        const uint8_t *p=diskbuf+16+i*stride;
        struct mc_ramfile *f=&ramfiles[i];
        for (unsigned j=0;j<sizeof *f;++j) ((uint8_t*)f)[j]=0;
        if (i>=committed_slots || !get32(p+MC_NAME+MC_DATA)) continue;
        for (unsigned j=0;j<stride;++j) ((uint8_t*)f)[j]=p[j];
        if (!format) f->length=text_length(p+MC_NAME);
    }
}
#include "recovery17.inc"
void diskload(void) {
    diskready=0; diskgen=0; diskslot=1; read_error=0;
    if (!ata_sector(0,0,diskbuf) || !diskmagic()) return;
    for (unsigned s=0;s<2;++s) if (diskread(s)) {
        unsigned gen=get32(diskbuf+4);
        if(disk_slots==MC_FILES)vm_checkpoint17(diskbuf,active_sectors*512,gen);
        if(gen<=diskgen)continue;
        diskgen=get32(diskbuf+4); diskslot=s;
        restore();
    }
    diskready=!read_error;
    if (read_error) print("DISK READ ERROR - SAVES DISABLED\n");
}
void disksave(void) {
    if (recovery_mode) { print("RECOVERY: SAVE DISABLED\n"); return; }
    if (!diskready || !ata_sector(0,0,diskbuf) || !diskmagic()) {
        print("NO MC8 DATA DISK\n"); return;
    }
    for (unsigned i=disk_slots;i<MC_FILES;++i) if (ramfiles[i].used) {
        print("LEGACY DISK TOO SMALL. SAVE REQUIRES A LARGER DISK.\n");return;
    }
    if (diskgen==0xffffffffu) { print("GENERATION LIMIT\n"); return; }
    committed_slots=disk_slots;
    if(disk_slots==MC_FILES)while(committed_slots&&!ramfiles[committed_slots-1].used)committed_slots--;
    active_sectors=disk_slots==MC_FILES?slot_sectors(committed_slots):disk_span;
    for (unsigned i=0;i<active_sectors*512;++i) diskbuf[i]=0;
    put32(diskbuf,SLOT_MAGIC); put32(diskbuf+4,diskgen+1); put32(diskbuf+12,disk_slots==MC_FILES?(7u|(committed_slots<<8)):disk_slots==1024?6:disk_slots==128?5:X4_VERSION);
    for (unsigned i=0;i<MC_FILES;++i) if (ramfiles[i].used) {
        const struct mc_ramfile *f=&ramfiles[i];
        if (f->length>MC_DATA) { print("INVALID FILE LENGTH\n"); return; }
        uint8_t *p=diskbuf+16+i*sizeof *f;
        for (unsigned j=0;j<MC_NAME;++j) p[j]=(uint8_t)f->name[j];
        for (unsigned j=0;j<f->length;++j) p[MC_NAME+j]=(uint8_t)f->data[j];
        uint8_t *meta=p+MC_NAME+MC_DATA;
        put32(meta,1); put32(meta+4,f->length); put32(meta+8,f->binary);
    }
    if (!valid_records()) { print("INVALID RAM SNAPSHOT\n"); return; }
    unsigned expected=diskhash();
    put32(diskbuf+8,expected);
    unsigned s=diskslot^1, base=1+s*disk_span;
    for (unsigned i=1;i<active_sectors;++i)
        if (!ata_sector(base+i,1,diskbuf+512*i)) { print("SAVE BODY FAILED\n"); return; }
    if (!ata_flush()) { print("SAVE BODY FLUSH FAILED\n"); return; }
    if (!ata_sector(base,1,diskbuf)) { print("SAVE HEADER FAILED\n"); return; }
    if (!ata_flush()) { print("SAVE HEADER FLUSH FAILED - COMMIT UNCERTAIN\n"); return; }
    if (!diskread(s) || get32(diskbuf+4)!=diskgen+1 || get32(diskbuf+8)!=expected) {
        print("SAVE VERIFY FAILED\n"); return;
    }
    ++diskgen; diskslot=s;
    save_point17();
    m11_event(1,1,M11_Q/2);
    print("SAVED TO MC8 DISK\n");
#ifdef MC8_AUDIO14
    audio14_notify();
#endif
}

void recovery_status(void) {
    print("RECOVERY: SAVE DISABLED; RECOVERLOAD REPLACES UNSAVED FILES\n");
    if (!ata_sector(0,0,diskbuf) || !diskmagic()) { print("NO MC8 DISK\n"); return; }
    for (unsigned s=0;s<2;++s) {
        print("SNAPSHOT "); print_num(s);
        if (diskread(s)) {
            print(disk_slots==MC_FILES?" X7 GENERATION ":disk_slots==1024?" X6 GENERATION ":disk_slots==128?" X5 GENERATION ":get32(diskbuf+12)?" X4 GENERATION ":" X3 GENERATION ");
            print_num(get32(diskbuf+4)); print("\n");
        } else print(" INVALID OR EMPTY\n");
    }
}
void recover_load(void) {
    if (!ata_sector(0,0,diskbuf) || !diskmagic()) { print("NO MC8 DISK\n"); return; }
    unsigned best=0,slot=0;
    read_error=0;
    for (unsigned s=0;s<2;s++) if (diskread(s) && get32(diskbuf+4)>best) {
        best=get32(diskbuf+4); slot=s;
    }
    if (!best || !diskread(slot) || get32(diskbuf+4)!=best) {
        print("NO VALID SNAPSHOT; RAM UNCHANGED\n"); return;
    }
    restore();
    diskgen=best; diskslot=slot; diskready=!read_error;
    print("RECOVERED GENERATION "); print_num(best); print("\n");
    if (read_error) print("DISK READ ERROR - SAVES DISABLED\n");
}
void hardening_test(void) {
    unsigned before=allocated_pages;
    void *p=alloc_page();
    int ok=0;
    if (p) {
        int a=!free_page((uint8_t*)p+1), b=free_page(p), c=!free_page(p);
        ok=a && b && c && allocated_pages==before;
    }
    check(CORE,ok,"INVALID FREE AND PAGE BALANCE");
    check(CORE,!kmalloc((size_t)-1) && !kmalloc(0),"HEAP SIZE VALIDATION");
}
