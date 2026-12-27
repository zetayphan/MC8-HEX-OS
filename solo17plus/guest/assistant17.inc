/* VXi11 local tools. This file is included after the calculator and model
   adapters. The learned head can only propose a navigation target. */
#include "blob.h"
#include "intent17.inc"
unsigned vxi_revision17(void){return revision17;}
unsigned vxi_offer17(void){return offer17;}
void vxi_cancel17(void){
    if(offer17>=VX_CONFIRM_CODE19&&turn_count15){
        struct vxi_turn15 *turn=&turns15[(next_turn15+VX_HISTORY15-1)%VX_HISTORY15];
        append(turn->answer,CALC_CAP,0,"Cancelled. No change was made.");
        revision17++;
    }
    if(offer17==VX_CONFIRM_PROVIDER17&&turn_count15){
        struct vxi_turn15 *turn=&turns15[(next_turn15+VX_HISTORY15-1)%VX_HISTORY15];
        append(turn->answer,CALC_CAP,0,"Cancelled. No request was sent.");
        revision17++;
    }
    offer17=0;
}
static int vx_class17(const char *q){
    unsigned char occupied[VX_BINS17]={0};int h[VX_HIDDEN17];
    unsigned count=0;
    for(unsigned j=0;j<VX_HIDDEN17;j++)h[j]=vx_bias17[j];
    while(*q){
        if(!word15(*q)){q++;continue;}
        unsigned len=0;
        while(word15(q[len]))len++;
        if(len>=2)for(unsigned k=0;k<len;k++){
            unsigned left=k?(unsigned)q[k-1]:'^',right=k+1<len?(unsigned)q[k+1]:'$';
            unsigned i=((left*37+q[k])*37+right)%VX_BINS17;
            if(occupied[i])continue;
            occupied[i]=1;count++;
            for(unsigned j=0;j<VX_HIDDEN17;j++)h[j]+=vx_in17[i*VX_HIDDEN17+j];
        }
        q+=len;
    }
    if(!count)return -1;
    int64_t best=-100000000000LL,second=best;int label=-1;
    for(unsigned i=0;i<VX_INTENTS17;i++){
        int64_t value=vx_base17[i];
        for(unsigned j=0;j<VX_HIDDEN17;j++)if(h[j]>0)value+=(int64_t)h[j]*vx_out17[j*VX_INTENTS17+i];
        if(value>best){second=best;best=value;label=i;}
        else if(value>second)second=value;
    }
    return best-second<60000?-1:label;
}
#include "tools18.inc"
static int vx_propose17(const char *q,char *out){
    const char *const verbs[]={"open","launch","start","go to","switch to","show","bring up",
        "take me to","pull up","display","use","i want to","i need to","let me"};
    if(topic15(q,"not")||topic15(q,"don't")||topic15(q,"never")||topic15(q,"delete")||
       topic15(q,"save")||topic15(q,"run")||topic15(q,"disable"))return 0;
    for(const char *p=q;*p;p++)if(*p=='.'||*p=='/'||*p==';'||*p=='\\'||*p=='!')return 0;
    unsigned verb=0;
    for(unsigned i=0;i<sizeof verbs/sizeof *verbs;i++)if(topic15(q,verbs[i])){verb=1;break;}
    if(!verb)return 0;
    if(topic15(q,"changes")||topic15(q,"changed")||topic15(q,"error")||topic15(q,"errors")||
       topic15(q,"node")||topic15(q,"peak"))return 0;
    if(topic15(q,"and")||topic15(q,"or")){
        append(out,CALC_CAP,0,"Choose one destination at a time, for example Open Calculator.");return 1;
    }
    int target=topic15(q,"hex os lite")?0:topic15(q,"documents")?1:vx_topic18(q);
    for(unsigned i=0;target<0&&i<sizeof vx_terms17/sizeof *vx_terms17;i++)
        if(topic15(q,vx_terms17[i])||topic15(q,"settings")){target=vx_class17(q);break;}
    if(target<0){
        append(out,CALC_CAP,0,"I could not match a single desktop app. Try Open Paint or use Quick Find.");
    }else{
        unsigned n=append(out,CALC_CAP,0,"Open ");
        n=append(out,CALC_CAP,n,vx_target18(target));
        append(out,CALC_CAP,n,"?\n\nConfirm to open this view. Cancel to stay here.");
        offer17=(unsigned)target+1;
    }
    return 1;
}
static unsigned vx_summary17(char *out,const char *name){
    int id=ram_index(name);
    if(id<0)return append(out,CALC_CAP,0,"No saved file by that name. Try Find files or save the document in its app first.");
    const struct mc_ramfile *f=&ramfiles[id];
    if(f->binary||f->length>=MC_DATA)return append(out,CALC_CAP,0,"Summaries support saved guest text files only.");
    unsigned size=f->length;
    if(!size)return append(out,CALC_CAP,0,"This document is empty.");
    const unsigned char *s=(const unsigned char*)f->data;
    /* Rank sentences by whole-word repetition, then retain source order.
       Count terms within one document only. No text becomes an action. */
    unsigned freq[1024]={0};
    unsigned start[256],end[256],score[256],chosen[3],cnt=0,lim=0;
    for(unsigned at=0;at<size;){
        unsigned begin=at,k=0;
        while(at<size&&((s[at]>='A'&&s[at]<='Z')||word15(s[at]))){k=(k*33+(s[at]|32))&1023;at++;}
        if(at-begin>=4)freq[k]++;
        if(at==begin)at++;
    }
    for(unsigned at=0;at<size&&cnt<256;){
        while(at<size&&s[at]<=' ')at++;
        if(at==size)break;
        unsigned begin=at;
        while(at<size&&at-begin<460){
            unsigned c=s[at++];
            if(c=='\n'||((c=='.'||c=='?'||c=='!')&&(at==size||s[at]<=' ')))break;
        }
        unsigned last=at;
        while(last>begin&&s[last-1]<=' ')last--;
        unsigned words=0,value=0;
        for(unsigned pos=begin;pos<last;){
            unsigned j=pos,k=0;
            while(pos<last&&((s[pos]>='A'&&s[pos]<='Z')||word15(s[pos]))){k=(k*33+(s[pos]|32))&1023;pos++;}
            if(pos-j>=4){value+=freq[k]>6?6:freq[k];words++;}
            if(j==pos)pos++;
        }
        start[cnt]=begin;end[cnt]=last;
        score[cnt]=1+100*value/(words+4)+(cnt==0?40:0);
        cnt++;
    }
    unsigned n=append(out,CALC_CAP,0,name);
    n=append(out,CALC_CAP,n,"   /   ");n=decimal(out,CALC_CAP,n,size);
    n=append(out,CALC_CAP,n," bytes\n\nKey passages from the saved text");
    while(lim<3&&lim<cnt){
        unsigned best=0;
        for(unsigned j=1;j<cnt;j++)if(score[j]>score[best])best=j;
        score[best]=0;
        unsigned pos=lim++;
        while(pos&&chosen[pos-1]>best){chosen[pos]=chosen[pos-1];pos--;}
        chosen[pos]=best;
    }
    for(unsigned j=0;j<lim;j++){
        unsigned i=chosen[j];
        n=append(out,CALC_CAP,n,"\n\n- ");
        for(unsigned p=start[i];p<end[i]&&n+1<CALC_CAP;p++)
            out[n++]=s[p]>=32&&s[p]<127?s[p]:' ';
        out[n]=0;
    }
    if(!cnt)append(out,CALC_CAP,n,"\nNo readable passages.");
    return n;
}
static int vx_documents17(const char *q,char *out){
    const char *path,*p=match(q,"please");if(p)q=p;
    if((path=match(q,"summarize"))||(path=match(q,"summarise"))||(path=match(q,"summary of"))){
        p=match(path,"file");if(p)path=p;
        if(!*path)append(out,CALC_CAP,0,"Try Summarize notes.txt or Find files for a list.");
        else vx_summary17(out,path);
        return 1;
    }
    int content=0;
    if((path=match(q,"find text"))||(path=match(q,"search text")))content=1;
    else if(!((path=match(q,"search files"))||(path=match(q,"find files"))||
        (path=match(q,"find file"))||(path=match(q,"list files"))||(path=match(q,"find"))))return 0;
    if((p=match(path,"for")))path=p;
    unsigned n=append(out,CALC_CAP,0,content?"Saved text matches":"Guest file names"),found=0;
    for(unsigned i=0;i<MC_FILES;i++){
        const struct mc_ramfile *f=ramfiles+i;
        if(!f->used)continue;
        if(content&&(f->binary||f->length>=MC_DATA||f->data[f->length]))continue;
        if(!contains(content?f->data:f->name,path))continue;
        if(++found>12)continue;
        n=append(out,CALC_CAP,n,"\n");n=append(out,CALC_CAP,n,f->name);
        n=append(out,CALC_CAP,n,f->binary?"   [binary]":"   [text]");
    }
    n=append(out,CALC_CAP,n,"\n\n");n=decimal(out,CALC_CAP,n,found);
    n=append(out,CALC_CAP,n,found==1?" match.":" matches.");
    if(found>12)n=append(out,CALC_CAP,n," Showing the first 12.");
    append(out,CALC_CAP,n,"\nTry Summarize notes.txt or Find text followed by a phrase.");
    return 1;
}
static void vx_explain17(const char *q,char *out){
    if(topic15(q,"disk")||topic15(q,"storage")||topic15(q,"save")){
        append(out,CALC_CAP,0,recovery_mode?"Disk writes are blocked in recovery. Open Recovery before making changes.":
            !diskready?"There is no writable data disk. Keep Solo open until you have copied your work.":
            "The guest disk is online. Check free storage, then use Save as on any conflicting drafts. Choose Save disk again.");
        return;
    }
    if(!suite){append(out,CALC_CAP,0,"No test results yet. Press F6, run Quick test and ask Explain diagnostics.");return;}
    summary(out,CALC_CAP);
    unsigned n=0;while(out[n])n++;
    if(overflow)n=append(out,CALC_CAP,n,"\nThe test list is incomplete. Run a smaller suite.");
    unsigned seen=0;
    for(unsigned i=0;i<used;i++)if(rows[i].status!=PASSED){
        unsigned d=rows[i].domain;
        if(d>=DOMAINS||seen&(1u<<d))continue;
        seen|=1u<<d;
        n=append(out,CALC_CAP,n,rows[i].status==FAILED?"\n\nFailed   ":"\n\nSkipped   ");
        n=append(out,CALC_CAP,n,rows[i].name);n=append(out,CALC_CAP,n,"\n");
        n=append(out,CALC_CAP,n,notes[d]);
    }
    if(!seen&&used&&!overflow)append(out,CALC_CAP,n,"\nAll checks in this suite passed. F6 shows each result and offers a full test.");
    else append(out,CALC_CAP,n,"\nOpen F6 to inspect the individual results.");
}
/* Chat archives are opt-in, append-only snapshots in the guest drive.
   Serialize printable text only. A restored turn has no pending command. */
enum {VX_ARCHIVE17=VX_HISTORY15*(VX_PROMPT15+2800+4)+12};
static uint8_t vx_bytes17[VX_ARCHIVE17];
static struct vxi_turn15 vx_stage17[VX_HISTORY15];
static unsigned vx_check17(const uint8_t *p,unsigned n){
    unsigned a=1,b=0;
    while(n--){a=(a+*p++)%65521;b=(b+a)%65521;}
    return a|(b<<16);
}
static int vx_path17(const char *s){
    const char *prefix="vxi9/chat-";
    while(*prefix)if(*s++!=*prefix++)return 0;
    unsigned id=0;
    for(unsigned i=0;i<6;i++){
        if(*s<'0'||*s>'9')return 0;
        id=id*10+(*s++-'0');
    }
    return str_eq(s,".vx9")?(int)id:0;
}
int vxi_archive17(unsigned before){
    int latest=0;
    for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used&&ramfiles[i].binary){
        int id=vx_path17(ramfiles[i].name);
        if(id>latest&&(!before||(unsigned)id<before))latest=id;
    }
    return latest;
}
static void vx_name17(char *s,unsigned id){
    append(s,MC_NAME,0,"vxi9/chat-000000.vx9");
    for(int j=15;j>=10;j--){s[j]='0'+id%10;id/=10;}
}
const char *vxi_store17(void){
    static char file[MC_NAME];unsigned char *p=vx_bytes17;
    if(!turn_count15)return 0;
    p[0]='V';p[1]='X';p[2]='9';p[3]=1;p[4]=turn_count15;
    unsigned n=5;
    for(unsigned i=turn_count15;i;i--){
        const struct vxi_turn15 *t=vxi_turn15(i-1);
        const char *parts[]={t->question,t->answer};
        for(unsigned j=0;j<2;j++){
            unsigned k=n;n+=2;
            for(const char *s=parts[j];*s;s++){
                unsigned char c=*s;
                p[n++]=(c>=32&&c<127)||c=='\n'?c:' ';
            }
            unsigned len=n-k-2;p[k]=len;p[k+1]=len>>8;
        }
    }
    unsigned check=vx_check17(p,n);
    for(unsigned i=0;i<4;i++)p[n++]=check>>(8*i);
    unsigned first=vxi_archive17(0)+1;
    for(unsigned id=first;id<1000000&&id-first<MC_FILES+17;id++){
        vx_name17(file,id);
        unsigned blocked=0;
        for(unsigned part=0;part<=n/MC_DATA;part++){
            char path[MC_NAME],name[MC_NAME];
            if(!mc_blob_name(path,file,part)||ram_index(path)>=0){blocked=1;break;}
            for(unsigned k=0;k<16;k++){
                if(lite_find16(k,name,0,0)&&str_eq(path,name)){blocked=1;break;}
            }
            if(blocked)break;
        }
        if(!blocked)return mc_blob_write(file,p,n)==(int)n?file:0;
    }
    return 0;
}
static int vx_unpack18(unsigned id){
    if(!id||id>999999)return 0;
    char path[MC_NAME];vx_name17(path,id);
    int i=ram_index(path);
    if(i<0||!ramfiles[i].binary)return 0;
    int got=mc_blob_read(path,vx_bytes17,sizeof vx_bytes17);
    const uint8_t *p=vx_bytes17;
    if(got<13||p[0]!='V'||p[1]!='X'||p[2]!='9'||p[3]!=1||!p[4]||p[4]>VX_HISTORY15)return 0;
    unsigned end=(unsigned)got-4,check=vx_check17(p,end),at=5;
    for(unsigned k=0;k<4;k++)if(p[end+k]!=(uint8_t)(check>>(k*8)))return 0;
    for(unsigned j=0;j<p[4];j++){
        struct vxi_turn15 *turn=&vx_stage17[j];
        turn->source="Saved chat";
        char *parts[]={turn->question,turn->answer};
        for(unsigned k=0;k<2;k++){
            if(at+2>end)return 0;
            unsigned n=p[at]+256u*p[at+1];at+=2;
            if(n>=(k?sizeof turn->answer:sizeof turn->question)||at+n>end)return 0;
            for(unsigned l=0;l<n;l++){
                unsigned char c=p[at++];
                if(c!='\n'&&(c<32||c>=127))return 0;
                parts[k][l]=(char)c;
            }
            parts[k][n]=0;
        }
    }
    return at==end;
}
int vxi_search18(const char *key,unsigned before,char *preview,unsigned cap){
    if(!before)before=1000000;
    int found=0;
    for(unsigned i=0;i<MC_FILES;i++)if(ramfiles[i].used&&ramfiles[i].binary){
        int id=vx_path17(ramfiles[i].name);
        if(id<=found||(unsigned)id>=before||!vx_unpack18(id))continue;
        for(unsigned j=vx_bytes17[4];j;j--){
            struct vxi_turn15 *t=vx_stage17+j-1;
            if(contains(t->question,key)||contains(t->answer,key)){
                found=id;append(preview,cap,0,t->question);break;
            }
        }
    }
    return found;
}
int vxi_resume17(unsigned id){
    if(!vx_unpack18(id))return 0;
    const uint8_t *p=vx_bytes17;
    vxi_clear15();
    for(unsigned j=0;j<p[4];j++){
        turns15[j]=vx_stage17[j];
        remember(vx_stage17[j].question,vx_stage17[j].answer);
    }
    turn_count15=p[4];next_turn15=turn_count15%VX_HISTORY15;
    return 1;
}
/* One question reads a coherent sample on the guest CPU. A chart user can
   inspect a specific node (or the peak) over up to 64 recent transitions. */
static int vx_node17(const char *q,char *out,int small){
    const char *node=0;
    for(const char *p=q;*p;p++)if((p==q||!word15(p[-1]))&&(node=match(p,"node")))break;
    if(!node&&!topic15(q,"peak"))return 0;
    struct m11_metrics m;
    if(small)classic_measure17(&m);else m11_measure(&m);
    unsigned channels=small?M12_COMPONENTS:M11_COMPONENTS;
    unsigned id=m.peak_word/channels;
    if(node&&*node>='0'&&*node<='9'){
        id=0;
        while(*node>='0'&&*node<='9'){
            id=10*id+(*node++-'0');
            if(id>=(small?M12_NODES:M11_NODES)||(*node&&*node!=' '&&(*node<'0'||*node>'9'))){
                append(out,CALC_CAP,0,small?"Choose a node from 0 to 63, for example M12 node 42.":"Choose a node from 0 to 511, for example M14 node 42.");return 1;
            }
        }
    }else if(!topic15(q,"peak")&&!topic15(q,"strongest"))return 0;
    unsigned previous=m.samples>65?64:m.samples?m.samples-1:0;
    unsigned n=append(out,CALC_CAP,0,small?"M12 node ":"M14 node ");
    n=decimal(out,CALC_CAP,n,id);
    n=append(out,CALC_CAP,n,"   /   Tick ");
    n=decimal(out,CALC_CAP,n,m.tick);
    n=append(out,CALC_CAP,n,"\nRaw Q16.16 values. Delta covers the last ");
    n=decimal(out,CALC_CAP,n,previous);
    n=append(out,CALC_CAP,n," steps.\n");
    int64_t biggest=0;unsigned lead=0;
    for(unsigned k=0;k<channels;k++){
        unsigned a=(small?classic_node14(id):id)*M11_COMPONENTS+k;
        int64_t value=m11_read(a),delta=value-m11_history(previous,a);
        if(vx_abs16(delta)>vx_abs16(biggest)){lead=k;biggest=delta;}
        n=append(out,CALC_CAP,n,k%2?"   |    C":"\nC");n=decimal(out,CALC_CAP,n,k);
        n=append(out,CALC_CAP,n,"   ");n=vx_signed16(out,n,value,0);
        n=append(out,CALC_CAP,n," (");n=vx_signed16(out,n,delta,1);n=append(out,CALC_CAP,n,")");
    }
    if(biggest){
        n=append(out,CALC_CAP,n,"\n\nLargest channel change   C");n=decimal(out,CALC_CAP,n,lead);
        n=append(out,CALC_CAP,n,"   ");vx_signed16(out,n,biggest,1);
    }else append(out,CALC_CAP,n,"\n\nNo channel changes in this interval.");
    return 1;
}
/* External inference never acts as a fallback or receives past turns. */
extern int provider_send18(unsigned service,const char *model,const char *prompt);
extern int provider_valid18(unsigned service,const char *model);
extern unsigned provider_read17(char *out);
static char vx_model17[96],vx_prompt17[VX_PROMPT15+1];
static unsigned vx_service18,vx_waiting18;
static const char *const provider_name18[]={"Ollama","OpenAI","Hugging Face"};
static const char *const provider_host18[]={"127.0.0.1 port 11434","https://api.openai.com","https://router.huggingface.co"};
static void vx_preview18(char *out){
    unsigned n=append(out,CALC_CAP,0,"Send this single prompt to ");
    n=append(out,CALC_CAP,n,provider_name18[vx_service18]);
    n=append(out,CALC_CAP,n,"?\nDestination   ");n=append(out,CALC_CAP,n,provider_host18[vx_service18]);
    n=append(out,CALC_CAP,n,"\nModel   ");n=append(out,CALC_CAP,n,vx_model17);
    n=append(out,CALC_CAP,n,"\nPrompt  ");n=append(out,CALC_CAP,n,vx_prompt17);
    n=append(out,CALC_CAP,n,"\n\nOnly this prompt, model ID and generation settings are included. No chat history or files are attached.");
    append(out,CALC_CAP,n,vx_service18?
        " Your session key authenticates this request. The service processes the prompt and may charge for usage.":
        " Use a trusted local server. It controls any further processing.");
    offer17=VX_CONFIRM_PROVIDER17;
}
/* Compose a provider turn independently of ask15 to avoid interpreting a
   prompt as a local action or adding credentials to question history. */
int vxi_compose18(unsigned service,const char *model,const char *prompt){
    if(!provider_valid18(service,model)||!provider_ready18(service)||!*prompt||provider_contains18(prompt))return 0;
    for(unsigned i=0;prompt[i];i++)if(i>=VX_PROMPT15||prompt[i]<32||prompt[i]>126)return 0;
    struct vxi_turn15 *turn=&turns15[next_turn15];
    if(turn==waiting17)waiting17=0;
    vx_service18=service;
    append(vx_model17,sizeof vx_model17,0,model);
    append(vx_prompt17,sizeof vx_prompt17,0,prompt);
    append(turn->question,sizeof turn->question,0,prompt);
    turn->source=service==1?"OpenAI preview":service==2?"HF preview":"Ollama preview";
    vx_preview18(turn->answer);
    next_turn15=(next_turn15+1)%VX_HISTORY15;
    if(turn_count15<VX_HISTORY15)turn_count15++;
    revision17++;
    return 1;
}
static const char *vx_provider17(const char *question,char *out){
    const char *s=match(question,"ollama");
    if(!s)return "Ollama guide";
    unsigned k=0;
    while(*s&&*s!=' '&&k<72){
        char c=*s++;
        if(!((c>='a'&&c<='z')||(c>='A'&&c<='Z')||(c>='0'&&c<='9')||
             c=='_'||c=='.'||c=='-'||c==':'))goto help;
        vx_model17[k++]=c;
    }
    vx_model17[k]=0;
    if(!k||*s!=' '||contains(vx_model17,"cloud"))goto help;
    while(*s==' ')s++;
    if(!*s)goto help;
    append(vx_prompt17,sizeof vx_prompt17,0,s);
    vx_service18=0;vx_preview18(out);return "Ollama preview";
help:
    append(out,CALC_CAP,0,"Use ollama MODEL QUESTION with an installed local model, for example ollama qwen2.5:0.5b Explain a byte. Configure Ollama separately. Choose Send prompt to make one request. No connection was made.");
    return "Ollama guide";
}
void vxi_send17(void){
    if(offer17!=VX_CONFIRM_PROVIDER17||!turn_count15)return;
    offer17=0;
    struct vxi_turn15 *turn=&turns15[(next_turn15+VX_HISTORY15-1)%VX_HISTORY15];
#ifdef MC8_SOLO13
    extern int provider_allowed19(void);
    if(!provider_allowed19()){
        turn->source="Provider blocked";
        append(turn->answer,CALC_CAP,0,"Security Center has disabled provider requests. Nothing was sent.");
        revision17++;return;
    }
#endif
    if(provider_send18(vx_service18,vx_model17,vx_prompt17)){
        vx_waiting18=vx_service18;
        waiting17=turn;turn->source=vx_service18?"Online pending":"Ollama pending";
        append(turn->answer,CALC_CAP,0,"Waiting for the server. You can keep working.");
    }else{
        turn->source="Provider busy";
        append(turn->answer,CALC_CAP,0,"Could not start a request. Wait for the current reply, then try again.");
    }
    revision17++;
}
void vxi_poll17(void){
    static char answer[2800];
    unsigned state=provider_read17(answer);
    if(!state||!waiting17)return;
    waiting17->source=state==2?(vx_waiting18==1?"OpenAI reply":vx_waiting18==2?"HF reply":"Ollama reply"):
        (vx_waiting18==1?"OpenAI error":vx_waiting18==2?"HF error":"Ollama error");
    append(waiting17->answer,CALC_CAP,0,answer);
    waiting17=0;dashboard();
}
