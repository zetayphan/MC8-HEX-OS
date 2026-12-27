/* Explicit desktop controls. Host transfer rights last only until restart.
   Each disk workspace has its own guest files, PIN records and checkpoints. */
extern unsigned vm_policy19(unsigned),vm_disk19(unsigned);
extern int vm_switch19(unsigned);
static void security19(int x,int y,int w,int h,int px,int py){
    if(expand18(x,y,w,h,px,py))return;
    char path[64];
    int pin=pin_record(pin_current(),path)>=0;
    unsigned currentId=vm_disk19(5),flags=vm_policy19(99);
    const char *names[]={"Personal","Workshop","Vault"};
    const char *info[]={"Standard X8 disk","Separate X8 disk","Windows DPAPI"};
    const char *rights[]={"AI requests","Guest network","Clipboard","File transfers"};
    const char *denied[]={"AI requests blocked","Guest network paused","Host clipboard blocked","Windows file transfers blocked"};
    const char *allowed[]={"AI requests enabled","Guest network enabled","Host clipboard enabled","Windows file transfers enabled"};
    int draw=px<0,step=w/3,row=40,span=clamp((h-236)/2,50,84),controls=row+span+34;
    extern const char *vm_user19(unsigned);
    if(accountsOpen19){
        int card=w/3,dy=(h-121)/4;
        if(draw){
            text(x,y+6,"Local accounts",2,PAPER);
            gui_text14(x,y+42,"Select an account to restart Solo with its own disk and recovery history.",MUTE,SC_BG);
            gui_button14(x+w-305,y,148,30,"New account",MINT,SC_HI);
            gui_button14(x+w-150,y,145,30,"Back",ICE,SC_ALT);
            gui_text14(x,y+h-47,"Save before switching. Guest PINs are optional. Only Vault uses encryption.",MUTE,SC_BG);
            gui_text14(x,y+h-25,"These accounts share your Windows sign-in. Names are visible to other users.",MUTE,SC_BG);
        }else if(py<31){
            if(px>=w-150)accountsOpen19=0;
            else if(px>=w-305)gui_event14(120);
            dirty=1;return;
        }
        for(int i=0;i<11;i++){
            int l=card*(i%3),t=69+dy*(i/3),on=currentId==(unsigned)i;
            const char *name=vm_user19(i);
            if(draw){
                unsigned bg=on?SC_HI:SC_CARD;
                rect(x+l,y+t,card-7,dy-6,bg);
                gui_text14(x+l+12,y+t+8,*name?name:"Available",*name?PAPER:MUTE,bg);
                if(*name)gui_text14(x+l+12,y+t+dy-26,on?"Active":i==2?"Open Vault":"Switch",on?MINT:ICE,bg);
            }else if(hit18(px,py,l,t,card-7,dy-6)){
                if(!*name)gui_event14(120);
                else if(!on&&!vm_switch19(i))gui_notify14("Unable to select account. Check access.",0);
                return;
            }
        }
        return;
    }
    if(draw){
        text(x,y+6,"Security Center",2,PAPER);
        gui_button14(x+w-421,y,125,29,"Accounts",MINT,SC_HI);
        if(currentId>2&&w>754)gui_text14(x+221,y+7,vm_user19(currentId),MINT,SC_BG);
        gui_button14(x+w-289,y,144,29,"Diagnostics",ICE,SC_ALT);
        gui_button14(x+w-139,y,133,29,"Save disk",MINT,SC_HI);
    }else if(py<29){
        if(px>=w-139)gui_disk14();
        else if(px>=w-289){securityOpen19=0;dirty=1;}
        else if(px>=w-421){accountsOpen19=1;dirty=1;}
        return;
    }
    for(int i=0;i<3;i++){
        int l=step*i,on=i==(int)currentId;
        unsigned bg=on?SC_HI:SC_CARD;
        if(draw){
            rect(x+l,y+row,step-6,span,bg);rect(x+l,y+row,3,span,on?MINT:ICE);
            gui_text14(x+l+13,y+row+9,names[i],on?MINT:PAPER,bg);
            gui_text14(x+l+step-82,y+row+9,on?"Active":"Switch",on?MINT:ICE,bg);
            gui_text14(x+l+13,y+row+span-22,info[i],MUTE,bg);
        }else if(hit18(px,py,l,row,step-6,span)){
            if(!on&&!vm_switch19(i))gui_notify14("Cannot switch disks. Check permissions and storage.",0);
            return;
        }
    }
    if(draw)gui_text14(x,y+controls-23,"Session permissions    /    Select a card to allow or block access",MUTE,SC_BG);
    for(int i=0;i<4;i++){
        int l=i*w/4,width=w/4-6,off=flags&(1u<<i);
        if(draw){
            rect(x+l,y+controls,width,span,SC_ALT);
            gui_text14(x+l+12,y+controls+9,rights[i],PAPER,SC_ALT);
            gui_text14(x+l+12,y+controls+span-22,off?"Blocked":"Allowed",off?AMBER:MINT,SC_ALT);
            rect(x+l+width-40,y+controls+span-20,27,11,off?0x795238:0x236452);
            rect(x+l+width-(off?39:24),y+controls+span-19,10,9,off?AMBER:MINT);
        }else if(hit18(px,py,l,controls,width,span)){
            unsigned mask=vm_policy19(i);
            if(i==1&&(mask&2))net13_stop();
            event17(off?allowed[i]:denied[i],1);dirty=1;return;
        }
    }
    if(draw){
        int t=controls+span+12;
        const char *titles[]={"Installed apps","Report writers","M14 readers","Disk readers"};
        for(int i=0;i<4;i++){
            int l=i*w/4;
            gui_text14(x+l+3,y+t,titles[i],MUTE,SC_BG);
            sc_num15(x+l+3,y+t+19,app_stats19(i),ICE,SC_BG);
        }
        int r=t+46;
        if(r+25<h-44){
            rect(x,y+r,w-6,27,SC_CARD);
            gui_text14(x+8,y+r+7,"Frames sent",MUTE,SC_CARD);sc_num15(x+111,y+r+7,net_metric17(1),ICE,SC_CARD);
            gui_text14(x+step+8,y+r+7,"Received",MUTE,SC_CARD);sc_num15(x+step+93,y+r+7,net_metric17(2),MINT,SC_CARD);
            gui_text14(x+step*2+8,y+r+7,"Invalid apps",MUTE,SC_CARD);sc_num15(x+step*2+122,y+r+7,app_stats19(4),AMBER,SC_CARD);
        }
        if(r+54<h-44)gui_text14(x+3,y+r+38,currentId==2?"Vault protects disk contents and snapshots for your Windows account.":"Save before switching. Only Vault encrypts disk contents and snapshots.",MUTE,SC_BG);
        if(r+78<h-44)gui_text14(x+3,y+r+61,"A PIN locks the guest screen. Exported files remain outside Vault.",MUTE,SC_BG);
    }
    const char *actions[]={"Lock now",pin?"Remove PIN":"Set PIN","Verify","App Center","Recovery"};
    for(int i=0;i<5;i++){
        int l=i*w/5;
        if(draw)gui_button14(x+l,y+h-35,w/5-6,34,actions[i],i==2?BASE:PAPER,i==2?MINT:SC_ALT);
        else if(hit18(px,py,l,h-35,w/5-6,34)){
            if(i==0)wm_lock();
            if(i==1)wm_pin_profile(pin?REMOVE:ENROLL,pin_current());
            if(i==2){
                extern int app_guard_check19(void);
                int maps=app_guard_check19(),bad=app_stats19(4);
                int ok=diskgen&&diskread(diskslot)&&((unsigned)diskbuf[4]|(unsigned)diskbuf[5]<<8|(unsigned)diskbuf[6]<<16|(unsigned)diskbuf[7]<<24)==diskgen;
                const char *msg=!maps?"App memory map check failed.":bad?"Invalid installed packages. Review App Center.":
                    !diskgen?"App checks passed. Save disk to verify a commit.":!ok?"Save verification failed. Check Recovery.":
                    vm_disk19(4)?"Current save verified. Another slot needs attention.":"Verified current save, app packages and memory maps.";
                gui_notify14(msg,maps&&!bad&&(!diskgen||ok)&&!vm_disk19(4));
            }
            if(i==3)go_store18();
            if(i==4)system_center15(11);
            dirty=1;return;
        }
    }
}
