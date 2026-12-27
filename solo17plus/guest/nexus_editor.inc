/* R10 direct editing. Keep the last 128 transactions in a bounded delta
   journal. The existing whole-tab undo remains available to the shell. */
typedef struct {unsigned off,lo,removed,added,anchor,pos;} NxDelta;
static struct {
    NxDelta e[128];unsigned n,index,applying;
    char data[512*1024];
} journal;
static char search_term[101];
#ifdef MC8_R11
extern char mc12_shared_clipboard[200001];
#define clipboard mc12_shared_clipboard
_Static_assert(sizeof clipboard==NX_MAX_SOURCE,"clipboard size");
#else
static char clipboard[NX_MAX_SOURCE];
#endif
static unsigned editing,indent_width=2,first_row,left_col,query_input;
#include "nexus_settings12.inc"
static unsigned suggest_count,suggest_choice,suggest_begin;
typedef struct {const char *word;unsigned n;} NxSuggestion;
static NxSuggestion suggestions[30];
static const char *suggestion(unsigned i){
    NxSuggestion hit=suggestions[i];
    memcpy(nx_scratch,hit.word,hit.n);nx_scratch[hit.n]=0;return nx_scratch;
}
static void editor_reset(void){
    suggest_count=query_input=0;
    if(!journal.applying){journal.n=journal.index=0;first_row=left_col=0;}
    cursor_limit(draft(),nx.source);
}
static unsigned sel_begin(void){Document *d=draft();return d->pos<d->anchor?d->pos:d->anchor;}
static unsigned sel_end(void){Document *d=draft();return d->pos>d->anchor?d->pos:d->anchor;}
static unsigned line_start(unsigned p){while(p&&nx.source[p-1]!='\n')p--;return p;}
static unsigned line_end(unsigned p){while(nx.source[p]&&nx.source[p]!='\n')p++;return p;}
static unsigned row_of(unsigned p){
    unsigned row=0;for(unsigned i=0;i<p;i++)if(nx.source[i]=='\n')row++;
    return row;
}
static unsigned row_start(unsigned row){
    unsigned p=0;
    while(row&&nx.source[p])if(nx.source[p++]=='\n')row--;
    return p;
}
static unsigned col_of(unsigned p){
    unsigned col=0;
    for(unsigned i=line_start(p);i<p;i=char_next(nx.source,i))col++;
    return col;
}
static unsigned at_col(unsigned p,unsigned col){
    while(col&&nx.source[p]&&nx.source[p]!='\n'){p=char_next(nx.source,p);col--;}
    return p;
}
static void move_to(unsigned p,int selecting){
    draft()->pos=p;if(!selecting)draft()->anchor=p;
}
static void apply_change(unsigned lo,unsigned removed,const char *s,unsigned n){
    unsigned end=length(nx.source)+1;
    checkpoint_editor();
    if(n>removed){
        unsigned diff=n-removed;
        while(end>lo+removed){end--;nx.source[end+diff]=nx.source[end];}
    }else if(n<removed){
        for(unsigned i=lo+removed;i<end;i++)nx.source[i-removed+n]=nx.source[i];
    }
    if(n)memcpy(nx.source+lo,s,n);
    move_to(lo+n,0);
    journal.applying=1;nx_async=1;edited();nx_async=0;journal.applying=0;
}
static void change_selection(const char *s){
    if(nx.running){print("Stop execution before editing\n");return;}
    unsigned lo=sel_begin(),removed=sel_end()-lo,n=length(s);
    if(!n&&!removed)return;
    if(n>=NX_MAX_SOURCE-(length(nx.source)-removed)){print("Editor full\n");return;}
    unsigned off=0;
    if(journal.index){
        NxDelta *last=journal.e+journal.index-1;
        off=last->off+last->removed+last->added;
    }
    while(journal.index==LEN(journal.e)||off+removed+n>LEN(journal.data)){
        unsigned bytes=journal.e[0].removed+journal.e[0].added;
        for(unsigned i=bytes;i<off;i++)journal.data[i-bytes]=journal.data[i];
        for(unsigned i=1;i<journal.index;i++){
            journal.e[i-1]=journal.e[i];journal.e[i-1].off-=bytes;
        }
        off-=bytes;journal.index--;
    }
    NxDelta *e=&journal.e[journal.index++];journal.n=journal.index;
    *e=(NxDelta){off,lo,removed,n,draft()->anchor,draft()->pos};
    memcpy(journal.data+off,nx.source+lo,removed);
    memcpy(journal.data+off+removed,s,n);
    apply_change(lo,removed,journal.data+off+removed,n);
}
static void edit_history(int redo){
    if(nx.running)return;
    if(redo&&journal.index<journal.n){
        NxDelta *e=journal.e+journal.index++;
        apply_change(e->lo,e->removed,journal.data+e->off+e->removed,e->added);
    }else if(!redo&&journal.index){
        NxDelta *e=journal.e+--journal.index;
        apply_change(e->lo,e->added,journal.data+e->off,e->removed);
        draft()->pos=e->pos;draft()->anchor=e->anchor;
    }else print("End of edit history\n");
}
static void editor_save(int force){
    Document *d=draft();NxArchive *c=collection();const char *old=baseline(project(),d);
    if(!arc_name(d->title,0)){print("Set a valid tab title before saving\n");return;}
    int i=arc_file(c,d->title);
    if(!force&&(i<0?old!=0:!old||!str_eq(old,c->code+c->files[i].off))){
        print("Save conflict. Esc then editor reload or editor overwrite\n");return;
    }
    if(!base_room(project(),d,nx.source)||!arc_put_file(c,d->title,nx.source)){
        print("Project or tab baseline pool full\n");return;
    }
    set_base(project(),d,nx.source);commit_editor();print("Project file saved  ");print(d->title);putc('\n');
}
static void editor_find(void){
    unsigned n=length(search_term),start=sel_end();
    if(!n)return;
    for(unsigned pass=0;pass<2;pass++){
        for(unsigned p=pass?0:start;nx.source[p]&&(!pass||p<start);p=char_next(nx.source,p)){
            if(starts(nx.source+p,search_term)){
                draft()->anchor=p;draft()->pos=p+n;
                if(pass)print("Search restarted at the top\n");
                return;
            }
        }
    }
    print("No matches\n");
}
static void suggest_word(const char *word,unsigned size,const char *q){
    if(size<=length(q)||!starts(word,q))return;
    unsigned i=0;
    while(i<suggest_count){
        NxSuggestion old=suggestions[i];unsigned n=0;
        while(n<old.n&&n<size&&old.word[n]==word[n])n++;
        if(n==size&&n==old.n)return;
        if(n==size||(n<old.n&&old.word[n]>word[n]))break;
        i++;
    }
    if(i==LEN(suggestions))return;
    if(suggest_count<LEN(suggestions))suggest_count++;
    for(unsigned j=suggest_count-1;j>i;j--)suggestions[j]=suggestions[j-1];
    suggestions[i]=(NxSuggestion){word,size};
}
static void editor_suggest(const char *q){
    static const char *const words[]={
        "func","class","let","if","else","while","for","return","print","true","false",
        "abs","acos","asin","atan","atan2","ceil","cos","cumsum","degrees","diff","dot",
        "exp","floor","hypot","len","linspace","log","log10","max","mean","median","min",
        "moving_mean","percentile","pi","pstdev","radians","range","round","sin","sorted",
        "sqrt","stdev","sum","tan","variance","wait_ms","decimal_add","decimal_mul",
        "decimal_sub","decimal_div","decimal_sqrt"};
    suggest_count=suggest_choice=0;
    for(unsigned i=0;i<LEN(words);i++)suggest_word(words[i],length(words[i]),q);
    const char *p=nx.source;
    while(*p){
        if(!alpha(*p)&&!digit(*p)){p++;continue;}
        const char *begin=p++;while(alpha(*p)||digit(*p))p++;
        if(alpha(*begin))suggest_word(begin,p-begin,q);
    }
}
static void suggest_open(void){
    char query[81];unsigned p=sel_begin();suggest_begin=p;
    while(suggest_begin&&(alpha(nx.source[suggest_begin-1])||digit(nx.source[suggest_begin-1])))suggest_begin--;
    if(p-suggest_begin>80)return;
    memcpy(query,nx.source+suggest_begin,p-suggest_begin);query[p-suggest_begin]=0;
    editor_suggest(query);if(!suggest_count)print("No matching completions\n");
}
static void editor_status(void){
    Document *d=draft();const char *base=baseline(project(),d);
    print(d->title);print("  line ");print_num(1+row_of(d->pos));
    print("  col ");print_num(1+col_of(d->pos));print("  selected ");print_num(sel_end()-sel_begin());
    print(!base?"  new\n":str_eq(base,nx.source)?"  saved\n":"  edited\n");
}
static int editor_command(const char *s){
    const char *arg=prefix(s,"editor"),*a;if(!arg)return 0;
    cursor_limit(draft(),nx.source);
    if(str_eq(arg,"on")){
        if(screen_mode==1&&screen_line)move_to(row_start(screen_line-1),0);
        editing=screen_mode=1;screen_line=0;
        print("Editing. Esc exits. Ctrl+S saves. Ctrl+Enter runs.\n");
    }else if(str_eq(arg,"off"))editing=suggest_count=query_input=0;
    else if(str_eq(arg,"save"))editor_save(0);
    else if(str_eq(arg,"overwrite"))editor_save(1);
    else if(str_eq(arg,"reload")){
        int i=arc_file(collection(),draft()->title);
        if(i<0||nx.running)print("File missing or execution active\n");
        else open_document(collection()->files+i);
    }else if(str_eq(arg,"undo"))edit_history(0);
    else if(str_eq(arg,"redo"))edit_history(1);
    else if(str_eq(arg,"status"))editor_status();
    else if((a=prefix(arg,"goto"))){
        int row=parse_num(&a),col=*a?parse_num(&a):1;
        if(row<1||col<1||*a)print("editor goto LINE [COLUMN]\n");
        else{move_to(at_col(row_start(row-1),col-1),0);screen_mode=1;screen_line=0;editor_status();}
    }else if((a=prefix(arg,"indent"))){
        int n=parse_num(&a);
        if(n<1||n>8||*a)print("editor indent 1..8\n");else indent_width=n;
    }else if((a=prefix(arg,"find"))){
        if(length(a)>100)print("Use up to 100 bytes\n");
        else{if(*a)copy(search_term,a);editor_find();editor_status();}
    }else if((a=prefix(arg,"replace"))){
        if(sel_end()==sel_begin())print("Select text first\n");else change_selection(a);
    }else{
        print("editor on / off / status / goto L C\neditor indent N / find TEXT / replace TEXT\neditor undo / redo / save / reload / overwrite\n");
        print("Ctrl A C X V Z Y   Ctrl F G search\nCtrl Space suggestions, arrows and Enter\nCtrl S save   Ctrl Enter run   Esc exit\n");
    }
    return 1;
}
static const char nx_keys[128]={ [0x02]='1',[0x03]='2',[0x04]='3',[0x05]='4',[0x06]='5',[0x07]='6',[0x08]='7',[0x09]='8',[0x0a]='9',[0x0b]='0',[0x0c]='-',[0x0d]='=',[0x10]='q',[0x11]='w',[0x12]='e',[0x13]='r',[0x14]='t',[0x15]='y',[0x16]='u',[0x17]='i',[0x18]='o',[0x19]='p',[0x1e]='a',[0x1f]='s',[0x20]='d',[0x21]='f',[0x22]='g',[0x23]='h',[0x24]='j',[0x25]='k',[0x26]='l',[0x2c]='z',[0x2d]='x',[0x2e]='c',[0x2f]='v',[0x30]='b',[0x31]='n',[0x32]='m',[0x1a]='[',[0x1b]=']',[0x27]=';',[0x28]=39,[0x29]=96,[0x2b]=92,[0x33]=',',[0x34]='.',[0x35]='/',[0x39]=' '};
static const char nx_shifted[128]={[2]='!',[3]='@',[4]='#',[5]='$',[6]='%',[7]='^',[8]='&',[9]='*',[10]='(',[11]=')',[12]='_',[13]='+',[26]='{',[27]='}',[39]=':',[40]=34,[41]='~',[43]='|',[51]='<',[52]='>',[53]='?'};
static void editor_newline(int plain){
    unsigned pos=sel_begin(),p=line_start(pos),n=0;
    nx_scratch[n++]='\n';
    if(!plain){
        while(p<pos&&(nx.source[p]==' '||nx.source[p]=='\t')&&n<NX_MAX_SOURCE-1)nx_scratch[n++]=nx.source[p++];
        while(pos>p&&(nx.source[pos-1]==' '||nx.source[pos-1]=='\t'))pos--;
        if(pos&&nx.source[pos-1]=='{')
            for(unsigned i=0;i<indent_width&&n<NX_MAX_SOURCE-1;i++)nx_scratch[n++]=' ';
    }
    nx_scratch[n]=0;change_selection(nx_scratch);
}
static void editor_copy(int cut){
    unsigned lo=sel_begin(),n=sel_end()-lo;
    if(!n)return;
    memcpy(clipboard,nx.source+lo,n);clipboard[n]=0;
    if(cut)change_selection("");
}
static void editor_exit(void){
    editing=query_input=suggest_count=0;screen_line=0;
    print("Command mode\n");
}
static void editor_execute(int trace){
    if(nx.running){print("Use Esc then resume or stop\n");return;}
    run(nx.source,trace?-1:0);
    if((nx.err||nx.running)&&nx.line)move_to(row_start(nx.line-1),0);
}
int nexus_typing14(void){APP11_SCOPE(A_NEXUS,0)
    if(!editing||screen_mode!=1)return 0;
    return query_input?2:1;
}
int nexus_key(unsigned scan,unsigned modifiers){APP11_SCOPE(A_NEXUS,0)
    unsigned key=scan&255,shift=modifiers&1,ctrl=modifiers&2;
    /* The desktop owns modifier state, including extended releases. */
    if(!editing||screen_mode!=1||!key||key>=128||key==0x1d||key==0x2a||
       key==0x36||key==0x38||key==0x3a||key==0x45||key==0x46)return 0;
    char ch=nx_keys[key];Document *d=draft();
    if(ch>='a'&&ch<='z'){if(shift!=((modifiers>>2)&1))ch-=32;}
    else if(shift&&nx_shifted[key])ch=nx_shifted[key];
    if(query_input){
        unsigned n=length(search_term);
        if(key==1)query_input=0;
        else if(key==0x1c){query_input=0;editor_find();}
        else if(key==14&&n)search_term[char_prev(search_term,n)]=0;
        else if(ch&&!ctrl&&n<100){search_term[n]=ch;search_term[n+1]=0;}
        return 1;
    }
    if(suggest_count){
        if(key==0x48||key==0x50){
            suggest_choice=(suggest_choice+(key==0x48?suggest_count-1:1))%suggest_count;return 1;
        }
        suggest_count=0;
        if(key==1)return 1;
        if(key==0x1c||key==15){
            d->pos=sel_begin();d->anchor=suggest_begin;
            change_selection(suggestion(suggest_choice));return 1;
        }
    }
    if(key==1){editor_exit();return 1;}
    if(ctrl){
        switch(key){
        case 0x1e:d->anchor=0;d->pos=length(nx.source);return 1;
        case 0x1f:editor_save(0);return 1;
        case 0x1c:editor_execute(shift);return 1;
        case 0x2e:case 0x2d:editor_copy(key==0x2d);return 1;
        case 0x2f:change_selection(clipboard);return 1;
        case 0x2c:case 0x15:edit_history(key==0x15||shift);return 1;
        case 0x21:query_input=1;*search_term=0;return 1;
        case 0x22:editor_find();return 1;
        case 0x39:suggest_open();return 1;
        }
    }
    unsigned p=d->pos;
    switch(key){
    case 0x47:p=ctrl?0:line_start(p);break;
    case 0x4f:p=ctrl?length(nx.source):line_end(p);break;
    case 0x4b:p=!shift&&sel_begin()!=sel_end()?sel_begin():char_prev(nx.source,p);break;
    case 0x4d:p=!shift&&sel_begin()!=sel_end()?sel_end():char_next(nx.source,p);break;
    case 0x48:case 0x50:case 0x49:case 0x51:{
        int delta=key==0x48?-1:key==0x50?1:key==0x49?-10:10;
        int row=(int)row_of(p)+delta;
        p=at_col(row_start(row<0?0:row),col_of(p));break;
    }
    case 0x53:case 14:
        if(d->pos==d->anchor)d->anchor=key==14?char_prev(nx.source,p):char_next(nx.source,p);
        change_selection("");return 1;
    case 15:{
        char pad[9];memset(pad,' ',indent_width);pad[indent_width]=0;change_selection(pad);return 1;
    }
    case 0x1c:editor_newline(shift);return 1;
    default:
        if(ch&&!ctrl&&scan<128){char insert[2]={ch,0};change_selection(insert);return 1;}
        return 0;
    }
    move_to(p,shift);return 1;
}
static void editor_scroll(int w,int h){
    unsigned rows=(h-16)/line_height12(),cols=(w-gutter12()-2)/(6*font_scale12());
    unsigned row=row_of(draft()->pos),col=col_of(draft()->pos);
    if(row<first_row)first_row=row;
    if(row>=first_row+rows)first_row=row-rows+1;
    if(col<left_col)left_col=col;
    if(col>=left_col+cols)left_col=col-cols+1;
}
static int editor_draw(int x,int y,int w,int h){
    Document *d=draft();cursor_limit(d,nx.source);editor_scroll(w,h);
    static const uint32_t accent[]={0xaa8cff,0x77bcff,0x75eccb,0xffcd70};
    int scale=font_scale12(),bar=gutter12(),pitch=line_height12(),light=settings12.theme;
    rect(x,y,w,h,light?0xf7f8fc:0x081728);rect(x,y,w,16,0x17334e);
    unsigned active=row_of(d->pos),lo=sel_begin(),hi=sel_end();
    if(query_input||suggest_count){
        nx_label(x+5,y+4,48,query_input?"Find":"Insert",0xffc77a);
        nx_label(x+50,y+4,w-52,query_input?search_term:suggestion(suggest_choice),0xe6fff5);
    }else{
        const char *base=baseline(project(),d);
        if(!base||!str_eq(base,nx.source))rect(x+3,y+6,4,4,0xffc77a);
        nx_label(x+10,y+4,w-108,*d->title?d->title:"untitled",accent[settings12.accent]);
        native_text(x+w-96,y+4,"Save  Run  Exit",1,0xffd497);
    }
    unsigned p=row_start(first_row),line=first_row+1;
    for(int top=y+18;top+8*scale<=y+h;top+=pitch,line++){
        if(line==1+active){
            int strip=pitch-1;if(strip>y+h-top+1)strip=y+h-top+1;
            rect(x+2,top-1,w-4,strip,light?0xdde8fc:0x173655);
            rect(x+1,top,2,8*scale,accent[settings12.accent]);
        }
        int marked=breakpoint(line);
        if(marked)rect(x+1,top,3,8,0xff805d);
        if(settings12.numbers)native_num(x+6,top,line,1,marked?0xff805d:light?0x476787:0x76a4c9);
        const char *start=spaces(nx.source+p);int comment=starts(start,"//");
        char quoted=0;int escaped=0;
        for(unsigned col=0;;col++){
            char ch=nx.source[p];
            if(!quoted&&(ch=='"'||ch==39))quoted=ch;
            else if(quoted&&!escaped&&ch==quoted)quoted=0;
            escaped=quoted&&!escaped&&ch==92;
            if(col>=left_col){
                int px=x+bar+(col-left_col)*6*scale;
                if(px+6*scale>x+w)break;
                if(p>=lo&&p<hi)rect(px,top-1,6*scale,8*scale+1,light?0xb0d4f7:0x345f92);
                if(ch&&ch!='\n'&&ch!='\t'&&ch!=' '){
                    char b[2]={ch<32||ch>126?'?':ch,0};
                    uint32_t color=comment?0x65d7b6:quoted?0xffd497:digit(ch)?0xc7adff:0xd6e7fa;
                    if(light)color=comment?0x17715f:quoted?0x975510:digit(ch)?0x754298:0x172a43;
                    native_text(px,top,b,scale,color);
                }
                if(p==d->pos)rect(px,top-1,1,8*scale+1,light?0x142439:0xfffffa);
            }
            if(!ch||ch=='\n')break;
            p=char_next(nx.source,p);
        }
        p=line_end(p);if(!nx.source[p])break;p++;
    }
    return 1;
}
static void editor_mouse(int x,int y,int w,int h){
    suggest_count=query_input=0;
    if(y<16){
        if(x>=w-34)editor_exit();
        else if(x>=w-64)editor_execute(0);
        else if(x>=w-100)editor_save(0);
        return;
    }
    editor_scroll(w,h);unsigned row=first_row+(y-16)/line_height12(),p=row_start(row);
    if(row_of(p)!=row)return;
    if(x>=gutter12()-1)move_to(at_col(p,left_col+(x-gutter12()+3*font_scale12())/(6*font_scale12())),0);
    else{
        Document *d=draft();
        for(unsigned i=0;i<d->nb;i++)if(d->breaks[i]==row+1){
            d->breaks[i]=d->breaks[--d->nb];return;
        }
        if(d->nb<LEN(d->breaks))d->breaks[d->nb++]=row+1;
    }
}
