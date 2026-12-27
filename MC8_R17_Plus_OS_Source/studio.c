/*
 * MC-8 Hex Studio 6.2 native service. The reference algorithm and serialization
 * are in reference/hex/hex.c. Only the final public field, its speculation
 * digest and the per-tick change counts survive a run. No entropy source is
 * assumed. Seeds are for repeatable experiments and should be public.
 */
#include "studio.h"
#include "kernel.h"
#include "exec.h"

typedef uint8_t byte;
typedef uint32_t word;
enum { CELLS = 256, DIMENSIONS = 16, STEPS = 64 };

static unsigned length(const char *s) {
    unsigned i = 0;
    while (s[i]) i++;
    return i;
}

static void copy(void *dest, const void *src, unsigned n) {
    byte *d = dest;
    const byte *s = src;
    while (n--) *d++ = *s++;
}

static void erase(void *p, unsigned n) {
    volatile byte *b = p;
    while (n--) *b++ = 0;
}

/* The sizes, steps and cell indexes in this service all fit in 32 bits. */
static void be64(byte *p, word x) {
    for (unsigned i = 8; i; x >>= 8) p[--i] = (byte)x;
}

static word ror(word x, unsigned n) { return (x >> n) | (x << (32-n)); }

/* SHA-256 compression, standard constants and big-endian words. */
static void block(word *s, const byte *m) {
    static const word k[64] = {
        0x428a2f98,0x71374491,0xb5c0fbcf,0xe9b5dba5,0x3956c25b,0x59f111f1,0x923f82a4,0xab1c5ed5,
        0xd807aa98,0x12835b01,0x243185be,0x550c7dc3,0x72be5d74,0x80deb1fe,0x9bdc06a7,0xc19bf174,
        0xe49b69c1,0xefbe4786,0x0fc19dc6,0x240ca1cc,0x2de92c6f,0x4a7484aa,0x5cb0a9dc,0x76f988da,
        0x983e5152,0xa831c66d,0xb00327c8,0xbf597fc7,0xc6e00bf3,0xd5a79147,0x06ca6351,0x14292967,
        0x27b70a85,0x2e1b2138,0x4d2c6dfc,0x53380d13,0x650a7354,0x766a0abb,0x81c2c92e,0x92722c85,
        0xa2bfe8a1,0xa81a664b,0xc24b8b70,0xc76c51a3,0xd192e819,0xd6990624,0xf40e3585,0x106aa070,
        0x19a4c116,0x1e376c08,0x2748774c,0x34b0bcb5,0x391c0cb3,0x4ed8aa4a,0x5b9cca4f,0x682e6ff3,
        0x748f82ee,0x78a5636f,0x84c87814,0x8cc70208,0x90befffa,0xa4506ceb,0xbef9a3f7,0xc67178f2
    };
    word w[64], a=s[0], b=s[1], c=s[2], d=s[3], e=s[4], f=s[5], g=s[6], h=s[7];
    for (unsigned i=0; i<64; i++) {
        if (i < 16) {
            w[i] = (word)m[0]<<24 | (word)m[1]<<16 | (word)m[2]<<8 | m[3];
            m += 4;
        } else {
            word x=w[i-15], y=w[i-2];
            w[i] = w[i-16] + (ror(x,7)^ror(x,18)^(x>>3))
                 + w[i-7] + (ror(y,17)^ror(y,19)^(y>>10));
        }
        word t = h + (ror(e,6)^ror(e,11)^ror(e,25)) + ((e&f)^(~e&g)) + k[i] + w[i];
        word u = (ror(a,2)^ror(a,13)^ror(a,22)) + ((a&b)^(a&c)^(b&c));
        h=g; g=f; f=e; e=d+t; d=c; c=b; b=a; a=t+u;
    }
    s[0]+=a; s[1]+=b; s[2]+=c; s[3]+=d;
    s[4]+=e; s[5]+=f; s[6]+=g; s[7]+=h;
}

/* Hash with an optional one-block prefix for HMAC. */
static void sha(const byte *prefix, const byte *m, unsigned n, byte *out) {
    word s[8] = {0x6a09e667,0xbb67ae85,0x3c6ef372,0xa54ff53a,
                 0x510e527f,0x9b05688c,0x1f83d9ab,0x5be0cd19};
    byte tail[64];
    word bits = 8*(n + (prefix ? 64 : 0));
    if (prefix) block(s, prefix);
    for (; n>=64; n-=64, m+=64) block(s, m);
    copy(tail, m, n);
    tail[n++] = 0x80;
    while (n < 64) tail[n++] = 0;
    if ((bits & 511u) >= 448u) {
        block(s, tail);
        erase(tail, 64);
    }
    be64(tail+56, bits);
    block(s, tail);
    for (unsigned i=0; i<32; ++i) out[i] = (byte)(s[i/4] >> (24-8*(i%4)));
}

static void mac(const byte *key, const byte *m, unsigned n, byte *out) {
    byte pad[64];
    for (unsigned i=0; i<64; i++) pad[i]=(i<32 ? key[i] : 0) ^ 0x36;
    sha(pad, m, n, out);
    for (unsigned i=0; i<64; i++) pad[i]^=0x36 ^ 0x5c;
    sha(pad, out, 32, out);
    erase(pad, sizeof pad);
}

/* One synchronous caller at a time. Decoded input may borrow state[0] until
 * the context digest has been taken, before any cell is initialized. */
static byte state[2][CELLS*32];
_Static_assert(sizeof state[0] >= MC_DATA/2, "hex file scratch space");
static unsigned evolve(const char *shape, unsigned steps, const char *seed,
                       const byte *data, unsigned size, int principle,
                       byte *pub, byte *spec, unsigned *changed) {
    unsigned dims[DIMENSIONS], nd=0, n=1, z=2, slen=length(seed);
    byte ctx[128], msg[55+DIMENSIONS*64+32], key[32], keys[3][32], pr[32], digest[32];
    if (!slen || slen>256 || !steps || steps>STEPS) return 0;
    ctx[0]='['; ctx[1]='[';
    for (;;) {
        if (nd==DIMENSIONS || *shape<'1' || *shape>'9') return 0;
        unsigned d=0;
        while (*shape>='0' && *shape<='9') {
            d=10*d + (*shape-'0');
            if (d>CELLS/n) return 0;
            ctx[z++]=*shape++;
        }
        dims[nd++]=d;
        n*=d;
        if (!*shape) break;
        if (*shape!='x' && *shape!='X') return 0;
        shape++;
        ctx[z++]=',';
    }
    /* Context is compact JSON, its NUL terminator, and SHA256(input). */
    const char *suffix = principle ? "],true]" : "],false]";
    copy(ctx+z, suffix, length(suffix)+1);
    z+=length(suffix)+1;
    sha(0, data, size, ctx+z);
    z+=32;
    copy(msg, "hex-studio-v7-seed", 19);
    copy(msg+19, seed, slen);
    sha(0, msg, 19+slen, key);
    static const char *const labels[3]={"state", "output", "speculation"};
    for (unsigned i=0; i<3; i++) {
        unsigned l=length(labels[i])+1;
        copy(msg, labels[i], l);
        copy(msg+l, ctx, z);
        mac(key, msg, l+z, keys[i]);
    }

    byte *a=state[0], *b=state[1];
    copy(msg,"init",5);
    for (unsigned i=0; i<n; ++i) {
        be64(msg+5, i);
        mac(keys[0], msg, 13, a+32*i);
    }
    for (unsigned t=1; t<=steps; ++t) {
        if (principle) {
            copy(msg,"principle",10);
            be64(msg+10, t);
            mac(keys[0], msg, 18, pr);
        }
        changed[t-1]=0;
        copy(msg,"evolve",7);
        be64(msg+7, t);
        for (unsigned i=0; i<n; ++i) {
            be64(msg+15, i);
            copy(msg+23, a+32*i, 32);
            unsigned pos=55, stride=1;
            for (unsigned j=0; j<nd; ++j) {
                unsigned extent=dims[j], c=(i/stride)%extent, wrap=(extent-1)*stride;
                unsigned left=c ? i-stride : i+wrap;
                unsigned right=c+1<extent ? i+stride : i-wrap;
                copy(msg+pos, a+32*left, 32);
                copy(msg+pos+32, a+32*right, 32);
                pos+=64;
                stride*=extent;
            }
            if (principle) {
                copy(msg+pos, pr, 32);
                pos+=32;
            }
            mac(keys[0], msg, pos, b+32*i);
            for (unsigned j=32*i; j<32*(i+1); ++j)
                if (a[j]!=b[j]) { changed[t-1]++; break; }
        }
        byte *tmp=a; a=b; b=tmp;
    }
    /* Public and speculation outputs do not feed back into evolution. */
    copy(msg,"cell",5);
    be64(msg+5, steps);
    for (unsigned i=0; i<n; ++i) {
        be64(msg+13, i);
        copy(msg+21, a+32*i, 32);
        mac(keys[1], msg, 53, digest);
        copy(pub+8*i, digest, 8);
    }
    copy(msg,"spec",5);
    be64(msg+5, steps);
    sha(0, a, n*32, msg+13);
    mac(keys[2], msg, 45, spec);
    erase(state, sizeof state);
    erase(msg, sizeof msg);
    erase(key, sizeof key);
    erase(keys, sizeof keys);
    erase(pr, sizeof pr);
    erase(digest, sizeof digest);
    return n;
}

/* This vector exercises the seed, input bytes, neighbours, and both outputs.
 * Diagnostics never overwrite the user's current field. */
int studio_test(void) {
    static const byte expected[64]={
        0x7f,0xd9,0x73,0x3d,0x92,0x85,0xc4,0x41,0x80,0xd0,0x0f,0x24,0x70,0x4d,0x17,0xac,
        0x9f,0x3e,0x28,0x45,0x85,0x3f,0xa0,0xef,0xfa,0xae,0x8f,0x15,0x2e,0xcf,0x00,0xfd,
        0xcf,0x46,0x82,0x8f,0x0e,0xf1,0x36,0x8d,0x7c,0xf4,0xa3,0x77,0x83,0x45,0x37,0x70,
        0x5b,0x1b,0xd3,0x83,0x63,0x56,0x1f,0xd5,0xf8,0xd2,0x08,0xce,0xec,0x44,0xea,0x6a
    };
    static const byte input[]={127,69,76,70};
    byte out[64];
    unsigned changes[3];
    if (evolve("2x2",3,"test",input,4,1,out,out+32,changes)!=4) return 0;
    for (unsigned i=0; i<64; ++i) if (out[i]!=expected[i]) return 0;
    return changes[0]==4 && changes[1]==4 && changes[2]==4;
}

static byte field[CELLS*8], speculation[32];
static unsigned count, ticks, changes[STEPS], generation, columns;
unsigned studio_columns(void) { return columns; }
unsigned studio_cell_count(void) { return count; }
unsigned studio_byte(unsigned i, unsigned j) { return i<count && j<8 ? field[8*i+j] : 0; }
unsigned studio_generation(void) { return generation; }

static void hexout(char *dest, const byte *data, unsigned n) {
    static const char digits[]="0123456789ABCDEF";
    while (n--) {
        *dest++=digits[*data>>4];
        *dest++=digits[*data++ & 15];
    }
    *dest=0;
}
static void print_hex(const byte *b, unsigned n) {
    char buf[33];  /* Callers request at most 16 bytes. */
    hexout(buf, b, n);
    print(buf);
}

static void show(unsigned first) {
    if (!count) { print("NO FIELD YET - STUDIO GEN 4X4 3 TEST\n"); return; }
    if (first>=count) { print("CELL OUT OF RANGE\n"); return; }
    print("TICK "); print_num(ticks); print("   CHANGED ");
    print_num(changes[ticks-1]); print("/"); print_num(count); print("\n");
    unsigned i=first;
    while (i<count && i<first+12) {
        print_num(i); print("  ");
        unsigned n=(count-i>=2 ? 2 : 1);
        print_hex(field+8*i,8);
        if (n==2) { print("  "); print_hex(field+8*i+8,8); }
        print("\n");
        i+=n;
    }
    if (i<count) { print("NEXT   STUDIO SHOW "); print_num(i); print("\n"); }
    print("SPEC   "); print_hex(speculation,16);
    print("\n       "); print_hex(speculation+16,16); print("\n");
}

static void generate(const char *shape, unsigned steps, const char *seed,
                     const byte *data, unsigned n, int principle) {
    unsigned cells=evolve(shape,steps,seed,data,n,principle,field,speculation,changes);
    if (!cells) { print("CHECK SHAPE - MAX 16 DIMENSIONS AND 256 CELLS\n"); return; }
    unsigned width=0;
    for(const char *s=shape;*s>='0' && *s<='9';s++)width=width*10+(*s-'0');
    columns=width<=16 && cells/width<=16 ? width : 0;
    count=cells;
    ticks=steps;
    generation++;
    print("HEX STUDIO 6.2   "); print(shape);
    print(principle ? "   PRINCIPLE ON\n" : "   PRINCIPLE OFF\n");
    show(0);
}

void studio_app(const char *name, const byte *buf, unsigned n) {
    print("APP   "); print(name); print("   "); print_num(n); print(" BYTES\n");
    print("HEAD  "); print_hex(buf, n<16 ? n : 16); print("\n");
    generate("2x2",1,"mc8",buf,n,1);
}

/* Raw files bypass the legacy extension-based text decoder, including ELF. */
static int file_bytes(const char *name, const byte **p, unsigned *n) {
    int id=ram_index(name);
    if (id<0) { print("FILE NOT FOUND\n"); return 0; }
    const char *s=ramfiles[id].data;
    unsigned len=length(name);
    *p=(const byte *)s;
    *n=ramfiles[id].length;
    if (ramfiles[id].binary) return 1;
    if (len>=4 && (str_eq(name+len-4,".elf") || str_eq(name+len-4,".hex"))) {
        unsigned k=0;
        int hi=-1;
        for (; *s; ++s) {
            if (*s==' ' || *s=='\t' || *s=='\r' || *s=='\n') continue;
            int d=hex17(*s);
            if (d<0) { print("INVALID HEX DIGIT\n"); return 0; }
            if (hi<0) hi=d;
            else { state[0][k++]=(byte)(hi*16+d); hi=-1; }
        }
        if (hi>=0) { print("INCOMPLETE HEX BYTE\n"); return 0; }
        *p=state[0];
        *n=k;
    }
    return 1;
}

static int number(const char *s, unsigned *value) {
    *value=0;
    if (!*s) return 0;
    for (; *s; ++s) {
        if (*s<'0' || *s>'9') return 0;
        *value=10*(*value)+(*s-'0');
        if (*value>MC_DATA) return 0;
    }
    return 1;
}

void studio_command(const char *args) {
    char token[6][MC_NAME];
    unsigned argc=0, offset=0, steps, n=0;
    const byte *data=0;
    for (;;) {
        while (*args==' ') ++args;
        if (!*args) break;
        if (argc==6) goto help;
        unsigned i=0;
        while (*args && *args!=' ') {
            if (i==MC_NAME-1) goto help;
            token[argc][i++]=*args++;
        }
        token[argc++][i]=0;
    }
    if (!argc) goto help;
    if (str_eq(token[0],"gen") && argc>=4) {
        if (!number(token[2],&steps) || !steps || steps>STEPS) goto help;
        int principle=1;
        if (argc>4 && str_eq(token[argc-1],"off")) { principle=0; argc--; }
        if (argc>5) goto help;
        if (argc==5 && !file_bytes(token[4],&data,&n)) return;
        generate(token[1],steps,token[3],data,n,principle);
    } else if (str_eq(token[0],"view") && (argc==2 || argc==3)) {
        if (argc==3 && !number(token[2],&offset)) goto help;
        if (!file_bytes(token[1],&data,&n)) return;
        print(token[1]); print("   "); print_num(n); print(" BYTES\n");
        if (offset>=n) { print("END OF FILE\n"); return; }
        for (unsigned i=0; i<8 && offset<n; ++i, offset+=16) {
            print_num(offset); print("  ");
            print_hex(data+offset, n-offset<16 ? n-offset : 16);
            print("\n");
        }
        if (offset<n) { print("NEXT BYTE  "); print_num(offset); print("\n"); }
    } else if (str_eq(token[0],"show") && argc<=2) {
        if (argc==2 && !number(token[1],&offset)) goto help;
        show(offset);
    } else if (str_eq(token[0],"savebin") && argc==2) {
        if (!count) { print("NO PUBLIC FIELD TO SAVE\n"); return; }
        if (ram_binary(token[1],field,count*8)) {
            print("PUBLIC BYTES IN RAM   "); print(token[1]); print("\n");
        }
    } else if (str_eq(token[0],"save") && argc==2) {
        if (!count) { print("NO PUBLIC FIELD TO SAVE\n"); return; }
        if (ram_index(token[1])>=0) { print("FILE EXISTS - USE A NEW NAME\n"); return; }
        ram_touch(token[1]);
        int id=ram_index(token[1]);
        if (id<0) return;
        hexout(ramfiles[id].data,field,count*8);
        ramfiles[id].length=count*16;
        print("PUBLIC HEX IN RAM   "); print(token[1]); print("\n");
    } else if (str_eq(token[0],"history") && argc==1 && count) {
        print("CELLS CHANGED PER TICK\n");
        for (unsigned i=0; i<ticks; ++i) {
            print_num(changes[i]); print((i%8==7 || i+1==ticks) ? "\n" : " ");
        }
    } else {
help:
        print("HEX STUDIO 6.2   PUBLIC FIELDS\n"
              "STUDIO APP MONITOR   OR   STUDIO VIEW FILE\n"
              "STUDIO GEN 4X4 3 TEST   THEN   STUDIO SAVE OUT.HEX\n"
              "GEN SHAPE STEPS SEED   OPTIONAL FILE THEN OFF\n"
              "1-256 CELLS   1-64 STEPS   OFF DISABLES PRINCIPLE\n"
              "STUDIO SAVEBIN OUT.BIN  FOR RAW BYTES\n"
              "STUDIO SHOW 0   OR   STUDIO HISTORY\n");
    }
}
