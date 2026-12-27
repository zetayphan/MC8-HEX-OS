/* M14: 16x32 coupled nodes, 64 signed Q16.16 words each. Original M11
   entry points are kept for the guest ABI. See test/m14.py for an
   independent integer reference implementation and saved-run checks. */
#include "m11.h"
#include "kernel.h"

typedef struct { uint16_t from, to; int8_t gain; } Wire;
typedef struct {
    int32_t words[M11_WORDS];
    unsigned tick;
    Wire link[M13_WIRES];
} Chip;

static Chip live, probe, peers[3];
static unsigned selected;
#define peer peers[selected]
static int paired;
static int32_t next[M11_WORDS];

static int32_t sat(int64_t x) {
    return x > INT32_MAX ? INT32_MAX : x < INT32_MIN ? INT32_MIN : (int32_t)x;
}

static void reset(Chip *c) {
    for (unsigned i = 0; i < M11_WORDS; ++i) c->words[i] = 0;
    c->tick = 0;
    for(unsigned i=0;i<M13_WIRES;i++)c->link[i]=(Wire){0};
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
                   Pair numbering skips both summaries at C10 and C15. */
                unsigned j = k < 10 ? k : k < 15 ? k-1 : k-2;
                int64_t partner = c->words[(j&1) ? a-1 : a+1];
                int64_t omega = M11_Q + (j/2) * (M11_Q/8);
                f = (omega * partner) >> 16;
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
    /* Directed difference coupling. Read old values for every edge.
       Combining the bounded contributions before saturation makes the
       result independent of the order in which edges were added. */
    for(unsigned j=0;j<M13_WIRES;j++){
        Wire w=c->link[j];
        if(!w.gain)continue;
        int seen=0;
        for(unsigned i=0;i<j;i++)seen|=c->link[i].gain&&c->link[i].to==w.to;
        if(seen)continue;
        for(unsigned k=0;k<M11_COMPONENTS;k++){
            unsigned dest=w.to*M11_COMPONENTS+k;
            int64_t u=c->words[dest],z=0;
            for(unsigned i=j;i<M13_WIRES;i++){
                Wire v=c->link[i];
                if(v.gain&&v.to==w.to)z+=v.gain*(c->words[v.from*M11_COMPONENTS+k]-u);
            }
            next[dest]=sat((int64_t)next[dest]+(z>>8));
        }
    }
    for (unsigned a = 0; a < M11_WORDS; ++a) c->words[a] = next[a];
    ++c->tick;
}

/* Only the live chip enters the trace. Reference runs use their own probe
   and must never disturb the measured state, even during the panel test. */
#include "m14trace.inc"

unsigned m14_peers(void){return paired;}
unsigned m14_peer(void){return paired?selected+1:0;}
unsigned m14_select(unsigned id){
    if(id&&id<=(unsigned)paired)selected=id-1;
    return m14_peer();
}
void m13_fork(void){if(paired<3){selected=paired++;peer=live;}}
void m13_stop(void){paired=selected=0;}
int m13_running(void){return paired!=0;}
int m13_peer(unsigned a){return paired&&a<M11_WORDS?peer.words[a]:0;}
int m13_swap(void){
    if(!paired)return 0;
    probe=live;live=peer;peer=probe;
    m12_rate17(0,0);m14_automate(0,0,0,0);
    clear_trace19();
    return 1;
}
int m13_wire(unsigned index,unsigned *from,unsigned *to){
    if(index>=M13_WIRES)return 0;
    Wire w=live.link[index];
    if(from)*from=w.from;
    if(to)*to=w.to;
    return w.gain;
}
int m13_set_wire(unsigned from,unsigned to,int gain){
    if(from>=M11_NODES||to>=M11_NODES||from==to||gain < -8||gain>8)return 0;
    unsigned dest=M13_WIRES;
    for(unsigned j=0;j<M13_WIRES;j++){
        Wire w=live.link[j];
        if(!w.gain&&gain&&dest==M13_WIRES)dest=j;
        if(w.gain&&w.from==from&&w.to==to){dest=j;break;}
    }
    if(dest==M13_WIRES)return 0;
    Wire w=gain?(Wire){from,to,gain}:(Wire){0};
    live.link[dest]=w;
    return 1;
}
static unsigned rate17,watch19,delay19,pulses19,period19,limit19,tripped19;
unsigned m14_watch(void){return watch19;}
unsigned m14_sequence(void){return pulses19;}
unsigned m14_trigger(void){return tripped19;}
unsigned m14_limit(void){return limit19;}
void m14_automate(unsigned word,unsigned period,unsigned count,unsigned threshold){
    if(word>=M11_WORDS||period>8192||count>8192)return;
    watch19=word;period19=period;delay19=period;
    pulses19=period?count:0;limit19=threshold;tripped19=0;
}
static unsigned pending19,input19;
static int value19;
static int advance(void) {
    int stop=0;
    record19();
    if(pending19){inject(&live,input19,value19);pending19=0;}
    if(pulses19&&!--delay19){
        inject(&live,watch19,M11_Q);
        if(!--pulses19&&!limit19){rate17=0;stop=1;}
        delay19=period19;
    }
    step(&live);
    for(int i=0;i<paired;i++)step(&peers[i]);
    int64_t z=live.words[watch19];
    if(limit19&&(z>=limit19||z<=-(int64_t)limit19)){
        rate17=limit19=pulses19=0;
        tripped19=1;
        return 0;
    }
    return !stop;
}
int m11_advance(unsigned steps) {
    if (!steps || steps > 1024) return 0;
    while(steps--&&advance()){}
    return 1;
}

/* Guest wall clock runs at 100 Hz. A delay can consume at most eight
   steps per service poll. Drop stale backlog instead of starving input. */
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
    restore19(trace[head]);samples-=count;m13_stop();m14_automate(0,0,0,0);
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
    return age?read19(trace[(head + M11_SAMPLES - age) % M11_SAMPLES],addr):live.words[addr];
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
            int64_t d=samples>1?(int64_t)live.words[a]-m11_history(1,a):0;
            if(mag>=4*M11_Q||d>=2*M11_Q||d<=-2*M11_Q){
                if(!m.anomalies)m.first_anomaly=a;
                ++m.anomalies;
            }
            if(paired&&live.words[a]!=peer.words[a])++m.peer_changes;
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
    marked=rate17=0;m13_stop();clear_trace19();m14_automate(0,0,0,0);
}
unsigned m11_ticks(void) { return live.tick; }
int m11_read(unsigned addr) { return addr < M11_WORDS ? live.words[addr] : 0; }

void m11_event(unsigned node, unsigned component, int value) {
    if (node >= M11_NODES || component >= M11_COMPONENTS) return;
    pending19=1;input19=node*M11_COMPONENTS+component;value19=value;
    advance();
}

/* 12-byte header, signed words, 128 six-byte links and trailing FNV.
   Header byte 7 carries node bit 8 in bit 7. Bit 6 is reserved. */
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
    p[0]='M';p[1]='1';p[2]='4';p[3]=1;
    p[4]=M11_COLS;p[5]=M11_COMPONENTS;p[6]=node;p[7]=channel|((node>>8)<<7);
    put16le32(p+8,live.tick);
    for(unsigned i=0;i<M11_WORDS;i++)put16le32(p+12+4*i,(uint32_t)live.words[i]);
    for(unsigned i=0;i<M13_WIRES;i++){
        uint8_t *b=p+12+M11_WORDS*4+i*6;
        Wire w=live.link[i];
        b[0]=w.from;b[1]=w.from>>8;b[2]=w.to;b[3]=w.to>>8;
        b[4]=w.gain?w.gain+9:0;b[5]=0;
    }
    put16le32(p+M11_SIZE16-4,run_tag16(p,M11_SIZE16));
    return 1;
}

int m11_open16(const uint8_t *p,unsigned len,struct m11_run16 *out,unsigned action) {
    if(!p||len<16||action>M11_RESTORE16||
        p[0]!='M'||p[1]!='1'||p[3]!=1)return 0;
    unsigned rows,cols,channels=p[5],node=p[6],ch=p[7],edges=0;
    if(p[2]=='1'&&p[4]==24&&channels==11&&len==1072){rows=4;cols=6;}
    else if(p[2]=='2'&&p[4]==64&&channels==16&&len==4112){rows=cols=8;}
    else if(p[2]=='3'&&p[4]==16&&channels==32&&len==32848){rows=cols=16;edges=16;}
    else if(p[2]=='4'&&p[4]==32&&channels==64&&len==M11_SIZE16){
        rows=M11_ROWS;cols=M11_COLS;edges=M13_WIRES;
        node|=(ch>>7)<<8;ch&=127;
    }else return 0;
    if(node>=rows*cols||ch>=channels)return 0;
    uint32_t tag=get16le32(p+len-4);
    if(tag!=run_tag16(p,len))return 0;
    Wire links[M13_WIRES]={0};
    for(unsigned i=0;i<edges;i++){
        unsigned stride=p[2]=='3'?4:6;
        const uint8_t *b=p+12+rows*cols*channels*4+stride*i;
        unsigned from=b[0],to=b[1],gain=b[stride-2];
        if(stride==6){from|=b[1]<<8;to=b[2]|(b[3]<<8);}
        if(b[stride-1]||gain>17||gain==9||from>=rows*cols||to>=rows*cols)return 0;
        if(!gain){if(from||to)return 0;continue;}
        if(from==to)return 0;
        from=(from/cols)*M11_COLS+from%cols;to=(to/cols)*M11_COLS+to%cols;
        for(unsigned j=0;j<i;j++)
            if(links[j].gain&&links[j].from==from&&links[j].to==to)return 0;
        links[i]=(Wire){from,to,(int)gain-9};
    }
    unsigned chosen=(node/cols)*M11_COLS+node%cols;
    struct m11_run16 r={.tick=get16le32(p+8),.node=chosen,.channel=ch,.tag=tag};
    Chip *target=action==M11_RESTORE16?&live:action==M11_BASELINE16?&baseline:0;
    for(unsigned a=0;a<M11_WORDS;a++){
        unsigned row=a/(M11_COLS*M11_COMPONENTS),col=(a/M11_COMPONENTS)%M11_COLS,k=a%M11_COMPONENTS;
        int32_t v=row<rows&&col<cols&&k<p[5]?(int32_t)get16le32(p+12+4*((row*cols+col)*p[5]+k)):0;
        unsigned n=a/M11_COMPONENTS,mag=magnitude(v);
        if(mag>r.peaks[n])r.peaks[n]=mag;
        r.changed+=v!=live.words[a];
        if(target)target->words[a]=v;
    }
    if(target){
        target->tick=r.tick;
        for(unsigned i=0;i<M13_WIRES;i++)target->link[i]=links[i];
    }
    if(action==M11_BASELINE16)marked=1;
    if(action==M11_RESTORE16){
        marked=rate17=0;m13_stop();clear_trace19();m14_automate(0,0,0,0);
    }
    if(out)*out=r;
    return 1;
}

/* Word-wise checksums generated independently by test/m14.py. */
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
        probe.words[64] != 512 || probe.words[2048] != 512 ||
        checksum(&probe) != 0xc6b9728bu) return 0;
    for (unsigned i = 1; i < 32; ++i) step(&probe);
    if (probe.tick != 32 || checksum(&probe) != 0x60e657e0u) return 0;
    reset(&probe);
    inject(&probe, 0, INT32_MAX);
    inject(&probe, 0, 1);
    inject(&probe, 1, INT32_MIN);
    inject(&probe, 1, -1);
    inject(&probe, 32767, -M11_Q);
    inject(&probe, 32763, 17*M11_Q);
    inject(&probe, 140, -11);
    if (probe.words[0] != INT32_MAX || probe.words[1] != INT32_MIN) return 0;
    for (unsigned i = 0; i < 8; ++i) step(&probe);
    return checksum(&probe) == 0xa5cc47dcu;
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
    print("M14 SOFTWARE  16X32 NODES  32768 Q16.16 WORDS  TICK ");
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
    print("\nANOMALIES ");print_num(m.anomalies);
    if(paired){print("  PEER ");print_num(m14_peer());print(" CHANGED WORDS ");print_num(m.peer_changes);}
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
        print("M14 HELP FOR CONTROL AND GRID COMMANDS\n");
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
        print(m11_test() ? "PASS M14 REFERENCE VECTORS\n" : "FAIL M14 REFERENCE VECTORS\n");
        return;
    }
    if (match(&s, "step")) {
        a = 1;
        if ((*s && !parse(&s, &a)) || *s || a < 1 || a > 1024) goto usage;
        m11_advance((unsigned)a);
        status();
        return;
    }
    if(match(&s,"fork")&&!*s){m13_fork();status();return;}
    if(match(&s,"swap")&&!*s){if(!m13_swap())print("FORK B FIRST\n");else status();return;}
    if(match(&s,"stopb")&&!*s){m13_stop();status();return;}
    if(match(&s,"link")){
        int gain;
        if(!parse(&s,&a)||!parse(&s,&v)||!parse(&s,&gain)||*s||!m13_set_wire(a,v,gain))goto usage;
        print(gain?"LINK SAVED\n":"LINK REMOVED\n");return;
    }
    do_inject = match(&s, "inject");
    if (do_inject || match(&s, "read")) {
        if (!parse(&s, &a) || a < 0 || a >= M11_WORDS) goto usage;
        if (do_inject && !parse(&s, &v)) goto usage;
        if (*s) goto usage;
        if (do_inject) {
            inject(&live, a, v);
            /* INJECT mutates the current tick without advancing time. */
            
        }
        print("M14 TICK ");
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
        print("M14 SNAPSHOT AT TICK ");print_num(live.tick);print("\n");
        return;
    }
    if (match(&s, "diff")) {
        if (*s) goto usage;
        if (!marked) {print("USE M14 MARK FIRST\n");return;}
        struct m11_metrics m;
        m11_measure(&m);
        print("M14 CHANGED WORDS ");print_num(m.changed_words);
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
        print("M14 TRACE WORD ");print_num(a);print("  TICK / RAW\n");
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
        print("M14 RAW COMPONENT ");
        print_num(a);
        print("  NODES 0-511 IN ROW ORDER\n");
        for (unsigned n = 0; n < M11_NODES; ++n) {
            number(live.words[n * M11_COMPONENTS + a], 12);
            if (n % M11_COLS == M11_COLS - 1) print("\n");
        }
        return;
    }
usage:
    print("M14 STATUS / TEST / RESET / STEP [1-1024] / GRID [0-63]\n"
          "M14 MARK / DIFF / TRACE ADDR [1-8192]\n"
          "M14 READ ADDR / INJECT ADDR VALUE  (THEN M14 STEP)\n"
          "M14 FORK / SWAP / STOPB / LINK FROM TO GAIN (-8..8, 0 REMOVES)\n"
          "ADDR = 64 * NODE + COMPONENT (0-32767). 65536 = 1.0\n");
}
