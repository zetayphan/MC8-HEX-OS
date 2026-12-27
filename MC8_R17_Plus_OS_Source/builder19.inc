/* The package wizard publishes data to the offline catalog. Installing,
   granting capabilities and running the package remain separate actions. */
static struct mca18 recipe19;
static void build_open19(struct mca18 *from){
    if(from){
        recipe19=*from;
        if(recipe19.version<999999)recipe19.version++;
    }else{
        recipe19=(struct mca18){.version=1,.kind=MCA_SCALE,.a=2,.b=1,.reports=4,.samples=51};
        mca_copy18(recipe19.name,"My converter");mca_copy18(recipe19.id,"converter");
    }
    if(!*recipe19.left)mca_copy18(recipe19.left,"Input");
    if(!*recipe19.right)mca_copy18(recipe19.right,"Output");
    shelf18.building=1;
}
static const char *builder_field19(unsigned key,const char *s){
    struct mca18 *a=&recipe19;
    int v;
    if(!shelf18.building)return "Open the builder first.";
    for(int i=0;s[i];i++)if(s[i]=='|')return "The vertical bar is reserved.";
    if(key==192){
        if(!studio_slug19(s))return "Use lowercase letters, numbers, underscores and dashes.";
        mca_copy18(a->id,s);
    }else if(key==193)mca_copy18(a->name,s);
    else if(key==197)mca_copy18(a->left,s);
    else if(key==198)mca_copy18(a->right,s);
    else if(key==199){
        if(!mca_num18(s,999999,&v)||v<1)return "Enter a version from 1 to 999999.";
        a->version=v;
    }else if(key>=194&&key<=196){
        if(!mca_num18(s,9999,&v))return "Choose a whole number from -9999 to 9999.";
        if(key==195&&a->kind==MCA_SCALE&&!v)return "A divisor cannot be zero.";
        if(key==194)a->a=v;else if(key==195)a->b=v;else a->c=v;
    }
    return 0;
}
static int build_line19(char *out){
    const char *types[]={"scale","curve","scope","usage","diff"};
    struct mca18 *a=&recipe19;
    int writes=!!a->reports;
    const char *caps=a->kind==MCA_USAGE?(writes?"storage+report":"storage"):
        a->kind==MCA_DIFF||a->kind==MCA_SCOPE?(writes?"m14+report":"m14"):writes?"report":"none";
    char ver[12],values[5][16];
    quick_num16(ver,a->version);
    int nums[]={a->a,a->b,a->c,a->reports,a->samples};
    for(int j=0;j<5;j++)mca_signed18(values[j],nums[j],0);
    const char *fields[]={"MCA2",a->id,ver,a->name,types[a->kind],caps,a->left,a->right,
        values[0],values[1],values[2],values[3],values[4]};
    int n=0;
    for(int i=0;i<13;i++){
        if(i>=6&&i<=10&&a->kind>=MCA_SCOPE)continue;
        int len=console_len14(fields[i]);
        if(n+!!i+len>240)return 0;
        if(i)out[n++]='|';
        mca_copy18(out+n,fields[i]);n+=len;
    }
    return n;
}
static void build_save19(void){
    char out[241],stem[64]="packages/",path[MC_NAME];struct mca18 parsed;
    int len=build_line19(out);
    if(!len||!mca_parse18(&parsed,out,len)){gui_notify14("Check fields and try again.",0);return;}
    int n=9;
    mca_copy18(stem+n,parsed.id);n+=console_len14(parsed.id);
    stem[n++]='-';stem[n++]='v';n+=quick_num16(stem+n,parsed.version);stem[n++]='-';stem[n]=0;
    int saved=wb_new18(stem,".mca",out,path);
    if(saved<0){gui_notify14("Cannot create file. Check free space.",0);return;}
    static int catalog[MC_FILES+sizeof bundled18/sizeof *bundled18];
    shelf18.building=0;mca_select18(0,0);
    int total=mca_count18(catalog);
    for(int i=0;i<total;i++)if(catalog[i]==saved){mca_select18(0,i);break;}
    gui_notify14("Package created. Review permissions before installation.",1);
}
static void builder19(int x,int y,int w,int h,int px,int py){
    struct mca18 *a=&recipe19;
    int draw=px<0;
    if(draw){
        text(x,y+6,"App builder",2,MINT);
        gui_text14(x+164,y+8,"MCA2   /   Offline",MUTE,SC_BG);
        gui_button14(x+w-117,y,117,30,"Cancel",PAPER,SC_ALT);
    }else if(hit18(px,py,w-117,0,117,30)){shelf18.building=0;return;}
    const char *views[]={"Convert","Curve","M14 scope","Disk usage","M14 delta"};
    const char *hints[]={"Output = Input x A / B + C","Output = A x Input squared + B x Input + C",
        "M14 signal history. Requires channel access.","Reads aggregate guest storage usage.",
        "Selected M14 channel minus its next neighbor. Requires channel access."};
    for(int j=0;j<5;j++){
        int l=j*w/5,wide=w/5-5;
        if(draw)gui_button14(x+l,y+40,wide,30,views[j],j==a->kind?BASE:PAPER,j==a->kind?MINT:SC_ALT);
        else if(hit18(px,py,l,40,wide,30)){a->kind=j;if(j==MCA_SCALE&&!a->b)a->b=1;return;}
    }
    int rh=(h-173)/4;
    char av[12],bv[12],cv[12],version[12],report[12],sample[12];
    mca_signed18(av,a->a,0);mca_signed18(bv,a->b,0);mca_signed18(cv,a->c,0);
    quick_num16(version,a->version);quick_num16(report,a->reports);quick_num16(sample,a->samples);
    const char *values[]={a->id,a->name,av,bv,cv,a->left,a->right,version,report,sample};
    const char *labels[]={"Package ID","Title","A","B","C","Input label","Output label","Version",
        "Reports per launch","Plot samples"};
    const unsigned limits[]={24,26,5,5,5,16,16,6};
    const int row[]={0,0,2,2,2,1,1,0,3,3},col[]={0,1,0,1,2,0,1,2,0,1};
    if(draw){
        gui_text14(x+6,y+82,hints[a->kind],ICE,SC_BG);
        if(a->kind>=MCA_SCOPE){
            rect(x,y+104+rh,w-5,2*rh-5,SC_CARD);
            gui_text14(x+16,y+111+rh,"View reads data from an MC-8 service.",MINT,SC_CARD);
            gui_text14(x+16,y+137+rh,"Select Allow in App Center to grant that service after creation.",PAPER,SC_CARD);
            gui_text14(x+16,y+163+rh,"Setting reports to zero removes the write request.",MUTE,SC_CARD);
        }
    }
    for(int i=0;i<10;i++){
        if(a->kind>=MCA_SCOPE&&i>=2&&i<=6)continue;
        int cells=row[i]==1||row[i]==3?2:3;
        int t=104+rh*row[i],l=col[i]*w/cells,wide=w/cells-5;
        if(draw){
            rect(x+l,y+t,wide,rh-5,SC_CARD);
            gui_text14(x+l+12,y+t+5,labels[i],MUTE,SC_CARD);
            quick_clip16(x+l+12,y+t+rh-25,values[i],(wide-26)/8,i<8?PAPER:MINT,SC_CARD);
            if(i>=8)gui_text14(x+l+wide-74,y+t+rh-25,"Cycle >",MUTE,SC_CARD);
        }else if(hit18(px,py,l,t,wide,rh-5)){
            if(i==8)a->reports=a->reports==0?1:a->reports<4?4:a->reports<16?16:0;
            else if(i==9)a->samples=a->samples<31?31:a->samples<51?51:a->samples<101?101:11;
            else studio_prompt19(i+192,labels[i],i==0?"Use lowercase letters, digits, underscores or dashes.":
                i>=2&&i<=4?"Enter a whole number from -9999 to 9999.":i==7?"Higher versions can update an existing app.":
                "Enter a label without vertical bars.",i>=2&&i<=4?"1":"Enter a new value",limits[i]);
            return;
        }
    }
    if(draw){
        char line[241];if(build_line19(line))quick_clip16(x+4,y+h-60,line,(w-14)/8,ICE,SC_BG);
        gui_text14(x,y+h-24,"Click a field to change it. Save disk to keep changes.",MUTE,SC_BG);
        gui_button14(x+w-185,y+h-34,185,34,"Create package",BASE,MINT);
    }else if(hit18(px,py,w-185,h-34,185,34))build_save19();
}
