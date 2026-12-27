/* Persistent favourites, recent launches and the in-guest clipboard. */
static unsigned hub_list;
static char hub_find[32];
static const char *hub_set(unsigned kind){
    int i=ram_index(kind==1?"desktop.fav":"desktop.recent");
    return i>=0&&!ramfiles[i].binary?ramfiles[i].data:"";
}
static int hub_mark(unsigned kind,int id,int remove){
    char list[26];unsigned n=0,seen=0;
    const char *s=hub_set(kind);
    if(!remove){list[n++]='a'+id;seen=1u<<id;}
    while(*s){
        int i=*s++-'a';if(i>=0&&i<25&&i!=id&&!(seen&(1u<<i))){
            list[n++]='a'+i;seen|=1u<<i;
        }
    }
    list[n]=0;return lx_new(kind==1?"desktop.fav":"desktop.recent",list,1);
}
static unsigned hub_order(unsigned *order){
    unsigned n=0,seen=0;
    if(!hub_list){
        for(unsigned i=0;i<25;i++)if(lx_contains(shelf[i].name,hub_find))order[n++]=i;
    }else{
        const char *s=hub_set(hub_list);
        while(*s){int id=*s++-'a';if(id>=0&&id<25&&!(seen&(1u<<id))){order[n++]=id;seen|=1u<<id;}}
    }
    return n;
}
static int hub_personal(const char *s){
    const char *a;
    if((a=take(s,"launcher"))||str_eq(s,"favorites")||str_eq(s,"recent")){
        hub_page=0;panel=LP_APPS;hub_list=*s=='f'?1:*s=='r'?2:0;
        if(!a||lx_len(a)>=sizeof hub_find)a="";
        memcpy(hub_find,a,lx_len(a)+1);
        if(*a||hub_list){
            unsigned order[25],n=hub_order(order);
            for(unsigned j=0;j<n;j++){print(shelf[order[j]].name);putc(' ');}
            if(!n)print("No matches");
            putc('\n');
        }
        return 1;
    }
    if((a=take(s,"favorite"))||(a=take(s,"unfavorite"))){
        for(unsigned j=0;j<25;j++)if(lx_len(a)==lx_len(shelf[j].name)&&lx_contains(shelf[j].name,a)){
            lx_result(hub_mark(1,j,*s=='u'));return 1;
        }
        print("Use favorite NAME or unfavorite NAME\n");return 1;
    }
    if((a=take(s,"notes find"))||(a=take(s,"notes pin"))||(a=take(s,"notes export"))){
        int id=ram_index("notes.txt");if(id<0||ramfiles[id].binary){print("No notes\n");return 1;}
        const char *all=ramfiles[id].data;
        if(s[6]=='e'){lx_result(lx_new(a,all,0));return 1;}
        if(s[6]=='p'){
            int line=readval(&a,8192);
            if(line<=0||*a){print("notes pin LINE\n");return 1;}
            unsigned begin=lx_offset(all,line-1),n=lx_len(all);
            if(begin>=n){print("No such note\n");return 1;}
            unsigned end=begin;while(all[end]&&all[end]!='\n')end++;
            static char updated[MC_DATA];unsigned len=end-begin;
            if(n+!all[end]>=MC_DATA){print("No space\n");return 1;}
            memcpy(updated,all+begin,len);updated[len++]='\n';
            memcpy(updated+len,all,begin);len+=begin;
            if(all[end])end++;
            memcpy(updated+len,all+end,n-end+1);
            lx_result(lx_new("notes.txt",updated,1));panel=NOTES;return 1;
        }
        unsigned row=1;
        while(*all){
            unsigned len=0;while(all[len]&&all[len]!='\n')len++;
            static char part[MC_DATA];memcpy(part,all,len);part[len]=0;
            if(lx_contains(part,a)){print_num(row);print("  ");print(part);putc('\n');}
            all+=len+!!all[len];row++;
        }
        return 1;
    }
    char *clipboard=mc12_shared_clipboard;
    if((a=take(s,"clip copy"))){
        int i=ram_index(a);
        if(i<0||ramfiles[i].binary||ramfiles[i].length>=MC_DATA)print("Choose a text file\n");
        else{memcpy(clipboard,ramfiles[i].data,ramfiles[i].length+1);print("Text copied\n");}
    }else if(str_eq(s,"clip calc")){
        if(!lx_calc_n)print("No calculation\n");
        else{const char *v=lx_answers[(lx_calc_n-1)%12];memcpy(clipboard,v,lx_len(v)+1);print("Result copied\n");}
    }else if(str_eq(s,"clip clear"))memset(clipboard,0,sizeof mc12_shared_clipboard);
    else if(str_eq(s,"clip show")){print(clipboard);putc('\n');}
    else if((a=take(s,"clip save")))lx_result(lx_new(a,clipboard,0));
    else return 0;
    return 1;
}
