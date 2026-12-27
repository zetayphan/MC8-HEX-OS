#ifndef MC8_STUDIO_H
#define MC8_STUDIO_H
/* Shell-thread service. Public outputs are stable until another successful run. */
void studio_command(const char *args);
void studio_app(const char *name, const unsigned char *buf, unsigned n);
int studio_test(void);
unsigned studio_cell_count(void);
unsigned studio_columns(void);
unsigned studio_byte(unsigned cell, unsigned offset);
unsigned studio_generation(void);
#endif
