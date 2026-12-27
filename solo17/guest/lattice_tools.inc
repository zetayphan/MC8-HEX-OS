static unsigned bitcount(unsigned x){
    unsigned n=0;
    for(;x;x&=x-1)n++;
    return n;
}
static void totals(const HexState *s,unsigned rgb[3]){
    rgb[0]=rgb[1]=rgb[2]=0;
    for(unsigned i=0;i<s->count;i++)
        for(unsigned j=0;j<3;j++)rgb[j]+=(s->cells[i]>>(16-8*j))&255;
}
static void stats(const HexState *s) {
    unsigned rgb[3],lo=MASK,hi=0;
    uint64_t sum=0,edges=0;
    totals(s,rgb);
    for(unsigned i=0;i<s->count;i++){
        unsigned v=s->cells[i];
        if(v>hi)hi=v;
        if(v<lo)lo=v;
        sum+=v;
        if(i%s->dimension)edges+=bitcount(v^s->cells[i-1]);
    }
    print("RGB sum");
    for(unsigned j=0;j<3;j++)num(" ",rgb[j]);
    nl();print("RGB avg");
    for(unsigned j=0;j<3;j++)num(" ",rgb[j]/s->count);
    print("\nMin ");hex(lo);print("  Max ");hex(hi);
    print("\nMean ");hex(sum/s->count);
    num("  X edge bits ",edges);nl();
}
static void histogram(const HexState *s){
    unsigned counts[8][3]={{0}};
    for(unsigned i=0;i<s->count;i++)
        for(unsigned j=0;j<3;j++)counts[(s->cells[i]>>(21-8*j))&7][j]++;
    print("Bins    Red  Green  Blue\n");
    for(unsigned i=0;i<8;i++){
        digits(i*32,2);putc('-');digits(i*32+31,2);
        for(unsigned j=0;j<3;j++)num("  ",counts[i][j]);
        nl();
    }
}
static void compare(const HexState *a,const HexState *b) {
    if(a->count!=b->count){print("Dimensions differ\n");return;}
    unsigned changed=0,bits=0,first=0;
    for(unsigned i=0;i<a->count;i++){
        unsigned delta=a->cells[i]^b->cells[i];
        if(delta&&!changed++)first=i;
        bits+=bitcount(delta);
    }
    num("Changed ",changed); num(" of ",a->count);num("\nBits ",bits);nl();
    if(changed) {
        num("Cell ",first);print("  ");hex(a->cells[first]);print(" / ");hex(b->cells[first]);nl();
    }
}
static void show_trace(Project *p,unsigned slot) {
    num("Tick ",p->trace_tick);num("  Cell ",p->trace[slot][0].index);
    print("\nOp   Input    Output\n");
    for(unsigned i=0;i<17;i++){
        HexTrace *t=&p->trace[slot][i];
        if(i<9)putc('0');
        num("",i+1);print("   ");hex(t->input);print("   ");hex(t->output);nl();
    }
}
static void neighbors(HexTrace *t) {
    num("Cell ",t->index);num("  Op ",t->stage+1);nl();
    print(stages[t->stage]);nl();
    print("L ");hex(t->left);print("  R ");hex(t->right);
    print("\nU ");hex(t->up);print("  D ");hex(t->down);
    print("\n");hex(t->input);print(" -> ");hex(t->output);nl();
}
static void sweep(const Frame *f,unsigned param) {
    static const char *const labels[]={"Flux","Wave","Bond","Flow"};
    print(labels[param]);print("   Sum    Diff    Bits\n");
    for(unsigned level=0;level<=100;level+=25) {
        trial=*f;
        trial.param[param]=level;
        cycle(&trial);
        unsigned count=0,bits=0;
        for(unsigned i=0;i<f->s.count;i++){
            unsigned delta=f->s.cells[i]^trial.s.cells[i];
            bits+=bitcount(delta);count+=delta!=0;
        }
        if(level<100)putc(' ');
        if(!level)putc(' ');
        num("",level);print("   ");hex(trial.s.checksum);
        num("  ",count);num("  ",bits);nl();
    }
    print("Five runs from same frame\n");
}
static int conserve(Frame *f,unsigned mode) {
    unsigned before_rgb[3],after_rgb[3];
    totals(&f->s,before_rgb);
    if(mode)hex_unified_dynamics(&f->s,67,83);
    else hex_separate_conservative(&f->s,77);
    totals(&f->s,after_rgb);
    for(unsigned j=0;j<3;j++)if(before_rgb[j]!=after_rgb[j])return 0;
    return 1;
}
static int verify(const Frame *f) {
    trial=*f;
    if(fold(&trial.s)!=trial.s.checksum)return 0;
    if(!conserve(&trial,0)||!conserve(&trial,1))return 0;
    trial=*f;
    unsigned idx=f->cursor;
    if(!hex_multi_config(&idx,1))return 0;
    cycle(&trial);
    hex_multi_config(0,0);
    for(unsigned i=0;i<17;i++) {
        HexTrace *r=&multi_records[0][i];
        if(r->input!=(i?multi_records[0][i-1].output:f->s.cells[idx]))return 0;
    }
    /* Use an idle byte area only AFTER stepping, or scratch would be lost. */
    uint32_t recorded[17];
    memcpy(recorded,trial.s.stages,sizeof recorded);
    unsigned expected=trial.s.checksum;
    trial=*f;
    cycle(&trial);
    for(unsigned i=0;i<17;i++)if(recorded[i]!=trial.s.stages[i])return 0;
    return trial.s.checksum==expected && trial.s.checksum==fold(&trial.s);
}
static void timeline(Project *p,unsigned count){
    if(!p->size){print("Step to record samples\n");return;}
    if(count>p->size)count=p->size;
    print("Tick  Sum     Cell  RGB\n");
    for(unsigned k=count;k>0;k--){
        const struct reading *r=&p->log[(p->head+64-k)%64];
        num("",r->tick); print("  ");hex(r->checksum);num("  ",r->index);print("  ");hex(r->value);nl();
    }
}
static void export_slice(const Frame *f,const char *name) {
    unsigned n=f->s.dimension;
    unsigned start=(f->cursor/(n*n))*n*n;
    uint8_t *b=(uint8_t*)old;
    for(unsigned i=0;i<n*n;i++){
        unsigned v=f->s.cells[start+i];
        b[i*3]=v>>16;b[i*3+1]=v>>8;b[i*3+2]=v;
    }
    if(ram_binary(name,b,n*n*3)){num("RGB bytes ",n*n*3);nl();}
}
static void write_report(const Project *p,const char *name){
    if(!ram_path(name)||ram_index(name)>=0){print("Choose a new file name\n");return;}
    if(!p->size){print("Step to record samples\n");return;}
    ram_touch(name);
    int file=ram_index(name);
    if(file<0)return;
    struct mc_ramfile *out=&ramfiles[file];
    const char header[]="tick,checksum,index,rgb\n";
    memcpy(out->data,header,sizeof header-1);
    unsigned pos=sizeof header-1;
    for(unsigned k=p->size;k>0;k--){
        const struct reading *r=&p->log[(p->head+64-k)%64];
        uint64_t columns[]={r->tick,r->checksum,r->index,r->value};
        for(unsigned j=0;j<4;j++){
            char buf[21];unsigned len=0;
            uint64_t x=columns[j];
            do {buf[len++]='0'+x%10;x/=10;}while(x);
            while(len)out->data[pos++]=buf[--len];
            out->data[pos++]=j==3?'\n':',';
        }
    }
    out->length=pos;out->data[pos]=0;
    num("CSV samples ",p->size);nl();
}
