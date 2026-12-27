static void text14(int x,int y,int w,const char*s,unsigned color){
    char t[146];int n=0;
    while(n<145&&n*6+6<=w&&s[n]){t[n]=s[n];n++;}
    if(s[n]&&n>=3)t[n-1]=t[n-2]=t[n-3]='.';
    t[n]=0;native_text(x,y,t,1,color);
}
void audio14_badge(int x,int y){
    unsigned color=a.capturing?0xff7793:a.muted?0xffcf88:a.ready?0x6af4d1:0xa1b2cc;
    rect(x,y,82,23,a.capturing?0x542335:0x172a40);
    for(unsigned i=0;i<4;i++){
        unsigned h=3+i*3;
        rect(x+7+i*4,y+17-h,2,h,a.ready&&!a.muted&&a.master>i*25?color:0x52647d);
    }
    native_text(x+28,y+8,a.capturing?"REC":a.muted?"MUTE":a.ready?"VOL":"AUDIO",1,color);
    if(a.capturing||(!a.muted&&a.ready))native_num(x+54,y+8,a.capturing?a.recorded/RATE:a.master,1,color);
}
static void slider14(int x,int y,int w,unsigned value,unsigned col){
    rect(x,y,w,5,0x33435d);
    int pos=(w-4)*(int)value/100;
    if(pos>0)rect(x,y,pos,5,col);
    rect(x+pos,y-3,4,11,0xe5effa);
}
static void meter14(int x,int y,int w,unsigned peak){
    int count=w/6;
    for(int k=0;k<count;k++){
        unsigned c=k*10>=count*9?0xff899c:k*10>=count*7?0xffca76:0x5ae5bc;
        rect(x+6*k,y,4,8,((unsigned)k*32768<peak*count)?c:0x27374f);
    }
}
void audio14_panel(int x,int y,int w,int h,int click){
    if(w<164||h<110)return;
    int row=h>=248?27:h>=184?23:17;
    int top=h>=184?43:26;
    const char *labels[]={"Master","Files","Browser","System"};
    unsigned *levels[]={&a.master,&a.level[0],&a.level[1],&a.level[2]};
    unsigned colors[]={0x5ce9c8,0xa89dff,0x73cfff,0xffc38a};
    const char *keys[]={"audio volume ","audio local ","audio web ","audio system "};
    int left=66,width=w-left-48;
    if(click){
        if(y>=3&&y<24&&x>=w-65){native_click(5,"audio toggle");return;}
        for(int i=0;i<4;i++)if(y>=top+i*row&&y<top+(i+1)*row&&x>=left-4&&x<left+width+5){
            int v=(x-left)*100/(width-3);if(v<0)v=0;if(v>100)v=100;
            char cmd[40];int n=0;while(keys[i][n]){cmd[n]=keys[i][n];n++;}
            if(v==100)cmd[n++]='1';if(v>=10)cmd[n++]='0'+v/10%10;
            cmd[n++]='0'+v%10;cmd[n]=0;native_click(5,cmd);return;
        }
        return;
    }
    rect(x,y,w,h,0x111b30);
    rect(x,y,w,25,0x20344d);
    text14(x+10,y+9,w-84,a.ready?ah14_name():"Audio offline",a.ready?0x82f2d7:0xffb197);
    rect(x+w-65,y+4,59,17,a.muted?0x9c4b55:0x375b72);
    native_text(x+w-54,y+9,a.muted?"UNMUTE":"MUTE",1,0xffffff);
    if(top>26)text14(x+10,y+31,w-18,a.ready?"48 kHz   /   Stereo output   /   16-bit PCM":a.info,0xa4bad7);
    for(int i=0;i<4;i++){
        int yy=y+top+i*row+row/2;
        native_text(x+11,yy-4,labels[i],1,colors[i]);
        slider14(x+left,yy-2,width,*levels[i],colors[i]);
        native_num(x+w-33,yy-4,*levels[i],1,0xeaf3ff);
    }
    int cur=top+4*row+4;
    if(h-cur>=82){
        native_text(x+11,y+cur,"L",1,0xa7bbd8);native_text(x+11,y+cur+12,"R",1,0xa7bbd8);
        meter14(x+30,y+cur,w-42,a.peak[0]);meter14(x+30,y+cur+12,w-42,a.peak[1]);cur+=29;
    }
    if(h-cur>=14){
        text14(x+10,y+cur,w-16,a.capturing?"RECORDING   /   Press Finish to keep this take":a.micInfo,a.capturing?0xff869e:0x98aecb);
        cur+=15;
    }
    if(h-cur>=18){
        if(a.capturing){
            native_num(x+10,y+cur,a.recorded/RATE,1,0xff869e);
            native_text(x+32,y+cur,"sec",1,0xe4ebfa);meter14(x+65,y+cur,w-78,a.inputPeak);
        }else{
            text14(x+10,y+cur,65,state14(FILE_CH),0x88e6ff);
            text14(x+82,y+cur,w-88,*a.name?a.name:a.info,0xd9e7ff);
        }
        cur+=17;
    }
    if(h-cur>=16){text14(x+10,y+cur,w-16,a.capturing?a.target:*a.last?a.last:"audio play FILE.wav or FILE.mp3",0xc1d4ee);cur+=18;}
    if(h-cur>=38){
        rect(x+9,y+cur,w-18,1,0x364565);
        text14(x+10,y+cur+10,w-20,"Record creates a 10-second WAV. Use !save for disk.",0xb5c9e4);
        text14(x+10,y+cur+25,w-20,"audio files   /   audio record NEW.wav 1..60   /   audio help",0x83dccc);
    }
}
