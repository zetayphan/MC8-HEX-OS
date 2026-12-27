/* R19 Explorer. Work on logical names instead of exposing the storage records
   that make up a PNG, WAV, import or archive. The desktop owns all mutations.
   Use the same empty-directory and recycle-bin conventions as Lite. */
#include "blob.h"
#include "lattice_hash.h"

enum {FM_OPEN,FM_COPY,FM_CUT,FM_PASTE,FM_RENAME,FM_TRASH,FM_MKDIR,FM_NEW,
      FM_DUP,FM_ERASE,FM_IMAGE,FM_GO,FM_PACK,FM_UNZIP,FM_SEARCH,FM_WITH,FM_MANY_TRASH,FM_DIGEST};
enum {FM_DARK=0x101d32,FM_CARD=0x1a2941,FM_BTN=0x233955,FM_ON=0x1c464e};
struct fm_row17 {char name[MC_NAME];int id;unsigned bytes;};
static struct {
    char cwd[MC_NAME],sel[MC_NAME],clip[MC_NAME],field[MC_NAME],source[MC_NAME];
    char dragname[MC_NAME];
    int cut,hex,form,selected,page,n,rows,x,y,w,h,list,top,rh;
    int held,clipdir,fromdir,sourceid;
    const char *error;
    struct fm_row17 row[MC_FILES];
    /* At most MC_FILES distinct names, table load factor <= 1/2. */
    unsigned short seen[MC_FILES*2],index[MC_FILES*2],owner[MC_FILES];
} fm17;

static void fm_copy17(char *to,const char *from){
    int i=0;while(from[i]&&i<MC_NAME-1){to[i]=from[i];i++;}to[i]=0;
}
static const char *fm_leaf17(const char *p){
    const char *t=p;for(;*p;p++)if(*p=='/')t=p+1;return t;
}
static int fm_prefix17(const char *s,const char *p){
    while(*p)if(*s++!=*p++)return 0;
    return 1;
}
static int fm_below17(const char *s,const char *p){
    return *p&&fm_prefix17(s,p)&&s[console_len14(p)]=='/';
}
static int fm_same17(const char *s,const char *p){return str_eq(s,p)||fm_below17(s,p);}
static int fm_suffix17(const char *s,const char *ext){
    int i=console_len14(s)-console_len14(ext);
    return i>=0&&str_eq(s+i,ext);
}
static int fm_join17(char *to,const char *dir,const char *leaf){
    int n=console_len14(dir),m=console_len14(leaf);
    if(!m||n+!!n+m>=MC_NAME)return 0;
    fm_copy17(to,dir);
    if(n)to[n++]='/';
    fm_copy17(to+n,leaf);return 1;
}
static int fm_part17(const char *s){
    int n=console_len14(s);
    if(n<5||s[n-4]!='.')return 0;
    for(int i=n-3;i<n;i++)if(s[i]<'0'||s[i]>'9')return 0;
    return !str_eq(s+n-3,"000");
}
static int fm_piece17(const char *s,const char *root){
    return fm_prefix17(s,root)&&console_len14(s)==console_len14(root)+4&&fm_part17(s);
}
static int fm_unsafe17(const char *s){
    if(!ram_path(s))return 1;
    for(;;){
        if(*s=='.'&&(!s[1]||s[1]=='/'||(s[1]=='.'&&(!s[2]||s[2]=='/'))))return 1;
        while(*s&&*s!='/')s++;
        if(!*s)return 0;
        s++;
    }
}
static int fm_protect17(const char *s){
    static const char *const reserved[]={"profiles",".state",".trash",".hx12.key","vxi9","sys17","sys18","apps18","vxi10","sys19","vxi11"};
    if(fm_unsafe17(s)||fm_prefix17(s,"desktop.")||fm_prefix17(s,"m11/run")||fm_prefix17(s,"m12/run")||fm_prefix17(s,"m13/run")||fm_prefix17(s,"m14/run"))return 1;
    for(unsigned j=0;j<sizeof reserved/sizeof *reserved;j++)if(fm_same17(s,reserved[j]))return 1;
    return 0;
}
static unsigned fm_hash17(const char *p){
    unsigned h=0;while(*p)h=h*31+(unsigned char)*p++;
    return h%(MC_FILES*2);
}
static int fm_lookup17(const char *name){
    unsigned h=fm_hash17(name);
    while(fm17.index[h]){
        int i=fm17.index[h]-1;
        if(str_eq(name,ramfiles[i].name))return i;
        h=(h+1)%(MC_FILES*2);
    }
    return -1;
}
/* Rebuild after other apps have changed the RAM disk. An otherwise real
   name ending in .001 remains visible if there is no full first record. */
static void fm_index17(void){
    for(int i=0;i<2*MC_FILES;i++)fm17.index[i]=fm17.seen[i]=0;
    for(int i=0;i<MC_FILES;i++){
        fm17.owner[i]=i;
        if(!ramfiles[i].used)continue;
        unsigned pos=fm_hash17(ramfiles[i].name);
        while(fm17.index[pos])pos=(pos+1)%(MC_FILES*2);
        fm17.index[pos]=i+1;
    }
    for(int i=0;i<MC_FILES;i++){
        if(!ramfiles[i].used||ramfiles[i].length!=MC_DATA||fm17.owner[i]!=i)continue;
        for(int j=1;j<1000;j++){
            char part[MC_NAME];if(!mc_blob_name(part,ramfiles[i].name,j))break;
            int k=fm_lookup17(part);if(k<0)break;
            fm17.owner[k]=i;
            if(ramfiles[k].length<MC_DATA)break;
        }
    }
}
#include "explore18.inc"
static void fm_catalog17(void){
    fm_index17();fm17.n=0;fm17.selected=-1;
    int base=console_len14(fm17.cwd);
    for(int pass=0;pass<2;pass++)for(int i=0;i<MC_FILES;i++){
        const struct mc_ramfile *r=ramfiles+i;
        if(!r->used||fm17.owner[i]!=i)continue;
        if(base&&!fm_below17(r->name,fm17.cwd))continue;
        const char *s=r->name+base+!!base;
        int j=0;while(s[j]&&s[j]!='/')j++;
        if(*fm18.query){
            if(!fm18.found[i]||!str_eq(fm18.found_name[i],r->name)||fm_protect17(r->name)||fm_same17(r->name,"trash"))continue;
            j=console_len14(s);
        }
        int dir=s[j]=='/';
        if(dir==pass||(!dir&&str_eq(s,".lite-dir")))continue;
        char name[MC_NAME];fm_copy17(name,r->name);name[base+!!base+j]=0;
        if(str_eq(name,"trash"))continue;
        unsigned hash=fm_hash17(name);
        while(fm17.seen[hash]&&!str_eq(name,fm17.row[fm17.seen[hash]-1].name))hash=(hash+1)%(MC_FILES*2);
        if(fm17.seen[hash])continue;
        int n=fm17.n++;
        fm17.seen[hash]=n+1;
        fm_copy17(fm17.row[n].name,name);
        fm17.row[n].id=dir?-1:i;fm17.row[n].bytes=r->length;
        if(str_eq(name,fm17.sel))fm17.selected=n;
    }
    for(int i=0;i<MC_FILES;i++)if(ramfiles[i].used&&fm17.owner[i]!=i){
        const char *name=ramfiles[fm17.owner[i]].name;
        unsigned h=fm_hash17(name);
        while(fm17.seen[h]){
            struct fm_row17 *r=fm17.row+fm17.seen[h]-1;
            if(str_eq(name,r->name)){r->bytes+=ramfiles[i].length;break;}
            h=(h+1)%(MC_FILES*2);
        }
    }
    if(fm17.page<0&&fm17.selected>=0)fm17.page=fm17.selected/fm17.rows;
    fm17.page=clamp(fm17.page,0,fm17.n?(fm17.n-1)/fm17.rows:0);
}
static void fm_go17(const char *cwd){
    fm_clear18();fm_copy17(fm17.cwd,cwd);fm17.sel[0]=0;fm17.page=fm17.held=fm17.hex=fm17.form=0;
    fm17.selected=-1;dirty=1;
}
static void files_reveal17(const char *guestName){
    char p[MC_NAME];fm_copy17(p,guestName);
    int n=fm_leaf17(p)-p;
    p[n?n-1:0]=0;
    fm_go17(p);fm_copy17(fm17.sel,guestName);fm17.page=-1;
}
static void fm_up17(void){
    if(!*fm17.cwd)return;
    char name[MC_NAME];fm_copy17(name,fm17.cwd);files_reveal17(name);
}
static int fm_tab17(const char *path){
    for(unsigned j=0;j<16;j++){
        char p[MC_NAME];
        if(lite_find16(j,p,0,0)&&(fm_same17(p,path)||fm_below17(path,p)||fm_piece17(p,path)))return 1;
    }
    return 0;
}
static const char *fm_check17(const char *dst,int bin){
    if(!*dst||fm_protect17(dst)||(!bin&&fm_same17(dst,"trash"))||
       str_eq(fm_leaf17(dst),".lite-dir")||fm_part17(dst))return "Reserved or invalid path.";
    if(fm_tab17(dst))return "Close the matching document tab first.";
    for(int i=0;i<MC_FILES;i++)if(ramfiles[i].used){
        const char *n=ramfiles[i].name;
        if(fm_same17(n,dst)||fm_below17(dst,n)||fm_piece17(n,dst))
            return "Name already in use. No changes made.";
    }
    return 0;
}
/* Plan the whole tree, including split streams, before moving one record.
   No overwrite, no detached chunks. For a new tree the complete destination
   must be absent, so copying child suffixes remains one-to-one. */
static const char *fm_transfer17(const char *src,const char *dst,int dir,int move,int purge){
    static unsigned short members[MC_FILES],space[MC_FILES];
    if(!*src||str_eq(src,"trash")||fm_protect17(src))return "Reserved path.";
    if(fm_tab17(src))return "Editor > Actions > Close saved tab first.";
    if(!purge){
        const char *e=fm_check17(dst,fm_same17(dst,"trash")&&!fm_same17(src,"trash"));
        if(e)return e;
        if(fm_same17(dst,src))return "Choose a different folder.";
    }else if(!fm_below17(src,"trash"))return "Only items in the Bin can be erased.";
    fm_index17();
    int len=console_len14(src),dlen=console_len14(dst),count=0,free=0,id=fm_lookup17(src);
    if((dir&&id>=0)||(!dir&&(id<0||fm17.owner[id]!=id)))return "Selection changed. Select it again.";
    for(int i=0;i<MC_FILES;i++){
        const struct mc_ramfile *r=ramfiles+i;
        if(!r->used){space[free++]=i;continue;}
        if(dir?!fm_below17(r->name,src):fm17.owner[i]!=id)continue;
        if(fm_protect17(r->name))return "Move or copy individual user files instead.";
        if(!purge&&dlen+console_len14(r->name+len)>=MC_NAME)return "Path too long. Shorten the name.";
        members[count++]=i;
    }
    if(!count)return "The source is no longer available.";
    if(!move&&(free<count||!fm_room18(count)))return "No free file records.";
    for(int j=0;j<count;j++){
        struct mc_ramfile *r=ramfiles+members[j];
        if(purge){*r=(struct mc_ramfile){0};continue;}
        char suffix[MC_NAME];fm_copy17(suffix,r->name+len);
        if(!move){ramfiles[space[j]]=*r;r=ramfiles+space[j];}
        for(int k=0;k<MC_NAME;k++)r->name[k]=0;
        fm_copy17(r->name,dst);fm_copy17(r->name+dlen,suffix);
    }
    return 0;
}
static void fm_feedback17(const char *error,const char *ok){
    gui_notify14(error?error:ok,!error);dirty=1;
}
static void fm_focus17(const char *name){
    fm_copy17(fm17.sel,name);fm17.hex=0;fm17.page=-1;dirty=1;
}
static void fm_form17(int action,int dir,int id){
    fm17.form=action;fm17.error=0;fm17.field[0]=0;fm17.held=0;
    fm_copy17(fm17.source,action==FM_DUP?fm17.clip:fm17.sel);fm17.fromdir=dir;fm17.sourceid=id;
    dirty=1;
}
/* A pinned reference is a snapshot of a digest, never a live path. Compute
   only on explicit request, using the same logical bytes as Export. */
static struct {
    char current[65],reference[65],path[MC_NAME];
    unsigned bytes;
} fm_digest19;
static void fm_inspect19(void){
    if(fm17.selected<0||fm17.row[fm17.selected].id<0||fm18.multi){
        gui_notify14("Select a single file to inspect.",0);return;
    }
    struct fm_row17 *r=&fm17.row[fm17.selected];
    if(fm_protect17(r->name)||fm_same17(r->name,"trash")){
        gui_notify14("Choose a file outside system folders and Bin.",0);return;
    }
    int n=mc_blob_read(r->name,transfer17,sizeof transfer17);
    if(n<0||(unsigned)n!=r->bytes){
        gui_notify14("Could not read the entire file.",0);return;
    }
    lab_digest(fm_digest19.current,(const char *)transfer17,(unsigned)n);
    fm_digest19.bytes=n;
    fm_form17(FM_DIGEST,0,r->id);
}
static void fm_checksum19(int x,int y,int w,int h,int u,int v,int paint){
    int pinned=!!fm_digest19.reference[0];
    int match=pinned&&str_eq(fm_digest19.current,fm_digest19.reference);
    int left=w-104,bar=h-43;
    if(!paint){
        if(v<bar||v>=bar+30)return;
        if(u>=left&&u<left+88)fm17.form=0;
        else if(u>=16&&u<154){
            __builtin_memcpy(fm_digest19.reference,fm_digest19.current,65);
            fm_copy17(fm_digest19.path,fm17.source);
            fm17.form=0;
            gui_notify14("Reference set. Select another file and click SHA-256.",1);
        }else if(pinned&&u>=162&&u<246){
            fm_digest19.reference[0]=fm_digest19.path[0]=0;
        }
        dirty=1;return;
    }
    rect(x,y,w,h,ICE);rect(x+1,y+1,w-2,h-2,FM_CARD);
    text(x+16,y+12,"SHA-256",2,PAPER);
    char size[32];int n=quick_num16(size,fm_digest19.bytes);fm_copy17(size+n," bytes");
    gui_text14(x+w-16-(n+6)*8,y+12,size,MUTE,FM_CARD);
    quick_clip16(x+16,y+33,fm17.source,(w-32)/8,ICE,FM_CARD);
    rect(x+16,y+54,w-32,44,FM_DARK);
    for(int line=0;line<2;line++){
        char hex[36];int j=0;
        for(int i=0;i<32;i++){
            if(i&&!(i%8))hex[j++]=' ';
            hex[j++]=fm_digest19.current[line*32+i];
        }
        hex[j]=0;
        gui_text14(x+(w-35*8)/2,y+59+line*18,hex,PAPER,FM_DARK);
    }
    gui_text14(x+16,y+104,pinned?(match?"Match with pinned SHA-256":"Different from pinned SHA-256"):
        "Pin this checksum to compare files.",match?MINT:pinned?AMBER:ICE,FM_CARD);
    quick_clip16(x+16,y+121,pinned?fm_digest19.path:"References last until restart.",(w-32)/8,MUTE,FM_CARD);
    if(bar>=162)quick_clip16(x+16,y+143,"Ctrl+I inspects the selected file in Explorer.",(w-32)/8,MUTE,FM_CARD);
    gui_button14(x+16,y+bar,138,30,pinned?"Replace pin":"Pin reference",BASE,MINT);
    if(pinned)gui_button14(x+162,y+bar,84,30,"Clear",PAPER,FM_BTN);
    gui_button14(x+left,y+bar,88,30,"Close",ICE,FM_BTN);
}
static int fm_image17(const char *);
#include "fileops18.inc"
static void fm_confirm17(void){
    int a=fm17.form;
    int del=a==FM_ERASE||a==FM_TRASH;
    char path[MC_NAME]={0};
    const char *s=fm17.field,*src=fm17.source;
    fm17.error=0;
    if(a==FM_DIGEST){fm17.form=0;dirty=1;return;}
    if(a==FM_SEARCH){
        fm_search18(s);fm17.form=0;dirty=1;return;
    }
    if(a==FM_WITH){
        if(fm17.selected<0||ram_index(src)!=fm17.sourceid||!fm_handler_ok18(fm18.handler,fm17.sourceid)||
           !str_eq(fm17.row[fm17.selected].name,src)){fm17.error="Select a valid viewer again.";return;}
        if(fm18.remember&&fm_assoc18(src,fm18.handler)<0){fm17.error="Cannot remember this extension.";return;}
        fm17.form=0;fm_launch18(fm17.row+fm17.selected,fm18.handler);dirty=1;return;
    }
    if(a==FM_MANY_TRASH){
        fm17.error=fm_batch_apply18(&fm18.chosen,"trash",1,1);
        if(!fm17.error){fm_clear18();fm17.sel[0]=0;fm17.form=0;gui_notify14("Moved selection to Bin.",1);}
        dirty=1;return;
    }
    if((del||a==FM_RENAME)&&ram_index(src)!=fm17.sourceid){
        fm17.error="Selection changed. Please cancel.";return;
    }
    if(!del&&a!=FM_IMAGE){
        if(!*s||fm_unsafe17(s)||fm_part17(s)||str_eq(s,".lite-dir")){
            fm17.error="Use a short name without special characters.";return;
        }
        for(int j=0;s[j];j++)if(s[j]=='/'){fm17.error="Use one name inside this folder.";return;}
        if(!fm_join17(path,fm17.cwd,s)){fm17.error="Path too long.";return;}
        if(a!=FM_PACK){fm17.error=fm_check17(path,0);if(fm17.error)return;}
    }
    if(a==FM_PACK||a==FM_UNZIP){
        if(a==FM_PACK){
            if(!fm_suffix17(path,".zip")){
                int len=console_len14(path);
                if(len+4>=MC_NAME){fm17.error="Name too long.";return;}
                fm_copy17(path+len,".zip");
            }
            fm17.error=fm_pack18(path,0);
        }else if(ram_index(src)!=fm17.sourceid)fm17.error="File changed. Select it again.";
        else fm17.error=fm_unpack18(src,path);
        if(fm17.error)return;
        fm_clear18();fm_focus17(path);
        gui_notify14(a==FM_PACK?"ZIP created. Save disk to keep it.":"ZIP extracted. Save disk to keep it.",1);
    }else if(a==FM_MKDIR||a==FM_NEW){
        if(!fm_room18(1)){fm17.error="No free storage. Check F11.";return;}
        char marker[MC_NAME];fm_copy17(marker,path);
        if(a==FM_MKDIR&&!fm_join17(marker,path,".lite-dir")){fm17.error="Folder name too long.";return;}
        ram_touch(marker);
        int id=ram_index(marker);
        if(id<0){fm17.error="No free file records.";return;}
        fm_focus17(path);
        if(a==FM_NEW){
            if(!gui_lite14()||!lite_open_record15(id))gui_notify14("File created. Close a tab to start editing.",0);
            sync_view();
        }else gui_notify14("Folder created. Save disk to keep it.",1);
    }else if(a==FM_IMAGE){
        if(ram_index(src)!=fm17.sourceid){fm17.error="File changed. Select it again.";return;}
        if(gui_lite14()){
            char command[80]="preview ";
            fm_copy17(command+8,src);
            app_command(5,command);sync_view();
        }
    }else{
        if(a==FM_TRASH&&!fm_join17(path,"trash",src)){fm17.error="Shorten the name before deleting.";return;}
        fm17.error=fm_transfer17(src,path,fm17.fromdir,a!=FM_DUP,a==FM_ERASE);
        if(fm17.error)return;
        if(del)fm17.sel[0]=0;else fm_focus17(path);
        gui_notify14(a==FM_ERASE?"Erased from Bin.":a==FM_TRASH?"Moved to Bin. Select Restore to bring it back.":"Updated in RAM. Save disk to keep it.",1);
    }
    fm17.form=0;dirty=1;
}
static int fm_image17(const char *n){
    return fm_suffix17(n,".jpg")||fm_suffix17(n,".jpeg")||fm_suffix17(n,".png")||
           fm_suffix17(n,".gif")||fm_suffix17(n,".webp");
}
static void fm_action17(int action){
    struct fm_row17 *r=fm17.selected<0?0:&fm17.row[fm17.selected];
    int bin=fm_same17(fm17.cwd,"trash");
    const char *e=0;
    if(action==FM_SEARCH){
        if(*fm18.query){fm_clear18();fm17.sel[0]=0;fm17.page=0;dirty=1;}
        else if(!bin)fm_form17(FM_SEARCH,0,-1);
        return;
    }
    if(action==FM_PASTE&&fm18.clip.n&&!bin){
        e=fm_batch_apply18(&fm18.clip,fm17.cwd,fm17.cut,0);
        if(!e){if(fm17.cut)fm18.clip.n=0;fm_clear18();fm17.sel[0]=0;}
        fm_feedback17(e,"Selection pasted. Save disk to keep it.");return;
    }
    if(fm18.multi&&action!=FM_PASTE){
        if(!fm18.chosen.n){gui_notify14("Choose one or more items first.",0);return;}
        if(action==FM_PACK||action==FM_TRASH)fm_form17(action==FM_PACK?FM_PACK:FM_MANY_TRASH,0,-1);
        else if(action==FM_COPY||action==FM_CUT){
            fm18.clip=fm18.chosen;fm17.clip[0]=0;fm17.cut=action==FM_CUT;fm_clear18();
            gui_notify14("Select destination folder and click Paste.",1);
        }else gui_notify14("Click Done to return to single selection.",0);
        return;
    }
    if(action==FM_NEW||action==FM_MKDIR){
        fm_clear18();if(!bin)fm_form17(action,0,-1);
        return;
    }
    if(action==FM_PASTE&&!bin){
        fm_clear18();
        if(!*fm17.clip){gui_notify14("Choose Copy or Cut first.",0);return;}
        char dst[MC_NAME];
        if(!fm_join17(dst,fm17.cwd,fm_leaf17(fm17.clip))){gui_notify14("Path too long.",0);return;}
        if(!fm17.cut&&str_eq(dst,fm17.clip)){fm_form17(FM_DUP,fm17.clipdir,-1);return;}
        e=fm_transfer17(fm17.clip,dst,fm17.clipdir,fm17.cut,0);
        if(!e){fm_focus17(dst);if(fm17.cut)fm17.clip[0]=0;}
        fm_feedback17(e,"Pasted. Save disk to keep it.");return;
    }
    if(!r){gui_notify14("Select a file or folder first.",0);return;}
    int dir=r->id<0;const char *name=r->name;
    if(action==FM_OPEN){
        if(dir){fm_go17(name);return;}
        if(bin||fm_protect17(name)){gui_notify14(bin?"Restore the file before opening it.":"System file. Preview only.",0);return;}
        int h=fm_assoc18(name,-1);fm_launch18(r,fm_handler_ok18(h,r->id)?h:0);
        return;
    }
    if(bin){
        if(action==FM_TRASH){
            e=fm_transfer17(name,name+6,dir,1,0);
            if(!e)fm17.sel[0]=0;
            fm_feedback17(e,"Restored to its original folder.");
        }else if(action==FM_ERASE)fm_form17(FM_ERASE,dir,r->id);
        return;
    }
    if(fm_protect17(name)){gui_notify14("Reserved system file.",0);return;}
    if(action==FM_COPY||action==FM_CUT){
        fm18.clip.n=0;fm_copy17(fm17.clip,name);fm17.cut=action==FM_CUT;fm17.clipdir=dir;
        gui_notify14("Choose a folder and click Paste.",1);return;
    }
    if(action==FM_WITH&&!dir){
        fm18.handler=fm_assoc18(name,-1);
        if(!fm_handler_ok18(fm18.handler,r->id))fm18.handler=0;
        fm18.remember=0;fm_form17(action,0,r->id);
    }else if(action==FM_UNZIP){
        if(dir||!fm_suffix17(name,".zip"))gui_notify14("Choose a ZIP file to extract.",0);
        else fm_form17(action,0,r->id);
    }else if(action==FM_RENAME&&*fm18.query)gui_notify14("Clear Find before renaming.",0);
    else if(action==FM_RENAME||action==FM_TRASH||action==FM_PACK)fm_form17(action,dir,r->id);
}
static int fm_active17(void){
    return win[active].used&&win[active].kind==7&&gui_visible14(win+active)&&system_tab15()==1;
}
static void fm_step17(int i){
    if(fm17.n){
        i=clamp(i,0,fm17.n-1);
        fm_focus17(fm17.row[i].name);fm17.selected=i;fm17.page=i/fm17.rows;
    }
}
static int files_key17(unsigned scan,unsigned mods,char ch){
    if(!fm_active17()||!fm17.rows)return 0;
    if(fm17.form){
        dirty=1;
        if(scan==1){fm17.form=0;return 1;}
        if(scan==0x1c){fm_confirm17();return 1;}
        if((mods&6)==6&&scan==0x26){fm17.form=0;return 0;}
        if(fm17.form==FM_DIGEST||fm17.form==FM_WITH||fm17.form==FM_MANY_TRASH||fm17.form==FM_IMAGE||fm17.form==FM_ERASE||fm17.form==FM_TRASH)return 1;
        int n=console_len14(fm17.field);
        fm17.error=0;
        if(scan==14&&n)fm17.field[n-1]=0;
        else if((mods&2)&&scan==0x16)fm17.field[0]=0;
        else if(!(mods&6)&&ch>=32&&ch<127){
            if(n<MC_NAME-1){fm17.field[n]=ch;fm17.field[n+1]=0;}
            else fm17.error="Name too long.";
        }
        return 1;
    }
    if((mods&6)==2&&scan==0x17){fm_catalog17();fm_inspect19();return 1;}
    if((mods&6)==2&&scan==0x21){fm_action17(FM_SEARCH);return 1;}
    if(!mods&&scan==1&&(fm18.multi||*fm18.query)){fm_clear18();fm17.sel[0]=0;dirty=1;return 1;}
    if(!mods&&scan==15&&fm18.split){fm_clear18();fm_swap18();dirty=1;return 1;}
    if(fm18.multi&&!mods&&scan==57&&fm17.selected>=0){fm_toggle18(fm17.row+fm17.selected);dirty=1;return 1;}
    if((mods&6)==2&&(scan==0x2e||scan==0x2d||scan==0x2f)){
        fm_catalog17();fm_action17(scan==0x2e?FM_COPY:scan==0x2d?FM_CUT:FM_PASTE);return 1;
    }
    if(mods||!(scan==0x48||scan==0x50||scan==0x1c||scan==14||scan==0x53||scan==0x49||scan==0x51))return 0;
    fm_catalog17();
    if(scan==14)fm_up17();
    else if(scan==0x1c)fm_action17(FM_OPEN);
    else if(scan==0x53&&!fm_same17(fm17.cwd,"trash"))fm_action17(FM_TRASH);
    else{
        int step=scan==0x49||scan==0x51?fm17.rows:1;
        fm_step17(fm17.selected<0?fm17.page*fm17.rows:fm17.selected+(scan==0x48||scan==0x49?-step:step));
    }
    return 1;
}
static int fm_hit17(int px,int py){
    if(px<0||px>=fm17.list||py<fm17.top)return -1;
    int row=(py-fm17.top)/fm17.rh,k=fm17.page*fm17.rows+row;
    return row<fm17.rows&&k>=0&&k<fm17.n?k:-1;
}
static int files_drop17(int x,int y){
    if(!fm17.held)return 0;
    int open=fm17.held==2;fm17.held=0;
    if(!fm_active17()||fm17.form)return 0;
    fm_catalog17();
    if(fm17.selected<0||!str_eq(fm17.sel,fm17.dragname))return 1;
    int u=x-fm17.x,v=y-fm17.y,k=fm_hit17(u,v);
    if(fm18.split&&u>=fm17.list+8&&u<fm17.w&&v>=fm17.top&&v<fm17.h-74){
        if(fm_same17(fm17.cwd,"trash"))return 1;
        char dest[MC_NAME];
        if(!fm_join17(dest,fm18.other.cwd,fm_leaf17(fm17.sel))){gui_notify14("Target path too long.",0);return 1;}
        fm_feedback17(fm_transfer17(fm17.sel,dest,fm17.row[fm17.selected].id<0,0,0),"Copied to other pane. Save disk to keep it.");
        return 1;
    }
    if(k==fm17.selected){if(open)fm_action17(FM_OPEN);return 1;}
    if(fm_same17(fm17.cwd,"trash"))return 1;
    if(u>=122&&u<178&&v>=0&&v<30){fm_action17(FM_TRASH);return 1;}
    char folder[MC_NAME],to[MC_NAME];
    if(k>=0&&fm17.row[k].id<0)fm_copy17(folder,fm17.row[k].name);
    else if(u>=0&&u<118&&v>=0&&v<30&&*fm17.cwd){
        fm_copy17(folder,fm17.cwd);
        int n=fm_leaf17(folder)-folder;
        folder[u<65||!n?0:n-1]=0;
    }else return 1;
    if(!fm_join17(to,folder,fm_leaf17(fm17.sel))){gui_notify14("Path too long.",0);return 1;}
    const char *error=fm_transfer17(fm17.sel,to,fm17.row[fm17.selected].id<0,1,0);
    if(!error)fm17.sel[0]=0;
    fm_feedback17(error,"Moved. Save disk to keep it.");return 1;
}
static void fm_with18(int x,int y,int w,int h,int u,int v,int paint){
    const char *labels[]={"Auto","Editor","Hex","Sound","Image"};
    unsigned bg=FM_CARD;
    if(paint){
        rect(x,y,w,h,ICE);rect(x+1,y+1,w-2,h-2,bg);
        text(x+16,y+14,"Open with",2,PAPER);
        quick_clip16(x+16,y+37,fm17.source,(w-32)/8,MUTE,bg);
    }
    for(int j=0;j<5;j++){
        int left=16+j*(w-28)/5,bw=(w-28)/5-4;
        int ok=fm_handler_ok18(j,fm17.sourceid);
        if(paint)gui_button14(x+left,y+60,bw,30,labels[j],ok?MINT:MUTE,j==fm18.handler?FM_ON:FM_BTN);
        else if(ok&&u>=left&&u<left+bw&&v>=60&&v<90)fm18.handler=j;
    }
    if(paint){
        gui_button14(x+16,y+96,w-32,27,fm18.remember?"[x] Remember this extension":"[ ] Remember this extension",PAPER,FM_BTN);
        if(fm17.error&&h>186)quick_clip16(x+16,y+126,fm17.error,(w-32)/8,AMBER,bg);
        gui_button14(x+w-254,y+h-44,108,32,"Cancel",PAPER,FM_BTN);
        gui_button14(x+w-138,y+h-44,122,32,"Open",BASE,MINT);
    }else if(v>=96&&v<123&&u>=16&&u<w-16)fm18.remember=!fm18.remember;
    else if(v>=h-44&&v<h-12){
        if(u>=w-138&&u<w-16)fm_confirm17();
        else if(u>=w-254&&u<w-146)fm17.form=0;
    }
    if(!paint)dirty=1;
}
static void fm_modal17(int px,int py){
    int a=fm17.form;
    int w=clamp(fm17.w-20,380,554),h=clamp(fm17.h-12,182,226);
    int l=(fm17.w-w)/2,t=(fm17.h-h)/2;
    int x=fm17.x+l,y=fm17.y+t;
    if(a==FM_DIGEST){fm_checksum19(x,y,w,h,px-l,py-t,px<0);return;}
    if(a==FM_WITH){fm_with18(x,y,w,h,px-l,py-t,px<0);return;}
    int del=a==FM_TRASH||a==FM_ERASE||a==FM_MANY_TRASH,field=!del&&a!=FM_IMAGE;
    const char *title=a==FM_PACK?"Create ZIP":a==FM_UNZIP?"Extract to folder":a==FM_SEARCH?"Find in this folder":
        a==FM_MANY_TRASH?"Move selection to Bin?":a==FM_NEW?"New document":a==FM_MKDIR?"New folder":a==FM_RENAME?"Rename":
        a==FM_DUP?"Name the copy":a==FM_TRASH?"Move to Bin?":a==FM_ERASE?"Erase permanently?":"Preview image?";
    const char *guide=a==FM_SEARCH?"Search names and contents, including subfolders.":
        a==FM_PACK?"Choose a new archive name. ZIP is added for you.":
        a==FM_UNZIP?"Enter a new folder name. Existing files stay intact.":
        a==FM_MANY_TRASH?"All checked items will move to the Bin.":
        a==FM_TRASH?"You can restore it from the Bin.":
        a==FM_ERASE?"The item and its contents will be removed.":
        a==FM_IMAGE?"Save your current canvas first. Preview replaces it.":
        a==FM_RENAME?"Enter a new name in the current folder.":
        "Use lowercase letters, numbers, dots, - or _ .";
    if(px>=0){
        if(py>=t+h-52&&py<t+h-16){
            if(px>=l+w-138&&px<l+w-16)fm_confirm17();
            else if(px>=l+w-254&&px<l+w-146)fm17.form=0;
        }
        dirty=1;return;
    }
    rect(x+4,y+5,w,h,0x060f1e);rect(x,y,w,h,del?AMBER:ICE);rect(x+1,y+1,w-2,h-2,FM_CARD);
    text(x+16,y+16,title,2,PAPER);
    quick_clip16(x+16,y+42,guide,(w-32)/8,MUTE,FM_CARD);
    int fw=w-32,letters=(fw-24)/8;const char *s=field?fm17.field:fm17.source;
    char msg[30];
    if(a==FM_MANY_TRASH){int j=quick_num16(msg,fm18.chosen.n);fm_copy17(msg+j," selected");s=msg;}
    int n=console_len14(s),off=n>letters?n-letters:0;
    rect(x+16,y+67,fw,37,FM_DARK);
    gui_text14(x+26,y+78,s+off,PAPER,FM_DARK);
    if(field)rect(x+28+(n-off)*8,y+76,2,18,MINT);
    if(fm17.error)quick_clip16(x+16,y+110,fm17.error,(w-32)/8,AMBER,FM_CARD);
    gui_button14(x+w-254,y+h-52,108,36,"Cancel",PAPER,FM_BTN);
    gui_button14(x+w-138,y+h-52,122,36,a==FM_ERASE?"Erase":a==FM_TRASH||a==FM_MANY_TRASH?"Move to Bin":a==FM_IMAGE?"Preview":
        a==FM_PACK?"Create ZIP":a==FM_UNZIP?"Extract":a==FM_SEARCH?"Search":
        a==FM_RENAME?"Rename":"Create",BASE,del?AMBER:MINT);
}
static void fm_badge17(int x,int y,int folder,int binary,unsigned bg){
    if(folder){
        rect(x,y+2,7,4,0xe6a955);rect(x,y+5,16,11,0xe6a955);
        rect(x,y+7,16,9,0xffd18d);
    }else{
        rect(x+2,y,12,16,binary?0xb0a2ff:ICE);
        rect(x+5,y+4,6,2,bg);rect(x+5,y+8,6,2,bg);
        rect(x+5,y+12,binary?6:4,1,bg);
    }
}
#include "fileview18.inc"
static int fm_digest_button19(struct fm_row17 *row,int x,int y,int w,int u,int v){
    if(!row||row->id<0||fm18.multi||fm_protect17(row->name)||fm_same17(row->name,"trash"))return 0;
    int left=w>=272?w-155:w-90,top=w>=272?32:3;
    if(u<0){gui_button14(x+left,y+top,80,28,"SHA-256",ICE,FM_BTN);return 1;}
    if(u<left||u>=left+80||v<top||v>=top+28)return 0;
    fm_inspect19();return 1;
}
static void fm_preview17(int x,int y,int w,int h){
    rect(x,y,w,h,FM_DARK);
    if(fm17.selected<0){
        const char *hint[]={"Select a file to preview it.","Find searches names and contents.","Split opens a second folder.","Choose Save disk to keep edits."};
        const char *batch[]={"Click rows to mark up to 64 items.","ZIP creates a guest archive.","Export saves a ZIP to Windows.","Done returns to single selection."};
        if(w>=224)text(x+14,y+15,fm18.multi?"Selection":"Preview",2,ICE);
        else gui_text14(x+10,y+13,"Preview",ICE,FM_DARK);
        for(int i=0;i<4&&48+i*24<h-16;i++)
            quick_clip16(x+12,y+46+i*24,fm18.multi?batch[i]:hint[i],(w-24)/8,MUTE,FM_DARK);
        if(h>193)fm_storage18(x+12,y+h-48,w-24,fm17.cwd);
        return;
    }
    struct fm_row17 *row=&fm17.row[fm17.selected];
    int reserve=fm_digest_button19(row,x,y,w,-1,-1)&&w<272?84:0;
    quick_clip16(x+12,y+10,fm_leaf17(row->name),(w-24-reserve)/8,PAPER,FM_DARK);
    if(row->id<0){
        gui_text14(x+12,y+36,"Folder",AMBER,FM_DARK);
        if(h>146)fm_storage18(x+12,y+100,w-24,row->name);
        if(w>=211&&h>=99)gui_text14(x+12,y+67,"Choose Open to browse.",MUTE,FM_DARK);
        return;
    }
    const struct mc_ramfile *r=ramfiles+row->id;
    char info[32];int j=quick_num16(info,row->bytes);
    const char *suffix=w>=265?" bytes":" B";
    while(*suffix)info[j++]=*suffix++;
    info[j]=0;
    gui_text14(x+12,y+40,info,ICE,FM_DARK);
    int hex=fm17.hex||r->binary;
    gui_button14(x+w-71,y+32,61,28,r->binary?"Binary":hex?"Text":"Hex",r->binary?MUTE:MINT,r->binary?FM_DARK:FM_ON);
    if(h>85)quick_preview16(x+12,y+69,w-24,h-72,r->data,r->length,hex);
}
static void files17(int x,int y,int w,int h,int px,int py){
    if(w<410||h<198)return;
    int paint=px<0,wide=w>=650,high=h>=300;
    int top=64,bar=h-(high?74:66),rh=high?30:23,list=wide?w*54/100:w*52/100;
    int rows=(bar-top-3)/rh;
    fm17.x=x;fm17.y=y;fm17.w=w;fm17.h=h;fm17.top=top;fm17.rh=rh;fm17.rows=rows;fm17.list=list;
    if(!paint&&fm17.form){fm_modal17(px,py);return;}
    fm_catalog17();
    int bin=fm_same17(fm17.cwd,"trash"),has=fm17.selected>=0;
    struct fm_row17 *current=has?fm17.row+fm17.selected:0;
    if(fm18.multi)has=fm18.chosen.n>0;
    /* Named runs are protected from edits but have a read-only export
       path for the companion. Never expose other reserved records. */
    int readOnlyRun=current&&current->id>=0&&
        (fm_prefix17(current->name,"m14/run")||fm_prefix17(current->name,"m13/run"))&&
        fm_suffix17(current->name,".bin");
    int exportable=!bin&&(fm18.multi?has:current&&(readOnlyRun||!fm_protect17(current->name)));
    int unit=wide?98:66;
    if(paint){
        gui_button14(x,y,62,30,"Root",*fm17.cwd?PAPER:MINT,*fm17.cwd?FM_BTN:FM_ON);
        gui_button14(x+66,y,52,30,"Up",*fm17.cwd?PAPER:MUTE,FM_BTN);
        gui_button14(x+122,y,56,30,"Bin",bin?AMBER:PAPER,bin?0x503736:FM_BTN);
        int room=w-2*unit-204;
        const char *path=*fm18.query?fm18.query:*fm17.cwd?fm17.cwd:"My files";
        int off=console_len14(path)-room/8;if(off<0)off=0;
        if(room>=42)gui_text14(x+189,y+8,path+off,ICE,0x10192c);
        gui_button14(x+w-2*unit,y,unit-4,30,"Import",MINT,FM_ON);
        gui_button14(x+w-unit,y,unit,30,wide&&(fm18.multi||(current&&current->id<0))?"Export ZIP":"Export",exportable?ICE:MUTE,FM_BTN);
        fm_tools18(x,y,w,-1,-1,bin,has);
        fm_drawlist18(x,y,list,0);
        if(fm18.split)fm_other18(x+list+8,y,w-list-8,bar);
        else fm_preview17(x+list+8,y+top,w-list-8,bar-top-3);
    }else{
        if(py<30){
            if(px<62)fm_go17("");
            else if(px>=66&&px<118)fm_up17();
            else if(px>=122&&px<178)fm_go17("trash");
            else if(px>=w-unit)fm_export18(current,exportable);
            else if(px>=w-2*unit&&px<w-unit-4)win_import17();
            return;
        }
        if(py<top){fm_tools18(x,y,w,px,py,bin,has);return;}
        if(fm18.split&&px>=list+8&&py<bar){
            fm_clear18();fm_swap18();fm_catalog17();
            int row=(py-top)/rh,k=fm17.page*rows+row;
            if(row<rows&&k<fm17.n){fm_step17(k);if(fm17.row[k].id<0)fm_action17(FM_OPEN);}
            dirty=1;return;
        }
        if(!fm18.split&&px>=list+8&&py<bar&&fm_digest_button19(current,0,0,w-list-8,px-list-8,py-top))return;
        if(!fm18.split&&px>=w-71&&px<w-10&&py>=top+32&&py<top+60&&py<bar&&current&&current->id>=0&&!ramfiles[current->id].binary){
            fm17.hex=!fm17.hex;return;
        }
        int k=fm_hit17(px,py);
        if(k>=0){
            if(fm18.multi){fm_toggle18(fm17.row+k);fm_step17(k);return;}
            fm17.held=k==fm17.selected?2:1;
            fm_copy17(fm17.dragname,fm17.row[k].name);
            fm_step17(k);return;
        }
    }
    const char *actions[]={"Open","Copy","Cut","Paste","Rename","Delete",wide?"New folder":"Folder"};
    int cnt=bin?3:7;
    for(int j=0;j<cnt;j++){
        int left=w*j/cnt,bw=w*(j+1)/cnt-left-4;
        int a=bin?(j==0?FM_OPEN:j==1?FM_TRASH:FM_ERASE):j;
        const char *label=bin?(j==0?"Open":j==1?"Restore":"Erase"):actions[j];
        int enabled=a==FM_PASTE?*fm17.clip||fm18.clip.n:fm18.multi?
            (a==FM_COPY||a==FM_CUT||a==FM_TRASH)&&has:a==FM_MKDIR||has;
        unsigned ink=!enabled?MUTE:a==FM_OPEN||a==FM_MKDIR||(bin&&a==FM_TRASH)?MINT:
            a==FM_ERASE||a==FM_TRASH?AMBER:PAPER;
        if(paint)gui_button14(x+left,y+bar,bw,high?31:28,label,ink,enabled&&ink==MINT?FM_ON:FM_BTN);
        else if(py>=bar&&py<bar+(high?31:28)&&px>=left&&px<left+bw){
            fm_action17(a);return;
        }
    }
    int bottom=h-(high?34:31),pages=fm17.n?(fm17.n-1)/rows+1:1;
    if(paint){
        gui_button14(x,y+bottom,58,31,"Prev",fm17.page?PAPER:MUTE,FM_BTN);
        gui_button14(x+62,y+bottom,58,31,"Next",fm17.page+1<pages?PAPER:MUTE,FM_BTN);
        char count[32];int i=quick_num16(count,fm17.page+1);
        count[i++]='/';quick_num16(count+i,pages);gui_text14(x+132,y+bottom+8,count,MUTE,0x10192c);
        if(w>=560){
            char msg[MC_NAME]={0};
            const char *s=bin?"Restore returns items to their old paths.":fm18.split?
                "Click right to switch. Drag right to copy.":"Drag into a folder. Select for batches.";
            if(fm18.multi||fm18.clip.n){
                int n=quick_num16(msg,fm18.multi?fm18.chosen.n:fm18.clip.n);
                fm_copy17(msg+n,fm18.multi?" selected":fm17.cut?" to move":" to copy");s=msg;
            }else if(*fm18.query)s="Find results. Click Clear to return.";
            else if(*fm17.clip)s=fm_leaf17(fm17.clip);
            quick_clip16(x+223,y+bottom+8,s,(w-388)/8,ICE,0x10192c);
        }
        gui_button14(x+w-149,y+bottom,149,31,bin?"Back to files":"+ New text",BASE,MINT);
        if(fm17.form)fm_modal17(-1,-1);
    }else if(py>=bottom&&py<bottom+31){
        if(px>=w-149){if(bin)fm_go17("");else {fm_clear18();fm_action17(FM_NEW);}}
        else if(px<120){
            fm17.page=clamp(fm17.page+(px<58?-1:1),0,pages-1);fm17.sel[0]=0;
        }
    }
}
