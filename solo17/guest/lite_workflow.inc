/* Exchange records are finite vectors, never executable script commands. */
static int hub_send(const char *name){
    char path[MC_NAME];
    if(!sample_count||!lp_valid(name)||!az_append_name(path,"inbox/",name))return 0;
    char line[MC_DATA];unsigned pos=0;
    for(unsigned i=0;i<sample_count;i++){
        if(!(samples[i]>=0&&samples[i]<=1e9))return 0;
        if(i)line[pos++]=',';
        pos+=decimal(line+pos,samples[i]);
    }
    return lx_new(path,line,0);
}
static int hub_receive(const char *name){
    char path[MC_NAME];
    if(!lp_valid(name)||!az_append_name(path,"inbox/",name))return 0;
    int i=ram_index(path);if(i<0||ramfiles[i].binary)return 0;
    const char *p=ramfiles[i].data;
    double temp[256];unsigned n=0;
    while(*p){
        if(n==256||*p<'0'||*p>'9')return 0;
        double x=0;
        while(*p>='0'&&*p<='9'){x=x*10+(*p++-'0');if(x>1e9)return 0;}
        if(*p=='.'){
            p++;double mul=.1;
            if(*p<'0'||*p>'9')return 0;
            while(*p>='0'&&*p<='9'){x+=(*p++-'0')*mul;mul*=.1;}
        }
        temp[n++]=x;
        if(*p&&(*p++!=','||!*p))return 0;
    }
    if(!n)return 0;
    sample_count=n;dataset="inbox";total=0;low=high=temp[0];
    for(unsigned j=0;j<n;j++){
        double x=samples[j]=temp[j];total+=x;
        if(x<low)low=x;
        if(x>high)high=x;
    }
    panel=RESEARCH;return 1;
}
static int hub_flow(const char *s){
    const char *v;
    if((v=take(s,"share"))){
        print(hub_send(v)?"Added to inbox\n":"Use exchange, then share NEWNAME\n");
    }else if((v=take(s,"receive"))){
        print(hub_receive(v)?"Loaded sample series\n":"Invalid or missing inbox series\n");
    }else if((v=take(s,"inbox"))){
        panel=FILES;lx_page=0;
        memcpy(lx_filter,"inbox/",7);
        print("exchange SOURCE / share NAME / receive NAME / graph\n"
              "workflow bell FILE / workflow five FILE\n");
        for(unsigned i=0;i<MC_FILES;i++)
            if(ramfiles[i].used&&lx_prefix(ramfiles[i].name,lx_filter)&&lx_contains(ramfiles[i].name,v))ram_size(ramfiles[i].name);
    }else if((v=take(s,"workflow"))){
        int bell=take(v,"bell")!=0;
        const char *name=take(v,bell?"bell":"five");
        if(!name||!zname(name)||ram_index(name)>=0){print("workflow bell|five NEWFILE\n");return 1;}
        char report[2400]="{\"version\":7,\"means\":{";
        const char *const src[]={"studio","terminal","lab","world","quantum"};
        unsigned at=lx_len(report);
        QCircuit save=qcode;QAmplitude prev[256];unsigned counts[256],shots=qshots;int measured=qmeasured;
        memcpy(prev,qstate,sizeof prev);memcpy(counts,qhistogram,sizeof counts);
        if(bell)circuit("bell");
        for(unsigned j=bell?4:0;j<5;j++){
            research(src[j]);
            report[at++]='"';memcpy(report+at,src[j],lx_len(src[j]));at+=lx_len(src[j]);
            report[at++]='"';report[at++]=':';
            at+=decimal(report+at,total/sample_count);
            if(j!=4)report[at++]=',';
        }
        memcpy(report+at,"}}",3);
        if(bell){
            qcode=save;memcpy(qstate,prev,sizeof prev);memcpy(qhistogram,counts,sizeof counts);
            qshots=shots;qmeasured=measured;
        }
        share_samples(samples,sample_count);
        print(lx_new(name,report,0)?"Report saved and chart sent to Nexus\n":"No free file records\n");
    }else return 0;
    return 1;
}
