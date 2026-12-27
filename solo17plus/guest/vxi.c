/*
 * Freestanding port of the causal Transformer in reference/ai/engine.js.
 * weights.py packs the trained tensors in struct order, rounded to binary16.
 * Activations accumulate in double, key/value rows are saved as floats.
 * The cache is reused from position 0, with no reads of later positions.
 */
#include <stdint.h>
#include "vxi.h"

enum { D = 64, HEAD = 16, TIME = 160, FF = 256, LAYERS = 2, VOCAB = 256 };
#ifdef VXI_FLOAT32
/* Full precision reference build for tests/vxi_host.py only. */
typedef float weight;
static inline float load_weight(weight w) { return w; }
#else
typedef uint16_t weight;

/* Convert a finite IEEE binary16 to binary32 exactly without an FP16 ISA
 * extension, a compiler conversion helper, or an expanded checkpoint in RAM.
 * weights.py rejects infinities and NaNs. Preserve subnormals and signed zero. */
static inline __attribute__((always_inline)) float load_weight(weight w) {
    uint32_t sign = (uint32_t)(w & 0x8000u) << 16;
    uint32_t mag = w & 0x7fffu;
    uint32_t bias = 127 - 15;
    if (mag && mag < 1024u) {
        while (mag < 1024u) { mag <<= 1; --bias; }
    }
    union { uint32_t bits; float f; } value;
    value.bits = sign | (mag ? ((mag << 13) + (bias << 23)) : 0u);
    return value.f;
}
#endif

struct affine { weight w[D], b[D]; };
struct block {
    struct affine ln1;
    weight qkv[3 * D][D], qkv_b[3 * D];
    weight proj[D][D], proj_b[D];
    struct affine ln2;
    weight up[FF][D], up_b[FF];
    weight down[D][FF], down_b[D];
};
struct checkpoint {
    weight embed[VOCAB][D], pos[TIME][D];
    struct block layer[LAYERS];
    struct affine norm;
};
_Static_assert(sizeof(struct checkpoint) == 126720 * sizeof(weight), "VXi8 binary layout");
extern const struct checkpoint vxi_weights;
static struct cache { float key[D], value[D]; } kv[LAYERS][TIME];

/* Inputs are nonpositive (stable softmax and GELU). Reduce to half a
 * binary exponent, then use a degree-10 Taylor series on [-.347,.347]. */
static double exp_neg(double x) {
    if (x <= -80) return 0;
    unsigned k = (unsigned)(0.5 - x * 1.4426950408889634);
    union { uint32_t bits; float value; } scale = { (127u - k) << 23 };
    double r = x + k * 0.6931471805599453;
    double p = 1.0 / 3628800;
    p = p * r + 1.0 / 362880;
    p = p * r + 1.0 / 40320;
    p = p * r + 1.0 / 5040;
    p = p * r + 1.0 / 720;
    p = p * r + 1.0 / 120;
    p = p * r + 1.0 / 24;
    p = p * r + 1.0 / 6;
    p = p * r + 0.5;
    return scale.value * ((p * r + 1) * r + 1);
}

static double gelu(double x) {
    double z = (x < 0 ? -x : x) * 0.7071067811865475;
    double t = 1 / (1 + 0.3275911 * z);
    double tail = (((((1.061405429 * t - 1.453152027) * t
                 + 1.421413741) * t - 0.284496736) * t + 0.254829592) * t)
                 * exp_neg(-z * z);
    return 0.5 * x * (x < 0 ? tail : 2 - tail);
}

static void normalize(const double *x, const struct affine *a, double *y) {
    double mean = 0, var = 0;
    for (int i = 0; i < D; ++i) mean += x[i];
    mean /= D;
    for (int i = 0; i < D; ++i) var += (x[i] - mean) * (x[i] - mean);
    double root;
    __asm__("fsqrt" : "=t"(root) : "0"(var / D + 1e-5));
    double inv = 1 / root;
    for (int i = 0; i < D; ++i) y[i] = (x[i] - mean) * inv * load_weight(a->w[i]) + load_weight(a->b[i]);
}

static double dot(const double *x, const weight *w, int n, double bias) {
    for (int j = 0; j < n; ++j) bias += x[j] * load_weight(w[j]);
    return bias;
}

static void attend(struct cache *cache, int p, const double *qkv, double *merged) {
    double score[TIME];
    for (int i = 0; i < D; ++i) {
        cache[p].key[i] = qkv[D + i];
        cache[p].value[i] = qkv[2 * D + i];
        merged[i] = 0;
    }
    for (int h = 0; h < D; h += HEAD) {
        double peak = 0, sum = 0;
        for (int t = 0; t <= p; ++t) {
            double value = 0;
            for (int j = h; j < h + HEAD; ++j) value += qkv[j] * cache[t].key[j];
            score[t] = value * 0.25;
            if (t == 0 || score[t] > peak) peak = score[t];
        }
        for (int t = 0; t <= p; ++t) sum += score[t] = exp_neg(score[t] - peak);
        for (int t = 0; t <= p; ++t) {
            double prob = score[t] / sum;
            for (int j = h; j < h + HEAD; ++j) merged[j] += prob * cache[t].value[j];
        }
    }
}

/* The projection onto the tied embedding matrix is deferred until a token
 * is needed. Intermediate prompt positions only fill the cache. */
static void step(unsigned token, int p, double *out) {
    double x[D], tmp[D], qkv[3 * D], ff[FF];
    const struct checkpoint *m = &vxi_weights;
    for (int i = 0; i < D; ++i) x[i] = (double)load_weight(m->embed[token][i]) + load_weight(m->pos[p][i]);
    for (int l = 0; l < LAYERS; ++l) {
        const struct block *b = &m->layer[l];
        normalize(x, &b->ln1, tmp);
        for (int i = 0; i < 3 * D; ++i) qkv[i] = dot(tmp, b->qkv[i], D, load_weight(b->qkv_b[i]));
        attend(kv[l], p, qkv, tmp);
        for (int i = 0; i < D; ++i) x[i] += dot(tmp, b->proj[i], D, load_weight(b->proj_b[i]));
        normalize(x, &b->ln2, tmp);
        for (int i = 0; i < FF; ++i) ff[i] = gelu(dot(tmp, b->up[i], D, load_weight(b->up_b[i])));
        for (int i = 0; i < D; ++i) x[i] += dot(ff, b->down[i], FF, load_weight(b->down_b[i]));
    }
    if (out) normalize(x, &m->norm, out);
}

static void prefill(const char *s, unsigned n, double *out) {
#if defined(__i386__) && !__STDC_HOSTED__
    /* A previous ring-3 job may have left the x87 registers occupied. */
    __asm__ volatile("fninit" ::: "memory");
#endif
    for (unsigned i = 0; i < n; ++i)
        step((unsigned char)s[i], i, i + 1 == n ? out : 0);
}

static double logit(const double *x, unsigned token) {
    return dot(x, vxi_weights.embed[token], D, 0);
}

static int greedy(const double *x, double *value) {
    int best = 0;
    *value = logit(x, 0);
    for (int i = 1; i < VOCAB; ++i) {
        double y = logit(x, i);
        if (y > *value) { best = i; *value = y; }
    }
    return best;
}

int vxi_score(const char *context, const char *candidates) {
    if (!context || !*context || !candidates || !*candidates) return -1;
    unsigned n = 0;
    while (context[n]) if (++n > TIME) return -1;
    int count = 0;
    while (candidates[count]) {
        if (candidates[count] < ' ' || candidates[count] > '~' || ++count > VOCAB) return -1;
    }
    double x[D];
    prefill(context, n, x);
    int best = 0;
    double max = logit(x, candidates[0]);
    for (int i = 1; i < count; ++i) {
        double y = logit(x, candidates[i]);
        if (y > max) { best = i; max = y; }
    }
    return best;
}

static int space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

unsigned vxi_generate(const char *question, char *out, unsigned cap) {
    if (!out || !cap) return 0;
    out[0] = 0;
    if (!question || cap < 2) return 0;
    while (space(*question)) ++question;
    const char *end = question;
    while (*end) ++end;
    while (end > question && space(end[-1])) --end;
    static const char prefix[] = "User: ", suffix[] = "\nAssistant: ";
    char prompt[TIME];
    if (end == question || end - question >= (int)(TIME + 2 - sizeof prefix - sizeof suffix))
        return 0;
    unsigned p = 0;
    for (const char *s = prefix; *s; ++s) prompt[p++] = *s;
    while (question < end) {
        char c = *question++;
        prompt[p++] = c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c;
    }
    for (const char *s = suffix; *s; ++s) prompt[p++] = *s;
    double x[D], value;
    prefill(prompt, p, x);
    unsigned n = 0;
    while (p < TIME && n + 1 < cap && n < 120) {
        int tok = greedy(x, &value);
        if (tok == '\n') break;
        out[n++] = tok >= 32 && tok <= 126 ? tok : '?';
        if (++p < TIME && n + 1 < cap && n < 120) step(tok, p - 1, x);
    }
    out[n] = 0;
    return n;
}

int vxi_test(void) {
    /* Full-vocabulary, two-token regression includes a causal attention edge.
     * Reference: new MC8Browser(weights).prefill([85,115]) in engine.js. */
    double x[D], value;
    prefill("Us", 2, x);
    double target = sizeof(weight) == 2 ? 13.558697 : 13.554901;
    return greedy(x, &value) == 'v' && value > target - 0.001 && value < target + 0.001;
}
