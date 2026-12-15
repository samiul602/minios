/* =============================================================================
 * timer.c - Programmable Interval Timer (Intel 8253/8254 PIT).
 *
 * The PIT has an input clock of 1.193182 MHz. We program it to divide that
 * clock so it fires IRQ0 exactly TIMER_HZ (100) times per second. Every tick
 * is the "heartbeat" of the OS. In this stage it counts time and redraws
 * the uptime in the status bar. In stage 5 it will also drive the scheduler.
 * ========================================================================== */
#include "timer.h"
#include "idt.h"
#include "io.h"
#include "vga.h"
#include "lib.h"

static volatile uint32_t ticks = 0;

uint32_t timer_ticks(void) { return ticks; }

static regs_t *timer_handler(regs_t *r) {
    ticks++;
    if (ticks % 10 == 0) {               /* 10 times per second */
        char buf[64];
        uint32_t s = ticks / TIMER_HZ;
        snprintf(buf, sizeof buf, " MiniOS | uptime %02u:%02u:%02u | ticks %u ",
                 s / 3600, (s / 60) % 60, s % 60, ticks);
        vga_write_at(0, 0, buf, ATTR(WHITE, BLUE));
    }
    return r;
}

/* Wait for some milliseconds. "hlt" sleeps the CPU until the next interrupt,
 * so waiting costs (almost) no CPU - unlike a busy loop.                   */
void timer_wait(uint32_t ms) {
    uint32_t end = ticks + ms * TIMER_HZ / 1000;
    while ((int32_t)(ticks - end) < 0) __asm__ volatile ("hlt");
}

void timer_init(void) {
    uint32_t divisor = 1193182 / TIMER_HZ;
    outb(0x43, 0x36);                       /* channel 0, square wave mode */
    outb(0x40, divisor & 0xFF);
    outb(0x40, (divisor >> 8) & 0xFF);
    irq_install(0, timer_handler);
}
