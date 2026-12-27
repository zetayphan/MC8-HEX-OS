#ifndef MC8_RENDER13_H
#define MC8_RENDER13_H
/* Bounded page of <=262144 source bytes. Caller supplies a terminated buffer
   that is valid up to the next render13_load call. plain=1 for plain text. */
void render13_load(const char *source,unsigned bytes,int plain);
const char *render13_title(void); /* empty if none */
unsigned render13_links(void);
const char *render13_href(unsigned i); /* zero-based index, raw relative or absolute, or NULL */
void render13_draw(int x,int y,int width,int height); /* document viewport only */
int render13_pick(int x,int y,int width,int height); /* viewport-relative, returns zero-based link or -1 */
void render13_scroll(int pixels); /* clamp to document */
int render13_y(void);
int render13_height(void);
int render13_find(const char *text); /* ASCII case-insensitive. Repeat for next match. */
int render13_anchor(const char *id); /* id or #id, case-sensitive, URL escaped allowed */
#endif
