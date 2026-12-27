#ifndef MC8_VXI_H
#define MC8_VXI_H

/* Single-threaded kernel service. Keep calls in the shell, outside IRQs.
 * vxi_generate uses greedy byte decoding with binary16 parameters. cap includes NUL.
 * Rounding may change predictions compared with the JS binary32 checkpoint.
 * A prompt of 142 bytes or more after trimming does not fit the 160-byte context.
 * The result is the printable byte count (zero on invalid or empty output).
 * vxi_score ranks one-byte choices after a raw, nonempty context of <=160 bytes.
 * It returns the winning index into candidates, or -1 on invalid input. */
unsigned vxi_generate(const char *question, char *out, unsigned cap);
int vxi_score(const char *context, const char *candidates);
int vxi_test(void);

#endif
