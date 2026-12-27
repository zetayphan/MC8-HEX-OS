#include "blob.h"
extern int vm_import17(uint8_t *,unsigned,char *);
extern int vm_export17(const uint8_t *,unsigned,const char *);
static uint8_t transfer17[MC_DATA*1000];
static int file_collision17(const char *name,unsigned n){
    char label[MC_NAME],part[MC_NAME];
    for(unsigned i=0;i<=n/MC_DATA&&i<1000;i++){
        if(!mc_blob_name(part,name,i)||ram_index(part)>=0)return 1;
        for(unsigned j=0;j<16;j++)
            if(lite_find16(j,label,0,0)&&str_eq(label,part))return 1;
    }
    return 0;
}
static void win_import17(void){
    char leaf[48],name[MC_NAME]="imports/";
    int n=vm_import17(transfer17,sizeof transfer17,leaf);
    if(n<0){
        if(n!=-1)gui_notify14(n==-3?"Import limit is 8,192,000 bytes.":"Could not read this Windows file.",0);
        return;
    }
    for(unsigned k=0;k<=MC_FILES+16;k++){
        unsigned j=8;
        if(k){j+=quick_num16(name+j,k);name[j++]='-';}
        for(unsigned i=0;leaf[i];i++)name[j++]=leaf[i];
        name[j]=0;
        /* A numeric part suffix can silently extend an existing blob. */
        if(j>=4&&name[j-4]=='.'&&name[j-3]>='0'&&name[j-3]<='9'&&
           name[j-2]>='0'&&name[j-2]<='9'&&name[j-1]>='0'&&name[j-1]<='9')name[j-4]='_';
        if(!file_collision17(name,(unsigned)n))break;
        if(k==MC_FILES+16){gui_notify14("Import folder is full.",0);return;}
    }
    if(mc_blob_write(name,transfer17,n)!=n){gui_notify14("Not enough guest file space.",0);return;}
    int plain=n<MC_DATA;
    for(int i=0;i<n&&plain;i++){
        unsigned c=transfer17[i];
        if((c<32&&c!=9&&c!=10&&c!=13)||c>126)plain=0;
    }
    int id=ram_index(name);
    if(plain&&id>=0)ramfiles[id].binary=0;
    system_center15(1);files_reveal17(name);
    gui_notify14("Imported into imports/. Choose Save disk to keep it.",1);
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
