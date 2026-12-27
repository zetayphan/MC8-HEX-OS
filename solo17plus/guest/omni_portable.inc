/* V14 offline snapshots are plain JSON. They never enter the HX12 envelope
   reader. Check syntax before compacting and normalize UTF-8 to JSON escapes
   so the same journal can safely be used by all three checkpoint formats. */
#define hd(c) ((c)<='9'?(c)-'0':((c)|32)-'a'+10)
#include "nexus_json.inc"
#undef hd
static int web_compact(uint8_t *buf,int len,unsigned cap){
    buf[len]=0;
    const char *end=jskip(jwhite((char *)buf),0);
    if(!end||jwhite(end)!=(char *)buf+len)return 0;
    unsigned pos=0;int quote=0;
    for(int i=0;i<len;i++){
        uint8_t ch=buf[i];if(!quote&&ch<=32)continue;
        if(ch=='"')quote=!quote;
        if(quote&&ch=='\\'){buf[pos++]=ch;ch=buf[++i];}
        buf[pos++]=ch;
    }
    /* Count expansion, then transform backwards in the same arena. */
    unsigned n=pos;
    for(unsigned i=0;i<pos;){
        unsigned a=buf[i++];if(a<128)continue;
        if(a<194||a>244)return 0;
        unsigned k=a<224?1:a<240?2:3;
        if(i+k>pos||(a==224&&buf[i]<160)||(a==237&&buf[i]>=160)||
           (a==240&&buf[i]<144)||(a==244&&buf[i]>=144))return 0;
        n+=(k==3?12:6)-k-1;
        while(k--)if((buf[i++]&192)!=128)return 0;
    }
    if(n>cap)return 0;
    const char *hex="0123456789abcdef";unsigned dst=n;
    while(pos){
        if(buf[pos-1]<128){buf[--dst]=buf[--pos];continue;}
        unsigned last=pos;while((buf[--pos]&192)==128){}
        unsigned v=buf[pos]&(127>>(last-pos));
        for(unsigned j=pos+1;j<last;j++)v=v*64+(buf[j]&63);
        int pair=v>=65536;if(pair)v-=65536;
        for(int j=pair;j>=0;j--){
            unsigned u=pair?(j?0xdc00+(v&1023):0xd800+(v>>10)):v;
            for(int i=0;i<4;i++){buf[--dst]=hex[u&15];u>>=4;}
            buf[--dst]='u';buf[--dst]='\\';
        }
    }
    return n;
}
static int web_state(HJson sim){
    unsigned tick=w->tick,seedval=w->seed;double speed=w->playback*.25;
    HUINT(sim,"tick",tick);HUINT(sim,"seed",seedval);
    unsigned mode=HCHOICE(sim,"mode",w->mode,modes);
    HBOOL(sim,"running",w->running);HNUM(sim,"speed",speed);
    if(speed!=.25&&speed!=.5&&speed!=1&&speed!=2)return 0;
    if(hj_in)w->playback=speed*4;
    HJson world=HOBJ(sim,"world");
    if(hj_in&&!hj_str(HGET(world,"mode"),modes[mode<3?mode:0]))return 0;
    hx_world(world);
    if(hj_bad||tick!=w->tick||seedval!=w->seed||mode!=w->mode)return 0;
    hx_quantum(HOBJ(sim,"quantum"));
    hx_dimension(HOBJ(sim,"dimension"));
    hx_intel(HOBJ(sim,"intelligence"));
    hx_code(HOBJ(sim,"code"));
    hx_history(sim);hx_events(sim);hj_put('}');
    return !hj_bad&&w->samples;
}
static int web_io(const char *name,int input){
    uint8_t *buf=archive.data+HX_OFF;
    unsigned cap=sizeof archive.data-HX_OFF-1;
    hj_in=input;hj_at=HX_OFF;hj_bad=0;
    if(input){
        int n=mc_blob_read(name,buf,cap);
        if(n<=0||!(n=web_compact(buf,n,cap)))return 0;
        World *origin=w;w=&work.checkpoint;
        clear(w,sizeof *w);w->precision=8;w->selected=-1;w->chosen=~0u;default_camera(w);w->show_bonds=1;
        HJson raw={(char *)buf,(char *)buf+n};
        hj_web=1;int ok=web_state(hj_inside(raw,'{'))&&validate(w);hj_web=0;
        w=origin;
        if(!ok){print("Invalid browser checkpoint. World unchanged.\n");return 0;}
        w=worlds+work.checkpoint.mode;copy(w,&work.checkpoint,sizeof *w);field();
        print("Loaded unsigned offline JSON.\n");status();
    }else{
        hj_web=1;int ok=validate(w)&&web_state(hj_inside(hj_none,'{'));hj_web=0;
        if(!ok||mc_blob_write(name,buf,hj_at-HX_OFF)<0)return 0;
        print("Offline JSON saved ");print(name);num(" bytes ",hj_at-HX_OFF);nl();
    }
    return 1;
}
