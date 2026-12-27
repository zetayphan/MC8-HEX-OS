/* VXi11 session viewer. Handles only clicks inside this panel. Sending a
   question always goes through ai_command, including from the quick picks. */
static int vx_inside15(int x,int y,int l,int t,int w,int h){
    return x>=l&&x<l+w&&y>=t&&y<t+h;
}
static void vx_center15(int x,int y,int width,const char *s,unsigned fg,unsigned bg){
    int len=console_len14(s);
    if(8*len<=width)gui_text14(x+(width-8*len)/2,y,s,fg,bg);
}
/* Break text at words when possible, but preserve long numeric output.
   A null paint flag performs the identical pass for pagination. */
static int vx_lines15(int x,int y,int cols,const char *s,int first,int limit,int paint,unsigned fg,unsigned bg){
    int lines=0;
    while(*s){
        int n=0,last=-1;
        while(s[n]&&s[n]!='\n'&&n<cols){if(s[n]==' ')last=n;n++;}
        if(s[n]&&s[n]!='\n'&&s[n]!=' '&&last>0)n=last;
        if(paint&&lines>=first&&lines<first+limit){
            char buf[161];int j=0;
            for(;j<n;j++)buf[j]=s[j];
            buf[j]=0;
            gui_text14(x,y+(lines-first)*18,buf,fg,bg);
        }
        s+=n;
        if(*s=='\n')s++;
        else while(*s==' ')s++;
        lines++;
    }
    return lines;
}
static void vx_preview15(int x,int y,const char *s,int cols,unsigned color,unsigned bg){
    char buf[161];int i=0;
    while(i<cols&&s[i]&&s[i]!='\n'){buf[i]=s[i];i++;}
    if(s[i]&&i>=3){buf[i-3]='.';buf[i-2]='.';buf[i-1]='.';}
    buf[i]=0;
    gui_text14(x,y,buf,color,bg);
}
/* The classifier returns a label number. No input string, model output or
   file name is ever dispatched as a command. Only a separate click may
   accept the current, visible proposal. Stored chats contain no actions. */
static void vx_go18(unsigned offer){
    static const unsigned ops[]={D_HOME,D_FILES,D_NOTES,D_PAINT,D_PICTURES,D_BROWSER,D_CALC,
        D_CALENDAR,D_AUDIO,D_SETTINGS,D_QUANTUM,D_RESEARCH,D_STUDIO,D_TERM,D_LAB,D_NEXUS,
        D_WORLD,D_APPS,D_QUICK,D_NEW};
    static const unsigned tabs[]={0,2,3,4,5,6,7,8,9,10,11};
    if(!offer)return;
    --offer;
    if(offer<sizeof ops/sizeof *ops){gui_event14(ops[offer]);return;}
    offer-=sizeof ops/sizeof *ops;
    if(offer<sizeof tabs/sizeof *tabs){
        if(tabs[offer]==6||tabs[offer]==7)r17_setextra(1);
        system_center15(tabs[offer]);
    }
}
static void vx_launch17(unsigned offer){
    if(!offer||offer!=vxi_offer17())return;
    unsigned steps[4]={0};
    if(offer==VX_CONFIRM_PLAN18){for(int i=0;i<4;i++)steps[i]=vxi_plan18(i);}
    else steps[0]=offer;
    vxi_cancel17();
    for(int i=0;i<4&&steps[i];i++)vx_go18(steps[i]);
}
static int vx_sheet17;
static int vx_history_id17;
#include "vxiform18.inc"
static unsigned vx_shelf17(int x,int y,int w,int h,int px,int py,int age,int count){
    static const char *const tags[]={"Generate ASM","Debug F7","Pin Q&A","Save chat","Resume"};
    int paint=px<0,offer=age==0?vxi_offer17():0;
    int strip=h>=285?50:36;
    if(h<295&&!offer&&!vx_sheet17)return strip;
    if(vx_sheet17){
        int l=w-202;
        if(paint){
            if(vx_sheet17==1){
                gui_text14(x+16,y+strip+8,w>=640?"Save chat in plain text on the guest drive?":"Save unencrypted?",AMBER,0x10192c);
            }else{
                gui_button14(x+12,y+strip,66,30,"Older",ICE,0x293654);
                gui_button14(x+83,y+strip,66,30,"Latest",ICE,0x293654);
                gui_text14(x+160,y+strip+8,"#",MUTE,0x10192c);
                number(x+172,y+strip+11,vx_history_id17,1,MINT);
                if(w>=645)gui_text14(x+233,y+strip+8,count?"Replace current session?":"Resume saved chat?",AMBER,0x10192c);
            }
        }else if(vx_sheet17==2&&py>=strip&&py<strip+30&&px>=12&&px<149){
            int a=vxi_archive17(px<80?vx_history_id17:0);
            if(a)vx_history_id17=a;else gui_notify14("No older chat found.",0);
        }
        for(int j=0;j<2;j++){
            int left=l+j*95;
            if(paint)gui_button14(x+left,y+strip,90,30,j?"Cancel":vx_sheet17==1?"Save":count?"Replace":"Load",j?PAPER:MINT,j?0x293654:0x174244);
            else if(vx_inside15(px,py,left,strip,90,30)){
                int op=vx_sheet17;
                vx_sheet17=0;
                if(!j&&op==1){
                    if(vxi_store17())gui_notify14("Chat archived in RAM. Select Save disk to keep it.",1);
                    else gui_notify14("Unable to save chat. Check free file records.",0);
                }else if(!j){
                    int ok=vxi_resume17(vx_history_id17);
                    gui_notify14(ok?"Saved chat loaded.":"Cannot read archive. Session unchanged.",ok);
                }
            }
        }
        return strip+40;
    }
    if(offer){
        if(paint){
            gui_button14(x+12,y+strip,126,30,offer==VX_CONFIRM_PROVIDER17?"Send prompt":offer==VX_CONFIRM_PLAN18?"Confirm plan":offer==VX_CONFIRM_CODE19?"Create ASM":offer==VX_CONFIRM_PIN19?"Pin text":offer==VX_CONFIRM_FORGET19?"Clear pins":"Confirm open",0x082733,MINT);
            gui_button14(x+144,y+strip,96,30,"Cancel",PAPER,0x303956);
            if(w>592)gui_text14(x+258,y+strip+8,"Waiting for your choice",MUTE,0x10192c);
        }else if(vx_inside15(px,py,12,strip,126,30)){
            if(offer==VX_CONFIRM_PROVIDER17)vxi_send17();
            else if(offer>=VX_CONFIRM_CODE19){
                int status=vxi_confirm19();
                if(status==2){
                    system_center15(6);
                    gui_notify14("Created an ASM draft. Choose Step or Run when ready.",1);
                }else if(!status)gui_notify14("No change. Check available storage and try again.",0);
            }else vx_launch17(offer);
        }
        else if(vx_inside15(px,py,144,strip,96,30))vxi_cancel17();
        return strip+40;
    }
    for(int i=0;i<5;i++){
        int l=12+(w-18)*i/5,bw=12+(w-18)*(i+1)/5-l-6;
        int ok=(i!=3||count>0)&&(i!=2||(count>0&&!vxi_offer17()));
        if(paint)gui_button14(x+l,y+strip,bw,30,tags[i],!ok?MUTE:i>=3?MINT:0xc5b5ff,
                               !ok?0x162338:i>=3?0x174244:0x323459);
        else if(ok&&vx_inside15(px,py,l,strip,bw,30)){
            if(i<2)ai_command(i?"ask debug workbench":"ask generate asm");
            else if(i==2){if(!vxi_pin19(age))gui_notify14("Wait for the reply before pinning.",0);}
            else if(i==3)vx_sheet17=1;
            else{
                vx_history_id17=vxi_archive17(0);
                if(vx_history_id17)vx_sheet17=2;
                else gui_notify14("No saved chat. Ask a question and choose Save chat.",0);
            }
        }
    }
    return strip+40;
}
static void vxi_panel15(int x,int y,int w,int h,int px,int py){
    static const char *const picks[]={"Workspace","Recall","Analyze M14","Plan trial","Forget pins"};
    static const char *const ask[]={"ask workspace context","ask recall",
        "ask Analyze M14","ask plan experiment","ask forget pins"};
    static const char *const nav[]={"Older","Newer","Clear"};
    static unsigned age;
    static int page;
    static const struct vxi_turn15 *last,*saved_turn;
    static unsigned revision;
    static char saved[MC_NAME+48];
    static uint64_t saved_until;
    int paint=px<0;
    const unsigned bg=0x10192c,card=0x192841,button=0x243956,lilac=0xc5b5ff;
    if(w<430||h<236){
        if(paint&&w>156&&h>26)vx_center15(x,y+h/2-7,w,"Expand for VXi11",MUTE,bg);
        return;
    }
    if(vxform18.mode){vx_form18(x,y,w,h,px,py);return;}
    int strip=h>=285?50:36,large=h>=395;
    unsigned count=vxi_count15();
    if(last!=vxi_turn15(0)||(count&&age>=count)||revision!=vxi_revision17()){
        vx_sheet17=0;revision=vxi_revision17();
        age=0;page=0;last=vxi_turn15(0);saved_turn=0;
    }
    const struct vxi_turn15 *turn=vxi_turn15(age);
    if(paint){
        rect(x,y,w,h,bg);
        text(x+16,y+strip/2-7,"VXi11",2,lilac);
        if(w>=530)gui_button14(x+95,y+strip/2-13,107,26,"Providers",ICE,button);
        if(w>=650)gui_button14(x+208,y+strip/2-13,127,26,"Search chats",lilac,button);
        if(w>=815){
            const char *ans=vxi_ans16();
            if(*ans){
                gui_text14(x+348,y+strip/2-7,"ans =",lilac,bg);
                vx_preview15(x+396,y+strip/2-7,ans,clamp((w-705)/8,1,32),MINT,bg);
            }else gui_text14(x+348,y+strip/2-7,"On-device Ask",MUTE,bg);
        }
        if(count&&w>=638){
            number(x+w-289,y+strip/2-4,count-age,1,PAPER);
            text(x+w-270,y+strip/2-4,"/",1,MUTE);
            number(x+w-258,y+strip/2-4,count,1,MUTE);
        }
    }
    if(!paint&&w>=530&&vx_inside15(px,py,95,strip/2-13,107,26)){vx_open18(1);return;}
    if(!paint&&w>=650&&vx_inside15(px,py,208,strip/2-13,127,26)){vx_open18(2);return;}
    for(int i=0;i<3;i++){
        int l=w-228+74*i,t=strip/2-13;
        int enabled=i==0?age+1<count:i==1?age!=0:count!=0;
        if(paint)gui_button14(x+l,y+t,68,26,nav[i],enabled?(i==2?AMBER:PAPER):MUTE,enabled?button:0x162338);
        else if(enabled&&vx_inside15(px,py,l,t,68,26)){
            vx_sheet17=0;
            if(i==0)age++;else if(i==1)age--;else{vxi_clear15();age=0;last=saved_turn=0;}
            page=0;dashboard();return;
        }
    }
    strip=vx_shelf17(x,y,w,h,px,py,age,count);
    if(!paint&&(py<strip||vx_sheet17))return;
    for(int i=0;i<5;i++){
        int l=12+(w-18)*i/5,bw=12+(w-18)*(i+1)/5-l-6;
        if(paint)gui_button14(x+l,y+h-84,bw,28,picks[i],ICE,button);
        else if(vx_inside15(px,py,l,h-84,bw,28)){
            ai_command(ask[i]);age=0;page=0;dashboard();return;
        }
    }
    /* Keep Ask centered. The other controls inspect the current M14
       snapshot or save the displayed exchange, including an older turn. */
    int side=(w-36)/4,right=w-side-12;
    if(paint){
        gui_button14(x+12,y+h-48,side,36,w<490?"Changes":"M14 changes",lilac,0x323459);
        gui_button14(x+18+side,y+h-48,w-36-2*side,36,"+   Ask VXi11",0x0c2430,MINT);
        gui_button14(x+right,y+h-48,side,36,"Save Q&A",turn?MINT:MUTE,turn?0x174244:0x162338);
    }else if(vx_inside15(px,py,12,h-48,side,36)){
        ai_command("ask What changed in M14 since the snapshot?");
        age=0;page=0;dashboard();return;
    }else if(vx_inside15(px,py,18+side,h-48,w-36-2*side,36)){
        gui_event14(D_ASK);return;
    }else if(turn&&vx_inside15(px,py,right,h-48,side,36)){
        const char *path=vxi_save16(age);
        if(path){
            int n=0;
            const char *tip=" in RAM. Choose Save disk to keep it.";
            while(*path)saved[n++]=*path++;
            while(*tip)saved[n++]=*tip++;
            saved[n]=0;
            saved_turn=turn;saved_until=timer_ticks+400;
        }else gui_notify14("Could not save. Check free file records.",0);
        return;
    }
    int top=y+strip,bh=h-94-strip,bw=w-24;
    if(paint)rect(x+12,top,bw,bh,card);
    if(!turn){
        if(!paint)return;
        int mid=top+bh/2;
        if(bh>=166){
            /* Concentric diamond formed by offset pairs of guest pixels. */
            for(int j=-4;j<=4;j++){
                int a=4-(j<0?-j:j);
                rect(x+w/2-3-6*a,mid-44+j*6,5,5,lilac);
                rect(x+w/2-3+6*a,mid-44+j*6,5,5,MINT);
            }
            rect(x+w/2-5,mid-46,9,9,ICE);
        }
        int ty=mid+(bh>=166?-3:-19);
        text(x+(w-22*12)/2,ty,"What would you like to",2,PAPER);
        text(x+(w-6*12)/2,ty+20,"check?",2,PAPER);
        if(bh>=118)vx_center15(x+12,ty+48,bw,"Ask a question or start a trial with Generate ASM.",MUTE,card);
        if(bh>=296&&w>642){
            vx_center15(x+12,ty+82,bw,"Try Remember test run, Open Studio then M14 or Review tab 1",ICE,card);
            vx_center15(x+12,ty+106,bw,"Pins stay in your guest files. They are never sent automatically.",MUTE,card);
        }
        if(large)vx_center15(x+12,top+bh-30,bw,
            w>600?"Providers opens optional Ollama, OpenAI and Hugging Face settings.":"Try 7*(3+2), then ans*2.",lilac,card);
        return;
    }
    int cols=clamp((bw-34)/8,1,160);
    int lines=vx_lines15(0,0,cols,turn->question,0,0,0,0,0);
    int answers=vx_lines15(0,0,cols,turn->answer,0,0,0,0,0);
    /* Show both the question and source on each page. In compact windows,
       page the question and full answer as one stream with a fixed source. */
    int available=(bh-34)/18;
    int spacious=available>=lines+4;
    int per=spacious?available-lines-3:available;
    if(per<1)per=1;
    int total=spacious?answers:answers+lines;
    int pages=(total+per-1)/per;
    if(page>=pages)page=0;
    if(paint){
        rect(x+12,top,3,bh,lilac);
        int just_saved=saved_turn==turn&&timer_ticks<saved_until;
        if(just_saved&&w<730){
            int limit=(w-(pages>1?166:52))/8;
            vx_preview15(x+28,top+7,saved,limit,MINT,card);
        }else{
            gui_text14(x+28,top+7,turn->source,lilac,card);
            if(just_saved)gui_text14(x+179,top+7,saved,MINT,card);
            else if(w>=570&&age==0&&*vxi_ans16()&&str_eq(turn->source,"Calculator"))
                gui_text14(x+158,top+7,"Try ans*2 to use this result",MUTE,card);
        }
    }
    if(pages>1){
        for(int i=0;i<2;i++){
            int l=w-130+58*i,enabled=i?page+1<pages:page>0;
            if(paint)gui_button14(x+l,top+3,52,22,i?"More":"Back",enabled?MINT:MUTE,button);
            else if(enabled&&vx_inside15(px,py,l,strip+3,52,22)){
                page+=i?1:-1;dashboard();return;
            }
        }
    }
    /* Use extra space for selectable earlier turns. Keep pagination for
       a long reply independent of the scroll position in session history. */
    if(spacious&&pages==1&&age+1<count){
        int row=strip+90+18*(lines+answers);
        if(row+78<=strip+bh){
            if(paint)gui_text14(x+28,y+row,"EARLIER QUESTIONS",MUTE,card);
            row+=22;
            for(unsigned i=age+1;i<count&&row+56<=strip+bh;i++,row+=56){
                const struct vxi_turn15 *previous=vxi_turn15(i);
                if(!paint&&vx_inside15(px,py,24,row,w-48,50)){
                    age=i;page=0;dashboard();return;
                }
                if(!paint)continue;
                rect(x+24,y+row,w-48,50,bg);
                int n=clamp((w-104)/8,1,160);
                vx_preview15(x+36,y+row+7,previous->question,n,ICE,bg);
                vx_preview15(x+36,y+row+27,previous->answer,n,MUTE,bg);
                gui_text14(x+w-46,y+row+18,">",lilac,bg);
            }
        }
    }
    if(!paint)return;
    int first=page*per;
    if(spacious){
        gui_text14(x+28,top+34,"YOU",MUTE,card);
        vx_lines15(x+28,top+54,cols,turn->question,0,lines,1,ICE,card);
        int a=top+54+18*lines;
        rect(x+28,a+4,bw-32,1,0x385074);
        vx_lines15(x+28,a+20,cols,turn->answer,first,per,1,PAPER,card);
    }else{
        vx_lines15(x+28,top+29,cols,turn->question,first,per,1,ICE,card);
        vx_lines15(x+28,top+29,cols,turn->answer,first-lines,per,1,PAPER,card);
    }
}
