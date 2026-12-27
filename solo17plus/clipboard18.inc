/* Only copy on explicit demand. Fold Windows CRLF on the way into an editor.
   Never truncate a key, execute a pasted command, or automatically sync. */
extern OSABI int OpenClipboard(H),CloseClipboard(void),EmptyClipboard(void);
extern OSABI H GetClipboardData(U),SetClipboardData(U,H),GlobalLock(H),GlobalAlloc(U,Q),GlobalFree(H);
extern OSABI Q GlobalSize(H);
extern OSABI int GlobalUnlock(H);
static char pending18[200001];
int vm_paste18(char *out,U cap){
    if(vm_policy19(99)&4)return 0;
    if(cap<2||!OpenClipboard(host_dialog_window17))return 0;
    H h=GetClipboardData(13);const W *p=h?GlobalLock(h):0;
    U n=0;
    if(p){
        Q len=GlobalSize(h)/2;
        for(Q i=0;i<len&&i<400002;i++){
            U c=p[i];
            if(!c){for(U k=0;k<n;k++)out[k]=pending18[k];out[n]=0;goto finish;}
            if(c==13&&cap>512&&i+1<len&&p[i+1]==10)continue;
            if(n>=cap-1||n>=200000||((c<32||c>126)&&!(cap>512&&(c==10||c==9))))break;
            pending18[n++]=(char)c;
        }
        n=0;
finish:
        for(volatile char *q=pending18;q<pending18+(cap<200001?cap:200001);q++)*q=0;
        GlobalUnlock(h);
    }
    CloseClipboard();return (int)n;
}
int vm_copy18(const char *src){
    if(vm_policy19(99)&4)return 0;
    U n=0,extra=0;
    while(n<200001&&src[n]){if(src[n++]=='\n')extra++;}
    if(!n||n>200000)return 0;
    H h=GlobalAlloc(0x42,2ull*(n+extra+1));if(!h)return 0;
    W *p=GlobalLock(h);int ok=0;
    if(p){
        U j=0;
        for(U i=0;i<n;i++){if(src[i]=='\n')p[j++]=13;p[j++]=(B)src[i];}
        p[j]=0;GlobalUnlock(h);
        if(OpenClipboard(host_dialog_window17)){
            ok=EmptyClipboard()&&SetClipboardData(13,h);CloseClipboard();
        }
    }
    if(!ok)GlobalFree(h);
    return ok;
}
