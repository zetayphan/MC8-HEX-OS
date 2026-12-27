/* Twenty indexed snapshots. Every fifth generation seeds an independent
   baseline. Keep five baselines so no live delta loses its predecessor
   when the ring wraps. A missing base forces a standalone snapshot. */
static int point_name19(W *name,U slot,int base){
    W leaf[]=L"MC8_Auto_01.x8";
    if(slot>=20)return 0;
    if(base){leaf[4]='B';leaf[5]='a';leaf[6]='s';leaf[7]='e';}
    leaf[9]=(slot+1)/10+48;leaf[10]=(slot+1)%10+48;
    return join_path(name,home,leaf);
}
static U baseline19(U g,B *out,U cap){
    W path[PATHLEN];
    if(!g||!point_name19(path,((g-1)/5)%5,1)||!plain_file(path))return 0;
    H f=CreateFileW(path,READ_ACCESS,0,0,3,128,0);
    if(f==INVALID)return 0;
    U n=x8read19(f,2,out,cap,g,0,0);CloseHandle(f);return n;
}
static int publish19(const B *src,U n,U g,int base,const B *ref,U len,U bg){
    W dest[PATHLEN],tmp[PATHLEN],leaf[56]={0};
    if(!point_name19(dest,base?((g-1)/5)%5:(g-1)%20,base))return 0;
    append_w(leaf,56,L"snap-");decimal_w(leaf,56,GetCurrentProcessId());
    append_w(leaf,56,L"-");decimal_w(leaf,56,GetTickCount64());append_w(leaf,56,L".tmp");
    if(!join_path(tmp,home,leaf))return 0;
    H f=CreateFileW(tmp,READ_ACCESS|WRITE_ACCESS,0,0,1,128,0);
    if(f==INVALID)return 0;
    int ok=x8write19(f,2,src,n,g,ref,len,bg);
    B *p=VirtualAlloc(0,n,0x3000,4);
    if(!p)ok=0;
    if(ok&&ref)__builtin_memcpy(p,ref,n<len?n:len);
    if(ok)ok=x8read19(f,2,p,n,g,bg,len)==n&&equal19(p,src,n);
    if(p)VirtualFree(p,0,0x8000);
    if(!CloseHandle(f))ok=0;
    if(ok)ok=MoveFileExW(tmp,dest,9);
    if(!ok)DeleteFileW(tmp);
    return ok;
}
int vm_checkpoint17(const B *src,U n,U g){
    if(!g||!src||!n||n>X8_MAX)return 0;
    U bg=g-(g-1)%5,len=0;B *ref=0;
    if(g==bg)publish19(src,n,g,1,0,0,0);
    else{
        ref=VirtualAlloc(0,X8_MAX,0x2000,4);
        if(ref&&VirtualAlloc(ref,X8_MAX,0x1000,4))len=baseline19(bg,ref,X8_MAX);
    }
    int ok=publish19(src,n,g,0,len?ref:0,len,len?bg:0);
    if(ref)VirtualFree(ref,0,0x8000);
    delta19=ok&&len;
    return ok;
}
U vm_get_point17(U slot,B *out,U cap){
    W path[PATHLEN];Header19 h;U n=0;
    if(!point_name19(path,slot,0)||!plain_file(path))return 0;
    H f=CreateFileW(path,READ_ACCESS,0,0,3,128,0);
    if(f==INVALID)return 0;
    if(read_file(f,0,(B*)&h,512)&&h.gen&&(h.gen-1)%20==slot&&
       (!h.base||h.base==h.gen-(h.gen-1)%5)){
        U bn=h.base?baseline19(h.base,out,cap):0;
        if(!h.base||bn)n=x8read19(f,2,out,cap,h.gen,h.base,bn);
    }
    CloseHandle(f);return n;
}
