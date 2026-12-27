/* Workspaces exchange files using the Lite 10 backup envelope.
   The active workspace occupies RAMFS. Inactive sets are ordinary ZIP blobs.
   Stage all record counts, checksums and file names before committing. */
#define LP_ROOT "profiles/"
#define LP_CURRENT LP_ROOT "current"
static int lp_valid(const char *s){
    if(!*s||lx_len(s)>24)return 0;
    while(*s){
        if(!((*s>='a'&&*s<='z')||(*s>='0'&&*s<='9')||*s=='-'||*s=='_'))return 0;
        s++;
    }
    return 1;
}
static const char *lp_current(void){
    int i=ram_index(LP_CURRENT);
    return i>=0&&!ramfiles[i].binary&&lp_valid(ramfiles[i].data)?ramfiles[i].data:"main";
}
static void lp_path(char *dst,const char *name){
    unsigned n=lx_len(name);memcpy(dst,LP_ROOT,9);memcpy(dst+9,name,n);memcpy(dst+9+n,".zip",5);
}
static int lp_pack(int internal,const uint8_t *desktop,unsigned bytes){
    az_start();
    /* An external Lite archive has one entry per logical file. Index the
       continuations first because the free-list can place them out of order. */
    static unsigned skip[MC_FILES];
    memset(skip,0,sizeof skip);
    if(!internal)for(unsigned i=0;i<MC_FILES;i++){
        const struct mc_ramfile *r=ramfiles+i;
        if(!r->used||r->length!=MC_DATA||lx_prefix(r->name,LP_ROOT))continue;
        for(unsigned part=1;part<1000;part++){
            char p[MC_NAME];if(!mc_blob_name(p,r->name,part))break;
            int k=ram_index(p);if(k<0)break;
            skip[k]=1;if(ramfiles[k].length<MC_DATA)break;
        }
    }
    const char *marker="{\"format\":1}";
    if(!az_add("HEX-Lite-10.json",(const uint8_t*)marker,lx_len(marker),0))return 0;
    if(desktop&&!az_add("state/desktop10.json",desktop,bytes,0))return 0;
    for(unsigned i=0;i<MC_FILES;i++){
        const struct mc_ramfile *r=ramfiles+i;
        if(!r->used||skip[i]||lx_prefix(r->name,LP_ROOT)||(!internal&&str_eq(r->name,".hx12.key")))continue;
        if(desktop&&str_eq(r->name,".state/desktop10.json"))continue;
        if(!zname(r->name))return 0;
        char item[80];
        int state=lx_prefix(r->name,".state/");
        const char *tail=r->name+(state?7:0);
        memcpy(item,state?"state/":"files/",6);memcpy(item+6,tail,lx_len(tail)+1);
        if(!internal&&!state){
            for(unsigned j=6;item[j];j++)if(item[j]=='/'){
                char hold=item[j+1];item[j+1]=0;
                unsigned prior=0;
                for(unsigned k=0;k<az_entries;k++)
                    if(az_pos[k].len==j+1&&lx_prefix((const char*)zip_buf+az_pos[k].off+30,item)){prior=1;break;}
                if(!prior&&!az_add(item,(const uint8_t*)"",0,0))return 0;
                item[j+1]=hold;
            }
        }
        if(!internal&&r->length==MC_DATA){
            int n=mc_blob_read(r->name,az_source,sizeof az_source);
            if(n<0||!az_add(item,az_source,n,r->binary))return 0;
        }else if(!az_add(item,(const uint8_t*)r->data,r->length,r->binary))return 0;
    }
    return az_finish();
}
static int lp_backup(int internal){return lp_pack(internal,0,0);}
static int lp_in_set(const char *s,const char *base){
    if(!lx_prefix(s,base))return 0;
    const char *p=s+lx_len(base);
    if(!*p)return 1;
    if(lx_len(p)!=4||*p!='.')return 0;
    for(int j=1;j<=3;j++)if(p[j]<'0'||p[j]>'9')return 0;
    return 1;
}
static int lp_dirty(void){
    for(unsigned i=0;i<16;i++)if(lx_docs[i].dirty)return 1;
    return 0;
}
static int lp_switch(const char *to,const char *external,int create){
    if(!lp_valid(to)||str_eq(to,lp_current()))return 0;
    if(lp_dirty()){print("Save open document drafts before switching\n");return 0;}
    char from[MC_NAME],target[MC_NAME];
    lp_path(from,lp_current());lp_path(target,to);
    if(ram_index(from)>=0)return 0;
    if((create||external)&&ram_index(target)>=0)return 0;
    az_count=0;
    if(!create){
        int n=mc_blob_read(external?external:target,zip_buf,AZ_CAP);
        if(n<22||!az_restore(n,"",external?2:1))return 0;
    }
    if(!lp_backup(1))return 0;
    for(unsigned i=0;i<MC_FILES;i++){
        const struct mc_ramfile *r=ramfiles+i;
        if(!r->used||!lx_prefix(r->name,LP_ROOT)||str_eq(r->name,LP_CURRENT))continue;
        if(!external&&!create&&lp_in_set(r->name,target))continue;
        if(!az_stage_add(r->name,(const uint8_t*)r->data,r->length,r->binary))return 0;
    }
    if(!az_stage_add(from,zip_buf,az_at,1)||
       !az_stage_add(LP_CURRENT,(const uint8_t*)to,lx_len(to),0))return 0;
    memset(ramfiles,0,sizeof ramfiles);memcpy(ramfiles,az_stage,az_count*sizeof *az_stage);
    memset(lx_docs,0,sizeof lx_docs);lx_doc=lx_page=0;lx_filter[0]=0;
#ifdef HAVE_PAINT_PREVIEW
    paint_preview_clear();
#endif
    memset(canvas,0,sizeof canvas);memset(back,0,sizeof back);
    panel=HOME;backdrop.enabled=focus_end=focus_done=theme=0;pen=1;
    lx_calc_n=0;sample_count=0;
    if(ram_index("desktop.mcp")>=0)lx_prefs("preset load desktop.mcp");
    return 1;
}
void lite_profile_resume(const char *name){APP11_VOID(A_LITE) 
    if(lp_switch(name,0,0)){print("Active file workspace  ");print(lp_current());putc(10);}
    else print("Switch cancelled. Check free space and open drafts.\n");
}
static int lp_cmd(const char *s){
    if(str_eq(s,"profile pin")||str_eq(s,"profile unpin")){
        if(wm_pin_profile)wm_pin_profile(s[8]=='p'?1:3,lp_current());
        return 1;
    }
    const char *a;
    char path[MC_NAME];
    if((a=take(s,"backup"))){
        if(!zname(a)||lx_prefix(a,LP_ROOT)||ram_index(a)>=0||!lp_backup(0)||mc_blob_write(a,zip_buf,az_at)<0)
            print("Backup needs a new name and free RAM records\n");
        else {print("Lite ZIP backup  ");print_num(az_at);print(" bytes\n");}
        return 1;
    }
    int ok=0;
    if((a=take(s,"restore"))){
        if(lx_arg(&a,path)&&!lx_prefix(path,LP_ROOT))ok=lp_switch(a,path,0);
    }else if((a=take(s,"profile new")))ok=lp_switch(a,0,1);
    else if((a=take(s,"profile use"))){
        if(lp_valid(a)&&wm_pin_profile&&wm_pin_profile(4,a))return 1;
        ok=lp_switch(a,0,0);
    }
    else if(str_eq(s,"profile")||str_eq(s,"profile list")||str_eq(s,"profiles")){
        print("Active file workspace  ");print(lp_current());putc('\n');
        for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used&&lx_prefix(ramfiles[i].name,LP_ROOT)){
            const char *name=ramfiles[i].name+9;
            unsigned n=lx_len(name);
            if(n>4&&str_eq(name+n-4,".zip")){
                for(unsigned j=0;j<n-4;j++)putc(name[j]);
                putc('\n');
            }
        }
        print("profile new NAME / profile use NAME\nbackup FILE.zip / restore FILE.zip NEWNAME\n"
              "profile pin / profile unpin. Running apps stay shared.\n");
        return 1;
    }else return 0;
    if(ok){print("Active file workspace  ");print(lp_current());putc('\n');}
    else print("Switch cancelled. Check names, ZIP integrity and space.\n");
    return 1;
}
