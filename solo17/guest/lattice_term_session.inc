/* Explicit history transfer is opt-in, independent from command replay.
   Parse every entry into a detached buffer before replacing a tab. */
static int tp_history_file(TpTab *t,const char *file,int save){
    if(save){
        doc_reset();emit_char('[');
        for(unsigned i=0;i<t->count;i++){
            if(i)emit_char(',');
            tp_quote(t->history[(t->end+300-t->count+i)%300]);
        }
        emit_char(']');return doc_save(file);
    }
    if(!doc_read(file))return 0;
    const char *p=jwhite(doc.buf),*end=jskip(p,0),*it=0;
    if(!end||*jwhite(end)||*p!='[')return 0;
    Span list={p,end},value;
    unsigned count=0;
    /* The first 308 KiB of the idle archive scratch hold validated records. */
    while(jnext(list,&it,0,&value)){
        char *line=(char *)jzip+count*(TP_INPUT+1);
        if(count==300||!jcopy(value,line,TP_INPUT+1)||!*line)return 0;
        for(unsigned i=0;line[i];i++)if(line[i]<32||line[i]>126)return 0;
        count++;
    }
    memset(t->history,0,sizeof t->history);
    for(unsigned i=0;i<count;i++){
        char *line=(char *)jzip+i*(TP_INPUT+1);
        memcpy(t->history[i],line,tp_len(line)+1);
    }
    t->count=count;t->end=count%300;
    num("History loaded. Records ",count);nl();return 1;
}
static int tp_search_log(TpTab *t,char **v,unsigned n){
    static char query[TP_CMD+1],line[MC_DATA];
    if(!join_words(v,n,query))return 0;
    const char *p=t->log;unsigned found=0;
    while(*p){
        unsigned i=0;
        while(*p&&*p!='\n')line[i++]=*p++;
        line[i]=0;if(*p)p++;
        if(tp_match(line,query)){print(line);nl();found++;}
    }
    if(!found)print("No match\n");
    return 1;
}
/* Native byte editing accepts contiguous pairs, groups and 0x prefixes.
   A decimal-only argument to binary new retains the MC-8 allocation syntax. */
static int tp_pairs(char **v,unsigned n,uint8_t *dest,unsigned cap){
    unsigned count=0;
    for(unsigned i=0;i<n;i++){
        const char *s=v[i];
        if(*s=='0'&&s[1]=='x')s+=2;
        if(!*s)return 0;
        while(*s){
            int h=hex17(*s++),l=hex17(*s++);
            if(h<0||l<0||count==cap)return 0;
            dest[count++]=(h<<4)|l;
        }
    }
    return count;
}
#include "lattice_term_bytes.inc"
static int tp_bytes_cli(Project *p,TpState *s,char **v,unsigned n){
    int tool=tp_byte_tools(p,s,v,n);if(tool>=0)return tool;
    if(!n)return -1;
    int create=str_eq(*v,"new"),edit=str_eq(*v,"edit"),paste=str_eq(*v,"paste");
    unsigned off=0,size=0;
    if(create&&n==2&&parse(v[1],10,TP_BYTECAP,&size)&&v[1][0]!='0'){
        if(!tp_binary_open(0,size))return 0;
        if(bytes.size==size)memcpy(s->binary_name,"untitled.bin",13);
        return 1;
    }
    if((n>=2&&(create||paste))||(edit&&n>=3)){
        if(edit&&(!bytes.size||!address(v[1],bytes.size,&off)))return 0;
        if(edit&&n==3&&tp_len(v[2])==1)return -1;
        unsigned start=edit?2:1;
        size=tp_pairs(v+start,n-start,jzip,MC_DATA);
        if(!size||(edit&&size>bytes.size-off))return 0;
        if(edit){
            memcpy(tp_bytes(0)+off,jzip,size);tp_offset[tp_index]=off;
            if(size==1){num("Byte ",off);print(" = ");digits(jzip[0],2);}
            else num("Edited bytes ",size);
        }else{
            tp_release(tp_index);bytes.size=size;
            memcpy(bytes.data,jzip,size);memcpy(bytes.original,jzip,size);
            memcpy(s->binary_name,"untitled.bin",13);num("Buffer bytes ",size);
        }
        nl();return 1;
    }
    if(n==2&&str_eq(*v,"open")){
        if(!binary(p,v,n))return 0;
        if(tp_len(v[1])<sizeof s->binary_name&&
           (str_eq(v[1],"sample.bin")||mc_blob_size(v[1])==(int)bytes.size))
            memcpy(s->binary_name,v[1],tp_len(v[1])+1);
        return 1;
    }
    if(n==1&&str_eq(*v,"close")){s->binary_name[0]=0;return -1;}
    if(str_eq(*v,"write")&&(n==1||n==2)&&bytes.size){
        const char *name=n==2?v[1]:s->binary_name;
        if(!*name||tp_len(name)>=sizeof s->binary_name||
           mc_blob_write(name,tp_bytes(0),bytes.size)!=(int)bytes.size){
            print("Choose a new short filename and check free space\n");return 1;
        }
        if(n==2)memcpy(s->binary_name,name,tp_len(name)+1);
        /* MC-8 write creates a copy. Only commit advances the comparison baseline. */
        print("Saved a new binary\n");return 1;
    }
    if(str_eq(*v,"show")&&n<=3&&bytes.size){
        size=128;
        if(n>1&&!address(v[1],bytes.size,&off))return 0;
        if(n>2&&(!parse(v[2],10,4096,&size)||!size))return 0;
        if(size>bytes.size-off)size=bytes.size-off;
        tp_offset[tp_index]=off;
        uint8_t *live=tp_bytes(0)+off;
        for(unsigned j=0;j<size;j++){
            if(j&&!(j%16))nl();
            digits(live[j],2);putc(' ');
        }
        nl();return 1;
    }
    return -1;
}
