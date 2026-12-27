/* X8 block backend with read-only X7 migration. Only a private file opened once at startup can receive
   sector writes. Keep the two durable commit barriers in R19 storage.c. */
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
static const W *const caption=L"MC-8 R17 Plus  |  Solo VM";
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
#include "x8wire19.inc"
#include "x8profile19.inc"
static int offer_image(const W *from){
    if(!plain_file(from))return 0;
    W prompt[720]={0};
    append_w(prompt,720,L"Copy this disk to the R17 Plus profile? An X7 source will be upgraded to X8.\n\n");
    append_w(prompt,720,from);
    append_w(prompt,720,L"\n\nYes copies it into your new R17 Plus profile and leaves the original in place. No skips this file. Cancel exits without creating a disk.");
    int answer=MessageBoxW(0,prompt,caption,0x10023);
    if(answer==7)return 0;
    if(answer!=6)ExitProcess(0);
    H h=CreateFileW(from,READ_ACCESS,0,0,3,128,0);
    if(h==INVALID||!copy_image(h,disk_path))
        stop_error(L"Unable to import this disk. Check the format and both save slots. Close other VMs, check available space and retry. Your source is unchanged.",from);
    CloseHandle(h);return 1;
}
static void open_image(void){
    W local[PATHLEN],nearby[PATHLEN],parent[PATHLEN];
    if(SHGetFolderPathW(0,0x1c,0,0,local)||!join_path(home,local,L"MC8-R17-Plus")||
        wide_len(home)>202||!join_path(disk_path,home,L"MC8_HEX_Data.img"))
        stop_error(L"Windows could not provide a suitable local profile folder.",0);
    CreateDirectoryW(home,0);
    U a=GetFileAttributesW(home);
    if(a==BADATTR||(a&(16|1024))!=16)stop_error(L"Could not use a regular local data directory.",home);
    account19();
    if(!join_path(disk_path,home,L"MC8_HEX_Data.img"))stop_error(L"Path too long.",home);
    U n=GetModuleFileNameW(0,exe_path,PATHLEN);
    if(n>=PATHLEN||!n)stop_error(L"Move Solo to a shorter local path.",0);
    if(GetFileAttributesW(disk_path)==BADATTR){
        if(GetLastError()!=2)stop_error(L"Windows could not access the data disk.",disk_path);
        while(n&&exe_path[n-1]!='\\'&&exe_path[n-1]!='/')n--;
        for(U i=0;i<n;i++)parent[i]=exe_path[i];
        parent[n]=0;
        int imported=profile19==0&&join_path(nearby,parent,L"MC8_HEX_Data.img")&&offer_image(nearby);
        /* Earlier profiles are read-only import sources, never fallback write targets. */
        if(!imported&&profile19==0&&join_path(nearby,local,L"MC8-R17-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&profile19==0&&join_path(nearby,local,L"MC8-R19-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&profile19==0&&join_path(nearby,local,L"MC8-R18-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&profile19==0&&join_path(nearby,local,L"MC8-R16-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&profile19==0&&join_path(nearby,local,L"MC8-R15-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&profile19==0&&join_path(nearby,local,L"MC8-R14-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&profile19==0&&join_path(nearby,local,L"MC8-R13-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&profile19==0&&join_path(nearby,local,L"MC8-R12-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&profile19==0&&join_path(nearby,local,L"MC8-R8-Solo\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&profile19==0&&join_path(nearby,local,L"MC8-R8\\MC8_HEX_Data.img"))imported=offer_image(nearby);
        if(!imported&&!copy_image(0,disk_path))
            stop_error(L"Unable to create a verified 256 MiB X8 disk. Check free space and permissions or close the other Solo window.",home);
    }
    if(!plain_file(disk_path))stop_error(L"Solo needs a regular X8 disk image.",disk_path);
    disk=CreateFileW(disk_path,READ_ACCESS|WRITE_ACCESS,0,0,3,128,0);
    if(disk==INVALID)stop_error(L"Solo could not lock the disk. Close other instances or check folder permissions.",disk_path);
    if(!valid_image(disk))stop_error(L"Expected an X8 disk for this profile. The file has been preserved. Back it up before trying another disk.",disk_path);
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
