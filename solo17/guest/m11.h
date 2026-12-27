#ifndef MC8_M11_H
#define MC8_M11_H
#include <stdint.h>

/* M12 software coprocessor. The original M11 C symbol names are retained
   for compatibility with the rest of the guest. Call only in the serialized kernel work loop,
   outside IRQ handlers. Event inputs are signed, raw Q16.16 words. */
enum { M11_ROWS = 8, M11_COLS = 8, M11_COMPONENTS = 16,
       M11_NODES = M11_ROWS * M11_COLS, M11_WORDS = M11_NODES * M11_COMPONENTS,
       M11_Q = 65536 };
void m11_init(void);
void m11_event(unsigned node, unsigned component, int value);
unsigned m11_ticks(void);
int m11_read(unsigned addr);
int m11_test(void);
void m11_command(const char *args);
/* M12 keeps an in-memory history of the live 64-node chip. A word is
   active at magnitude >= 0.25 Q16.16. Active nodes contain such a word.
   Energy is the sum of squares, rounded down to thousandths. */
enum { M11_SAMPLES = 1024 };
struct m11_metrics {
    unsigned tick, active_nodes, active_words, peak_word, peak_raw;
    unsigned samples, marked, mark_tick, changed_words;
    uint64_t energy_milli;
};
void m11_measure(struct m11_metrics *out);
void m11_mark(void);
int m12_rewind17(unsigned count);
void m12_rate17(unsigned hz,uint64_t now);
unsigned m12_hz17(void);
int m12_due17(uint64_t now);
void m12_tick17(uint64_t now);
int m12_baseline17(unsigned addr);
int m11_advance(unsigned steps); /* 1..1024, returns 0 for invalid counts */
int64_t m11_delta(unsigned addr); /* live minus mark, 0 if not marked */
int m11_history(unsigned age,unsigned addr); /* age zero = live, out of range = 0 */
/* A run stores one complete chip state. Inspect and set-baseline modes
   preserve the live trace. A restore starts a new trace at the saved tick. */
enum { M11_INSPECT16, M11_BASELINE16, M11_RESTORE16, M11_SIZE16=16+M11_WORDS*4 };
struct m11_run16 {
    unsigned tick, node, channel, changed, tag;
    unsigned peaks[M11_NODES];
};
int m11_pack16(uint8_t *out,unsigned cap,unsigned node,unsigned channel);
int m11_open16(const uint8_t *src,unsigned len,struct m11_run16 *out,unsigned action);
#endif
