/* =============================================================================
 * kernel.c - STAGE 3: GDT, IDT, interrupts and the timer.
 *
 * New in this stage:
 *   gdt.c          : Global Descriptor Table (flat memory segments)
 *   idt.c          : Interrupt Descriptor Table + PIC remapping
 *   interrupts.asm : assembly entry stubs for every interrupt
 *   timer.c        : PIT timer, 100 interrupts per second
 *   keyboard.c     : now INTERRUPT driven (IRQ1) instead of polling
 *
 * The status bar on top is redrawn by the TIMER INTERRUPT, so it keeps
 * counting even while the kernel is waiting for you to type.
 * Try the commands: uptime, wait, div0, help
 * ========================================================================== */
#include <stdint.h>
#include "vga.h"
#include "lib.h"
#include "gdt.h"
#include "idt.h"
#include "timer.h"
#include "keyboard.h"

#define MULTIBOOT_MAGIC 0x2BADB002

static void ok(const char *what) {
    vga_set_color(WHITE, BLACK);       vga_puts("[ ");
    vga_set_color(LIGHT_GREEN, BLACK); vga_puts("OK");
    vga_set_color(WHITE, BLACK);       vga_puts(" ] ");
    vga_set_color(LIGHT_GREY, BLACK);
    vga_puts(what); vga_putc('\n');
}

static void read_line(char *line, int max) {
    int len = 0;
    for (;;) {
        int c = kbd_getchar();
        if (c == '\n') { vga_putc('\n'); break; }
        if (c == '\b') {
            if (len > 0) { len--; vga_backspace(); }
        } else if (c >= 32 && c < 127 && len < max - 1) {
            line[len++] = (char)c;
            vga_putc((char)c);
        }
    }
    line[len] = 0;
}

static void run_command(const char *cmd) {
    if (strcmp(cmd, "help") == 0) {
        kprintf("commands: help, uptime, wait (sleep 3 s), div0 (CPU exception)\n");
    } else if (strcmp(cmd, "uptime") == 0) {
        uint32_t t = timer_ticks();
        kprintf("%u ticks = %u.%02u seconds since boot\n", t, t / TIMER_HZ, t % TIMER_HZ);
    } else if (strcmp(cmd, "wait") == 0) {
        kprintf("sleeping 3 seconds with hlt (watch the status bar)...\n");
        timer_wait(3000);
        kprintf("done\n");
    } else if (strcmp(cmd, "div0") == 0) {
        volatile int zero = 0;
        kprintf("dividing by zero...\n");
        kprintf("%d\n", 10 / zero);          /* CPU raises exception 0 */
    } else if (*cmd) {
        kprintf("unknown command '%s' - type 'help'\n", cmd);
    }
}

void kernel_main(uint32_t magic, void *multiboot_info) {
    (void)multiboot_info;
    vga_init();
    vga_write_at(0, 0, " MiniOS booting...", ATTR(WHITE, BLUE));
    vga_set_color(LIGHT_CYAN, BLACK);
    kprintf("MiniOS v0.3 - stage 3: interrupts and timer\n\n");
    vga_set_color(LIGHT_GREY, BLACK);

    if (magic != MULTIBOOT_MAGIC) panic("Not loaded by a Multiboot bootloader");

    gdt_init();      ok("GDT: flat code/data segments loaded");
    idt_init();      ok("IDT: 32 exceptions + 16 IRQs, PIC remapped");
    timer_init();    ok("PIT timer: 100 Hz");
    keyboard_init(); ok("PS/2 keyboard driver (IRQ1)");

    __asm__ volatile ("sti");    /* enable interrupts: timer starts ticking */
    ok("Interrupts enabled (sti)");

    kprintf("\nType 'help'. The status bar is updated by the timer interrupt.\n\n");
    char line[78];
    for (;;) {
        vga_set_color(LIGHT_GREEN, BLACK); vga_puts("minios> ");
        vga_set_color(LIGHT_GREY, BLACK);
        read_line(line, sizeof line);
        run_command(line);
    }
}
