/* Declarative text transforms and dataset workflows are independent of VM
 * execution. Neither parses user data as bytecode or runs shell commands. */
static const char *const transforms[]={"uppercase","lowercase","reverse"};
static const char *const operations[]={"validate","stats","quality","graph","save"};
static char pipelines[NPROJECTS][64];
static int word(const char **s,const char *const *list,unsigned count){
    for(unsigned i=0;i<count;i++){
        const char *n=prefix(*s,list[i]);if(n){*s=n;return (int)i;}
    }
    return -1;
}
static int manifest(const char **arg){
    char file[MC_NAME];int n=0;
    const char *p=*arg;
    while(*p&&*p!=' '&&n<MC_NAME-1)file[n++]=*p++;
    file[n]=0;
    if(*p&&*p!=' ')return -1;
    int i=ram_index(file);
    if(!source_file(i))return -1;
    p=ramfiles[i].data;
    int verified=0,mode=-1;
    /* Flat JSON string fields, with whitespace allowed. */
    p=spaces(p);if(*p++!='{')return -1;
    for(;;){
        while(*p==' '||*p=='\t'||*p=='\n'||*p=='\r')p++;
        if(*p=='}')break;
        char fields[2][128];
        for(unsigned f=0;f<2;f++){
            if(*p++!='"')return -1;
            unsigned j=0;
            while(*p&&*p!='"'&&j+1<sizeof(fields[0]))fields[f][j++]=*p++;
            fields[f][j]=0;if(*p++!='"')return -1;
            p=spaces(p);
            if(!f){if(*p++!=':')return -1;p=spaces(p);}
        }
        if(str_eq(fields[0],"type")){
            if(verified||!str_eq(fields[1],"text-transform"))return -1;
            verified=1;
        }
        if(str_eq(fields[0],"operation")){
            if(mode!=-1)return -1;
            for(unsigned k=0;k<LEN(transforms);k++)if(str_eq(fields[1],transforms[k]))mode=k;
            if(mode<0)return -1;
        }
        while(*p==' '||*p=='\t'||*p=='\n'||*p=='\r')p++;
        if(*p=='}')break;
        if(*p++!=',')return -1;
    }
    p++;while(*p==' '||*p=='\t'||*p=='\n'||*p=='\r')p++;
    if(*p)return -1;
    *arg=spaces(*arg+n);return verified?mode:-1;
}
static void transform(const char *arg){
    int mode=word(&arg,transforms,LEN(transforms));
    if(mode<0)mode=manifest(&arg);
    if(mode<0){print("Unsupported text transform or manifest\n");return;}
    if(!*arg)arg=nx.source;
    unsigned n=length(arg);
    if(n>=MC_DATA){print("Input too long\n");return;}
    for(unsigned i=0;i<n;i++){
        char c=arg[mode==2?n-i-1:i];
        if(mode==0&&c>='a'&&c<='z')c-=32;
        if(mode==1&&c>='A'&&c<='Z')c+=32;
        nx_scratch[i]=c;
    }
    nx_scratch[n]=0;print(nx_scratch);putc('\n');
    nx.used=n;nx.overflow=0;copy(nx.log,nx_scratch);
}
static int sequence(const char *s,int *ops){
    unsigned n=0;
    while(*s&&n<LEN(operations)){int code=word(&s,operations,LEN(operations));if(code<0)return 0;
        for(unsigned i=0;i<n;i++)if(ops[i]==code)return 0;
        ops[n++]=code;
    }
    return *s?0:(int)n;
}
static int read_csv(const char *s,double *out){
    unsigned n=0;const char *p=spaces(s);
    int brackets=*p=='[';if(brackets)p=spaces(p+1);
    while(*p&&n<200){
        int negative=*p=='-';if(negative||*p=='+')p++;
        unsigned digits=0;
        double x=0;while(digit(*p)){digits++;x=x*10+(*p++-'0');}
        if(*p=='.'){
            p++;double f=.1;
            while(digit(*p)){digits++;x+=(*p++-'0')*f;f*=.1;}
        }
        if(!digits||x>=1e12)return 0;
        out[n++]=negative?-x:x;
        p=spaces(p);
        if(*p!=',')break;
        p=spaces(p+1);
        if(!*p)return 0;
    }
    if(brackets){if(*p!=']')return 0;p=spaces(p+1);}
    return *p?0:(int)n;
}
static void apply_pipeline(const double *input,int n,const char *steps,int interactive_run){
    static double ordered[200];
    int ops[5];
    int count=sequence(*steps?steps:"validate stats quality graph",ops);
    if(n<2||!count){print("analyze 1,2,3,4,20  (2 to 200 values)\\n");return;}
    for(int j=0;j<n;j++)ordered[j]=input[j];
    sort(ordered,n);
    nx.log[0]=0;nx.used=nx.overflow=0;nx.capture=1;
    int save=0;
    for(int i=0;i<count;i++){
        int op=ops[i];
        if(op==0){print("Valid samples ");print_num(n);putc('\n');}
        if(op==1){
            double avg=total(input,n)/n,var=0;
            for(int j=0;j<n;j++)var+=(input[j]-avg)*(input[j]-avg);
            double median=(ordered[n/2]+ordered[(n-1)/2])/2;
            const char *const names[]={"Mean ","Median ","Min ","Max ","Sample SD ","Population SD "};
            double values[]={avg,median,ordered[0],ordered[n-1],root(var/(n-1)),root(var/n)};
            for(unsigned j=0;j<LEN(values);j++){char buf[40];fmt(buf,values[j]);print(names[j]);print(buf);putc('\n');}
        }
        if(op==2){
            if(ordered[0]==ordered[n-1]){print("Quality check failed. Constant input.\n");break;}
            int m=n/2;
            double q1=(ordered[m/2]+ordered[(m-1)/2])/2;
            double q3=(ordered[n-m+m/2]+ordered[n-m+(m-1)/2])/2,span=1.5*(q3-q1);
            print("Quality OK. Outlier indices");
            for(int j=0;j<n;j++)if(input[j]<q1-span||input[j]>q3+span){putc(' ');print_num(j);}
            putc('\n');
        }
        if(op==3){chart(input,n);print("Plotted\n");}
        if(op==4)save=1;
    }
    nx.capture=0;
    if(save&&interactive_run)write_text("workflow.txt",nx.log);
}
static void run_pipeline(const char *source){
    static double input[200];
    if(nx.running){print("Stop the foreground VM before analysis\\n");return;}
    int n=read_csv(source,input);
    apply_pipeline(input,n,pipelines[active_project],1);
}
static int tool_command(const char *s){
    const char *a;
    if(str_eq(s,"plugins")){
        print("plugin uppercase|lowercase|reverse [text]\nplugin FILE.json [text]\nsaveout 0 NAME to keep output\n");return 1;
    }
    if((a=prefix(s,"plugin"))){if(nx.running)print("Stop foreground execution first\n");else transform(a);return 1;}
    if((a=prefix(s,"workflow"))){
        int ops[5];
        if(!*a){
            print("workflow validate stats quality graph save\nanalyze 1,2,3,4,20\nActive ");
            print(*pipelines[active_project]?pipelines[active_project]:"validate stats quality graph");putc('\n');
        }else if(length(a)>=64||!sequence(a,ops))print("Unknown or repeated step\n");
        else{copy(pipelines[active_project],a);print("Workflow saved for this session\n");}
        return 1;
    }
    if((a=prefix(s,"analyze"))){run_pipeline(a);return 1;}
    if(str_eq(s,"science")){
        print("multiply addmat transpose eigenvalues\n");
        print("determinant inverse lower upper permutation\n");
        print("quadratic cubic histogram grover quantum\n");
        print("evaluate integrate differentiate root_find\n");
        print("ode oscillator projectile flight pendulum\n");
        print("Try plot pendulum(1,9.81,30,0.03)\n");return 1;
    }
    if(str_eq(s,"models")){print("VXi8 local inference. Use !ai ask QUESTION\nNo network provider\n");return 1;}
    return 0;
}
