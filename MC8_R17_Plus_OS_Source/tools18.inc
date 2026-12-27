/* VXi11 on-device help, document, field, and navigation tools.
   We only use the guide network for text. It never supplies actions. */
#include "guide18.inc"
static const char *vx_target18(unsigned id){
    return id==26?"M14":id==25?"Development Studio":vx_names17[id];
}
static int vx_topic18(const char *s){
    if(topic15(s,"m14")||topic15(s,"m13")||topic15(s,"m12")||topic15(s,"m11")||str_eq(s,"f8"))return 26;
    if(topic15(s,"development studio")||topic15(s,"workbench")||topic15(s,"ide"))return 25;
    if(topic15(s,"explorer")||str_eq(s,"f2"))return 1;
    if(topic15(s,"system center"))return 20;
    if(topic15(s,"settings"))return 9;
    for(unsigned i=0;i<sizeof vx_terms17/sizeof *vx_terms17;i++)
        if(topic15(s,vx_terms17[i]))return vx_class17(s);
    return -1;
}
/* Quantized conditional next-word model. Inputs are topic, help mode,
   and three autoregressive tokens. All accumulations use 32-bit integers.
   Output has a finite 40-token limit and its own end token. */
static int vx_guide18(unsigned label,unsigned mode,char *out){
    if(label>=40||mode>=3)return 0;
    unsigned prev[3]={0},n=0;
    for(int step=0;step<40;step++){
        int scores[GV18];
        for(int w=0;w<GV18;w++)scores[w]=guide_last18[w];
        for(unsigned j=0;j<GH18;j++){
            int z=guide_bias18[j]+guide_input18[label*GH18+j]+guide_input18[(40+mode)*GH18+j];
            for(int k=0;k<3;k++)z+=guide_input18[(43+k*GV18+prev[k])*GH18+j];
            if(z>0)for(int w=0;w<GV18;w++)scores[w]+=z*guide_output18[j*GV18+w];
        }
        unsigned best=0;
        for(int w=1;w<GV18;w++)if(scores[w]>scores[best])best=w;
        if(!best)return n>0;
        if(n)n=append(out,CALC_CAP,n," ");
        n=append(out,CALC_CAP,n,guide_words18[best]);
        prev[2]=prev[1];prev[1]=prev[0];prev[0]=best;
    }
    return 0;
}
static int vx_help18(const char *q,char *out){
    const char *s=match(q,"guide");
    if(!s)s=match(q,"tell me about");
    if(!s)s=match(q,"what is");
    if(s&&(starts_number15(*s)||topic15(q,"status")||topic15(q,"time")))return 0;
    int mode=0;
    if(!s){s=match(q,"how do i use");if(!s)s=match(q,"how to use");if(!s)s=match(q,"tips for");mode=1;}
    if(!s){s=match(q,"troubleshoot");mode=2;}
    if(!s)return 0;
    if(topic15(s,"security")||topic15(s,"providers")||topic15(s,"companion")||topic15(s,"ollama")){
        append(out,CALC_CAP,0,"Windows Solo includes external providers, the Security Center and Companion. This ISO uses the offline assistant and X7 disk.");return 1;
    }
    if(topic15(s,"backup")||topic15(s,"recovery")||topic15(s,"storage")){
        append(out,CALC_CAP,0,"Select Save disk to write the X7 disk. F12 lists up to three recovery points from this session. Back up your image before restoring.");return 1;
    }
    static const char *const extra[]={"assistant memory","asm","app center","security","automation","providers","backup","projects","companion"};
    for(unsigned i=0;i<9;i++)if(topic15(s,extra[i]))return vx_guide18(31+i,mode,out);
    if(topic15(s,"ollama"))return vx_guide18(36,mode,out);
    int id=vx_topic18(s);if(id<0)return 0;
    return vx_guide18((unsigned)id,mode,out);
}
static void vx_workspace18(char *out){
    struct m11_metrics m;m11_measure(&m);
    unsigned n=append(out,CALC_CAP,0,"Current workspace   /   Local inspection only\n\nHex Studio generation ");
    n=decimal(out,CALC_CAP,n,studio_generation());
    n=append(out,CALC_CAP,n,"    Cells ");n=decimal(out,CALC_CAP,n,studio_cell_count());
    n=append(out,CALC_CAP,n,"    Columns ");n=decimal(out,CALC_CAP,n,studio_columns());
    n=append(out,CALC_CAP,n,"\nM14 tick ");n=decimal(out,CALC_CAP,n,m.tick);
    n=append(out,CALC_CAP,n,"    Active nodes ");n=decimal(out,CALC_CAP,n,m.active_nodes);
    n=append(out,CALC_CAP,n,"    Changed words ");n=decimal(out,CALC_CAP,n,m.changed_words);
    n=append(out,CALC_CAP,n,"\nDiagnostics   ");n=append(out,CALC_CAP,n,suite?suite:"Not run");
    if(suite){n=append(out,CALC_CAP,n,"    Failed ");n=decimal(out,CALC_CAP,n,counts[FAILED]);}
    n=append(out,CALC_CAP,n,"\n\nOpen documents");
    unsigned num=0;
    for(unsigned i=0;i<16;i++){
        char name[MC_NAME];int dirty=lite_find16(i,name,0,0);if(!dirty)continue;
        n=append(out,CALC_CAP,n,"\nTab ");n=decimal(out,CALC_CAP,n,i+1);
        n=append(out,CALC_CAP,n,dirty==2?"  [draft]   ":"  [saved]   ");
        n=append(out,CALC_CAP,n,name);num++;
    }
    if(!num)n=append(out,CALC_CAP,n,"   None");
    append(out,CALC_CAP,n,"\n\nAsk Review tab 1 for a local text and code check, including unsaved edits.");
}
static int vx_review18(const char *q,char *out){
    const char *s=match(q,"review");
    if(!s)s=match(q,"analyze code");
    if(!s)s=match(q,"explain code");
    if(!s)s=match(q,"check code");
    if(!s||topic15(s,"m14"))return 0;
    const char *arg=match(s,"tab");
    char path[MC_NAME],data[MC_DATA+1];
    int state=0;
    if(arg&&*arg){
        unsigned id=0;
        while(*arg>='0'&&*arg<='9'){id=10*id+(*arg++-'0');if(id>16)break;}
        if(id>0&&id<=16&&!*arg)state=lite_find16(id-1,path,data,sizeof data);
    }else{
        const char *p=match(s,"file");if(!p)p=match(s,"code");if(p)s=p;
        int i=ram_index(s);
        if(i>=0&&!ramfiles[i].binary&&ramfiles[i].length<MC_DATA){
            append(data,sizeof data,0,ramfiles[i].data);append(path,sizeof path,0,ramfiles[i].name);state=1;
        }
    }
    if(!state){
        append(out,CALC_CAP,0,"Try Review notes.txt or Review tab 1. Ask Workspace context to see open tab numbers. Only guest text is inspected.");return 1;
    }
    unsigned start=0,lines=0,words=0,blank=0,longest=0,wide=0,todos=0,indent=0,bytes=0;
    unsigned badges[4]={0},first[4]={0},nd=0,unmatched=0;
    char stack[MC_DATA];unsigned places[MC_DATA];
    while(data[start]){
        unsigned k=start,m=0;
        while(data[k]&&data[k]!='\n'){
            char c=data[k];if(c>' ')m++;
            if(c>' '&&(k==start||data[k-1]<=' '))words++;
            if(c=='('||c=='{'||c=='['){stack[nd]=c;places[nd++]=lines+1;}
            else if(c==')'||c=='}'||c==']'){
                if(nd&&stack[nd-1]==(c==')'?'(':c==']'?'[':'{'))nd--;
                else if(!unmatched)unmatched=lines+1;
            }
            k++;
        }
        lines++;
        if(!m)blank++;
        if(k-start>longest){longest=k-start;wide=lines;}
        if(start+1<k&&((data[start]==' '&&data[start+1]=='\t')||(data[start]=='\t'&&data[start+1]==' ')))indent++;
        char save=data[k];data[k]=0;
        const char *line=data+start;
        if(contains(line,"TODO")||contains(line,"FIXME"))todos++;
        int hit[]={contains(line,"def ")||contains(line,"function ")||contains(line,"void "),
                   contains(line,"for ")||contains(line,"while(")||contains(line,"while ")||contains(line,"for("),
                   contains(line,"return ")||contains(line,"ret;")||contains(line," ret"),
                   contains(line,"mov ")||contains(line,"section .")||contains(line,"global ")};
        for(unsigned i=0;i<4;i++)if(hit[i]){if(!badges[i])first[i]=lines;badges[i]++;}
        data[k]=save;start=k+!!save;
    }
    bytes=start;
    unsigned n=append(out,CALC_CAP,0,path);n=append(out,CALC_CAP,n,state==2?"    Current draft":"    Guest text");
    n=append(out,CALC_CAP,n,"\n\nLines ");n=decimal(out,CALC_CAP,n,lines);
    n=append(out,CALC_CAP,n,"    Words ");n=decimal(out,CALC_CAP,n,words);
    n=append(out,CALC_CAP,n,"    Bytes ");n=decimal(out,CALC_CAP,n,bytes);
    n=append(out,CALC_CAP,n,"    Blank lines ");n=decimal(out,CALC_CAP,n,blank);
    const char *const labels[]={"Function markers","Loops","Returns","Assembly markers"};
    for(int i=0;i<4;i++)if(badges[i]){
        n=append(out,CALC_CAP,n,"\n");n=append(out,CALC_CAP,n,labels[i]);n=append(out,CALC_CAP,n,"   ");
        n=decimal(out,CALC_CAP,n,badges[i]);n=append(out,CALC_CAP,n,"   First at line ");n=decimal(out,CALC_CAP,n,first[i]);
    }
    if(longest){n=append(out,CALC_CAP,n,"\nLongest line   ");n=decimal(out,CALC_CAP,n,wide);
        n=append(out,CALC_CAP,n,"   Characters ");n=decimal(out,CALC_CAP,n,longest);}
    if(indent){n=append(out,CALC_CAP,n,"\nMixed tabs and spaces on lines   ");n=decimal(out,CALC_CAP,n,indent);}
    if(todos){n=append(out,CALC_CAP,n,"\nTODO or FIXME markers on lines   ");n=decimal(out,CALC_CAP,n,todos);}
    if(unmatched||nd){n=append(out,CALC_CAP,n,"\nCheck delimiter pairing at line ");n=decimal(out,CALC_CAP,n,unmatched?unmatched:places[nd-1]);}
    else n=append(out,CALC_CAP,n,"\nNo unmatched brackets detected.");
    append(out,CALC_CAP,n,"\n\nLocal text scan only. Comments and strings can affect these counts. No code was run.");return 1;
}
static int vx_analyze18(const char *q,char *out){
    if(!topic15(q,"m14")&&!topic15(q,"m13")&& !topic15(q,"m12"))return 0;
    if(!topic15(q,"analysis")&&!topic15(q,"analyze")&&!topic15(q,"analyse")&&!topic15(q,"recommend")&&!topic15(q,"review")&&!topic15(q,"anomalies")&&!topic15(q,"anomaly"))return 0;
    struct m11_metrics m;m11_measure(&m);
    unsigned span=m.samples>65?64:m.samples?m.samples-1:0,lead=0,active=0;
    int64_t delta=0;
    for(unsigned i=0;i<M11_WORDS;i++){
        int64_t v=(int64_t)m11_read(i)-m11_history(span,i);
        if(v)active++;
        if(vx_abs16(v)>vx_abs16(delta)){lead=i;delta=v;}
    }
    unsigned n=append(out,CALC_CAP,0,"M14 at tick ");n=decimal(out,CALC_CAP,n,m.tick);
    n=append(out,CALC_CAP,n,"   /   Changes over ");n=decimal(out,CALC_CAP,n,span);
    n=append(out,CALC_CAP,n," steps\n\nWords that moved   ");n=decimal(out,CALC_CAP,n,active);
    n=append(out,CALC_CAP,n," of ");n=decimal(out,CALC_CAP,n,M11_WORDS);
    n=append(out,CALC_CAP,n,"\nPeak amplitude at node ");n=decimal(out,CALC_CAP,n,m.peak_word/M11_COMPONENTS);
    n=append(out,CALC_CAP,n,"    C");n=decimal(out,CALC_CAP,n,m.peak_word%M11_COMPONENTS);
    n=append(out,CALC_CAP,n,"\nAnomaly flags   ");n=decimal(out,CALC_CAP,n,m.anomalies);
    if(m.anomalies){
        n=append(out,CALC_CAP,n,"    First at node ");n=decimal(out,CALC_CAP,n,m.first_anomaly/M11_COMPONENTS);
        n=append(out,CALC_CAP,n,"    C");n=decimal(out,CALC_CAP,n,m.first_anomaly%M11_COMPONENTS);
        n=append(out,CALC_CAP,n,"\nCheck high magnitudes or jumps in the last step.");
    }
    if(m13_running()){
        n=append(out,CALC_CAP,n,"\nWords different in the paired experiment   ");n=decimal(out,CALC_CAP,n,m.peer_changes);
    }
    if(active){
        n=append(out,CALC_CAP,n,"\nLargest shift at node ");n=decimal(out,CALC_CAP,n,lead/M11_COMPONENTS);
        n=append(out,CALC_CAP,n,"    C");n=decimal(out,CALC_CAP,n,lead%M11_COMPONENTS);
        n=append(out,CALC_CAP,n,"    Raw delta ");n=vx_signed16(out,n,delta,1);
        n=append(out,CALC_CAP,n,"\n\n");n=append(out,CALC_CAP,n,active*2>M11_WORDS?"Movement covers much of the grid. ":"Movement covers half or less of the grid. ");
        n=append(out,CALC_CAP,n,"Inspect node ");n=decimal(out,CALC_CAP,n,lead/M11_COMPONENTS);
        append(out,CALC_CAP,n," in F8. Mark a snapshot and repeat the same input to check whether this shift repeats.");
    }else append(out,CALC_CAP,n,"\n\nNo net shift was found. In F8, choose Snapshot and Pulse, then repeat the analysis.");
    return 1;
}
static unsigned vx_steps18[4],vx_step_count18;
unsigned vxi_plan18(unsigned i){return offer17==VX_CONFIRM_PLAN18&&i<vx_step_count18?vx_steps18[i]:0;}
static int vx_plan18(const char *q,char *out){
    const char *s=match(q,"open");if(!s)s=match(q,"launch");if(!s||!contains(s," then "))return 0;
    vx_step_count18=0;
    while(*s){
        char name[100];unsigned j=0;
        while(*s&&!match(s,"then")){
            if(j>=sizeof name-1||(!word15(*s)&&*s!=' '))goto bad;
            name[j++]=*s++;
        }
        while(j&&name[j-1]==' ')j--;
        name[j]=0;
        const char *arg=match(name,"open");if(!arg)arg=name;
        if(vx_step_count18>=4||!*arg||topic15(arg,"and")||topic15(arg,"or")||topic15(arg,"not")||
           topic15(arg,"remove")||topic15(arg,"delete")||topic15(arg,"save")||topic15(arg,"run"))goto bad;
        int id=vx_topic18(arg);
        if(id<0||id==18||id==19)goto bad;
        vx_steps18[vx_step_count18++]=(unsigned)id+1;
        if(!*s)break;
        s=match(s,"then");if(!s||!*s)goto bad;
    }
    if(vx_step_count18<2)goto bad;
    unsigned n=append(out,CALC_CAP,0,"Open these views in order?\n");
    for(unsigned k=0;k<vx_step_count18;k++){
        n=append(out,CALC_CAP,n,"\n");n=decimal(out,CALC_CAP,n,k+1);n=append(out,CALC_CAP,n,".  ");
        n=append(out,CALC_CAP,n,vx_target18(vx_steps18[k]-1));
    }
    append(out,CALC_CAP,n,"\n\nOnly the listed views will open. The final one will be in front.");
    offer17=VX_CONFIRM_PLAN18;return 1;
bad:
    append(out,CALC_CAP,0,"Specify two to four named views. Try Open Paint then Calendar then Files. No actions were scheduled.");return 1;
}
