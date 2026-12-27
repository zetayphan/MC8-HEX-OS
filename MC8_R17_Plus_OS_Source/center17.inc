#include "net13.h"
extern uint64_t net_metric17(unsigned);

/* The log remains a chronological ring. Search only builds a view into
   that ring. Screen, text report and export use the same criteria. */
static struct {
    char query[33];
    unsigned length,editing,warnings;
} filter19;
static int log_key19(unsigned scan,unsigned mods,char ch){
    if((mods&6)==2&&scan==0x21){filter19.editing=1;return 1;}
    if(!filter19.editing)return 0;
    if(scan==1){filter19.editing=0;filter19.length=0;}
    else if(scan==0x1c){filter19.editing=0;return 1;}
    else if((mods&6)==2&&scan==0x16)filter19.length=0;
    else if(mods&6)return 0;
    else if(scan==14){if(filter19.length)filter19.length--;}
    else if(ch>=32&&ch<=126){
        if(filter19.length<sizeof filter19.query-1)filter19.query[filter19.length++]=ch;
    }else return 0;
    filter19.query[filter19.length]=0;log_page17=0;return 1;
}
static int log_match19(const struct log17 *e){
    if(filter19.warnings&&e->ok)return 0;
    return !filter19.length||quick_has16(e->text,filter19.query,filter19.length);
}
static void logs_text17(void){
    for(unsigned i=log_count17;i;i--){
        const struct log17 *e=log_at17(i-1);
        if(r17_extra()&&!log_match19(e))continue;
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
#include "timeline18.inc"
static void sc_extended17(int tab,int x,int y,int w,int h,int px,int py){
    if(r17_extra()&&tab==11&&versionSlot18>=0){history_panel18(x,y,w,h,px,py);return;}
    int draw=px<0,wide=w>=630,room=h>=315;
    static const char *const titles[]={"Network","System log","Storage","Recovery"};
    static const char *const short17[]={"Virtual network adapter","Current session","Guest storage and file slots","Restore points after Save disk"};
    static const char *const actions[][3]={{"Connect","Disconnect","Browser"},{"Previous","Next","Clear log"},{"Files","Recovery","Save disk"},{"Refresh","Storage","Save disk"}};
    int i=tab-8,bottom=h-34,body=room?63:34,span=bottom-body-9;
    unsigned matches[64],count=0;
    if(tab==9&&r17_extra()){
        body=72;span=bottom-body-9;
        for(unsigned n=0;n<log_count17;n++)if(log_match19(log_at17(n)))matches[count++]=n;
    }
    int rows=span/27;if(rows<1)rows=1;
    int total=tab==9&&r17_extra()?count:log_count17;
    int pages=total?1+(total-1)/rows:1;
    if(log_page17>=pages)log_page17=pages-1;
    if(draw){
        text(x+1,y+5,titles[i],2,PAPER);
        if(room&&(tab!=9||!r17_extra()))gui_text14(x+1,y+31,short17[i],MUTE,SC_BG);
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
            filter19.editing=0;
            if(j==2){log_count17=log_head17=log_page17=0;filter19=(typeof(filter19)){0};}
            else log_page17=clamp(log_page17+(j?1:-1),0,pages-1);
        }else if(j==2)gui_disk14();
        else if(tab==10){if(j==0)system_center15(1);else system_center15(11);}
        else if(!j){scan_points17();gui_notify14("Checked saved restore points.",1);}
        else system_center15(10);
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
            if(rh>=105)gui_text14(x+14,yy+78,"Attach an MC-8 X7 disk as IDE primary master.",PAPER,SC_CARD);
            if(rh>=130)gui_text14(x+14,yy+100,"The ISO is read-only. A separate disk keeps changes.",PAPER,SC_CARD);
            if(rh>=155)gui_text14(x+14,yy+125,"F12 shows saved X7 generations.",ICE,SC_CARD);
            if(rh>=184)gui_text14(x+14,yy+153,"Choose Save disk to keep guest changes.",MINT,SC_CARD);
        }
        return;
    }
    if(tab==9&&r17_extra()){
        int search=w-207;
        if(draw){
            rect(x,y+34,search,30,SC_CARD);
            rect(x,y+62,search,2,filter19.editing?MINT:SC_ALT);
            int max=(search-29)/8;
            int off=(int)filter19.length>max?(int)filter19.length-max:0;
            if(filter19.length||filter19.editing){
                gui_text14(x+10,y+42,filter19.query+off,PAPER,SC_CARD);
                if(filter19.editing)rect(x+11+8*(filter19.length-off),y+40,2,18,MINT);
            }else quick_clip16(x+10,y+42,"Search events   /   Ctrl+F",max,MUTE,SC_CARD);
            gui_button14(x+search+5,y+34,91,30,"Warnings",filter19.warnings?BASE:PAPER,filter19.warnings?AMBER:SC_ALT);
            gui_button14(x+search+100,y+34,63,30,"Reset",ICE,SC_ALT);
            sc_num15(x+w-33,y+42,count,MINT,SC_BG);
        }else if(py>=34&&py<64){
            filter19.editing=px<search;
            if(hit18(px,py,search+5,34,91,30))filter19.warnings^=1;
            if(hit18(px,py,search+100,34,63,30))filter19=(typeof(filter19)){0};
            log_page17=0;return;
        }
        if(w>=610&&draw)gui_button14(x+215,y,149,27,(filter19.length||filter19.warnings)?"Export matches":"Export log",ICE,SC_HI);
        else if(w>=610&&hit18(px,py,215,0,149,27)){
            filter19.editing=0;
            if(!count){gui_notify14("No matching entries to export.",0);return;}
            char name[40]="log-",data[8192];unsigned n=0;
            unsigned k=1;for(;k<10000;k++){
                int p=4+quick_num16(name+4,k);name[p++]='.';name[p++]='t';name[p++]='x';name[p++]='t';name[p]=0;
                if(ram_index(name)<0&&!m11_draft16(name))break;
            }
            for(unsigned i=count;i;i--){
                const struct log17 *e=log_at17(matches[i-1]);n+=quick_num16(data+n,e->time);data[n++]='s';data[n++]=' ';
                for(unsigned j=0;e->text[j];j++)data[n++]=e->text[j];
                data[n++]='\n';
            }
            if(k>=10000||!ram_binary(name,(void*)data,n)){gui_notify14("Check storage and file names.",0);return;}
            ramfiles[ram_index(name)].binary=0;system_center15(1);files_reveal17(name);return;
        }
        if(!draw)return;
        if(!count)gui_text14(x+12,y+body+8,log_count17?"No matches. Try Reset.":"No session events yet.",MUTE,SC_BG);
        for(int j=0;j<rows;j++){
            unsigned idx=j+rows*log_page17;if(idx>=count)break;
            struct log17 *e=log_at17(matches[idx]);
            int top=y+body+j*27;unsigned bg=j%2?SC_CARD:SC_ALT;
            rect(x,top,w-4,25,bg);rect(x,top,3,25,e->ok?MINT:AMBER);
            sc_num15(x+12,top+5,e->time,ICE,bg);
            gui_text14(x+80,top+5,"s",MUTE,bg);
            quick_clip16(x+106,top+5,e->text,(w-122)/8,PAPER,bg);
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
                        if(gen==diskgen&&w>720&&(!r17_extra()||w>766))gui_text14(x+408,y+cy-7,"Current save",MUTE,bg);
                    }
                    if(r17_extra())gui_button14(x+w-242,y+cy-15,110,30,"Compare",ICE,SC_ALT);
                    gui_button14(x+w-121,y+cy-15,110,30,"Restore",MINT,SC_HI);
                }
            }
        }else if(gen&&py>=cy-15&&py<cy+15){
            if(!ask&&px>=w-121&&px<w-11){request17=slot;shown17=gen;}
            else if(!ask&&r17_extra()&&px>=w-242&&px<w-132){
                versionSlot18=slot;versionGen18=gen;versionCount18=versions18(slot,gen);
                versionPage18=0;request17=-1;
            }
            else if(ask&&px>=w-107)request17=-1;
            else if(ask&&px>=w-224&&px<w-114){
                request17=-1;
                int ok=restore_point17(slot,shown17);
                if(ok<1)gui_notify14(ok==-1?"Could not verify the latest disk save.":ok==-2?"Write failed. The previous slot was kept.":"Restore refused. Use Refresh and check disk.",0);
            }
            return;
        }
    }
    if(draw&&hint){
        gui_text14(x+4,y+bottom-50,checkpoint_failed17()?"Snapshot too large. Saved disk is intact.":"Three session points. Two generations on X7 disk.",checkpoint_failed17()?AMBER:MUTE,SC_BG);
        gui_text14(x+4,y+bottom-30,r17_extra()?"Compare copies files. Restore restarts the VM.":wide?"Restore keeps the latest disk slot and restarts the VM.":"Restore preserves the latest disk slot.",ICE,SC_BG);
    }
}
