static W root19[PATHLEN],choice19[PATHLEN];
extern void vm_restored17(void);
/* Each named account has a fixed directory independent of its label.
   Display names are never interpreted as Windows paths. */
enum {USERS19=11};
static const W *profiles19[]={L"Personal",L"Workshop",L"Vault",L"User01",L"User02",L"User03",L"User04",L"User05",L"User06",L"User07",L"User08"};
static char users19[USERS19][11]={"Personal","Workshop","Vault"};
const char *vm_user19(U id){return id<USERS19?users19[id]:"";}
static int valid_user19(const char *s){
    if(!s||!*s)return 0;
    for(U i=0;i<11;i++){
        char c=s[i];
        if(!c)return 1;
        if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'))return 0;
    }
    return 0;
}
static int label_path19(W *out,U i){
    W leaf[]=L"User01.name";leaf[5]+=i-3;
    return join_path(out,root19,leaf);
}
static void load_users19(void){
    W name[PATHLEN];
    for(U i=3;i<USERS19;i++){
        if(!label_path19(name,i)||!plain_file(name))continue;
        H f=CreateFileW(name,READ_ACCESS,1,0,3,128,0);
        if(f==INVALID)continue;
        char value[11]={0};S len=0;
        if(GetFileSizeEx(f,&len)&&len==11&&read_file(f,0,(B*)value,11)&&valid_user19(value)){
            for(U j=0;j<11;j++)users19[i][j]=value[j];
        }
        CloseHandle(f);
    }
}
int vm_add_user19(const char *s){
    if(!valid_user19(s))return -1;
    U k=USERS19;
    W name[PATHLEN],folder[PATHLEN];
    for(U i=0;i<USERS19;i++){
        if(!*users19[i]){
            if(k==USERS19&&label_path19(name,i)&&GetFileAttributesW(name)==BADATTR&&GetLastError()==2&&
               join_path(folder,root19,profiles19[i])&&GetFileAttributesW(folder)==BADATTR&&GetLastError()==2)k=i;
            continue;
        }
        U j=0;
        while(s[j]&&((s[j]|32)==(users19[i][j]|32)))j++;
        if(!s[j]&&!users19[i][j])return -2;
    }
    if(k==USERS19||!label_path19(name,k))return -3;
    H f=CreateFileW(name,WRITE_ACCESS,0,0,1,128,0);
    if(f==INVALID)return 0;
    char value[11]={0};for(U i=0;s[i];i++)value[i]=s[i];
    int ok=write_at19(f,0,value,11)&&FlushFileBuffers(f);
    if(!CloseHandle(f))ok=0;
    if(!ok){DeleteFileW(name);return 0;}
    for(U i=0;i<11;i++)users19[k][i]=value[i];
    return 1;
}
static void account19(void){
    root19[0]=0;append_w(root19,PATHLEN,home);
    if(!join_path(choice19,root19,L"active.profile"))stop_error(L"Profile path too long.",home);
    load_users19();
    if(plain_file(choice19)){
        H f=CreateFileW(choice19,READ_ACCESS,1,0,3,128,0);
        B c=0;
        if(f==INVALID||!read_file(f,0,&c,1)||c>=USERS19||!*users19[c])stop_error(L"Invalid active profile. Rename active.profile to reset.",choice19);
        CloseHandle(f);profile19=c;
    }
    if(!profile19)return;
    if(!join_path(home,root19,profiles19[profile19]))stop_error(L"Profile path too long.",root19);
    CreateDirectoryW(home,0);
    U a=GetFileAttributesW(home);
    if(a==BADATTR||(a&(16|1024))!=16)stop_error(L"Cannot open profile directory.",home);
}
int vm_switch19(U id){
    if(id>=USERS19||!*users19[id]||profile19==id)return 0;
    W prompt[720]={0},temp[PATHLEN],leaf[40]={0};
    append_w(prompt,720,L"Switch to ");W label[12]={0};for(U j=0;users19[id][j];j++)label[j]=(B)users19[id][j];append_w(prompt,720,label);
    append_w(prompt,720,L" and restart? Unsaved changes will be lost. Save disk before switching.");
    if(id==2)append_w(prompt,720,L"\n\nVault uses your Windows sign-in to protect its disk and snapshots. Keep separate copies of important files.");
    if(MessageBoxW(0,prompt,caption,0x10034)!=6)return -1;
#ifdef SOLO_HOST_TEST
    if(id==2)return 0;
#endif
    append_w(leaf,40,L"profile-");decimal_w(leaf,40,GetCurrentProcessId());
    append_w(leaf,40,L".tmp");
    if(!join_path(temp,root19,leaf))return 0;
    H h=CreateFileW(temp,WRITE_ACCESS,0,0,1,128,0);if(h==INVALID)return 0;
    B val=id;
    int ok=write_at19(h,0,&val,1)&&FlushFileBuffers(h);
    if(!CloseHandle(h))ok=0;
    if(!ok||!MoveFileExW(temp,choice19,9)){DeleteFileW(temp);return 0;}
    vm_restored17();return 1;
}
static int valid_image(H f){
    S n=0;B b[16];
    if(f==INVALID||!GetFileSizeEx(f,&n)||(n!=X8_INIT&&n!=X8_LARGE)||!read_file(f,0,b,16)||
        !equal19(b,(const B*)"MC8-DATA-X8",12)||b[12]!=1||b[13]!=(profile19==2))return 0;
    capacity19=n;return 1;
}
static int clone19(H src,H dest){
    B *a=VirtualAlloc(0,2*MIB19,0x3000,4);
    if(!a)return 0;
    int ok=1;
    for(U off=0;ok&&off<capacity19;off+=MIB19)
        ok=read_file(src,off,a,MIB19)&&write_at19(dest,off,a,MIB19)&&
           read_file(dest,off,a+MIB19,MIB19)&&equal19(a,a+MIB19,MIB19);
    VirtualFree(a,0,0x8000);return ok;
}
/* Validate X7 on an independent input handle. Produce X8 commits without
   modifying the source or replacing an existing R19 image. */
extern int import_valid19(const B *,U);
static int migrate19(H from,H f){
    S n;B b[512];
    if(!GetFileSizeEx(from,&n)||n!=X7_BYTES||!read_file(from,0,b,512)||
       !equal19(b,(const B*)"MC8-DATA-X7",12))return 0;
    int good=0,invalid=0;
    for(U slot=0;slot<2;slot++){
        U off=(1+66145*slot)*512,head[4];
        if(!read_file(from,off,(B*)head,16))return 0;
        if(!(head[0]|head[1]|head[2]|head[3]))continue;
        U files=head[3]>>8;
        if(!head[1]||files>4096||(head[3]&255)!=7){invalid++;continue;}
        U bytes=(16+files*8268+511)&~511u;
        B *p=VirtualAlloc(0,bytes,0x3000,4);
        if(!p)return 0;
        int ok=read_file(from,off,p,bytes);
        if(ok&&!import_valid19(p,bytes)){invalid++;VirtualFree(p,0,0x8000);continue;}
        B verify[32];
        ok=ok&&digest19(p,bytes,verify)&&x8write19(f,slot,p,bytes,head[1],0,0,0)&&
           x8read19(f,slot,p,bytes,head[1],0,0)==bytes;
        B after[32];
        ok=ok&&digest19(p,bytes,after)&&equal19(after,verify,32);
        VirtualFree(p,0,0x8000);if(!ok)return 0;good++;
    }
    if(invalid&&good)notice(L"One X7 save was invalid. The other verified save was imported. Keep the original disk.",0,48);
    return good||!invalid;
}
static int copy_image(H src,const W *to){
    W temp[PATHLEN],leaf[64]={0};
    append_w(leaf,64,L"disk-");decimal_w(leaf,64,GetCurrentProcessId());
    append_w(leaf,64,L"-");decimal_w(leaf,64,GetTickCount64());append_w(leaf,64,L".tmp");
    if(!join_path(temp,home,leaf))return 0;
    H f=CreateFileW(temp,READ_ACCESS|WRITE_ACCESS,0,0,1,128,0);
    if(f==INVALID)return 0;
    int ok=0;
    if(src&&valid_image(src))ok=clone19(src,f);
    else{
        B id[512]="MC8-DATA-X8";id[12]=1;id[13]=profile19==2;
        capacity19=X8_INIT;
        ok=write_at19(f,0,id,512)&&SetFilePointerEx(f,capacity19,0,0)&&SetEndOfFile(f)&&(!src||migrate19(src,f));
    }
    ok=ok&&FlushFileBuffers(f)&&valid_image(f);
    if(!CloseHandle(f))ok=0;
    if(ok)ok=MoveFileExW(temp,to,8);
    if(!ok)DeleteFileW(temp);
    return ok;
}
