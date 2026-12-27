/* Provider and archive search forms own their buffers. No user-entered
   credential is passed to a normal app command, printed or serialized. */
extern int vm_paste18(char *out,unsigned capacity);
extern int provider_valid18(unsigned service,const char *model);
static struct {
    int mode,field,service;
    char models[3][96],key[385],prompt[VX_PROMPT15+1],query[81],preview[VX_PROMPT15+1];
    unsigned visited,id;
    const char *error;
} vxform18;
static void vx_clear18(char *p,unsigned cap){
    volatile char *s=p;while(cap--)*s++=0;
}
static void vx_close18(void){
    vx_clear18(vxform18.key,sizeof vxform18.key);
    vx_clear18(vxform18.prompt,sizeof vxform18.prompt);
    vxform18.mode=0;vxform18.error=0;vxform18.field=0;vxform18.visited=0;
}
static void vx_search18(unsigned before){
    vxform18.id=vxi_search18(vxform18.query,before,vxform18.preview,sizeof vxform18.preview);
    vxform18.visited=1;
    vxform18.error=vxform18.id?0:before?"No earlier match. Choose Search to start again.":"No saved chat matches this search.";
}
static void vx_open18(int mode){
    vx_close18();
    vxi_cancel17();
    vx_sheet17=0;
    vxform18.mode=mode;
    if(mode==2){vxform18.query[0]=0;vx_search18(0);}
}
static int vx_commit_key18(void){
    if(vxform18.service&&*vxform18.key){
        int ok=provider_set18(vxform18.service,vxform18.key);
        vx_clear18(vxform18.key,sizeof vxform18.key);
        if(!ok){vxform18.error="Invalid key. Check length and remove spaces.";return 0;}
    }
    return 1;
}
static void vx_prepare18(void){
    unsigned s=vxform18.service;
#ifdef MC8_SOLO13
    extern int provider_allowed19(void);
    if(!provider_allowed19()){vxform18.error="Provider requests disabled in Security Center.";return;}
#endif
    if(!vx_commit_key18())return;
    if(!provider_ready18(s)){vxform18.error="Enter a key in the masked field.";return;}
    if(!provider_valid18(s,vxform18.models[s])){vxform18.error="Check the model ID. Use a local model for Ollama.";return;}
    if(!vxi_compose18(s,vxform18.models[s],vxform18.prompt)){
        vxform18.error="Enter a prompt. Keep keys out of your question.";return;
    }
    vx_close18();
}
static char *vx_input18(unsigned *cap){
    if(vxform18.mode==2){*cap=sizeof vxform18.query;return vxform18.query;}
    if(vxform18.field==0){*cap=sizeof vxform18.models[0];return vxform18.models[vxform18.service];}
    if(vxform18.field==1){*cap=sizeof vxform18.key;return vxform18.key;}
    *cap=sizeof vxform18.prompt;return vxform18.prompt;
}
static void vx_paste18(void){
    unsigned cap;char *dst=vx_input18(&cap);
    char buf[385]={0};
    int got=vm_paste18(buf,cap);
    if(got>0&&(unsigned)got<cap){
        vx_clear18(dst,cap);
        for(int j=0;j<got;j++)dst[j]=buf[j];
        vxform18.error=0;
        if(vxform18.mode==2)vxform18.visited=0;
    }else vxform18.error="Paste needs a single line of plain ASCII text that fits.";
    vx_clear18(buf,sizeof buf);
}
int vxi_key18(unsigned scan,unsigned mods,char ch){
    if(!vxform18.mode)return 0;
    if(scan==1){vx_close18();return 1;}
    /* Consume all shortcuts while editing a key. The next character must
       never spill into another guest window or a persistent input history. */
    if((mods&2)&&scan==0x2f){vx_paste18();return 1;}
    if(scan==0x1c||scan==15){
        if(vxform18.mode==2){vx_search18(0);return 1;}
        if(vxform18.field==1&&!vx_commit_key18())return 1;
        if(vxform18.field==2&&scan==0x1c)vx_prepare18();
        else vxform18.field=vxform18.field==2?0:vxform18.field==0&&vxform18.service?1:2;
        return 1;
    }
    unsigned cap;char *dst=vx_input18(&cap);int n=console_len14(dst);
    if((mods&2)&&scan==0x16)vx_clear18(dst,cap);
    else if(scan==14&&n)dst[--n]=0;
    else if(!(mods&6)&&ch>=32&&ch<=126){
        if(n+1>=(int)cap){vxform18.error="Field is full.";return 1;}
        dst[n]=ch;dst[n+1]=0;
    }else return 1;
    vxform18.error=0;
    if(vxform18.mode==2)vxform18.visited=0;
    return 1;
}
static void vx_box18(int x,int y,int w,const char *val,const char *hint,int active,int hidden){
    int count=console_len14(val),max=clamp((w-24)/8,4,152);
    rect(x,y,w,34,0x111c32);rect(x,y+32,w,2,active?MINT:0x384864);
    if(!count){vx_preview15(x+10,y+9,hint,max,active?ICE:MUTE,0x111c32);return;}
    if(hidden){
        char stars[24];int j=0;
        while(j<count&&j<20){stars[j]='*';j++;}stars[j]=0;
        vx_preview15(x+10,y+9,stars,max,MINT,0x111c32);
    }else vx_preview15(x+10,y+9,count>max?val+count-max:val,max,PAPER,0x111c32);
}
static void vx_form18(int x,int y,int w,int h,int px,int py){
    int draw=px<0,search=vxform18.mode==2;
    unsigned bg=0x10192c,button=0x273852;
    if(draw){
        rect(x,y,w,h,bg);
        text(x+16,y+16,search?"Search saved chats":"Providers",2,PAPER);
        gui_button14(x+w-110,y+10,96,30,"Back",ICE,button);
    }else if(vx_inside15(px,py,w-110,10,96,30)){vx_close18();return;}
    if(w<500||h<390){
        if(draw)vx_center15(x,y+95,w,"Expand this window to continue.",MUTE,bg);
        return;
    }
    int bottom=h-48;unsigned s=vxform18.service;
    if(search){
        if(draw){
            gui_text14(x+16,y+62,"Search saved questions and replies on this disk",MUTE,bg);
            vx_box18(x+16,y+88,w-156,vxform18.query,"Type words or leave empty for all archives",1,0);
            gui_button14(x+w-129,y+88,113,34,"Search",BASE,MINT);
            if(vxform18.visited&&vxform18.id){
                rect(x+16,y+143,w-32,119,0x1a2a46);
                gui_text14(x+32,y+161,"Saved chat",ICE,0x1a2a46);
                number(x+128,y+164,vxform18.id,1,MINT);
                vx_lines15(x+32,y+186,clamp((w-68)/8,8,150),vxform18.preview,0,3,1,PAPER,0x1a2a46);
                gui_text14(x+16,y+278,"Resuming replaces the current chat.",AMBER,bg);
                gui_button14(x+16,y+bottom,135,34,"Older match",ICE,button);
                gui_button14(x+w-182,y+bottom,166,34,"Resume chat",BASE,MINT);
            }
        }else if(vx_inside15(px,py,w-129,88,113,34))vx_search18(0);
        else if(vxform18.visited&&vxform18.id){
            if(vx_inside15(px,py,16,bottom,135,34))vx_search18(vxform18.id);
            else if(vx_inside15(px,py,w-182,bottom,166,34)){
                vx_history_id17=vxform18.id;
                vx_close18();vx_sheet17=2;
            }
        }
    }else{
        static const char *const options[]={"Ollama","OpenAI","Hugging Face"};
        static const char *const hosts[]={"127.0.0.1   /   Local server on port 11434","api.openai.com   /   HTTPS","router.huggingface.co   /   HTTPS"};
        int mw=w-158;
        for(int j=0;j<3;j++){
            int l=16+j*(w-26)/3,bw=(w-26)/3-6;
            if(draw)gui_button14(x+l,y+52,bw,32,options[j],j==(int)s?BASE:ICE,j==(int)s?MINT:button);
            else if(vx_inside15(px,py,l,52,bw,32)){
                vx_clear18(vxform18.key,sizeof vxform18.key);
                vx_clear18(vxform18.prompt,sizeof vxform18.prompt);
                vxform18.service=j;vxform18.field=0;vxform18.error=0;return;
            }
        }
        if(draw){
            gui_text14(x+16,y+99,hosts[s],ICE,bg);
            gui_text14(x+16,y+129,"Model ID",PAPER,bg);
            vx_box18(x+16,y+149,mw,vxform18.models[s],s==0?"Installed local model name":s==2?"organization/model":"Chat model ID",vxform18.field==0,0);
            gui_button14(x+w-131,y+149,115,34,"Paste ID",ICE,button);
            if(s){
                gui_text14(x+16,y+196,"API key   /   Session memory only",PAPER,bg);
                vx_box18(x+16,y+216,w-278,vxform18.key,provider_ready18(s)?"Key set   /   Type to replace":"Masked key",vxform18.field==1,1);
                gui_button14(x+w-252,y+216,114,34,"Paste key",ICE,button);
                gui_button14(x+w-131,y+216,115,34,"Forget key",AMBER,button);
            }else{
                gui_text14(x+16,y+206,"Use a trusted local server. No API key is sent.",MUTE,bg);
                gui_text14(x+16,y+227,"The local service controls further processing.",MUTE,bg);
            }
            gui_text14(x+16,y+261,"Prompt   /   This request only",PAPER,bg);
            vx_box18(x+16,y+281,mw,vxform18.prompt,"Type a question for this provider",vxform18.field==2,0);
            gui_button14(x+w-131,y+281,115,34,"Paste text",ICE,button);
            if(h>=461){
                gui_text14(x+16,y+335,"Review the destination and prompt before sending.",MUTE,bg);
                gui_text14(x+16,y+357,s?"Online providers may charge for this request.":"Regular Ask stays on this device.",MUTE,bg);
            }
            gui_button14(x+16,y+bottom,167,34,"Keep settings",ICE,button);
            gui_button14(x+w-202,y+bottom,186,34,"Review prompt",BASE,MINT);
            if(w>=670)gui_text14(x+205,y+bottom+10,"Tab   Next      Ctrl+U   Clear",MUTE,bg);
        }else{
            for(int i=0;i<3;i++){
                int t=i==0?149:i==1?216:281;
                if(i==1&&!s)continue;
                if(vx_inside15(px,py,16,t,w-32,34)){
                    vxform18.field=i;vxform18.error=0;
                    if(i==1&&px>=w-131){provider_forget18(s);vx_clear18(vxform18.key,sizeof vxform18.key);}
                    else if(px>=(i==1?w-252:w-131))vx_paste18();
                    return;
                }
            }
            if(vx_inside15(px,py,16,bottom,167,34)){
                if(!vx_commit_key18())return;
                vx_close18();gui_notify14("Settings kept for this session. Ask stays local.",1);
            }else if(vx_inside15(px,py,w-202,bottom,186,34))vx_prepare18();
        }
    }
    if(draw&&vxform18.error)vx_preview15(x+16,y+bottom-22,vxform18.error,clamp((w-36)/8,6,150),AMBER,bg);
}
