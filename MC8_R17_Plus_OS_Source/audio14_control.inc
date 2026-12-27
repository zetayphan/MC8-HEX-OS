static const char *rest14(const char*s,const char*key){
    while(*key){if(*key++!=*s++)return 0;}
    if(*s&&*s!=' ')return 0;
    while(*s==' ')s++;return s;
}
static int number14(const char*s,unsigned max){
    if(!s||!*s)return -1;
    unsigned v=0;
    while(*s>='0'&&*s<='9'){v=v*10+*s++-'0';if(v>max)return -1;}
    return *s?-1:(int)v;
}
static int play_file14(const char *path){
    int n=mc_blob_size(path);
    if(n<=0||n>(int)AUDIO14_MAX){line14("Missing, empty or oversized audio file");return 0;}
    if(!arena14(&a.file,AUDIO14_MAX)){line14("No memory for audio");return 0;}
    end14(FILE_CH,EMPTY);
    if(mc_blob_read(path,a.file,AUDIO14_MAX)!=n){line14("Could not read audio");return 0;}
    if(!play14(FILE_CH,a.file,n)){line14(a.info);return 0;}
    copy14(a.name,path);print(a.info);print(" / ");print_num(voices[0].rate);line14(" Hz");return 1;
}
static void sample_file14(const char *s){
    if(!valid14(s)){line14("audio sample NEW.wav");return;}
    static uint8_t wave[44+RATE*2];
    wav_header(wave,RATE);
    for(unsigned i=0;i<RATE;i++){
        unsigned env=i<240?i:RATE-i<240?RATE-i:240;
        int v=wave14((uint32_t)(((uint64_t)i*440<<32)/RATE));
        put16(wave+44+i*2,(uint16_t)(v*(int)env/400));
    }
    line14(mc_blob_write(s,wave,sizeof wave)>0?"Calibration WAV created":"No free file space");
}
static void status14(void){
    print("Output  ");line14(a.ready?ah14_name():a.info);
    print("Master ");print_num(a.master);print(a.muted?"% muted":"%");print(" / 48000 Hz stereo / errors ");print_num(a.errors);print("\n");
    print("File ");print(state14(0));print("  ");print(a.name);print(" / Web ");line14(state14(1));
    print("Microphone  ");line14(a.micInfo);
    if(a.recorded){print_num(a.recorded);print(" frames / ");line14(a.capturing||a.unsaved?a.target:a.last);}
    if(a.ready)line14(a.info);
}
static void auto_take14(void){
    char name[]="take000.wav";
    for(unsigned i=1;i<1000;i++){
        name[4]='0'+i/100;name[5]='0'+i/10%10;name[6]='0'+i%10;
        if(ram_index(name)<0){capture14(name,10);return;}
    }
    line14("Use audio record NEW.wav SECONDS");
}
int audio14_cmd(const char*s){
    const char *op=rest14(s,"audio"),*v;
    if(!op&&str_eq(s,"sound"))op="";
    if(!op)return 0;
    if(!*op||str_eq(op,"status")){status14();return 1;}
    if(str_eq(op,"on")||(v=rest14(op,"device"))){
        int sel=a.selected;
        if(!str_eq(op,"on")){
            sel=str_eq(v,"auto")?0:str_eq(v,"hda")?1:str_eq(v,"ac97")?2:-1;
#ifdef MC8_SOLO13
            if(sel!=0){line14("Solo uses the default Windows audio devices");return 1;}
#endif
            if(sel<0){line14("audio device auto / hda / ac97");return 1;}
        }
        close14();a.selected=sel;if(open14())a.info="Ready";line14(ah14_name());
    }else if(str_eq(op,"off")){close14();line14(a.info);}
    else if(str_eq(op,"mute")||str_eq(op,"unmute")||str_eq(op,"toggle")){
        a.muted=str_eq(op,"toggle")?!a.muted:str_eq(op,"mute");
        if(a.muted)wipe14(a.block,sizeof a.block);
        line14(a.muted?"Output muted":"Output unmuted");
    }else if((v=rest14(op,"volume"))||(v=rest14(op,"local"))||(v=rest14(op,"web"))||(v=rest14(op,"system"))){
        int vol=number14(v,100);
        if(vol<0)line14("Choose a level from 0 to 100");
        else{
            if(*op=='v')a.master=vol;
            else a.level[*op=='l'?0:*op=='w'?1:2]=vol;
            print("Level ");print_num(vol);line14("%");
        }
    }else if(str_eq(op,"test")||str_eq(op,"startup")||str_eq(op,"notify")){
        if(open14()){
            cue14(*op=='t'?3:*op=='s'?1:2);a.info=*op=='t'?"440 Hz reference":"System sound";
        }
        line14(a.info);
    }else if(str_eq(op,"alerts on")||str_eq(op,"alerts off")){
        a.notices=str_eq(op,"alerts on");line14(a.notices?"Alerts on":"Alerts off");
    }else if((v=rest14(op,"sample")))sample_file14(v);
    else if((v=rest14(op,"play")))play_file14(v);
    else if(str_eq(op,"last")){if(*a.last)play_file14(a.last);else line14("No recording yet");}
    else if(str_eq(op,"pause")||str_eq(op,"resume")||str_eq(op,"hold")){
        for(unsigned i=0;i<2;i++)
            if(*op=='h'||voices[i].mode==(*op=='p'?RUNNING14:PAUSED14))pause14(i);
        line14(state14(FILE_CH));
    }else if(str_eq(op,"stop")){
        end14(0,EMPTY);end14(1,EMPTY);a.fx=a.pending=a.offset=0;a.info="Stopped";
        if(a.capturing){finish14(1);line14(a.micInfo);}else line14(a.info);
    }else if(str_eq(op,"take")){if(a.capturing){finish14(1);line14(a.micInfo);}else auto_take14();}
    else if((v=rest14(op,"record"))){
        char name[MC_NAME];unsigned n=0;
        while(*v&&*v!=' '&&n<MC_NAME-1)name[n++]=*v++;
        name[n]=0;if(*v&&*v!=' '){line14("Name too long");return 1;}
        while(*v==' ')v++;
        int secs=*v?number14(v,MIC_LIMIT):10;
        capture14(name,secs>0?(unsigned)secs:0);
    }else if(str_eq(op,"finish")){
        finish14(1);line14(a.micInfo);
    }else if(str_eq(op,"discard")){
        finish14(0);
        if(a.unsaved){wipe14(a.mic,44+a.recorded*2);a.recorded=a.unsaved=0;a.micInfo="Take discarded";}
        line14(a.micInfo);
    }else if((v=rest14(op,"save"))){
        if(!valid14(v)||!a.unsaved)line14("Use audio save NEW.wav for a pending take");
        else {store14(v);line14(a.micInfo);}
    }else if(str_eq(op,"files")){
        unsigned count=0;
        for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used){
            const char *name=ramfiles[i].name;unsigned n=len14(name);
            if(n>4&&(str_eq(name+n-4,".wav")||str_eq(name+n-4,".mp3"))){line14(name);count++;}
        }
        if(!count)line14("No WAV or MP3 files. Try audio sample tone.wav");
    }else print("audio status / on / off / test / startup / notify / alerts on|off\n"
                "audio volume N / mute / unmute / local N / web N / system N\n"
                "audio files / sample NEW.wav / play FILE / pause / resume / stop\n"
                "audio record NEW.wav 1..60 / finish / discard / last / save NEW.wav\n");
    return 1;
}
