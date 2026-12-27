/* Native cell editor and a scrollable cell-by-stage playback table. */
typedef struct {
    unsigned brush,painting,take,stage,slot,comparison,auto_play;
    uint64_t last;
} Palette;
static Palette brushes[LS_COUNT];
static int palette_tick(uint64_t ticks){
    int redraw=0;
    for(unsigned a=0;a<LS_COUNT;a++){
        Palette *b=&brushes[a];
        if(ctl[a].mode!=5)b->auto_play=0;
        if(b->auto_play&&ticks-b->last>=90){
            if(b->stage<16)b->stage++;
            if(b->stage==16)b->auto_play=0;
            b->last=ticks;redraw=1;
        }
    }
    return redraw;
}
static int palette_command(unsigned a,char **v,unsigned n){
    int sheet=str_eq(v[0],"playback");
    if(!sheet&&!str_eq(v[0],"paintbox"))return 0;
    Palette *b=&brushes[a];Frame *f=&apps[a].view;
    if(sheet){
        unsigned i=1,j=0;
        if(n>3||(n>=2&&(!parse(v[1],10,R_SLOTS,&i)||!i))||
           (n==3&&(!parse(v[2],10,R_SLOTS,&j)||!j||i==j))){print("playback TAKE [SECOND]\n");return 1;}
        if(!recent(a,i-1)||(j&&!recent(a,j-1))){print("Use controlled or trace first\n");return 1;}
        b->take=i-1;b->slot=b->stage=b->auto_play=0;b->comparison=j;
        print("Pick a stage or press PLAY\n");
        if(j)print("A above B. Gray means missing.\n");
    }else{
        unsigned color=f->s.cells[f->cursor];
        if(n>2||(n==2&&!word24(v[1],&color))){print("paintbox [HEX]\n");return 1;}
        b->brush=color;b->painting=n==2;
        print("Pick a cell or arm Paint\nSliders set the brush RGB\n");
    }
    ctl[a].spin=0;ctl[a].mode=sheet?5:4;return 1;
}
static void cell_watch(unsigned a,unsigned cell){
    Ledger *q=&ledgers[a];unsigned i=0;
    while(i<q->n&&q->watch[i]!=cell)i++;
    if(i<q->n){
        q->n--;
        for(;i<q->n;i++)q->watch[i]=q->watch[i+1];
    }else if(q->n<TRACE_MAX)q->watch[q->n++]=cell;
    else {print("Watchlist full\n");return;}
    num("Watching ",q->n);nl();
}
static int palette_panel(unsigned a,int x,int y,int w,int h,int pick){
    Frame *f=&apps[a].view;Palette *b=&brushes[a];
    int sheet=ctl[a].mode==5;
    if(!sheet&&ctl[a].mode!=4)return 0;
    if(w<196||h<110)return 1;
    int d=f->s.dimension,sz=w-102<h-24?w-102:h-24;
    if(pick){
        if(x<0||y<0||x>=w||y>=h)return 1;
        if(y>=h-19){
            int k=((x+1)*6-1)/w;
            if(k==5){ls_args(a,"desk");return 1;}
            if(sheet){
                if(k==0&&recent(a,b->take+1))b->take++;
                if(k==1&&b->take)b->take--;
                if(k==3){
                    b->auto_play=!b->auto_play;b->last=timer_ticks;
                    if(b->stage==16)b->stage=0;
                    return 1;
                }
                if(k==2){ls_args(a,"controlled");b->take=0;b->comparison=0;}
                if(k==4)ls_args(a,"paintbox");
                if(b->comparison==b->take+1)b->comparison=0;
                b->slot=b->stage=b->auto_play=0;
            }else{
                if(k==0||k==1)f->cursor=(f->cursor+d*d*(k?1:d-1))%f->s.count;
                if(k==2)cell_watch(a,f->cursor);
                if(k==3)ls_args(a,"undo");
                if(k==4)ls_args(a,"playback");
            }
            return 1;
        }
        if(sheet){
            Recording *r=recent(a,b->take);
            if(!r||x<23||x>=w-2||y<17||y>=h-36)return 1;
            b->slot=((y-17+1)*r->n-1)/(h-53);
            b->stage=((x-23+1)*17-1)/(w-25);
            b->auto_play=0;
            if(b->slot<r->n&&b->stage<17){
                HexTrace *t=&r->slot[b->slot][b->stage];
                neighbors(t);
                if(b->comparison){
                    const HexTrace *other=matched_cell(recent(a,b->comparison-1),t->index);
                    if(!other)print("No cell match in B\n");
                    else {
                        print("B ");hex(other[b->stage].output);print("  XOR ");
                        hex(t->output^other[b->stage].output);nl();
                    }
                }
            }
            return 1;
        }
        if(x<sz&&y<sz){
            unsigned cell=f->cursor/(d*d)*d*d+((y+1)*d-1)/sz*d+((x+1)*d-1)/sz;
            if(b->painting)lattice_edit(a,cell,b->brush);
            else {f->cursor=cell;b->brush=f->s.cells[cell];}
            inspect(f);
        }else if(x>=sz+5&&x<w-4){
            if(y<18)b->painting=!b->painting;
            else if(y>=22&&y<70){
                int shift=16-8*((y-22)/16);
                unsigned level=(x-sz-5)*255/(w-sz-10);
                b->brush=(b->brush&~(255u<<shift))|(level<<shift);
            }else if(y>=70&&y<=85){lattice_edit(a,f->cursor,b->brush);inspect(f);}
        }
        return 1;
    }
    rect(x,y,w,h,0x101c30);
    static const char *const buttons[2][6]={{"Z-","Z+","WATCH","UNDO","TRACE","DESK"},{"PREV","NEXT","TAKE","PLAY","PAINT","DESK"}};
    for(int j=0;j<6;j++){
        int left=x+j*w/6,width=(j+1)*w/6-j*w/6-1;
        rect(left,y+h-18,width,18,j==4?0x176569:0x283d5d);
        native_text(left+1,y+h-12,sheet&&j==3&&b->auto_play?"PAUSE":buttons[sheet][j],1,0xd1edff);
    }
    if(sheet){
        Recording *r=recent(a,b->take);
        if(!r){native_text(x+4,y+4,"NO CAPTURE",1,0xe5aa4b);return 1;}
        unsigned slot=b->slot<r->n?b->slot:0,stage=b->stage<17?b->stage:0;
        native_text(x+3,y+4,"TAKE",1,0xa8cde5);native_num(x+36,y+4,b->take+1,1,MASK);
        native_text(x+66,y+4,"CELL",1,0xa8cde5);native_num(x+96,y+4,r->slot[slot][0].index,1,MASK);
        native_text(x+136,y+4,"OP",1,0xa8cde5);native_num(x+156,y+4,stage+1,1,MASK);
        Recording *other=b->comparison?recent(a,b->comparison-1):0;
        unsigned common=0,different=0;
        for(unsigned i=0;i<r->n;i++){
            const HexTrace *second=matched_cell(other,r->slot[i][0].index);
            if(second){common++;different+=second[stage].output!=r->slot[i][stage].output;}
            int top=y+17+i*(h-53)/r->n,bottom=y+17+(i+1)*(h-53)/r->n;
            if(bottom-top>=9)native_num(x+2,top,i+1,1,0xb7d0e8);
            for(unsigned k=0;k<17;k++){
                int l=x+23+k*(w-25)/17,width=(k+1)*(w-25)/17-k*(w-25)/17;
                const HexTrace *t=&r->slot[i][k];
                int hrow=bottom-top-1;
                if(other){
                    int half=hrow/2;
                    rect(l,top,width-1,half,t->output);
                    rect(l,top+half,width-1,hrow-half,second?second[k].output:0x596679);
                }else rect(l,top,width-1,hrow,t->output);
                if(k==stage)rect(l,top,1,hrow,i==slot?MASK:0x8eaac2);
            }
        }
        native_text(x+4,y+h-31,stages[stage],1,0x5fe7ca);
        if(other){
            native_text(x+w-90,y+h-31,"B",1,0xa8cde5);native_num(x+w-82,y+h-31,b->comparison,1,MASK);
            native_text(x+w-59,y+h-31,"DIFF",1,0xa8cde5);native_num(x+w-33,y+h-31,different,1,0xffb95b);
            native_text(x+w-20,y+h-31,"/",1,0xadcbea);native_num(x+w-13,y+h-31,common,1,MASK);
        }else native_text(x+w-66,y+h-31,r->linked?"JOB TRACE":"CAPTURE",1,0xadcbea);
        return 1;
    }
    unsigned start=f->cursor/(d*d)*d*d;
    for(int j=0;j<d;j++)for(int i=0;i<d;i++){
        int l=i*sz/d,r=(i+1)*sz/d,t=j*sz/d,u=(j+1)*sz/d;
        unsigned idx=start+j*d+i;
        rect(x+l,y+t,r-l-1,u-t-1,f->s.cells[idx]);
        if(idx==f->cursor)rect(x+l,y+t,r-l,1,MASK);
    }
    int left=x+sz+5,width=w-sz-9;
    rect(left,y+1,width,17,b->painting?0xa14747:0x246366);
    native_text(left+5,y+6,b->painting?"PAINT ON":"PICK COLOR",1,MASK);
    for(int j=0;j<3;j++){
        int shift=16-j*8,level=(b->brush>>shift)&255;
        int top=y+23+j*16;
        for(int i=0;i<width;i++)rect(left+i,top,1,11,(unsigned)(i*255/(width-1))<<shift);
        rect(left+level*(width-1)/255,top,1,12,MASK);
    }
    rect(left,y+70,width,15,b->brush);native_text(left+5,y+74,"APPLY",1,(b->brush&0x8000)?0:MASK);
    if(h>=130){
        native_text(left,y+93,"PLANE",1,0xa5d3ef);native_num(left+39,y+93,f->cursor/d/d,1,MASK);
    }
    if(h>=151){
        native_text(left,y+109,"WATCH",1,0xa5d3ef);native_num(left+39,y+109,ledgers[a].n,1,MASK);
    }
    return 1;
}
