/* Win64 host for the R17 Plus desktop. The UI owns the HWND, menu and input state.
   The VM worker publishes complete immutable frames and receives queued input. */
// dll: kernel32.dll CreateThread WaitForSingleObject CloseHandle
// dll: user32.dll RegisterClassW UnregisterClassW CreateWindowExW DefWindowProcW ShowWindow UpdateWindow DestroyWindow SetWindowTextW SetWindowPos SetWindowLongPtrW GetWindowPlacement SetWindowPlacement IsIconic IsZoomed
// dll: user32.dll SetThreadDpiAwarenessContext GetDpiForSystem GetDpiForWindow AdjustWindowRectExForDpi MonitorFromWindow GetMonitorInfoW GetSystemMetrics
// dll: user32.dll GetMessageW TranslateMessage DispatchMessageW PostQuitMessage SetTimer KillTimer InvalidateRect BeginPaint EndPaint GetClientRect FillRect LoadCursorW LoadIconW SetCursor GetCursorPos ScreenToClient SetFocus GetFocus GetCapture SetCapture ReleaseCapture MapVirtualKeyW
// dll: user32.dll CreateMenu CreatePopupMenu AppendMenuW DestroyMenu SetMenu
// dll: gdi32.dll GetStockObject SetStretchBltMode SetBrushOrgEx StretchDIBits

extern void vm_run(void),vm_request_stop(void),vm_backup(void);
extern void vm_key(unsigned char);
extern void vm_mouse(int,int,int);
extern unsigned int *vm_pixels(void);
extern unsigned vm_frame(void);

typedef struct {int x,y;} SVPoint;
typedef struct {int l,t,r,b;} SVRect;
typedef struct {U bytes,flags,show;SVPoint min,max;SVRect normal;} SVPlacement;
typedef struct {U bytes;SVRect all,work;U flags;} SVMonitor;
typedef struct {SVPoint reserved,max,pos,minimum,maximum;} SVMinMax;
typedef struct {H dc;int erase;SVRect paint;int restore,inc;B reserved[32];} SVPaint;
typedef struct {H wnd;U code;Q a;S b;U time;SVPoint at;U reserved;} SVMessage;
typedef struct {
    U style; S (*proc)(H,U,Q,S); int cls_extra,wnd_extra;
    H module,icon,cursor,brush;const W *menu,*name;
} SVClass;
typedef struct {
    U bytes;int width,height;W planes,bits;U format,size;
    int xm,ym;U colors,important,table;
} SVDib;
_Static_assert(sizeof(SVPlacement)==44&&sizeof(SVMonitor)==40&&sizeof(SVMessage)==48&&
               sizeof(SVPaint)==72&&sizeof(SVClass)==72&&sizeof(SVDib)==44,"Win64 ABI");
extern H CreateThread(H,Q,U(*)(H),H,U,U*);
extern U WaitForSingleObject(H,U);
extern int CloseHandle(H);
extern W RegisterClassW(const SVClass*);
extern int UnregisterClassW(const W*,H);
extern H CreateWindowExW(U,const W*,const W*,U,int,int,int,int,H,H,H,H);
extern S DefWindowProcW(H,U,Q,S);
extern int ShowWindow(H,int),UpdateWindow(H),DestroyWindow(H),SetWindowTextW(H,const W*);
extern int SetWindowPos(H,H,int,int,int,int,U),GetWindowPlacement(H,SVPlacement*),SetWindowPlacement(H,const SVPlacement*);
extern S SetWindowLongPtrW(H,int,S);
extern int IsIconic(H),IsZoomed(H);
extern H SetThreadDpiAwarenessContext(H),MonitorFromWindow(H,U);
extern U GetDpiForSystem(void),GetDpiForWindow(H);
extern int AdjustWindowRectExForDpi(SVRect*,U,int,U,U),GetMonitorInfoW(H,SVMonitor*),GetSystemMetrics(int);
extern int GetMessageW(SVMessage*,H,U,U),TranslateMessage(const SVMessage*);
extern S DispatchMessageW(const SVMessage*);
extern void PostQuitMessage(int);
extern Q SetTimer(H,Q,U,H);
extern int KillTimer(H,Q),InvalidateRect(H,const SVRect*,int),EndPaint(H,const SVPaint*);
extern H BeginPaint(H,SVPaint*);
extern int GetClientRect(H,SVRect*),FillRect(H,const SVRect*,H);
extern H LoadCursorW(H,const W*),LoadIconW(H,const W*),SetCursor(H);
extern int GetCursorPos(SVPoint*),ScreenToClient(H,SVPoint*),ReleaseCapture(void);
extern H GetFocus(void),SetFocus(H),GetCapture(void),SetCapture(H);
extern U MapVirtualKeyW(U,U);
extern H CreateMenu(void),CreatePopupMenu(void);
extern int AppendMenuW(H,U,Q,const W*),DestroyMenu(H),SetMenu(H,H);
extern H GetStockObject(int);
extern int SetStretchBltMode(H,int),SetBrushOrgEx(H,int,int,SVPoint*);
extern int StretchDIBits(H,int,int,int,int,int,int,int,int,const void*,const SVDib*,U,U);

static int SV_X=1024,SV_Y=768;
enum {SV_STYLE=0x00cf0000,SV_HELP=101,SV_BACKUP,SV_QUIT,SV_NATIVE,SV_FULL,SV_PAUSE,
      SV_SAVE,SV_HOME,SV_ALL_APPS,SV_NEW,SV_FILES,SV_NOTES,SV_PAINT,SV_BROWSER,SV_SOUND,SV_SETTINGS,SV_SYSTEM,SV_VXI,SV_M11,SV_FIND,SV_APP};
static const W sv_title[]=L"MC-8 R17 Plus  |  Solo VM";
/* Global guest actions use Ctrl+Alt and the physical US key shown in the menu. */
static const struct {U id,scan;const W *label;} sv_shortcuts[]={
    {SV_SAVE,0x1f,L"&Save disk\tCtrl+Alt+S"},
    {SV_FIND,0x25,L"&Quick Find\tCtrl+Alt+K"},
        {SV_SYSTEM,0x2e,L"System &Center\tCtrl+Alt+C"},
        {SV_VXI,0x17,L"VX&i9\tCtrl+Alt+I"},
        {SV_M11,0x09,L"M12\tCtrl+Alt+8"},
        {SV_HOME,0x23,L"&Home\tCtrl+Alt+H"},
    {SV_ALL_APPS,0x1e,L"&All apps\tCtrl+Alt+A"},
    {SV_NEW,0x31,L"&New document\tCtrl+Alt+N"},
    {SV_FILES,0x21,L"&Files\tCtrl+Alt+F"},
    {SV_NOTES,0x18,L"N&otes\tCtrl+Alt+O"},
    {SV_PAINT,0x19,L"&Paint\tCtrl+Alt+P"},
    {SV_BROWSER,0x30,L"&Browser\tCtrl+Alt+B"},
    {SV_SOUND,0x16,L"So&und\tCtrl+Alt+U"},
    {SV_SETTINGS,0x22,L"Settin&gs\tCtrl+Alt+G"}
};
enum {SV_SHORTCUT_COUNT=sizeof sv_shortcuts/sizeof sv_shortcuts[0]};
/* These entries follow the order of the kernel's Alt+number shortcuts. */
static const W *const sv_apps[]={
    L"&1  HEX OS Lite\tAlt+1",L"&2  Hex Studio Pro X\tAlt+2",
    L"&3  Hex Terminal Pro X\tAlt+3",L"&4  Hex Lab X\tAlt+4",
    L"&5  HEX Nexus X\tAlt+5",L"&6  Hex Omniverse X\tAlt+6"
};
enum {SV_APP_COUNT=sizeof sv_apps/sizeof sv_apps[0]};
static struct {
    H thread,menu,arrow;
    SVPlacement previous;
    U frame;
    B keys[256];
    int lastx,lasty,buttons,wheel,stopping,dialog,full,closed,active,changing;
} sv;
static SVMonitor sv_monitor(H wnd){
    SVMonitor m={.bytes=sizeof m};
    if(!GetMonitorInfoW(MonitorFromWindow(wnd,2),&m))
        m.work=m.all=(SVRect){0,0,GetSystemMetrics(0),GetSystemMetrics(1)};
    return m;
}
/* Use the published framebuffer ratio. Prefer whole-pixel rendering for the initial size. */
static SVRect sv_fit(int w,int h){
    int a=SV_X==1024?4:SV_X==1920?16:8,b=a==4?3:a==16?9:5;
    if(w<a||h<b)return (SVRect){0};
    int u=w/a<h/b?w/a:h/b,x=(w-u*a)/2,y=(h-u*b)/2;
    return (SVRect){x,y,x+a*u,y+b*u};
}
static SVRect sv_start_bounds(H wnd,int native){
    SVRect work=sv_monitor(wnd).work,border={0,0,SV_X,SV_Y};
    U dpi=wnd?GetDpiForWindow(wnd):GetDpiForSystem();
    if(!dpi)dpi=96;
    AdjustWindowRectExForDpi(&border,SV_STYLE,1,0,dpi);
    int dx=border.r-border.l-SV_X,dy=border.b-border.t-SV_Y;
    int aw=work.r-work.l,ah=work.b-work.t;
    int scale=(!native&&dpi>=160&&aw>=2*SV_X+dx&&ah>=2*SV_Y+dy)?2:1;
    SVRect b=sv_fit(aw-dx,ah-dy);
    int w=b.r-b.l,h=b.b-b.t;
    if(w>scale*SV_X){w=scale*SV_X;h=scale*SV_Y;}
    w+=dx;h+=dy;
    int x=work.l+(aw-w)/2,y=work.t+(ah-h)/2;
    return (SVRect){x,y,x+w,y+h};
}
static void sv_place(H wnd,SVRect r,U flags){
    SetWindowPos(wnd,0,r.l,r.t,r.r-r.l,r.b-r.t,flags);
}
static void sv_toggle(H wnd){
    if(sv.changing||sv.stopping)return;
    sv.changing=1;
    if(!sv.full){
        sv.previous.bytes=sizeof sv.previous;
        if(GetWindowPlacement(wnd,&sv.previous)){
            SVRect all=sv_monitor(wnd).all;
            if(IsZoomed(wnd))ShowWindow(wnd,9);
            if(SetMenu(wnd,0)){
                sv.full=1;
                SetWindowLongPtrW(wnd,-16,0x90000000u);
                sv_place(wnd,all,0x20);
            }
        }
    }else{
        sv.full=0;
        SetWindowLongPtrW(wnd,-16,SV_STYLE|0x10000000);
        SetMenu(wnd,sv.menu);
        SetWindowPos(wnd,0,0,0,0,0,0x27);
        SetWindowPlacement(wnd,&sv.previous);
    }
    sv.changing=0;
    InvalidateRect(wnd,0,0);
}
static void sv_dark(H dc,SVRect r){
    if(r.r>r.l&&r.b>r.t)FillRect(dc,&r,GetStockObject(4));
}
#include "present19.inc"
static void sv_paint(H wnd){
    sv.frame=vm_frame();
    const U *pixels=vm_pixels();
    unsigned dims=vm_dims18();
    SV_X=dims>>16;SV_Y=dims&65535;
    const SVDib dib={40,SV_X,-SV_Y,1,32,0,SV_X*SV_Y*4,0,0,0,0,0};
    SVPaint paint={0};SVRect r;
    H dc=BeginPaint(wnd,&paint);
    if(dc&&GetClientRect(wnd,&r)){
        SVRect a=sv_fit(r.r,r.b);
        int w=a.r-a.l,h=a.b-a.t;
        if(present19(wnd,r,a,pixels,SV_X,SV_Y)){EndPaint(wnd,&paint);return;}
        sv_dark(dc,(SVRect){0,0,r.r,a.t});
        sv_dark(dc,(SVRect){0,a.b,r.r,r.b});
        sv_dark(dc,(SVRect){0,a.t,a.l,a.b});
        sv_dark(dc,(SVRect){a.r,a.t,r.r,a.b});
        if(w&&h){
            /* vm_pixels pins the current front buffer through this blit. */

            int filtered=w%SV_X!=0;
            SetStretchBltMode(dc,filtered?4:3);
            if(filtered)SetBrushOrgEx(dc,0,0,0);
            if(!pixels||StretchDIBits(dc,a.l,a.t,w,h,0,0,SV_X,SV_Y,pixels,&dib,0,0xcc0020)<=0)
                sv_dark(dc,a);
        }
    }
    EndPaint(wnd,&paint);
}
/* The first and last visible pixels map to both edges of the guest. */
static int sv_point(H wnd,int x,int y,int *gx,int *gy){
    SVRect r;
    if(!GetClientRect(wnd,&r))return 0;
    SVRect a=sv_fit(r.r,r.b);
    int w=a.r-a.l-1,h=a.b-a.t-1;
    if(w<=0||h<=0)return 0;
    x-=a.l;y-=a.t;
    int hit=x>=0&&x<=w&&y>=0&&y<=h;
    if(gx)*gx=x<0?0:x>=w?SV_X-1:(int)(((S)x*(SV_X-1)+w/2)/w);
    if(gy)*gy=y<0?0:y>=h?SV_Y-1:(int)(((S)y*(SV_Y-1)+h/2)/h);
    return hit;
}
static void sv_cursor(H wnd){
    SVPoint pt;
    int hit=sv.active&&!sv.stopping&&!sv.dialog&&GetCursorPos(&pt)&&
        ScreenToClient(wnd,&pt)&&sv_point(wnd,pt.x,pt.y,0,0);
    SetCursor(hit?0:sv.arrow);
}
static void sv_unmouse(H wnd){
    if(sv.buttons){sv.buttons=0;vm_mouse(sv.lastx,sv.lasty,0);}
    if(GetCapture()==wnd)ReleaseCapture();
}
static void sv_mouse_event(H wnd,U msg,S b){
    int x=sv.lastx,y=sv.lasty;
    int hit=sv_point(wnd,(short)b,(short)(b>>16),&x,&y);
    int down=msg==0x201||msg==0x204||msg==0x207;
    int bit=msg==0x200?0:msg<=0x202?1:msg<=0x205?2:4;
    if(sv.dialog||sv.stopping)return;
    if(down&&hit)SetFocus(wnd);
    if(!sv.active||(!hit&&!sv.buttons))return;
    int buttons=down?(sv.buttons|bit):(sv.buttons&~bit);
    if(buttons&&!sv.buttons)SetCapture(wnd);
    if(buttons!=sv.buttons||x!=sv.lastx||y!=sv.lasty){
        sv.lastx=x;sv.lasty=y;sv.buttons=buttons;
        vm_mouse(x,y,buttons);
    }
    if(!buttons&&GetCapture()==wnd)ReleaseCapture();
    sv_cursor(wnd);
}
static void sv_scan(U id,int up){
    if(id&128)vm_key(0xe0);
    vm_key((B)((id&127)|(up?128:0)));
}
static void sv_release(H wnd){
    for(U i=0;i<256;i++)if(sv.keys[i]){sv.keys[i]=0;sv_scan(i,1);}
    sv_unmouse(wnd);sv.wheel=0;
    SetCursor(sv.arrow);
}
static int sv_prompt(H wnd,const W *text,U flags){
    if(sv.dialog||sv.stopping)return 0;
    sv.dialog=1;sv_release(wnd);
    int result=MessageBoxW(wnd,text,sv_title,flags);
    sv.dialog=0;sv_cursor(wnd);
    return result;
}
static void sv_stop(H wnd){
    if(sv.stopping||!sv.thread)return;
    sv_release(wnd);sv.stopping=1;
    vm_request_stop();
    SetWindowTextW(wnd,L"MC-8 R17 Plus  |  Closing the VM...");
}
static void sv_shortcut(H wnd,U scan,int ctrl){
    /* The board thread handles the shortcut. Never paste a command into the
       current editor or prompt, and release any physical keys first. */
    sv_release(wnd);
    SetFocus(wnd);
    if(ctrl)sv_scan(0x1d,0);
    sv_scan(0x38,0);sv_scan(scan,0);sv_scan(scan,1);sv_scan(0x38,1);
    if(ctrl)sv_scan(0x1d,1);
    sv_cursor(wnd);
}
static int sv_suspended19;
static void sv_action(H wnd,U id){
    if(sv_suspended19&&id!=SV_QUIT&&id!=SV_PAUSE&&id!=SV_FULL&&id!=SV_HELP)return;
    if(sv.dialog||sv.stopping||!sv.thread)return;
    if(id>=SV_APP&&id<SV_APP+SV_APP_COUNT){
        sv_shortcut(wnd,2+(id-SV_APP),0);
        return;
    }
    for(U i=0;i<SV_SHORTCUT_COUNT;i++)if(id==sv_shortcuts[i].id){
        sv_shortcut(wnd,sv_shortcuts[i].scan,1);
        return;
    }
    switch(id){
    case SV_PAUSE:
        sv_release(wnd);
        sv_suspended19=vm_suspend19();
        SetWindowTextW(wnd,sv_suspended19?L"MC-8 R17 Plus   /   Suspended   /   VM > Suspend or resume":sv_title);
        break;
    case SV_QUIT:
        if(sv_prompt(wnd,L"Close MC-8 R17 Plus?\n\nChanges since the last disk save will be lost. "
            L"To keep them, choose Cancel, save in each app, then choose VM > Save disk. "
            L"Wait for SAVED TO MC8 DISK before closing.",0x131)==1)
            sv_stop(wnd);
        break;
    case SV_BACKUP:
        if(sv_prompt(wnd,L"Back up the saved data disk?\n\nThe backup includes only files already saved to disk. "
            L"To include recent changes, choose Cancel, save in each app, then choose VM > Save disk. "
            L"Wait for SAVED TO MC8 DISK before starting the backup.",0x121)==1)
            vm_backup();
        break;
    case SV_HELP:
        sv_prompt(wnd,L"MC-8 R17 Plus   /   Solo VM\n\n"
            L"Click the upper R17 badge or press Ctrl+Alt+R for R19 tools. Choose R17 controls there to return.\n\n"
            L"Desktop > Home opens the original R17 layout. F8 opens M12 and VXi9 uses the VXi11 engine. "
            L"Press Ctrl+Alt+K for Quick Find or select it in the Desktop menu to search apps, files and windows. "
            L"Use Apps or Alt+1 through Alt+6 for the six workspaces.\n\n"
            L"Choose Desktop > New document to start writing. Ctrl+C and Ctrl+V share text inside MC-8. "
            L"Press Ctrl+S to save the document.\n\n"
            L"Save in each app, then choose VM > Save disk. Wait for SAVED TO MC8 DISK. "
            L"Choose VM > Back up disk to copy the saved disk.\n\n"
            L"On Home and in System Center, F9-F12 open Network, Log, Storage and Recovery. In editors F11 cycles windows and F12 maximizes.\n"
            L"Ctrl+Shift+F11     Toggle full screen\nCtrl+Shift+F1     Show this guide\nAlt+F4     Close the VM\n\n"
            L"The browser uses the Windows network. The microphone stays closed until you start recording.\n\n"
            L"Keyboard input follows the guest's US layout. Scroll the wheel to send Page Up or Page Down.",0x40);
        break;
    case SV_NATIVE:
        sv_release(wnd);
        if(sv.full)sv_toggle(wnd);
        if(IsZoomed(wnd))ShowWindow(wnd,9);
        sv_place(wnd,sv_start_bounds(wnd,1),4);
        break;
    case SV_FULL:sv_release(wnd);sv_toggle(wnd);break;
    }
}
static void sv_key(H wnd,U msg,Q vk,S flags){
    if(sv.dialog||sv.stopping||!sv.active)return;
    int up=msg==0x101||msg==0x105;
    int repeat=(flags>>30)&1;
    int alt=(flags&(1ll<<29))||sv.keys[0x38]||sv.keys[0xb8];
    int ctrl=sv.keys[0x1d]||sv.keys[0x9d],shift=sv.keys[0x2a]||sv.keys[0x36];
    if(!up&&!repeat){
        if(alt&&vk==0x73){sv_action(wnd,SV_QUIT);return;}
        if(ctrl&&shift&&vk==0x7a){sv_action(wnd,SV_FULL);return;}
        if(ctrl&&shift&&vk==0x70){sv_action(wnd,SV_HELP);return;}
    }
    if(vk==0x13){ /* Pause has no separate break. */
        if(!up&&!repeat){const B seq[]={0xe1,0x1d,0x45,0xe1,0x9d,0xc5};
            for(int i=0;i<6;i++)vm_key(seq[i]);}
        return;
    }
    U scan=(U)(flags>>16)&0xff,ext=(U)(flags>>24)&1;
    if(!scan){U map=MapVirtualKeyW((U)vk,4);scan=map&255;ext=(map>>8)==0xe0;}
    if(!scan||scan>0x7f)return;
    U id=scan+128*ext;
    if(up){
        if(!sv.keys[id])return;
        sv.keys[id]=0;
    }else{
        if(repeat&&!sv.keys[id])return; /* Shortcut or reactivated window. */
        if(sv.keys[id]&&(scan==0x1d||scan==0x38||scan==0x2a||scan==0x36))return;
        sv.keys[id]=1;
    }
    sv_scan(id,up);
}
static void sv_wheel(Q flags){
    if(!sv.active||sv.stopping||sv.dialog)return;
    sv.wheel+=(short)(flags>>16);
    while(sv.wheel>=120||sv.wheel<=-120){
        U id=sv.wheel>0?0xc9:0xd1;
        sv.wheel+=sv.wheel>0?-120:120;
        if(!sv.keys[id]){sv_scan(id,0);sv_scan(id,1);}
    }
}
static S sv_proc(H wnd,U msg,Q a,S b){
    switch(msg){
    case 0x0f:sv_paint(wnd);return 0;
    case 0x14:return 1;
    case 5: /* WM_SIZE */
        if(a==1)sv_release(wnd);
        else InvalidateRect(wnd,0,0);
        return 0;
    case 0x24:{
        SVMinMax *m=(SVMinMax*)b;
        m->minimum=(SVPoint){448,388};return 0;
    }
    case 0x2e0: /* WM_DPICHANGED */
        if(!sv.changing)sv_place(wnd,sv.full?sv_monitor(wnd).all:*(const SVRect*)b,0x14);
        return 0;
    case 0x7e:if(sv.full&&!sv.changing)sv_place(wnd,sv_monitor(wnd).all,0x14);return 0;
    case 0x113:
        if(a!=1||!sv.thread||sv.closed)return 0;
        if(WaitForSingleObject(sv.thread,0)==0){
            if(!sv.dialog)DestroyWindow(wnd);
        }else if(!IsIconic(wnd)&&vm_frame()!=sv.frame)InvalidateRect(wnd,0,0);
        return 0;
    case 0x111:if(!b)sv_action(wnd,(U)a&65535);return 0;
    case 0x10:sv_action(wnd,SV_QUIT);return 0;
    case 0x16:if(a)sv_stop(wnd);return 0;
    case 2:
        reset_gpu19();KillTimer(wnd,1);sv.closed=1;
        if(!sv.full)sv.menu=0; /* Attached menus belong to the HWND. */
        PostQuitMessage(0);return 0;
    case 7:sv.active=1;sv_cursor(wnd);return 0;
    case 8:sv.active=0;sv_release(wnd);return 0;
    case 0x1c:if(!a){sv.active=0;sv_release(wnd);}break;
    case 0x1f:case 0x211:case 0x231: /* cancel mode, menu or resize */
        sv_release(wnd);break;
    case 0x212:case 0x232:
        sv.active=GetFocus()==wnd;
        if(sv.active)sv_cursor(wnd);
        break;
    case 0x215:if((H)b!=wnd)sv_unmouse(wnd);return 0;
    case 0x20:if((b&65535)==1){sv_cursor(wnd);return 1;}break;
    case 0x200:case 0x201:case 0x202:case 0x204:case 0x205:case 0x207:case 0x208:
        sv_mouse_event(wnd,msg,b);return 0;
    case 0x20a:sv_wheel(a);return 0;
    case 0x100:case 0x101:case 0x104:case 0x105:
        sv_key(wnd,msg,a,b);return 0;
    case 0x102:case 0x106:return 0;
    }
    return DefWindowProcW(wnd,msg,a,b);
}
static H sv_popup(H bar,const W *name){
    H menu=CreatePopupMenu();
    if(menu&&!AppendMenuW(bar,16,(Q)menu,name)){DestroyMenu(menu);return 0;}
    return menu;
}
static H sv_make_menu(void){
    H bar=CreateMenu();
    if(!bar)return 0;
    H session=sv_popup(bar,L"&VM"),desktop=sv_popup(bar,L"&Desktop"),
      apps=sv_popup(bar,L"&Apps"),view=sv_popup(bar,L"V&iew"),help=sv_popup(bar,L"&Help");
    if(!session||!desktop||!apps||!view||!help)goto fail;
    for(U i=0;i<SV_SHORTCUT_COUNT;i++){
        U id=sv_shortcuts[i].id;
        if((id==SV_NEW||id==SV_SOUND)&&!AppendMenuW(desktop,0x800,0,0))goto fail;
        if(!AppendMenuW(id==SV_SAVE?session:desktop,0,id,sv_shortcuts[i].label))goto fail;
    }
    if(!AppendMenuW(session,0,SV_PAUSE,L"S&uspend or resume")||
       !AppendMenuW(session,0,SV_BACKUP,L"&Back up disk...")||
       !AppendMenuW(session,0x800,0,0)||
       !AppendMenuW(session,0,SV_QUIT,L"&Close VM...\tAlt+F4")||
       !AppendMenuW(view,0,SV_FULL,L"&Full screen\tCtrl+Shift+F11")||
       !AppendMenuW(view,0,SV_NATIVE,L"&Original size")||
       !AppendMenuW(help,0,SV_HELP,L"&Saving and controls\tCtrl+Shift+F1"))goto fail;
    for(U i=0;i<SV_APP_COUNT;i++){
        if(!AppendMenuW(apps,0,SV_APP+i,sv_apps[i]))goto fail;
    }
    return bar;
fail:
    DestroyMenu(bar);return 0;
}
static U sv_worker(H arg){(void)arg;vm_run();return 0;}
int run_window(void){
    H dpi=SetThreadDpiAwarenessContext((H)(S)-4);
    H mod=GetModuleHandleW(0),wnd=0;
    sv.arrow=LoadCursorW(0,(const W*)32512);
    sv.lastx=sv.lasty=-1;
    SVClass wc={0,sv_proc,0,0,mod,LoadIconW(mod,(const W*)1),sv.arrow,0,0,L"MC8SoloWindowR17Plus"};
    int registered=RegisterClassW(&wc)!=0,rc=1;
    if(!registered)goto finish;
    sv.menu=sv_make_menu();
    if(!sv.menu)goto finish;
    SVRect r=sv_start_bounds(0,0);
    wnd=CreateWindowExW(0,wc.name,sv_title,SV_STYLE,r.l,r.t,r.r-r.l,r.b-r.t,0,sv.menu,mod,0);
    host_dialog_window17=wnd;
    if(!wnd||!SetTimer(wnd,1,16,0))goto finish;
    sv.thread=CreateThread(0,0,sv_worker,0,0,0);
    if(!sv.thread)goto finish;
    ShowWindow(wnd,5);UpdateWindow(wnd);SetFocus(wnd);
    for(;;){
        SVMessage message;
        int ok=GetMessageW(&message,0,0,0);
        if(ok<=0){rc=ok<0;break;}
        /* PS/2 consumes physical make/break codes, not translated characters. */
        if(message.code<0x100||message.code>0x109)TranslateMessage(&message);
        DispatchMessageW(&message);
    }
finish:
    if(sv.thread){
        /* Normal close remains asynchronous until the timer observes a clean
           worker return. Unexpected message-loop exit also drains the worker. */
        if(WaitForSingleObject(sv.thread,0)!=0){
            if(!sv.stopping)vm_request_stop();
            WaitForSingleObject(sv.thread,0xffffffffu);
        }
        CloseHandle(sv.thread);sv.thread=0;
    }
    if(wnd&&!sv.closed)DestroyWindow(wnd);
    if(sv.menu)DestroyMenu(sv.menu);
    if(registered)UnregisterClassW(wc.name,mod);
    if(rc)MessageBoxW(0,L"Windows could not start the MC-8 display or VM thread.",sv_title,0x10);
    if(dpi)SetThreadDpiAwarenessContext(dpi);
    return rc;
}
