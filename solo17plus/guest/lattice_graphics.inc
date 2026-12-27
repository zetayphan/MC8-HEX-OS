/* Signed 10-bit fixed point sine, sampled at whole degrees. */
static const int16_t quadrant[91]={0,18,36,54,71,89,107,125,143,160,178,195,213,230,248,265,282,299,316,333,350,367,384,400,416,433,449,465,481,496,512,527,543,558,573,587,602,616,630,644,658,672,685,698,711,724,737,749,761,773,784,796,807,818,828,839,849,859,868,878,887,896,904,912,920,928,935,943,949,956,962,968,974,979,984,989,994,998,1002,1005,1008,1011,1014,1016,1018,1020,1022,1023,1023,1024,1024};
static int ls_sin(int a) {
    a=(a%360+360)%360;
    return (a<180?1:-1)*quadrant[a%180>90?180-a%180:a%180];
}
static int angle(int value){return (value%360+360)%360;}
int lattice_rotate(unsigned a,int dx,int dy) {if(a>=LS_COUNT)return 0;APP11_SCOPE(a,0) 
    if(ctl[a].mode!=1)return 0;
    struct control *c=&ctl[a];
    c->yaw=angle(c->yaw+dx%360); c->pitch=angle(c->pitch+dy%360);
    return 1;
}
int lattice_zoom(unsigned a,int delta) {if(a>=LS_COUNT)return 0;APP11_SCOPE(a,0) 
    if(ctl[a].mode!=1)return 0;
    int z=ctl[a].zoom;
    if(delta>0&&z<300)z=z>290?300:z+10;
    if(delta<0&&z>30)z=z<40?30:z-10;
    ctl[a].zoom=z;
    return 1;
}
static unsigned tint(unsigned c,unsigned shade) {
    unsigned r=(c>>16)*shade/256,g=(c>>8&255)*shade/256,b=(c&255)*shade/256;
    return (r<<16)|(g<<8)|b;
}
/* Rotate the full grid, then draw back to front via depth buckets. old
 * doubles as linked-list storage. Picking repeats exactly the draw order. */
static int volume(unsigned a,int x,int y,int w,int h,int mouse,int mx,int my) {
    struct control *c=&ctl[a];
    Frame *f=&apps[a].view;
    int n=f->s.dimension,scale=(w<h?w:h);
    if(!n||scale<2)return -1;
    int cy=ls_sin(90+c->yaw),sy=ls_sin(c->yaw),cp=ls_sin(90+c->pitch),sp=ls_sin(c->pitch);
    unsigned start[256]={0};
    int chosen=-1;
    for(unsigned i=0;i<f->s.count;i++){
        int rx=2*((int)i%n)+1-n,ry=2*((int)i/n%n)+1-n,rz=2*((int)i/(n*n))+1-n;
        int x1=rx*cy+rz*sy,z1=rz*cy-rx*sy;
        int y1=ry*cp-z1*sp/1024,z2=ry*sp+z1*cp/1024;
        int depth=128+z2*70/(n*1024);
        if(depth<0||depth>255)continue;
        int64_t gain=(int64_t)scale*c->zoom*340;
        int64_t den=(int64_t)n*1024*350*(468-depth)/100;
        int sx=w/2+(int)(gain*x1/(den*100LL));
        int sy2=h/2+(int)(gain*y1/(den*100LL));
        if(sx<0||sy2<0||sx>=w||sy2>=h)continue;
        next[i]=(unsigned)sx|((unsigned)sy2<<16);
        old[i]=start[depth];start[depth]=i+1;
    }
    for(int d=0;d<256;d++)for(unsigned node=start[d];node;node=old[node-1]) {
        unsigned i=node-1;
        int px=next[i]&65535,py=next[i]>>16;
        int radius=(int)((int64_t)scale*c->zoom*(d+100)/(n*220000));
        if(radius<1)radius=1;
        int l=px-radius,r=px+radius,t=py-radius,b=py+radius;
        if(l<0)l=0;
        if(t<0)t=0;
        if(r>w)r=w;
        if(b>h)b=h;
        if(mouse){
            if(mx>=l&&mx<r&&my>=t&&my<b)chosen=i;
            continue;
        }
        unsigned raw=f->s.cells[i];
        if(apps[a].heat) {
            unsigned m=((raw>>16)+(raw>>8&255)+(raw&255))/3;
            raw=(m<<16)|((255-absd(255,2*m))<<8)|(255-m);
        }
        unsigned color=tint(raw,80+2*d/3);
        rect(x+l,y+t,r-l,b-t,color);
        if(r-l>3&&b-t>3){
            rect(x+l,y+t,r-l,1,raw);
            rect(x+l,y+b-1,r-l,1,tint(color,135));
        }
    }
    if(!mouse) {
        /* The selected cell's highlight remains visible through the cloud. */
        unsigned idx=f->cursor;
        int visible=0;
        for(unsigned j=0;j<256&&!visible;j++)
            for(unsigned node=start[j];node;node=old[node-1])if(node-1==idx){visible=1;break;}
        if(visible) {
            int u=next[idx]&65535,v=next[idx]>>16;
            if(u>=4&&u+4<w&&v>=4&&v+4<h){
                rect(x+u-4,y+v-4,9,1,MASK);rect(x+u-4,y+v+4,9,1,MASK);
                rect(x+u-4,y+v-4,1,9,MASK);rect(x+u+4,y+v-4,1,9,MASK);
            }
        }
    }
    return chosen;
}
static void graph_plot(unsigned a,int x,int y,int w,int h) {
    Project *p=&apps[a];
    unsigned count=p->size?p->size:64;
    unsigned values[64];
    for(unsigned i=0;i<count;i++)values[i]=p->size?p->log[(p->head+64-count+i)%64].value:p->view.s.cells[i];
    static const unsigned inks[]={0xff5f76,0x55f4aa,0x59aaff};
    for(int i=1;i<4;i++)rect(x,y+h*i/4,w,1,0x253952);
    for(int i=1;i<8;i++)rect(x+w*i/8,y,1,h,0x233448);
    for(int j=0;j<3;j++) {
        int prev=-1;
        for(int k=0;k<w;k++) {
            unsigned t=w==1?0:k*(count-1)*256/(w-1);
            unsigned i=t>>8,f=t&255;
            unsigned v1=(values[i]>>(16-8*j))&255;
            unsigned v2=(values[i+1<count?i+1:i]>>(16-8*j))&255;
            int height=(v1*(256-f)+v2*f)*(h-1)/(255*256);
            if(prev<0)prev=height;
            rect(x+k,y+h-1-(height>prev?height:prev),1,absd(height,prev)+1,inks[j]);
            prev=height;
        }
    }
}
static int plot_view(unsigned a,int x,int y,int w,int h) {
    if(ctl[a].mode==1){volume(a,x,y,w,h,0,0,0);return 1;}
    if(ctl[a].mode==2){graph_plot(a,x,y,w,h);return 1;}
    return 0;
}
static int pick_view(unsigned a,int x,int y,int w,int h){
    Project *p=&apps[a];
    if(ctl[a].mode==1){
        int id=volume(a,0,0,w,h,1,x,y);
        if(id>=0){p->view.cursor=id;inspect(&p->view);}
        return 1;
    }
    if(ctl[a].mode==2&&x>=0&&x<w&&y>=0&&y<h){
        unsigned n=p->size?p->size:64;
        unsigned i=w==1?0:((unsigned)x*(n-1)+(w-1)/2)/(w-1);
        if(p->size) {
            const struct reading *r=&p->log[(p->head+64-n+i)%64];
            num("Sample tick ",r->tick);num("  Cell ",r->index);print("  RGB ");hex(r->value);nl();
        }else {p->view.cursor=i;inspect(&p->view);}
        return 1;
    }
    return 0;
}
static int view_command(unsigned a,char **v,unsigned n){
    struct control *c=&ctl[a];unsigned x=0,y=0;
    if(n==1&&str_eq(v[0],"2d")){c->mode=c->spin=0;print("Slice view\n");return 1;}
    if(n==1&&str_eq(v[0],"graph")){
        c->mode=2;c->spin=0;
        print(apps[a].size?"RGB timeline. Click for detail\n":"First 64 cells. Step to sample\n");
        return 1;
    }
    if(n==1&&str_eq(v[0],"slice")){c->mode=c->spin=0;return 0;}
    if(!str_eq(v[0],"3d")&&!str_eq(v[0],"rotate")&&!str_eq(v[0],"zoom")&&!str_eq(v[0],"spin"))return 0;
    if(!c->zoom){c->yaw=29;c->pitch=20;c->zoom=100;}
    c->mode=1;
    if(str_eq(v[0],"rotate")){
        if(n==1)lattice_rotate(a,15,0);
        else if(n==3&&parse(v[1],10,360,&x)&&parse(v[2],10,360,&y)){c->yaw=x%360;c->pitch=y%360;}
        else {print("rotate YAW PITCH (0..360)\n");return 1;}
    }else if(str_eq(v[0],"zoom")){
        if(n==2&&parse(v[1],10,300,&x)&&x>=30)c->zoom=x;
        else {print("zoom 30..300\n");return 1;}
    }else if(str_eq(v[0],"spin"))c->spin=!c->spin;
    num("Yaw ",c->yaw);num("  Tilt ",c->pitch);num("  Zoom ",c->zoom);
    print(c->spin?"%  Spin\n":"%\n");return 1;
}
