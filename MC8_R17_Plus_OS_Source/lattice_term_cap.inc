/* Keep application output composable without redirecting kernel or IRQ output. */
enum { TP_CAP=131073 };
static struct {unsigned len,overflow;char text[TP_CAP];} tp_buf[2];
static unsigned tp_capture;
static void tp_put(char c) {
    if(!tp_capture){putc(c);return;}
    unsigned b=tp_capture-1;
    if(tp_buf[b].len>=TP_CAP-1){tp_buf[b].overflow=1;return;}
    tp_buf[b].text[tp_buf[b].len++]=c;
    tp_buf[b].text[tp_buf[b].len]=0;
}
static void tp_text(const char *s){while(*s)tp_put(*s++);}
static void tp_uint(uint64_t x){if(x>=10)tp_uint(x/10);tp_put('0'+x%10);}
static void tp_flush(const char *s){print(s);}
#undef putc
#define putc tp_put
#define print tp_text
#define print_num tp_uint
