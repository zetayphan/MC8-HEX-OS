#ifdef MC8_AUDIO14
#include "audio14.h"
#endif
/* Native HEX OS Lite workspace. All UI and service calls run in the kernel's
 * serialized desktop loop. Files share the existing MC-8 RAM/X7 store. */
#include "native.h"
#include "controls18.h"
#ifdef MC8_NET13
#include "browser13.h"
#endif
#include "calc.h"
#include "lab.h"
#include "windows.h"
void *memcpy(void *,const void *,size_t);
void *memset(void *,int,size_t);

enum { HOME,PAINT,CALENDAR,QUANTUM,FILES,NOTES,RESEARCH };
enum { LIGHT=0xeeeefe, MUTED=0xadb5dc, FRUIT=0xffaf91, AQUA=0x64f5cc };
static unsigned panel, theme, pen=1, year=2026, month=12;
static uint8_t canvas[32][64],back[32][64];
static unsigned inks[10]={0x13182f,0xff749a,0xffb45d,0xf3e475,0x65efaf,0x60ddff,
                               0x6790ff,0xb088ff,0xeeeefe,0x4d557e};
unsigned lite_mode(void){APP11_SCOPE(A_LITE,0) return panel;}
unsigned lite_theme(void){APP11_SCOPE(A_LITE,0) return theme;}
static void copy_art(uint8_t *to,const uint8_t *from){
    for(unsigned i=0;i<sizeof canvas;i++)to[i]=from[i];
}
static void note(const char *line){
    int id=ram_index("notes.txt");
    if(id<0&&*line){ram_touch("notes.txt");id=ram_index("notes.txt");}
    if(id<0){print("Use note TEXT to add a note.\n");return;}
    struct mc_ramfile *f=&ramfiles[id];
    if(f->binary){print("notes.txt contains binary data.\n");return;}
    unsigned n=0;while(line[n])n++;
    if(n){
        if(n+f->length+2>MC_DATA){print("Notes full.\n");return;}
        for(unsigned i=0;i<n;i++)f->data[f->length++]=line[i];
        f->data[f->length++]='\n';f->data[f->length]=0;
        print("Added to notes.txt\n");
    }else ram_cat("notes.txt");
}
static unsigned days(unsigned y,unsigned m){
    static const uint8_t count[]={31,28,31,30,31,30,31,31,30,31,30,31};
    return count[m-1]+(m==2&&!(y%4)&&(y%100||!(y%400)));
}
static unsigned start_day(void){
    unsigned y=year-1,n=y+y/4-y/100+y/400;
    for(unsigned m=1;m<month;m++)n+=days(year,m);
    return n%7; /* Monday first */
}
static int readval(const char **s,unsigned max){
    unsigned v=0;
    if(**s<'0'||**s>'9')return -1;
    while(**s>='0'&&**s<='9'){
        v=v*10+*(*s)++-'0';if(v>max)return -1;
    }
    if(**s&&**s!=' ')return -1;
    while(**s==' ')(*s)++;
    return (int)v;
}
static void print_month(void){
    print_num(year);putc('/');print_num(month);print("    Mon to Sun\n");
    unsigned col=start_day();
    for(unsigned i=0;i<col;i++)print("   ");
    for(unsigned i=1;i<=days(year,month);i++){
        if(i<10)putc(' ');
        print_num(i);putc(' ');
        if(++col==7){putc('\n');col=0;}
    }
    if(col)putc('\n');
}
static const char *take(const char *s,const char *key){
    while(*key&&*key==*s){key++;s++;}
    if(*key||(*s&&*s!=' '))return 0;
    while(*s==' ')s++;
    return s;
}
#include "lite_quantum.inc"
#include "exchange.inc"
#include "lite_paint.inc"
#include "lite_graph.inc"
static int hcalc(const char *,char *,unsigned);
#include "lite_extra.inc"
#include "lite_prefs.inc"
#include "lite_profiles.inc"
#include "lite_online.inc"
int lite_link_cmd(const char *line){APP11_SCOPE(A_LITE,0) return aux_cmd(line);}
#include "lite_orbit.inc"
#include "lite_hex.inc"
#include "lite_hub.inc"
#include "lite_workflow.inc"
#include "lite_session.inc"
#include "lite_import.inc"
#include "lite_shell.inc"
unsigned lite_view(void){APP11_SCOPE(A_LITE,0) return panel|(lx_doc<<8);}
void lite_select_view(unsigned v){APP11_VOID(A_LITE) 
    unsigned pane=v&255;
    if(pane>18)pane=0;
    panel=pane;lx_doc=(v>>8)&15;
    if(panel==GRAVITY_PANEL&&!orbit.n)orb_init(0);
}
const char *lite_view_title(unsigned view){
    static const char *const titles[]={"HEX OS Lite","Paint","Calendar","Quantum Lab","Files","Notes","Research Lab","Text Editor","Plotter","Applications","Monitor","Task Manager","Calculator","System","Settings","Browser","Pictures","Gravity Lab","Sound"};
    return titles[(view&255)<19?(view&255):0];
}
int lite_hex_active(void){APP11_SCOPE(A_LITE,0) 
    const char *s=lx_active()->path;unsigned n=lx_len(s);
    return panel==7&&n>4&&str_eq(s+n-4,".hex");
}
int lite_cmd(const char *s){APP11_SCOPE(A_LITE,0) 
    const char *a;
#ifdef MC8_AUDIO14
    if(audio14_cmd(s)){panel=18;return 1;}
#endif
    if(str_eq(s,"lock")){wm_lock();return 1;}
#ifdef MC8_NET13
    if(browser13_cmd(s)){if(!lx_prefix(s,"net ")&&!str_eq(s,"net"))panel=LP_BROWSER;return 1;}
    if(lx_prefix(s,"hostbrowse "))return aux_cmd(s+4);
#endif
    if(lite_shell(s)||lite_import(s)||session_command(s)||hcmd(s)||orb_cmd(s)||hub_flow(s)||hub_cmd(s)||aux_cmd(s)||lp_cmd(s)||lx_prefs(s)||lite_extra(s)||paint_extra(s)||graph_extra(s))return 1;
    if(str_eq(s,"status")||str_eq(s,"home")||str_eq(s,"lite")){
        panel=HOME;print("HEX OS Lite  /  Native workspace\n");
        print("Select Apps or type more for commands.\n");
    }else if(str_eq(s,"tools")){
        panel=HOME;
        print("Apps    launcher / orbit solar / profiles / audio / link\n"
              "Backup   workspace import FILE.json FOLDER / workspace export NEW.json FOLDER\n"
              "Files    files, touch NAME, write NAME TEXT\n"
              "Notes    note TEXT, notes, cat FILE\n"
              "Paint    paint, pen 0..9, undo, picture NAME\n"
              "         viewpic NAME, blank, dot X Y\n"
              "Math     calc 2*(3+4), calc variance 1 3\n"
              "Dates    cal 2026 12, next, prev\n"
              "Quantum  q r h0 c01   (H X Z CX)\n"
              "Share    exchange studio|lab|terminal|world|quantum\n"
              "More     hex sample, edit, plot, agenda, zip, settings.\n"
              "System   theme, win list, ai ask hi, help\n"
              "Suite    suite list, F10 for kernel console\n");
    }else if((a=take(s,"exchange")))research(a);
    else if(str_eq(s,"graph")&&sample_count){
        share_samples(samples,sample_count);
        native_open(3,"status");
    }else if((a=take(s,"csv"))&&sample_count)write_csv(a);
    else if(str_eq(s,"theme")){
        theme=(theme+1)%3;print(theme==0?"Iris\n":theme==1?"Lagoon\n":"Ember\n");
    }else if(str_eq(s,"files")){panel=FILES;lx_page=0;lx_filter[0]=0;ram_list();}
    else if((a=take(s,"note"))||str_eq(s,"notes")){panel=NOTES;note(a?a:"");}
    else if((a=take(s,"calc"))){
        char result[CALC_CAP]={0};
        hcalc(a,result,sizeof result);lx_calc_store(a,result);print(result);putc('\n');
    }else if((a=take(s,"cal"))||str_eq(s,"calendar")||
             (panel==CALENDAR&&(str_eq(s,"next")||str_eq(s,"prev")))){
        if(a&&*a){
            int y=readval(&a,9999),m=readval(&a,12);
            if(y<1||m<1||*a){print("Use cal YEAR MONTH\n");return 1;}
            year=y;month=m;
        }else if(str_eq(s,"next")){
            if(month<12)month++;else if(year<9999){year++;month=1;}
        }else if(str_eq(s,"prev")){
            if(month>1)month--;else if(year>1){year--;month=12;}
        }
        panel=CALENDAR;print_month();
    }else if((a=take(s,"q"))||str_eq(s,"quantum")){
        panel=QUANTUM;circuit(a?a:"");
    }else return 0;
    return 1;
}

#include "home14.inc"
void lite_plot(int x,int y,int w,int h){APP11_VOID(A_LITE) 
    rect(x,y,w,h,0x141930);
    if(panel>=LP_APPS)hub_panel(x,y,w,h,0);
    if(panel==RESEARCH)render_chart(x,y,w,h);
    if(panel==HOME)home14(x,y,w,h,0);
    if(panel==PAINT){
#ifdef HAVE_PAINT_PREVIEW
        if(paint_preview(x,y,w,h,0))return;
#endif
        int hh=h-23;
        for(int i=0;i<32;i++)for(int j=0;j<64;j++)
            rect(x+j*w/64,y+i*hh/32,(j+1)*w/64-j*w/64,(i+1)*hh/32-i*hh/32,inks[canvas[i][j]]);
        for(int j=0;j<10;j++){
            int left=x+j*w/10,width=(j+1)*w/10-j*w/10;
            rect(left,y+hh+4,width-2,17,inks[j]);
            if((unsigned)j==pen)rect(left,y+hh,width-2,2,LIGHT);
            native_num(left+6,y+hh+9,j,1,j?0x141930:LIGHT);
        }
    }
    if(panel==QUANTUM)quantum_draw(x,y,w,h);
    if(panel==7)lx_draw_doc(x,y,w,h);
    if(panel==8)graph_draw(x,y,w,h);
    if(panel==FILES)lx_draw_files(x,y,w,h);
    if(panel==CALENDAR){
        const char *name[]={"MON","TUE","WED","THU","FRI","SAT","SUN"};
        native_num(x+7,y+6,year,1,FRUIT);native_num(x+44,y+6,month,1,FRUIT);
        for(int i=0;i<7;i++)native_text(x+7+i*w/7,y+23,name[i],1,MUTED);
        for(unsigned d=1;d<=days(year,month);d++){
            unsigned j=start_day()+d-1;
            native_num(x+8+j%7*w/7,y+38+j/7*(h-40)/6,d,1,ram_index(lx_day(d))>=0?0xffdd62:j%7>4?FRUIT:AQUA);
        }
    }
    if(panel==NOTES){
        native_icon(12,x+6,y+6,1);
        native_text(x+41,y+14,"NOTES.TXT   /   JOURNAL",1,LIGHT);
        int row=0;
        {
            int id=ram_index("notes.txt"),c=0;
            if(id<0||ramfiles[id].binary){
                lx_label(x+11,y+43,id<0?"Choose Add note to write your first entry.":"Cannot read binary notes.txt",w-24,MUTED);
                return;
            }
            const char *s=ramfiles[id].data;
            for(int j=0;s[j]&&54+18*row<=h;j++){
                if(s[j]=='\n'){row++;c=0;continue;}
                char a[2]={s[j],0};home_text14(x+11+c++*8,y+38+row*18,a,LIGHT,0x141930);
                if(c*8>w-28){row++;c=0;}
            }
        }
    }
}
/* File inspection in System Center uses the same protected Lite path as Files. */
int lite_open_record15(unsigned index){APP11_SCOPE(A_LITE,0)
    if(index>=MC_FILES||!ramfiles[index].used||ramfiles[index].binary)return 0;
    if(!lx_open(ramfiles[index].name))return 0;
    lx_type12(lx_active(),1);return 1;
}
void lite_stroke(int x,int y,int w,int h){APP11_VOID(A_LITE) 
    if(panel==PAINT)paint_move(x,y,w,h);
}
void lite_pick(int x,int y,int w,int h){APP11_VOID(A_LITE) 
    if(panel==7&&*lx_active()->path){
        Document *d=lx_active();
        if(d->ed.enabled)edpick(&d->ed,d->text,x,y);
        else{
            d->ed.top=d->top;d->ed.left=0;d->ed.enabled=1;
            d->ed.anchor=d->ed.pos=edwhere(d->text,d->top+(y>=34?(y-34)/15:0),x>42?(x-39)/6:0);
        }
        return;
    }
    if(panel>=LP_APPS){hub_panel(x,y,w,h,1);return;}
    if(panel==HOME){home14(x,y,w,h,1);return;}
    if(panel==PAINT)paint_start(x,y,w,h);
    else if(panel==8)graph_pick(x,y,w,h);
    else if(panel==FILES)lx_pick_file(y);
    else if(panel==CALENDAR&&y>=36){
        unsigned col=0,row=0;
        while(col<6&&x>=(int)(col+1)*w/7)col++;
        while(row<5&&y>=36+(int)(row+1)*(h-40)/6)row++;
        unsigned cell=row*7+col;
        if(cell>=start_day()&&cell-start_day()<days(year,month)){
            unsigned day=cell-start_day()+1;
            /* The same agenda files remain usable by the command interface. */
            if(lx_open(lx_day(day)))lx_type12(lx_active(),1);
            else print("Check free document tabs or event file type.\n");
            wm_prompt();
        }
    }
}
