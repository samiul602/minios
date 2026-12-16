/* lib.h - small replacements for the C standard library (we have no libc!) */
#ifndef LIB_H
#define LIB_H
#include <stdint.h>
#include <stddef.h>
#include <stdarg.h>

void  *memset(void *dst, int v, size_t n);
void  *memcpy(void *dst, const void *src, size_t n);
size_t strlen(const char *s);
int    strcmp(const char *a, const char *b);
int    strncmp(const char *a, const char *b, size_t n);
char  *strcpy(char *dst, const char *src);
char  *strncpy(char *dst, const char *src, size_t n);
int    atoi(const char *s);

/* printf-like formatting: %d %u %x %s %c %% with optional width,
 * '-' (left align) and '0' (zero pad). Example: kprintf("%-8s|%5d", s, n) */
int  vsnprintf(char *buf, size_t size, const char *fmt, va_list ap);
int  snprintf(char *buf, size_t size, const char *fmt, ...);
void kprintf(const char *fmt, ...);

/* Kernel event log: short messages shown in the dashboard. */
#define EVENT_COUNT 3
void klog_event(const char *msg);
const char *klog_get(int i);      /* 0 = newest */
extern volatile int dashboard_active;

/* Print a red "kernel panic" message and stop the machine. */
void panic(const char *msg);

#endif
