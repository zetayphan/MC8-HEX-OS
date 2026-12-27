/* Validate every target and destination record before applying the batch.
   Any conflicts, drafts or a full guest disk abort the entire operation. */
static const char *fm_batch_apply18(const struct fm_batch18 *b,const char *target,int move,int trash){
    static unsigned short ids[MC_FILES],space[MC_FILES];
    static char paths[MC_FILES][MC_NAME];
    int count=0,available=0;
    if(!b->n)return "Select files first.";
    if(!trash&&fm_same17(target,"trash"))return "Choose a user folder.";
    fm_index17();
    for(int i=0;i<MC_FILES;i++)if(!ramfiles[i].used)space[available++]=i;
    for(int j=0;j<b->n;j++){
        const char *src=b->path[j];
        char dst[MC_NAME];
        if(fm_protect17(src)||fm_same17(src,"trash")||fm_tab17(src))return "Close open tabs and select user files.";
        if(!fm_join17(dst,target,trash?src:fm_leaf17(src)))return "A target path is too long.";
        const char *e=fm_check17(dst,trash);if(e)return e;
        for(int k=0;k<b->n;k++){
            if(fm_same17(dst,b->path[k]))return "Choose another folder.";
            if(k<j&&!trash&&str_eq(fm_leaf17(src),fm_leaf17(b->path[k])))return "Two files share a name.";
        }
        int id=fm_lookup17(src),start=count,length=console_len14(src),dlen=console_len14(dst);
        if(b->dir[j]?id>=0:id<0||fm17.owner[id]!=id)return "Selection changed. Select again.";
        for(int i=0;i<MC_FILES;i++){
            const struct mc_ramfile *r=ramfiles+i;
            if(!r->used||(b->dir[j]?!fm_below17(r->name,src):fm17.owner[i]!=id))continue;
            if(count>=MC_FILES||fm_protect17(r->name))return "Cannot transfer protected records.";
            if(dlen+console_len14(r->name+length)>=MC_NAME)return "A target path is too long.";
            fm_copy17(paths[count],dst);fm_copy17(paths[count]+dlen,r->name+length);
            ids[count++]=i;
        }
        if(count==start)return "A selected item is missing.";
    }
    if(!move&&(available<count||!fm_room18(count)))return "Insufficient guest space. Check F11.";
    for(int k=0;k<count;k++){
        struct mc_ramfile *r=ramfiles+ids[k];
        if(!move){ramfiles[space[k]]=*r;r=ramfiles+space[k];}
        for(int t=0;t<MC_NAME;t++)r->name[t]=0;
        fm_copy17(r->name,paths[k]);
    }
    return 0;
}
/* Per-extension associations are restricted to built-in viewers. */
enum {FH_AUTO18,FH_EDITOR18,FH_HEX18,FH_SOUND18,FH_IMAGE18};
static int fm_sound18(const char *p){return fm_suffix17(p,".mp3")||fm_suffix17(p,".wav");}
static int fm_handler_ok18(int h,int id){
    if(id<0||id>=MC_FILES||!ramfiles[id].used)return 0;
    const char *p=ramfiles[id].name;
    return h==FH_AUTO18||h==FH_HEX18||(h==FH_EDITOR18&&!ramfiles[id].binary)||
           (h==FH_SOUND18&&fm_sound18(p))||(h==FH_IMAGE18&&fm_image17(p));
}
static int fm_assoc18(const char *p,int save){
    const char *ext=0;
    for(const char *s=fm_leaf17(p);*s;s++)if(*s=='.')ext=s+1;
    if(!ext||!*ext||console_len14(ext)>12)return save<0?0:-1;
    char name[MC_NAME]="sys18/open-";fm_copy17(name+11,ext);
    int id=ram_index(name);
    if(id>=0){
        struct mc_ramfile *r=ramfiles+id;
        if(!r->binary||r->length!=2||r->data[0]!='H'||r->data[1]<0||r->data[1]>4)return save<0?0:-1;
        if(save>=0){if(fm_tab17(name))return -1;r->data[1]=save;}
        return r->data[1];
    }
    if(save<=0)return 0;
    uint8_t data[]={'H',(uint8_t)save};
    return !fm_tab17(name)&&fm_room18(1)&&ram_binary(name,data,sizeof data)?save:-1;
}
static void fm_launch18(const struct fm_row17 *r,int handler){
    int id=r->id;
    const char *name=r->name;
    if(!fm_handler_ok18(handler,id)){gui_notify14("No matching file viewer.",0);return;}
    if(!handler)handler=!ramfiles[id].binary?FH_EDITOR18:fm_sound18(name)?FH_SOUND18:fm_image17(name)?FH_IMAGE18:FH_HEX18;
    if(handler==FH_EDITOR18){
        if(gui_lite14()){
            if(!lite_open_record15(id))gui_notify14("Close a tab to open this document.",0);
            sync_view();
        }
    }else if(handler==FH_SOUND18){
        if(gui_lite14()){
            char command[80]="audio play ";fm_copy17(command+11,name);app_command(5,command);sync_view();
        }
    }else if(handler==FH_IMAGE18)fm_form17(FM_IMAGE,0,id);
    else{fm18.split=0;fm17.hex=1;gui_notify14("Hex preview. Export copies all bytes.",1);}
}
#include "filezip18.inc"
