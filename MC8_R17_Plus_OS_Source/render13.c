/* MC-8 R13 document viewer.  Parse inert markup once, retain normalized text
   and style runs, then reflow into rows only when the viewport width changes.
   A link is strictly data.  Only the caller may navigate on an explicit click.
   No allocator, recursive descent, timers, host APIs or subresource fetches. */
#include <stdint.h>
#include "render13.h"
#include "native.h"

enum {
    HTML_BYTES=262144, TEXT_CAP=HTML_BYTES+128, RUN_CAP=9216, FRAG_CAP=32768,
    META_CAP=98304, LINK_CAP=512, TARGET_CAP=768,
    CSS_CAP=128, CSS_BYTES=49152, DEPTH_CAP=64,
    BOLD=1, UNDER=2, STRIKE=4, DOUBLE=8, PRE=16, CENTER=32, RIGHT=64,
    QUOTE=128, CODE=256, INLINE_BOX=512, BULLET=1024, EMPH=2048,
    ALIGNMENT=CENTER|RIGHT,
    PAPER=0xf6f8fb, INK=0x1c2a3d, SEA=0x09639f, SKY=0x70ddff
};
typedef struct {const char *p;unsigned n;} Slice;
typedef struct {uint32_t fg,bg,row_bg;uint16_t flags,link;uint8_t inset;} Face;
typedef struct {Face face;unsigned start;uint8_t gap;} Run;
typedef struct {unsigned start;int y;uint16_t x,n,run;uint8_t scale,h;} Fragment;
typedef struct {unsigned off,pos;} Target;
static struct {
    char title[192],text[TEXT_CAP],meta[META_CAP],search[160];
    unsigned bytes,used,nruns,nfrag,nlinks,ntargets,truncated,cut;
    unsigned match,matchlen;
    unsigned links[LINK_CAP];
    Target targets[TARGET_CAP];
    Run run[RUN_CAP];
    Fragment frag[FRAG_CAP];
    unsigned paper;
    int width,height,scroll,view,margin,edge;
} doc;
static unsigned lower(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
static int space(unsigned c){return c==' '||c=='\t'||c=='\r'||c=='\n'||c=='\f';}
static int alpha(unsigned c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z');}
static int digit(unsigned c){return c>='0'&&c<='9';}
static int namechar(unsigned c){return alpha(c)||digit(c)||c=='-'||c=='_'||c==':';}
static Slice part(Slice s,unsigned i,unsigned end){return (Slice){s.p+i,end-i};}
static Slice trim(Slice s){
    while(s.n&&space(*s.p)){s.p++;s.n--;}
    while(s.n&&space(s.p[s.n-1]))s.n--;
    return s;
}
static int equal(Slice a,Slice b,int fold){
    if(a.n!=b.n)return 0;
    for(unsigned i=0;i<a.n;i++)if(a.p[i]!=b.p[i]&&(!fold||lower(a.p[i])!=lower(b.p[i])))return 0;
    return 1;
}
static int is(Slice a,const char *word){
    unsigned i=0;
    for(;i<a.n&&word[i];i++)if(lower(a.p[i])!=(unsigned)word[i])return 0;
    return i==a.n&&!word[i];
}
static int prefix(Slice a,const char *word){
    for(unsigned i=0;word[i];i++)if(i>=a.n||lower(a.p[i])!=(unsigned)word[i])return 0;
    return 1;
}
static int oneof(Slice a,const char *words){
    while(*words){
        unsigned n=0;while(words[n]&&words[n]!=' ')n++;
        if(equal(a,(Slice){words,n},1))return 1;
        words+=n;if(*words)words++;
    }
    return 0;
}
static unsigned length(const char *p,unsigned max){
    unsigned n=0;if(p)while(n<max&&p[n])n++;
    return n;
}
static int nybble(unsigned c){
    c=lower(c);
    return digit(c)?(int)(c-'0'):c>='a'&&c<='f'?(int)(c-'a'+10):-1;
}
static unsigned numeric(Slice v,unsigned limit,unsigned fallback){
    if(!v.n||!digit(v.p[0]))return fallback;
    unsigned n=0;
    for(unsigned i=0;i<v.n&&digit(v.p[i]);i++){
        n=n*10+(v.p[i]-'0');
        if(n>limit)return fallback;
    }
    return n;
}
static unsigned entity(Slice name){
    if(!name.n)return 0;
    if(name.p[0]=='#'){
        unsigned n=0,base=10,k=1;
        if(name.n>1&&lower(name.p[1])=='x'){base=16;k++;}
        if(k==name.n)return 0;
        for(;k<name.n;k++){
            int d=nybble(name.p[k]);
            if(d<0||(unsigned)d>=base)return 0;
            n=n*base+d;
            if(n>0x10ffff)return 0xfffd;
        }
        return (!n||(n>=0xd800&&n<=0xdfff))?0xfffd:n;
    }
    static const struct {const char *word;uint16_t value;} names[]={
        {"amp",'&'},{"quot",'"'},{"apos",39},{"lt",'<'},{"gt",'>'},{"nbsp",160},
        {"thinsp",8201},{"ensp",8194},{"emsp",8195},{"ndash",8211},{"mdash",8212},
        {"lsquo",8216},{"rsquo",8217},{"ldquo",8220},{"rdquo",8221},{"hellip",8230},
        {"bull",8226},{"middot",183},{"times",215},{"divide",247},{"minus",8722},
        {"larr",8592},{"rarr",8594},{"raquo",187},{"laquo",171},{"copy",169},{"reg",174},
        {"trade",8482},{"deg",176},{"euro",8364},{"pound",163},{"yen",165},{"cent",162},
        {"plusmn",177},{"le",8804},{"ge",8805},{"ne",8800},{"colon",':'},{"sol",'/'},
        {"tab",9},{"newline",10},{"eacute",233},{"auml",228},{"ouml",246},{"uuml",252},
        {"agrave",224},{"aacute",225},{"aring",229},{"ccedil",231},{"ntilde",241}
    };
    for(unsigned i=0;i<sizeof(names)/sizeof(names[0]);i++)if(is(name,names[i].word))return names[i].value;
    return 0;
}
/* Consume one scalar, replacing malformed UTF-8 without ever reading past n. */
static unsigned scalar(Slice s,unsigned *pos,int entities){
    unsigned p=*pos,c=(unsigned char)s.p[p++];
    if(c=='&'&&entities){
        unsigned q=p;
        while(q<s.n&&q-p<20&&(alpha(s.p[q])||digit(s.p[q])||s.p[q]=='#'))q++;
        if(q<s.n&&s.p[q]==';'){
            unsigned e=entity(part(s,p,q));
            if(e){*pos=q+1;return e;}
        }
    }
    *pos=p;
    if(c<128)return c;
    if(c<194||c>244)return 0xfffd;
    unsigned n=c<224?1:c<240?2:3;
    if(n>s.n-p)return 0xfffd;
    unsigned v=c&(0x7fu>>(n+1));
    for(unsigned i=0;i<n;i++){
        unsigned b=(unsigned char)s.p[p+i];
        if((b&192)!=128)return 0xfffd;
        v=(v<<6)|(b&63);
    }
    if((n==2&&v<2048)||(n==3&&v<65536)||v>0x10ffff||(v>=0xd800&&v<=0xdfff))return 0xfffd;
    *pos=p+n;return v;
}
/* The desktop uses a 5x7 ASCII face. Retain punctuation and common accents. */
static const char *glyphs(unsigned c,char single[2]){
    if(c>=32&&c<127){single[0]=c;single[1]=0;return single;}
    if(c>=192&&c<=255){
        const char *s="AAAAAAACEEEEIIIIDNOOOOOxOUUUUYTsaaaaaaaceeeeiiiidnooooo/ouuuuyty";
        single[0]=s[c-192];single[1]=0;return single;
    }
    switch(c){
    case 160:case 8194:case 8195:case 8201:return " ";
    case 169:return "(c)";case 174:return "(R)";case 8482:return "(TM)";
    case 171:return "<<";case 187:return ">>";case 8211:case 8212:case 8722:return "-";
    case 8216:case 8217:return "'";case 8220:case 8221:return "\"";
    case 8226:case 183:return "*";case 8230:return "...";
    case 8592:return "<-";case 8594:return "->";case 8804:return "<=";case 8805:return ">=";
    case 8800:return "!=";case 8364:return "EUR";case 163:return "GBP";case 165:return "JPY";
    case 176:return "deg";case 177:return "+/-";
    case 173:case 8203:case 8204:case 8205:case 65279:return "";
    default:return "?";
    }
}
static unsigned encode(char *p,unsigned v){
    if(v<128){p[0]=(char)v;return 1;}
    unsigned n=v<2048?2:v<65536?3:4;
    for(unsigned i=n-1;i;i--){p[i]=(char)(128+(v&63));v>>=6;}
    p[0]=(char)((n==2?192:n==3?224:240)|v);return n;
}
static int dark(unsigned c){return 3*(c>>16)+6*((c>>8)&255)+(c&255)<1350;}
static unsigned mix(unsigned a,unsigned b){
    return ((a&0xfefefe)>>1)+((b&0xfefefe)>>1);
}
static unsigned accent(unsigned bg){return dark(bg)?SKY:SEA;}
#include "render13_parse.inc"
#include "render13_flow.inc"
