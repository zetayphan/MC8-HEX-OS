#include "net13.h"
extern uint64_t net_metric17(unsigned);
extern void vm_backup(void);
extern unsigned vm_disk19(unsigned);
extern int vm_grow19(void);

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
        if(!log_match19(e))continue;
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
/* The RTL8139 guest adapter accounts for frames independently of optional
   host providers. Sample the cumulative counters at most once per second. */
#define NET_BARS19 40
static struct {
    uint64_t time,previous[2],bars[NET_BARS19][2];
    unsigned ready,head,count;
} traffic19;
static void traffic_tick19(void){
    uint64_t now=timer_ticks,elapsed=now-traffic19.time;
    if(traffic19.ready&&elapsed<100)return;
    for(unsigned i=0;i<2;i++){
        uint64_t v=net_metric17(i+1),last=traffic19.previous[i];
        if(traffic19.ready){
            uint64_t delta=v<last?v:v-last;
            traffic19.bars[traffic19.head][i]=(delta*100+elapsed/2)/elapsed;
        }
        traffic19.previous[i]=v;
    }
    if(traffic19.ready){
        traffic19.head=(traffic19.head+1)%NET_BARS19;
        if(traffic19.count<NET_BARS19)traffic19.count++;
    }
    traffic19.ready=1;traffic19.time=now;
}
static void traffic_chart19(int x,int y,int w,int h){
    traffic_tick19();
    uint64_t peak=1;
    unsigned n=traffic19.count,last=(traffic19.head+NET_BARS19-1)%NET_BARS19;
    for(unsigned j=0;j<n;j++)for(unsigned k=0;k<2;k++)
        if(traffic19.bars[j][k]>peak)peak=traffic19.bars[j][k];
    gui_text14(x,y,"Frames / s",MUTE,SC_CARD);
    gui_text14(x+107,y,"TX",ICE,SC_CARD);
    sc_num15(x+133,y,traffic19.bars[last][0],ICE,SC_CARD);
    gui_text14(x+222,y,"RX",MINT,SC_CARD);
    sc_num15(x+248,y,traffic19.bars[last][1],MINT,SC_CARD);
    if(w>530)gui_text14(x+w-174,y,"Latest sample right",MUTE,SC_CARD);
    int top=y+24,high=h-25;
    rect(x,top,w,high,0x121f32);
    for(int i=1;i<=3;i++)rect(x,top+high*i/4,w,1,0x243a52);
    for(unsigned j=0;j<n;j++){
        unsigned idx=(traffic19.head+NET_BARS19-n+j)%NET_BARS19;
        int col=j+NET_BARS19-n,l=w*col/NET_BARS19,r=w*(col+1)/NET_BARS19;
        for(unsigned k=0;k<2;k++){
            uint64_t val=traffic19.bars[idx][k];
            if(!val)continue;
            int len=1+val*(high-1)/peak;
            int width=(r-l-2)/2;
            rect(x+l+1+k*width,top+high-len,width-1,len,k?MINT:ICE);
        }
    }
    if(!traffic19.bars[last][0]&&!traffic19.bars[last][1]&&high>=26)
        gui_text14(x+8,top+5,n?"Idle":"Sampling",MUTE,0x121f32);
}
#include "timeline18.inc"
static void sc_extended17(int tab,int x,int y,int w,int h,int px,int py){
    if(tab==10&&h>353&&w>540){
        int grow=vm_disk19(0)==256&&diskready;
        int left=w>=670?w-535:124,bw=w>=670?164:w-496;
        if(px<0)gui_button14(x+left,y,bw,28,grow?(bw>=145?"Expand to 320 MiB":"Grow"):(bw>=145?"Capacity fixed":"Fixed"),
            grow?MINT:MUTE,grow?SC_HI:SC_ALT);
        else if(hit18(px,py,left,0,bw,28)){
            if(grow){
                int changed=vm_grow19();
                gui_notify14(changed>0?"X8 expanded to 320 MiB. Both save slots retained.":changed<0?
                    "Expansion cancelled.":"Expansion failed. Check free space.",changed!=0);
            }else gui_notify14(diskready?"The current disk is already at maximum size.":"Check disk access before expanding.",0);
            return;
        }
        if(px<0){
            rect(x+w-363,y,158,28,SC_HI);gui_text14(x+w-355,y+7,"File budget",MINT,SC_HI);
            sc_num15(x+w-244,y+7,quota18(),ICE,SC_HI);
        }else if(hit18(px,py,w-363,0,158,28)){
            unsigned n=(ui18.space+1)%4;
            if(used18()+1>(MC_FILES>>n)){n=0;gui_notify14("Keeping full capacity to protect existing files.",1);}
            ui18.space=n;quota_set18(MC_FILES>>n);keep18();return;
        }
    }
    if(tab==11&&versionSlot18>=0){history_panel18(x,y,w,h,px,py);return;}
    int draw=px<0,wide=w>=630,room=h>=315;
    static const char *const titles[]={"Network","System log","Storage","Recovery"};
    static const char *const short17[]={"Virtual network adapter","Current session","X8 disk and recovery storage","20 rotating save points"};
    static const char *const actions[][3]={{"Connect","Disconnect","Browser"},{"Previous","Next","Clear log"},{"Files","Import","Save disk"},{"Refresh","Backup","Save disk"}};
    int i=tab-8,bottom=h-34,body=room?63:34,span=bottom-body-9;
    unsigned matches[64],count=0;
    if(tab==9){
        body=72;span=bottom-body-9;
        for(unsigned n=0;n<log_count17;n++)if(log_match19(log_at17(n)))matches[count++]=n;
    }
    int rows=span/27;if(rows<1)rows=1;
    int pages=count?1+(count-1)/rows:1;
    if(tab==9&&log_page17>=pages)log_page17=pages-1;
    if(draw){
        text(x+1,y+5,titles[i],2,PAPER);
        if(room&&tab!=9)gui_text14(x+1,y+31,short17[i],MUTE,SC_BG);
        if(tab==8)gui_button14(x+w-162,y,160,26,net_metric17(0)?"Adapter enabled":"Adapter off",net_metric17(0)?MINT:MUTE,SC_HI);
        if(tab==9){
            gui_text14(x+w-180,y+6,"Page",MUTE,SC_BG);
            sc_num15(x+w-132,y+6,log_page17+1,MINT,SC_BG);
            gui_text14(x+w-90,y+6,"of",MUTE,SC_BG);
            sc_num15(x+w-56,y+6,pages,PAPER,SC_BG);
        }
        if(tab==10){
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
        else if(tab==10){if(j==0)system_center15(1);else win_import17();}
        else if(!j){scan_points17();gui_notify14("Checked saved restore points.",1);}
        else vm_backup();
        return;
    }
    if(tab==8||tab==10){
        if(!draw)return;
        unsigned long long measures[3];
        const char *names[3];
        struct sc_snapshot16 s={0};
        if(tab==10)for(unsigned j=0;j<MC_FILES;j++)if(ramfiles[j].used){
            s.files++;s.bytes+=ramfiles[j].length;
        }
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
            int pad=rh>=160?108:rh>=121?59:31;
            if(pad>=59){gui_text14(x+12,yy+32,"Guest IPv4",MUTE,SC_CARD);sc_ip17(x+128,yy+32,net_metric17(5));}
            if(pad>=108){
                gui_text14(x+12,yy+55,"Gateway",MUTE,SC_CARD);sc_ip17(x+128,yy+55,net_metric17(6));
                gui_text14(x+12,yy+78,"DNS server",MUTE,SC_CARD);sc_ip17(x+128,yy+78,net_metric17(7));
            }
            if(rh>=pad+47)traffic_chart19(x+12,yy+pad,w-29,rh-pad-7);
        }else{
            unsigned cap=vm_disk19(0),packed=vm_disk19(1),raw=vm_disk19(2),bad=vm_disk19(4),profile=vm_disk19(5);
            extern const char *vm_user19(unsigned);
            gui_text14(x+14,yy+9,vm_user19(profile),MINT,SC_CARD);
            gui_text14(x+108,yy+9,"X8",ICE,SC_CARD);sc_num15(x+138,yy+9,cap,PAPER,SC_CARD);
            gui_text14(x+170,yy+9,"MiB",MUTE,SC_CARD);
            quick_clip16(x+220,yy+9,!diskready?"Read only":bad?"Damaged slot":"Writable",(w-242)/8,
                         !diskready||bad?AMBER:MINT,SC_CARD);
            if(rh>=46)sc_meter15(x+14,yy+32,w-36,s.files,MC_FILES,ICE);
            if(rh>=74){
                gui_text14(x+14,yy+52,"Save slots   /   bytes",MUTE,SC_CARD);
                if(w>525)gui_text14(x+w/2+8,yy+52,"Last checkpoint this session",MUTE,SC_CARD);
            }
            if(rh>=101){
                gui_text14(x+14,yy+78,"Packed",MUTE,SC_CARD);
                sc_num15(x+86,yy+78,packed,ICE,SC_CARD);
                if(w>525)gui_text14(x+w/2+8,yy+78,checkpoint_failed17()?"Write failed":
                    vm_disk19(3)?"Incremental":"Full or no recent write",checkpoint_failed17()?AMBER:MINT,SC_CARD);
            }
            if(rh>=124){
                gui_text14(x+14,yy+101,"Raw",MUTE,SC_CARD);sc_num15(x+86,yy+101,raw,PAPER,SC_CARD);
                if(w>525)gui_text14(x+w/2+8,yy+101,bad==1?"Slot A failed integrity checks":bad==2?"Slot B failed integrity checks":
                    bad?"Both slots failed integrity checks":"F12   Compare or restore",bad?AMBER:ICE,SC_CARD);
            }
            if(rh>=151){
                gui_text14(x+14,yy+125,"Space saved",MUTE,SC_CARD);
                if(raw>0&&packed<raw){
                    sc_num15(x+130,yy+125,100ull*(raw-packed)/raw,MINT,SC_CARD);
                    gui_text14(x+159,yy+125,"%",MINT,SC_CARD);
                }else gui_text14(x+130,yy+125,raw?"0%":"No saves",MUTE,SC_CARD);
                if(w>525)gui_text14(x+w/2+8,yy+125,profile==2?"Windows account protection":"Standard profile",PAPER,SC_CARD);
            }
            if(rh>=180)quick_clip16(x+14,yy+154,"Use F2 to transfer files. Save disk commits changes to X8.",(w-34)/8,MUTE,SC_CARD);
        }
        return;
    }
    if(tab==9){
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
                if(ram_index(name)<0)break;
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
    int hint=room?47:0;
    int order[20];for(int k=0;k<20;k++)order[k]=k;
    if(draw){
        gui_button14(x+w-164,y,160,29,period18[ui18.interval],MINT,SC_HI);
        gui_button14(x+w-330,y,54,29,"Prev",pointPage18?PAPER:MUTE,SC_ALT);
        gui_button14(x+w-228,y,54,29,"Next",pointPage18<6?PAPER:MUTE,SC_ALT);
        sc_num15(x+w-263,y+7,pointPage18+1,ICE,SC_BG);
        gui_text14(x+w-251,y+7,"/7",MUTE,SC_BG);
    }else if(py<30){
        request17=-1;
        if(px>=w-164)cycle_auto18();
        else if(px>=w-228)pointPage18=clamp(pointPage18+1,0,6);
        else if(px>=w-330&&px<w-276)pointPage18=clamp(pointPage18-1,0,6);
        return;
    }
    for(int j=0;j<20;j++)for(int k=j+1;k<20;k++)if(generation17(order[k])>generation17(order[j])){
        int q=order[k];order[k]=order[j];order[j]=q;
    }
    for(int j=0;j<3;j++){
        if(j+3*pointPage18>=20)break;
        int slot=order[j+3*pointPage18],t=body+j*(span-hint)/3,rh=(span-hint)/3-4,cy=t+rh/2;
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
                        if(gen==diskgen&&w>770)gui_text14(x+408,y+cy-7,"Current save",MUTE,bg);
                    }
                    gui_button14(x+w-246,y+cy-15,116,30,"Compare",ICE,SC_ALT);
                    gui_button14(x+w-121,y+cy-15,110,30,"Restore",MINT,SC_HI);
                }
            }
        }else if(gen&&py>=cy-15&&py<cy+15){
            if(!ask&&px>=w-246&&px<w-130){
                versionSlot18=slot;versionGen18=gen;versionCount18=versions18(slot,gen);versionPage18=0;request17=-1;
            }else if(!ask&&px>=w-121&&px<w-11){request17=slot;shown17=gen;}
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
        gui_text14(x+4,y+bottom-50,checkpoint_failed17()?"Snapshot failed. Check free space.":"Compare opens individual file versions.",checkpoint_failed17()?AMBER:MUTE,SC_BG);
        gui_text14(x+4,y+bottom-30,wide?"Restoring backs up the current disk, then restarts Solo.":"Restore creates a full safety backup.",ICE,SC_BG);
    }
}
