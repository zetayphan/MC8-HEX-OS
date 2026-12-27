/* Window timeline. Independent of the cross-application undo/checkpoint pool.
   Pack cells to RGB triples so a large grid does not reserve space in every
   slot. A restored capture only branches when another mark is actually made. */
typedef struct {
    TxBoundary log;
    unsigned start,size,period,checksum;
    uint64_t tick;
} TpMark;
static struct {
    TpMark slots[32];uint8_t image[2*1024*1024];unsigned n,at,bytes;
} tp_marks;
static void tp_capture_mark(Project *p,const char *label){
    unsigned size=frame_size(&p->view);
    if(tp_marks.n){
        TpMark *m=tp_marks.slots+tp_marks.at;
        tp_marks.n=tp_marks.at+1;tp_marks.bytes=m->start+m->size;
    }
    while(tp_marks.n==32||tp_marks.bytes+size>sizeof tp_marks.image){
        unsigned lost=tp_marks.slots[0].size;
        tp_marks.n--;tp_marks.bytes-=lost;
        for(unsigned i=0;i<tp_marks.bytes;i++)tp_marks.image[i]=tp_marks.image[i+lost];
        for(unsigned i=0;i<tp_marks.n;i++){
            tp_marks.slots[i]=tp_marks.slots[i+1];tp_marks.slots[i].start-=lost;
        }
    }
    tp_marks.at=tp_marks.n++;
    TpMark *m=tp_marks.slots+tp_marks.at;
    tx_live();m->log=tx_current;
    memcpy(m->log.label,label,tp_len(label)+1);
    m->period=p->period;m->tick=p->view.s.tick;m->checksum=p->view.s.checksum;
    m->start=tp_marks.bytes;m->size=size;
    store_record(&p->view,tp_marks.image+m->start);tp_marks.bytes+=size;
}
static int tp_restore_mark(Project *p,unsigned index){
    if(index>=tp_marks.n)return 0;
    TpMark *m=tp_marks.slots+index;
    const uint8_t *src=tp_marks.image+m->start;
    unsigned len=sizeof trial-sizeof trial.s.cells;
    memset(&trial,0,sizeof trial);memcpy((uint8_t*)&trial+sizeof trial.s.cells,src,len);
    src+=len;
    for(unsigned i=0;i<trial.s.count;i++,src+=3)trial.s.cells[i]=(src[0]<<16)|(src[1]<<8)|src[2];
    before(p);p->view=trial;p->period=m->period;tx_resume(&m->log);tp_marks.at=index;
    num("Restored mark ",index+1);num("  Tick ",m->tick);nl();return 1;
}
static int tp_mark_command(Project *p,char **v,unsigned n){
    if(!n||(n==1&&str_eq(*v,"list"))){
        num("Timeline marks ",tp_marks.n);nl();
        for(unsigned i=0;i<tp_marks.n;i++){
            TpMark *m=tp_marks.slots+i;
            num(i==tp_marks.at?"* ":"  ",i+1);num("  tick ",m->tick);print("  ");hex(m->checksum);
            print("  ");print(m->log.label);nl();
        }
        return 1;
    }
    if(n==1&&str_eq(*v,"clear")){
        tp_marks.n=tp_marks.at=tp_marks.bytes=0;print("Timeline cleared\n");return 1;
    }
    unsigned x=1;
    if(n==1&&str_eq(*v,"back"))return tp_marks.at&&tp_restore_mark(p,tp_marks.at-1);
    if(n==1&&str_eq(*v,"next"))return tp_restore_mark(p,tp_marks.at+1);
    if(n==2&&str_eq(*v,"restore"))return parse(v[1],10,tp_marks.n,&x)&&x&&tp_restore_mark(p,x-1);
    if(str_eq(*v,"capture")&&n<=2){
        if(n==2&&tp_len(v[1])>32)return 0;
        interrupt_batch(1);p->running=tp_stream.active=0;ctl[1].play=0;
        tp_capture_mark(p,n==2?v[1]:"Capture");
    }else if(str_eq(*v,"step")||str_eq(*v,"runto")){
        if(str_eq(*v,"runto")){
            if(n!=2||!parse(v[1],10,UINT32_MAX,&x)||x<=p->view.s.tick||x-p->view.s.tick>100)return 0;
            x-=p->view.s.tick;
        }else if(n>2||(n==2&&(!parse(v[1],10,100,&x)||!x)))return 0;
        before(p);tp_stream.active=0;
        tp_capture_mark(p,"Before step");
        p->pinned=p->view;p->baseline=1;
        for(unsigned i=0;i<x;i++)advance(p);
        tp_capture_mark(p,"After step");
    }else return 0;
    tp_view=6;num("Captured mark ",tp_marks.at+1);num("  Tick ",p->view.s.tick);nl();return 1;
}
static void tp_mark_draw(int x,int y,int w,int h){
    native_text(x+5,y+6,"Timeline / tick",1,0x60dbca);
    if(w>=215)native_text(x+113,y+6,"Checksum",1,0x8ba8c5);
    for(unsigned row=0;row<tp_marks.n;row++){
        unsigned i=tp_marks.n-row-1;
        TpMark *m=tp_marks.slots+i;
        int top=y+22+row*13;if(top+11>y+h)break;
        if(i==tp_marks.at)rect(x+2,top-2,w-4,12,0x164368);
        native_num(x+5,top,i+1,1,0x98bad4);
        native_num(x+32,top,m->tick%1000000000,1,0xe6f1f9);
        if(w>=215)native_num(x+113,top,m->checksum,1,0x8ba8c5);
        if(w>=188+(int)tp_len(m->log.label)*6)native_text(x+180,top,m->log.label,1,0x8ba8c5);
    }
}
