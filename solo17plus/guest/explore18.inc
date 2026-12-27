/* Selection, search and a second independently navigable pane. Selections
   contain canonical paths, never stale indexes into the current page. */
enum {FM_BATCH18=64};
struct fm_batch18 {int n;char path[FM_BATCH18][MC_NAME];unsigned char dir[FM_BATCH18];};
struct fm_pane18 {char cwd[MC_NAME],sel[MC_NAME];int page,hex;};
static struct {
    int split,multi,handler,remember;
    struct fm_pane18 other;
    struct fm_batch18 chosen,clip;
    char query[MC_NAME];
    unsigned char found[MC_FILES];
    char found_name[MC_FILES][MC_NAME];
} fm18;
static int fm_marked18(const char *s){
    for(int i=0;i<fm18.chosen.n;i++)if(str_eq(fm18.chosen.path[i],s))return i;
    return -1;
}
static int fm_picked18(const char *s){
    if(!fm18.multi)return *fm17.sel&&fm_same17(s,fm17.sel);
    for(int i=0;i<fm18.chosen.n;i++)if(fm_same17(s,fm18.chosen.path[i]))return 1;
    return 0;
}
static void fm_toggle18(const struct fm_row17 *r){
    if(fm_protect17(r->name)||fm_same17(r->name,"trash")){gui_notify14("Select a user file.",0);return;}
    struct fm_batch18 *b=&fm18.chosen;
    int k=fm_marked18(r->name);
    if(k>=0){b->n--;fm_copy17(b->path[k],b->path[b->n]);b->dir[k]=b->dir[b->n];}
    else if(b->n<FM_BATCH18){fm_copy17(b->path[b->n],r->name);b->dir[b->n++]=r->id<0;}
    else gui_notify14("The selection limit is 64 items.",0);
}
static void fm_clear18(void){fm18.multi=fm18.chosen.n=0;fm18.query[0]=0;}
static void fm_swap18(void){
    struct fm_pane18 t;
    fm_copy17(t.cwd,fm17.cwd);fm_copy17(t.sel,fm17.sel);t.page=fm17.page;t.hex=fm17.hex;
    fm_copy17(fm17.cwd,fm18.other.cwd);fm_copy17(fm17.sel,fm18.other.sel);
    fm17.page=fm18.other.page;fm17.hex=fm18.other.hex;
    fm18.other=t;
}
static unsigned fm_fold18(unsigned c){return c>='A'&&c<='Z'?c+32:c;}
/* KMP spans split streams without allocating a contiguous copy. Run only
   on explicit searches, never while drawing the view. */
static int fm_match18(const char *p,unsigned size,const char *q,const int *fail,int *cursor){
    int i=*cursor;
    for(unsigned k=0;k<size;k++){
        unsigned c=fm_fold18((unsigned char)p[k]);
        while(i&&c!=fm_fold18(q[i]))i=fail[i-1];
        if(c==fm_fold18(q[i]))i++;
        if(!q[i])return 1;
    }
    *cursor=i;return 0;
}
static void fm_search18(const char *q){
    fm_clear18();fm17.sel[0]=0;fm17.page=0;fm_copy17(fm18.query,q);
    if(!*q)return;
    fm_index17();
    int fail[MC_NAME]={0};
    for(int i=1,j=0;q[i];i++){
        while(j&&fm_fold18(q[i])!=fm_fold18(q[j]))j=fail[j-1];
        if(fm_fold18(q[i])==fm_fold18(q[j]))j++;
        fail[i]=j;
    }
    for(int i=0;i<MC_FILES;i++){
        const struct mc_ramfile *r=ramfiles+i;
        fm18.found[i]=0;
        if(!r->used||fm17.owner[i]!=i||fm_protect17(r->name)||fm_same17(r->name,"trash")||
           (*fm17.cwd&&!fm_below17(r->name,fm17.cwd))||str_eq(fm_leaf17(r->name),".lite-dir"))continue;
        fm_copy17(fm18.found_name[i],r->name);
        int cursor=0;
        if(fm_match18(r->name,console_len14(r->name),q,fail,&cursor)){fm18.found[i]=1;continue;}
        cursor=0;
        for(int j=0,id=i;id>=0&&j<1000;j++){
            const struct mc_ramfile *part=ramfiles+id;
            if(fm_match18(part->data,part->length,q,fail,&cursor)){fm18.found[i]=1;break;}
            char path[MC_NAME];
            if(part->length<MC_DATA||!mc_blob_name(path,r->name,j+1))break;
            id=fm_lookup17(path);
        }
    }
}
