/* Bounded text matching the compact JSON written by Python. Keep escaped
   string interiors intact, including UTF-16 escapes. Validate native saves
   before permitting those strings to enter a new signed document. */
static int journal_text(const char *p,unsigned cap){
    for(unsigned i=0;i<cap;i++){
        unsigned c=(unsigned char)p[i];
        if(!c)return 1;
        if(c<32||c>126||c=='"')return 0;
        if(c=='\\'){
            if(++i==cap)return 0;
            c=p[i];
            if(c=='u'){
                for(int k=0;k<4;k++){
                    if(++i==cap)return 0;
                    c=p[i];
                    if(!(RANGE(c,'0','9')||RANGE(c,'A','F')||RANGE(c,'a','f')))return 0;
                }
            }else if(c!='\\'&&c!='"'&&c!='/'&&c!='b'&&c!='f'&&c!='n'&&c!='r'&&c!='t')return 0;
        }
    }
    return 0;
}
#define LOG_TEXT(s) journal_text(s,sizeof (s))
static int journal_ok(const World *m){
    const Journal *log=&m->log;
    for(unsigned i=0;i<60;i++)if(!LOG_TEXT(log->entry[i].text))return 0;
    for(unsigned i=0;i<24;i++)if(!LOG_TEXT(log->qhistory[i]))return 0;
    for(unsigned i=0;i<30;i++){
        const Finding *f=log->finding+i;
        if(!LOG_TEXT(f->title)||!LOG_TEXT(f->severity)||!LOG_TEXT(f->advice))return 0;
    }
    for(unsigned i=0;i<120;i++){
        const Observation *r=log->detail+i;
        if(!RANGE(r->norm,0,1e10)||r->dim>10||r->missing>3)return 0;
    }
    for(unsigned i=0;i<40;i++){
        const Timing *r=log->timing+i;
        if(r->external>1||r->has_wall>1||r->equivalent>1||!RANGE(r->ms[0],0,1e9)||
           !RANGE(r->ms[1],0,1e9)||!RANGE(r->wall,0,1e9))return 0;
    }
    return 1;
}
static void journal_print(const char *p){
    while(*p){
        if(*p=='\\'){
            p++;
            if(*p=='u'){
                if(p[1]=='0'&&p[2]=='0'&&p[3]=='b'&&p[4]=='7')putc('*');
                else if(p[1]=='2'&&p[2]=='1'&&p[3]=='9'&&p[4]=='2')print("->");
                else if(p[1]=='2'&&p[2]=='7'&&p[3]=='e'&&p[4]=='9')putc('>');
                else{putc('\\');for(unsigned i=0;i<5;i++)putc(p[i]);}
                p+=5;continue;
            }
            if(*p=='n'||*p=='t'||*p=='r'||*p=='f'||*p=='b'){p++;putc(' ');continue;}
        }
        putc(*p++);
    }
}
static void log_copy(char *out,unsigned cap,const char *src){
    while(cap>1&&*src){*out++=*src++;cap--;}
    *out=0;
}
typedef struct {char *p;unsigned cap;} LogLine;
static void log_char(LogLine *l,char c){
    if(l->cap>1){*l->p++=c;*l->p=0;l->cap--;}
}
static void log_word(LogLine *l,const char *s){while(*s)log_char(l,*s++);}
static void log_uint(LogLine *l,unsigned v){
    char raw[12];unsigned count=0;
    do{raw[count++]='0'+v%10;v/=10;}while(v);
    while(count)log_char(l,raw[--count]);
}
static LogLine event_begin(const char *label){
    JournalEntry *e=&w->log.entry[w->log.events++%60];e->tick=w->tick;
    LogLine l={e->text,sizeof e->text};*l.p=0;log_word(&l,label);return l;
}
static LogLine quantum_begin(void){
    char *s=w->log.qhistory[w->log.qcount++%24];*s=0;
    return (LogLine){s,sizeof w->log.qhistory[0]};
}
static void quantum_record(Gate g){
    LogLine l=quantum_begin();
    for(const char *p=gates[g.op];*p;p++)log_char(&l,*p-32);
    log_word(&l," q");log_uint(&l,g.a);
    if(g.op>=10){log_word(&l,"\\u2192q");log_uint(&l,g.b);}
    else if(g.op>=6){
        double angle=g.angle;log_word(&l," (");
        if(angle<0){log_char(&l,'-');angle=-angle;}
        uint64_t scaled=angle*1e6+.5;
        log_uint(&l,scaled/1000000u);unsigned rest=scaled%1000000u;
        if(rest)log_char(&l,'.');
        for(unsigned i=100000;i&&rest;i/=10){log_char(&l,'0'+rest/i);rest%=i;}
        log_word(&l," rad)");
    }
}
static void quantum_outcome(unsigned shots,unsigned id){
    LogLine l=quantum_begin();
    if(!shots)log_word(&l,"MEASURE ");
    else{
        log_uint(&l,shots);log_word(&l," shots \\u00b7 |");id=0;
        for(unsigned i=1;i<(1u<<w->bits);i++)if(w->extra.hits[i]>w->extra.hits[id])id=i;
    }
    for(int k=w->bits-1;k>=0;k--)log_char(&l,'0'+((id>>k)&1));
    if(shots){log_word(&l,"\\u27e9 ");log_uint(&l,w->extra.hits[id]);log_word(&l," times");}
}
static void record_life(unsigned births,unsigned deaths){
    if(!(w->tick%60)){
        CrossEvent *cross=&w->log.telemetry[w->log.cross++%30];
        *cross=(CrossEvent){w->tick,w->living,w->nb};
    }
    if(births!=w->births||deaths!=w->deaths){
        LogLine l=event_begin("Population ");log_uint(&l,w->living);
        log_word(&l," \\u00b7 +");log_uint(&l,w->births-births);
        log_word(&l," born \\u00b7 ");log_uint(&l,w->deaths-deaths);log_word(&l," died");
    }
}
static void show_events(int which){
    unsigned count=which==2?w->log.qcount:which?w->log.cross:w->log.events;
    unsigned cap=which==2?24:which?30:60;
    if(!count)print("No events yet.\n");
    for(unsigned i=min(count,cap);i;i--){
        unsigned k=(count-i)%cap;
        if(which==2)journal_print(w->log.qhistory[k]);
        else if(which){
            const CrossEvent *e=w->log.telemetry+k;
            num("Tick ",e->tick);num("  Life ",e->living);num("  Bonds ",e->links);
        }else{
            num("Tick ",w->log.entry[k].tick);print("  ");journal_print(w->log.entry[k].text);
        }
        nl();
    }
}
static void finding_record(unsigned index,unsigned id){
    static const char *const titles[]={"Population extinction","All bonds lost","Unusual bond count",
        "Population near capacity","Population decline","Elevated collision activity",
        "Quantum normalization drift","Center of mass shifted"};
    Finding *f=w->log.finding+index;
    const char *level=id==0?"critical":id==3||id==5?"info":"warning";
    log_copy(f->title,sizeof f->title,titles[id]);log_copy(f->severity,sizeof f->severity,level);
    log_copy(f->advice,sizeof f->advice,findings[id]);
    if(id!=3&&id!=5)w->log.warnings++;
}
