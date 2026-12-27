/* Parse a deliberately small CSS grammar without evaluating functions or URLs.
   Only the style block scratch and per-tag slices exist during load. */
enum {FG_SET=1,BG_SET=2,HIDE=4};
typedef struct {unsigned fg,bg;uint16_t set,on,off;} Properties;
typedef struct {Slice tag,id,cls;unsigned spec;} Selector;
typedef struct {Selector near,parent;Properties p;} Rule;
static Rule rules[CSS_CAP];
static char css[CSS_BYTES];
static unsigned nrules,css_bytes;
static int color(Slice value,unsigned *out){
    value=trim(value);
    if(!value.n)return 0;
    if(value.p[0]=='#'&&(value.n==4||value.n==7)){
        unsigned n=0;
        for(unsigned i=1;i<value.n;i++){
            int d=nybble(value.p[i]);if(d<0)return 0;
            n=value.n==4?(n<<8)|d*17:(n<<4)|d;
        }
        *out=n;return 1;
    }
    if(prefix(value,"rgb(")&&value.p[value.n-1]==')'){
        unsigned n=0,p=4;
        for(unsigned j=0;j<3;j++){
            while(p<value.n&&space(value.p[p]))p++;
            unsigned a=p;
            while(p<value.n&&digit(value.p[p]))p++;
            unsigned v=numeric(part(value,a,p),255,256);
            if(v>255)return 0;
            n=n*256+v;
            while(p<value.n&&space(value.p[p]))p++;
            if(p>=value.n||value.p[p++]!=(j==2?')':','))return 0;
        }
        if(p!=value.n)return 0;
        *out=n;return 1;
    }
    static const struct {const char *s;unsigned c;} palette[]={
        {"black",0},{"silver",0xc0c0c0},{"gray",0x808080},{"grey",0x808080},
        {"white",0xffffff},{"maroon",0x800000},{"red",0xff0000},{"purple",0x800080},
        {"fuchsia",0xff00ff},{"green",0x008000},{"lime",0x00ff00},{"olive",0x808000},
        {"yellow",0xffff00},{"navy",0x000080},{"blue",0x0000ff},{"teal",0x008080},
        {"aqua",0xffff},{"orange",0xffa500},{"cyan",0xffff},{"pink",0xffc0cb},
        {"coral",0xff7f50},{"gold",0xffd700},{"tomato",0xff6347},{"indigo",0x4b0082},
        {"darkblue",0x8b},{"whitesmoke",0xf5f5f5},{"ivory",0xfffff0},{"steelblue",0x4682b4},
        {"rebeccapurple",0x663399},{"lightgray",0xd3d3d3},{"darkgray",0xa9a9a9}
    };
    for(unsigned i=0;i<sizeof(palette)/sizeof(palette[0]);i++)
        if(is(value,palette[i].s)){*out=palette[i].c;return 1;}
    return 0;
}
static void flags(Properties *p,unsigned clear,unsigned bits){
    p->off|=clear;p->on=(p->on&~clear)|bits;
}
static Properties properties(Slice s){
    Properties p={0};
    for(unsigned i=0;i<s.n;){
        unsigned a=i;
        while(i<s.n&&s.p[i]!=':'&&s.p[i]!=';')i++;
        Slice key=trim(part(s,a,i));
        if(i==s.n||s.p[i++]==';')continue;
        a=i;
        while(i<s.n&&s.p[i]!=';')i++;
        unsigned end=i;
        if(i<s.n)i++;
        for(unsigned j=a;j<end;j++)if(s.p[j]=='!'){end=j;break;}
        Slice v=trim(part(s,a,end));
        if(!v.n||v.n>96||key.n>32)continue;
        if(is(key,"color")){
            if(color(v,&p.fg))p.set|=FG_SET;
        }else if(is(key,"background-color")||is(key,"background")){
            if(color(v,&p.bg))p.set|=BG_SET;
        }else if(is(key,"font-weight")){
            if(oneof(v,"bold bolder 600 700 800 900"))flags(&p,BOLD,BOLD);
            else if(oneof(v,"normal lighter 400"))flags(&p,BOLD,0);
        }else if(is(key,"text-decoration")){
            if(is(v,"none"))flags(&p,STRIKE|UNDER,0);
            else if(is(v,"underline"))flags(&p,STRIKE|UNDER,UNDER);
            else if(is(v,"line-through"))flags(&p,STRIKE|UNDER,STRIKE);
        }else if(is(key,"text-align")){
            if(is(v,"center"))flags(&p,ALIGNMENT,CENTER);
            if(is(v,"right")||is(v,"end"))flags(&p,ALIGNMENT,RIGHT);
            if(is(v,"left")||is(v,"start"))flags(&p,ALIGNMENT,0);
        }else if(is(key,"font-size")){
            if(oneof(v,"xx-large x-large large 2em 2rem 1.5em 1.5rem"))flags(&p,DOUBLE,DOUBLE);
            else if(oneof(v,"small medium smaller"))flags(&p,DOUBLE,0);
            else if(v.n>2&&is(part(v,v.n-2,v.n),"px"))flags(&p,DOUBLE,numeric(v,999,0)>=19?DOUBLE:0);
        }else if(is(key,"white-space"))flags(&p,PRE,oneof(v,"pre pre-wrap break-spaces")?PRE:0);
        else if((is(key,"display")&&is(v,"none"))||(is(key,"visibility")&&is(v,"hidden")))p.set|=HIDE;
    }
    return p;
}
static void apply(Face *f,int *hide,Properties p){
    if(p.set&FG_SET)f->fg=p.fg;
    if(p.set&BG_SET)f->bg=p.bg;
    if(p.set&HIDE)*hide=1;
    f->flags=(f->flags&~p.off)|p.on;
}
static int selector(Slice s,Selector *out){
    if(!s.n||s.n>96)return 0;
    unsigned i=0;
    if(s.p[0]=='*')i++;
    else if(alpha(s.p[0])){
        while(i<s.n&&namechar(s.p[i])&&s.p[i]!=':')i++;
        out->tag=part(s,0,i);out->spec++;
    }
    while(i<s.n){
        unsigned kind=s.p[i++],a=i;
        while(i<s.n&&namechar(s.p[i])&&s.p[i]!=':')i++;
        if(a==i)return 0;
        if(kind=='#'&&!out->id.n){out->id=part(s,a,i);out->spec+=100;}
        else if(kind=='.'&&!out->cls.n){out->cls=part(s,a,i);out->spec+=10;}
        else return 0;
    }
    return 1;
}
static int matches(Selector q,Slice tag,Slice id,Slice cls){
    if(q.tag.n&&!equal(q.tag,tag,1))return 0;
    if(q.id.n&&!equal(q.id,id,0))return 0;
    if(q.cls.n){
        for(unsigned i=0;i<cls.n;){
            if(space(cls.p[i])){i++;continue;}
            unsigned a=i;
            while(i<cls.n&&!space(cls.p[i]))i++;
            if(equal(q.cls,part(cls,a,i),0))return 1;
        }
        return 0;
    }
    return 1;
}
static unsigned priority(const Rule *r){return r->near.spec+r->parent.spec;}
static void insert_rule(Slice sel,Properties p){
    if(nrules==CSS_CAP||!sel.n||sel.n>192)return;
    Rule r={.p=p};
    unsigned k=0;
    while(k<sel.n&&!space(sel.p[k]))k++;
    if(k<sel.n){
        if(!selector(part(sel,0,k),&r.parent))return;
        sel=trim(part(sel,k,sel.n));
    }
    if(!selector(sel,&r.near))return;
    unsigned i=nrules++;
    while(i&&priority(&rules[i-1])>priority(&r)){rules[i]=rules[i-1];i--;}
    rules[i]=r;
}
static void stylesheet(Slice raw){
    unsigned off=css_bytes;
    for(unsigned i=0;i<raw.n&&css_bytes<CSS_BYTES;){
        if(i+1<raw.n&&raw.p[i]=='/'&&raw.p[i+1]=='*'){
            i+=2;
            while(i+1<raw.n&&(raw.p[i]!='*'||raw.p[i+1]!='/'))i++;
            i+=2;
        }else css[css_bytes++]=raw.p[i++];
    }
    Slice s={css+off,css_bytes-off};
    for(unsigned i=0;i<s.n&&nrules<CSS_CAP;){
        unsigned a=i;
        while(i<s.n&&s.p[i]!='{')i++;
        if(i==s.n)break;
        Slice names=trim(part(s,a,i++));
        a=i;unsigned depth=1;
        while(i<s.n&&depth){
            if(s.p[i]=='{')depth++;
            if(s.p[i]=='}')depth--;
            i++;
        }
        if(depth)break;
        if(!names.n||names.p[0]=='@')continue;
        Properties p=properties(part(s,a,i-1));
        if(!p.set&&!p.off)continue;
        for(unsigned j=0;j<names.n&&nrules<CSS_CAP;){
            unsigned start=j;
            while(j<names.n&&names.p[j]!=',')j++;
            insert_rule(trim(part(names,start,j)),p);j++;
        }
    }
}
