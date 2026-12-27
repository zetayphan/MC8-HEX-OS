/* X7 block backend. Only a private file opened once at startup can receive
   sector writes. Keep the two durable commit barriers in R17 storage.c. */
#define X7_BYTES (72u<<20)
#define X7_SECTORS (X7_BYTES/512u)
#define X7_BLANK_HASH "8bc0264621b25f43723472144e1885ecdfdcbb65c6368d762fa3e8957a3edb6d"
#define PATHLEN 260
#define INVALID ((H)(S)-1)
#define BADATTR 0xffffffffu
#define READ_ACCESS 0x80000000u
#define WRITE_ACCESS 0x40000000u
static W home[PATHLEN],disk_path[PATHLEN],exe_path[PATHLEN];
static H disk=INVALID;
static const W *const caption=L"MC-8 R17  |  Solo VM";
static U wide_len(const W *v){U n=0;while(v[n])n++;return n;}
static int append_w(W *to,U cap,const W *s){
    U i=wide_len(to);while(*s&&i+1<cap)to[i++]=*s++;to[i]=0;return !*s;
}
static void decimal_w(W *to,U cap,Q v){
    W t[22];U i=21;t[i]=0;
    do{t[--i]='0'+v%10;v/=10;}while(v);append_w(to,cap,t+i);
}
static void notice(const W *what,const W *where,U flags){
    W message[952]={0};
    append_w(message,952,what);
    if(where){append_w(message,952,L"\n\n");append_w(message,952,where);}
    MessageBoxW(0,message,caption,flags|0x10000);
}
static void stop_error(const W *message,const W *item) __attribute__((noreturn));
static void stop_error(const W *message,const W *item){
    notice(message,item,16);ExitProcess(1);
}
static int join_path(W *dest,const W *base,const W *leaf){
    dest[0]=0;
    U n=wide_len(base);
    return n&&append_w(dest,PATHLEN,base)&&
        (base[n-1]=='\\'||append_w(dest,PATHLEN,L"\\"))&&append_w(dest,PATHLEN,leaf);
}
static int plain_file(const W *p){
    U a=GetFileAttributesW(p);
    return a!=BADATTR&&!(a&(16u|1024u));
}
static int read_file(H h,U off,B *to,U size){
    U got=0;
    return SetFilePointerEx(h,off,0,0)&&ReadFile(h,to,size,&got,0)&&got==size;
}
static int valid_image(H h){
    B id[12];S n;
    if(h==INVALID||!GetFileSizeEx(h,&n)||n!=X7_BYTES||!read_file(h,0,id,12))return 0;
    for(U j=0;j<12;j++)if(id[j]!="MC8-DATA-X7"[j])return 0;
    return 1;
}
static int hash_image(B *bytes,B out[32]){
    H alg=0;
    if(BCryptOpenAlgorithmProvider(&alg,L"SHA256",0,0))return 0;
    int ok=!BCryptHash(alg,0,0,bytes,X7_BYTES,out,32);
    BCryptCloseAlgorithmProvider(alg,0);return ok;
}
/* Publish a new image only after full readback verification. */
static int copy_image(H src,const W *to){
    W leaf[70]={0},temp[PATHLEN];
    append_w(leaf,70,L"disk-");decimal_w(leaf,70,GetCurrentProcessId());
    append_w(leaf,70,L"-");decimal_w(leaf,70,GetTickCount64());append_w(leaf,70,L".tmp");
    if(!join_path(temp,home,leaf))return 0;
    U wrote=0;int ok=0;B a[32],b[32];
    B *bytes=VirtualAlloc(0,X7_BYTES,0x3000,4);
    if(!bytes)return 0;
    if(src){
        if(!valid_image(src)||!read_file(src,0,bytes,X7_BYTES))goto end;
    }else for(U j=0;j<12;j++)bytes[j]="MC8-DATA-X7"[j];
    if(!hash_image(bytes,a))goto end;
    if(!src){
        const char *alphabet="0123456789abcdef";
        for(U j=0;j<32;j++)if(alphabet[a[j]>>4]!=X7_BLANK_HASH[2*j]||
                alphabet[a[j]&15]!=X7_BLANK_HASH[2*j+1])goto end;
    }
    H f=CreateFileW(temp,READ_ACCESS|WRITE_ACCESS,0,0,1,128,0);
    if(f==INVALID)goto end;
    ok=WriteFile(f,bytes,X7_BYTES,&wrote,0)&&wrote==X7_BYTES&&FlushFileBuffers(f)&&
       read_file(f,0,bytes,X7_BYTES)&&hash_image(bytes,b);
    if(!CloseHandle(f))ok=0;
    if(ok)for(U j=0;j<32;j++)if(a[j]!=b[j])ok=0;
    if(ok)ok=MoveFileExW(temp,to,8);
    if(!ok)DeleteFileW(temp);
end:
    VirtualFree(bytes,0,0x8000);return ok;
}
static int offer_image(const W *from){
    if(!plain_file(from))return 0;
    W prompt[720]={0};
    append_w(prompt,720,L"Start R17 Solo with a copy of this X7 data disk?\n\n");
    append_w(prompt,720,from);
    append_w(prompt,720,L"\n\nYes copies it into your new R17 profile and leaves the original in place. No skips this file. Cancel exits without creating a disk.");
    int answer=MessageBoxW(0,prompt,caption,0x10023);
    if(answer==7)return 0;
    if(answer!=6)ExitProcess(0);
    H h=CreateFileW(from,READ_ACCESS,0,0,3,128,0);
    if(h==INVALID||!copy_image(h,disk_path))
        stop_error(L"Unable to copy the 72 MiB X7 image. Close other VMs, check available space and retry. Your source is unchanged.",from);
    CloseHandle(h);return 1;
}
static void open_image(void){
    W local[PATHLEN],nearby[PATHLEN],parent[PATHLEN];
    if(SHGetFolderPathW(0,0x1c,0,0,local)||!join_path(home,local,L"MC8-R17-Solo")||
        wide_len(home)>202||!join_path(disk_path,home,L"MC8_HEX_Data.img"))
        stop_error(L"Windows could not provide a suitable local profile folder.",0);
    CreateDirectoryW(home,0);
    U a=GetFileAttributesW(home);
    if(a==BADATTR||(a&(16|1024))!=16)stop_error(L"Could not use a regular local data directory.",home);
    U n=GetModuleFileNameW(0,exe_path,PATHLEN);
    if(n>=PATHLEN||!n)stop_error(L"Move Solo to a shorter local path.",0);
    if(GetFileAttributesW(disk_path)==BADATTR){
        if(GetLastError()!=2)stop_error(L"Windows could not access the data disk.",disk_path);
        while(n&&exe_path[n-1]!='\\'&&exe_path[n-1]!='/')n--;
        for(U i=0;i<n;i++)parent[i]=exe_path[i];
        parent[n]=0;
        int imported=join_path(nearby,parent,L"MC8_HEX_Data.img")&&offer_image(nearby);
        /* Earlier profiles are read-only import sources, never fallback write targets. */
        if(!imported&&join_path(nearby,local,L"MC8-R16-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&join_path(nearby,local,L"MC8-R15-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&join_path(nearby,local,L"MC8-R14-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&join_path(nearby,local,L"MC8-R13-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&join_path(nearby,local,L"MC8-R12-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&join_path(nearby,local,L"MC8-R8-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&join_path(nearby,local,L"MC8-R8\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&!copy_image(0,disk_path))
            stop_error(L"Unable to create a verified 72 MiB disk. Check free space and permissions or close the other Solo window.",home);
    }
    if(!plain_file(disk_path))stop_error(L"Solo needs an ordinary X7 disk image.",disk_path);
    disk=CreateFileW(disk_path,READ_ACCESS|WRITE_ACCESS,0,0,3,128,0);
    if(disk==INVALID)stop_error(L"Solo could not lock the disk. Close other instances or check folder permissions.",disk_path);
    if(!valid_image(disk))stop_error(L"Expected a 72 MiB MC-8 X7 disk. The file has been preserved. Back it up before trying another disk.",disk_path);
}
static B cache[128*512];
static U cache_base,cache_read,cache_wrote;
static int io_failed;
static int commit_block(void){
    if(io_failed)return 0;
    if(!cache_wrote)return 1;
    U done=0,size=cache_wrote*512;
    if(!SetFilePointerEx(disk,cache_base*512,0,0)||!WriteFile(disk,cache,size,&done,0)||done!=size){
        io_failed=1;return 0;
    }
    cache_wrote=0;return 1;
}
int ata_flush(void){
    cache_read=0;
    if(!commit_block()||!FlushFileBuffers(disk)){io_failed=1;return 0;}
    return 1;
}
int ata_sector(U lba,int wr,void *bytes){
    if(lba>=X7_SECTORS||io_failed||!bytes)return 0;
    B *p=bytes;
    if(wr){
        if(!lba)return 0; /* Preserve the volume header. */
        cache_read=0;
        if(cache_wrote&&(cache_wrote==128||lba!=cache_base+cache_wrote)&&!commit_block())return 0;
        if(!cache_wrote)cache_base=lba;
        for(U j=0;j<512;j++)cache[cache_wrote*512+j]=p[j];
        cache_wrote++;
    }else{
        if(!commit_block())return 0;
        if(!cache_read||lba-cache_base>=cache_read){
            cache_base=lba;U span=X7_SECTORS-lba;if(span>128)span=128;
            if(!read_file(disk,lba*512,cache,span*512)){io_failed=1;return 0;}
            cache_read=span;
        }
        for(U j=0;j<512;j++)p[j]=cache[(lba-cache_base)*512+j];
    }
    return 1;
}
static void save_backup(void){
    W filename[56]={0},name[PATHLEN],t[8];GetLocalTime(t);
    append_w(filename,56,L"MC8_Backup_");
    const U order[]={0,1,3,4,5,6};
    for(U i=0;i<6;i++){
        if(i==3)append_w(filename,56,L"_");
        if(t[order[i]]<10)append_w(filename,56,L"0");
        decimal_w(filename,56,t[order[i]]);
    }
    append_w(filename,56,L"_");decimal_w(filename,56,GetTickCount64()%1000000);
    append_w(filename,56,L".img");
    if(!ata_flush()||!join_path(name,home,filename)||!copy_image(disk,name)){
        notice(L"Could not save a verified copy. Check the disk and free space.",home,16);
        return;
    }
    notice(L"Backup of the last saved state verified. Unsaved changes remain in the running desktop.",name,64);
}
