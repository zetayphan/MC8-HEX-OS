/* Home 4.0. First eight tiles are pinned. The second page and Arrange
   share the same ordering. One independent layout per virtual desk. */
#include "storage.h"
extern unsigned home_stats17(unsigned);
extern unsigned vm_cpu17(void);
struct dock17 {unsigned char magic[5],skin[3],order[3][16];};
static struct dock17 prefs17;
static int home_ready17,arrange17,chosen17=-1,drag_home17=-1,home_more17;
static int home_left17,home_top17,home_width17,home_height17;
static const char dock_path17[]="sys17/dock.bin";
static int dock_ok17(const struct mc_ramfile *f){
    if(!f->binary||f->length!=sizeof prefs17)return 0;
    struct dock17 a;memcpy(&a,f->data,sizeof a);
    if(a.magic[0]!='D'||a.magic[1]!='O'||a.magic[2]!='C'||a.magic[3]!='K'||a.magic[4]!=17)return 0;
    for(int d=0;d<3;d++){
        if(a.skin[d]>=3)return 0;
        int used=0;
        for(int i=0;i<16;i++){
            int v=a.order[d][i];if(v>=16||used&(1<<v))return 0;
            used|=1<<v;
        }
    }
    return 1;
}
/* Independent file so existing desktop/dock data keeps its binary layout.
   Dimensions are fractions of the available area for window resizing. */
static const char widget_path19[]="sys18/widgets19.bin";
static const unsigned inks19[]={0x66efd0,0xc5adff,0xffd482,0x83d6ff,0xffa9af};
struct widgets19 { uint8_t magic[4],accent[3],flip[3],split[3],width[3],wide[3]; };
static struct widgets19 layout19={.magic={'H','X','W',19}};
struct drag_info19 {int mode,desk,rail,top,cut,total,w,x,y;};
static struct drag_info19 grip19;
static int widget_valid19(int i){
    if(i<0||!ramfiles[i].binary||ramfiles[i].length!=sizeof layout19)return 0;
    struct widgets19 a;
    memcpy(&a,ramfiles[i].data,sizeof a);
    if(a.magic[0]!='H'||a.magic[1]!='X'||a.magic[2]!='W'||a.magic[3]!=19)return 0;
    for(int d=0;d<3;d++){
        if(a.accent[d]>=5||a.flip[d]>1||a.split[d]>100||a.wide[d]>1)return 0;
        if(a.width[d]&&(a.width[d]<29||a.width[d]>39))return 0;
    }
    return 1;
}
static void widgets_write19(void){
    int idx=ram_index(widget_path19);
    for(int i=0;i<16;i++)if(str_eq(lx_docs[i].path,widget_path19)){gui_launch14(96);return;}
    if(widget_valid19(idx))memcpy(ramfiles[idx].data,&layout19,sizeof layout19);
    else if(idx>=0||!ram_binary(widget_path19,(const uint8_t*)&layout19,sizeof layout19)){gui_launch14(96);return;}
    gui_launch14(97);
}
static int widget_limit19(int a,int lo,int hi){return a<lo?lo:a>hi?hi:a;}
static void dock_init17(void){
    if(home_ready17)return;
    prefs17=(struct dock17){{'D','O','C','K',17},{0,1,2},
      {{0,1,2,3,4,6,7,11,5,8,9,10,12,13,14,15},
       {12,13,14,15,0,8,10,11,1,2,3,4,5,6,7,9},
       {4,5,6,3,2,1,9,0,7,8,10,11,12,13,14,15}}};
    int idx=ram_index(dock_path17);
    if(idx>=0&&dock_ok17(ramfiles+idx))memcpy(&prefs17,ramfiles[idx].data,sizeof prefs17);
    idx=ram_index(widget_path19);
    if(widget_valid19(idx))memcpy(&layout19,ramfiles[idx].data,sizeof layout19);
    home_ready17=1;
}
static void dock_write17(void){
    int index=ram_index(dock_path17);
    for(int i=0;i<16;i++)if(str_eq(lx_docs[i].path,dock_path17)){gui_launch14(96);return;}
    if(index>=0&&dock_ok17(ramfiles+index))memcpy(ramfiles[index].data,&prefs17,sizeof prefs17);
    else if(index>=0||!ram_binary(dock_path17,(const uint8_t*)&prefs17,sizeof prefs17)){gui_launch14(96);return;}
    gui_launch14(97);
}
static void dock_swap17(int i,int j){
    unsigned char *row=prefs17.order[home_stats17(0)%3];
    unsigned char value=row[i];row[i]=row[j];row[j]=value;
    chosen17=-1;
    dock_write17();
}
static int dock_hit17(int px,int py){
    int x=px-home_left17,y=py-home_top17;
    if(x<0||x>=home_width17||y<0||y>=home_height17)return -1;
    int rows=arrange17?4:2;
    for(int i=0;i<rows*4;i++){
        int xx=(i%4)*home_width17/4,yy=(i/4)*home_height17/rows;
        if(x>=xx&&x<(i%4+1)*home_width17/4-8&&y>=yy&&y<(i/4+1)*home_height17/rows-8)
            return i+(arrange17?0:home_more17*8);
    }
    return -1;
}
int home_drop17(int x,int y){APP11_SCOPE(A_LITE,0)
    struct drag_info19 g=grip19;
    if(g.mode){
        grip19.mode=0;
        int d=g.desk;
        if(panel!=HOME||d!=(int)(home_stats17(0)%3))return 1;
        if(g.mode==4){
            int width=widget_limit19(100*(g.w-16-x-6)/g.w,29,39);
            layout19.width[d]=width;
            layout19.wide[d]=!!ui18.wide;
        }else if(g.mode==3){
            int size=y-g.top-5;
            if(layout19.flip[d])size=g.total-size;
            size=widget_limit19(size,117,g.total-56);
            layout19.split[d]=(size*100+g.total/2)/g.total;
        }else if(x>=g.rail&&x<g.w-16&&y>=g.top&&y<g.top+g.total+10){
            if((g.y<g.cut)==(y<g.cut)){
                if(x>=g.x-6&&x<=g.x+6&&y>=g.y-6&&y<=g.y+6)gui_launch14(g.mode==1?70:65);
                return 1;
            }
            layout19.flip[d]^=1;
        }else return 1;
        widgets_write19();
        return 1;
    }
    if(drag_home17<0)return 0;
    int from=drag_home17;drag_home17=-1;
    int to=dock_hit17(x,y);
    if(panel!=HOME||to<0)return 1;
    if(to!=from)dock_swap17(from,to);
    else if(arrange17){
        if(chosen17>=0&&chosen17!=to)dock_swap17(chosen17,to);
        else chosen17=chosen17==to?-1:to;
    }else gui_launch14(home_tiles14[prefs17.order[home_stats17(0)%3][to]].action);
    return 1;
}
static void home_metric17(int x,int y,int w,const char *label,unsigned n,unsigned max,unsigned fg,const char *suffix){
    char digits[18];int j=0;
    unsigned k=n;
    do{digits[j++]='0'+k%10;k/=10;}while(k);
    for(int l=0;l<j/2;l++){char t=digits[l];digits[l]=digits[j-1-l];digits[j-1-l]=t;}
    while(*suffix&&j<17)digits[j++]=*suffix++;
    digits[j]=0;
    home_text14(x,y,label,MUTED,0x1a2741);
    home_text14(x+w-8*j,y,digits,fg,0x1a2741);
    rect(x,y+18,w,4,0x324361);
    if(max&&n)rect(x,y+18,n>=max?w:1+(w-1)*n/max,4,fg);
}
static void home_btn17(int x,int y,int w,int h,const char *s,unsigned fg,unsigned bg){
    home_box14(x,y,w,h,bg);
    home_text14(x+(w-(int)lx_len(s)*8)/2,y+(h-14)/2,s,fg,bg);
}
static int recent_ids17(unsigned *ids){
    int n=0;unsigned seen=0;
    for(int k=0;k<16;k++){
        unsigned best=16;
        for(unsigned i=0;i<16;i++)if(!(seen&(1u<<i))&&*lx_docs[i].path&&
            (best==16||recent_serial17[i]>recent_serial17[best]))best=i;
        if(best==16)break;
        ids[n++]=best;seen|=1u<<best;if(n==3)break;
    }
    return n;
}
static void home_dash17(int x,int y,int w,int h,int click,int start,int by,int bh){
    unsigned desk=home_stats17(0)%3;
    int px=click?x:-1,py=click?y:-1;
    unsigned accent=inks19[layout19.accent[desk]];
    int width=ui18.wide?39:31;
    if(layout19.width[desk]&&layout19.wide[desk]==!!ui18.wide)width=layout19.width[desk];
#ifdef MC8_AUDIO14
    /* Pointer feedback is transient. Commit only on release, even with
       motion disabled or if no animation tick occurred during the drag. */
    extern volatile int mx,my;
    int preview=!click&&grip19.mode&&grip19.desk==(int)desk;
    int px19=mx-x,py19=my-y;
    if(preview&&grip19.mode==4)width=widget_limit19(100*(w-16-px19-6)/w,29,39);
#endif
    int pad=16,side=w*width/100,rail=w-pad-side,leftw=rail-pad-12;
    int head=start+5,top=head+42,dh=h-top-8;
    int box=dh>=245?150:130,total=dh-18,flip=layout19.flip[desk];
    if(layout19.split[desk])box=widget_limit19((total*layout19.split[desk]+50)/100,117,total-56);
#ifdef MC8_AUDIO14
    if(preview&&grip19.mode==3){
        int size=py19-top-5;
        box=widget_limit19(flip?total-size:size,117,total-56);
    }
    if(preview&&grip19.mode<=2&&px19>=rail&&px19<w-pad&&py19>=top&&py19<h-16&&
       (grip19.y<grip19.cut)!=(py19<grip19.cut))flip^=1;
#endif
    int low=total-box,meter=flip?top+low+10:top,sub=flip?top:top+box+10;
    int cut=top+(flip?low:box)+5;
    home_left17=pad;home_top17=top;home_width17=leftw+8;home_height17=dh;
    int rows=arrange17?4:2;
    unsigned ids[3];int recent=recent_ids17(ids);
    if(click){
        int mode=0;
        if(px>=rail-12&&px<rail&&py>=top&&py<h-16)mode=4;
        if(px>=rail&&px<w-pad){
            if(py>=cut-5&&py<cut+5)mode=3;
            else if(px<w-pad-78&&py>=meter&&py<meter+29)mode=1;
            else if(px<w-pad-46&&py>=sub&&py<sub+29)mode=2;
        }
        if(mode){
            grip19=(struct drag_info19){mode,desk,rail,top,cut,total,w,px,py};
            return;
        }
        int pos=dock_hit17(px,py);
        if(pos>=0){drag_home17=pos;return;}
        if(py>=head&&py<head+31){
            if(px>=pad+240&&px<pad+leftw-187){gui_launch14(101);return;}
            if(px>=rail)gui_launch14(74);
            else if(px>=pad+leftw-95){arrange17=!arrange17;chosen17=-1;home_more17=0;}
            else if(px>=pad+leftw-182&&!arrange17)home_more17=!home_more17;
            else if(px>=pad+114&&px<pad+234)gui_launch14(75+(px-pad-114)/40);
            return;
        }
        if(px>=rail&&px<w-pad){
            if(py>=meter&&py<meter+box&&px>=rail+side-35){gui_launch14(102);return;}
            if(py>=meter&&py<meter+box){gui_launch14(py>meter+box-41?78:70);return;}
            if(py>=sub&&py<sub+low){
                int j=py>=sub+32?(py-sub-32)/24:-1;
                gui_launch14(j>=0&&j<recent&&low>=56+j*24?80+ids[j]:65);
            }
        }
        return;
    }
    unsigned tile=ui18.light?0xffffff:0x192941,ink=ui18.light?0x183353:LIGHT;
    int folderWidth=leftw-427;
    if(folderWidth>=46){
        const char *s=*ui18.folder[desk]?ui18.folder[desk]:folderWidth<82?"+Dir":"+ Folder";
        char shortname[32];int cap=(folderWidth-10)/8;
        if(cap>30)cap=30;
        int i=0;while(s[i]&&i<cap){shortname[i]=s[i];i++;}shortname[i]=0;
        home_btn17(x+pad+240,y+head,folderWidth,30,shortname,ink,tile);
    }
    home_text14(x+pad,y+head+8,arrange17?"SWAP TILES":home_more17?"MORE APPS":"PINNED",ui18.light?0x334b68:0xb8c6e7,ui18.light?0xeaf1fc:0x101a2c);
    for(int i=0;i<3;i++){
        char digit[]={(char)('1'+i),0};
        home_btn17(x+pad+114+40*i,y+head,34,30,digit,i==(int)desk?0x0d202c:LIGHT,i==(int)desk?accent:0x293551);
    }
    if(!arrange17)home_btn17(x+pad+leftw-182,y+head,80,30,home_more17?"Pinned":"More",LIGHT,0x293551);
    home_btn17(x+pad+leftw-95,y+head,95,30,arrange17?"Done":"Arrange",accent,0x19394a);
    home_btn17(x+rail,y+head,side,30,grip19.mode>=3?"Release to resize":grip19.mode?"Drop on other widget":"Notifications   /   F10",0xe1d7ff,0x352d58);
    for(int i=0;i<rows*4;i++){
        int a=i+(arrange17?0:home_more17*8);
        const struct home_tile14 *t=home_tiles14+prefs17.order[desk][a];
        int l=pad+(i%4)*home_width17/4,r=pad+(i%4+1)*home_width17/4-8;
        int up=top+(i/4)*dh/rows,down=top+(i/4+1)*dh/rows-8;
        int mid=(l+r)/2,cy=(up+down)/2;
        unsigned color=(chosen17==a||drag_home17==a)?(ui18.light?0xc7f6ed:0x285562):tile;
        home_box14(x+l,y+up,r-l,down-up,color);
        if(down-up>=80){
            int scale=down-up>=91?2:1;
            home_icon14(t->icon,x+mid-12*scale,y+cy-12*scale-12,scale);
            home_text14(x+mid-4*(int)lx_len(t->name),y+cy+12*scale-2,t->name,ink,color);
        }else{
            int inset=r-l>=140?16:6;
            home_icon14(t->icon,x+l+inset,y+cy-12,1);
            home_text14(x+l+inset+32,y+cy-7,t->name,ink,color);
        }
    }
    unsigned cpu=vm_cpu17(),used=0;
    for(unsigned i=0;i<MC_FILES;i++)used+=!!ramfiles[i].used;
    home_box14(x+rail,y+meter,side,box,0x1a2741);
    rect(x+rail+side-21,y+meter+box-8,10,2,0x7391b5);
    int tx=x+rail+15,sw=side-30,gap=(box-36)/3;
    home_text14(tx+18,y+meter+10,"LIVE STATUS",0xced8fb,0x1a2741);
    home_text14(tx+sw-56,y+meter+10,diskready?"DISK ON":"NO DISK",diskready?AQUA:FRUIT,0x1a2741);
    if(cpu<=100)home_metric17(tx,y+meter+34,sw,"VM CPU",cpu,100,accent,"%");
    else home_text14(tx,y+meter+34,"Sampling VM CPU...",MUTED,0x1a2741);
    home_metric17(tx,y+meter+34+gap,sw,"RAM pages",(unsigned)allocated_pages,(unsigned)usable_kib/4,0xd0aaff,"");
    home_metric17(tx,y+meter+34+gap*2,sw,"Disk slots",used,MC_FILES,AQUA," / 16384");

    if(low>=36){
        home_box14(x+rail,y+sub,side,low,0x1a2741);
        home_text14(tx+18,y+sub+9,"RECENT DOCUMENTS",0xced8fb,0x1a2741);
        home_text14(tx+sw-24,y+sub+9,"All",accent,0x1a2741);
        if(!recent&&low>=60)home_text14(tx,y+sub+36,"No open documents",MUTED,0x1a2741);
        if(!recent&&low>=88)home_text14(tx,y+sub+low-25,"Drag titles or dividers",accent,0x1a2741);
        for(int k=0;k<recent&&low>=56+k*24;k++){
            const Document *d=lx_docs+ids[k];
            const char *s=d->path;int max=(sw-20)/8;
            if((int)lx_len(s)>max)s+=lx_len(s)-max;
            int yy=y+sub+36+k*24;
            rect(tx,yy+3,6,7,d->dirty?FRUIT:AQUA);
            home_text14(tx+15,yy,s,LIGHT,0x1a2741);
        }
    }
    for(int k=1;k<=2;k++){
        int yy=y+(k==1?meter:sub);
        for(int i=0;i<6;i++)rect(tx+i%2*5,yy+11+i/2*4,3,2,accent);
        if(grip19.mode==k)rect(x+rail+9,yy+1,side-18,2,accent);
    }
    rect(x+rail-8,y+top+total/2-12,3,34,accent);
    rect(x+rail+side/2-19,y+cut-1,38,3,accent);
}
