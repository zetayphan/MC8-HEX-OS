/* MC-8 System Center. Reuse kind 7 for compatibility with X8 layouts.
   Each F-key selects a view in the same window. Drawing never starts a
   report, executes a test, or mutates the Studio field or coprocessor. */
enum {SC_BG=0x10192c,SC_CARD=0x1a2941,SC_ALT=0x20324a,SC_TAB=0x19253b,SC_HI=0x203e4b};
static int center_palette15,center_cell15;
static void classic_content17(unsigned,int,int,int,int,int,int);
#ifdef MC8_OPTICAL17
enum { SC_POINTS17=3 };
#else
enum { SC_POINTS17=20 };
#endif
static unsigned sc_free16(unsigned used){
    unsigned cap=quota18();
    return used>=cap?0:cap-used;
}
static const char *const sc_name15[]={"Monitor","Files","Memory","Graphics","Jobs","Tests","Studio","M12","Network","Log","Storage","Recovery"};
static const unsigned sc_ink15[]={MINT,ICE,0xc1a3ff,0xf3a4be,0x7edad8,0xa8d58d,0x98b6ff,AMBER,ICE,0xb7bfef,MINT,0xf3a4be};
static void logs_text17(void);
#include "net13.h"
static void center_report15(void){
    unsigned tab=system_tab15();
    wm_prompt();
    if(tab<5)app_launch(desktop_apps[tab]);
    else if(tab==5){if(!lab_suite())lab_run("quick");ai_command("report");}
    else if(tab==6)studio_route("last");
    else if(tab==7)m11_command("status");
    else if(tab==8)net13_info();
    else if(tab==9)logs_text17();
    else if(tab==10)fs3stat();
    else for(unsigned i=0;i<SC_POINTS17;i++){print("Checkpoint generation ");print_num(generation17(i));putc('\n');}
    win[active].plot=win[active].scroll=0;
    restore_draft15(win+active);tool_output[active]=1;
    wm_prompt();dashboard();
}
static void sc_num15(int x,int y,uint64_t n,unsigned fg,unsigned bg){
    char s[23];int k=22;s[k]=0;
    do{s[--k]='0'+n%10;n/=10;}while(n);
    gui_text14(x,y,s+k,fg,bg);
}
static void sc_card15(int x,int y,int w,int h,const char *label,uint64_t n,unsigned accent,int click){
    unsigned bg=click?SC_ALT:SC_CARD;
    rect(x,y,w,h,bg);rect(x,y,3,h,accent);
    int cy=y+h/2;
    gui_text14(x+13,cy-20,label,MUTE,bg);
    if(n>999999999||w<155)sc_num15(x+13,cy+3,n,accent,bg);
    else number(x+13,cy+4,n,2,accent);
    if(click&&w>=158)gui_text14(x+w-21,cy-7,">",accent,bg);
}
static void sc_meter15(int x,int y,int w,uint64_t n,uint64_t total,unsigned fg){
    rect(x,y,w,9,0x30435f);
    int amount=total?(int)((n>total?total:n)*w/total):0;
    if(n&&total)rect(x,y,amount?amount:1,9,fg);
}
static void sc_detail15(int x,int y,int w,const char *key,uint64_t n,unsigned ink,unsigned bg){
    gui_text14(x,y,key,MUTE,bg);sc_num15(x+(w>540?206:174),y,n,ink,bg);
}
/* A report is a snapshot of the same counters as the live dashboard.
   Building it never starts diagnostics or reads the user's documents. */
struct sc_snapshot16 {
    uint64_t seconds,pages,frames,bytes;
    unsigned files,jobs,passed,failed,skipped;
    struct m11_metrics chip;
};
static struct sc_snapshot16 sc_read16(void){
    struct sc_snapshot16 s={.seconds=timer_ticks/100,.pages=allocated_pages,.frames=desktop_frames15,
        .jobs=resident_count(),.passed=lab_count(PASSED),.failed=lab_count(FAILED),.skipped=lab_count(SKIPPED)};
    for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used){
        s.files++;s.bytes+=ramfiles[i].length;
    }
    m11_measure(&s.chip);
    return s;
}
struct sc_text16 {char data[MC_DATA];unsigned len;};
static void sc_add16(struct sc_text16 *s,const char *p){
    while(*p&&s->len<MC_DATA)s->data[s->len++]=*p++;
}
static void sc_value16(struct sc_text16 *s,const char *key,uint64_t value){
    char buf[21];int k=20;buf[k]=0;
    do{buf[--k]='0'+value%10;value/=10;}while(value);
    sc_add16(s,key);sc_add16(s,buf+k);sc_add16(s,"\n");
}
/* Reserve names used by open Lite drafts as well as RAM files. One pass
   keeps repeated report saves fast even with thousands of files. */
static void sc_reserve16(unsigned char *taken,const char *name){
    const char *prefix="system-";
    for(;*prefix;prefix++)if(*name++!=*prefix)return;
    unsigned n=0;
    for(unsigned j=0;j<4;j++,name++){
        if(*name<'0'||*name>'9')return;
        n=n*10+(*name-'0');
    }
    if(n<=MC_FILES+17&&str_eq(name,".txt"))taken[n/8]|=1u<<(n%8);
}
static void sc_save16(void){
    static struct sc_text16 out;
    static char message[72];
    char name[]="system-0000.txt",tab[36];
    unsigned char taken[(MC_FILES+17)/8+1]={0};
    struct mc_ramfile *dest=0;
    for(unsigned i=0;i<MC_FILES;i++){
        if(ramfiles[i].used)sc_reserve16(taken,ramfiles[i].name);
        else if(!dest)dest=ramfiles+i;
    }
    if(!dest){gui_notify14("No free RAM file records. Report not saved.",0);return;}
    for(unsigned i=0;i<16;i++)if(lite_tab14(i,tab))sc_reserve16(taken,tab[0]=='*'?tab+2:tab);
    unsigned tag=1;
    while(tag<=MC_FILES+17&&(taken[tag/8]&(1u<<(tag%8))))tag++;
    for(int j=10;j>=7;j--){name[j]='0'+tag%10;tag/=10;}
    if(ram_index(name)>=0){gui_notify14("Report name unavailable.",0);return;}
    struct sc_snapshot16 s=sc_read16();
    if(!sc_free16(s.files)){gui_notify14("File budget reached. Report not saved.",0);return;}
    out.len=0;
    sc_add16(&out,"MC-8 HEX OS R17    /    System Center    /    R19 tools\n");
    sc_add16(&out,"Guest state just before this report was created\n\n");
    sc_value16(&out,"Uptime (guest seconds)  ",s.seconds);
    sc_add16(&out,recovery_mode?"Disk in recovery mode\n":diskready?"Data disk online\n":"RAM only\n");
    sc_value16(&out,"Disk generation         ",diskgen);
    sc_value16(&out,"File records used       ",s.files);
    sc_value16(&out,"File records available  ",sc_free16(s.files));
    sc_value16(&out,"File data (bytes)       ",s.bytes);
    sc_add16(&out,"\nMEMORY AND WINDOWS\n");
    sc_value16(&out,"Usable memory (KiB)     ",usable_kib);
    sc_value16(&out,"Memory regions          ",region_count);
    sc_value16(&out,"Allocated 4 KiB pages   ",s.pages);
    sc_value16(&out,"Open windows            ",nz);
    sc_value16(&out,"Resident jobs           ",s.jobs);
    sc_value16(&out,"Scheduler slices        ",resident_slices());
    sc_value16(&out,"System calls            ",ucalls);
    sc_add16(&out,"\nDISPLAY\n");
    sc_value16(&out,"Width (pixels)          ",fb->width);
    sc_value16(&out,"Height (pixels)         ",fb->height);
    sc_value16(&out,"Bits per pixel          ",fb->bpp);
    sc_value16(&out,"Frames drawn            ",s.frames);
    sc_add16(&out,"\nM14\n");
    sc_value16(&out,"Tick                    ",s.chip.tick);
    sc_value16(&out,"Active nodes            ",s.chip.active_nodes);
    sc_value16(&out,"Active words            ",s.chip.active_words);
    if(s.chip.marked){
        sc_value16(&out,"Snapshot tick           ",s.chip.mark_tick);
        sc_value16(&out,"Words changed           ",s.chip.changed_words);
    }
    sc_add16(&out,"\nLAST TEST RESULTS\n");
    if(!lab_suite())sc_add16(&out,"No tests run yet. Open F6 to choose a suite.\n");
    else{
        sc_add16(&out,"Suite                   ");sc_add16(&out,lab_suite());sc_add16(&out,"\n");
        sc_value16(&out,"Passed                  ",s.passed);
        sc_value16(&out,"Failed                  ",s.failed);
        sc_value16(&out,"Skipped                 ",s.skipped);
        sc_add16(&out,"\n");
        for(unsigned i=0;;i++){
            unsigned status;
            const char *label=lab_result15(i,&status);
            if(!label)break;
            sc_add16(&out,status==PASSED?"PASS  ":status==FAILED?"FAIL  ":"SKIP  ");
            sc_add16(&out,label);sc_add16(&out,"\n");
        }
    }
    if(out.len>=MC_DATA){gui_notify14("Report exceeds one record. No file was created.",0);return;}
    /* The guest dispatches actions serially. Publish only the complete record. */
    *dest=(struct mc_ramfile){0};
    for(unsigned i=0;name[i];i++)dest->name[i]=message[i]=name[i];
    for(unsigned i=0;i<out.len;i++)dest->data[i]=out.data[i];
    dest->length=out.len;dest->used=1;
    const char *suffix=diskready&&!recovery_mode?" created in RAM. Use Save disk to keep it.":" created in RAM only.";
    unsigned n=sizeof name-1;
    do{message[n++]=*suffix;}while(*suffix++);
    gui_notify14(message,1);
}
static unsigned cpuHistory19[30],cpuCursor19;
static void sc_monitor15(int x,int y,int w,int h,int px,int py,int extra){
    static const int tabs[]={2,1,4,7,5,3};
    const char *const labels[]={"Guest MiB","File records","Open windows",extra?"M14 ticks":"M12 ticks","Tests passed","Frames drawn"};
    static const unsigned icons[]={2,6,17,7,11,18};
    const char *const actions[]={"Home",extra?"Ask VXi11":"Ask VXi9","Task manager","Save report"};
    int bottom=h>=292?81:43,top=h>=292?48:35,body=h-top-bottom;
    if(px>=0){
        for(int i=0;i<6;i++){
            int left=i%3*w/3,ty=top+i/3*(body/2);
            if(px>=left&&px<left+w/3-6&&py>=ty&&py<ty+body/2-6){system_center15(tabs[i]);return;}
        }
        if(py>=h-34){
            int index=((px+1)*4-1)/w;
            if(px>=(index+1)*w/4-5)return;
            if(index==3)sc_save16();
            else gui_event14(index==0?D_HOME:index==1?D_ASSIST:D_TASKS);
        }
        return;
    }
    struct sc_snapshot16 s=sc_read16();
    uint64_t data[]={usable_kib/1024,s.files,nz,s.chip.tick,s.passed,s.frames};
    const char *detail[]={"Pages allocated","Free records","Resident jobs","Active nodes","Checks run","Pixel width"};
    uint64_t sub[]={s.pages,sc_free16(s.files),s.jobs,s.chip.active_nodes,s.passed+s.failed+s.skipped,fb->width};
    text(x,y+6,extra?"Performance":"System health",2,PAPER);
    if(extra&&w>=738){extern unsigned vm_cpu17(void);unsigned load=vm_cpu17();
        gui_text14(x+175,y+6,"VM CPU",MUTE,SC_BG);
        if(load<=100){sc_num15(x+243,y+6,load,MINT,SC_BG);gui_text14(x+271,y+6,"%",MINT,SC_BG);}
        else gui_text14(x+242,y+6,"...",MUTE,SC_BG);
        for(int j=0;j<30;j++){
            int bh=1+cpuHistory19[(cpuCursor19+j)%30]*13/100;
            rect(x+175+j*4,y+40-bh,3,bh,bh>11?AMBER:MINT);
        }
    }
    if(w>=560){
        gui_text14(x+w-348,y+6,"Uptime (s)",MUTE,SC_BG);
        sc_num15(x+w-250,y+6,s.seconds,ICE,SC_BG);
    }
    unsigned diskink=diskready&&!recovery_mode?MINT:AMBER;
    gui_button14(x+w-152,y,146,28,recovery_mode?"Disk recovery":diskready?"Data disk online":"RAM only",
        diskink,diskink==MINT?0x15393e:0x493538);
    for(int i=0;i<6;i++){
        int xx=x+i%3*w/3,yy=y+top+i/3*(body/2),ww=w/3-6,hh=body/2-6;
        unsigned col=sc_ink15[tabs[i]],bg=SC_ALT;
        if(i==4&&s.failed)col=PINK;
        if(hh<80||ww<188){sc_card15(xx,yy,ww,hh,labels[i],data[i],col,1);continue;}
        rect(xx,yy,ww,hh,bg);rect(xx,yy,3,hh,col);
        int foot=hh>=111?32:24;
        int upper=hh-foot,cy=yy+upper/2;
        gui_text14(xx+15,cy-23,labels[i],PAPER,bg);
        if(data[i]>999999999||(ww<200&&data[i]>99999999))sc_num15(xx+15,cy+3,data[i],col,bg);
        else number(xx+15,cy+3,data[i],ww>=246&&hh>=122&&data[i]<1000000?3:2,col);
        int right=xx+ww;
        if(ww>=250||data[i]<1000000)native_icon(icons[i],right-62,cy-12,1);
        gui_text14(right-23,cy-7,">",col,bg);
        {
            int t=yy+hh-foot;
            rect(xx+3,t,ww-3,foot,SC_CARD);
            t+=(foot-32)/2;
            if(i==4&&!lab_suite())gui_text14(xx+15,t+9,"Run tests in F6",MUTE,SC_CARD);
            else{
                const char *label=i==4&&s.failed?"Failed checks":detail[i];
                uint64_t v=i==4&&s.failed?s.failed:sub[i];
                gui_text14(xx+15,t+9,label,MUTE,SC_CARD);
                int digits=1;for(uint64_t n=v;n>=10;n/=10)digits++;
                sc_num15(right-15-digits*8,t+9,v,col,SC_CARD);
            }
        }
    }
    if(bottom>=81){
        int t=y+h-71;
        gui_text14(x,t,"Disk generation",MUTE,SC_BG);
        sc_num15(x+132,t,diskgen,PAPER,SC_BG);
        if(w>=610){
            gui_text14(x+236,t,"Display",MUTE,SC_BG);
            sc_num15(x+321,t,fb->width,PAPER,SC_BG);
            gui_text14(x+361,t,"x",MUTE,SC_BG);
            sc_num15(x+380,t,fb->height,PAPER,SC_BG);
        }
        const char *state=!lab_suite()?"Tests pending":s.failed?"Failures found":s.skipped?"Checks skipped":"Tests passed";
        gui_text14(x+w-134,t,state,!lab_suite()?MUTE:s.failed?PINK:s.skipped?AMBER:MINT,SC_BG);
    }
    for(int i=0;i<4;i++)gui_button14(x+i*w/4,y+h-34,(i+1)*w/4-i*w/4-5,34,actions[i],i==3?BASE:i==1?MINT:PAPER,i==3?MINT:i==1?SC_HI:SC_ALT);
}
#include "center17.inc"
#include "devices18.inc"
#include "workbench18.inc"
#include "store18.inc"
#include "security19.inc"
static int sc_test_page16;
static void sc_details15(unsigned,int,int,int,int,int,int,int);
static void sc_content15(unsigned tab,int x,int y,int w,int h,int px,int py){
    int extra=r17_extra();
    if(!extra){classic_content17(tab,x,y,w,h,px,py);return;}
    if(tab==5&&securityOpen19){security19(x,y,w,h,px,py);return;}
    if(tab==6){if(store_open18)store18(x,y,w,h,px,py);else wb18(x,y,w,h,px,py);return;}
    if(tab==2){memory18(x,y,w,h,px,py);return;}
    if(tab==3){customize18(x,y,w,h,px,py);return;}
    if(tab==4){jobs18(x,y,w,h,px,py);return;}
    if(tab>=8){sc_extended17(tab,x,y,w,h,px,py);return;}
    if(tab==7){m11_panel15(x,y,w,h,px,py);return;}
    if(tab==0){sc_monitor15(x,y,w,h,px,py,1);return;}
    if(tab==1){files17(x,y,w,h,px,py);return;}
    sc_details15(tab,x,y,w,h,px,py,1);
}
/* F3-F7 as in R17. Advanced diagnostics also use the same test list. */
static void sc_details15(unsigned tab,int x,int y,int w,int h,int px,int py,int extra){
    const char *const titles[]={"","","Memory usage","Display and graphics","Jobs and windows","System tests","Studio byte map"};
    const char *const buttons[][3]={
        {0},{0},{"Live monitor","Files","Report"},{"Test bars","Byte map","Report"},
        {"Task manager","Windows","Report"},{"Quick test","Full test","Details"},
        {"Last report","M12 data","Open Studio"}
    };
    int cardw=w/3-6,cardh=clamp((h-80)/3,46,90);
    int rows=(h-cardh-124)/24;
    if(rows<1)rows=1;
    int nt=tab==5?(int)(lab_count(PASSED)+lab_count(FAILED)+lab_count(SKIPPED)):0;
    int pages=nt?(nt+rows-1)/rows:1;
    if(tab==5){
        sc_test_page16=clamp(sc_test_page16,0,pages-1);
        int buttons_x=w-128;
        if(extra&&w>=780){
            if(px<0)gui_button14(x+383,y,128,27,"Security",MINT,SC_HI);
            else if(hit18(px,py,383,0,128,27)){securityOpen19=1;dirty=1;return;}
        }
        if(extra&&w>650){
            if(px<0)gui_button14(x+190,y,181,27,"Repair checkpoint",AMBER,SC_ALT);
            else if(hit18(px,py,190,0,181,27)){
                int ok=repair18();
                gui_notify14(ok?"Rebuilt and checked the last saved recovery point.":"No verified disk save available for repair.",ok);return;
            }
        }
        if(px<0){
            gui_button14(x+buttons_x,y,122,27,"Save report",MINT,SC_HI);
            if(pages>1){
                gui_button14(x+buttons_x-120,y,30,27,"<",sc_test_page16?PAPER:MUTE,SC_ALT);
                gui_button14(x+buttons_x-36,y,30,27,">",sc_test_page16+1<pages?PAPER:MUTE,SC_ALT);
                sc_num15(x+buttons_x-87,y+6,sc_test_page16+1,ICE,SC_BG);
                gui_text14(x+buttons_x-69,y+6,"/",MUTE,SC_BG);
                sc_num15(x+buttons_x-58,y+6,pages,PAPER,SC_BG);
            }
        }else if(py<27){
            if(px>=buttons_x&&px<buttons_x+122)sc_save16();
            else if(pages>1&&px>=buttons_x-120&&px<buttons_x-90&&sc_test_page16>0)sc_test_page16--;
            else if(pages>1&&px>=buttons_x-36&&px<buttons_x-6&&sc_test_page16+1<pages)sc_test_page16++;
            return;
        }
    }
    if(px>=0){
        if(py<h-34){
            if(tab==4&&py>=50+cardh){
                int k=(py-50-cardh)/23;
                if(k<(h-97-cardh)/23&&k<(int)nz)bring(z[nz-1-k]);
            }
            if(tab==6&&py>=76&&py<h-46&&studio_cell_count()){
                int nx=studio_columns(),n=studio_cell_count();
                if(nx<1||nx>16||(n+nx-1)/nx>16)nx=16;
                int ny=(n+nx-1)/nx,k=nx*(((py-76+1)*ny-1)/(h-122))+((px+1)*nx-1)/w;
                if(k<n)center_cell15=k;
            }
            return;
        }
        int b=px*3/w;
        if(tab==6){
            if(b==2)gui_event14(D_STUDIO);
            else{studio_route(b==0?"last":"m11");wm_prompt();}
        }else if(b==2)center_report15();
        else if(tab==2)gui_event14(b==0?D_MONITOR:D_FILES);
        else if(tab==3)center_palette15=b;
        else if(tab==4)gui_event14(b==0?D_TASKS:D_WINDOWS);
        else if(tab==5){sc_test_page16=0;lab_run(b==0?"quick":"all");event17(lab_count(FAILED)?"Diagnostics finished with failures":"Diagnostics completed",!lab_count(FAILED));wm_prompt();}
        return;
    }
    text(x,y+5,titles[tab],2,PAPER);
    for(int i=0;i<3;i++)
        gui_button14(x+i*w/3,y+h-34,cardw,34,buttons[tab][i],i==0?MINT:PAPER,i==0?SC_HI:SC_ALT);
    if(tab==2){
        uint64_t total=usable_kib/4;
        sc_card15(x,y+34,cardw,cardh,"Usable MiB",usable_kib/1024,ICE,0);
        sc_card15(x+w/3,y+34,cardw,cardh,"Pages used",allocated_pages,MINT,0);
        sc_card15(x+2*w/3,y+34,cardw,cardh,"Page size",4096,AMBER,0);
        int yy=y+cardh+49;
        sc_meter15(x,yy,w-6,allocated_pages,total,MINT);
        sc_detail15(x,yy+21,w,"Allocated KiB",allocated_pages*4,MINT,SC_BG);
        if(h>=260)sc_detail15(x,yy+49,w,"Usable pages",total,ICE,SC_BG);
        if(h>=320)sc_detail15(x,yy+77,w,"Memory regions",region_count,AMBER,SC_BG);
        if(h>=290&&w>=580){
            gui_text14(x+w/2,yy+21,"Kernel page allocation",MUTE,SC_BG);
            uint64_t pct=total?allocated_pages*1000/total:0;
            char percent[28];
            int k=m11_digits15(percent,pct/10);
            percent[k++]='.';percent[k++]='0'+pct%10;percent[k++]='%';percent[k]=0;
            gui_text14(x+w/2,yy+49,!total?"Unavailable":!pct&&allocated_pages?"<0.1%":percent,MINT,SC_BG);
            if(total)gui_text14(x+w/2+68,yy+49,"of usable pages",PAPER,SC_BG);
        }
        if(h>=385){
            struct sc_snapshot16 s=sc_read16();
            unsigned used=s.files;
            int ty=yy+118;
            gui_text14(x,ty,"RAM file records",PAPER,SC_BG);
            sc_meter15(x,ty+28,w-6,used,quota18(),ICE);
            sc_detail15(x,ty+50,w,"Occupied",used,ICE,SC_BG);
            if(w>=580)sc_detail15(x+w/2,ty+50,w,"Available",sc_free16(used),MINT,SC_BG);
            if(h>=430)sc_detail15(x,ty+78,w,"File data (bytes)",s.bytes,ICE,SC_BG);
        }
    }else if(tab==3||tab==6){
        int bh=h-114;
        if(tab==3){
            sc_detail15(x,y+36,w,"Display width",fb->width,ICE,SC_BG);
            sc_detail15(x,y+54,w,"Display height",fb->height,MINT,SC_BG);
            if(w>=610){
                sc_detail15(x+w/2,y+36,w,"Bits per pixel",fb->bpp,ICE,SC_BG);
                sc_detail15(x+w/2,y+54,w,"Row stride (bytes)",fb->pitch,MINT,SC_BG);
            }
        }else{
            sc_detail15(x,y+36,w,"Studio cells",studio_cell_count(),ICE,SC_BG);
            sc_detail15(x,y+54,w,"Generation",studio_generation(),MINT,SC_BG);
            if(studio_cell_count()&&w>=620){
                unsigned sel=(unsigned)center_cell15<studio_cell_count()?(unsigned)center_cell15:0;
                int left=x+w-270;
                gui_text14(left,y+36,"Selected cell",MUTE,SC_BG);
                sc_num15(left+123,y+36,sel,ICE,SC_BG);
                char line[25];const char *digits="0123456789ABCDEF";
                for(int j=0;j<8;j++){
                    unsigned b=studio_byte(sel,j);
                    line[3*j]=digits[b>>4];line[3*j+1]=digits[b&15];line[3*j+2]=' ';
                }
                line[24]=0;gui_text14(left,y+54,line,PAPER,SC_BG);
            }
        }
        if(tab==3&&!center_palette15){
            static const unsigned colors[]={0xdde7f8,0xffd078,0x6ce2d0,0x6cc685,0xc69fea,0xff8582,0x6688f8,0x223145};
            for(int i=0;i<8;i++)rect(x+i*w/8,y+76,(i+1)*w/8-i*w/8-1,bh-8,colors[i]);
        }else if(studio_cell_count())draw_field(x,y+76,w,bh-8);
        else{
            rect(x,y+76,w,bh-8,SC_CARD);
            gui_button14(x+6,y+76+(bh-8)/2-14,w-12,28,
                tab==6?"Load Last report or M12 data below.":"Open F7 to load a field.",MUTE,SC_CARD);
        }
    }else if(tab==4){
        sc_card15(x,y+34,cardw,cardh,"Residents",resident_count(),MINT,0);
        sc_card15(x+w/3,y+34,cardw,cardh,"Slices",resident_slices(),ICE,0);
        sc_card15(x+2*w/3,y+34,cardw,cardh,"System calls",ucalls,AMBER,0);
        int yy=y+50+cardh,rows=(h-97-cardh)/23;
        for(int j=0;j<rows&&j<(int)nz;j++){
            unsigned i=z[nz-1-j],bg=j%2?SC_CARD:SC_ALT;
            rect(x,yy,w-6,21,bg);sc_num15(x+8,yy+3,i+1,MUTE,bg);
            const char *s=window_name(i);
            for(int k=0;s[k]&&k*8<w-156;k++)console_char14(x+44+k*8,yy+3,s[k],PAPER,bg);
            gui_text14(x+w-98,yy+3,i==active?"Active":win[i].visible?"Visible":"Minimized",win[i].visible?MINT:MUTE,bg);
            yy+=23;
        }
    }else if(tab==5){
        sc_card15(x,y+34,cardw,cardh,"Passed",lab_count(PASSED),MINT,0);
        sc_card15(x+w/3,y+34,cardw,cardh,"Failed",lab_count(FAILED),PINK,0);
        sc_card15(x+2*w/3,y+34,cardw,cardh,"Skipped",lab_count(SKIPPED),AMBER,0);
        int yy=y+52+cardh;
        if(lab_suite()){
            gui_text14(x,yy,"Last suite",MUTE,SC_BG);gui_text14(x+100,yy,lab_suite(),ICE,SC_BG);
        }else gui_text14(x,yy,"Choose Quick test to run four local checks.",MUTE,SC_BG);
        if(lab_suite()){
            if(nt){
                int tw=w-6;
                int p=tw*lab_count(PASSED)/nt,f=tw*(nt-lab_count(SKIPPED))/nt;
                rect(x,yy-12,tw,5,AMBER);
                if(f>0)rect(x,yy-12,f,5,PINK);
                if(p>0)rect(x,yy-12,p,5,MINT);
                if(w>=525)gui_text14(x+w-221,yy,lab_count(FAILED)?"Review failed checks":lab_count(SKIPPED)?"Some checks skipped":"All checks passed",
                    lab_count(FAILED)?PINK:lab_count(SKIPPED)?AMBER:MINT,SC_BG);
            }
            for(int i=0;i<rows;i++){
                unsigned status=0;
                const char *item=lab_result15(sc_test_page16*rows+i,&status);
                if(!item)break;
                int top=yy+26+24*i;
                unsigned bg=i%2?SC_CARD:SC_ALT;
                rect(x,top,w-6,22,bg);
                gui_text14(x+9,top+4,status==PASSED?"PASS":status==FAILED?"FAIL":"SKIP",
                    status==PASSED?MINT:status==FAILED?PINK:AMBER,bg);
                for(int k=0;item[k]&&k*8<w-87;k++)console_char14(x+68+k*8,top+4,item[k],PAPER,bg);
            }
        }else if(h>265)gui_text14(x,yy+30,"Select Details for the complete test report.",PAPER,SC_BG);
    }
}
static void service_panel15(struct window *v,int mouse_x,int mouse_y){
    int center=v->kind==7,bar=center?48:0,draw=mouse_x<0;
    int x=v->b.x+10,y=v->b.y+36,w=v->b.w-20,h=v->b.h-75;
    int px=draw?-1:mouse_x-x,py=draw?-1:mouse_y-y;
    if(!draw&&(px<0||px>=w||py<0||py>=h))return;
    if(w<440||h-bar<225){
        if(draw)gui_button14(x,y,w,28,"Expand window",MINT,SC_HI);
        else if(py<28)maximize(active);
        return;
    }
    if(draw)rect(x,y,w,h,SC_BG);
    if(!center){
        if(r17_extra())vxi_panel15(x,y,w,h,px,py);
        else classic_vxi_panel(x,y,w,h,px,py);
        if(!draw)dashboard();
        return;
    }
    unsigned tab=views[v-win];tab=(tab>=1&&tab<=12)?tab-1:0;
    for(int i=0;i<12;i++){
        int left=w*i/12,bw=(i+1)*w/12-left-3;
        if(!draw){
            if(py<42&&px>=left&&px<left+bw){system_center15(i);return;}
        }else{
            int current=i==(int)tab;
            unsigned bg=current?SC_HI:SC_TAB,fg=current?MINT:PAPER;
            char key[8]={'F',0};quick_num16(key+1,i+1);
            rect(x+left,y,bw,42,bg);
            gui_text14(x+left+(bw-8*console_len14(key))/2,y+4,key,sc_ink15[i],bg);
            const char *label=i==7&&r17_extra()?"M14":sc_name15[i];
            static const char *shorts[]={"Main","File","RAM","GPU","Jobs","Test","Map","M12","Net","Log","Disk","Help"};
            if(i!=7&&bw<6*console_len14(label)+3)label=shorts[i];
            int n=console_len14(label);
            if(bw>=n*8+4)gui_text14(x+left+(bw-8*n)/2,y+21,label,fg,bg);
            else text(x+left+(bw-n*6)/2,y+24,label,1,fg);
            if(current)rect(x+left,y+40,bw,2,sc_ink15[i]);
        }
    }
    if(!draw&&(px<10||px>=w-10||py<bar+10||py>=h-10))return;
    sc_content15(tab,x+10,y+bar+10,w-20,h-bar-20,draw?-1:px-10,draw?-1:py-bar-10);
    if(!draw)dashboard();
}
