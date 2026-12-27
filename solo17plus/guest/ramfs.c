#include "kernel.h"
#include "exec.h"

struct mc_ramfile ramfiles[MC_FILES];
static unsigned soft_quota18=MC_FILES;
unsigned quota18(void){return soft_quota18;}
void quota_set18(unsigned n){if(n>=512&&n<=MC_FILES)soft_quota18=n;}
const char *desktop_apps[]={"monitor","files","memory","graphics","jobs"};

int str_eq(const char *a,const char *b) {
    while (*a && *a==*b) { ++a; ++b; }
    return *a==*b;
}
int ram_index(const char *name) {
    for (unsigned i=0; i<MC_FILES; ++i)
        if (ramfiles[i].used && str_eq(ramfiles[i].name,name)) return (int)i;
    return -1;
}
int ram_path(const char *s) {
    unsigned n=0,part=0;
    while (*s) {
        char c=*s++;
        if (++n>=MC_NAME) return 0;
        if (c=='/') { if (!part) return 0; part=0; }
        else {
            if (!((c>='a'&&c<='z')||(c>='0'&&c<='9')||c=='_'||c=='-'||c=='.')) return 0;
            part++;
        }
    }
    return part!=0;
}
static unsigned length(const char *s) {
    unsigned n=0;
    while (s[n]) ++n;
    return n;
}
static void describe(const struct mc_ramfile *f) {
    print(f->name); print(f->binary ? "  RAW  " : "  TEXT  ");
    print_num(f->length); print(" BYTES\n");
}
void ram_list(void) {
    print("RAM FILES:\n");
    for (unsigned i=0; i<MC_FILES; ++i) if (ramfiles[i].used) describe(&ramfiles[i]);
}
void ram_size(const char *name) {
    int i=ram_index(name);
    if (i<0) print("NOT FOUND\n");
    else describe(&ramfiles[i]);
}
static struct mc_ramfile *create(const char *name) {
    if (!ram_path(name)) { print("INVALID NAME\n"); return 0; }
    if(soft_quota18<MC_FILES){
        unsigned used=0;for(unsigned i=0;i<MC_FILES;i++)used+=!!ramfiles[i].used;
        if(used>=soft_quota18){print("File budget reached. Change in F11.\n");return 0;}
    }
    if (ram_index(name)>=0) { print("FILE EXISTS\n"); return 0; }
    for (unsigned i=0; i<MC_FILES; ++i) if (!ramfiles[i].used) {
        struct mc_ramfile *f=&ramfiles[i];
        for (unsigned j=0; j<sizeof *f; ++j) ((uint8_t*)f)[j]=0;
        for (unsigned j=0; name[j]; ++j) f->name[j]=name[j];
        f->used=1;
        return f;
    }
    print("RAM FS FULL\n");
    return 0;
}
void ram_touch(const char *name) {
    if (create(name)) print("CREATED\n");
}
void ram_cat(const char *name) {
    int i=ram_index(name);
    if (i<0) { print("NOT FOUND\n"); return; }
    if (ramfiles[i].binary) {
        describe(&ramfiles[i]);
        print("USE STUDIO VIEW "); print(name); print("\n");
        return;
    }
    print(ramfiles[i].data); print("\n");
}
static const char *split(const char *s, char name[MC_NAME]) {
    unsigned n=0;
    while (*s && *s!=' ') {
        if (n==MC_NAME-1) return 0;
        name[n++]=*s++;
    }
    name[n]=0;
    return n && *s ? s+1 : 0;
}
static void text_edit(const char *args,int append) {
    char name[MC_NAME];
    const char *v=split(args,name);
    if (!v) { print("EXPECTED NAME AND TEXT\n"); return; }
    int i=ram_index(name);
    if (i<0) { print("NOT FOUND (TOUCH FIRST)\n"); return; }
    struct mc_ramfile *f=&ramfiles[i];
    if (f->binary) { print("RAW FILE - USE IMPORT +NAME HEX TO APPEND\n"); return; }
    unsigned offset=append?f->length:0, n=length(v);
    if (n>=MC_DATA-offset) { print("FILE FULL\n"); return; }
    for (unsigned j=0; j<=n; ++j) f->data[offset+j]=v[j];
    f->length=offset+n;
    print(append?"APPENDED\n":"WRITTEN\n");
}
void ram_append(const char *args) { text_edit(args,1); }
void ram_write(const char *args) { text_edit(args,0); }

int ram_binary(const char *name, const uint8_t *data, unsigned n) {
    if (n>MC_DATA || (n && !data)) { print("INVALID RAW SIZE\n"); return 0; }
    struct mc_ramfile *f=create(name);
    if (!f) return 0;
    for (unsigned j=0; j<n; ++j) f->data[j]=(char)data[j];
    f->binary=1;
    f->length=n;
    return 1;
}

/* A null output validates the whole line before any edit is made. */
static int decode(const char *s,unsigned n,uint8_t *out,unsigned cap) {
    int hi=-1;
    unsigned j=0;
    for (unsigned i=0; i<n; ++i) {
        char c=s[i];
        if (c==' ' || c=='\t' || c=='\n' || c=='\r') continue;
        int d=hex17(c);
        if (d<0) return -1;
        if (hi<0) hi=d;
        else {
            if (j==cap) return -1;
            if (out) out[j]=(uint8_t)(hi*16+d);
            ++j; hi=-1;
        }
    }
    return hi<0 ? (int)j : -1;
}
int ram_bytes(const char *name,uint8_t *out,unsigned capacity) {
    int i=ram_index(name);
    if (i<0 || !out) return -1;
    const struct mc_ramfile *f=&ramfiles[i];
    if (!f->binary) return decode(f->data,f->length,out,capacity);
    if (f->length>capacity) return -1;
    for (unsigned j=0; j<f->length; ++j) out[j]=(uint8_t)f->data[j];
    return (int)f->length;
}
void ram_import(const char *args) {
    int append=(*args=='+');
    char name[MC_NAME];
    const char *hex=split(args+append,name);
    if (!hex) { print("IMPORT NAME HEX   OR   IMPORT +NAME HEX\n"); return; }
    struct mc_ramfile *f=0;
    if (append) {
        int i=ram_index(name);
        if (i<0 || !ramfiles[i].binary) { print("EXPECTED EXISTING RAW FILE\n"); return; }
        f=&ramfiles[i];
    }
    unsigned offset=f?f->length:0, n=length(hex);
    int bytes=decode(hex,n,0,MC_DATA-offset);
    if (bytes<=0) { print("INVALID HEX OR FILE FULL\n"); return; }
    if (!f) f=create(name);
    if (!f) return;
    decode(hex,n,(uint8_t*)f->data+offset,MC_DATA-offset);
    f->binary=1;
    f->length=offset+(unsigned)bytes;
    describe(f);
}
