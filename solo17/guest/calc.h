#ifndef MC8_CALC_H
#define MC8_CALC_H
/* Freestanding VXi8 procedure engine. Input is a NUL-terminated ASCII line.
   A 2800-byte destination holds even the 2568 digits of factorial 1000.
   Failure returns zero and supplies an error string when space permits. */
#define CALC_CAP 2800
int calc_eval(const char *expression, char *out, unsigned cap);
int calc_test(void);
int calc_result(double,char *,unsigned);
double calc_floor(double);
double calc_power(double,double);
#endif
