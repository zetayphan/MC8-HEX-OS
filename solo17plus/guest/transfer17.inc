#include "blob.h"
extern int vm_import17(uint8_t *,unsigned,char *);
extern int vm_import_next18(uint8_t *,unsigned,char *);
extern unsigned quota18(void);
extern int vm_export17(const uint8_t *,unsigned,const char *);
static uint8_t transfer17[MC_DATA*1000];
static int file_below18(const char *path,const char *parent){
    while(*parent&&*path==*parent){path++;parent++;}
    return !*parent&&*path=='/';
}
static int file_collision17(const char *name,unsigned n){
    char label[MC_NAME],part[MC_NAME];
    for(int i=0;i<MC_FILES;i++)if(ramfiles[i].used&&file_below18(ramfiles[i].name,name))return 1;
    for(unsigned j=0;j<16;j++)
        if(lite_find16(j,label,0,0)&&(file_below18(label,name)||file_below18(name,label)))return 1;
    for(unsigned i=0;i<=n/MC_DATA&&i<1000;i++){
        if(!mc_blob_name(part,name,i)||ram_index(part)>=0)return 1;
        for(unsigned j=0;j<16;j++)
            if(lite_find16(j,label,0,0)&&str_eq(label,part))return 1;
    }
    return 0;
}
static int fm_room18(unsigned records){
    unsigned used=0;
    for(int i=0;i<MC_FILES;i++)used+=!!ramfiles[i].used;
    return records+used<=quota18()&&records+used<=MC_FILES;
}
static const char *win_import_one18(int n,const char *leaf,char *name){
    if(n<0)return n==-3?"Import limit is 8,192,000 bytes.":"Could not read this Windows file.";
    if(!fm_room18(n?(n+MC_DATA-1)/MC_DATA:1))return "Not enough guest storage. Check F11.";
    if(ram_index("imports")>=0)return "Rename the file named imports before importing.";
    if(!*leaf||str_eq(leaf,".lite-dir"))return "Reserved or empty filename.";
    for(unsigned k=0;k<=MC_FILES+16;k++){
        unsigned j=8;
        if(k){j+=quick_num16(name+j,k);name[j++]='-';}
        for(unsigned i=0;leaf[i];i++)name[j++]=leaf[i];
        name[j]=0;
        /* A numeric part suffix can silently extend an existing blob. */
        if(j>=4&&name[j-4]=='.'&&name[j-3]>='0'&&name[j-3]<='9'&&
           name[j-2]>='0'&&name[j-2]<='9'&&name[j-1]>='0'&&name[j-1]<='9')name[j-4]='_';
        if(!file_collision17(name,(unsigned)n))break;
        if(k==MC_FILES+16)return "Import folder is full.";
    }
    if(mc_blob_write(name,transfer17,n)!=n)return "Not enough guest file space.";
    int plain=n<MC_DATA;
    for(int i=0;i<n&&plain;i++){
        unsigned c=transfer17[i];
        if((c<32&&c!=9&&c!=10&&c!=13)||c>126)plain=0;
    }
    int id=ram_index(name);
    if(plain&&id>=0)ramfiles[id].binary=0;
    return 0;
}
extern unsigned vm_policy19(unsigned);
static void win_import17(void){
    if(vm_policy19(99)&8){gui_notify14("Windows file transfers blocked in Security Center.",0);return;}
    char leaf[48],name[MC_NAME]="imports/",last[MC_NAME]={0};
    const char *issue=0;
    int count=0,n=vm_import17(transfer17,sizeof transfer17,leaf);
    if(n==-1)return;
    for(int k=0;k<64;k++){
        if(k){n=vm_import_next18(transfer17,sizeof transfer17,leaf);if(n==-1)break;}
        const char *e=win_import_one18(n,leaf,name);
        if(e){issue=e;continue;}
        for(unsigned j=0;j<MC_NAME;j++)last[j]=name[j];
        count++;
    }
    if(count){system_center15(1);files_reveal17(last);}
    gui_notify14(issue?(count?"Some files skipped. Check imports/ and F11.":issue):
        count==1?"Imported into imports/. Choose Save disk to keep it.":"Imported files into imports/. Save disk to keep them.",!issue);
}
static void win_export17(unsigned index){
    if(index>=MC_FILES||!ramfiles[index].used)return;
    const char *name=ramfiles[index].name,*leaf=name;
    char open[MC_NAME];
    for(unsigned j=0;j<16;j++)if(lite_find16(j,open,0,0)==2&&str_eq(name,open)){
        gui_notify14("Save the edited document before exporting.",0);return;
    }
    for(const char *p=name;*p;p++)if(*p=='/')leaf=p+1;
    int size=mc_blob_read(name,transfer17,sizeof transfer17);
    if(size<0){gui_notify14("Unable to read the selected file.",0);return;}
    int ok=vm_export17(transfer17,size,leaf);
    if(ok)gui_notify14(ok>0?"Exported to Windows.":ok==-2?"Choose a new name in a writable folder.":"Unable to write this file.",ok>0);
}
