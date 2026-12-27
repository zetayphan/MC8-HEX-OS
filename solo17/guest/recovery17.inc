/* Rotating host checkpoints contain only a bounded X7 commit. No new disk
   format. Recheck layout, checksum and all paths before offering restore. */
extern int vm_checkpoint17(const uint8_t *,unsigned,unsigned);
extern unsigned vm_get_point17(unsigned,uint8_t *,unsigned);
extern int vm_safety17(void);
extern void vm_restored17(void);
static unsigned points17[3],point_sizes17[3];
static int point_failed17;
unsigned generation17(unsigned i){return i<3?points17[i]:0;}
unsigned files_at17(unsigned i){return i<3?point_sizes17[i]:0;}
int checkpoint_failed17(void){return point_failed17;}
static int check_point17(unsigned i){
    unsigned len=vm_get_point17(i,diskbuf,sizeof diskbuf);
    if(len<512||get32(diskbuf)!=SLOT_MAGIC||!get32(diskbuf+4)||diskbuf[12]!=7)return 0;
    unsigned slots=get32(diskbuf+12)>>8;
    if(slots>MC_FILES||slot_sectors(slots)*512!=len||disk_slots!=MC_FILES)return 0;
    committed_slots=slots;active_sectors=len/512;
    return get32(diskbuf+8)==diskhash()&&valid_records();
}
void scan_points17(void){
    unsigned last=committed_slots,sectors=active_sectors;
    for(unsigned i=0;i<3;i++){
        points17[i]=point_sizes17[i]=0;
        if(check_point17(i)){
            points17[i]=get32(diskbuf+4);
            for(unsigned k=0;k<committed_slots;k++)
                if(get32(diskbuf+16+k*sizeof(struct mc_ramfile)+MC_NAME+MC_DATA))point_sizes17[i]++;
        }
    }
    committed_slots=last;active_sectors=sectors;
}
static void save_point17(void){
    if(!diskgen||disk_slots!=MC_FILES)return;
    unsigned slot=(diskgen-1)%3;
    point_failed17=!vm_checkpoint17(diskbuf,active_sectors*512,diskgen);
    if(point_failed17){print("AUTO SNAPSHOT FAILED. Disk save is intact.\n");return;}
    points17[slot]=diskgen;point_sizes17[slot]=0;
    for(unsigned i=0;i<committed_slots;i++)point_sizes17[slot]+=!!ramfiles[i].used;
}
int restore_point17(unsigned i,unsigned shown){
    if(i>=3||!shown||!diskready||diskgen==0xffffffffu||recovery_mode||
       disk_slots!=MC_FILES||!check_point17(i)||get32(diskbuf+4)!=shown)return 0;
    /* Never overwrite the current valid disk slot. First preserve a
       byte-for-byte, verified rollback file in the profile. */
    if(!vm_safety17())return -1;
    unsigned target=diskslot^1,base=1+disk_span*target;
    put32(diskbuf+4,diskgen+1);
    unsigned hash=diskhash();
    put32(diskbuf+8,hash);
    for(unsigned j=1;j<active_sectors;j++)
        if(!ata_sector(base+j,1,diskbuf+512*j))return -2;
    if(!ata_flush()||!ata_sector(base,1,diskbuf)||!ata_flush()||
       !diskread(target)||get32(diskbuf+4)!=diskgen+1||get32(diskbuf+8)!=hash)return -2;
    diskgen++;diskslot=target;
    print("RECOVERY COMPLETE. RESTARTING SOLO.\n");
    vm_restored17();return 1;
}
