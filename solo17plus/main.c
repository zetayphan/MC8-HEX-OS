/* MC-8 Solo for Windows x64. The desktop and the six applications are linked
   with the R19 kernel. Only these board and display drivers call Windows APIs. */
#include "common.h"
#include "machine.h"
#include "guest/net13.h"
#include "guest/audio_hw14.h"
extern OSABI int BCryptGenRandom(H provider,B *bytes,U count,U flags);
int secure_bytes13(unsigned char *p,unsigned n){
    return !n||(p&&BCryptGenRandom(0,p,n,2u)==0);
}
#include "disk.inc"
#include "machine.inc"
#include "bridge17.inc"
#include "clipboard18.inc"
#ifdef SOLO_HOST_TEST
static int run_window(void){vm_run();return 0;}
#else
#include "window.inc"
#endif
void entry(void){
    pages=VirtualAlloc(0,RAM_TOP-LOW_LIMIT,0x2000,4);
    if(!pages||!VirtualAlloc(pages,PIXELS*4,0x1000,4))
        stop_error(L"Insufficient memory for the R17 Plus desktop.",0);
    wake=CreateEventW(0,0,0,0);
    if(!wake)stop_error(L"Could not create the input event.",0);
    open_image();
    start_ms=GetTickCount64();
    int rc=run_window();
    ah14_close();
    net13_stop();
    if(io_failed||!ata_flush()){
        restarting=0;rc=1;
        notice(L"An I/O error occurred. Preserve the X8 image and check available storage before reopening.",disk_path,16);
    }
    CloseHandle(disk);CloseHandle(wake);
    VirtualFree(pages,0,0x8000);
#ifndef SOLO_HOST_TEST
    if(restarting){
        STARTINFO si={0};CHILD child={0};si.cb=sizeof si;
        if(!CreateProcessW(exe_path,0,0,0,0,0,0,0,&si,&child))
            stop_error(L"Windows could not reopen Solo. Open this executable again.",exe_path);
        CloseHandle(child.thread);CloseHandle(child.process);
    }
#endif
    ExitProcess(rc);
}
