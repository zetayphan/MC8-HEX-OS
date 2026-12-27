/* Direct2D mock for the Linux x86-64 host. Use the production Windows ABI
 * for the COM calls. Only the test entry point and diagnostics use SysV.
 * gcc -std=gnu11 -mabi=ms -fno-builtin -O2 test/present19.c -o obj/present_check
 */
#include <stddef.h>
#include "../common.h"
typedef struct {int l,t,r,b;} SVRect;
static unsigned graphics19,render19;
#include "../present19.inc"

extern __attribute__((sysv_abi)) int puts(const char *);
extern __attribute__((sysv_abi,noreturn)) void exit(int);
#define CHECK(expr) do{if(!(expr)){puts("Direct2D check failed: " #expr);exit(1);}}while(0)

/* Windows x64 D2D1_SIZE_U, RECT_F, BITMAP_PROPERTIES, RENDER_TARGET_PROPERTIES
 * and HWND_RENDER_TARGET_PROPERTIES. Check offsets as well as field values. */
_Static_assert(sizeof(iid19)==16 && sizeof(Size19)==8 && sizeof(Bounds19)==16,"GUID/geometry");
_Static_assert(sizeof(Bitmap19)==16 && offsetof(Bitmap19,dpiX)==8,"bitmap");
_Static_assert(sizeof(Target19)==28 && offsetof(Target19,bmp)==4 && offsetof(Target19,usage)==20,"target");
_Static_assert(sizeof(Surface19)==24 && offsetof(Surface19,size)==8 && offsetof(Surface19,options)==16,"HWND target");

static void *fv[17],*cv[60],*bv[11];
static void **factory=fv,**canvas=cv,**bitmap=bv;
static char window;
static SVRect client={0,0,1024,768},view={0,0,1024,768};
static U pixels[1280*800],sx=1024,sy=768,filter;
static unsigned live,stage,draws,copies,creates,targets,images,releases;
enum fault {OK,FACTORY,TARGET,IMAGE,UPLOAD,END};
static enum fault fault;

static U release(H obj){
    CHECK(!stage);
    if(obj==&bitmap){CHECK(live==3);}
    else if(obj==&canvas){CHECK(live==2);}
    else {CHECK(obj==&factory && live==1);}
    live--;releases++;
    return 0;
}
int D2D1CreateFactory(U type,const void *iid,H options,H *out){
    static const B guid[]={0x47,0x22,0x15,0x06,0x50,0x6f,0x5a,0x46,
                           0x92,0x45,0x11,0x8b,0xfd,0x3b,0x60,0x07};
    CHECK(!type && !options && !live && !stage);
    for(U i=0;i<sizeof guid;i++)CHECK(((const B *)iid)[i]==guid[i]);
    creates++;
    if(fault==FACTORY)return -1;
    *out=&factory;live++;return 0;
}
static void properties(const Bitmap19 *b){
    CHECK(b->format==87 && b->alpha==3 && b->dpiX==96 && b->dpiY==96);
}
static int make_target(H self,Target19 *t,Surface19 *s,H *out){
    CHECK(self==&factory && live==1 && !stage);
    CHECK(t->type==2 && !t->usage && !t->level);
    properties(&t->bmp);
    CHECK(s->hwnd==&window && !s->options);
    CHECK(s->size.x==(U)client.r && s->size.y==(U)client.b);
    if(fault==TARGET)return -1;
    *out=&canvas;live++;targets++;return 0;
}
static int make_image(H self,Size19 sz,const void *data,U pitch,Bitmap19 *b,H *out){
    CHECK(self==&canvas && live==2 && !stage);
    CHECK(sz.x==sx && sz.y==sy && data==pixels && pitch==4*sx);
    properties(b);
    if(fault==IMAGE)return -1;
    *out=&bitmap;live++;images++;return 0;
}
static int upload(H self,H rect,const void *data,U pitch){
    CHECK(self==&bitmap && live==3 && !stage && !rect);
    CHECK(data==pixels && pitch==4*sx);
    copies++;return fault==UPLOAD?-1:0;
}
static void begin(H self){
    CHECK(self==&canvas && live==3 && !stage);stage=1;
}
static void clear(H self,float *rgba){
    CHECK(self==&canvas && stage==1 && !rgba[0] && !rgba[1] && !rgba[2] && rgba[3]==1);
    stage=2;
}
static void draw(H self,H image,Bounds19 *dst,float opacity,U mode,H src){
    CHECK(self==&canvas && image==&bitmap && stage==2);
    CHECK(dst->left==view.l && dst->top==view.t && dst->right==view.r && dst->bottom==view.b);
    CHECK(opacity==1 && mode==filter && !src);
    stage=3;draws++;
}
static int end(H self,H tag1,H tag2){
    CHECK(self==&canvas && stage==3 && !tag1 && !tag2);
    stage=0;return fault==END?-1:0;
}
static int frame(void){return present19(&window,client,view,pixels,sx,sy);}
static void empty(void){
    CHECK(!live && !stage && !factory19 && !canvas19 && !bitmap19);
}
__attribute__((sysv_abi)) int main(void){
    /* Slots include inherited IUnknown and ID2D1Resource methods. */
    fv[2]=cv[2]=bv[2]=release;
    fv[14]=make_target;cv[4]=make_image;bv[10]=upload;
    cv[48]=begin;cv[47]=clear;cv[26]=draw;cv[49]=end;
    CHECK(!frame() && !creates);
    graphics19=1;
    CHECK(!present19(&window,(SVRect){0},view,pixels,sx,sy));
    CHECK(!present19(&window,client,view,0,sx,sy) && !creates);
    CHECK(frame() && render19==1 && live==3 && draws==1 && !copies);
    CHECK(frame() && draws==2 && copies==1 && !releases);
    client=(SVRect){0,0,1600,900};view=(SVRect){200,0,1400,900};filter=1;
    CHECK(frame() && draws==3 && targets==2 && images==2 && releases==2);
    sx=1280;sy=800;view=(SVRect){80,0,1520,900};
    CHECK(frame() && draws==4 && targets==2 && images==3 && releases==3);
    CHECK(creates==1 && copies==1);
    graphics19=0;CHECK(!frame() && !render19 && releases==6);empty();
    for(enum fault code=FACTORY;code<=END;code++){
        graphics19=1;
        if(code==UPLOAD)CHECK(frame());
        fault=code;
        unsigned before=draws;
        CHECK(!frame() && render19==2 && draws==before+(code==END));empty();
        fault=OK;
        unsigned n=creates;
        CHECK(!frame() && creates==n && render19==2); /* software fallback until toggled */
        graphics19=0;CHECK(!frame() && !render19);
    }
    graphics19=1;CHECK(frame() && render19==1);
    unsigned n=releases;
    reset_gpu19();reset_gpu19();empty();CHECK(releases==n+3);
    puts("Direct2D mock passed: creation, update, resize, scaling, failure fallback, retry and shutdown");
    return 0;
}
