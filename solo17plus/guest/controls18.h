#ifndef CONTROLS18_H
#define CONTROLS18_H
struct option18 {
    char magic[4],desk[3][17],folder[3][48];
    unsigned char light,wide,still,bar,screen,memory,space,interval;
};
extern struct option18 ui18;
void start18(void);
int persist18(void);
void tick18(void);
void render_size18(unsigned);
int pool18(unsigned);
unsigned used18(void);
int resume18(int);
int guest_file_change18(void);
#endif
