static int expand18(int x,int y,int w,int h,int px,int py){
    if(w>=640&&h>=338)return 0;
    if(px<0)gui_button14(x,y,w,32,"Expand this view",MINT,SC_HI);
    else if(py<33)maximize(active);
    return 1;
}

static int hit18(int px,int py,int x,int y,int w,int h){
    return px>=x&&py>=y&&px<x+w&&py<y+h;
}
static int cell18,recordPage18;
static unsigned used18(void){
    unsigned n=0;
    for(int i=0;i<MC_FILES;i++)if(ramfiles[i].used)n++;
    return n;
}
static void memory18(int x,int y,int w,int h,int px,int py){
    if(expand18(x,y,w,h,px,py))return;
    int cw=(w-14)/3,top=132,span=h-top-89;
    if(px<0){
        text(x,y+4,"Memory inspector",2,PAPER);
        gui_button14(x+w-365,y,155,28,"Next used",ICE,SC_ALT);
        gui_button14(x+w-201,y,196,28,"Inspect files",MINT,SC_HI);
        sc_card15(x,y+38,cw,65,"Guest pool MiB",usable_kib/1024,ICE,0);
        sc_card15(x+cw+6,y+38,cw,65,"Used pages",allocated_pages,MINT,0);
        sc_card15(x+cw*2+12,y+38,cw,65,"Used records",used18(),AMBER,0);
        gui_text14(x,y+111,"RAM file slots   /   select a cell for details",MUTE,SC_BG);
    }else if(hit18(px,py,w-365,0,155,28)){
        for(int i=1;i<=MC_FILES;i++){
            int id=(cell18+i)%MC_FILES;
            if(ramfiles[id].used){cell18=id;recordPage18=id/256;return;}
        }
        gui_notify14("No files in RAM.",0);return;
    }else if(hit18(px,py,w-201,0,196,28)){
        if(ramfiles[cell18].used)files_reveal17(ramfiles[cell18].name);system_center15(1);return;
    }
    for(int j=0;j<256;j++){
        int col=j%32,row=j/32,l=col*w/32,t=top+row*span/8;
        int width=(col+1)*w/32-l-2,height=(row+1)*span/8-(t-top)-2;
        int idx=recordPage18*256+j;struct mc_ramfile *r=ramfiles+idx;
        if(px<0)rect(x+l,y+t,width,height,cell18==idx?AMBER:!r->used?SC_ALT:r->binary?ICE:MINT);
        else if(hit18(px,py,l,t,width,height)){cell18=idx;return;}
    }
    struct mc_ramfile *r=ramfiles+cell18;
    if(px<0){
        int yy=y+h-79;
        sc_num15(x,yy,cell18,AMBER,SC_BG);
        quick_clip16(x+50,yy,r->used?r->name:"Empty record",(w-210)/8,PAPER,SC_BG);
        if(r->used){sc_num15(x+w-143,yy,r->length,ICE,SC_BG);gui_text14(x+w-81,yy,r->binary?"B raw":"B text",MUTE,SC_BG);}
        gui_text14(x,yy+19,"Mint   text     Blue   binary     Amber   selected",MUTE,SC_BG);
        gui_button14(x,y+h-34,119,34,"Previous",PAPER,SC_ALT);
        gui_button14(x+125,y+h-34,119,34,"Next",PAPER,SC_ALT);
        sc_num15(x+266,y+h-22,recordPage18+1,ICE,SC_BG);gui_text14(x+295,y+h-22,"/ 16",MUTE,SC_BG);
        gui_button14(x+w-155,y+h-34,150,34,"Report",PAPER,SC_ALT);
    }else if(py>=h-34){
        if(px<246){recordPage18=(recordPage18+(px<122?15:1))%16;cell18=recordPage18*256;}
        else if(px>=w-155)center_report15();
    }
}
extern unsigned job18(unsigned,unsigned *,int *,int);
static int jobPage18;
static unsigned stopId18;
static void jobs18(int x,int y,int w,int h,int px,int py){
    if(expand18(x,y,w,h,px,py))return;
    int rows=(h-135)/34,total=resident_count(),max=total?(total-1)/rows:0;
    jobPage18=clamp(jobPage18,0,max);
    if(total&&w>=671){
        int any=0,paused=0;unsigned ticks=0;
        for(int i=0;i<total;i++){job18(i,&ticks,&paused,0);if(!paused)any=1;}
        if(px<0)gui_button14(x+w-397,y,145,31,any?"Pause all":"Resume all",MINT,SC_HI);
        else if(hit18(px,py,w-397,0,145,31)){
            for(int i=0;i<total;i++){
                job18(i,&ticks,&paused,0);if(!!paused!=any)job18(i,&ticks,&paused,1);
            }
            stopId18=0;event17(any?"Paused all jobs":"Resumed all jobs",1);return;
        }
    }
    if(px<0){
        text(x,y+5,"Process manager",2,PAPER);
        gui_text14(x+4,y+48,"Process ID",MUTE,SC_BG);gui_text14(x+170,y+48,"Slices",MUTE,SC_BG);
        if(!total)gui_text14(x+4,y+94,"No resident processes. Task manager lists desktop applications.",MUTE,SC_BG);
        gui_text14(x+324,y+48,"State",MUTE,SC_BG);
        gui_button14(x+w-246,y,116,31,"Previous",jobPage18?ICE:MUTE,SC_ALT);
        gui_button14(x+w-122,y,116,31,"Next",jobPage18<max?ICE:MUTE,SC_ALT);
    }else if(py<32&&px>=w-246){jobPage18=clamp(jobPage18+(px>=w-122?1:-1),0,max);return;}
    for(int j=0;j<rows&&j+rows*jobPage18<total;j++){
        unsigned ticks=0;int paused=0;int n=j+rows*jobPage18,t=78+j*34;
        unsigned id=job18(n,&ticks,&paused,0);
        if(px<0){
            rect(x,y+t,w-4,30,SC_CARD);sc_num15(x+7,y+t+8,id,PAPER,SC_CARD);
            sc_num15(x+170,y+t+8,ticks,ICE,SC_CARD);
            gui_text14(x+324,y+t+8,paused?"Paused":"Live",paused?AMBER:MINT,SC_CARD);
            gui_button14(x+w-236,y+t,110,30,paused?"Resume":"Pause",ICE,SC_ALT);
            gui_button14(x+w-120,y+t,114,30,stopId18==id?"Confirm":"Stop",PINK,SC_ALT);
        }else if(hit18(px,py,w-236,t,230,30)){
            if(px>=w-120&&stopId18!=id)stopId18=id;
            else{job18(n,&ticks,&paused,px>=w-120?2:1);stopId18=0;}
            return;
        }
    }
    const char *b[]={"Task manager","Windows","Report"};
    if(px<0){for(int j=0;j<3;j++)gui_button14(x+w*j/3,y+h-34,w/3-6,34,b[j],PAPER,SC_ALT);}
    else if(py>=h-34){stopId18=0;if(px*3/w==2)center_report15();else gui_event14(px*3/w?D_WINDOWS:D_TASKS);}
    else stopId18=0;
}
