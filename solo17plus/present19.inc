/* Optional Direct2D 1.0 display path. All COM interfaces are created and
   released by the window thread. The guest always provides BGRA pixels. */
// dll: d2d1.dll D2D1CreateFactory
typedef struct {U x,y;} Size19;
typedef struct {float left,top,right,bottom;} Bounds19;
typedef struct {U format,alpha;float dpiX,dpiY;} Bitmap19;
typedef struct {U type;Bitmap19 bmp;U usage,level;} Target19;
typedef struct {H hwnd;Size19 size;U options;} Surface19;
static const struct {U a;W b,c;B tail[8];} iid19={0x06152247,0x6f50,0x465a,{0x92,0x45,0x11,0x8b,0xfd,0x3b,0x60,0x07}};
extern int D2D1CreateFactory(U,const void *,H,H *);
static H factory19,canvas19,bitmap19;
static int dw19,dh19,sw19,sh19;
#define IFACE19(obj,slot,type) ((type)((*(void***)(obj))[slot]))
static void drop19(H *obj){
    if(*obj)IFACE19(*obj,2,U(*)(H))(*obj);
    *obj=0;
}
static void reset_gpu19(void){drop19(&bitmap19);drop19(&canvas19);drop19(&factory19);}
static int present19(H wnd,SVRect client,SVRect view,const U *data,int sx,int sy){
    if(!(__atomic_load_n(&graphics19,__ATOMIC_ACQUIRE))){
        if(factory19)reset_gpu19();
        __atomic_store_n(&render19,0,__ATOMIC_RELEASE);return 0;
    }
    if(!data||client.r<2||client.b<2)return 0;
    if(__atomic_load_n(&render19,__ATOMIC_ACQUIRE)==2)return 0;
    if(!factory19&&D2D1CreateFactory(0,&iid19,0,&factory19)<0)goto fail;
    Bitmap19 info={87,3,96.f,96.f};
    if(!canvas19||dw19!=client.r||dh19!=client.b){
        drop19(&bitmap19);drop19(&canvas19);
        Surface19 surface={wnd,{client.r,client.b},0};
        Target19 target={2,info,0,0};
        if(IFACE19(factory19,14,int(*)(H,Target19*,Surface19*,H*))(factory19,&target,&surface,&canvas19)<0)goto fail;
        dw19=client.r;dh19=client.b;
    }
    if(!bitmap19||sw19!=sx||sh19!=sy){
        drop19(&bitmap19);
        Size19 sz={sx,sy};
        if(IFACE19(canvas19,4,int(*)(H,Size19,const void*,U,Bitmap19*,H*))(canvas19,sz,data,sx*4,&info,&bitmap19)<0)goto fail;
        sw19=sx;sh19=sy;
    }else if(IFACE19(bitmap19,10,int(*)(H,H,const void*,U))(bitmap19,0,data,sx*4)<0)goto fail;
    Bounds19 dest={(float)view.l,(float)view.t,(float)view.r,(float)view.b};
    float black[4]={0,0,0,1};
    IFACE19(canvas19,48,void(*)(H))(canvas19);
    IFACE19(canvas19,47,void(*)(H,float*))(canvas19,black);
    IFACE19(canvas19,26,void(*)(H,H,Bounds19*,float,U,H))(canvas19,bitmap19,&dest,1.f,(view.r-view.l)%sx!=0,0);
    if(IFACE19(canvas19,49,int(*)(H,H,H))(canvas19,0,0)<0)goto fail;
    __atomic_store_n(&render19,1,__ATOMIC_RELEASE);
    return 1;
fail:
    reset_gpu19();__atomic_store_n(&render19,2,__ATOMIC_RELEASE);return 0;
}
