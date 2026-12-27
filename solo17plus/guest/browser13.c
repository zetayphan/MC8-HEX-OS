/* The serialized desktop loop owns this one browser. Process frames and
   decrypted records in bounded batches. No WinHTTP, COM2 or host HTML engine. */
#include "native.h"
#include "blob.h"
#include "net13.h"
#include "tls13.h"
#include "http13.h"
#include "render13.h"
#include "browser13.h"
#include "audio14.h"
#include "browser13_url.inc"

enum { IDLE, CONNECT, HANDSHAKE, GET, READ };
enum { PAGE=262144, HISTORY=12, BAR=43 };
static struct {
    Address active,redirect;
    char title[160],status[140],request[URL_CAP+540],body[PAGE+1];
    char trail[HISTORY][URL_CAP];
    unsigned count,pos,phase,len,sent,bytes,code;
    int audio,only12,plain,source,bookmarks,initialized,visible,error,viewport;
    uint64_t started,last;
} b;
static const char home[]=
 "<title>MC-8 Browser</title><style>h1{color:#156578}a{color:#245fc5}</style>"
 "<h1>MC-8 Browser</h1>"
 "<p>Select the address bar above or open <a href='https://example.org/'>Example Domain</a>.</p>"
 "<p>Click any link to follow it. Use Back and Fwd to move through your history.</p>"
 "<hr><h2>Reading tools</h2>"
 "<p>Open <b>Actions</b> to find text, see bookmarks or save a local copy of a page.</p>"
 "<p>If a site redirects, check the destination first. Choose <b>Follow redirect</b> to continue.</p>"
 "<p>Use <b>Save disk</b> to keep your saved files after closing the VM.</p>"
 "<h2>Media and sites</h2>"
 "<p>Use the playback controls to listen to a WAV or MP3 file. Networking starts on request.</p>"
 "<p>MC-8 reads static HTML. Pages that require JavaScript may appear empty.</p>";
static void note(const char*s,int error){
    if(!SET(b.status,s))SET(b.status,"See web status");
    b.error=error;
}
static void stop(void){
    if(b.phase){tls13_end();net13_close();b.phase=IDLE;}
}
static int fail_page(const char*s){note(s,1);stop();return 1;}
static void load(int plain){
    b.plain=plain;b.source=0;b.visible=1;
    render13_load(b.body,b.bytes,plain);
    if(!SET(b.title,render13_title()))b.title[0]=0;
    if(b.active.path&&b.active.url[b.active.hash]=='#')render13_anchor(b.active.url+b.active.hash);
}
static void clear_media(void){
    if(b.audio)audio14_web_stop();
    b.audio=0;
}
static void audio_page(int type){
    b.audio=type;b.visible=1;b.source=0;
    SET(b.title,type==1?"WAV audio":"MP3 audio");
    render13_load("",0,1);
}
static void start_page(void){
    clear_media();
    stop();b.active=(Address){0};b.redirect.path=0;b.bookmarks=b.code=0;
    b.initialized=1;SET(b.body,home);b.bytes=sizeof home-1;load(0);
    note("Start page    /    Select the address bar to begin",0);
}
static void history(const char*s){
    if(b.count&&str_eq(b.trail[b.pos],s))return;
    if(b.count)b.count=b.pos+1;
    if(b.count==HISTORY){
        for(unsigned i=1;i<HISTORY;i++)SET(b.trail[i-1],b.trail[i]);
        b.count--;
    }
    b.pos=b.count++;SET(b.trail[b.pos],s);
}
static int dial(void){
    b.sent=0;http13_reset(b.body,sizeof b.body);
    b.phase=CONNECT;b.started=b.last=timer_ticks;
    net13_tick(b.started);
    if(!net13_dial(b.active.host,b.active.tls?443:80))return fail_page(net13_status());
    note(net13_status(),0);return 1;
}
static int visit(const Address*a,int remember){
    stop();clear_media();b.bookmarks=0;b.visible=0;b.code=b.bytes=0;b.only12=0;
    b.active=*a;b.redirect.path=0;b.initialized=1;
    if(remember)history(b.active.url);
    SET(b.request,"GET ");unsigned n=4;
    for(unsigned i=b.active.path;i<b.active.hash;i++)b.request[n++]=b.active.url[i];
    b.request[n]=0;
    if(!ADD(b.request," HTTP/1.1\r\nHost: ")||!ADD(b.request,b.active.host)||
       !ADD(b.request,"\r\nUser-Agent: MC8/15\r\nAccept: text/html, text/plain, application/xhtml+xml, application/json, audio/mpeg, audio/wav\r\nAccept-Encoding: identity\r\nConnection: close\r\n\r\n"))
        return fail_page("Request too long");
    b.len=length(b.request);
    return dial();
}
static int follow(const char*ref){
    if(!ref||!*ref){note("Link unavailable",1);return 1;}
    if(*ref=='#'){
        if(!ref[1])render13_scroll(-10000000);
        else if(!render13_anchor(ref))note("Anchor not found",1);
        return 1;
    }
    Address a;
    if(!resolve(&a,&b.active,ref)){note("Unsupported link or relative link in a local file",1);return 1;}
    if(b.active.tls&&!a.tls){note("HTTP link blocked. Type the full address to open it",1);return 1;}
    return visit(&a,1);
}
static int arrived(void){
    b.code=http13_code();stop();
    if(*http13_location()){
        if(!resolve(&b.redirect,&b.active,http13_location())||(b.active.tls&&!b.redirect.tls)){
            b.redirect.path=0;return fail_page("Blocked invalid or insecure redirect");
        }
        note("Redirect    /    web follow to continue",0);return 1;
    }
    b.bytes=http13_size();
    if(http13_audio()&&b.bytes)audio_page(http13_audio());
    else load(http13_plain());
    SET(b.status,b.active.tls?tls13_status():"HTTP cleartext");
    ADD(b.status,"    /    HTTP ");char code[]={48+b.code/100,48+b.code/10%10,48+b.code%10,0};
    ADD(b.status,code);b.error=b.code>=400;
    return 1;
}
int browser13_tick(uint64_t now){
    net13_tick(now);
    if(!b.phase)return 0;
    if(now-b.started>12000||now-b.last>3000)return fail_page("Request timed out");
    int state=net13_state();
    if(state<0)return fail_page(net13_status());
    if(b.phase==CONNECT){
        if(state!=2&&state!=3){
            if(str_eq(b.status,net13_status()))return 0;
            note(net13_status(),0);return 1;
        }
        b.last=now;
        if(b.active.tls){
            int r=b.only12?tls13_begin12(b.active.host):tls13_begin(b.active.host);
            if(r<0)return fail_page(tls13_status());
            b.phase=HANDSHAKE;note("Verifying TLS certificate",0);
        }else{b.phase=GET;note("HTTP cleartext    /    requesting page",0);}
        return 1;
    }
    if(b.phase==HANDSHAKE){
        int r=tls13_handshake();
        if(!r)return 0;
        if(r<0){
            if(!b.only12&&tls13_retry12()){stop();b.only12=1;return dial();}
            return fail_page(tls13_status());
        }
        note(tls13_status(),0);b.phase=GET;b.last=now;return 1;
    }
    if(b.phase==GET){
        const unsigned char *s=(const unsigned char*)b.request+b.sent;
        int r=b.active.tls?tls13_send(s,b.len-b.sent):net13_send(s,b.len-b.sent);
        if(r<0)return fail_page(b.active.tls?tls13_status():"Request failed");
        if(!r)return 0;
        b.sent+=r;b.last=now;if(b.sent==b.len)b.phase=READ;
        return 1;
    }
    for(int batch=0;batch<8;batch++){
        unsigned char input[4096];
        int n=b.active.tls?tls13_recv(input,sizeof input):net13_recv(input,sizeof input);
        if(!n)break;
        b.last=now;
        if(n<0&&(b.active.tls?n!=-2:net13_state()!=3))
            return fail_page(b.active.tls?tls13_status():"Connection interrupted");
        int r=n<0?http13_eof():http13_feed(input,(unsigned)n);
        if(r<0)return fail_page(http13_error());
        if(r>0)return arrived();
    }
    return 0;
}
static void show(const char*s){print(s);print("\n");}
static int network(const char*s){
    if(str_eq(s,"net on"))net13_start();
    else if(str_eq(s,"net off")){if(b.phase)fail_page("Stopped");net13_stop();}
    else if(prefix(s,"net config ")){
        char ip[4][16];s+=11;int ok=1;
        for(int i=0;i<4;i++){
            unsigned n=0;while(*s==' ')s++;
            while(*s&&*s!=' '&&n<15)ip[i][n++]=*s++;
            ip[i][n]=0;if(!n||(*s&&*s!=' '))ok=0;
        }
        if(!ok||*s||b.phase||!net13_config(ip[0],ip[1],ip[2],ip[3])){
            show("Stop any request, then use net config IP MASK GATEWAY DNS");return 1;
        }
    }else if(!str_eq(s,"net")&&!str_eq(s,"net status")){
        show("net on / net off / net status / net config IP MASK GATEWAY DNS");return 1;
    }
    net13_info();return 1;
}
static void web_status(void){
    if(*b.active.url)show(b.active.url);
    show(b.status);
    if(b.redirect.path)show(b.redirect.url);
    if(b.visible){
        if(*b.title)show(b.title);
        print_num(b.bytes);print(" bytes / ");
        if(b.audio){show(audio14_web_state());return;}
        print_num(render13_links());print(" links / ");
        print_num(render13_y());print(" of ");print_num(render13_height());show(" px");
    }
}
int browser13_cmd(const char*s){
    if(str_eq(s,"net")||prefix(s,"net "))return network(s);
    if(!str_eq(s,"browser")&&!str_eq(s,"web")&&!prefix(s,"web ")&&!prefix(s,"browse ")&&!scheme(s))return 0;
    if(!b.initialized)start_page();
    b.bookmarks=0;
    if(str_eq(s,"browser")||str_eq(s,"web")){
        show("Select the address bar to open a page");print("browse https://example.org/   /   web help\n");return 1;
    }
    Address a;
    if(prefix(s,"browse ")||scheme(s)){
        if(!scheme(s))s+=7;
        int i=ram_path(s)?ram_index(s):-1;
        if(i>=0&&!ramfiles[i].binary)s=ramfiles[i].data;
        if(!parse(&a,s)){show("Use http:// or https:// with a valid host and standard port");return 1;}
        return visit(&a,1);
    }
    s+=4;
    int scroll=b.viewport>44?b.viewport-22:100;
    if(str_eq(s,"home"))start_page();
    else if(str_eq(s,"bookmarks"))b.bookmarks=1;
    else if(str_eq(s,"status"))web_status();
    else if(str_eq(s,"stop")){if(b.phase)fail_page("Stopped");if(b.audio)audio14_web_stop();}
    else if(b.audio&&str_eq(s,"play")){
        if(str_eq(audio14_web_state(),"Paused"))audio14_web_pause();
        else if(!audio14_web_play(b.bytes)){show("Audio unavailable. Check audio status and format");return 1;}
        show(audio14_web_state());
    }else if(b.audio&&str_eq(s,"pause")){audio14_web_pause();show(audio14_web_state());}
    else if(str_eq(s,"follow")){
        if(b.redirect.path)return visit(&b.redirect,1);
        show("No pending redirect");
    }else if(str_eq(s,"back")||str_eq(s,"forward")||str_eq(s,"reload")){
        int j=b.pos;
        if(str_eq(s,"back")&&b.active.path)j--;
        if(str_eq(s,"forward"))j++;
        if(j>=0&&(unsigned)j<b.count&&parse(&a,b.trail[j])){b.pos=j;return visit(&a,0);}
        show("No entry in that direction");
    }else if(str_eq(s,"history")){
        for(unsigned i=0;i<b.count;i++){print(i==b.pos?"> ":"  ");show(b.trail[i]);}
    }else if(str_eq(s,"clear")){
        start_page();b.count=b.pos=0;
        for(unsigned i=0;i<HISTORY;i++)b.trail[i][0]=0;
        show("Browser history cleared");
    }else if(prefix(s,"open ")){
        s+=5;int n=mc_blob_size(s);
        unsigned k=length(s);
        int type=k<4?0:prefix(s+k-4,".wav")?1:prefix(s+k-4,".mp3")?2:0;
        if(n<0||(!type&&n>PAGE)){show("File missing or over 256 KiB");return 1;}
        if(type){
            if(n<=0||(unsigned)n>AUDIO14_MAX||!audio14_web_buffer()){show("Empty or oversized audio");return 1;}
            stop();clear_media();
            if(mc_blob_read(s,audio14_web_buffer(),AUDIO14_MAX)!=n){b.visible=0;return fail_page("Read failed");}
            b.bytes=n;b.code=0;b.active=(Address){0};SET(b.active.url,s);b.redirect.path=0;
            audio_page(type);note("Local audio",0);return 1;
        }
        stop();clear_media();n=mc_blob_read(s,(uint8_t*)b.body,PAGE);
        if(n<0)return fail_page("Read failed");
        b.body[n]=0;b.bytes=n;b.code=0;b.active=(Address){0};SET(b.active.url,s);b.redirect.path=0;
        load(k>=4&&prefix(s+k-4,".txt"));note("Local file",0);
    }else if(str_eq(s,"help")){
        print("browse URL / browse BOOKMARK / web bookmarks\n"
              "web back / forward / reload / stop / follow / home\n"
              "web up / down / top / end / links / go N / find TEXT\n"
              "web status / history / clear / source / open FILE / save NEW.html\n"
              "web play / web pause / web stop / web save NEW.mp3\n"
              "net status / net on / net off\n");
    }else if(!b.visible)web_status();
    else if(b.audio){
        if(prefix(s,"save "))show(mc_blob_write(s+5,audio14_web_buffer(),b.bytes)<0?"Use a new filename with free space":"Audio saved");
        else show("web play / web pause / web stop / web save FILE");
    }
    else if(str_eq(s,"up"))render13_scroll(-scroll);
    else if(str_eq(s,"down"))render13_scroll(scroll);
    else if(str_eq(s,"top"))render13_scroll(-10000000);
    else if(str_eq(s,"end"))render13_scroll(10000000);
    else if(str_eq(s,"links")){
        for(unsigned i=0;i<render13_links();i++){print_num(i+1);print("  ");show(render13_href(i));}
    }else if(prefix(s,"go ")){
        unsigned i=0;s+=3;while(*s>='0'&&*s<='9'&&i<10000)i=i*10+*s++-'0';
        if(!*s&&i&&i<=render13_links())return follow(render13_href(i-1));
        show("Use web links, then web go NUMBER");
    }else if(prefix(s,"find "))show(render13_find(s+5)?"Found":"No match");
    else if(str_eq(s,"source")){
        b.source=!b.source;render13_load(b.body,b.bytes,b.source||b.plain);
    }else if(prefix(s,"save ")){
        show(mc_blob_write(s+5,(const uint8_t*)b.body,b.bytes)<0?"Use a new filename with free space":"Page saved");
    }else show("Use web help");
    return 1;
}
static void label(int x,int y,int width,const char*s,unsigned color){
    char line[256];int i=0;
    while(i<width/6&&i<255&&s[i]){line[i]=s[i];i++;}
    if(s[i]&&i>=3)line[i-1]=line[i-2]=line[i-3]='.';
    line[i]=0;native_text(x,y,line,1,color);
}
int browser13_panel(int x,int y,int w,int h,int click){
    if(!b.initialized)start_page();
    if(b.bookmarks)return 0;
    if(w<40||h<=BAR)return 1;
    b.viewport=h-BAR;
    if(click){
        if(b.audio){
            if(y>=BAR+32&&y<BAR+57&&w>=140){
                int id=x*3/w;
                browser13_cmd(id==0?"web play":id==1?"web pause":"web stop");
            }
        }else if(b.visible&&y>=BAR){
            int i=render13_pick(x,y-BAR,w,h-BAR);
            if(i>=0)follow(render13_href(i));
        }
        dashboard();return 1;
    }
    rect(x,y,w,h,0x15223c);
    rect(x+6,y+5,w-12,17,0x283b59);
    label(x+12,y+10,w-24,*b.active.url?b.active.url:"Enter web address...",0xf6fafc);
    int split=b.visible&&*b.title&&!b.error&&w>390?w*53/100:w;
    label(x+10,y+29,split-16,b.status,b.error?0xffae92:0x82efd8);
    if(split<w)label(x+split,y+29,w-split-10,b.source?"Page source":b.title,0xc9daf0);
    if(b.audio&&h>BAR+58&&w>=140){
        int yy=y+BAR;
        rect(x,yy,w,h-BAR,0x192b46);
        label(x+12,yy+13,w-18,b.title,0xaacfea);
        label(x+w/2,yy+13,w/2-10,audio14_web_state(),0x7df6d3);
        for(int i=0;i<3;i++){
            int xx=x+i*w/3;
            rect(xx+3,yy+32,w/3-6,25,i?0x304766:0x167963);
            label(xx+9,yy+41,w/3-16,i==0?"Play":i==1?"Hold":"Stop",0xffffff);
        }
        if(h>BAR+85)label(x+12,yy+70,w-20,"Actions > Save copy saves this audio",0xc6dbef);
    }else if(b.visible){ 
        render13_draw(x,y+BAR,w,h-BAR);
        if(render13_height()<=16&&h>=BAR+42){
            rect(x,y+BAR,w,39,0xf5f7fc);
            label(x+12,y+BAR+15,w-24,"No visible text. This page may require scripts. Try web source.",0x29435c);
        }
    }
    else if(h>BAR+38){
        label(x+12,y+BAR+13,w-24,b.redirect.path?b.redirect.url:b.phase?"Loading page...":"Choose Actions > Start page to return",0xdce4ff);
    }
    return 1;
}
