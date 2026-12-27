/* R13 incremental HTTP/1.0 and HTTP/1.1 GET response reader.
   Single use per connection. No pipelining, upgrades or content decoders.
   Supports split reads at every byte, including CRLF and chunk boundaries. */
#include "http13.h"
#include <stdint.h>

enum state {
    UNSET, STATUS, FIELDS, BY_LENGTH, BY_EOF, CHUNK_SIZE, CHUNK_DATA,
    CHUNK_CR, CHUNK_LF, TRAILERS, COMPLETE, REJECTED
};
#ifdef MC8_AUDIO14
#include "audio14.h"
#endif
enum media { UNKNOWN, MARKUP, PLAIN, OTHER, WAV14, MP3_14 };
static struct {
    enum state state;
    char *out;
    const char *error;
    unsigned cap,size,left,used,cr,headers,overhead,interim;
    struct {
        unsigned minor,code,has_length,chunked,encoded;
        uint64_t length;
        enum media media;
    } msg;
} h;
static char line[8193],location[2048];

int http13_code(void){return (int)h.msg.code;}
unsigned http13_size(void){return h.size;}
int http13_audio(void){return h.msg.media==WAV14?1:h.msg.media==MP3_14?2:0;}
int http13_plain(void){return h.msg.media!=MARKUP;}
const char *http13_location(void){return h.state==COMPLETE?location:"";}
const char *http13_error(void){return h.error?h.error:"";}
static int reject(const char *why){
    h.error=why;
    h.state=REJECTED;
    h.size=0;
    if(h.cap&&h.out)h.out[0]=0;
    return -1;
}
static int done(void){h.state=COMPLETE;return 1;}
void http13_reset(char *out,unsigned cap){
    h=(__typeof__(h)){.state=STATUS,.out=out,.cap=cap};
    location[0]=0;
    if(!out||!cap)reject("Missing HTTP output buffer");
    else out[0]=0;
}
static int ascii_lower(int ch){return ch>='A'&&ch<='Z'?ch+32:ch;}
static int eq(const char *s,const char *word){
    while(*s&&ascii_lower(*s)==*word){s++;word++;}
    return !*s&&!*word;
}
static int digit(int ch){return ch>='0'&&ch<='9';}
static int token(int ch){
    int x=ascii_lower(ch);
    if(digit(x)||(x>='a'&&x<='z'))return 1;
    const char *symbols="!#$%&'*+-.^_`|~";
    for(;*symbols;symbols++)if(ch==*symbols)return 1;
    return 0;
}
static int space(int ch){return ch==' '||ch=='\t';}
static char *trim(char *s){
    char *end=s;
    while(*end)end++;
    while(end>s&&space(end[-1]))*--end=0;
    while(space(*s))s++;
    return s;
}
static int redirect(void){
    return h.msg.code>=300&&h.msg.code<400&&h.msg.code!=304;
}
static int status_line(void){
    const char *prefix="HTTP/1.";
    if(h.used<12)return reject("Short HTTP status line");
    for(unsigned i=0;i<7;i++)if(line[i]!=prefix[i])return reject("Expected HTTP/1.x");
    if((line[7]!='0'&&line[7]!='1')||line[8]!=' '||
       line[9]<'1'||line[9]>'5'||!digit(line[10])||!digit(line[11])||
       (line[12]&&line[12]!=' '))return reject("Invalid HTTP status line");
    h.msg.minor=(unsigned)(line[7]-'0');
    h.msg.code=100u*(line[9]-'0')+10u*(line[10]-'0')+(line[11]-'0');
    h.state=FIELDS;
    return 0;
}
static int content_length(char *s){
    /* Duplicate fields, including comma-joined ones, must all agree. */
    for(;;){
        while(space(*s))s++;
        if(!digit(*s))return reject("Invalid Content-Length");
        uint64_t x=0;
        do{
            unsigned d=(unsigned)(*s++-'0');
            if(x>(UINT64_MAX-d)/10u)return reject("Content-Length overflow");
            x=x*10u+d;
        }while(digit(*s));
        if(h.msg.has_length&&h.msg.length!=x)return reject("Conflicting Content-Length");
        h.msg.length=x;h.msg.has_length=1;
        while(space(*s))s++;
        if(!*s)return 0;
        if(*s++!=',')return reject("Invalid Content-Length");
    }
}
static enum media content_type(char *s){
    char *end=s;
    while(*end&&*end!=';')end++;
    *end=0;
    s=trim(s);
#ifdef MC8_AUDIO14
    if(eq(s,"audio/wav")||eq(s,"audio/x-wav")||eq(s,"audio/wave")||eq(s,"audio/vnd.wave"))return WAV14;
    if(eq(s,"audio/mpeg")||eq(s,"audio/mp3")||eq(s,"audio/x-mp3"))return MP3_14;
#endif
    if(eq(s,"text/html")||eq(s,"application/xhtml+xml"))return MARKUP;
    if(eq(s,"text/plain")||eq(s,"application/json")||eq(s,"text/json"))return PLAIN;
    return OTHER;
}
static int field(void){
    char *p=line;
    while(token(*p))p++;
    if(p==line||*p!=':')return reject("Invalid HTTP field");
    *p++=0;
    p=trim(p);
    if(h.state==TRAILERS){
        if(eq(line,"content-length")||eq(line,"transfer-encoding")||
           eq(line,"content-encoding")||eq(line,"content-type")||eq(line,"location"))
            return reject("Forbidden HTTP trailer");
        return 0;
    }
    if(eq(line,"content-length"))return content_length(p);
    if(eq(line,"transfer-encoding")){
        if(!h.msg.minor||h.msg.chunked||!eq(p,"chunked"))
            return reject("Unsupported HTTP transfer encoding");
        h.msg.chunked=1;
    }else if(eq(line,"content-encoding")){
        if(!eq(p,"identity"))h.msg.encoded=1;
    }else if(eq(line,"content-type")){
        if(h.msg.media!=UNKNOWN)return reject("Duplicate HTTP media type");
        h.msg.media=content_type(p);
    }else if(eq(line,"location")&&redirect()){
        if(location[0]||!*p)return reject("Invalid HTTP redirect");
        unsigned n=0;
        for(;*p;p++){
            if((unsigned char)*p<=32||(unsigned char)*p>=127||*p=='\\')
                return reject("Invalid redirect character");
            if(n>=sizeof location-1)return reject("HTTP redirect too long");
            location[n++]=*p;
        }
        location[n]=0;
    }
    return 0;
}
static int body_start(void){
    unsigned code=h.msg.code;
    if(h.msg.has_length&&h.msg.chunked)return reject("Ambiguous HTTP framing");
    if(code==101)return reject("HTTP upgrades unsupported");
    if(code<200||code==204){
        if(h.msg.chunked||h.msg.has_length)return reject("Unexpected HTTP body framing");
        if(code==204)return done();
        if(++h.interim>8)return reject("Too many interim responses");
        h.msg=(__typeof__(h.msg)){0};
        h.state=STATUS;
        return 0;
    }
    /* For a redirect the browser displays a manual navigation option.
       The connection is discarded without processing its response body. */
    if(location[0]||code==304)return done();
    if(h.msg.has_length&&!h.msg.length)return done();
    if(h.msg.encoded)return reject("Compressed HTTP body unsupported");
    if(h.msg.media==OTHER)return reject("Unsupported HTTP media type");
#ifdef MC8_AUDIO14
    if(http13_audio()){
        if(code!=200||h.msg.length>AUDIO14_MAX)return reject("Audio needs HTTP 200 and at most 8192000 bytes");
        h.out=(char*)audio14_web_buffer();
        if(!h.out)return reject("No audio buffer available");
        h.cap=AUDIO14_MAX+1;h.out[0]=0;
    }
#endif
    if(h.msg.chunked)h.state=CHUNK_SIZE;
    else if(h.msg.has_length){
        if(h.msg.length>=h.cap)return reject("HTTP page too large");
        h.left=(unsigned)h.msg.length;
        h.state=BY_LENGTH;
    }else h.state=BY_EOF;
    return 0;
}
static int extensions(char *p){
    while(*p){
        while(space(*p))p++;
        if(*p++!=';')return 0;
        while(space(*p))p++;
        if(!token(*p))return 0;
        while(token(*p))p++;
        while(space(*p))p++;
        if(*p!='=')continue;
        p++;
        while(space(*p))p++;
        if(*p=='"'){
            p++;
            while(*p&&*p!='"'){
                if(*p=='\\'&&!*++p)return 0;
                p++;
            }
            if(!*p)return 0;
            p++;
        }else{
            if(!token(*p))return 0;
            while(token(*p))p++;
        }
    }
    return 1;
}
static int chunk(void){
    char *p=line;
    uint64_t n=0;
    while(*p){
        int x=ascii_lower(*p);
        if(digit(x))x-='0';
        else if(x>='a'&&x<='f')x=x-'a'+10;
        else break;
        /* Previous n was below the unsigned buffer cap. */
        n=n*16+(unsigned)x;
        if(n>=h.cap-h.size)return reject("HTTP page too large");
        p++;
    }
    if(p==line||!extensions(p))return reject("Invalid HTTP chunk size");
    h.left=(unsigned)n;
    h.state=n?CHUNK_DATA:TRAILERS;
    return 0;
}
static int end_line(void){
    line[h.used]=0;
    if(h.state==STATUS)return status_line();
    if(h.state==CHUNK_SIZE)return chunk();
    if(h.used)return field();
    return h.state==TRAILERS?done():body_start();
}
int http13_feed(const unsigned char *p,unsigned n){
    if(h.state==COMPLETE)return 1;
    if(h.state==REJECTED)return -1;
    if(h.state==UNSET||(!p&&n))return reject("Missing HTTP input");
    for(unsigned i=0;i<n;i++){
        unsigned ch=p[i];
        switch(h.state){
        case BY_LENGTH:case BY_EOF:case CHUNK_DATA:
            if(!ch&&!http13_audio())return reject("Unexpected binary HTTP data");
            if(h.size>=h.cap-1)return reject("HTTP page too large");
            h.out[h.size++]=(char)ch;h.out[h.size]=0;
            if(h.state!=BY_EOF&&!--h.left){
                if(h.state==BY_LENGTH)return done();
                h.state=CHUNK_CR;
            }
            break;
        case CHUNK_CR:
            if(ch!='\r')return reject("Missing HTTP chunk delimiter");
            h.state=CHUNK_LF;
            break;
        case CHUNK_LF:
            if(ch!='\n')return reject("Missing HTTP chunk delimiter");
            h.state=CHUNK_SIZE;
            break;
        default:
            if(h.state==CHUNK_SIZE){
                if(++h.overhead>2097152)return reject("Excessive HTTP chunk overhead");
            }else if(++h.headers>32768)return reject("HTTP headers too large");
            if(h.cr){
                if(ch!='\n')return reject("Invalid HTTP line ending");
                int result=end_line();
                h.used=h.cr=0;
                if(result)return result;
            }else if(ch=='\r')h.cr=1;
            else{
                if((ch<32&&ch!='\t')||ch==127)return reject("Invalid HTTP control byte");
                if(h.used>=sizeof line-1)return reject("HTTP line too long");
                line[h.used++]=(char)ch;
            }
            break;
        }
    }
    return 0;
}
int http13_eof(void){
    if(h.state==REJECTED)return -1;
    if(h.state==COMPLETE||h.state==BY_EOF)return done();
    return reject("Incomplete HTTP response");
}
