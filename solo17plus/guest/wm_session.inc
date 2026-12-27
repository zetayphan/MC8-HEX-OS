/* Store geometry only. Programs, process IDs, keystrokes, history and
   terminal output must never be resumed from an untrusted layout. */
static int layout_box_ok(struct box b){
    return b.x>=0&&b.x<=16384&&b.y>=0&&b.y<=16384&&b.w>=0&&b.w<=16384&&b.h>=0&&b.h<=16384;
}
int wm_layout(void *data,unsigned cap,int op){
    struct layout_record *r=data;
    if(cap<sizeof *r)return 0;
    if(!op){
        sync_view();*r=(struct layout_record){.desk=present};
        for(unsigned k=0;k<nz;k++){
            unsigned id=z[k];struct window *w=win+id;
            if(w->kind==RUNNING)continue;
            r->args[r->count]=arguments12[id];
            struct stored_window *s=&r->row[r->count++];
            *s=(struct stored_window){w->b,w->restore,views[id],w->kind,!!w->visible,!!w->maximized,{{0}}};
            for(unsigned j=0;j<3;j++)s->desk[j]=places[j][id];
        }
        return r->count!=0;
    }
    if(!r->count||r->count>WINDOWS||r->desk>=3)return 0;
    for(unsigned i=0;i<WINDOWS;i++)if(win[i].used&&(win[i].kind==RUNNING||win[i].edit.used||parked15[i].used))return 0;
    for(unsigned i=0;i<r->count;i++){
        const struct layout_args *a=r->args+i;
        if(a->imported>1||a->origin>2||a->fresh>1||a->app[19]||a->path[255]||a->draft[96]||a->date[39])return 0;
        const struct stored_window *s=r->row+i;
        if(s->kind==RUNNING||s->kind>WORKSPACE||s->visible>1||s->full>1||
           !layout_box_ok(s->b)||!layout_box_ok(s->restore))return 0;
        for(unsigned k=0;k<3;k++)if(!layout_box_ok(s->desk[k].b)||!layout_box_ok(s->desk[k].restore))return 0;
    }
    if(op!=2)return 1;
    active=drag=nz=sink=0;present=r->desk;
    for(unsigned i=0;i<WINDOWS;i++){win[i].used=0;views[i]=0;}
    int selected=-1;
    for(unsigned i=0;i<r->count;i++){
        struct stored_window *s=r->row+i;
        int j=create(s->kind,s->b);
        win[j].restore=s->restore;fit(&win[j].restore);
        win[j].maximized=s->full;win[j].visible=s->visible;
        arguments12[j]=r->args[i];
        if(s->visible)selected=j;
        views[j]=s->view;
        if(s->kind==WORKSPACE)lite_select_view(views[j]);
        for(unsigned k=0;k<3;k++){
            struct layout *l=&places[k][j];*l=s->desk[k];
            fit(&l->b);fit(&l->restore);l->visible=!!l->visible;l->known=!!l->known;
            l->full=!!l->full;l->focus=!!l->focus;
        }
        wm_prompt();
    }
    bring(selected>=0?(unsigned)selected:active);return 1;
}
static void desk_show(void){
    int home=-1;
    for(unsigned i=0;i<WINDOWS;i++)if(win[i].used&&win[i].kind==WORKSPACE){home=i;break;}
    if(home<0)return;
    for(unsigned i=0;i<WINDOWS;i++)win[i].visible=0;
    bring(home);lite_select_view(0);wm_prompt();
}
void wm_pane(const char *action){
    int w=clamp(fb->width*57/100,MINW,740),h=clamp(fb->height*74/100,MINH,750);
    int x=fb->width-w-12-24*(int)(nz%6),y=TOPBAR+10+19*(int)(nz%5);
    int id=create(WORKSPACE,(struct box){x,y,w,h});
    if(id<0){print("Close a window to open a tool\n");return;}
    native_click(5,action);sync_view();
}
static void corner(unsigned right,unsigned lower){
    int width=(fb->width-18)/2,height=(fb->height-TOPBAR-BOTTOM-10)/2;
    struct window *v=&win[active];
    v->maximized=0;v->b=(struct box){right?width+12:6,TOPBAR+2+(lower?height+5:0),width,height};
    fit(&v->b);dirty=1;
}
