/* lib.c - string functions and a minimal printf for the kernel. */
#include "lib.h"
#include "vga.h"
#include "io.h"

void *memset(void *dst, int v, size_t n) {
    uint8_t *d = dst;
    while (n--) *d++ = (uint8_t)v;
    return dst;
}
void *memcpy(void *dst, const void *src, size_t n) {
    uint8_t *d = dst; const uint8_t *s = src;
    while (n--) *d++ = *s++;
    return dst;
}
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) { a++; b++; }
    return (uint8_t)*a - (uint8_t)*b;
}
int strncmp(const char *a, const char *b, size_t n) {
    while (n && *a && *a == *b) { a++; b++; n--; }
    return n ? (uint8_t)*a - (uint8_t)*b : 0;
}
char *strcpy(char *d, const char *s) { char *r = d; while ((*d++ = *s++)); return r; }
char *strncpy(char *d, const char *s, size_t n) {
    size_t i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = 0;
    return d;
}
int atoi(const char *s) {
    int n = 0, neg = 0;
    while (*s == ' ') s++;
    if (*s == '-') { neg = 1; s++; }
    while (*s >= '0' && *s <= '9') n = n * 10 + (*s++ - '0');
    return neg ? -n : n;
}

/* ---- formatting --------------------------------------------------------- */
typedef struct { char *buf; size_t size, pos; } out_t;

static void out_ch(out_t *o, char c) {
    if (o->pos + 1 < o->size) o->buf[o->pos] = c;
    o->pos++;
}

static void out_num(out_t *o, uint32_t v, int base, int neg,
                    int width, int left, char pad) {
    char tmp[12]; int n = 0;
    const char *digits = "0123456789abcdef";
    do { tmp[n++] = digits[v % base]; v /= base; } while (v);
    if (neg) tmp[n++] = '-';
    int fill = width > n ? width - n : 0;
    if (!left) while (fill--) out_ch(o, pad);
    while (n--) out_ch(o, tmp[n]);
    if (left) while (fill-- > 0) out_ch(o, ' ');
}

int vsnprintf(char *buf, size_t size, const char *fmt, va_list ap) {
    out_t o = { buf, size, 0 };
    for (; *fmt; fmt++) {
        if (*fmt != '%') { out_ch(&o, *fmt); continue; }
        fmt++;
        int left = 0, width = 0; char pad = ' ';
        if (*fmt == '-') { left = 1; fmt++; }
        if (*fmt == '0') { pad = '0'; fmt++; }
        while (*fmt >= '0' && *fmt <= '9') width = width * 10 + (*fmt++ - '0');
        switch (*fmt) {
        case 'd': { int v = va_arg(ap, int);
                    out_num(&o, v < 0 ? -v : v, 10, v < 0, width, left, pad); break; }
        case 'u': out_num(&o, va_arg(ap, uint32_t), 10, 0, width, left, pad); break;
        case 'x': out_num(&o, va_arg(ap, uint32_t), 16, 0, width, left, pad); break;
        case 'c': out_ch(&o, (char)va_arg(ap, int)); break;
        case 's': {
            const char *s = va_arg(ap, const char *);
            if (!s) s = "(null)";
            int len = strlen(s), fill = width > len ? width - len : 0;
            if (!left) while (fill--) out_ch(&o, ' ');
            while (*s) out_ch(&o, *s++);
            if (left) while (fill-- > 0) out_ch(&o, ' ');
            break; }
        case '%': out_ch(&o, '%'); break;
        default:  out_ch(&o, *fmt); break;
        }
    }
    if (size) buf[o.pos < size ? o.pos : size - 1] = 0;
    return o.pos;
}

int snprintf(char *buf, size_t size, const char *fmt, ...) {
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    return n;
}

void kprintf(const char *fmt, ...) {
    char buf[256];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    vga_puts(buf);
}

/* ---- event log (ring buffer of the last EVENT_COUNT messages) ---------- */
static char events[EVENT_COUNT][80];
static int  event_pos = 0;
volatile int dashboard_active = 0;

void klog_event(const char *msg) {
    uint32_t f = irq_save();
    strncpy(events[event_pos % EVENT_COUNT], msg, 79);
    event_pos++;
    irq_restore(f);
}
const char *klog_get(int i) {
    if (i >= event_pos || i >= EVENT_COUNT) return "";
    return events[(event_pos - 1 - i) % EVENT_COUNT];
}

void panic(const char *msg) {
    __asm__ volatile ("cli");
    for (int y = 1; y < VGA_HEIGHT; y++) vga_fill_row(y, ' ', ATTR(WHITE, RED));
    vga_write_at(2, 3, "*** KERNEL PANIC ***", ATTR(YELLOW, RED));
    vga_write_at(2, 5, msg, ATTR(WHITE, RED));
    vga_write_at(2, 7, "The system has been halted.", ATTR(WHITE, RED));
    for (;;) hlt();
}
