/* The selection belongs to a tab. Moving it never modifies the byte buffer. */
static int tp_byte_tools(Project *p,TpState *s,char **v,unsigned n){
    if(!n)return -1;
    const char *op=*v;
    unsigned *pos=tp_offset+tp_index;
    if(n==1&&str_eq(op,"fromcells")){
        unsigned count=p->view.s.count;
        if(!tp_binary_open(0,3*count))return 0;
        if(bytes.size!=3*count)return 1;
        uint8_t *data=tp_bytes(0);
        for(unsigned j=0;j<count;j++){
            unsigned value=p->view.s.cells[j];
            data[3*j]=value>>16;data[3*j+1]=value>>8;data[3*j+2]=value;
        }
        memcpy(tp_bytes(1),data,bytes.size);
        memcpy(s->binary_name,"lattice.bin",12);tp_view=2;return 1;
    }
    if(!bytes.size)return -1;
    if(*pos>=bytes.size)*pos=0;
    uint8_t *live=tp_bytes(0),*initial=tp_bytes(1);
    if(n==2&&str_eq(op,"goto")){
        unsigned next;if(!address(v[1],bytes.size,&next))return 0;
        *pos=next;
    }else if(n==1&&(str_eq(op,"next")||str_eq(op,"prev"))){
        if(*op=='p')*pos=*pos>256?*pos-256:0;
        else *pos=*pos+256<bytes.size?*pos+256:bytes.size-1;
    }else if(n==1&&str_eq(op,"delta")){
        unsigned i=*pos;
        do{
            i=(i+1)%bytes.size;
            if(live[i]!=initial[i])break;
        }while(i!=*pos);
        if(live[i]==initial[i]){print("No changes\n");return 1;}
        *pos=i;
    }else if(n>=2&&str_eq(op,"patch")){
        unsigned len=tp_pairs(v+1,n-1,jzip,MC_DATA);
        if(!len||len>bytes.size-*pos)return 0;
        memcpy(live+*pos,jzip,len);num("Patched bytes ",len);nl();
    }else if(n<=2&&str_eq(op,"revert")){
        unsigned len=1;
        if(n==2&&(!parse(v[1],10,bytes.size-*pos,&len)||!len))return 0;
        memcpy(live+*pos,initial+*pos,len);num("Reverted bytes ",len);nl();
    }else if(n==1&&str_eq(op,"diff")){
        unsigned changed=0;
        for(unsigned i=0;i<bytes.size;i++)if(live[i]!=initial[i]&&changed++<128){
            digits(i,6);print("  ");digits(initial[i],2);print(" -> ");digits(live[i],2);nl();
        }
        num("Different bytes ",changed);if(changed>128)print("  Showing first 128");nl();return 1;
    }else if(n==2&&str_eq(op,"tocell")){
        unsigned i;
        if(*pos+3>bytes.size||!address(v[1],p->view.s.count,&i))return 0;
        uint8_t *src=live+*pos;
        lattice_edit(1,i,(src[0]<<16)|(src[1]<<8)|src[2]);
        p->view.cursor=i;tp_view=5;inspect(&p->view);return 1;
    }else if(n!=1||!str_eq(op,"where"))return -1;
    tp_view=2;
    num("Byte ",*pos);print(" = ");digits(live[*pos],2);
    print("  Original ");digits(initial[*pos],2);nl();return 1;
}
