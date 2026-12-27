/* Coordinates below use the same 13-pixel row pitch for painting and picking.
   Mouse input on panels must never fall through into the hidden cube. */
static unsigned tp_cols(int w){return 1+(w-71)/19;}
static unsigned tp_first_line(const TpState *s){
    unsigned line=tp_line_number(s->editor,s->pc);return line>3?line-3:1;
}
static unsigned tp_first_byte(int w){
    unsigned n=tp_cols(w);return tp_offset[tp_index]/n*n;
}
static void tp_hex_label(int x,int y,unsigned value,unsigned color){
    char label[7];
    for(unsigned i=0;i<6;i++)label[5-i]="0123456789ABCDEF"[(value>>(4*i))&15];
    label[6]=0;native_text(x,y,label,1,color);
}
static void tp_inspector(int x,int y,int w,int h){
    Project *p=&apps[1];Frame *f=&p->view;
    HexState *s=&f->s;
    int pinned=p->baseline&&p->pinned.s.count==s->count;
    native_text(x+5,y+6,"Cell    RGB",1,0x60dbca);
    if(w>=174)native_text(x+105,y+6,pinned?"Pin   Bits":"Use pin",1,0x8ba8c5);
    if(w>=264)native_text(x+179,y+6," R    G    B",1,0x8ba8c5);
    for(unsigned row=0;row<64&&row+f->cursor<s->count;row++){
        int top=y+22+row*13;if(top+11>y+h)break;
        unsigned i=f->cursor+row,v=s->cells[i];
        if(!row)rect(x+2,top-2,w-4,12,0x164368);
        native_num(x+5,top,i,1,0x98bad4);
        rect(x+42,top,12,8,v);tp_hex_label(x+60,top,v,0xe6f1f9);
        if(pinned&&w>=174){
            unsigned ref=p->pinned.s.cells[i],bits=bitcount(ref^v);
            tp_hex_label(x+105,top,ref,0x8ba8c5);
            native_num(x+150,top,bits,1,bits?0xffb667:0x8ba8c5);
        }
        if(w>=264)for(unsigned ch=0;ch<3;ch++)
            native_num(x+179+ch*30,top,(v>>(16-8*ch))&255,1,ch==0?0xff8384:ch==1?0x66dab1:0x8eb6ff);
    }
}
static int tp_pick(int x,int y,int w,int h){
    if(!tp_view||tp_view==7||w<120||h<40)return 0;
    if(x<0||x>=w||y<20||y>=h)return 1;
    unsigned row=(y-20)/13;
    if(33+row*13>(unsigned)h)return 1;
    Project *p=&apps[1];TpState *s=&tp_tab()->data;
    if(tp_view==1){
        Edit12 *edit=&tp_edit12[tp_index].ed;
        if(x>=32){
            if(!edit->enabled){tp_focus12(s);edit->top=tp_first_line(s)-1;edit->left=0;}
            edpick(edit,s->editor,x,y);return 1;
        }
        unsigned line=(edit->enabled?edit->top+1:tp_first_line(s))+row;
        if(line<=TP_LINES&&line<=tp_line_number(s->editor,tp_len(s->editor))){
            s->breaks[line]^=1;s->stopped=0;
            num(s->breaks[line]?"Break line ":"Cleared line ",line);nl();
        }
    }else if(tp_view==2&&x>=55){
        unsigned col=(x-55)/19,off=tp_first_byte(w)+row*tp_cols(w)+col;
        if(col<tp_cols(w)&&off<bytes.size){
            tp_offset[tp_index]=off;num("Byte ",off);print(" = ");digits(tp_bytes(0)[off],2);nl();
        }
    }else if(tp_view==3&&row<s->watch_count&&s->watch[row]<p->view.s.count){
        p->view.cursor=s->watch[row];tp_view=5;inspect(&p->view);
    }else if(tp_view==6&&row<tp_marks.n){
        unsigned i=tp_marks.n-row-1;TpMark *m=tp_marks.slots+i;
        print(m->log.label);num("  Tick ",m->tick);num("  Use marks restore ",i+1);nl();
    }else if(tp_view==5&&row<64&&p->view.cursor+row<p->view.s.count){
        p->view.cursor+=row;inspect(&p->view);
    }
    return 1;
}
