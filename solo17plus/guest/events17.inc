struct log17 {char text[94];uint64_t time;int ok;};
static struct log17 activity17[64];
static unsigned log_head17,log_count17;
static int log_page17,request17=-1;
static unsigned shown17;
static void event17(const char *s,int good){
    if(!s||!*s)return;
    struct log17 *e=&activity17[log_head17];
    unsigned i=0;while(s[i]&&i<sizeof e->text-1){e->text[i]=s[i];i++;}
    e->text[i]=0;e->time=timer_ticks/100;e->ok=good;
    log_head17=(log_head17+1)%64;
    if(log_count17<64)log_count17++;
    log_page17=0;
}
static struct log17 *log_at17(unsigned n){return &activity17[(log_head17+63-n)%64];}
