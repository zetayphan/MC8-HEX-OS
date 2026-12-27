#include "render13_css.inc"
typedef struct {Slice tag,attrs;int end;} Tag;
typedef struct {Slice id,cls,style,href,src,anchor,alt,bg,fg,type,value,placeholder,start,align;int hidden,checked;} Attr;
typedef struct {
    Face face;
    Slice tag,id,cls;
    unsigned seq;
    int hidden,block,pad;
} Element;
static Element stack[DEPTH_CAP];
static unsigned depth,css_budget,gap,space_pending;
static Face previous,blank_face;

static int tag_at(Slice s,unsigned *offset,Tag *t){
    unsigned i=*offset+1;
    if(i>=s.n)return 0;
    *t=(Tag){0};
    if(s.p[i]=='!'||s.p[i]=='?'){
        if(i+2<s.n&&s.p[i+1]=='-'&&s.p[i+2]=='-'){
            i+=3;
            while(i+2<s.n&&(s.p[i]!='-'||s.p[i+1]!='-'||s.p[i+2]!='>'))i++;
            *offset=i+2<s.n?i+3:s.n;
        }else{
            while(i<s.n&&s.p[i]!='>')i++;
            *offset=i<s.n?i+1:s.n;
        }
        return 1;
    }
    if(s.p[i]=='/'){t->end=1;i++;}
    if(i>=s.n||!alpha(s.p[i]))return 0;
    unsigned a=i;
    while(i<s.n&&namechar(s.p[i]))i++;
    t->tag=part(s,a,i);
    a=i;int quoted=0;
    for(;i<s.n;i++){
        int c=s.p[i];
        if(quoted){if(c==quoted)quoted=0;}
        else if(c==39||c=='"')quoted=c;
        else if(c=='>')break;
    }
    if(i==s.n){*offset=i;t->tag.n=0;return 1;}
    t->attrs=part(s,a,i);*offset=i+1;return 1;
}
static int rawtag(Slice key){
    return oneof(key,"script style title iframe template object canvas svg math textarea");
}
static Slice take_raw(Slice src,unsigned *pos,Slice tag){
    unsigned start=*pos;
    for(unsigned i=start;i+2+tag.n<src.n;i++){
        if(src.p[i]!='<'||src.p[i+1]!='/')continue;
        unsigned closing=i+2+tag.n;
        if(src.p[closing]!='>'&&!space(src.p[closing]))continue;
        if(!equal(part(src,i+2,closing),tag,1))continue;
        while(closing<src.n&&src.p[closing]!='>')closing++;
        *pos=closing<src.n?closing+1:src.n;
        return part(src,start,i);
    }
    *pos=src.n;
    return part(src,start,src.n);
}
static Attr attributes(Slice body){
    Attr a={0};
    for(unsigned i=0;i<body.n;){
        if(!namechar(body.p[i])){i++;continue;}
        unsigned b=i;
        while(i<body.n&&namechar(body.p[i]))i++;
        Slice k=part(body,b,i),v={0};
        while(i<body.n&&space(body.p[i]))i++;
        if(i<body.n&&body.p[i]=='='){
            i++;
            while(i<body.n&&space(body.p[i]))i++;
            unsigned q=0;
            if(i<body.n&&(body.p[i]==39||body.p[i]=='"'))q=body.p[i++];
            b=i;
            while(i<body.n&&(q?(unsigned char)body.p[i]!=q:!space(body.p[i])))i++;
            v=part(body,b,i);
            if(q&&i<body.n)i++;
        }
#define ATTR(key,member) if(is(k,key)&&!a.member.p){a.member=v;continue;}
        ATTR("src",src) ATTR("id",id) ATTR("class",cls) ATTR("style",style) ATTR("href",href)
        ATTR("name",anchor) ATTR("alt",alt) ATTR("bgcolor",bg) ATTR("color",fg)
        ATTR("type",type) ATTR("value",value) ATTR("placeholder",placeholder)
        ATTR("start",start) ATTR("align",align)
#undef ATTR
        if(is(k,"hidden")||(is(k,"aria-hidden")&&is(v,"true")))a.hidden=1;
        if(is(k,"checked"))a.checked=1;
    }
    return a;
}
static void title_text(Slice s){
    unsigned n=0,blank=0;
    for(unsigned i=0;i<s.n&&n+5<sizeof doc.title;){
        unsigned c=scalar(s,&i,1);
        if(space(c)||c==160){blank=n!=0;continue;}
        if(blank)doc.title[n++]=' ';
        blank=0;char one[2];
        const char *g=glyphs(c,one);
        while(*g)doc.title[n++]=*g++;
    }
    doc.title[n]=0;
}
static void metadata(Slice src){
    for(unsigned i=0;i<src.n;){
        Tag t;
        if(src.p[i]!='<'||!tag_at(src,&i,&t)){i++;continue;}
        if(!t.end&&rawtag(t.tag)){
            Slice content=take_raw(src,&i,t.tag);
            if(is(t.tag,"style"))stylesheet(content);
            else if(is(t.tag,"title")&&!doc.title[0])title_text(content);
        }
    }
}
static int valid_ref(Slice s){
    if(!s.n)return 0;
    for(unsigned i=0;i<s.n;i++){
        unsigned c=(unsigned char)s.p[i];
        if(c<=32||c==127||c=='\\'||c=='"'||c=='<'||c=='>')return 0;
    }
    for(unsigned i=0;i<s.n;i++){
        unsigned c=(unsigned char)s.p[i];
        if(c=='/'||c=='?'||c=='#')return 1;
        if(c==':')return prefix(s,"http://")||prefix(s,"https://");
    }
    return 1;
}
static int stash(Slice source,int link){
    Slice s=trim(source);
    if(!s.n||s.n>6144)return -1;
    unsigned a=doc.used,j=a;
    for(unsigned i=0;i<s.n;){
        unsigned v=scalar(s,&i,1);
        if(v<32||v==127||v==0xfffd||j+5>META_CAP)return -1;
        j+=encode(doc.meta+j,v);
        if(j-a>(link?1023u:255u))return -1;
    }
    if(link&&!valid_ref((Slice){doc.meta+a,j-a}))return -1;
    doc.meta[j]=0;
    doc.used=j+1;
    return (int)a;
}
static void target(Slice id){
    if(id.n&&doc.ntargets<TARGET_CAP){
        int pos=stash(id,0);
        if(pos>=0)doc.targets[doc.ntargets++]=(Target){(unsigned)pos,doc.bytes};
    }
}
static int same(Face a,Face b){
    return a.fg==b.fg&&a.bg==b.bg&&a.row_bg==b.row_bg&&a.link==b.link&&a.inset==b.inset&&a.flags==b.flags;
}
static void output(Face face,char ch){
    if(doc.truncated)return;
    if(doc.bytes>=HTML_BYTES){doc.truncated=1;return;}
    if(!doc.nruns||gap||!same(face,previous)){
        if(doc.nruns==RUN_CAP-1){doc.truncated=1;return;}
        doc.run[doc.nruns++]=(Run){face,doc.bytes,(uint8_t)gap};
        previous=face;gap=0;
    }
    doc.text[doc.bytes++]=ch;
}
static void linebreak(unsigned pixels){
    space_pending=0;
    if(!doc.bytes)return;
    if(doc.text[doc.bytes-1]!='\n')output(previous,'\n');
    if(gap<pixels)gap=pixels;
}
static void emit(Face f,const char *s){
    if(space_pending&&*s){
        if(*s!=' '&&doc.text[doc.bytes-1]!=' ')output(blank_face,' ');
        space_pending=0;
    }
    while(*s)output(f,*s++);
}
static void content(Face f,Slice src,int entities){
    for(unsigned i=0;i<src.n&&!doc.truncated;){
        unsigned c=scalar(src,&i,entities);
        if(space(c)||c==160){
            if(f.flags&PRE){
                if(c=='\r'&&i<src.n&&src.p[i]=='\n')i++;
                if(c=='\t')emit(f,"    ");
                else output(f,c=='\n'||c=='\r'?'\n':' ');
            }else if(doc.bytes&&doc.text[doc.bytes-1]!='\n'){
                space_pending=1;blank_face=f;
            }
            continue;
        }
        if(c<32||c==127){if(!entities)emit(f,"?");continue;}
        char one[2];emit(f,glyphs(c,one));
    }
}
static int block(Slice t){
    return oneof(t,"html body main header footer nav article section div p aside h1 h2 h3 h4 h5 h6 center blockquote pre address ul ol li dl dt dd form fieldset table caption thead tfoot tbody tr figure figcaption details summary");
}
static void pop(void){
    if(!depth)return;
    Element *e=stack+depth--;
    if(e->block&&!e->hidden)linebreak(e->pad);
}
static void close_tag(Slice tag){
    unsigned k=depth;
    while(k&&!equal(tag,stack[k].tag,1))k--;
    if(k)while(depth>=k)pop();
}
static void implicit_close(Slice t){
    if(is(t,"li")||oneof(t,"td th tr dt dd")){
        const char *stop=is(t,"li")?"ul ol":oneof(t,"dt dd")?"dl":is(t,"tr")?"table":"tr table";
        const char *peers=is(t,"li")?"li":oneof(t,"dt dd")?"dt dd":is(t,"tr")?"tr":"td th";
        for(unsigned d=depth;d;d--){
            if(oneof(stack[d].tag,stop))break;
            if(oneof(stack[d].tag,peers)){while(depth>=d)pop();break;}
        }
    }
    if(block(t)&&is(stack[depth].tag,"p"))pop();
    if(is(t,"a"))close_tag(t);
}
static int match_style(Selector q,Slice tag,Slice id,Slice cls){
    unsigned estimate=1+(q.cls.n?cls.n:0);
    if(estimate>css_budget){css_budget=0;return 0;}
    css_budget-=estimate;
    return matches(q,tag,id,cls);
}
static void cascade(Element *e,const Attr *a){
    Face *f=&e->face;
    unsigned old=f->bg,oldfg=f->fg;
    if(a->bg.n)color(a->bg,&f->bg);
    if(a->fg.n)color(a->fg,&f->fg);
    if(is(a->align,"center"))f->flags=(f->flags&~ALIGNMENT)|CENTER;
    if(is(a->align,"right"))f->flags=(f->flags&~ALIGNMENT)|RIGHT;
    for(unsigned i=0;i<nrules&&css_budget;i++){
        Rule *r=rules+i;
        if(!match_style(r->near,e->tag,e->id,e->cls))continue;
        if(r->parent.spec){
            unsigned d=depth;
            while(d&&!match_style(r->parent,stack[d].tag,stack[d].id,stack[d].cls))d--;
            if(!d)continue;
        }
        apply(f,&e->hidden,r->p);
    }
    if(a->style.n)apply(f,&e->hidden,properties(a->style));
    if(e->hidden)return;
    if(f->fg==f->bg||(oldfg==f->fg&&dark(old)!=dark(f->bg)&&dark(f->bg)==dark(f->fg)))
        f->fg=dark(f->bg)?0xe2edf6:INK;
    if(e->block)f->row_bg=f->bg;
    if(is(e->tag,"body")||is(e->tag,"html"))doc.paper=f->bg;
}
static void indent(Face *f,unsigned px){f->inset=f->inset>120?126:f->inset+px;}
static void begin(Tag tag){
    Slice t=tag.tag;
    int empty=oneof(t,"area base br col embed hr img input link meta param source track wbr");
    int audio=is(t,"audio"),source=is(t,"source")&&depth&&is(stack[depth].tag,"audio");
    if(!source&&oneof(t,"area base col embed link meta param source track wbr"))return;
    implicit_close(t);
    if(depth==DEPTH_CAP-1){doc.truncated=1;return;}
    Attr a=attributes(tag.attrs);
    Element e={.face=stack[depth].face,.tag=t,.id=a.id,.cls=a.cls,.block=block(t),
               .hidden=stack[depth].hidden||a.hidden};
    Face *f=&e.face;
    if(is(t,"input")&&is(a.type,"hidden"))return;
    if(oneof(t,"h1 h2 h3 h4 h5 h6")){
        f->flags|=BOLD;e.pad=5;
        if(is(t,"h1")||is(t,"h2"))f->flags|=DOUBLE;
    }else if(oneof(t,"strong b th dt summary legend"))f->flags|=BOLD;
    else if(oneof(t,"i em cite address"))f->flags|=EMPH;
    else if(oneof(t,"ins u"))f->flags|=UNDER;
    else if(oneof(t,"del s strike"))f->flags|=STRIKE;
    else if(is(t,"mark")){f->bg=0xffe199;f->fg=0x3b2c0f;}
    else if(is(t,"center"))f->flags=(f->flags&~ALIGNMENT)|CENTER;
    else if(is(t,"blockquote")){indent(f,14);f->flags|=QUOTE;e.pad=6;}
    else if(is(t,"dd"))indent(f,16);
    else if(is(t,"p"))e.pad=6;
    else if(oneof(t,"code kbd samp pre")){
        f->flags|=CODE;
        if(is(t,"pre")){f->flags|=PRE;indent(f,8);e.pad=6;}
        f->bg=dark(f->bg)?0x1c3147:0xe5edf4;
    }else if(oneof(t,"ul ol")){indent(f,14);e.seq=numeric(a.start,999999,1);e.pad=4;}
    else if(is(t,"a")&&a.href.n){
        f->fg=accent(f->bg);f->flags|=UNDER;
    }else if(oneof(t,"button input")){
        f->flags|=INLINE_BOX;
        f->bg=dark(f->bg)?0x1f415e:0xdce9f6;
        f->fg=dark(f->bg)?0xd2edff:0x194c77;
    }
    if(!e.hidden)cascade(&e,&a);
    if(!e.hidden){
        if(e.block)linebreak(oneof(t,"h1 h2 h3 h4 h5 h6")?11:e.pad);
        target(a.id);
        /* Never preload subresources. Each candidate is an ordinary link,
           subject to the same scheme checks and user navigation as anchors. */
        if((audio||source)&&a.src.n&&doc.nlinks<LINK_CAP){
            int saved=stash(a.src,1);
            if(saved>=0){
                Face button=*f;button.flags|=UNDER|BOLD;
                button.fg=accent(button.bg);
                doc.links[doc.nlinks++]=saved;button.link=doc.nlinks;
                emit(button,"[ Open audio ]");emit(*f," ");
            }
        }
        if(is(t,"a")){
            target(a.anchor);
            int saved=a.href.n&&doc.nlinks<LINK_CAP?stash(a.href,1):-1;
            if(saved>=0){
                doc.links[doc.nlinks++]=saved;f->link=doc.nlinks;
            }else if(a.href.n){f->flags&=~UNDER;f->fg=stack[depth].face.fg;f->link=0;}
        }
        if(is(t,"br")){space_pending=0;output(*f,'\n');}
        else if(is(t,"hr")){linebreak(4);output(*f,1);linebreak(5);}
        else if(is(t,"li")){
            unsigned d=depth;while(d&&!oneof(stack[d].tag,"ul ol"))d--;
            Face mark=*f;mark.fg=accent(mark.bg);mark.flags|=BOLD|BULLET;
            if(d&&is(stack[d].tag,"ol")){
                char rev[12];unsigned n=0,k=stack[d].seq++;
                do{rev[n++]='0'+k%10;k/=10;}while(k);
                while(n)output(mark,rev[--n]);
                emit(mark,". ");
            }else emit(mark,"* ");
        }else if(oneof(t,"td th")&&doc.bytes&&doc.text[doc.bytes-1]!='\n'){
            Face div=*f;div.fg=accent(div.bg);emit(div,"  |  ");
        }else if(is(t,"img")&&a.alt.n){
            Face alt=*f;alt.flags|=EMPH;
            emit(alt,"[");content(alt,a.alt,1);emit(alt,"]");
        }else if(is(t,"input")){
            if(oneof(a.type,"checkbox radio"))emit(*f,a.checked?"[x]":"[ ]");
            else{
                emit(*f,"[ ");
                if(is(a.type,"password"))emit(*f,"Password");
                else if(a.value.n)content(*f,a.value,1);
                else if(a.placeholder.n)content(*f,a.placeholder,1);
                else if(is(a.type,"submit"))emit(*f,"Submit");
                else emit(*f,"Input");
                emit(*f," ]");
            }
        }
    }
    if(!empty)stack[++depth]=e;
}
static void parse(Slice src,int plain){
    Face base={.fg=INK,.bg=PAPER,.row_bg=PAPER};
    space_pending=gap=depth=nrules=css_bytes=0;
    css_budget=8000000;
    stack[0]=(Element){.face=base};
    if(plain){base.flags=PRE;content(base,src,0);return;}
    metadata(src);
    int head=0;
    for(unsigned i=0;i<src.n&&!doc.truncated;){
        if(src.p[i]!='<'){
            unsigned a=i;
            while(i<src.n&&src.p[i]!='<')i++;
            if(!head&&!stack[depth].hidden)content(stack[depth].face,part(src,a,i),1);
            continue;
        }
        Tag t;
        if(!tag_at(src,&i,&t)){
            if(!head&&!stack[depth].hidden)emit(stack[depth].face,"<");
            i++;continue;
        }
        if(!t.tag.n)continue;
        if(!t.end&&rawtag(t.tag)){
            Slice raw=take_raw(src,&i,t.tag);
            if(!head&&!stack[depth].hidden&&is(t.tag,"textarea")){
                Attr a=attributes(t.attrs);
                Element box={.face=stack[depth].face,.tag=t.tag,.id=a.id,.cls=a.cls,
                             .block=1,.hidden=a.hidden};
                box.face.flags|=PRE|CODE;
                if(!box.hidden)cascade(&box,&a);
                if(!box.hidden){
                    linebreak(3);target(a.id);content(box.face,raw,1);linebreak(3);
                }
            }
            continue;
        }
        if(is(t.tag,"head")){head=!t.end;continue;}
        if(is(t.tag,"body"))head=0;
        if(head&&!oneof(t.tag,"link meta base"))head=0;
        if(head)continue;
        if(t.end)close_tag(t.tag);
        else begin(t);
    }
}
