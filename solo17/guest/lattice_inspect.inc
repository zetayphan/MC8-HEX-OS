/* Hex Lab X inspect.js verification. Compute an independent expected tick
 * from coordinates and byte planes. No engine transformations, history
 * entries, queue state or live recordings are used by this path. */
typedef struct {
    unsigned cells[MAX_CELLS],stages[17],changes[17],post[3],digest;
    unsigned traces[4][17][2];
} Inspection;
static unsigned inspect_rot(unsigned v,unsigned n){
    return (v*(1u<<n))%16777216+v/(1u<<(24-n));
}
static unsigned inspect_sum(const unsigned *src,unsigned n){
    unsigned sum=0;
    for(unsigned i=0;i<n;i++)sum^=inspect_rot(src[i],1+i%23);
    return sum;
}
static unsigned inspect_cell(unsigned stage,unsigned v,unsigned l,unsigned r,unsigned u,
                             unsigned w,unsigned i,unsigned flags){
    switch(stage){
    case 1:return v+inspect_rot(r,1);
    case 3:return v^(i*65793);
    case 4:return flags&1?v+((l^r)%256):v;
    case 5:return v+l-r;
    case 8:return v^inspect_rot(l,3);
    case 11:return v+inspect_rot(r^u^w,i%7+1);
    case 12:return v^(l+r+u+w);
    case 14:return v+0x45c881;
    case 15:return v^0x4bf981;
    case 16:return inspect_rot(v,1);
    default:return v;
    }
}
static void inspect_sweep(const Frame *f,unsigned ch,int transport,uint8_t *base,uint8_t *out){
    const unsigned d=f->s.dimension,steps[]={1,d,d*d};
    uint8_t *src=transport?out:base;
    const int rate=f->param[transport?2:0],flow=f->param[3]/25;
    for(unsigned z=0;z<d;z++)for(unsigned y=0;y<d;y++)for(unsigned x=0;x<d;x++){
        unsigned i=x+d*(y+d*z),pos[]={x,y,z};
        for(unsigned axis=0;axis<3;axis++){
            if(pos[axis]+1>=d)continue;
            unsigned j=i+steps[axis];
            int amount=(src[i]-src[j])*rate/(transport?800:1200);
            if(transport)amount+=((i+axis+ch+f->s.tick+1)%2)?flow:-flow;
            unsigned from=amount>0?i:j,to=amount>0?j:i;
            if(amount<0)amount=-amount;
            if(amount>out[from])amount=out[from];
            if(amount>255-out[to])amount=255-out[to];
            out[from]-=amount;out[to]+=amount;
        }
    }
}
static void inspect_predict(const Frame *f,const unsigned *watch,Inspection *a){
    unsigned d=f->s.dimension,n=f->s.count;
    memset(a,0,sizeof *a);
    /* old and next are idle before the engine run. */
    unsigned *src=old,*dst=next;
    memcpy(src,f->s.cells,n*sizeof *src);
    for(unsigned k=0;k<17;k++){
        for(unsigned z=0;z<d;z++)for(unsigned y=0;y<d;y++)for(unsigned x=0;x<d;x++){
            unsigned row=d*(y+d*z),i=x+row;
            unsigned l=src[row+(x+d-1)%d],r=src[row+(x+1)%d];
            unsigned u=src[x+d*(y+d*((z+d-1)%d))],w=src[x+d*(y+d*((z+1)%d))];
            dst[i]=inspect_cell(k+1,src[i],l,r,u,w,i,f->s.flags)%16777216;
            a->changes[k]+=dst[i]!=src[i];
        }
        for(unsigned j=0;j<4;j++){
            a->traces[j][k][0]=src[watch[j]];
            a->traces[j][k][1]=dst[watch[j]];
        }
        a->stages[k]=inspect_sum(dst,n);
        unsigned *swap=src;src=dst;dst=swap;
    }
    /* The unused stage buffer has room for four byte planes. */
    uint8_t *base=(uint8_t*)dst,*out=base+n,*marks=out+n;memset(marks,0,n);
    for(unsigned ch=0;ch<3;ch++){
        unsigned factor=1u<<(ch*8);
        for(unsigned i=0;i<n;i++)out[i]=base[i]=src[i]/factor%256;
        inspect_sweep(f,ch,0,base,out);
        for(unsigned i=0;i<n;i++){
            if(base[i]!=out[i])marks[i]|=1;
            int pulse=(int)((17*i+13*(f->s.tick+1)+71*ch)%21)-10;
            int v=out[i]+pulse*(int)f->param[1]/100;
            if(v<0)v=0;
            if(v>255)v=255;
            if(out[i]!=v)marks[i]|=2;
            base[i]=out[i]=v;
        }
        inspect_sweep(f,ch,1,base,out);
        for(unsigned i=0;i<n;i++){
            if(base[i]!=out[i])marks[i]|=4;
            a->cells[i]+=factor*out[i];
        }
    }
    for(unsigned i=0;i<n;i++)for(unsigned j=0;j<3;j++)a->post[j]+=(marks[i]>>j)&1;
    a->digest=inspect_sum(a->cells,n);
}
static int inspect_match(const unsigned *x,const unsigned *y,unsigned count){
    for(unsigned i=0;i<count;i++)if(x[i]!=y[i])return 0;
    return 1;
}
static int inspect_fixture(void){
    static const unsigned fixture[4][5]={
        {0x47B5C3,0xA487B4,0xBCE699,0xDF40BE,0xCF6C34},
        {0xCBA37C,0xA1D19A,0x71E292,0xA78EBA,0x8DBCE5},
        {0x7CE7B4,0x3E8534,0x3A3EBA,0x384091,0x2A6562},
        {0x0FF2AD,0xB07ACF,0x743E72,0x5EAA6B,0x442C92}
    };
    fresh(&trial,8);
    for(unsigned i=0;i<4;i++){
        cycle(&trial);const unsigned *v=trial.s.cells;
        unsigned row[]={trial.s.checksum,v[0],v[7],v[255],v[511]};
        if(!inspect_match(row,fixture[i],5))return 0;
    }
    return 1;
}
static void inspect_run(unsigned app,const char *file){
    static Inspection ref;
    static Frame observed;
    const Frame *f=&apps[app].view;
    unsigned n=f->s.count,watch[]={0,f->s.dimension-1,n/2,n-1};
    inspect_predict(f,watch,&ref);
    observed=*f;
    HexState *s=&observed.s;
    hex_multi_config(watch,4);hex_step(s);
    unsigned post[3];
    post[0]=hex_separate_conservative(s,f->param[0]);
    post[1]=hex_separate_transform(s,f->param[1]);
    post[2]=hex_unified_dynamics(s,f->param[2],f->param[3]);
    int ok[5]={0};
    ok[0]=inspect_match(s->stages,ref.stages,17)&&inspect_match(s->stage_changes,ref.changes,17);
    ok[1]=multi_count==17;
    for(unsigned i=0;i<4;i++)for(unsigned k=0;k<17;k++){
        const HexTrace *t=&multi_records[i][k];
        if(t->index!=watch[i]||t->stage!=k||t->input!=ref.traces[i][k][0]||
           t->output!=ref.traces[i][k][1])ok[1]=0;
    }
    ok[2]=s->tick==f->s.tick+1&&s->checksum==ref.digest&&
          inspect_match(post,ref.post,3)&&inspect_match(ref.cells,s->cells,n);
    hex_multi_config(0,0);trial=*f;cycle(&trial);
    ok[3]=trial.s.checksum==s->checksum&&trial.s.tick==s->tick&&
          inspect_match(trial.s.cells,s->cells,n)&&inspect_match(trial.s.stages,s->stages,17)&&
          inspect_match(trial.s.stage_changes,s->stage_changes,17);
    ok[4]=inspect_fixture();
    char when[28];lab_iso(when,lab_ms());doc_reset();
    emit_string("{\"created\":");book_string(when);
    emit_string(",\"dimension\":");emit_number(f->s.dimension);
    emit_string(",\"tick\":");emit_number(f->s.tick);
    emit_string(",\"initial\":\"");emit_word(f->s.checksum);emit_string("\",\"observed\":\"");
    emit_word(s->checksum);emit_string("\",\"expected\":\"");emit_word(ref.digest);
    emit_string("\",\"stages\":[");
    for(unsigned i=0;i<17;i++){
        if(i)emit_char(',');
        emit_string("{\"stage\":");emit_number(i+1);
        emit_string(",\"expected\":\"");emit_word(ref.stages[i]);
        emit_string("\",\"observed\":\"");emit_word(s->stages[i]);
        emit_string("\",\"changes\":");emit_number(s->stage_changes[i]);
        emit_string(",\"expectedChanges\":");emit_number(ref.changes[i]);emit_char('}');
    }
    static const char *const names[]={"Stage checksums and change counts","Selected stage inputs and outputs",
        "Full step with RGB processing","Restore and replay","V27 C reference vectors"};
    emit_string("],\"records\":[");
    unsigned passed=0;
    for(unsigned i=0;i<5;i++){
        passed+=ok[i];
        print(ok[i]?"PASS ":"FAIL ");print(names[i]);nl();
        if(i)emit_char(',');
        emit_string("{\"name\":");book_string(names[i]);
        emit_string(ok[i]?",\"ok\":true":",\"ok\":false");emit_string(",\"detail\":\"");
        if(!ok[i])emit_string("Mismatch in native checks. Inspect the stage table and reference values.");
        else if(i==0)emit_string("All 17 stages matched the reference.");
        else if(i==1){
            emit_string("68 records across cells ");
            for(unsigned j=0;j<4;j++){if(j)emit_string(", ");emit_number(watch[j]);}
            emit_char('.');
        }else if(i==2){
            if(n>=1000){emit_number(n/1000);emit_char(',');emit_char('0'+n/100%10);emit_char('0'+n/10%10);emit_char('0'+n%10);}
            else emit_number(n);
            emit_string(" cells, three change counts, tick and checksum matched.");
        }else if(i==3)emit_string("Replayed the same tick with tracing disabled. Cells and stage summaries matched.");
        else emit_string("Four default ticks at 8³. Four cells and one checksum per tick matched.");
        emit_string("\"}");
    }
    emit_string("]}");num("Checks passed ",passed);print("/5\n");
    LabBook *b=&BOOK_AT(app==LS_LAB);
    if(doc.n>=sizeof b->check){print("Verification report limit\n");return;}
    doc.buf[doc.n]=0;memcpy(b->check,doc.buf,doc.n+1);
    if(file)doc_save(file);
}
