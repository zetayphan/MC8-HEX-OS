/* Immutable, bounded collection operations for HexLang. Numeric lists and
   matrices use compact double arenas. Other sequences store Value references.
   Charge each visited edge to bound comparisons with repeated shared lists. */
static int nx_sequence(Value v){return v.type==SERIES||v.type==MIXED||v.type==MATRIX;}
static unsigned nx_extent(Value v){return v.type==MATRIX?v.rows:v.size;}
static Value nx_at(Value v,unsigned i){
    if(v.type==SERIES)return num(data(v)[i]);
    if(v.type==MATRIX)return (Value){.type=SERIES,.start=v.start+i*v.cols,.size=v.cols};
    return nx.items[v.start+i];
}
static int nx_key_same(Value a,Value b){
    if(a.type==TEXT&&b.type==TEXT)return charge(1+(a.size<b.size?a.size:b.size))&&str_eq(strval(a),strval(b));
    return (a.type==BOOL||a.type==NUMBER)&&(b.type==BOOL||b.type==NUMBER)&&a.x==b.x;
}
static int nx_dict_index(Value dict,Value key){
    if(!charge(dict.size))return -1;
    for(unsigned j=0;j<dict.size&&!nx.err;j++){
        unsigned index=dict.start+2*j;
        if(nx_key_same(nx.items[index],key))return index+1;
    }
    return -1;
}
static int nx_compare(Value a,Value b,int ordered,unsigned depth){
    if(nx.err)return 1;
    if(depth>24){fail("Comparison nesting limit");return 1;}
    if((a.type==BOOL||a.type==NUMBER)&&(b.type==BOOL||b.type==NUMBER))return (a.x>b.x)-(a.x<b.x);
    if(a.type==TEXT&&b.type==TEXT){
        if(!charge(1+(a.size<b.size?a.size:b.size)))return 1;
        return nx_order(strval(a),strval(b));
    }
    if(nx_sequence(a)&&nx_sequence(b)){
        unsigned m=nx_extent(a),n=nx_extent(b);
        if(!ordered&&m!=n)return 1;
        if(!charge(1+(m<n?m:n)))return 1;
        for(unsigned i=0;i<m&&i<n;i++){
            int cmp=nx_compare(nx_at(a,i),nx_at(b,i),ordered,depth+1);
            if(cmp)return cmp;
        }
        return (m>n)-(m<n);
    }
    if(!ordered&&a.type==DICT&&b.type==DICT&&a.size==b.size){
        for(unsigned i=0;i<a.size;i++){
            int j=nx_dict_index(b,nx.items[a.start+i*2]);
            if(j<0||nx_compare(nx.items[a.start+i*2+1],nx.items[j],0,depth+1))return 1;
        }
        return 0;
    }
    if(a.type==NX_NONE&&b.type==NX_NONE&&!ordered)return 0;
    if(a.type==b.type&&(a.type==OBJECT||a.type==SUPER)&&a.start==b.start)return 0;
    if(ordered)fail("Values cannot be ordered");
    return 1;
}
static Value mixed_join(Value a,Value b,unsigned count,int repeat){
    unsigned m=nx_extent(a),n=repeat?m*count:m+nx_extent(b);
    if(n>LEN(nx.items)-nx.nitems)return bad("Container arena full");
    Value result={.type=MIXED,.start=nx.nitems,.size=n};
    for(unsigned i=0;i<n;i++)nx.items[nx.nitems++]=repeat?nx_at(a,i%m):i<m?nx_at(a,i):nx_at(b,i-m);
    return result;
}
/* The result of text + collection must contain the actual list rendering,
   independent of inspector/console clipping. Build directly in the arena. */
static void nx_append(const char *s,unsigned n){
    if(nx.err)return;
    if(n>=LEN(nx.strings)-nx.nstr||!charge(n)){fail("Text arena full");return;}
    memcpy(nx.strings+nx.nstr,s,n);nx.nstr+=n;
}
static void nx_format(Value v,unsigned depth){
    if(nx.err)return;
    if(depth>24){fail("Format nesting limit");return;}
    if(nx_sequence(v)||v.type==DICT){
        int dict=v.type==DICT;
        nx_append(dict?"{":"[",1);
        for(unsigned i=0;i<nx_extent(v)&&!nx.err;i++){
            if(i)nx_append(", ",2);
            if(dict){
                nx_format(nx.items[v.start+i*2],depth+1);nx_append(": ",2);
                nx_format(nx.items[v.start+i*2+1],depth+1);
            }else nx_format(nx_at(v,i),depth+1);
        }
        nx_append(dict?"}":"]",1);
    }else if(depth&&v.type==TEXT){
        const char *s=strval(v);char quote=39;
        for(unsigned i=0;i<v.size;i++){
            if(s[i]=='"'){quote=39;break;}
            if(s[i]==39)quote='"';
        }
        nx_append(&quote,1);
        for(unsigned i=0;i<v.size&&!nx.err;i++){
            char ch=s[i];
            if(ch==quote||ch==92)nx_append("\\",1);
            if(ch=='\n'||ch=='\r'||ch=='\t'){
                nx_append("\\",1);ch=ch=='\n'?'n':ch=='\r'?'r':'t';
            }
            nx_append(&ch,1);
        }
        nx_append(&quote,1);
    }else{
        char buf[40];const char *s=repr(v,buf);nx_append(s,length(s));
    }
}
static Value nx_join_text(Value a,Value b){
    unsigned begin=nx.nstr;
    nx_format(a,0);nx_format(b,0);
    if(nx.err||nx.nstr>=LEN(nx.strings)){nx.nstr=begin;return bad("Text arena full");}
    nx.strings[nx.nstr++]=0;
    return (Value){.start=begin,.size=nx.nstr-begin-1,.type=TEXT};
}
