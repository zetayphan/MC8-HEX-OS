/* UI cues are short synthesized sound effects. The test is a steady 440 Hz
   reference signal with a short anti-click ramp. No music assets. */
static int wave14(uint32_t angle){
    int x=(int)(angle>>16)-32768;
    if(x<0)x=-x;
    x=16384-x;
    return x*(32768-(x<0?-x:x))/16384;
}
static int effect14(void){
    unsigned i=a.age++,left=a.life-i;
    unsigned hz=a.fx==1?365+460*i/a.life:a.fx==2?1050-270*i/a.life:440;
    a.angle+=(uint32_t)(((uint64_t)hz<<32)/RATE);
    unsigned ramp=i<240?i:240;
    if(left<ramp)ramp=left;
    int v=wave14(a.angle)*(int)ramp/240;
    if(a.fx!=3)v=(int)((int64_t)v*left/a.life);
    if(!left||left==1)a.fx=0;
    return v;
}
static void cue14(unsigned kind){
    a.fx=kind;a.age=a.angle=0;a.life=kind==1?16320:kind==2?4800:RATE;
}
void audio14_start(void){
    if(open14()){a.info="Ready";cue14(1);}
}
void audio14_notify(void){
    if(a.ready&&a.notices&&!a.muted&&!a.capturing&&a.fx!=3)cue14(2);
}
static int magnitude14(int n){return n<0?-n:n;}
static void advance14(Voice*v,unsigned ch){
    v->phase+=v->rate;
    while(v->phase>=RATE){
        v->phase-=RATE;
        if(v->tail){end14(ch,ENDED);a.info="Playback complete";return;}
        v->here[0]=v->next[0];v->here[1]=v->next[1];
        int r=fetch14(v,v->next);
        if(r<0){end14(ch,BAD);a.errors++;a.info="Audio decode failed";return;}
        if(!r){v->next[0]=v->here[0];v->next[1]=v->here[1];v->tail=1;}
    }
}
static int audible14(void){
    return a.fx||voices[0].mode==RUNNING14||voices[1].mode==RUNNING14;
}
static void mix14(void){
    a.offset=a.pending=0;
    for(unsigned i=0;i<BLOCK&&audible14();i++){
        int stereo[2]={0};
        for(unsigned ch=0;ch<2;ch++){
            Voice*v=voices+ch;if(v->mode!=RUNNING14)continue;
            for(unsigned k=0;k<2;k++){
                int s=v->here[k]+(int)(((int64_t)(v->next[k]-v->here[k])*v->phase)/RATE);
                stereo[k]+=s*(int)a.level[ch];
            }
            advance14(v,ch);
        }
        if(a.fx){int s=effect14()*(int)a.level[UI_CH];stereo[0]+=s;stereo[1]+=s;}
        for(unsigned k=0;k<2;k++){
            int s=a.muted?0:stereo[k]*(int)a.master/10000;
            if(s>32767)s=32767;if(s<-32768)s=-32768;
            if((unsigned)magnitude14(s)>a.peak[k])a.peak[k]=magnitude14(s);
            a.block[i*2+k]=(int16_t)s;
        }
        a.pending++;
    }
}
static int store14(const char *path){
    if(!a.unsaved||!a.mic||!a.recorded)return 0;
    wav_header(a.mic,a.recorded);
    unsigned size=44+a.recorded*2;
    if(mc_blob_write(path,a.mic,size)!=(int)size){
        a.micInfo="Take held in RAM. Use audio save NEW.wav";return 0;
    }
    copy14(a.last,path);a.unsaved=0;a.micInfo="WAV in RAM. Use !save for disk";
    wipe14(a.mic,size);return 1;
}
static void finish14(int keep){
    if(!a.capturing)return;
    ah14_capture(0);a.capturing=0;a.inputPeak=0;
    if(keep&&a.recorded){
        a.unsaved=1;
        if(store14(a.target))audio14_notify();
    }else{
        if(a.mic)wipe14(a.mic,44+2*a.recorded);
        a.micInfo=keep?"Stopped. No microphone samples":"Recording discarded";
        a.recorded=0;
    }
}
static int valid14(const char *s){
    unsigned n=len14(s);
    return ram_path(s)&&n>4&&n<MC_NAME-4&&str_eq(s+n-4,".wav")&&ram_index(s)<0;
}
static int capture14(const char *name,unsigned seconds){
    if(a.capturing){line14("Already recording");return 0;}
    if(a.unsaved){line14("Use audio save NEW.wav or audio discard first");return 0;}
    if(!valid14(name)||!seconds||seconds>MIC_LIMIT){
        line14("audio record NEW.wav 1..60   Use a new name of at most 59 bytes");return 0;
    }
    if(!open14()){line14(a.info);return 0;}
    if(!arena14(&a.mic,44+2*RATE*MIC_LIMIT)){line14("No memory for capture");return 0;}
    if(!ah14_capture(1)){a.micInfo=ah14_input();line14(a.micInfo);return 0;}
    copy14(a.target,name);a.recorded=a.inputPeak=0;a.targetFrames=seconds*RATE;
    a.since=timer_ticks;a.capturing=1;a.micInfo="Recording  /  audio stop to finish";
    print("Recording microphone to ");line14(a.target);return 1;
}
static void pump_mic14(uint64_t now){
    int16_t mono[BLOCK];
    if(wm_locked()){finish14(1);return;}
    for(unsigned batch=0;batch<12&&a.capturing;batch++){
        unsigned left=a.targetFrames-a.recorded,cap=left<BLOCK?left:BLOCK;
        int r=ah14_read(mono,cap);
        if(r<0||(unsigned)r>cap){
            a.errors++;finish14(1);if(!a.recorded)a.micInfo="Microphone input failed";break;
        }
        if(!r)break;
        for(int i=0;i<r;i++){
            unsigned v=magnitude14(mono[i]);if(v>a.inputPeak)a.inputPeak=v;
            put16(a.mic+44+2*a.recorded++,(uint16_t)mono[i]);
        }
        if(a.recorded>=a.targetFrames)finish14(1);
    }
    /* A silent or stalled device cannot leave a microphone open indefinitely. */
    if(a.capturing&&now-a.since>=(uint64_t)a.targetFrames*100/RATE+50)finish14(1);
}
static void close14(void){
    finish14(1);end14(0,EMPTY);end14(1,EMPTY);
    a.fx=a.pending=a.offset=a.peak[0]=a.peak[1]=0;
    if(a.ready)ah14_close();
    a.ready=0;a.info="Output off";
}
int audio14_tick(uint64_t now){
    if(!a.ready)return 0;
    int active=audible14()||a.capturing||a.pending||a.peak[0]||a.peak[1];
    int mic=a.capturing;
    int update=now-a.redraw>=8;
    if(update){
        a.redraw=now;a.peak[0]=a.peak[0]*2/3;a.peak[1]=a.peak[1]*2/3;
        a.inputPeak=a.inputPeak/2;
    }
    ah14_pump();
    if(a.capturing)pump_mic14(now);
    for(unsigned i=0;i<4;i++){
        if(!a.pending){
            if(!audible14())break;
            mix14();
        }
        if(!a.pending)break;
        int r=ah14_write(a.block+2*a.offset,a.pending);
        if(r<0||(unsigned)r>a.pending){
            close14();a.info="Output failed. Try audio on";a.errors++;return 1;
        }
        if(!r)break;
        a.offset+=r;a.pending-=r;
    }
    return mic!=a.capturing||(active&&update);
}
