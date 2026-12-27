/* Portable workbench comparison fields, with bounded 24-bit arithmetic.
   At 32^3 cells even a full black-to-white change fits uint64_t. */
static int tp_comparison(Project *p,char **v,unsigned n){
    static Frame other;
    int detailed=str_eq(v[0],"analyze");
    HexState *s[2];
    for(unsigned j=0;j<2;j++){
        if(str_eq(v[j+1],"live"))s[j]=&p->view.s;
        else{
            Frame *f=j?&other:&trial;
            if(!read_record(search_record(1,L_CHECK,0,v[j+1],0),f)){
                print("Use named checkpoints or live\n");return 1;
            }
            s[j]=&f->s;
        }
    }
    unsigned size=s[0]->count;
    if(!size||s[1]->count!=size){print("Dimensions differ\n");return 1;}
    uint64_t abs=0,sq=0;unsigned bits=0,changed=0;
    for(unsigned i=0;i<size;i++){
        unsigned a=s[0]->cells[i],b=s[1]->cells[i];
        uint64_t diff=absd(a,b);abs+=diff;sq+=diff*diff;changed+=a!=b;
        bits+=bitcount(a^b);
    }
    double mean=(double)sq/size,root=mean?MASK:0;
    if(mean)for(int i=0;i<40;i++)root=(root+mean/root)*.5;
    doc_reset();emit_string("{\"cells\":");emit_number(size);
    emit_string(",\"changed\":");emit_number(changed);
    emit_string(",\"mean_absolute_difference\":");fixed5((abs*100000+size/2)/size,1);
    emit_string(",\"root_mean_square_difference\":");fixed5((uint64_t)(root*100000+.5),1);
    emit_string(",\"changed_bits\":");emit_number(bits);
    if(detailed){
        for(unsigned i=0;i<2;i++){
            Sample m={0};grid_entropy(&m,s[i]);
            emit_string(i?",\"entropy_b\":":",\"entropy_a\":");fixed5(m.entropy,1);
        }
        emit_string(",\"normalized_hamming\":");fixed5(((uint64_t)bits*100000+12*size)/(24*size),1);
    }
    emit_char('}');
    if(n==4)return doc_save(v[3]);
    compare(s[0],s[1]);doc.buf[doc.n]=0;print(doc.buf);nl();return 1;
}
static int tp_rgb(Project *p,int analyze){
    HexState *s=&p->view.s;p->heat=0;print("Native RGB\nCell    R  G  B  Hex\n");
    for(unsigned i=0;i<8;i++){
        digits(i,4);
        for(unsigned j=0;j<3;j++)num("  ",(s->cells[i]>>(16-8*j))&255);
        print("  #");hex(s->cells[i]);nl();
    }
    if(analyze){
        unsigned rgb[3];totals(s,rgb);stats(s);
        print("Channel means");
        for(int j=0;j<3;j++){putc(' ');fixed5(((uint64_t)rgb[j]*100000+s->count/2)/s->count,0);}
        nl();
    }
    return 1;
}
static int tp_visualize(Project *p,char **v,unsigned n){
    const char *mode=n>1?v[1]:"2d";unsigned z=0;
    if(n>3||(!str_eq(mode,"2d")&&!str_eq(mode,"3d")))return 0;
    unsigned d=p->view.s.dimension;
    if(n==3&&(!str_eq(mode,"2d")||!address(v[2],d,&z)))return 0;
    tp_view=0;
    char *args[]={*mode=='2'?"2d":"3d"};
    if(!view_command(1,args,1))return 0;
    if(*mode=='2'){
        p->view.cursor=z*d*d+p->view.cursor%(d*d);
        num("Lattice z=",z);num("   Side ",d);nl();
        for(unsigned y=0;y<8;y++){
            for(unsigned x=0;x<8;x++){
                unsigned c=p->view.s.cells[z*d*d+(y*d/8)*d+x*d/8];
                unsigned luma=((c>>16)+(c>>8&255)+(c&255))/3;
                char mark=" .:-=+*#%@"[luma*10/256];putc(mark);putc(mark);
            }
            nl();
        }
    }
    return 1;
}
