/* Build from solo17 with:
   gcc -fno-builtin -Iguest -Os -Wall test/files17.c guest/blob.c guest/ramfs.c -o /tmp/testfiles17
   Tests run the same logical record and pointer code as F2 with no host disk. */
#include "kernel.h"
#include <string.h>
#include <assert.h>
#include <stdlib.h>
enum {BASE,MINT,PAPER,ICE,MUTE,PINK,AMBER};
static int active,dirty;
static struct {int used,kind;} win[]={{1,7}};
static int packet,opened=-1,drawW,drawH,painted;
static const char *draft;
static const char *error;
void print(const char *s){}
void print_num(uint64_t v){}
int hex17(char c){return -1;}
int gui_visible14(void *p){return 1;}
unsigned system_tab15(void){return 1;}
void gui_notify14(const char *s,int good){error=good?0:s;}
int lite_find16(unsigned i,char *n,char *v,unsigned cap){if(!draft||i)return 0;strcpy(n,draft);return 2;}
void app_command(unsigned i,const char *s){}
void sync_view(void){}
int lite_open_record15(unsigned i){opened=i;return 1;}
int gui_lite14(void){return 1;}
int console_len14(const char *s){return strlen(s);}
int clamp(int v,int l,int h){return v<l?l:v>h?h:v;}
static void bounds(int x,int y,int w,int h){assert(x>=0&&y>=0&&w>=0&&h>=0&&x+w<=drawW&&y+h<=drawH);painted++;}
void gui_text14(int x,int y,const char *s,unsigned fg,unsigned bg){bounds(x,y,strlen(s)*8,14);}
void text(int x,int y,const char *s,int zoom,unsigned fg){bounds(x,y,strlen(s)*zoom*6,zoom*7);}
void gui_button14(int x,int y,int w,int h,const char *s,unsigned fg,unsigned bg){bounds(x,y,w,h);}
void rect(int x,int y,int w,int h,unsigned bg){bounds(x,y,w,h);}
void quick_clip16(int x,int y,const char *s,int max,unsigned a,unsigned b){bounds(x,y,max*8,14);}
void quick_preview16(int x,int y,int w,int h,const char *s,unsigned len,int hex){bounds(x,y,w,h);}
int quick_num16(char *s,unsigned n){int i=n>9?quick_num16(s,n/10):0;s[i++]='0'+n%10;s[i]=0;return i;}
void win_import17(void){packet=-1;}
void win_export17(unsigned index){packet=index+1;}
#include "files17.inc"
static void paint(int w,int h){drawW=w;drawH=h;files17(0,0,w,h,-1,-1);}
static void click(int x,int y){
    files17(66,193,892,476,x-66,y-193);files_drop17(x,y);paint(892,476);
}
static void drag(int from,int to){
    files17(66,193,892,476,40,from-193);assert(files_drop17(106,to));paint(892,476);
}
static void enter(const char *s){
    while(*s)assert(files_key17(30,0,*s++));
    assert(files_key17(28,0,0));paint(892,476);
}
int main(void){
    paint(892,476);click(896,610);enter("logs");
    assert(ram_index("logs/.lite-dir")>=0);
    click(840,652);enter("note.txt");assert(opened==ram_index("note.txt")&&opened>=0);
    ram_write("note.txt alpha beta");
    click(255,610);click(140,272);click(130,610);click(510,610);
    assert(ram_index("logs/note.txt")>=0&&ram_index("note.txt")>=0);
    click(639,610);enter("renamed.txt");
    assert(ram_index("logs/renamed.txt")>=0&&ram_index("logs/note.txt")<0);
    click(380,610);click(165,208);click(510,610);
    assert(ram_index("renamed.txt")>=0&&ram_index("logs/renamed.txt")<0);
    click(768,610);assert(files_key17(1,0,0));assert(ram_index("renamed.txt")>=0);
    paint(892,476);
    files17(66,193,892,476,42,139);assert(files_drop17(222,208));
    assert(fm17.form==FM_TRASH);enter("");assert(ram_index("trash/renamed.txt")>=0);
    click(222,208);click(140,272);click(510,610);
    assert(ram_index("renamed.txt")>=0&&ram_index("trash/renamed.txt")<0);
    click(100,208);drag(302,272);
    assert(ram_index("note.txt")<0&&ram_index("logs/note.txt")>=0);
    draft="logs/note.txt";
    assert(fm_transfer17("logs","moved",1,1,0));
    assert(fm_transfer17("logs/note.txt","note.txt",0,1,0));
    draft=0;
    assert(fm_transfer17("logs","logs/sub",1,1,0));
    assert(fm_transfer17("logs","profiles/foo",1,1,0));
    assert(fm_transfer17("logs","m12/run1.bin",1,1,0));
    assert(!fm_transfer17("logs","new",1,0,0));
    assert(!fm_transfer17("new","trash/new",1,1,0));
    assert(!fm_transfer17("trash/new","new",1,1,0));
    assert(ram_index("new/.lite-dir")>=0);
    assert(str_eq(ramfiles[ram_index("new/note.txt")].data,"alpha beta"));
    assert(!fm_transfer17("new","trash/new",1,1,0));
    assert(!fm_transfer17("trash/new","",1,1,1));
    assert(ram_index("trash/new/note.txt")<0);
    unsigned char a[25000],b[25000];for(unsigned i=0;i<sizeof a;i++)a[i]=i*33;
    assert(mc_blob_write("imports/a.wav",a,sizeof a)==sizeof a);
    files_reveal17("imports/a.wav");paint(892,476);
    assert(fm17.n==1&&fm17.selected==0&&fm17.row[0].bytes==sizeof a);
    click(895,208);assert(packet==ram_index("imports/a.wav")+1);
    click(790,208);assert(packet==-1);
    assert(!fm_transfer17("imports/a.wav","logs/new.wav",0,0,0));
    assert(!fm_transfer17("logs/new.wav","trash/logs/new.wav",0,1,0));
    assert(!fm_transfer17("trash/logs/new.wav","logs/new.wav",0,1,0));
    assert(mc_blob_read("logs/new.wav",b,sizeof b)==sizeof b&&!memcmp(a,b,sizeof b));
    assert(fm_transfer17("logs/new.wav.001","oops",0,1,0));
    assert(fm_transfer17("logs/new.wav","imports/a.wav",0,1,0));
    assert(fm_transfer17("logs/new.wav","logs/../a",0,1,0));
    for(int w=420;w<=892;w+=23)for(int h=205;h<=476;h+=29){
        paint(w,h);fm_form17(FM_NEW,0,0);paint(w,h);fm17.form=0;
    }
    assert(painted&&dirty);
    return 0;
}
