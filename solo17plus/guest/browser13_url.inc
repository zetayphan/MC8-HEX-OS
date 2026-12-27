/* Visible ASCII URLs with a DNS/IPv4 authority. No credentials,
   backslashes, controls or alternate schemes. */
#define URL_CAP 2048
typedef struct {
    char url[URL_CAP], host[254];
    unsigned path, hash;
    int tls;
} Address;
static unsigned length(const char *s){unsigned n=0;while(s[n])n++;return n;}
static int prefix(const char*s,const char*k){
    while(*k){char b=*s++;if(b>='A'&&b<='Z')b+=32;if(b!=*k++)return 0;}return 1;
}
static int set(char*d,unsigned cap,const char*s){
    unsigned n=length(s);if(n>=cap)return 0;
    for(unsigned i=0;i<=n;i++)d[i]=s[i];return 1;
}
static int add(char*d,unsigned cap,const char*s){
    unsigned n=length(d);return n<cap&&set(d+n,cap-n,s);
}
#define SET(d,s) set(d,sizeof(d),s)
#define ADD(d,s) add(d,sizeof(d),s)
static int clean_url(const char *s){
    for(unsigned i=0;s[i];i++){
        unsigned char c=s[i];
        if(i>=URL_CAP-1||c<=32||c>=127||c=='\\'||c=='<'||c=='>'||c=='"')return 0;
    }
    return 1;
}
static int scheme(const char*s){return prefix(s,"https://")||prefix(s,"http://");}
static int parse(Address *a,const char*s){
    if(!scheme(s)||!clean_url(s))return 0;
    a->tls=prefix(s,"https://");s+=a->tls?8:7;
    unsigned n=0,part=0;
    while(*s&&*s!='/'&&*s!='?'&&*s!='#'&&*s!=':'){
        char c=*s++;
        if(c>='A'&&c<='Z')c+=32;
        if(n>=253)return 0;
        if(c=='.'){
            if(!part||a->host[n-1]=='-')return 0;
            part=0;
        }else{
            if(!(c>='a'&&c<='z')&&!(c>='0'&&c<='9')&&!(c=='-'&&part))return 0;
            if(++part>63)return 0;
        }
        a->host[n++]=c;
    }
    if(!part||a->host[n-1]=='-')return 0;
    a->host[n]=0;
    if(*s==':'){
        const char *port=a->tls?":443":":80";
        if(!prefix(s,port))return 0;
        s+=length(port);if(*s&&*s!='/'&&*s!='?'&&*s!='#')return 0;
    }
    SET(a->url,a->tls?"https://":"http://");ADD(a->url,a->host);
    a->path=length(a->url);
    if(*s!='/')ADD(a->url,"/");
    if(!ADD(a->url,s))return 0;
    /* Resolve literal . and .. segments without changing encoded paths
       or collapsing repeated slashes. Query and fragment stay verbatim. */
    char *p=a->url;unsigned r=a->path,w=r;
    while(p[r]=='/'){
        unsigned l=++r;
        while(p[r]&&p[r]!='?'&&p[r]!='#'&&p[r]!='/')r++;
        if((r-l==1||r-l==2)&&p[l]=='.'&&p[r-1]=='.'){
            if(r-l==2){
                while(w>a->path&&p[w-1]!='/')w--;
                if(w>a->path)w--;
            }
            if(p[r]!='/')p[w++]='/';
        }else{
            p[w++]='/';while(l<r)p[w++]=p[l++];
        }
    }
    while(p[r]&&p[r]!='#')p[w++]=p[r++];
    a->hash=w;
    while(p[r])p[w++]=p[r++];
    p[w]=0;return 1;
}
static int resolve(Address *a,const Address *base,const char *ref){
    if(!*ref||!clean_url(ref))return 0;
    if(scheme(ref))return parse(a,ref);
    if(!base->path)return 0;
    char buf[URL_CAP];unsigned n=base->path;
    if(prefix(ref,"//"))n=base->tls?6:5;
    else if(ref[0]=='#')n=base->hash;
    else if(ref[0]!='/'){
        while(n<base->hash&&base->url[n]!='?')n++;
        if(*ref!='?'){
            for(unsigned i=0;ref[i]&&ref[i]!='/'&&ref[i]!='?'&&ref[i]!='#';i++)if(ref[i]==':')return 0;
            while(n>base->path&&base->url[n-1]!='/')n--;
        }
    }
    for(unsigned i=0;i<n;i++)buf[i]=base->url[i];
    buf[n]=0;return ADD(buf,ref)&&parse(a,buf);
}
