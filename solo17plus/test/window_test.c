/* Simulated Windows dispatch test. No host display, thread, file or VM is used.
 * gcc -std=gnu11 -fshort-wchar -O2 test/window_test.c -o /tmp/window_test
 * /tmp/window_test
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../common.h"
#include "../machine.h"
static H host_dialog_window17;
static unsigned dims_test=(1024<<16)|768;
unsigned vm_dims18(void){return dims_test;}
static U graphics19,render19;
static int susp_fixture;
int vm_suspend19(void){return susp_fixture^=1;}
int D2D1CreateFactory(U x,const void*i,H opt,H *p){return -1;}
#include "../window.inc"

static char objects[20];
#define HOST ((H)&objects[0])
#define SCREEN ((H)&objects[1])
#define ARROW ((H)&objects[2])
#define WORKER ((H)&objects[3])
#define MENU ((H)&objects[4])
static S (*proc)(H,U,Q,S);
static U (*worker)(H);
static H capture,focus,cursor,bar;
static int w=1600,h=900,cx,cy,rendered,filtered,invalidated;
static int live,stop,joined,closed,quit,dialogs,reply,backup,runs,manual,stage,hidden;
static int x,y,buttons,mouse_events,used,popups;
static H session_menu,desktop_menu,apps_menu;
static const W *menu_items[SV_APP+SV_APP_COUNT];
static U framebuffer[MAX_PIX18],frames;
static B events[256];
static void clear_input(void){used=0;mouse_events=0;}
static int wide_same(const W *a,const W *b){
    while(*a&&*a==*b){a++;b++;}return *a==*b;
}
static int wide_contains(const W *s,const W *part){
    for(;*s;s++){
        int i=0;
        while(part[i]&&s[i]==part[i])i++;
        if(!part[i])return 1;
    }
    return 0;
}
#define CHECK_KEYS(...) do{const B expected[]={__VA_ARGS__}; \
    assert(used==sizeof expected&&!memcmp(events,expected,used));used=0;}while(0)
void vm_run(void){runs++;}
void vm_request_stop(void){assert(live&&stop==0);stop++;}
void vm_backup(void){backup++;}
U *vm_pixels(void){return framebuffer;}
U vm_frame(void){return frames;}
void vm_key(B scan){assert(used<256);events[used++]=scan;}
void vm_mouse(int px,int py,int bits){
    assert(px>=0&&px<SV_X&&py>=0&&py<SV_Y&&bits>=0&&bits<8);
    x=px;y=py;buttons=bits;mouse_events++;
}
H CreateThread(H a,Q bytes,U (*fn)(H),H arg,U flags,U *id){live=1;worker=fn;return WORKER;}
U WaitForSingleObject(H t,U timeout){
    assert(t==WORKER);if(live)assert(timeout==0);return live?258:0;
}
int CloseHandle(H t){assert(t==WORKER&&!live);joined++;return 1;}
H GetModuleHandleW(const W *p){return HOST;}
H LoadCursorW(H h,const W *p){return ARROW;}
H LoadIconW(H h,const W *p){return HOST;}
H SetThreadDpiAwarenessContext(H d){return HOST;}
U GetDpiForSystem(void){return 96;}
U GetDpiForWindow(H wnd){return 96;}
int GetSystemMetrics(int i){return i?1080:1920;}
int GetMonitorInfoW(H m,SVMonitor *o){
    assert(o->bytes==40);
    o->all=(SVRect){0,0,1920,1080};o->work=(SVRect){0,0,1920,1040};return 1;
}
H MonitorFromWindow(H h,U mode){return HOST;}
int AdjustWindowRectExForDpi(SVRect *r,U style,int menu,U ex,U dpi){r->r+=16;r->b+=60;return 1;}
W RegisterClassW(const SVClass *wc){
    assert(wide_same(wc->name,L"MC8SoloWindowR17Plus"));proc=wc->proc;return 1;
}
int UnregisterClassW(const W *s,H h){return 1;}
H CreateWindowExW(U ex,const W *id,const W *title,U style,int a,int b,int cw,int ch,H p,H m,H h0,H opaque){
    assert(cw==1040&&ch==828&&m==MENU&&wide_same(title,L"MC-8 R17 Plus  |  Solo VM"));
    bar=m;return HOST;
}
H CreateMenu(void){
    memset(menu_items,0,sizeof menu_items);popups=0;
    session_menu=desktop_menu=apps_menu=0;
    return MENU;
}
H CreatePopupMenu(void){assert(popups<15);return &objects[5+popups++];}
int AppendMenuW(H m,U mode,Q id,const W *label){
    if(mode==16){
        assert(m==MENU&&id);
        if(wide_same(label,L"&VM"))session_menu=(H)id;
        if(wide_same(label,L"&Desktop"))desktop_menu=(H)id;
        if(wide_same(label,L"&Apps"))apps_menu=(H)id;
    }else if(!mode){
        assert(id>=SV_HELP&&id<SV_APP+SV_APP_COUNT&&!menu_items[id]&&label&&*label);
        if(id==SV_SAVE||id==SV_BACKUP||id==SV_QUIT)assert(m==session_menu);
        if(id>=SV_HOME&&id<SV_APP)assert(m==desktop_menu);
        if(id>=SV_APP)assert(m==apps_menu&&label[0]=='&'&&label[1]=='1'+id-SV_APP);
        menu_items[id]=label;
    }
    return 1;
}
int SetMenu(H win,H menu){bar=menu;return 1;}
int DestroyMenu(H m){return 1;}
int ShowWindow(H win,int opt){return 1;}
int SetWindowTextW(H wnd,const W *s){assert(wide_same(s,L"MC-8 R17 Plus  |  Closing the VM...")||wide_same(s,sv_title)||wide_contains(s,L"Suspended"));return 1;}
int SetWindowPos(H wnd,H after,int a,int b,int width,int height,U mode){return 1;}
S SetWindowLongPtrW(H wnd,int n,S val){return SV_STYLE;}
int GetWindowPlacement(H win,SVPlacement *p){assert(p->bytes==44);p->show=1;return 1;}
int SetWindowPlacement(H win,const SVPlacement *p){assert(p->show==1);return 1;}
int IsIconic(H wnd){return hidden;}
int IsZoomed(H wnd){return 0;}
Q SetTimer(H wnd,Q id,U delay,H fn){assert(id==1&&delay<=20);return id;}
int KillTimer(H wnd,Q id){return 1;}
int InvalidateRect(H wnd,const SVRect *r,int erase){invalidated++;return 1;}
H BeginPaint(H wnd,SVPaint *ps){return SCREEN;}
int EndPaint(H wnd,const SVPaint *ps){return 1;}
int GetClientRect(H wnd,SVRect *r){*r=(SVRect){0,0,w,h};return 1;}
H GetStockObject(int i){return HOST;}
int FillRect(H dc,const SVRect *r,H brush){
    assert(r->l>=0&&r->t>=0&&r->r<=w&&r->b<=h);return 1;
}
int SetStretchBltMode(H dc,int mode){filtered=mode;return 1;}
int SetBrushOrgEx(H dc,int a,int b,SVPoint *pt){return 1;}
int StretchDIBits(H dc,int left,int top,int width,int height,int l,int t,int sw,int sh,
                  const void *buffer,const SVDib *info,U mode,U op){
    assert(dc==SCREEN&&buffer==framebuffer&&info->bytes==40&&info->height==-sh&&info->bits==32);
    assert(sw==(dims_test>>16)&&sh==(dims_test&65535)&&width*sh==height*sw&&op==0xcc0020);
    assert(2*left+width>=w-1&&2*left+width<=w&&2*top+height>=h-1&&2*top+height<=h);
    rendered++;return height;
}
int UpdateWindow(H wnd){proc(wnd,15,0,0);return 1;}
H GetFocus(void){return focus;}
H SetFocus(H win){
    if(focus!=win){if(focus)proc(focus,8,0,0);focus=win;if(win)proc(win,7,0,0);}
    return 0;
}
H GetCapture(void){return capture;}
H SetCapture(H win){capture=win;return 0;}
int ReleaseCapture(void){capture=0;proc(HOST,0x215,0,0);return 1;}
H SetCursor(H h0){cursor=h0;return 0;}
int GetCursorPos(SVPoint *pt){*pt=(SVPoint){cx,cy};return 1;}
int ScreenToClient(H wnd,SVPoint *pt){return 1;}
U MapVirtualKeyW(U vk,U mode){assert(vk==0x26&&mode==4);return 0xe048;}
int MessageBoxW(H wnd,const W *msg,const W *title,U flags){
    assert(wnd==HOST&&sv.dialog);dialogs++;
    assert(wide_same(title,L"MC-8 R17 Plus  |  Solo VM"));
    assert(wide_contains(msg,L"VM > Save disk")&&wide_contains(msg,L"SAVED TO MC8 DISK"));
    assert(!wide_contains(msg,L"!save"));
    proc(HOST,0x111,SV_SAVE,0); /* Modal prompts must block guest commands. */
    if((flags&0xf)==1)assert(flags&0x100);
    return reply;
}
S DefWindowProcW(H wnd,U msg,Q a,S b){return 0;}
int DestroyWindow(H wnd){assert(!live&&!closed);closed=1;proc(wnd,2,0,0);return 1;}
void PostQuitMessage(int n){quit=1;}
int TranslateMessage(const SVMessage *msg){return 1;}
S DispatchMessageW(const SVMessage *msg){return proc(msg->wnd,msg->code,msg->a,msg->b);}
static void point(U type,int px,int py){
    cx=px;cy=py;proc(HOST,type,0,(W)px|((U)(W)py<<16));
}
static void key(U type,U vk,int scan){proc(HOST,type,vk,(S)scan<<16);}
static void tap(U vk,int scan){key(0x100,vk,scan);key(0x101,vk,scan);}
static void editor_and_apps(void){
    /* Validate R19 clipboard, save, undo/redo, find, run and tab navigation. */
    key(0x100,17,0x1d);
    tap('A',0x1e);tap('C',0x2e);tap('V',0x2f);tap('S',0x1f);
    tap('Z',0x2c);tap('Y',0x15);tap('F',0x21);tap(13,0x1c);
    tap(0x21,0x149);tap(0x22,0x151);key(0x101,17,0x1d);
    CHECK_KEYS(0x1d,0x1e,0x9e,0x2e,0xae,0x2f,0xaf,0x1f,0x9f,
               0x2c,0xac,0x15,0x95,0x21,0xa1,0x1c,0x9c,
               0xe0,0x49,0xe0,0xc9,0xe0,0x51,0xe0,0xd1,0x9d);
    key(0x100,16,0x2a);tap(0x27,0x14d);tap(0x79,0x44);key(0x101,16,0x2a);
    tap(0x78,0x43);tap(0x79,0x44);tap(27,1);
    CHECK_KEYS(0x2a,0xe0,0x4d,0xe0,0xcd,0x44,0xc4,0xaa,0x43,0xc3,0x44,0xc4,1,0x81);
    for(int i=0;i<6;i++){
        proc(HOST,0x111,SV_APP+i,0);
        CHECK_KEYS(0x38,2+i,0x82+i,0xb8);
    }
    proc(HOST,0x111,SV_APP+6,0);assert(!used);
    key(0x100,17,0x1d);
    proc(HOST,0x111,SV_APP+2,0);key(0x101,17,0x1d);
    CHECK_KEYS(0x1d,0x9d,0x38,4,0x84,0xb8);
}
static void desktop_actions(void){
    static const struct {U id;B scan;const W *label;} expected[]={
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
        {SV_SETTINGS,0x22,L"Settin&gs\tCtrl+Alt+G"},
        {SV_SAVE,0x1f,L"&Save disk\tCtrl+Alt+S"}
    };
    for(U i=0;i<sizeof expected/sizeof expected[0];i++){
        U id=expected[i].id,scan=expected[i].scan;
        assert(wide_same(menu_items[id],expected[i].label));
        proc(HOST,0x111,id,0);
        CHECK_KEYS(0x1d,0x38,scan,scan|0x80,0xb8,0x9d);
    }
    /* An outstanding physical key and its eventual break cannot leak into
       the new document or leave the synthetic shortcut modified. */
    key(0x100,16,0x2a);
    proc(HOST,0x111,SV_NEW,0);
    key(0x101,16,0x2a);
    tap('A',0x1e);
    CHECK_KEYS(0x2a,0xaa,0x1d,0x38,0x31,0xb1,0xb8,0x9d,0x1e,0x9e);
    SetFocus(0);proc(HOST,0x111,SV_HOME,0);
    assert(focus==HOST&&sv.active&&!backup&&!dialogs);
    CHECK_KEYS(0x1d,0x38,0x23,0xa3,0xb8,0x9d);
}
static void test_controls(void){
    assert(popups==5&&rendered==1&&filtered==4);
    for(U i=SV_HELP;i<SV_APP+SV_APP_COUNT;i++)assert(menu_items[i]);
    editor_and_apps();
    desktop_actions();
    invalidated=0;proc(HOST,0x113,1,0);assert(!invalidated);
    frames++;proc(HOST,0x113,1,0);assert(invalidated==1);
    w=1024;h=768;UpdateWindow(HOST);assert(filtered==3&&rendered==2);
    w=1600;h=900;UpdateWindow(HOST);assert(filtered==4&&rendered==3);
    point(0x201,199,1);assert(!mouse_events&&!capture);
    point(0x200,200,0);assert(!cursor&&x==0&&y==0);
    point(0x201,800,450);assert(capture==HOST&&buttons==1&&x==512&&y==384);
    point(0x204,1399,899);assert(x==1023&&y==767&&buttons==3);
    point(0x207,1401,900);assert(buttons==7);
    point(0x208,-5,-5);assert(buttons==3&&!x&&!y&&cursor==ARROW);
    point(0x205,0,15);point(0x202,1600,901);assert(!buttons&&!capture);
    point(0x201,801,451);ReleaseCapture();assert(!buttons);
    proc(HOST,0x20a,60u<<16,0);assert(!used);
    proc(HOST,0x20a,60u<<16,0);proc(HOST,0x20a,(Q)(W)-120<<16,0);
    CHECK_KEYS(0xe0,0x49,0xe0,0xc9,0xe0,0x51,0xe0,0xd1);
    key(0x104,18,0x38);key(0x104,'1',2);key(0x105,'1',2);key(0x105,18,0x38);
    CHECK_KEYS(0x38,2,0x82,0xb8);
    key(0x100,0x26,0);key(0x101,0x26,0x148);
    key(0x100,0x7a,0x57);key(0x101,0x7a,0x57);
    CHECK_KEYS(0xe0,0x48,0xe0,0xc8,0x57,0xd7);
    key(0x100,16,0x2a);key(0x100,17,0x11d);point(0x201,800,200);
    SetFocus(0);assert(!buttons&&!capture&&cursor==ARROW);
    key(0x101,16,0x2a);SetFocus(HOST);key(0x101,17,0x11d);
    CHECK_KEYS(0x2a,0xe0,0x1d,0xaa,0xe0,0x9d);
    key(0x100,17,0x1d);key(0x100,16,0x2a);key(0x100,0x7a,0x57);
    assert(sv.full&&!bar);CHECK_KEYS(0x1d,0x2a,0x9d,0xaa);
    proc(HOST,0x111,SV_NATIVE,0);assert(!sv.full&&bar==MENU);
    key(0x100,17,0x1d);key(0x100,16,0x2a);tap(0x70,0x3b);
    assert(dialogs==1);CHECK_KEYS(0x1d,0x2a,0x9d,0xaa);
    proc(HOST,0x111,SV_PAUSE,0);assert(sv_suspended19);
    proc(HOST,0x111,SV_PAUSE,0);assert(!sv_suspended19);
    graphics19=1;sv_paint(HOST);assert(render19==2);graphics19=0;
    reply=2;proc(HOST,0x111,SV_BACKUP,0);assert(!backup);
    reply=1;proc(HOST,0x111,SV_BACKUP,0);assert(backup==1);
    reply=2;key(0x104,18,0x38);key(0x104,0x73,0x3e);
    assert(dialogs==4&&!stop&&!closed);CHECK_KEYS(0x38,0xb8);
}
int GetMessageW(SVMessage *msg,H hwnd,U lo,U hi){
    if(quit)return 0;
    assert(stage<4);
    if(stage==0){
        if(manual){
            test_controls();reply=1;proc(HOST,0x10,0,0);assert(stop&&!closed);
            proc(HOST,0x111,SV_FILES,0);assert(!used);
        }else hidden=1;
    }else if(stage==1){
        assert(!closed&&live);assert(worker(0)==0);live=0;
    }
    stage++;*msg=(SVMessage){.wnd=HOST,.code=0x113,.a=1};return 1;
}
int main(void){
    for(int i=4;i<3000;i++){
        SVRect r=sv_fit(i,1703);assert((r.r-r.l)*3==(r.b-r.t)*4);
        assert(r.l>=0&&r.r<=i&&r.t>=0&&r.b<=1703);
    }
    for(manual=1;manual>=0;manual--){
        memset(&sv,0,sizeof sv);
        clear_input();stage=stop=joined=dialogs=closed=quit=hidden=0;focus=0;
        assert(run_window()==0&&joined==1&&closed&&stage==2);
        assert(stop==manual&&dialogs==(manual?5:0));
    }
    assert(runs==2);
    unsigned modes[]={(1280<<16)|800,(1440<<16)|900,(1920<<16)|1080,(1024<<16)|768};
    for(unsigned j=0;j<4;j++){
        dims_test=modes[j];
        for(int i=0;i<192;i++){
            w=515+17*i;h=331+11*(i%99);
            sv_paint(HOST);
            int gx,gy;
            SVRect a=sv_fit(w,h);
            assert(sv_point(HOST,a.l,a.t,&gx,&gy)&&gx==0&&gy==0);
            assert(sv_point(HOST,a.r-1,a.b-1,&gx,&gy)&&gx==SV_X-1&&gy==SV_Y-1);
            assert(!sv_point(HOST,a.r,a.b,&gx,&gy)&&gx==SV_X-1&&gy==SV_Y-1);
        }
    }
    puts("PASS resolution changes, centered image, edge mapping and clipped pointer at 768 display sizes");
    puts("PASS simulated Solo window, 2996 aspect fits, centered BGRA, scaling, margins, mouse capture and release, wheel, extended keyboard, Alt shortcuts and focus loss");
    puts("PASS R19 Apps menu for six workspaces, editor scan codes, clipboard, save, run, navigation, step, undo, redo, breakpoint and help shortcuts");
    puts("PASS Desktop menu, VM disk save, all thirteen guest shortcuts, modifier release, focus recovery and modal command blocking");
    puts("PASS simulated Solo lifecycle, full screen, backup accept/cancel, Alt+F4 cancel, async stop and join, worker exit while minimized without input");
    return 0;
}
