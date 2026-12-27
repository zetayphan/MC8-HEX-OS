#ifndef MC8_WINDOWS_H
#define MC8_WINDOWS_H
#ifdef SOLO_HOST_TEST
#define OSABI __attribute__((sysv_abi))
#else
#define OSABI
#endif
typedef unsigned int U;
typedef unsigned long long Q;
typedef unsigned short W;
typedef void *H;
typedef signed long long S;
typedef unsigned char B;
typedef struct {
    U cb; W *reserved,*desk,*title;
    U x,y,cx,cy,xc,yc,attr,flags;
    W show,reserved2; B *res;
    H in,out,err;
} STARTINFO;
typedef struct {H process,thread; U pid,tid;} CHILD;
typedef struct {U length;H descriptor;int inherit;} SEC;
_Static_assert(sizeof(STARTINFO)==104 && sizeof(CHILD)==24 && sizeof(SEC)==24,"x64 ABI");
extern OSABI H GetModuleHandleW(const W*);
extern OSABI int MessageBoxW(H,const W*,const W*,U);
extern OSABI void ExitProcess(U) __attribute__((noreturn));
extern OSABI U GetModuleFileNameW(H,W*,U);
extern OSABI int SHGetFolderPathW(H,int,H,U,W*);
extern OSABI U GetFileAttributesW(const W*);
extern OSABI int CreateDirectoryW(const W*,H);
extern OSABI H CreateFileW(const W*,U,U,SEC*,U,U,H);
extern OSABI int ReadFile(H,H,U,U*,H);
extern OSABI int WriteFile(H,const void*,U,U*,H);
extern OSABI int GetFileSizeEx(H,S*);
extern OSABI int SetFilePointerEx(H,S,S*,U);
extern OSABI int SetEndOfFile(H);
extern OSABI int FlushFileBuffers(H);
extern OSABI int CloseHandle(H);
extern OSABI int MoveFileExW(const W*,const W*,U);
extern OSABI int DeleteFileW(const W*);
extern OSABI int RemoveDirectoryW(const W*);
extern OSABI U GetLastError(void);
extern OSABI U GetCurrentProcessId(void);
extern OSABI Q GetTickCount64(void);
extern OSABI H VirtualAlloc(H,Q,U,U);
extern OSABI int VirtualFree(H,Q,U);
extern OSABI int CreateProcessW(const W*,W*,H,H,int,U,H,const W*,STARTINFO*,CHILD*);
extern OSABI U WaitForSingleObject(H,U);
extern OSABI int GetExitCodeProcess(H,U*);
extern OSABI int BCryptOpenAlgorithmProvider(H*,const W*,const W*,U);
extern OSABI int BCryptHash(H,B*,U,B*,U,B*,U);
extern OSABI int BCryptCloseAlgorithmProvider(H,U);
extern OSABI H CreateEventW(SEC *,int,int,const W*);
extern OSABI int SetEvent(H);
extern OSABI void GetSystemTime(W *);
extern OSABI int SetProcessWorkingSetSize(H,Q,Q);
extern OSABI int VirtualProtect(H,Q,U,U *);
extern OSABI Q VirtualQuery(const void *,H,Q);
extern OSABI void GetLocalTime(W *);
#endif
