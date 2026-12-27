/* Document offsets are always byte boundaries. Browser textarea positions
   count UTF-16 units. A wide scalar is indivisible in the native editor. */
static unsigned cursor_convert(const char *s,unsigned value,int to_browser){
    unsigned units=0,i=0;
    while(s[i]&&(to_browser?i:units)<value){
        unsigned width=(uint8_t)s[i]>=240?2:1;
        if(!to_browser&&units+width>value)break;
        units+=width;i=char_next(s,i);
    }
    return to_browser?units:i;
}
static void cursor_limit(Document *d,const char *s){
    unsigned n=length(s);
    if(d->pos>n)d->pos=n;
    if(d->anchor>n)d->anchor=n;
    while(d->pos&&((uint8_t)s[d->pos]&192)==128)d->pos--;
    while(d->anchor&&((uint8_t)s[d->anchor]&192)==128)d->anchor--;
}
/* Keep saved baselines independent of project file mutations. An absent base
   differs from an empty saved file. Offsets are one-based to encode null. */
static const char *baseline(Project *p,Document *d){
    return d->base?p->bases+d->base-1:0;
}
static int base_room(Project *p,Document *d,const char *s){
    return !s||length(s)+1<=sizeof p->bases-p->used+(d->base?length(baseline(p,d))+1:0);
}
static int set_base(Project *p,Document *d,const char *s){
    if(!base_room(p,d,s))return 0;
    if(d->base){
        unsigned start=d->base-1,n=length(baseline(p,d))+1;
        for(unsigned i=start+n;i<p->used;i++)p->bases[i-n]=p->bases[i];
        for(unsigned i=0;i<NTABS;i++)if(p->doc[i].base>d->base)p->doc[i].base-=n;
        p->used-=n;d->base=0;
    }
    if(s){
        d->base=p->used+1;copy(p->bases+p->used,s);p->used+=length(s)+1;
    }
    return 1;
}
