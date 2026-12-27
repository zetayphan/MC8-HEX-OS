#include "net13.h"
extern uint64_t net_metric17(unsigned);
extern void vm_backup(void);
static void logs_text17(void){
    for(unsigned i=log_count17;i;i--){
        const struct log17 *e=log_at17(i-1);
        print_num(e->time);print(" s   ");print(e->text);putc('\n');
    }
}
static void sc_ip17(int x,int y,unsigned addr){
    char s[24];int k=0;
    for(int i=3;i>=0;i--){
        k+=quick_num16(s+k,(addr>>(8*i))&255);
        if(i)s[k++]='.';
    }
    gui_text14(x,y,s,ICE,SC_CARD);
}
static void sc_extended17(int tab,int x,int y,int w,int h,int px,int py){
    int draw=px<0,wide=w>=630,room=h>=315;
    static const char *const titles[]={"Network","System log","Storage","Recovery"};
    static const char *const short17[]={"Virtual network adapter","Current session","Guest storage and Windows transfer","Restore points after Save disk"};
    static const char *const actions[][3]={{"Connect","Disconnect","Browser"},{"Previous","Next","Clear log"},{"Files","Import","Save disk"},{"Refresh","Backup","Save disk"}};
    int i=tab-8,bottom=h-34,body=room?63:34,span=bottom-body-9;
    int rows=span/27;if(rows<1)rows=1;
    int pages=log_count17?1+(log_count17-1)/rows:1;
    if(log_page17>=pages)log_page17=pages-1;
    if(draw){
        text(x+1,y+5,titles[i],2,PAPER);
        if(room)gui_text14(x+1,y+31,short17[i],MUTE,SC_BG);
        if(tab==8)gui_button14(x+w-162,y,160,26,net_metric17(0)?"Adapter enabled":"Adapter off",net_metric17(0)?MINT:MUTE,SC_HI);
        if(tab==9){
            gui_text14(x+w-180,y+6,"Page",MUTE,SC_BG);
            sc_num15(x+w-132,y+6,log_page17+1,MINT,SC_BG);
            gui_text14(x+w-90,y+6,"of",MUTE,SC_BG);
            sc_num15(x+w-56,y+6,pages,PAPER,SC_BG);
        }
        if(tab==10||tab==11){
            gui_text14(x+w-188,y+6,"Generation",MUTE,SC_BG);
            sc_num15(x+w-92,y+6,diskgen,MINT,SC_BG);
        }
        for(int j=0;j<3;j++)
            gui_button14(x+j*w/3,y+bottom,(j+1)*w/3-j*w/3-4,34,actions[i][j],
                (j==2&&tab!=9)?BASE:PAPER,(j==2&&tab!=9)?MINT:SC_ALT);
    }else if(py>=bottom){
        int j=px*3/w;request17=-1;
        if(tab==8){
            if(j==0){int online=net13_start();gui_notify14(online?"Network adapter enabled.":net13_status(),online);}
            else if(j==1){net13_stop();gui_notify14("Virtual adapter stopped. Opening a site can reconnect.",1);}
            else gui_event14(D_BROWSER);
        }else if(tab==9){
            if(j==2){log_count17=log_head17=log_page17=0;}
            else log_page17=clamp(log_page17+(j?1:-1),0,pages-1);
        }else if(j==2)gui_disk14();
        else if(tab==10){if(j==0)system_center15(1);else win_import17();}
        else if(!j){scan_points17();gui_notify14("Checked saved restore points.",1);}
        else vm_backup();
        return;
    }
    if(tab==8||tab==10){
        if(!draw)return;
        unsigned long long measures[3];
        const char *names[3];
        struct sc_snapshot16 s=sc_read16();
        if(tab==8){
            names[0]="Frames sent";names[1]="Received";names[2]="Retries";
            measures[0]=net_metric17(1);measures[1]=net_metric17(2);measures[2]=net_metric17(4);
        }else{
            names[0]="Records used";names[1]="Free slots";names[2]="Data KiB";
            measures[0]=s.files;measures[1]=MC_FILES-s.files;measures[2]=(s.bytes+1023)/1024;
        }
        int ch=clamp(span/3,48,103);
        for(int j=0;j<3;j++)sc_card15(x+j*w/3,y+body,w/3-5,ch,names[j],measures[j],j==1?MINT:j?AMBER:ICE,0);
        int yy=y+body+ch+10,rh=span-ch-10;
        rect(x,yy,w-5,rh,SC_CARD);
        if(tab==8){
            gui_text14(x+12,yy+9,"Status",MUTE,SC_CARD);
            quick_clip16(x+128,yy+9,net13_status(),(w-148)/8,PAPER,SC_CARD);
            if(rh>=55){gui_text14(x+12,yy+32,"Guest IPv4",MUTE,SC_CARD);sc_ip17(x+128,yy+32,net_metric17(5));}
            if(rh>=80){gui_text14(x+12,yy+55,"Gateway",MUTE,SC_CARD);sc_ip17(x+128,yy+55,net_metric17(6));}
            if(rh>=105){gui_text14(x+12,yy+78,"DNS server",MUTE,SC_CARD);sc_ip17(x+128,yy+78,net_metric17(7));}
            if(rh>=151)gui_text14(x+12,yy+124,"Connect enables the virtual adapter.",MUTE,SC_CARD);
            if(rh>=178)gui_text14(x+12,yy+146,"Open a site in Browser to test a connection.",ICE,SC_CARD);
        }else{
            gui_text14(x+14,yy+9,diskready?"X7 disk   /   72 MiB":"No writable guest disk",diskready?MINT:AMBER,SC_CARD);
            if(rh>=45)sc_meter15(x+14,yy+32,w-36,s.files,MC_FILES,ICE);
            if(rh>=74)gui_text14(x+14,yy+51,"Each file record holds up to 8 KiB.",MUTE,SC_CARD);
            if(rh>=105)gui_text14(x+14,yy+78,"Windows imports appear under imports/.",PAPER,SC_CARD);
            if(rh>=130)gui_text14(x+14,yy+100,"To export, select a file in F2 and use Export.",PAPER,SC_CARD);
            if(rh>=155)gui_text14(x+14,yy+125,"Transfer limit per file   8,192,000 bytes",ICE,SC_CARD);
            if(rh>=184)gui_text14(x+14,yy+153,"Choose Save disk to keep guest changes.",MINT,SC_CARD);
        }
        return;
    }
    if(tab==9){
        if(!draw)return;
        if(!log_count17)gui_text14(x+12,y+body+8,"No session events yet.",MUTE,SC_BG);
        for(int j=0;j<rows;j++){
            unsigned idx=j+rows*log_page17;if(idx>=log_count17)break;
            struct log17 *e=log_at17(idx);
            int top=y+body+j*27;unsigned bg=j%2?SC_CARD:SC_ALT;
            rect(x,top,w-4,25,bg);rect(x,top,3,25,e->ok?MINT:AMBER);
            sc_num15(x+12,top+5,e->time,ICE,bg);
            gui_text14(x+80,top+5,"s",MUTE,bg);
            quick_clip16(x+106,top+5,e->text,(w-122)/8,PAPER,bg);
        }
        return;
    }
    int hint=room?47:0;
    int order[3]={0,1,2};
    for(int j=0;j<3;j++)for(int k=j+1;k<3;k++)if(generation17(order[k])>generation17(order[j])){
        int q=order[k];order[k]=order[j];order[j]=q;
    }
    for(int j=0;j<3;j++){
        int slot=order[j],t=body+j*(span-hint)/3,rh=(span-hint)/3-4,cy=t+rh/2;
        unsigned gen=generation17(slot);
        int ask=request17==slot&&shown17==gen&&gen;
        unsigned bg=ask?0x46313a:SC_CARD;
        if(draw){
            rect(x,y+t,w-4,rh,bg);rect(x,y+t,4,rh,ask?AMBER:gen?MINT:SC_ALT);
            if(ask){
                gui_text14(x+13,y+cy-7,wide?"Discard unsaved work and restart?":"Restore and restart?",AMBER,bg);
                gui_button14(x+w-224,y+cy-15,110,30,"Confirm",BASE,AMBER);
                gui_button14(x+w-107,y+cy-15,97,30,"Cancel",PAPER,SC_ALT);
            }else{
                gui_text14(x+14,y+cy-7,gen?"Generation":"Empty slot",gen?PAPER:MUTE,bg);
                if(gen){
                    sc_num15(x+110,y+cy-7,gen,ICE,bg);
                    if(wide){
                        sc_num15(x+230,y+cy-7,files_at17(slot),MINT,bg);
                        gui_text14(x+278,y+cy-7,"records",MUTE,bg);
                        if(gen==diskgen&&w>720)gui_text14(x+408,y+cy-7,"Current save",MUTE,bg);
                    }
                    gui_button14(x+w-121,y+cy-15,110,30,"Restore",MINT,SC_HI);
                }
            }
        }else if(gen&&py>=cy-15&&py<cy+15){
            if(!ask&&px>=w-121&&px<w-11){request17=slot;shown17=gen;}
            else if(ask&&px>=w-107)request17=-1;
            else if(ask&&px>=w-224&&px<w-114){
                request17=-1;
                int ok=restore_point17(slot,shown17);
                if(ok<1)gui_notify14(ok==-1?"Cannot make safety backup. Check free space.":ok==-2?"Disk write error. Preserve the safety backup.":"Restore refused. Use Refresh and check disk.",0);
            }
            return;
        }
    }
    if(draw&&hint){
        gui_text14(x+4,y+bottom-50,checkpoint_failed17()?"Snapshot failed. Check free space.":"The last three disk saves rotate here.",checkpoint_failed17()?AMBER:MUTE,SC_BG);
        gui_text14(x+4,y+bottom-30,wide?"Restoring backs up the current disk, then restarts Solo.":"Restore creates a 72 MiB safety backup.",ICE,SC_BG);
    }
}
