/* MC-8 App Center. MCA1 and MCA2 packages are data, never executable code. An app
   selects one built-in view and a bounded set of capability-gated services.
   Installation is explicit. Rendering, import, and startup cannot launch it. */
enum { MCA_SCALE, MCA_CURVE, MCA_SCOPE, MCA_USAGE, MCA_DIFF, MCA_REPORT=1, MCA_CHIP=2, MCA_DISK=4 };
static const char *const bundled18[]={
    "MCA1|temperature|1|Temperature|scale|report|Celsius|Fahrenheit|9|5|32",
    "MCA1|parabola|1|Parabola|curve|report|x|y|1|-2|-3",
    "MCA1|scope|1|Channel scope|scope|m14+report",
    "MCA1|capacity|1|Disk gauge|usage|storage+report"
};
static const char *const mca_types18[]={"Unit converter","Quadratic plot","M14 signal history","Storage monitor","Adjacent channel difference"};
struct mca18 {
    char raw[241],name[27],id[25],left[17],right[17],path[48];
    int kind,a,b,c,file;unsigned version,cap;int reports,samples;
};
static struct {
    int installed,selected,confirm,running,value,channel;
    unsigned grants;int building,written;
    char chosen[241];
} shelf18;
static int mca_prefix18(const char *a,const char *b){
    while(*b)if(*a++!=*b++)return 0;
    return 1;
}
static void mca_copy18(char *to,const char *from){
    while((*to++=*from++)!=0){}
}
static int mca_num18(const char *s,int limit,int *out){
    int sign=1,n=0;
    if(*s=='-'){sign=-1;s++;}
    if(!*s)return 0;
    while(*s){
        if(*s<'0'||*s>'9')return 0;
        n=n*10+*s++-'0';if(n>limit)return 0;
    }
    *out=sign*n;return 1;
}
static int mca_parse18(struct mca18 *a,const char *src,int size){
    if(size<=0||size>242)return 0;
    if(src[size-1]=='\n')size--;
    if(size&&src[size-1]=='\r')size--;
    if(!size||size>240)return 0;
    char copy[241],*arg[13]={copy};int count=1;
    *a=(struct mca18){0};
    for(int i=0;i<size;i++){
        char c=src[i];if(c<32||c>126)return 0;
        a->raw[i]=c;
        if(c=='|'){
            if(count>=13)return 0;
            arg[count++]=copy+i+1;c=0;
        }
        copy[i]=c;
    }
    copy[size]=0;
    int current=str_eq(arg[0],"MCA2");
    a->reports=16;a->samples=101;
    if(current){
        if(count<8||!mca_num18(arg[count-2],16,&a->reports)||a->reports<0||
           !mca_num18(arg[count-1],101,&a->samples)||a->samples<11||!(a->samples&1))return 0;
        count-=2;
    }
    if(count<6||(!current&&!str_eq(arg[0],"MCA1"))||!*arg[1]||!*arg[3]||
       console_len14(arg[1])>24||console_len14(arg[3])>26)return 0;
    for(char *p=arg[1];*p;p++){
        char c=*p;
        if(!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='-'||c=='_'))return 0;
    }
    int version;
    if(!mca_num18(arg[2],999999,&version)||version<1)return 0;
    a->version=version;
    mca_copy18(a->id,arg[1]);mca_copy18(a->name,arg[3]);
    mca_copy18(a->path,"apps18/");mca_copy18(a->path+7,a->id);
    mca_copy18(a->path+7+console_len14(a->id),".app");
    if(str_eq(arg[4],"scale")||str_eq(arg[4],"curve")){
        if(count!=11||!*arg[6]||!*arg[7]||console_len14(arg[6])>16||console_len14(arg[7])>16)return 0;
        a->kind=str_eq(arg[4],"scale")?MCA_SCALE:MCA_CURVE;
        if(str_eq(arg[5],"report"))a->cap=MCA_REPORT;
        else if(!str_eq(arg[5],"none"))return 0;
        mca_copy18(a->left,arg[6]);mca_copy18(a->right,arg[7]);
        if(!mca_num18(arg[8],9999,&a->a)||!mca_num18(arg[9],9999,&a->b)||!mca_num18(arg[10],9999,&a->c))return 0;
        if(a->kind==MCA_SCALE&&!a->b)return 0;
    }else if(count==6&&(str_eq(arg[4],"scope")||(current&&str_eq(arg[4],"diff")))){
        a->kind=str_eq(arg[4],"diff")?MCA_DIFF:MCA_SCOPE;
        if(str_eq(arg[5],"m13")||str_eq(arg[5],"m14"))a->cap=MCA_CHIP;
        else if(str_eq(arg[5],"m13+report")||str_eq(arg[5],"m14+report"))a->cap=MCA_CHIP|MCA_REPORT;
        else return 0;
    }else if(count==6&&str_eq(arg[4],"usage")){
        a->kind=MCA_USAGE;
        if(str_eq(arg[5],"storage"))a->cap=MCA_DISK;
        else if(str_eq(arg[5],"storage+report"))a->cap=MCA_DISK|MCA_REPORT;
        else return 0;
    }else return 0;
    if(current&&!!(a->cap&MCA_REPORT)!=!!a->reports)return 0;
    if(!(a->cap&MCA_REPORT))a->reports=0;
    a->file=ram_index(a->path);return 1;
}
static int mca_installed18(int id,struct mca18 *out,unsigned *mask){
    if(id<0||id>=MC_FILES)return 0;
    const struct mc_ramfile *f=ramfiles+id;
    if(!f->binary||!f->used||f->length<7||f->length>245||!mca_prefix18(f->data,"MCI1")||
        !mca_parse18(out,f->data+5,(int)f->length-5)||!str_eq(f->name,out->path))return 0;
    *mask=(unsigned char)f->data[4];
    return !(*mask&~out->cap);
}
static unsigned launches19,reports19;
unsigned app_stats19(unsigned index){
    if(index==5)return launches19;
    if(index==6)return reports19;
    unsigned n=0;
    for(int i=0;i<MC_FILES;i++){
        if(!ramfiles[i].used||!mca_prefix18(ramfiles[i].name,"apps18/"))continue;
        struct mca18 app;unsigned mask=0;
        int ok=mca_installed18(i,&app,&mask);
        if(index==4){n+=!ok;continue;}
        if(ok&&(index==0||(index<=3&&(mask&(1u<<(index-1))))))n++;
    }
    return n;
}
static int mca_draft18(const char *path){
    for(unsigned i=0;i<16;i++){char buf[MC_NAME];if(lite_find16(i,buf,0,0)&&str_eq(buf,path))return 1;}
    return 0;
}
static int mca_save18(struct mca18 *a,int remove){
    unsigned perm=0;struct mca18 old;
    int id=ram_index(a->path);
    if(mca_draft18(a->path))return 0;
    if(id>=0&&(!mca_installed18(id,&old,&perm)||old.version>a->version||
       (old.version==a->version&&!str_eq(a->raw,old.raw))))return 0;
    if(remove){
        if(id<0||!str_eq(a->raw,old.raw))return 0;
        ramfiles[id]=(struct mc_ramfile){0};return 1;
    }
    unsigned char record[246]={'M','C','I','1',(unsigned char)(shelf18.grants&a->cap)};
    mca_copy18((char*)record+5,a->raw);
    unsigned size=5+console_len14(a->raw);
    if(id<0)return ram_binary(a->path,record,size);
    struct mc_ramfile *f=ramfiles+id;
    for(unsigned i=0;i<MC_DATA;i++)f->data[i]=i<size?(char)record[i]:0;
    f->length=size;return 1;
}
static void mca_report18(const struct mca18 *a,const char *data){
    if(shelf18.written>=a->reports){gui_notify14("Report limit for this launch reached.",0);return;}
    char path[MC_NAME]="report-";int id=-1;
    for(unsigned j=1;j<=MC_FILES+17;j++){
        unsigned n=7+quick_num16(path+7,j);mca_copy18(path+n,".txt");
        if(ram_index(path)>=0||mca_draft18(path))continue;
        ram_touch(path);id=ram_index(path);break;
    }
    if(id<0){gui_notify14("Cannot save. Check free records.",0);return;}
    char *s=ramfiles[id].data;int n=0;
    mca_copy18(s,a->name);n=console_len14(s);mca_copy18(s+n,"   /   v");
    n+=8;n+=quick_num16(s+n,a->version);s[n++]='\n';
    mca_copy18(s+n,data);ramfiles[id].length=console_len14(s);
    reports19++;shelf18.written++;
    event17(a->name,1);
    gui_notify14("Report saved to Files. Save disk to keep it.",1);
}
static int mca_signed18(char *s,int64_t value,int decimal){
    int k=0;
    if(value<0){s[k++]='-';value=-value;}
    uint64_t digits=decimal?value/1000:value;
    char rev[22];int len=0;
    do{rev[len++]='0'+digits%10;digits/=10;}while(digits);
    while(len)s[k++]=rev[--len];
    if(decimal){
        s[k++]='.';s[k++]='0'+value/100%10;s[k++]='0'+value/10%10;s[k++]='0'+value%10;
    }
    s[k]=0;return k;
}
static int mca_label18(char *s,int n,const char *key,int64_t value,int decimal){
    mca_copy18(s+n,key);n+=console_len14(key);s[n++]=' ';return n+mca_signed18(s+n,value,decimal);
}
static void mca_run18(struct mca18 *a,unsigned perm,int x,int y,int w,int h,int px,int py){
    int draw=px<0,v=shelf18.value,k=a->kind;
    if((a->cap&~MCA_REPORT)&~perm){shelf18.running=0;return;}
    int64_t vals[101]={0},low=0,high=0;int len=0,mark=-1;
    char report[256]={0};int n=0;
    if(k==MCA_SCALE||k==MCA_CURVE){
        int64_t y0=k==MCA_SCALE?(int64_t)v*a->a*1000/a->b+1000*a->c:(int64_t)v*v*a->a+v*a->b+a->c;
        n=mca_label18(report,n,a->left,v,0);
        mca_copy18(report+n,"   /   ");n+=7;
        n=mca_label18(report,n,a->right,y0,k==MCA_SCALE);
        len=a->samples;mark=len/2;
        for(int i=0;i<len;i++){
            int64_t p=(int64_t)v+i-mark;
            vals[i]=k==MCA_SCALE?p*a->a*1000/a->b+1000*a->c:p*p*a->a+p*a->b+a->c;
        }
    }else if(k==MCA_SCOPE||k==MCA_DIFF){
        struct m11_metrics m;m11_measure(&m);
        unsigned addr=v*M11_COMPONENTS+shelf18.channel;
        n=mca_label18(report,n,"Node",v,0);
        n=mca_label18(report,n,"    Channel",shelf18.channel,0);
        unsigned other=v*M11_COMPONENTS+(shelf18.channel+1)%M11_COMPONENTS;
        if(k==MCA_DIFF){
            n=mca_label18(report,n," -",other%M11_COMPONENTS,0);
            n=mca_label18(report,n,"  Delta",(int64_t)m11_read(addr)-m11_read(other),0);
        }else n=mca_label18(report,n,"    Raw",m11_read(addr),0);
        n=mca_label18(report,n,"    Tick",m.tick,0);
        len=(int)m.samples>a->samples?a->samples:(int)m.samples;mark=len-1;
        for(int i=0;i<len;i++){
            vals[i]=m11_history(len-1-i,addr);
            if(k==MCA_DIFF)vals[i]-=m11_history(len-1-i,other);
        }
    }else{
        unsigned count=0,total=0;
        for(int i=0;i<MC_FILES;i++)if(ramfiles[i].used){count++;total+=ramfiles[i].length;}
        n=mca_label18(report,n,"Used",count,0);
        n=mca_label18(report,n,"    Free",MC_FILES-count,0);
        n=mca_label18(report,n,"    Bytes",total,0);
        len=a->samples;
        for(int i=0;i<len;i++)vals[i]=(unsigned)i*MC_FILES<count*len;
    }
    const char *const actions[]={"-10","-1","+1","+10","Reset"};
    const char *const nav[]={"Node -","Node +","Channel -","Channel +","Reset"};
    if(draw){
        rect(x,y+45,w,h-139,SC_CARD);
        quick_clip16(x+16,y+65,report,(w-32)/8,MINT,SC_CARD);
        int hh=h-226;
        for(int i=0;i<len;i++){if(vals[i]<low)low=vals[i];if(vals[i]>high)high=vals[i];}
        int64_t span=high-low;if(!span)span=1;
        int base=y+104+(int)(hh*high/span);
        rect(x+15,base,w-30,1,0x56617b);
        for(int i=0;i<len;i++){
            int top=y+104+(int)(hh*(high-vals[i])/span),width=(w-32)/len;
            unsigned ink=i==mark?AMBER:k==MCA_USAGE&&!vals[i]?MUTE:vals[i]<0?0xc0afff:ICE;
            rect(x+16+i*(w-32)/len,top<base?top:base,width>2?width-1:1,(top>base?top-base:base-top)+1,ink);
        }
        gui_text14(x+16,y+h-116,k==MCA_DIFF?"Channel minus its neighbor   /   Newest sample on the right":k==MCA_SCOPE?"Newest sample on the right   /   Raw Q16.16":
            k==MCA_USAGE?"Colored columns indicate occupied guest file slots.":"The gold bar marks the input. One column per step.",MUTE,SC_CARD);
        if(a->reports){
            gui_text14(x,y+h-24,"Reports used",MUTE,SC_BG);
            sc_num15(x+113,y+h-24,shelf18.written,ICE,SC_BG);
            gui_text14(x+144,y+h-24,"of",MUTE,SC_BG);
            sc_num15(x+174,y+h-24,a->reports,ICE,SC_BG);
        }else gui_text14(x,y+h-24,"Read only",MUTE,SC_BG);
        if(shelf18.written>=a->reports)perm&=~MCA_REPORT;
        if(a->cap&MCA_REPORT)gui_button14(x+w-171,y+h-34,171,33,"Save report",perm&MCA_REPORT?BASE:MUTE,perm&MCA_REPORT?MINT:SC_ALT);
    }else if((perm&MCA_REPORT)&&hit18(px,py,w-171,h-34,171,33)){mca_report18(a,report);return;}
    if(k!=MCA_USAGE)for(int j=0;j<5;j++){
        int l=w*j/5,width=w*(j+1)/5-l-5;
        if(draw)gui_button14(x+l,y+h-82,width,33,(k==MCA_SCOPE||k==MCA_DIFF)?nav[j]:actions[j],PAPER,SC_ALT);
        else if(hit18(px,py,l,h-82,width,33)){
            if(j==4){shelf18.value=shelf18.channel=0;}
            else if(k==MCA_SCOPE||k==MCA_DIFF){
                if(j<2)shelf18.value=(v+(j?1:M11_NODES-1))%M11_NODES;
                else shelf18.channel=(shelf18.channel+(j==3?1:M11_COMPONENTS-1))%M11_COMPONENTS;
            }else shelf18.value=clamp(v+(j==0?-10:j==1?-1:j==2?1:10),-500,500);
            return;
        }
    }
}
static int mca_count18(int *list){
    int n=0;
    const int bundled=sizeof bundled18/sizeof *bundled18;
    if(!shelf18.installed)for(int i=0;i<bundled;i++)list[n++]=-1-i;
    for(int i=0;i<MC_FILES;i++){
        const struct mc_ramfile *f=ramfiles+i;if(!f->used)continue;
        int len=console_len14(f->name);
        if(len<=4)continue;
        if(shelf18.installed){
            if(mca_prefix18(f->name,"apps18/")&&str_eq(f->name+len-4,".app"))list[n++]=i;
        }else if(str_eq(f->name+len-4,".mca")&&!mca_prefix18(f->name,"trash/")&&
            !mca_prefix18(f->name,".trash/")&&!mca_prefix18(f->name,"apps18/"))list[n++]=i;
    }
    return n;
}
static int mca_entry18(int item,struct mca18 *a,unsigned *mask){
    *mask=0;
    if(item<0)return mca_parse18(a,bundled18[-1-item],console_len14(bundled18[-1-item]));
    if(shelf18.installed)return mca_installed18(item,a,mask);
    const struct mc_ramfile *f=ramfiles+item;
    return f->length<=242&&mca_parse18(a,f->data,f->length);
}
static void mca_select18(int installed,int row){
    shelf18.installed=installed;shelf18.selected=row;
    shelf18.running=shelf18.confirm=0;shelf18.chosen[0]=0;
}
static void open_package19(int id){
    int packages[MC_FILES+sizeof bundled18/sizeof *bundled18];
    mca_select18(0,0);
    int n=mca_count18(packages);
    for(int j=0;j<n;j++)if(packages[j]==id){
        shelf18.building=0;mca_select18(0,j);go_store18();return;
    }
    gui_notify14("Package outside the app catalog.",0);
}
#include "builder19.inc"
static void store18(int x,int y,int w,int h,int px,int py){
    if(expand18(x,y,w,h,px,py))return;
    if(h<390){if(px<0)gui_button14(x,y,w,32,"Maximize for App Center",MINT,SC_HI);else if(py<33)maximize(active);return;}
    if(shelf18.building){builder19(x,y,w,h,px,py);return;}
    int draw=px<0;
    static int list[MC_FILES+sizeof bundled18/sizeof *bundled18];
    int total=mca_count18(list),ins=shelf18.installed,sel=shelf18.selected;
    if(sel>=total){sel=0;mca_select18(ins,0);}
    int item=total?list[sel]:0;
    struct mca18 a,previous;unsigned stored=0,dummy=0;
    int valid=total&&mca_entry18(item,&a,&stored);
    if(!valid||!str_eq(a.raw,shelf18.chosen)){
        shelf18.running=shelf18.confirm=0;shelf18.grants=stored;
        mca_copy18(shelf18.chosen,valid?a.raw:"");
    }
    if(shelf18.running){
        if(!ins||!valid){mca_select18(1,0);return;}
        if(draw){
            text(x,y+6,a.name,2,PAPER);
            gui_button14(x+w-160,y,160,32,"App Center",MINT,SC_HI);
        }else if(hit18(px,py,w-160,0,160,32)){mca_select18(1,sel);return;}
        mca_run18(&a,stored,x,y,w,h,px,py);return;
    }
    if(draw){
        text(x,y+5,"App Center",2,PAPER);
        gui_button14(x+w-258,y,120,30,"App files",ICE,SC_ALT);
        gui_button14(x+w-130,y,128,30,"Workbench",MINT,SC_HI);
        gui_button14(x+w-376,y,108,30,"New app",BASE,MINT);
        if(w>=740)gui_button14(x+w-492,y,106,30,"Remix",valid?ICE:MUTE,SC_ALT);
        if(w>=886)gui_text14(x+162,y+7,"MCA2   /   Offline",MUTE,SC_BG);
    }else{
        if(hit18(px,py,w-376,0,108,30)){build_open19(0);return;}
        if(w>=740&&valid&&hit18(px,py,w-492,0,106,30)){build_open19(&a);return;}
        if(hit18(px,py,w-130,0,128,30)){system_center15(6);return;}
        if(hit18(px,py,w-258,0,120,30)){mca_select18(0,0);system_center15(1);fm_go17("packages");return;}
    }
    int rail=clamp(w/3,225,318),gap=rail+12,rw=w-gap;
    int rows=clamp((h-127)/49,4,12),step=(h-126)/rows;
    int page=sel/rows;
    for(int j=0;j<2;j++){
        int l=j*(rail/2+2),wide=rail/2-3;
        if(draw)gui_button14(x+l,y+45,wide,31,j?"Installed":"Available",ins==j?BASE:ICE,ins==j?MINT:SC_ALT);
        else if(hit18(px,py,l,45,wide,31)){mca_select18(j,0);return;}
    }
    if(!total&&draw)gui_text14(x+10,y+99,"No installed apps",MUTE,SC_BG);
    for(int j=0;j<rows&&page*rows+j<total;j++){
        int slot=page*rows+j,z=list[slot],t=82+j*step;
        if(draw){
            struct mca18 b;unsigned mask;
            int ok=mca_entry18(z,&b,&mask);
            unsigned bg=slot==sel?0x234161:SC_CARD;
            rect(x,y+t,rail-1,step-4,bg);rect(x,y+t,3,step-4,slot==sel?MINT:SC_ALT);
            quick_clip16(x+13,y+t+4,ok?b.name:"Invalid package",(rail-22)/8,ok?PAPER:AMBER,bg);
            if(step>=40)quick_clip16(x+13,y+t+step-22,z<0?"Included":ramfiles[z].name,(rail-22)/8,MUTE,bg);
        }else if(hit18(px,py,0,t,rail,step-4)){mca_select18(ins,slot);return;}
    }
    for(int j=0;j<2;j++){
        int l=j*(rail/2+2),wide=rail/2-3,enabled=j?(page+1)*rows<total:page>0;
        if(draw)gui_button14(x+l,y+h-34,wide,32,j?"Next":"Previous",enabled?PAPER:MUTE,SC_ALT);
        else if(enabled&&hit18(px,py,l,h-34,wide,32)){mca_select18(ins,(page+(j?1:-1))*rows);return;}
    }
    if(draw)rect(x+gap,y+45,rw,h-89,SC_CARD);
    if(!valid){
        if(draw){
            gui_text14(x+gap+14,y+73,total?"Package could not be validated.":"Install an app from Available.",total?AMBER:ICE,SC_CARD);
            gui_text14(x+gap+14,y+109,"Use New app to build a package.",MUTE,SC_CARD);
            gui_text14(x+gap+14,y+132,"Return to App Center to install it.",MUTE,SC_CARD);
        }
        return;
    }
    int exists=a.file>=0,known=exists&&mca_installed18(a.file,&previous,&dummy);
    int upgrade=!ins&&known&&a.version>previous.version;
    int can_add=!ins&&(!exists||upgrade);
    int pending=ins&&stored!=shelf18.grants;
    unsigned read=a.cap&~MCA_REPORT;
    int lt=x+gap+16,perms=167,btn=rw-30;
    if(draw){
        quick_clip16(lt,y+61,a.name,(rw-124)/8,PAPER,SC_CARD);
        gui_text14(x+w-96,y+61,"v",MUTE,SC_CARD);
        sc_num15(x+w-81,y+61,a.version,MINT,SC_CARD);
        gui_text14(lt,y+86,mca_types18[a.kind],ICE,SC_CARD);
        gui_text14(lt,y+110,"ID",MUTE,SC_CARD);gui_text14(lt+33,y+110,a.id,PAPER,SC_CARD);
        rect(lt,y+134,btn,1,0x3b536f);
        gui_text14(lt,y+144,"PERMISSIONS   /   Select to change",MUTE,SC_CARD);
        if(!a.cap)gui_text14(lt,y+182,"No permissions requested.",ICE,SC_CARD);
    }
    for(unsigned bit=1,j=0;bit<=4;bit*=2){
        if(!(a.cap&bit))continue;
        int t=perms+j++*36;
        int yes=(shelf18.grants&bit)!=0;
        if(draw){
            gui_button14(lt,y+t,72,29,yes?"Allow":"Deny",yes?BASE:AMBER,yes?MINT:SC_ALT);
            gui_text14(lt+84,y+t+8,bit==MCA_REPORT?"Save text reports":bit==MCA_CHIP?"Read M14 channels":"Read storage totals",PAPER,SC_CARD);
        }else if(hit18(px,py,gap+15,t,btn,30)){
            shelf18.grants^=bit;shelf18.confirm=0;return;
        }
    }
    const char *state=shelf18.confirm?"Remove this installed app?":ins?
        pending?"Apply to change the granted permissions.":(read&~stored)?"Enable read access to run this app.":"Ready. Save disk keeps your changes.":
        !exists?"Ready to install. Check permissions first.":upgrade?"Update replaces the installed version.":!known?"Destination occupied. File preserved.":
        a.version==previous.version?"This version is already installed.":"A newer version is installed.";
    if(draw){
        if(h>=413){
            gui_text14(lt,y+248,ins?"Installed copy":"Source package",MUTE,SC_CARD);
            quick_clip16(lt,y+270,item<0?"Included in R17 Plus":ramfiles[item].name,(rw-40)/8,ICE,SC_CARD);
            if(upgrade){
                gui_text14(lt,y+297,"Current version",MUTE,SC_CARD);
                sc_num15(lt+140,y+297,previous.version,AMBER,SC_CARD);
            }
        }
        if(h>=437){
            gui_text14(lt,y+326,"Reports per launch",MUTE,SC_CARD);sc_num15(lt+154,y+326,a.reports,ICE,SC_CARD);
            gui_text14(lt+199,y+326,"Plot limit",MUTE,SC_CARD);sc_num15(lt+295,y+326,a.samples,ICE,SC_CARD);
        }
        quick_clip16(lt,y+h-74,state,(rw-33)/8,shelf18.confirm||pending?AMBER:ICE,SC_CARD);
    }
    int bw=(rw-10)/2;
    for(int j=0;j<2;j++){
        int l=gap+j*(bw+9);
        const char *label=!ins?(j?(upgrade?"Update":"Install"):"Installed apps"):
            shelf18.confirm?(j?"Confirm removal":"Cancel"):(j?(pending?"Apply": "Run app"):"Remove");
        int enabled=!j||(ins?(pending||shelf18.confirm||!(read&~stored)):can_add);
        if(draw){
            gui_button14(x+l,y+h-34,bw,32,label,!enabled?MUTE:j?BASE:ins?AMBER:ICE,
                enabled&&j?(shelf18.confirm?AMBER:MINT):SC_ALT);
        }else if(enabled&&hit18(px,py,l,h-34,bw,32)){
            if(!j){
                if(ins)shelf18.confirm=!shelf18.confirm;else mca_select18(1,0);
                return;
            }
            if(ins&&!pending&&!shelf18.confirm){shelf18.running=1;shelf18.written=0;launches19++;event17(a.name,1);shelf18.value=0;shelf18.channel=0;return;}
            int erase=ins&&shelf18.confirm;
            if(!mca_save18(&a,erase)){gui_notify14("App unchanged. Check open files and disk slots.",0);return;}
            gui_notify14(erase?"App removed. Save disk to keep changes.":ins?"Permissions updated. Save disk to keep changes.":
                         upgrade?"App updated. Save disk to keep changes.":"Installed. Select Run app. Save disk to keep changes.",1);
            mca_select18(1,0);
            if(!erase){
                int id=ram_index(a.path),n=mca_count18(list);
                for(int z=0;z<n;z++)if(list[z]==id){shelf18.selected=z;break;}
            }
            return;
        }
    }
}
