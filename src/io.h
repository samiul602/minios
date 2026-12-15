/* io.h - tiny helpers to talk to hardware through x86 I/O ports. */
#ifndef IO_H
#define IO_H
#include <stdint.h>

/* Write one byte to an I/O port (e.g. PIC, PIT, VGA cursor). */
static inline void outb(uint16_t port, uint8_t val) {
    __asm__ volatile ("outb %0, %1" : : "a"(val), "Nd"(port));
}

/* Read one byte from an I/O port (e.g. keyboard scancode). */
static inline uint8_t inb(uint16_t port) {
    uint8_t ret;
    __asm__ volatile ("inb %1, %0" : "=a"(ret) : "Nd"(port));
    return ret;
}

static inline void outw(uint16_t port, uint16_t val) {
    __asm__ volatile ("outw %0, %1" : : "a"(val), "Nd"(port));
}

/* A very short delay: writing to unused port 0x80 takes ~1 microsecond. */
static inline void io_wait(void) { outb(0x80, 0); }

/* Interrupt control.
 * irq_save() disables interrupts and returns the old state, irq_restore()
 * puts it back. We use this pair as our "lock" around shared data: on a
 * single CPU, if interrupts are off, the scheduler cannot switch tasks.  */
static inline uint32_t irq_save(void) {
    uint32_t flags;
    __asm__ volatile ("pushf; pop %0; cli" : "=r"(flags) : : "memory");
    return flags;
}
static inline void irq_restore(uint32_t flags) {
    if (flags & 0x200) __asm__ volatile ("sti" : : : "memory");
}
static inline void hlt(void) { __asm__ volatile ("hlt"); }

#endif
