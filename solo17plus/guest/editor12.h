#ifndef MC8_EDITOR12_H
#define MC8_EDITOR12_H
/* Both native editors use byte offsets, and move by UTF-8 code point.
   Commands and mouse events share the same selection. The caller owns
   persistence, undo, program counter and keyboard focus. */
#ifdef MC8_R11
extern char mc12_shared_clipboard[200001];
#else
static char mc12_shared_clipboard[200001];
#endif
typedef struct {
    unsigned pos,anchor,top,left,enabled,finding,missing;
    char query[96];
} Edit12;
typedef void (*EdRecord)(void *owner,unsigned a,unsigned b,const char *insert,unsigned n);
enum { ED_NONE,ED_USED,ED_EDIT,ED_SAVE,ED_UNDO,ED_REDO,ED_RUN,ED_STEP,ED_BACK,ED_TO,ED_BREAK,ED_PREV,ED_NEXT,ED_FULL };
static unsigned edlen(const char *s){unsigned n=0;while(s[n])n++;return n;}
static unsigned edprev(const char *s,unsigned p){
    if(p){p--;while(p&&((unsigned char)s[p]&192)==128)p--;}
    return p;
}
static unsigned ednext(const char *s,unsigned p){
    if(s[p]){p++;while(((unsigned char)s[p]&192)==128)p++;}
    return p;
}
static unsigned edstart(const char *s,unsigned p){while(p&&s[p-1]!='\n')p--;return p;}
static unsigned edend(const char *s,unsigned p){while(s[p]&&s[p]!='\n')p++;return p;}
static unsigned edrow(const char *s,unsigned p){unsigned r=0;while(p)r+=s[--p]=='\n';return r;}
static unsigned edcol(const char *s,unsigned p){
    unsigned col=0;for(unsigned j=edstart(s,p);j<p;j=ednext(s,j))col++;
    return col;
}
static unsigned edwhere(const char *s,unsigned row,unsigned col){
    unsigned p=0;
    while(s[p]&&row)if(s[p++]=='\n')row--;
    while(col&&s[p]&&s[p]!='\n'){p=ednext(s,p);col--;}
    return p;
}
static void edbound(Edit12 *e,const char *s){
    unsigned n=edlen(s);
    if(e->pos>n)e->pos=n;
    if(e->anchor>n)e->anchor=n;
    while(e->pos&&((unsigned char)s[e->pos]&192)==128)e->pos--;
    while(e->anchor&&((unsigned char)s[e->anchor]&192)==128)e->anchor--;
}
static int edword(char c){return (c>='a'&&c<='z')||(c>='A'&&c<='Z')||c=='_'||(c>='0'&&c<='9');}
static unsigned edlow(Edit12 *e){return e->anchor<e->pos?e->anchor:e->pos;}
static unsigned edhigh(Edit12 *e){return e->anchor>e->pos?e->anchor:e->pos;}
static unsigned edlower(unsigned char c){return c>='A'&&c<='Z'?c+32:c;}
static int edfind(Edit12 *e,const char *s){
    unsigned len=edlen(s),n=edlen(e->query);
    if(!n)return 0;
    for(unsigned i=0;i<=len;i++){
        unsigned j=(edhigh(e)+i)%(len+1),k=0;
        if(j+n>len)continue;
        while(k<n&&edlower(s[j+k])==edlower(e->query[k]))k++;
        if(k==n){e->pos=j+n;e->anchor=j;e->missing=0;return 1;}
    }
    e->missing=1;return 0;
}
static int edreplace(Edit12 *e,char *s,unsigned cap,const char *insert,EdRecord before,void *owner){
    unsigned a=edlow(e),b=edhigh(e),len=edlen(s),n=edlen(insert);
    if(!n&&a==b)return ED_USED;
    if(len-(b-a)+n>=cap)return ED_FULL;
    before(owner,a,b,insert,n);
    if(a+n>b){for(unsigned i=len+1;i>b;){--i;s[i-b+a+n]=s[i];}}
    else if(a+n<b){for(unsigned i=b;i<=len;i++)s[i-b+a+n]=s[i];}
    if(n)memcpy(s+a,insert,n);
    e->pos=e->anchor=a+n;e->missing=0;
    return ED_EDIT;
}
static int edpress(Edit12 *e,char *s,unsigned cap,unsigned scan,unsigned mods,char ch,EdRecord before,void *owner){
    unsigned k=scan&255,ctrl=mods&2,shift=mods&1;
    if(!e->enabled||!k||k>=128||k==29||k==42||k==54||k==56||k==58||k==69||k==70)return ED_NONE;
    edbound(e,s);e->missing=0;
    if(e->finding){
        unsigned n=edlen(e->query);
        if(k==1)e->finding=0;
        else if(k==28){e->finding=0;edfind(e,s);}
        else if(k==14&&n)e->query[edprev(e->query,n)]=0;
        else if(!ctrl&&ch>=32&&n+1<sizeof e->query){e->query[n]=ch;e->query[n+1]=0;}
        return ED_USED;
    }
    if(k==1){e->enabled=0;return ED_USED;}
    if(k==0x43)return ctrl?ED_BREAK:ED_TO;
    if(k==0x44)return shift?ED_BACK:ED_STEP;
    if(ctrl){
        switch(k){
        case 0x1e:e->anchor=0;e->pos=edlen(s);return ED_USED;
        case 0x1f:return ED_SAVE;
        case 0x1c:return ED_RUN;
        case 0x21:e->finding=1;e->query[0]=0;return ED_USED;
        case 0x22:edfind(e,s);return ED_USED;
        case 0x2c:return shift?ED_REDO:ED_UNDO;
        case 0x15:return ED_REDO;
        case 0x49:return ED_PREV;
        case 0x51:return ED_NEXT;
        case 0x2e:case 0x2d:{
            unsigned a=edlow(e),n=edhigh(e)-a;
            if(!n)return ED_USED;
            memcpy(mc12_shared_clipboard,s+a,n);mc12_shared_clipboard[n]=0;
            return k==0x2d?edreplace(e,s,cap,"",before,owner):ED_USED;
        }
        case 0x2f:if(!*mc12_shared_clipboard)return ED_USED;return edreplace(e,s,cap,mc12_shared_clipboard,before,owner);
        }
    }
    unsigned p=e->pos;
    switch(k){
    case 0x47:p=ctrl?0:edstart(s,p);break;
    case 0x4f:p=ctrl?edlen(s):edend(s,p);break;
    case 0x4b:
        if(!shift&&e->pos!=e->anchor)p=edlow(e);
        else if(ctrl){while(p&&!edword(s[p-1]))p=edprev(s,p);while(p&&edword(s[p-1]))p=edprev(s,p);}
        else p=edprev(s,p);
        break;
    case 0x4d:
        if(!shift&&e->pos!=e->anchor)p=edhigh(e);
        else if(ctrl){while(edword(s[p]))p=ednext(s,p);while(s[p]&&!edword(s[p]))p=ednext(s,p);}
        else p=ednext(s,p);
        break;
    case 0x48:case 0x50:case 0x49:case 0x51:{
        int row=(int)edrow(s,p)+(k==0x48?-1:k==0x50?1:k==0x49?-10:10);
        p=edwhere(s,row<0?0:row,edcol(s,p));break;
    }
    case 0x53:case 14:
        if(e->anchor==p)e->anchor=k==14?edprev(s,p):ednext(s,p);
        return edreplace(e,s,cap,"",before,owner);
    case 15:
        if(shift){
            unsigned a=edstart(s,p),n=0;
            while(n<2&&s[a+n]==' ')n++;
            if(!n)return ED_USED;
            e->anchor=a;e->pos=a+n;
            return edreplace(e,s,cap,"",before,owner);
        }
        return edreplace(e,s,cap,"  ",before,owner);
    case 28:{
        char indent[67]="\n";unsigned i=edstart(s,edlow(e)),n=1;
        while(i<edlow(e)&&n<65&&(s[i]==' '||s[i]=='\t'))indent[n++]=s[i++];
        indent[n]=0;return edreplace(e,s,cap,indent,before,owner);
    }
    default:
        if(!ctrl&&scan<128&&ch>=32&&ch<=126){char one[2]={ch,0};return edreplace(e,s,cap,one,before,owner);}
        return k>=59&&k<=68?ED_NONE:ED_USED;
    }
    e->pos=p;if(!shift)e->anchor=p;
    return ED_USED;
}
static unsigned edtoken(const char *s,unsigned p,unsigned *end){
    unsigned i=p;char c=s[i++];
    *end=i;
    if(c=='#'||(c=='/'&&s[i]=='/')){*end=edend(s,p);return 0x7494a8;}
    if(c=='\''||c=='"'){
        while(s[i]&&s[i]!='\n'){
            char a=s[i++];if(a==c)break;
            if(a=='\\'&&s[i]&&s[i]!='\n')i++;
        }
        *end=i;return 0xf6c982;
    }
    if(edword(c)){
        while(edword(s[i]))i++;
        *end=i;
        if(c>='0'&&c<='9')return 0xb1a3ff;
        const char *const words[]={"let","print","if","else","end","repeat","read","return","func","function","assert","var","const","for","while","def","transform"};
        for(unsigned w=0;w<sizeof words/sizeof *words;w++){
            const char *k=words[w];unsigned j=0;
            while(k[j]&&p+j<i&&edlower(s[p+j])==(unsigned)k[j])j++;
            if(!k[j]&&p+j==i)return 0x62e1ce;
        }
        if(s[i]=='(')return 0x80bcff;
    }
    return 0xd8e6f3;
}
static void edpaint(Edit12 *e,const char *s,int x,int y,int w,int h,const char *title,const uint8_t *breaks,unsigned maxline){
    if(w<110||h<36)return;
    edbound(e,s);
    unsigned rows=(h-20)/13,cols=(w-44)/6;
    unsigned line=edrow(s,e->pos),col=edcol(s,e->pos);
    if(line<e->top)e->top=line;
    if(line>=e->top+rows)e->top=line+1-rows;
    if(col<e->left)e->left=col;
    if(col>=e->left+cols)e->left=col+1-cols;
    rect(x,y,w,h,0x091728);rect(x,y,w,17,0x193550);
    char label[140];unsigned m=0;
    if(e->finding){native_text(x+6,y+5,"Find",1,0xfac781);title=e->query;}
    else if(e->missing)title="No match";
    int px=e->finding?39:6;
    while(title[m]&&m<sizeof label-1&&px+6*((int)m+1)<w-(w>=280?160:84)){label[m]=title[m];m++;}
    label[m]=0;native_text(x+px,y+5,label,1,0x84f5db);
    if(w>=280)native_text(x+w-151,y+5,"Esc exit",1,0xa4bfda);
    native_num(x+w-75,y+5,line+1,1,0xb8e4ff);
    native_num(x+w-32,y+5,col+1,1,0xb8e4ff);
    unsigned p=edwhere(s,e->top,0);
    for(unsigned r=0;r<rows;r++){
        int yy=y+22+13*r;unsigned row=e->top+r;
        if(row==line)rect(x+2,yy-2,w-4,12,0x15334e);
        native_num(x+5,yy,row+1,1,breaks&&row+1<=maxline&&breaks[row+1]?0xff7777:0x829ab6);
        unsigned end=p,color=0;
        for(unsigned j=0;s[p]&&s[p]!='\n';j++,p=ednext(s,p)){
            if(p>=end)color=edtoken(s,p,&end);
            if(j<e->left||j>=e->left+cols)continue;
            int xx=x+39+6*(j-e->left);
            if(p>=edlow(e)&&p<edhigh(e))rect(xx,yy-2,6,12,0x38618a);
            char a[2]={s[p]=='\t'?' ':s[p]>=32&&s[p]<=126?s[p]:'?',0};
            native_text(xx,yy,a,1,color);
        }
        if(row==line)rect(x+38+6*(col-e->left),yy-2,1,12,0x79ffce);
        if(!s[p])break;
        p++;
    }
}
static void edpick(Edit12 *e,const char *s,int x,int y){
    if(y<20||x<32)return;
    e->enabled=1;e->finding=0;
    e->anchor=e->pos=edwhere(s,e->top+(y-20)/13,e->left+(x>=39?(x-36)/6:0));
}
#endif
