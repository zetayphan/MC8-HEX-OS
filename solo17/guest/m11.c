/* M12: 8x8 coupled nodes, 16 signed Q16.16 words each. Original M11
   entry points are kept for the guest ABI. See test/m12.py for an
   independent integer reference implementation and saved-run checks. */
#include "m11.h"
#include "kernel.h"

typedef struct {
    int32_t words[M11_WORDS];
    unsigned tick;
} Chip;

static Chip live, probe;
static int32_t next[M11_WORDS];

static int32_t sat(int64_t x) {
    return x > INT32_MAX ? INT32_MAX : x < INT32_MIN ? INT32_MIN : (int32_t)x;
}

static void reset(Chip *c) {
    for (unsigned i = 0; i < M11_WORDS; ++i) c->words[i] = 0;
    c->tick = 0;
}

static void inject(Chip *c, unsigned a, int32_t v) {
    c->words[a] = sat((int64_t)c->words[a] + v);
}

/* sum(x[0:10]) // 10 with Python floor rounding. Split each word into
   quotient and remainder to avoid a 64-bit division helper on i386. */
static int32_t mean10(const int32_t *x) {
    int q = 0, r = 0;
    for (unsigned i = 0; i < 10; ++i) {
        q += x[i] / 10;
        r += x[i] % 10;
    }
    return q + (r < 0 ? r - 9 : r) / 10;
}

static void step(Chip *c) {
    /* GCC on x86 uses arithmetic signed right shifts, matching Python //
       by powers of two. Each output uses the same pre-step state. */
    for (unsigned i = 0; i < M11_NODES; ++i) {
        unsigned col = i % M11_COLS, base = i * M11_COMPONENTS;
        for (unsigned k = 0; k < M11_COMPONENTS; ++k) {
            unsigned a = base + k;
            int64_t x = c->words[a], f;
            if (k == 10) {
                f = (mean10(c->words + base) - x) >> 2;
            } else if (k == 15) {
                /* Smoothed magnitude envelope across the other 15 words. */
                int64_t sum_abs = 0;
                for (unsigned j=0;j<15;j++) {
                    int64_t z=c->words[base+j];
                    sum_abs+=z<0?-z:z;
                }
                f = (sum_abs/15 - x) >> 1;
            } else {
                /* Five quadrature pairs precede the legacy mean at C10.
                   The two new pairs are C11/C12 and C13/C14. */
                unsigned j = k < 10 ? k : k-1;
                int64_t peer = c->words[(j&1) ? a-1 : a+1];
                int64_t omega = M11_Q + (j/2) * (M11_Q/8);
                f = (omega * peer) >> 16;
                if (!(j & 1)) f = -f;
            }
            int64_t sum = 0;
            unsigned row_stride = M11_COLS * M11_COMPONENTS;
            if (i >= M11_COLS) sum += c->words[a - row_stride] - x;
            if (i + M11_COLS < M11_NODES) sum += c->words[a + row_stride] - x;
            if (col) sum += c->words[a - M11_COMPONENTS] - x;
            if (col + 1 < M11_COLS) sum += c->words[a + M11_COMPONENTS] - x;
            int64_t excess = (x < 0 ? -x : x) - M11_Q;
            int64_t gain = M11_Q / 32 + (excess > 0 ? excess >> 3 : 0);
            int64_t delta = f + (sum >> 3) - ((gain * x) >> 16);
            next[a] = sat(x + (delta >> 4));
        }
    }
    for (unsigned a = 0; a < M11_WORDS; ++a) c->words[a] = next[a];
    ++c->tick;
}

/* Only the live chip enters the trace. Reference runs use their own probe
   and must never disturb the measured state, even during the panel test. */
static Chip trace[M11_SAMPLES], baseline;
static unsigned head, samples, marked;

static void advance(void) {
    step(&live);
    head = (head + 1) % M11_SAMPLES;
    trace[head] = live;
    if (samples < M11_SAMPLES) ++samples;
}

int m11_advance(unsigned steps) {
    if (!steps || steps > 1024) return 0;
    while (steps--) advance();
    return 1;
}

/* Guest wall clock runs at 100 Hz. A delay can consume at most eight
   steps per service poll. Drop stale backlog instead of starving input. */
static unsigned rate17;
static uint64_t last17;
static unsigned partial17;
void m12_rate17(unsigned hz,uint64_t now) {
    rate17=hz>100?100:hz;last17=now;partial17=0;
}
unsigned m12_hz17(void){return rate17;}
int m12_due17(uint64_t now){
    if(!rate17||now==last17)return 0;
    uint64_t elapsed=now-last17;
    last17=now;
    unsigned progress=partial17+(unsigned)(elapsed>100?100:elapsed)*rate17;
    partial17=progress%100;
    unsigned n=progress/100;
    return n?m11_advance(n>8?8:n):0;
}
int m12_rewind17(unsigned count){
    if(!count||count>=samples)return 0;
    rate17=0;
    head=(head+M11_SAMPLES-count)%M11_SAMPLES;
    live=trace[head];samples-=count;
    return 1;
}
int m12_baseline17(unsigned addr){
    return marked&&addr<M11_WORDS?baseline.words[addr]:0;
}

void m11_mark(void) {
    baseline = live;
    marked = 1;
}

int64_t m11_delta(unsigned addr) {
    if (!marked || addr >= M11_WORDS) return 0;
    return (int64_t)live.words[addr] - baseline.words[addr];
}

int m11_history(unsigned age, unsigned addr) {
    if (age >= samples || addr >= M11_WORDS) return 0;
    return trace[(head + M11_SAMPLES - age) % M11_SAMPLES].words[addr];
}

static unsigned magnitude(int x) {
    return x < 0 ? 0u - (unsigned)x : (unsigned)x;
}

void m11_measure(struct m11_metrics *out) {
    if (!out) return;
    struct m11_metrics m = {.tick=live.tick,.samples=samples,.marked=marked,
                            .mark_tick=marked?baseline.tick:0};
    uint64_t whole=0, frac=0;
    for (unsigned n=0; n<M11_NODES; ++n) {
        unsigned active=0;
        for (unsigned k=0; k<M11_COMPONENTS; ++k) {
            unsigned a=n*M11_COMPONENTS+k, mag=magnitude(live.words[a]);
            uint64_t square=(uint64_t)mag*mag;
            /* A single square fits. The sum may exceed 64 bits. */
            whole+=square>>32;
            frac+=(uint32_t)square;
            active+=mag>=M11_Q/4;
            if (mag>m.peak_raw) {m.peak_raw=mag;m.peak_word=a;}
            if (marked && live.words[a]!=baseline.words[a]) ++m.changed_words;
        }
        m.active_words+=active;
        m.active_nodes+=active!=0;
    }
    m.energy_milli=(whole+(frac>>32))*1000+(((uint64_t)(uint32_t)frac*1000)>>32);
    *out=m;
}

void m11_init(void) {
    reset(&live);
    head=marked=rate17=0;
    samples=1;
    trace[head]=live;
}
unsigned m11_ticks(void) { return live.tick; }
int m11_read(unsigned addr) { return addr < M11_WORDS ? live.words[addr] : 0; }

void m11_event(unsigned node, unsigned component, int value) {
    if (node >= M11_NODES || component >= M11_COMPONENTS) return;
    inject(&live, node * M11_COMPONENTS + component, value);
    advance();
}

/* M12 run format v1. Fields are little endian, independent of the host
   structure layout. The 12-byte header holds the magic, revision, dimensions,
   selected cell and tick. The trailing FNV-1a detects accidental corruption. */
static void put16le32(uint8_t *p, uint32_t x) {
    for(unsigned j=0;j<4;j++)p[j]=(uint8_t)(x>>(8*j));
}
static uint32_t get16le32(const uint8_t *p) {
    uint32_t x=0;
    for(unsigned j=0;j<4;j++)x|=(uint32_t)p[j]<<(8*j);
    return x;
}
static uint32_t run_tag16(const uint8_t *p,unsigned len) {
    uint32_t h=2166136261u;
    for(unsigned j=0;j<len-4;j++)h=(h^p[j])*16777619u;
    return h;
}
int m11_pack16(uint8_t *p,unsigned cap,unsigned node,unsigned channel) {
    if(!p||cap<M11_SIZE16||node>=M11_NODES||channel>=M11_COMPONENTS)return 0;
    p[0]='M';p[1]='1';p[2]='2';p[3]=1;
    p[4]=M11_NODES;p[5]=M11_COMPONENTS;p[6]=node;p[7]=channel;
    put16le32(p+8,live.tick);
    for(unsigned i=0;i<M11_WORDS;i++)put16le32(p+12+4*i,(uint32_t)live.words[i]);
    put16le32(p+M11_SIZE16-4,run_tag16(p,M11_SIZE16));
    return 1;
}

int m11_open16(const uint8_t *p,unsigned len,struct m11_run16 *out,unsigned action) {
    if(!p||len<16||action>M11_RESTORE16||
        p[0]!='M'||p[1]!='1'||p[3]!=1||p[6]>=p[4]||p[7]>=p[5])return 0;
    int old=p[2]=='1'&&p[4]==24&&p[5]==11&&len==16+4*24*11;
    if(!old&&(p[2]!='2'||p[4]!=M11_NODES||p[5]!=M11_COMPONENTS||len!=M11_SIZE16))return 0;
    uint32_t tag=get16le32(p+len-4);
    if(tag!=run_tag16(p,len))return 0;
    /* Load the old 4x6 grid at top left, preserving neighbor layout.
       Newly introduced channels and nodes start at zero. */
    unsigned chosen=old?(p[6]/6)*M11_COLS+p[6]%6:p[6];
    struct m11_run16 r={.tick=get16le32(p+8),.node=chosen,.channel=p[7],.tag=tag};
    Chip *target=action==M11_RESTORE16?&live:action==M11_BASELINE16?&baseline:0;
    for(unsigned a=0;a<M11_WORDS;a++){
        unsigned row=a/(M11_COLS*M11_COMPONENTS),col=(a/M11_COMPONENTS)%M11_COLS,k=a%M11_COMPONENTS;
        int32_t v=old?(row<4&&col<6&&k<11?(int32_t)get16le32(p+12+4*((row*6+col)*11+k)):0):
                      (int32_t)get16le32(p+12+4*a);
        unsigned n=a/M11_COMPONENTS,mag=magnitude(v);
        if(mag>r.peaks[n])r.peaks[n]=mag;
        r.changed+=v!=live.words[a];
        if(target)target->words[a]=v;
    }
    if(target)target->tick=r.tick;
    if(action==M11_BASELINE16)marked=1;
    if(action==M11_RESTORE16){
        rate17=0;head=0;samples=1;trace[0]=live;
    }
    if(out)*out=r;
    return 1;
}

/* Word-wise checksums generated independently by test/m12.py. */
static uint32_t checksum(const Chip *c) {
    uint32_t value = 2166136261u;
    for (unsigned i = 0; i < M11_WORDS; ++i)
        value = (value ^ (uint32_t)c->words[i]) * 16777619u;
    return value;
}

int m11_test(void) {
    reset(&probe);
    inject(&probe, 0, M11_Q);
    step(&probe);
    if (probe.words[0] != 64384 || probe.words[1] != 4096 ||
        probe.words[16] != 512 || probe.words[128] != 512 ||
        checksum(&probe) != 0xff661a8bu) return 0;
    for (unsigned i = 1; i < 32; ++i) step(&probe);
    if (probe.tick != 32 || checksum(&probe) != 0x77cb5d20u) return 0;
    reset(&probe);
    inject(&probe, 0, INT32_MAX);
    inject(&probe, 0, 1);
    inject(&probe, 1, INT32_MIN);
    inject(&probe, 1, -1);
    inject(&probe, 1023, -M11_Q);
    inject(&probe, 1019, 17*M11_Q);
    inject(&probe, 140, -11);
    if (probe.words[0] != INT32_MAX || probe.words[1] != INT32_MIN) return 0;
    for (unsigned i = 0; i < 8; ++i) step(&probe);
    return checksum(&probe) == 0xbb6896a8u;
}

/* Decimal signed words, optionally right aligned. Unsigned magnitude also
   handles the most negative word, whose absolute value exceeds INT32_MAX. */
static void number(int x, unsigned width) {
    unsigned u = x < 0 ? 0u - (unsigned)x : (unsigned)x;
    unsigned n = 1 + (x < 0);
    for (unsigned t = u; t > 9; t /= 10) ++n;
    while (n++ < width) print(" ");
    if (x < 0) print("-");
    print_num(u);
}

static void status(void) {
    struct m11_metrics m;
    m11_measure(&m);
    unsigned decimals=m.energy_milli%1000;
    print("M12 SOFTWARE  8X8 NODES  1024 Q16.16 WORDS  TICK ");
    print_num(live.tick);
    print("\nENERGY ");
    print_num(m.energy_milli/1000);
    print(".");
    if (decimals < 100) print("0");
    if (decimals < 10) print("0");
    print_num(decimals);
    print("  WORDS AT OR ABOVE 0.25 MAGNITUDE ");
    print_num(m.active_words);
    print("  WORD 0 ");
    number(live.words[0], 0);
    print("\n");
}

static const char *skip(const char *s) {
    while (*s == ' ') ++s;
    return s;
}

static int match(const char **p, const char *word) {
    const char *s = *p;
    while (*word) {
        char ch = *s++;
        if (ch >= 'A' && ch <= 'Z') ch += 'a' - 'A';
        if (ch != *word++) return 0;
    }
    if (*s && *s != ' ') return 0;
    *p = skip(s);
    return 1;
}

static int parse(const char **p, int *out) {
    const char *s = *p;
    int neg = *s == '-';
    if (neg || *s == '+') ++s;
    if (*s < '0' || *s > '9') return 0;
    unsigned u = 0, limit = (unsigned)INT32_MAX + neg;
    while (*s >= '0' && *s <= '9') {
        unsigned d = *s++ - '0';
        if (u > (limit - d) / 10) return 0;
        u = u * 10 + d;
    }
    if (*s && *s != ' ') return 0;
    *out = neg ? (int)-(int64_t)u : (int)u;
    *p = skip(s);
    return 1;
}

void m11_command(const char *args) {
    const char *s = skip(args ? args : "");
    int a, v, do_inject;
    if (!*s || match(&s, "status")) {
        if (*s) goto usage;
        status();
        print("M12 HELP FOR CONTROL AND GRID COMMANDS\n");
        return;
    }
    if (match(&s, "reset")) {
        if (*s) goto usage;
        m11_init();
        status();
        return;
    }
    if (match(&s, "test")) {
        if (*s) goto usage;
        print(m11_test() ? "PASS M12 REFERENCE VECTORS\n" : "FAIL M12 REFERENCE VECTORS\n");
        return;
    }
    if (match(&s, "step")) {
        a = 1;
        if ((*s && !parse(&s, &a)) || *s || a < 1 || a > 1024) goto usage;
        m11_advance((unsigned)a);
        status();
        return;
    }
    do_inject = match(&s, "inject");
    if (do_inject || match(&s, "read")) {
        if (!parse(&s, &a) || a < 0 || a >= M11_WORDS) goto usage;
        if (do_inject && !parse(&s, &v)) goto usage;
        if (*s) goto usage;
        if (do_inject) {
            inject(&live, a, v);
            /* INJECT mutates the current tick without advancing time. */
            trace[head].words[a]=live.words[a];
        }
        print("M12 TICK ");
        print_num(live.tick);
        print("  WORD ");
        print_num(a);
        print(" = ");
        number(live.words[a], 0);
        print("\n");
        return;
    }
    if (match(&s, "mark")) {
        if (*s) goto usage;
        m11_mark();
        print("M12 SNAPSHOT AT TICK ");print_num(live.tick);print("\n");
        return;
    }
    if (match(&s, "diff")) {
        if (*s) goto usage;
        if (!marked) {print("USE M12 MARK FIRST\n");return;}
        struct m11_metrics m;
        m11_measure(&m);
        print("M12 CHANGED WORDS ");print_num(m.changed_words);
        print(" SINCE TICK ");print_num(m.mark_tick);print("\n");
        for (unsigned i=0; i<M11_WORDS; ++i) {
            int64_t d=m11_delta(i);
            if (!d) continue;
            print("WORD ");print_num(i);print(d<0?"  -":"  +");
            print_num((uint64_t)(d<0?-d:d));print("\n");
        }
        return;
    }
    if (match(&s, "trace")) {
        v=16;
        if (!parse(&s,&a) || a<0 || a>=M11_WORDS ||
            (*s && !parse(&s,&v)) || *s || v<1 || v>M11_SAMPLES) goto usage;
        print("M12 TRACE WORD ");print_num(a);print("  TICK / RAW\n");
        unsigned n=(unsigned)v<samples?(unsigned)v:samples;
        while (n) {
            --n;
            print_num(live.tick-n);print("  ");number(m11_history(n,a),0);
            print("\n");
        }
        return;
    }
    if (match(&s, "grid")) {
        a = 0;
        if ((*s && !parse(&s, &a)) || *s || a < 0 || a >= M11_COMPONENTS) goto usage;
        print("M12 RAW COMPONENT ");
        print_num(a);
        print("  NODES 0-63 IN ROW ORDER\n");
        for (unsigned n = 0; n < M11_NODES; ++n) {
            number(live.words[n * M11_COMPONENTS + a], 12);
            if (n % M11_COLS == M11_COLS - 1) print("\n");
        }
        return;
    }
usage:
    print("M12 STATUS / TEST / RESET / STEP [1-1024] / GRID [0-15]\n"
          "M12 MARK / DIFF / TRACE ADDR [1-1024]\n"
          "M12 READ ADDR / INJECT ADDR VALUE  (THEN M12 STEP)\n"
          "ADDR = 16 * NODE + COMPONENT (0-1023). 65536 = 1.0\n");
}
