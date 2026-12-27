/* RAMFS folders are implicit, with .lite-dir markers for empty directories.
   Build a complete plan using the ZIP staging arena before moving any slot. */
static int lx_under(const char *name,const char *dir){return lx_prefix(name,dir)&&name[lx_len(dir)]=='/';}
static int lx_end(const char *s,const char *tail){
    unsigned n=lx_len(s),m=lx_len(tail);return n>=m&&str_eq(s+n-m,tail);
}
static int lx_part(const char *name){
    unsigned n=lx_len(name);
    if(n<5||name[n-4]!='.')return 0;
    unsigned part=0;
    for(unsigned j=n-3;j<n;j++){
        if(name[j]<'0'||name[j]>'9')return 0;
        part=part*10+name[j]-'0';
    }
    if(!part)return 0;
    char base[MC_NAME],prev[MC_NAME];memcpy(base,name,n-4);base[n-4]=0;
    for(unsigned i=0;i<part;i++){
        if(!mc_blob_name(prev,base,i))return 0;
        int r=ram_index(prev);if(r<0||ramfiles[r].length!=MC_DATA)return 0;
    }
    return 1;
}
static int lx_available_tree(const char *to){
    if(!zname(to)||lx_part(to))return 0;
    for(unsigned i=0;i<MC_FILES;i++){
        const struct mc_ramfile *f=ramfiles+i;
        if(f->used&&(str_eq(f->name,to)||lx_under(f->name,to)||lx_under(to,f->name)))return 0;
    }
    return 1;
}
static int lx_transfer(const char *name,const char *to,int move){
    if(!zname(name)||lx_part(name)||!lx_available_tree(to)||lx_under(to,name))return 0;
    int id=ram_index(name);unsigned prefix=lx_len(name),t=lx_len(to);
    static unsigned slots[MC_FILES];
    az_count=0;
    for(unsigned i=0;i<MC_FILES;i++){
        const struct mc_ramfile *f=ramfiles+i;
        if(!f->used||!lx_under(f->name,name))continue;
        if(id>=0||t+lx_len(f->name+prefix)>=MC_NAME)return 0;
        struct mc_ramfile *out=az_stage+az_count;
        slots[az_count++]=i;*out=*f;
        memset(out->name,0,MC_NAME);memcpy(out->name,to,t);
        memcpy(out->name+t,f->name+prefix,lx_len(f->name+prefix));
    }
    if(id>=0){
        char path[MC_NAME];
        while(id>=0){
            if(az_count==1000)return 0;
            struct mc_ramfile *out=az_stage+az_count;
            slots[az_count]=id;*out=ramfiles[id];memset(out->name,0,MC_NAME);
            if(!mc_blob_name(out->name,to,az_count)||!lx_available_tree(out->name))return 0;
            az_count++;
            if(out->length<MC_DATA)break;
            if(mc_blob_name(path,to,az_count)&&ram_index(path)>=0)return 0;
            if(!mc_blob_name(path,name,az_count))break;
            id=ram_index(path);
        }
    }
    if(!az_count)return 0;
    if(!move)return az_commit();
    for(unsigned i=0;i<az_count;i++)ramfiles[slots[i]]=az_stage[i];
    return 1;
}
