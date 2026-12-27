/* Decode Lite's portable data:image representation in place. The destination
   advances by three bytes for every four consumed after the MIME header. */
static int picture_source(const char *name){
    int n=mc_blob_read(name,pic.file,sizeof pic.file);
    if(n<12||pic_be(pic.file)!=0x64617461)return n;
    const char *const forms[]={"data:image/png;base64,","data:image/jpeg;base64,","data:image/jpg;base64,",
                               "data:image/webp;base64,","data:image/gif;base64,"};
    int start=0;
    for(int f=0;f<5;f++){
        int j=0;const char *s=forms[f];
        while(j<n&&s[j]){
            int ch=pic.file[j];if(ch>='A'&&ch<='Z')ch+=32;
            if(ch!=s[j])break;
            j++;
        }
        if(!s[j]){start=j;break;}
    }
    if(!start||start==n||(n-start)%4)return -1;
    int out=0;
    for(int i=start;i<n;i+=4){
        unsigned word=0,pad=0;
        for(int j=0;j<4;j++){
            unsigned ch=pic.file[i+j];
            if(ch=='='&&j>=2&&i+4==n){pad++;word<<=6;continue;}
            int v=ch>='A'&&ch<='Z'?ch-'A':ch>='a'&&ch<='z'?ch-'a'+26:
                  ch>='0'&&ch<='9'?ch-'0'+52:ch=='+'?62:ch=='/'?63:64;
            if(v==64||pad)return -1;
            word=(word<<6)|v;
        }
        if((pad==1&&(word&255))||(pad==2&&(word&65535)))return -1;
        pic.file[out++]=word>>16;
        if(pad<2)pic.file[out++]=word>>8;
        if(!pad)pic.file[out++]=word;
    }
    return out;
}
