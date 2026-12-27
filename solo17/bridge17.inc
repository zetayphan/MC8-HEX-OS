/* Windows common dialogs run on the serialized board thread. Guest code
   receives a buffer and a sanitized leaf only. No arbitrary host path API. */
static H host_dialog_window17;
typedef struct {
    U size;H owner,instance;const W *filter;W *custom;U max_custom,filter_index;
    W *file;U max_file;W *file_title;U max_title;
    const W *folder,*title;U flags;W file_offset,extension_offset;
    const W *default_extension;S data;H hook;const W *template_name;
    H reserved;U reserved_flags,flags_ex;
} Open17;
_Static_assert(sizeof(Open17)==152&&__builtin_offsetof(Open17,file)==48&&
               __builtin_offsetof(Open17,flags)==96,"OPENFILENAMEW x64 ABI");
extern OSABI int GetOpenFileNameW(Open17 *);
extern OSABI int GetSaveFileNameW(Open17 *);
extern OSABI U CommDlgExtendedError(void);
static int choose17(W *name,int write){
    Open17 q={0};
    q.size=sizeof q;q.owner=host_dialog_window17;
    q.filter=L"All files\0*.*\0";q.filter_index=1;
    q.title=write?L"Export a new file from MC-8":L"Import a file into MC-8";
    q.file=name;q.max_file=PATHLEN;
    q.flags=0x02000000|0x00080000|0x00000800|8|4|(write?0x00010000:0x00001000);
    if(write?GetSaveFileNameW(&q):GetOpenFileNameW(&q))return 1;
    return CommDlgExtendedError()?-1:0;
}
int vm_import17(B *buffer,U cap,char *leaf){
    W fname[PATHLEN]={0};int pick=choose17(fname,0);
    if(pick<=0)return pick?-2:-1;
    if(!plain_file(fname))return -2;
    H h=CreateFileW(fname,READ_ACCESS,1,0,3,128,0);
    if(h==INVALID)return -2;
    S size=0;int result=-2;
    if(GetFileSizeEx(h,&size)&&size>=0){
        if((Q)size>cap)result=-3;
        else if(!size||read_file(h,0,buffer,(U)size))result=(int)size;
    }
    CloseHandle(h);
    U n=wide_len(fname),start=n;
    while(start&&fname[start-1]!='\\'&&fname[start-1]!='/')start--;
    U j=0;
    for(;start<n&&j<42;start++){
        if(n-start>42-j&&j==30)start=n-12;
        U c=fname[start];if(c>='A'&&c<='Z')c+=32;
        leaf[j++]=(c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='.'||c=='_'?c:'_';
    }
    leaf[j]=0;
    if(leaf[0]=='.')leaf[0]='_';
    return j?result:-2;
}
int vm_export17(const B *data,U n,const char *leaf){
    W fname[PATHLEN]={0};U i=0;
    while(i<63&&leaf[i]){fname[i]=(unsigned char)leaf[i];i++;}
    int choice=choose17(fname,1);
    if(choice<=0)return choice;
    /* CREATE_NEW, even if the filename was selected from an existing file. */
    H h=CreateFileW(fname,WRITE_ACCESS,0,0,1,128,0);
    if(h==INVALID)return -2;
    U done=0;
    int ok=(!n||WriteFile(h,data,n,&done,0))&&done==n&&FlushFileBuffers(h);
    if(!CloseHandle(h))ok=0;
    if(!ok)DeleteFileW(fname);
    return ok?1:-1;
}
/* Three compact X7 records. A temporary file is flushed and its entire
   contents checked before atomically replacing the oldest record. */
static int auto_name17(W *path,U slot){
    W leaf[]=L"MC8_Auto_1.x7";
    if(slot>=3)return 0;
    leaf[9]+=slot;
    return join_path(path,home,leaf);
}
int vm_checkpoint17(const B *src,U count,U generation){
    W target[PATHLEN],tmp[PATHLEN],leaf[54]={0};
    if(!generation||count<512||count>66145*512||!auto_name17(target,(generation-1)%3))return 0;
    append_w(leaf,54,L"point-");decimal_w(leaf,54,GetCurrentProcessId());
    append_w(leaf,54,L"-");decimal_w(leaf,54,GetTickCount64());append_w(leaf,54,L".tmp");
    if(!join_path(tmp,home,leaf))return 0;
    H h=CreateFileW(tmp,READ_ACCESS|WRITE_ACCESS,0,0,1,128,0);
    if(h==INVALID)return 0;
    U done=0;int ok=WriteFile(h,src,count,&done,0)&&done==count&&FlushFileBuffers(h);
    B block[4096];
    for(U i=0;ok&&i<count;i+=sizeof block){
        U m=count-i;if(m>sizeof block)m=sizeof block;
        ok=read_file(h,i,block,m);
        for(U j=0;ok&&j<m;j++)if(src[i+j]!=block[j])ok=0;
    }
    if(!CloseHandle(h))ok=0;
    if(ok)ok=MoveFileExW(tmp,target,9);
    if(!ok)DeleteFileW(tmp);
    return ok;
}
U vm_get_point17(U slot,B *out,U cap){
    W name[PATHLEN];S size=0;
    if(!auto_name17(name,slot)||!plain_file(name))return 0;
    H h=CreateFileW(name,READ_ACCESS,0,0,3,128,0);
    if(h==INVALID)return 0;
    int ok=GetFileSizeEx(h,&size)&&size>=512&&(Q)size<=cap&&!(size%512)&&read_file(h,0,out,(U)size);
    CloseHandle(h);return ok?(U)size:0;
}
int vm_safety17(void){
    W name[PATHLEN],leaf[80]={0},t[8];GetLocalTime(t);
    append_w(leaf,80,L"MC8_PreRestore_");
    decimal_w(leaf,80,t[0]);decimal_w(leaf,80,t[1]);decimal_w(leaf,80,t[3]);
    append_w(leaf,80,L"_");decimal_w(leaf,80,GetCurrentProcessId());append_w(leaf,80,L"_");
    decimal_w(leaf,80,GetTickCount64());append_w(leaf,80,L".img");
    return ata_flush()&&join_path(name,home,leaf)&&copy_image(disk,name);
}
void vm_restored17(void){restarting=1;vm_request_stop();}
/* CPU widget measures the guest worker thread, normalized to one core. */
extern OSABI H GetCurrentThread(void);
extern OSABI int GetThreadTimes(H,Q*,Q*,Q*,Q*);
unsigned vm_cpu17(void){
    static Q t,work;static unsigned sample=101;
    Q now=GetTickCount64(),cr,ex,k,user;
    if(!t||now-t>=500){
        if(!GetThreadTimes(GetCurrentThread(),&cr,&ex,&k,&user))return 101;
        if(t&&now>t&&k+user>=work){
            Q v=(k+user-work)/((now-t)*100);
            sample=v>100?100:(unsigned)v;
        }
        work=k+user;t=now;
    }
    return sample;
}
