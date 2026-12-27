/* R17 Home uses the same dock, pinned application IDs, recent files,
   drag state and scene preference as the optional widget layout. */
extern int r17_widgets(void);
extern int r17_extra(void);
static void classic_home_sky14(int x,int y,int w,int h){
    static const unsigned palette[][9]={
        {0x121e44,0x182558,0x6554c0,0xff89b2,0x8058b9,0x533e97,0x393379,0x212754,0x0b1531},
        {0x112d40,0x15587a,0x238d96,0xf1c989,0x509795,0x34787d,0x20516d,0x183655,0x0b1c30},
        {0x311e3c,0x6e2d58,0xd44d76,0xffb976,0xc66171,0x934666,0x643256,0x402044,0x211431}
    };
    static const uint8_t ridges[4][33]={
        {56,53,48,42,47,53,48,47,43,46,38,44,37,39,28,33,40,33,39,35,43,44,49,46,38,42,34,31,28,38,44,35,39},
        {60,55,49,44,52,54,48,51,54,52,48,51,43,39,35,43,47,41,49,46,50,52,54,53,47,51,46,44,38,40,35,42,41},
        {56,55,56,55,56,53,48,51,53,48,52,43,48,40,47,30,40,45,48,53,56,58,58,58,56,53,51,47,43,48,49,44,41},
        {47,53,60,59,58,57,61,57,54,56,53,55,48,51,46,50,53,56,55,57,58,58,58,58,57,56,55,51,48,51,48,51,55}
    };
    const unsigned *c=palette[theme%3];
    int night=theme%3==0;
    int cx=w*71/100,cy=h*(night?33:41)/100,r=h*(night?19:29)/100,shore=58*h/72;
    int unit=h>=132&&w>=760?2:1;
    if(r>w/12)r=w/12;
    for(int j=0;j<h;j+=3){
        int t=j*256/shore;
        unsigned sky=t<135?home_blend14(c[1],c[2],t*256/135):
                     t<256?home_blend14(c[2],c[3],(t-135)*256/121):
                     home_blend14(c[5],c[7],(j-shore)*256/(h-shore));
        for(int i=0;i<w;i+=6){
            int u=i*256/w,d=(i>cx?i-cx:cx-i)*256/w;
            int glow=d<64?(64-d)*2:0,fade=u<46?0:u<157?(u-46)*256/111:256;
            unsigned tint=home_blend14(sky,t<256?c[3]:0xf598b5,glow);
            /* Two folds of northern light above the lake. INTEGER pixel
               gradients keep the same appearance in Solo and VGA. */
            if(night&&u>60&&j<shore){
                static const uint8_t wave[17]={0,0,0,0,38,27,22,17,24,21,8,5,15,17,12,4,1};
                int l=u/16,f=u%16,edge=(wave[l]*(16-f)+wave[l+1]*f)/16;
                int dx=38*j/h-edge;
                int glow16=dx>0?130-dx*57:130+dx*10;
                int amp=u<152?(u-60)*3:u<190?(190-u)*7:(u-190)*3;
                if(amp>254)amp=254;
                if(glow16>0)tint=home_blend14(tint,0x39ffce,(glow16+(i%11-5)*2)*amp/256>0?
                    (glow16+(i%11-5)*2)*amp/256:0);
            }
            rect(x+i,y+j,w-i<6?w-i:6,h-j<3?h-j:3,home_blend14(c[0],tint,fade));
        }
    }
    unsigned stars=16;
    for(int i=0;i<w/(night?10:18);i++){
        stars=1664525u*stars+1013904223u;
        int u=x+w*38/100+3+(int)(stars&65535)*(62*w/100-7)/65536;
        int v=y+3+(int)(stars>>16)*(h/3)/65536;
        if(i%9==0){rect(u-2,v,5,1,0xf6e8ff);rect(u,v-2,1,5,0xf6e8ff);}
        else pixel(u,v,0xf5c8f8);
    }
    for(int j=-r,dx=0;j<=r;j+=unit){
        while(dx*dx+j*j>r*r)dx--;
        while((dx+1)*(dx+1)+j*j<=r*r)dx++;
        if(!night&&j>r/3&&(j/unit)%5==0)continue;
        rect(x+cx-dx,y+cy+j,dx*2+1,unit,home_blend14(0xfff4c1,0xff9c79,(j+r)*128/r));
    }
    static const uint8_t mist[][3]={
        {42,21,4},{44,20,4},{55,29,15},{56,28,8},{58,27,3},{61,30,5},
        {70,36,18},{73,35,11},{75,34,3},{81,17,8},{84,16,3},{93,23,6}
    };
    for(unsigned i=night?2:0;i<sizeof mist/sizeof mist[0];i++)
        rect(x+w*mist[i][0]/100,y+h*mist[i][1]/72,w*mist[i][2]/100,unit,
             home_blend14(c[2],0xffd4a1,night?63:i<2?40:i<9?176:70));
    for(int i=0;i<w;i+=unit){
        int u=512*i/w,fade=u<96?0:u<270?(u-96)*256/174:256;
        int sw=w-i<unit?1:unit;
        for(int k=0;k<4;k++){
            int top=home_ridge15(ridges[k],u)*h/72;
            if(top>=shore)continue;
            unsigned face=home_blend14(c[0],c[k+4],fade);
            rect(x+i,y+top,sw,shore-top,face);
            if(k==2&&u>184&&u<282&&ridges[2][u/16+1]<ridges[2][u/16]){
                int n=(u%16)/3*unit;
                if(n&&top+n<shore)rect(x+i,y+top,sw,n,c[5]);
            }
        }
    }
    for(int i=0;i<45;i++){
        stars=1664525u*stars+1013904223u;
        int j=(stars>>16)%(h-shore),spread=r+j*2;
        int left=cx+(int)((stars&65535)%(spread*2))-spread;
        int sw=(3+i%14)*unit;
        if(left<0||left+sw>w)continue;
        rect(x+left,y+shore+j,sw,1,i%3?0xe690bd:0xffc68d);
    }
    /* The tiny illuminated observatory, its tower and foothills. */
    int base=h*52/72,bx=x+86*w/100,by=y+base;
    unsigned ink=c[8];
    for(int i=0;i<w;i+=unit){
        int u=i*1000/w;
        int top=u<465?64-u/39:u<657?53+(u-465)/9:u<778?74:u<815?74-(u-778)*22/37:u<925?52:52-(u-925)/6;
        int v=top*h/72;
        if(v>=h)continue;
        unsigned face=u<320?home_blend14(c[0],ink,u*256/320):ink;
        rect(x+i,y+v,w-i<unit?1:unit,h-v,face);
    }
    static const uint8_t trees[][2]={
        {22,5},{28,7},{31,9},{34,6},{37,13},{39,8},{41,11},
        {44,17},{46,13},{48,7},{49,12},{51,8},{54,10},{56,6},{58,4},
        {81,5},{83,6},{94,9},{95,15},{97,12},{98,17}
    };
    for(unsigned i=0;i<sizeof trees/sizeof trees[0];i++){
        int pct=trees[i][0],n=trees[i][1]*h/144;
        if(n<2)continue;
        int top=pct<47?64-pct*10/39:pct<60?53+(pct*10-465)/9:
                pct<82?74-(pct*10-778)*22/37:pct<93?52:52-(pct*10-925)/6;
        int tx=x+w*pct/100,ty=y+top*h/72+3;
        for(int j=0;j<n;j++){
            int half=j/2+j%4/2;
            if(tx-half>=x&&tx+half<x+w)rect(tx-half,ty-2*n+j*2,2*half+1,2,ink);
        }
    }
    for(int j=0;j<=9;j++){
        int span=j<1?3:j<2?5:j<4?7:j<6?8:9;
        rect(bx-span*unit,by-(19-j)*unit,2*span*unit,unit,ink);
        if(j>0&&j<7)rect(bx-span*unit,by-(19-j)*unit,2*unit,unit,c[5]);
    }
    rect(bx-10*unit,by-10*unit,20*unit,12*unit,ink);
    rect(bx-15*unit,by-5*unit,30*unit,7*unit,ink);
    rect(bx-10*unit,by-10*unit,20*unit,unit,c[6]);
    rect(bx+2*unit,by-22*unit,2*unit,12*unit,ink);
    rect(bx+12*unit,by-27*unit,unit,24*unit,ink);
    rect(bx+10*unit,by-19*unit,5*unit,unit,ink);
    rect(bx+12*unit,by-28*unit,unit,2*unit,0xff899a);
    for(int i=-4;i<=4;i++)rect(bx+i*3*unit,by-4*unit,2*unit,2*unit,i%3?0xffc781:0xff8667);
}

/* The browser globe from assets/icons.mjs and a matching speaker. Both
   use the same 24-pixel grid as native_icon. Zero is transparent. */
static void classic_home_service15(int id,int x,int y,int w,int h){
    static const unsigned accents[]={0x8bdeff,0xe4c0ff,0x66efc7};
    static const unsigned fills[]={0x203b5b,0x382e5d,0x153c47};
    static const char *const name[]={"System Center","VXi9","M12"};
    static const char *const hint[]={"F1 - F12","Local assistant","Coprocessor"};
    if(r17_extra()){home_service15(id,x,y,w,h);return;}
    unsigned accent=accents[id],fill=fills[id];
    home_box14(x,y,w,h,fill);
    int cy=y+h/2;
    if(h<30||w<168){
        const char *s=!id&&w<116?"System":name[id];
        int n=lx_len(s);
        if(h<18||w<8*n+6)native_text(x+(w-n*6)/2,cy-3,s,1,accent);
        else home_text14(x+(w-n*8)/2,cy-7,s,accent,fill);
        return;
    }
    int ix=x+(w>=275?27:20);
    if(id==0){
        home_box14(ix-12,cy-11,24,18,accent);
        rect(ix-10,cy-9,20,14,fill);
        rect(ix-2,cy+7,4,3,accent);rect(ix-7,cy+10,14,2,accent);
        for(int j=0;j<4;j++)rect(ix-7+j*4,cy+2-j*2,2,2+j*2,accent);
    }else if(id==1){
        home_box14(ix-12,cy-10,24,18,accent);
        for(int j=0;j<5;j++)rect(ix-8,cy+7+j,5-j,1,accent);
        for(int j=0;j<3;j++)rect(ix-7+j*6,cy-3,3,3,fill);
    }else{
        for(int j=0;j<4;j++){
            rect(ix-7+j*4,cy-12,2,24,accent);
            rect(ix-12,cy-7+j*4,24,2,accent);
        }
        home_box14(ix-9,cy-9,18,18,accent);
        rect(ix-7,cy-7,14,14,fill);rect(ix-4,cy-4,8,8,accent);
    }
    int tx=ix+23;
    if(w>=306&&h>=38){
        native_text(tx,cy-7,name[id],2,LIGHT);
        if(id==0){
            home_box14(x+w-90,cy-11,73,22,0x142c49);
            home_text14(x+w-81,cy-7,hint[id],accent,0x142c49);
        }else home_text14(tx+76,cy-7,hint[id],accent,fill);
    }else if(w>=188&&h>=38){
        home_text14(tx,cy-15,name[id],LIGHT,fill);
        home_text14(tx,cy+2,hint[id],accent,fill);
    }else home_text14(tx,cy-7,name[id],LIGHT,fill);
}
static void classic_home_dash17(int x,int y,int w,int h,int click,int start,int by,int bh){
    unsigned desk=home_stats17(0)%3;
    int px=click?x:-1,py=click?y:-1;
    int pad=16,side=w*31/100,rail=w-pad-side,leftw=rail-pad-12;
    int head=start+5,top=head+42,dh=h-top-8;
    int box=dh>=245?150:130,sub=top+box+10;
    home_left17=pad;home_top17=top;home_width17=leftw+8;home_height17=dh;
    int rows=arrange17?4:2;
    unsigned ids[3];int recent=recent_ids17(ids);
    if(click){
        int pos=dock_hit17(px,py);
        if(pos>=0){drag_home17=pos;return;}
        if(py>=head&&py<head+31){
            if(px>=rail)gui_launch14(74);
            else if(px>=pad+leftw-95){arrange17=!arrange17;chosen17=-1;home_more17=0;}
            else if(px>=pad+leftw-182&&!arrange17)home_more17=!home_more17;
            else if(px>=pad+114&&px<pad+234)gui_launch14(75+(px-pad-114)/40);
            return;
        }
        if(px>=rail&&px<w-pad){
            if(py>=top&&py<top+box){gui_launch14(py>top+box-41?78:70);return;}
            if(py>=sub&&py<h-16){
                int j=py>=sub+32?(py-sub-32)/24:-1;
                gui_launch14(j>=0&&j<recent?80+ids[j]:65);
            }
        }
        return;
    }
    home_text14(x+pad,y+head+8,arrange17?"SWAP TILES":home_more17?"MORE APPS":"PINNED",0xb8c6e7,0x141930);
    for(int i=0;i<3;i++){
        char digit[]={(char)('1'+i),0};
        home_btn17(x+pad+114+40*i,y+head,34,30,digit,i==(int)desk?0x0d202c:LIGHT,i==(int)desk?AQUA:0x293551);
    }
    if(!arrange17)home_btn17(x+pad+leftw-182,y+head,80,30,home_more17?"Pinned":"More",LIGHT,0x293551);
    home_btn17(x+pad+leftw-95,y+head,95,30,arrange17?"Done":"Arrange",AQUA,0x19394a);
    home_btn17(x+rail,y+head,side,30,"Notifications   /   F10",0xe1d7ff,0x352d58);
    for(int i=0;i<rows*4;i++){
        int a=i+(arrange17?0:home_more17*8);
        const struct home_tile14 *t=home_tiles14+prefs17.order[desk][a];
        int l=pad+(i%4)*home_width17/4,r=pad+(i%4+1)*home_width17/4-8;
        int up=top+(i/4)*dh/rows,down=top+(i/4+1)*dh/rows-8;
        int mid=(l+r)/2,cy=(up+down)/2;
        unsigned color=(chosen17==a||drag_home17==a)?0x285562:0x212d4b;
        home_box14(x+l,y+up,r-l,down-up,color);
        if(down-up>=80){
            int scale=down-up>=91?2:1;
            home_icon14(t->icon,x+mid-12*scale,y+cy-12*scale-12,scale);
            home_text14(x+mid-4*(int)lx_len(t->name),y+cy+12*scale-2,t->name,LIGHT,color);
        }else{
            int inset=r-l>=140?16:6;
            home_icon14(t->icon,x+l+inset,y+cy-12,1);
            home_text14(x+l+inset+32,y+cy-7,t->name,LIGHT,color);
        }
    }
    unsigned cpu=vm_cpu17(),used=0;
    for(unsigned i=0;i<MC_FILES;i++)used+=!!ramfiles[i].used;
    home_box14(x+rail,y+top,side,box,0x1a2741);
    int tx=x+rail+15,sw=side-30,gap=(box-36)/3;
    home_text14(tx,y+top+10,"LIVE STATUS",0xced8fb,0x1a2741);
    home_text14(tx+sw-56,y+top+10,diskready?"DISK ON":"NO DISK",diskready?AQUA:FRUIT,0x1a2741);
    if(cpu<=100)home_metric17(tx,y+top+34,sw,"VM CPU",cpu,100,0x75d7ff,"%");
    else home_text14(tx,y+top+34,"Sampling VM CPU...",MUTED,0x1a2741);
    home_metric17(tx,y+top+34+gap,sw,"RAM pages",(unsigned)allocated_pages,(unsigned)usable_kib/4,0xd0aaff,"");
    home_metric17(tx,y+top+34+gap*2,sw,"Disk slots",used,MC_FILES,AQUA," / 16384");
    int low=h-sub-16;
    if(low>=36){
        home_box14(x+rail,y+sub,side,low,0x1a2741);
        home_text14(tx,y+sub+9,"RECENT DOCUMENTS",0xced8fb,0x1a2741);
        home_text14(tx+sw-24,y+sub+9,"All",AQUA,0x1a2741);
        if(!recent&&low>=60)home_text14(tx,y+sub+36,"No open documents",MUTED,0x1a2741);
        for(int k=0;k<recent&&low>=56+k*24;k++){
            const Document *d=lx_docs+ids[k];
            const char *s=d->path;int max=(sw-20)/8;
            if((int)lx_len(s)>max)s+=lx_len(s)-max;
            int yy=y+sub+36+k*24;
            rect(tx,yy+3,6,7,d->dirty?FRUIT:AQUA);
            home_text14(tx+15,yy,s,LIGHT,0x1a2741);
        }
    }
}
static void classic_home14(int x,int y,int w,int h,int click){
    if(w<224||h<96)return;
#ifndef MC8_AUDIO14
    if(click&&!gui_launch14)return;
#endif
    int gap=h>=460&&w>=720?12:h>=270&&w>=440?8:3;
    int pad=gap==3?3:gap+4;
    int span=w-2*pad+gap,cols=w>=564?4:3,rows=12/cols;
    int hero=h<198?0:h>=460?h/3-40:h/3-28;
    if(hero>212)hero=212;
    if(hero<68||w<410)hero=0;
    int bh=hero>=116?36:hero>=88?30:h>=176?26:h>=118?20:15;
    int by=hero?hero-(hero>=116?24:hero>=88?12:6)-bh:pad;
    int inset=w>=600?32:w>=410?18:pad;
    if(!hero&&w<410)inset=(w-220)/2;
    if(!hero&&w>=410)inset=pad;
    int links=hero?hero+gap:by+bh+gap;
    int linkh=hero>=116?56:hero?44:h>=227?32:h>=156?23:h>=118?18:14;
    int grid=links+linkh+gap;
    int full=w>=850&&h>=494;
    if(full)dock_init17();
    if(click&&hero){
        int size=hero>=116&&w>=570?3:2;
        int mid=(by-size*7)/2+(hero>=130&&w>=620?7:0)+size*7/2;
        int vx=inset+54*size+12;
        if(x>=vx&&x<vx+40&&y>=mid-10&&y<mid+10){gui_launch14(200);return;}
    }
    if(!click&&hero){
        unsigned before=theme;
        if(full)theme=prefs17.skin[home_stats17(0)%3];
        classic_home_sky14(x,y,w,hero);
        theme=before;
        if(full){
            home_btn17(x+w-158,y+14,138,28,"Change scene",LIGHT,0x203052);
        }
        int size=hero>=116&&w>=570?3:2;
        int hy=y+(by-size*7)/2;
        if(hero>=130&&w>=620){
            hy+=7;
            native_text(x+inset,y+16,"WORKSPACE",1,0xaeb9ea);
            native_text(x+inset+66,y+16,lp_current(),1,AQUA);
        }
        native_text(x+inset,hy,"MC-8",size,LIGHT);
        native_text(x+inset+30*size,hy,"Home",size,AQUA);
        int vx=x+inset+54*size+12;
        home_box14(vx,hy+size*7/2-10,40,20,0x3b4372);
        home_text14(vx+8,hy+size*7/2-7,"R17",LIGHT,0x3b4372);
    }
    if(full&&click&&x>=w-158&&x<w-20&&y>=14&&y<42){
        int desk=home_stats17(0)%3;
        prefs17.skin[desk]=(prefs17.skin[desk]+1)%3;
        dock_write17();return;
    }
    int left=inset,compact=w<600;
    for(int k=0;k<2;k++){
        int bw=compact?(k?88:126):(k?116:156);
        if(click){
            if(x>=left&&x<left+bw&&y>=by&&y<by+bh){gui_launch14(k?1:3);return;}
        }else{
            unsigned bg=k?0xc7cbff:0x66efd0,fg=0x121d38;
            int bx=x+left,cy=y+by+bh/2,ix=bx+(compact?10:20);
            home_box14(bx,y+by,bw,bh,bg);
            if(k){
                for(int i=0;i<4;i++)rect(ix-5+i%2*7,cy-6+i/2*7,5,5,fg);
            }else{
                rect(ix-5,cy-1,12,2,fg);rect(ix,cy-6,2,12,fg);
            }
            home_text14(ix+(compact?10:16),cy-7,k?"All apps":"New document",fg,bg);
        }
        left+=bw+(compact?6:12);
    }
    if(w-left>=140){
        int wide=w-left>=276,bw=wide?238:128;
        if(click){
            if(x>=left&&x<left+bw&&y>=by&&y<by+bh){gui_launch14(73);return;}
        }else{
            int xx=x+left,cy=y+by+bh/2;
            home_box14(xx,y+by,bw,bh,0x8190cd);
            home_box14(xx+1,y+by+1,bw-2,bh-2,0x172542);
            if(bh>=24){
                home_box14(xx+14,cy-8,13,13,0x9bdaff);
                home_box14(xx+16,cy-6,9,9,0x172542);
                for(int j=0;j<6;j++)rect(xx+24+j,cy+2+j,2,2,0x9bdaff);
            }
            home_text14(xx+38,cy-7,"Quick Find",LIGHT,0x172542);
            if(wide)home_text14(xx+144,cy-7,"Ctrl+Alt+K",0xaebdea,0x172542);
        }
    }
    for(int i=0;i<3;i++){
        int l=pad+span*i/3,tw=pad+span*(i+1)/3-l-gap;
        if(click){
            if(x>=l&&x<l+tw&&y>=links&&y<links+linkh){gui_launch14(70+i);return;}
        }else classic_home_service15(i,x+l,y+links,tw,linkh);
    }
    if(full){classic_home_dash17(x,y,w,h,click,grid,by,bh);return;}
    int body=h-grid-pad+gap;
    for(int i=0;i<12;i++){
        int c=i%cols,r=i/cols;
        int l=pad+c*span/cols,t=grid+r*body/rows;
        int tw=pad+(c+1)*span/cols-l-gap,th=grid+(r+1)*body/rows-t-gap;
        if(click){
            if(x>=l&&x<l+tw&&y>=t&&y<t+th){gui_launch14(home_tiles14[i].action);return;}
        }else home_tile14(home_tiles14+i,x+l,y+t,tw,th,span/cols-gap,body/rows-gap);
    }
}
