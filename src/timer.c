/* =============================================================================
 * timer.c - Programmable Interval Timer (Intel 8253/8254 PIT).
 *
 * The PIT has an input clock of 1.193182 MHz. We program it to divide that
 * clock so it fires IRQ0 exactly TIMER_HZ (100) times per second. Every tick
 * is the "heartbeat" of the OS: it drives time keeping AND preemptive
 * scheduling (the scheduler can take the CPU away from a running task).
 * ========================================================================== */
#include "timer.h"
#include "idt.h"
#include "io.h"
#include "task.h"

static volatile uint32_t ticks = 0;

uint32_t timer_ticks(void) { return ticks; }

static regs_t *timer_handler(regs_t *r) {
    ticks++;
    return scheduler_tick(r);    /* may switch to another task */
}

void timer_init(void) {
    uint32_t divisor = 1193182 / TIMER_HZ;
    outb(0x43, 0x36);                       /* channel 0, square wave mode */
    outb(0x40, divisor & 0xFF);
    outb(0x40, (divisor >> 8) & 0xFF);
    irq_install(0, timer_handler);
}
