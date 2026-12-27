#include "asm18.h"
extern int lattice_result18(unsigned,const uint32_t *);
static const char example18[]=
"; MC-8  /  Studio to M14\n"
"STUDIO R0, 0\n"
"AND R0, 0xFFFF\n"
"ADD R0, 65536\n"
"PULSE 31, 4, R0\n"
"READ R1, 31, 4\n"
"STEP 16\n"
"READ R2, 31, 4\n"
"TERM R3, 0\n"
"LAB R4, 0\n"
"COPY R5, R2\n"
"XOR R5, 0xFF\n"
"READ R6, 30, 4\n"
"READ R7, 47, 4\n";
static struct {
    struct program18 prog;
    char src[MC_DATA],path[MC_NAME],launched[MC_DATA],shown[MC_NAME];
    uint32_t reg[8];unsigned pc,first,done,failed;
    int offset,send,screen,paused,stepping;
    unsigned char stops[256];
    unsigned changed;
} bench18;
static void wb_copy18(char *d,const char *s,int n){
    while(--n>0&&*s)*d++=*s++;
    *d=0;
}
static int wb_path18(const char *path){
    int n=console_len14(path);
    return n>4&&str_eq(path+n-4,".asm");
}
/* Project paths share the RAM file tree and Lite's live drafts. */
static void wb_reset19(void){
    bench18.pc=bench18.done=bench18.failed=bench18.paused=bench18.stepping=0;
    bench18.offset=bench18.send=bench18.changed=0;
    for(int i=0;i<8;i++)bench18.reg[i]=0;
}
static int wb_source18(int cycle){
    int current=ram_index(bench18.path),idx=current;
    if(cycle){
        do{
            idx++;
            while(idx<MC_FILES&&(!ramfiles[idx].used||ramfiles[idx].binary||!wb_path18(ramfiles[idx].name)))idx++;
            if(idx>=MC_FILES)idx=-1;
        }while(0);
        wb_copy18(bench18.path,idx<0?"":ramfiles[idx].name,MC_NAME);
    }
    int draft=0;
    if(idx>=0&&ramfiles[idx].binary)idx=-1;
    if(idx<0)bench18.path[0]=0;
    wb_copy18(bench18.shown,idx<0?"Example.asm":ramfiles[idx].name,MC_NAME);
    wb_copy18(bench18.src,idx<0?example18:ramfiles[idx].data,MC_DATA);
    if(idx>=0)for(unsigned j=0;j<16;j++){
        char name[MC_NAME];
        if(lite_find16(j,name,0,0)&&str_eq(name,bench18.path)){
            draft=lite_find16(j,0,bench18.src,sizeof bench18.src)==2;break;
        }
    }
    if(!str_eq(bench18.launched,bench18.src)||cycle){
        wb_reset19();
        for(int j=0;j<256;j++)bench18.stops[j]=0;
        wb_copy18(bench18.launched,bench18.src,MC_DATA);
        assemble18(&bench18.prog,bench18.src);
    }
    return draft;
}
int wb_open19(const char *path){
    if(!path)return 0;
    int i=ram_index(path);
    if(i<0||ramfiles[i].binary||!wb_path18(path))return 0;
    wb_copy18(bench18.path,path,MC_NAME);bench18.launched[0]=0;
    wb_source18(0);return 1;
}
const char *wb_review19(void){wb_source18(0);return bench18.src;}
static int wb_new18(const char *stem,const char *ext,const char *data,char *dest){
    for(unsigned k=1;k<9999;k++){
        wb_copy18(dest,stem,MC_NAME);unsigned i=console_len14(dest);i+=quick_num16(dest+i,k);
        wb_copy18(dest+i,ext,MC_NAME-i);
        if(ram_index(dest)>=0||m11_draft16(dest))continue;
        if(!ram_binary(dest,(const uint8_t*)data,console_len14(data)))return -1;
        int id=ram_index(dest);ramfiles[id].binary=0;return id;
    }
    return -1;
}
static void wb_export18(void){
    char csv[640]="register,raw_u32,raw_i32\n",path[MC_NAME];unsigned p=console_len14(csv);
    for(unsigned i=0;i<8;i++){
        csv[p++]='R';csv[p++]=48+i;csv[p++]=',';
        p+=quick_num16(csv+p,bench18.reg[i]);csv[p++]=',';
        p+=m11_digits15(csv+p,(int32_t)bench18.reg[i]);csv[p++]='\n';
    }
    csv[p]=0;
    char stem[MC_NAME]="workbench/result-";
    int at=fm_leaf17(bench18.path)-bench18.path;
    if(at&&at+16<MC_NAME&&at>9){
        const char *a="projects/";int j=0;
        while(a[j]&&a[j]==bench18.path[j])j++;
        if(!a[j]){
            wb_copy18(stem,bench18.path,at+1);
            wb_copy18(stem+at,"result-",MC_NAME-at);
        }
    }
    if(wb_new18(stem,".csv",csv,path)<0){gui_notify14("Check file budget and free space.",0);return;}
    system_center15(1);files_reveal17(path);gui_notify14("Register CSV created. Select Export to copy it to Windows.",1);
}
static void wb_run18(int step){
    struct program18 *p=&bench18.prog;
    if(p->error){bench18.failed=p->errline;bench18.offset=(int)(p->errline>4?p->errline-4:0);gui_notify14(p->error,0);return;}
    int resume=bench18.paused;
    if(!bench18.stepping||bench18.done){
        wb_reset19();bench18.stepping=1;
        m12_rate17(0,timer_ticks);m11_mark();bench18.first=m11_ticks();
    }
    bench18.paused=0;
    do{
        if(!step&&!resume&&bench18.stops[bench18.pc]){
            bench18.paused=1;
            print("WORKBENCH BREAK   LINE ");print_num(p->ops[bench18.pc].line);putc('\n');
            break;
        }
        resume=0;
        uint32_t old[8];for(int i=0;i<8;i++)old[i]=bench18.reg[i];
        execute18(&p->ops[bench18.pc++],bench18.reg);
        bench18.changed=0;
        for(int i=0;i<8;i++)if(old[i]!=bench18.reg[i])bench18.changed|=1u<<i;
    }while(!step&&bench18.pc<p->count);
    bench18.done=bench18.pc==p->count;
    unsigned line=p->ops[bench18.done?bench18.pc-1:bench18.pc].line;
    if(line>(unsigned)bench18.offset+6||line<=(unsigned)bench18.offset)bench18.offset=line>4?line-4:0;
    if(bench18.done){
        event17("Workbench finished. Results ready for Lab and VXi11.",1);
        print("WORKBENCH COMPLETE   TICKS ");print_num(m11_ticks()-bench18.first);print("   R0 ");print_num(bench18.reg[0]);putc('\n');
    }
}
static void wb_action18(int);
#include "ide19.inc"
static void wb_action18(int id){
    int prev=bench18.send;bench18.send=0;
    if(id==0){wb_source18(1);return;}
    if(id==1){
        int file=ram_index(bench18.path);
        if(file<0){char path[MC_NAME];file=wb_new18("workbench/program-",".asm",example18,path);if(file>=0)wb_copy18(bench18.path,path,MC_NAME);}
        if(file<0||!gui_lite14()||!lite_open_record15(file))gui_notify14("Check free space or close an editor tab.",0);
        else sync_view();
        return;
    }
    if(id==2||id==3){wb_run18(id==2);return;}
    if(id==4){go_store18();return;}
    if(id==5){gui_event14(D_STUDIO);return;}
    if(id==6){gui_event14(D_TERM);return;}
    if(id==7){system_center15(7);return;}
    if(id==8){wm_open(ASSISTANT);if(win[active].kind==ASSISTANT)ai_command(bench18.done?"ask What changed in M14 since the snapshot?":"ask debug workbench");return;}
    if(id==12){bench18.screen=!bench18.screen;return;}
    if(!bench18.pc){gui_notify14("Step or run the program first.",0);return;}
    if(id==9){
        if(prev!=9){bench18.send=9;gui_notify14("Send replaces Lab cells 0 to 7. Confirm with the same button.",1);return;}
        if(lattice_result18(2,bench18.reg)){gui_event14(D_LAB);gui_notify14("Sent 8 registers to Lab as 24-bit cells. Undo available.",1);}
        else gui_notify14("Lab could not accept the result.",0);
    }else if(id==10){
        double series[8];for(int i=0;i<8;i++)series[i]=(int32_t)bench18.reg[i];
        native_open(3,"");nexus_series(series,8);dirty=1;
    }else if(id==11)wb_export18();
}
static void wb18(int x,int y,int w,int h,int px,int py){
    if(expand18(x,y,w,h,px,py))return;
    if(h<404){if(px<0)gui_button14(x,y,w,32,"Maximize to debug",MINT,SC_HI);else if(py<33)maximize(active);return;}
    int draft=wb_source18(0),draw=px<0;
    const char *cmd[]={"Next file","Edit source","Step",bench18.stepping&&!bench18.done?"Continue":"Run","App Center","Studio","Terminal","M14","Ask VXi11",bench18.send==9?"Confirm Lab":"Send to Lab","Plot Nexus","Save CSV",bench18.screen?"Registers":"Byte map"};
    for(int i=0;i<13;i++){
        int first=i<5,k=first?i:i-5,n=first?5:8;
        int l=w*k/n,t=first?41:h-34,bw=(k+1)*w/n-l-5;
        if(draw)gui_button14(x+l,y+t,bw,32,cmd[i],i==3?BASE:i==8||i==4||i==7?MINT:PAPER,i==3?MINT:i==8||i==4||i==7?SC_HI:SC_ALT);
        else if(hit18(px,py,l,t,bw,32)){wb_action18(i);return;}
    }
    if(wb_tabs19(x,y,w,h,px,py))return;
    int half=w*53/100,t=114,height=h-159,rows=(height-49)/18;
    int lines=1;for(unsigned i=0;bench18.src[i];i++)if(bench18.src[i]=='\n')lines++;
    if(!draw){
        if(py>=t+41&&py<t+41+rows*18&&px<half-6){
            unsigned line=bench18.offset+1+(py-t-41)/18;
            if(!bench18.prog.error)for(unsigned i=0;i<bench18.prog.count;i++){
                if(bench18.prog.ops[i].line==line){
                    bench18.stops[i]^=1;
                    gui_notify14(bench18.stops[i]?"Breakpoint set. Run stops before this instruction.":"Breakpoint removed.",1);
                    return;
                }
            }
            gui_notify14("Select a line with a valid instruction.",0);
            return;
        }
        if(py>=t&&py<t+36&&px>=half-90&&px<half)bench18.offset=clamp(bench18.offset+(px<half-46?-rows:rows),0,lines>rows?lines-rows:0);
        return;
    }
    text(x,y+7,"Workbench",2,PAPER);

    quick_clip16(x+127,y+7,bench18.shown,(w-445)/8,ICE,SC_BG);
    gui_button14(x+w-147,y+1,142,28,bench18.prog.error?"Check source":bench18.paused?"Breakpoint":bench18.done?"Complete":bench18.pc?"Stepping":draft?"Live draft":"MC-8 ASM",bench18.prog.error?AMBER:MINT,SC_HI);
    int top=y+t,left=x+half+5,rw=w-half-10;
    rect(x,top,half-6,height,SC_CARD);
    gui_text14(x+14,top+12,"SOURCE",MUTE,SC_CARD);
    sc_num15(x+100,top+12,bench18.pc,ICE,SC_CARD);gui_text14(x+135,top+12,"/",MUTE,SC_CARD);sc_num15(x+153,top+12,bench18.prog.count,PAPER,SC_CARD);
    gui_button14(x+half-90,top+5,38,26,"Up",MUTE,SC_ALT);
    gui_button14(x+half-47,top+5,38,26,"Dn",MUTE,SC_ALT);
    unsigned focus=bench18.prog.error?bench18.prog.errline:bench18.stepping?
        bench18.prog.ops[bench18.done?bench18.pc-1:bench18.pc].line:0;
    const char *s=bench18.src;
    for(int line=1;*s&&line<=rows+bench18.offset;line++){
        char buf[80];int j=0;while(*s&&*s!='\n'){
            if(j<79&&*s!='\r')buf[j++]=*s=='\t'?' ':*s;
            s++;
        }
        if(*s)s++;buf[j]=0;
        if(line<=bench18.offset)continue;
        int yy=top+43+(line-1-bench18.offset)*18;
        unsigned bg=(int)focus==line?0x254556:SC_CARD;
        rect(x+5,yy-2,half-16,18,bg);sc_num15(x+13,yy,line,MUTE,bg);
        if(!bench18.prog.error)for(unsigned i=0;i<bench18.prog.count;i++)
            if(bench18.stops[i]&&bench18.prog.ops[i].line==(unsigned)line)rect(x+4,yy+3,7,9,PINK);
        wb_highlight19(x+54,yy,buf,(half-72)/8,bg);
    }
    rect(left,top,rw,height,0x132438);
    if(bench18.screen){
        gui_text14(left+12,top+11,"Register bytes  /  MSB first",MINT,0x132438);
        int cellw=(rw-55)/4,cellh=(height-51)/8;
        for(int i=0;i<8;i++){
            int ty=top+39+i*cellh;
            char key[3]={'R',(char)(i+48),0};gui_text14(left+11,ty+cellh/2-7,key,MUTE,0x132438);
            for(int j=0;j<4;j++){
                unsigned v=(bench18.reg[i]>>(24-j*8))&255;
                const char *digits="0123456789ABCDEF";
                char byte[3]={digits[v>>4],digits[v&15],0};
                gui_button14(left+39+j*cellw,ty,cellw-3,cellh-2,byte,v<124?PAPER:BASE,
                    ((32+v/5)<<16)|((50+v*177/255)<<8)|(82+v*120/255));
            }
        }
    }else{
        gui_text14(left+14,top+12,"REGISTERS",MUTE,0x132438);
        gui_text14(left+rw-152,top+12,"M14 tick",MUTE,0x132438);sc_num15(left+rw-79,top+12,m11_ticks(),ICE,0x132438);
        int rh=(height-67)/8;
        for(unsigned i=0;i<8;i++){
            int yy=top+40+i*rh;unsigned bg=(bench18.changed>>i)&1?0x264862:i%2?SC_CARD:SC_ALT;
            rect(left+10,yy,rw-20,rh-2,bg);
            char lab[3]={'R',(char)('0'+i),0},hex[11]="0x00000000",val[24];
            for(int j=0;j<8;j++)hex[9-j]="0123456789ABCDEF"[(bench18.reg[i]>>(j*4))&15];
            m11_digits15(val,(int32_t)bench18.reg[i]);
            gui_text14(left+22,yy+(rh-16)/2,lab,ICE,bg);gui_text14(left+65,yy+(rh-16)/2,hex,MINT,bg);
            gui_text14(left+rw-122,yy+(rh-16)/2,val,PAPER,bg);
        }
        quick_clip16(left+12,top+height-23,bench18.prog.error?bench18.prog.error:bench18.paused?"Paused before selected line":bench18.done?"Complete. Select Run to restart.":"Click a line to toggle a breakpoint",(rw-24)/8,bench18.prog.error?AMBER:MUTE,0x132438);
    }
}
