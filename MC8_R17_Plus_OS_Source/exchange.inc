/* Bring bounded numerical snapshots into Lite, the RAM filesystem and
 * Nexus. No script parsing or guest command dispatch on imported values. */
static double samples[256];
static void share_samples(const double *data,unsigned count){
    if(count>256)return;
    double transfer[256];
    for(unsigned i=0;i<count;i++)transfer[i]=data[i];
    nexus_series(transfer,count);
}
static unsigned sample_count;
static const char *dataset;
static double low,high,total;
static unsigned decimal(char *out,double n){
    uint64_t v=(uint64_t)(n*1000000+.5);
    char tmp[24];int k=0;
    do{tmp[k++]='0'+v%10;v/=10;}while(v||k<7);
    unsigned i=0;
    while(k){if(k==6)out[i++]='.';out[i++]=tmp[--k];}
    while(out[i-1]=='0')i--;
    if(out[i-1]=='.')i--;
    out[i]=0;
    return i;
}
static void result(const char *title,double n){
    char buf[32];decimal(buf,n);print(title);print(buf);
}
static void research(const char *source){
    static const char *const src[]={"studio","terminal","lab"};
    if(!*source)source="studio";
    unsigned k=0;
    while(k<3&&!str_eq(src[k],source))k++;
    if(k<3){
        sample_count=64;dataset=src[k];
        for(unsigned i=0;i<64;i++){
            uint32_t c=lattice_cell(k,i);
            samples[i]=((c&255)+((c>>8)&255)+((c>>16)&255))/3.0;
        }
    }else if(str_eq(source,"world")||str_eq(source,"omniverse")){
        dataset="particle speeds";sample_count=64;double transfer[64];
        omni_speeds(transfer,64);
        for(unsigned i=0;i<64;i++)samples[i]=transfer[i];
    }else if(str_eq(source,"quantum")){
        dataset="basis probabilities";sample_count=quantum_count();
        for(unsigned i=0;i<sample_count;i++)samples[i]=quantum_prob(i);
    }else{
        print("exchange studio|terminal|lab|world|quantum\n");
        return;
    }
    panel=RESEARCH;total=0;high=low=samples[0];
    for(unsigned i=0;i<sample_count;i++){
        double v=samples[i];total+=v;
        if(v<low)low=v;
        if(v>high)high=v;
    }
    print("Samples ");print_num(sample_count);result("  Mean ",total/sample_count);putc('\n');
    result("Min ",low);result("  Max ",high);
    print("\nUse graph or csv NAME\n");
}
static void write_csv(const char *path){
    if(!ram_path(path)||ram_index(path)>=0){print("Choose a new filename.\n");return;}
    ram_touch(path);int id=ram_index(path);if(id<0)return;
    struct mc_ramfile *file=ramfiles+id;
    char *p=file->data;
    const char *s="index,value\n";while(*s)*p++=*s++;
    for(unsigned i=0;i<sample_count;i++){
        p+=decimal(p,i);*p++=',';
        p+=decimal(p,samples[i]);*p++='\n';
    }
    *p=0;file->length=(unsigned)(p-file->data);
    print("CSV in RAM  ");print(path);putc('\n');
}
static void render_chart(int x,int y,int w,int h){
    native_text(x+7,y+9,"EXCHANGE",1,AQUA);
    native_text(x+75,y+9,dataset,1,LIGHT);
    int height=h-52;
    for(unsigned i=0;i<sample_count;i++){
        int b=x+5+i*(w-10)/sample_count;
        int e=x+5+(i+1)*(w-10)/sample_count;
        int size=high?(int)(samples[i]*height/high):0;
        rect(b,y+h-19-size,e>b+1?e-b-1:1,size+1,samples[i]>=total/sample_count?AQUA:0x9387e6);
    }
    native_text(x+7,y+h-11,"0",1,MUTED);
    native_num(x+w-24,y+h-11,sample_count-1,1,MUTED);
}
