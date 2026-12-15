/* =============================================================================
 * kernel.c - STAGE 2: VGA driver + keyboard.
 *
 * Now we have real drivers:
 *   vga.c      : colours, scrolling, hardware cursor, kprintf()
 *   keyboard.c : reads key presses from the PS/2 controller (polling)
 * kernel_main() shows a banner and then runs a tiny "echo" loop:
 * you type a line, press Enter, and the kernel prints it back.
 * ========================================================================== */
#include <stdint.h>
#include "vga.h"
#include "lib.h"
#include "keyboard.h"

#define MULTIBOOT_MAGIC 0x2BADB002

extern uint8_t kernel_start[], kernel_end[];   /* from linker.ld */

/* Read one line from the keyboard, with backspace support. */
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

void kernel_main(uint32_t magic, void *multiboot_info) {
    (void)multiboot_info;
    vga_init();
    vga_write_at(0, 0, " MiniOS - stage 2: VGA driver + keyboard", ATTR(WHITE, BLUE));

    vga_set_color(LIGHT_CYAN, BLACK);
    kprintf("MiniOS v0.2\n\n");
    vga_set_color(LIGHT_GREY, BLACK);

    if (magic != MULTIBOOT_MAGIC) panic("Not loaded by a Multiboot bootloader");
    kprintf("Kernel loaded at 0x%x - 0x%x (%u KB)\n", (uint32_t)kernel_start,
            (uint32_t)kernel_end, (uint32_t)(kernel_end - kernel_start) / 1024);
    kprintf("kprintf test: decimal %d, hex 0x%x, string '%s', padded [%5d]\n\n",
            -42, 0xB8000, "hello", 7);

    /* Show all 16 VGA colours */
    for (int c = 0; c < 16; c++) {
        vga_set_color(c, c == BLACK ? DARK_GREY : BLACK);
        kprintf(" %d ", c);
    }
    vga_set_color(LIGHT_GREY, BLACK);
    kprintf("\n\nType something and press Enter (keyboard is POLLED in this stage).\n\n");

    char line[78];
    for (;;) {
        vga_set_color(LIGHT_GREEN, BLACK); vga_puts("echo> ");
        vga_set_color(LIGHT_GREY, BLACK);
        read_line(line, sizeof line);
        vga_set_color(YELLOW, BLACK);
        kprintf("you typed: %s  (%u characters)\n", line, (uint32_t)strlen(line));
        vga_set_color(LIGHT_GREY, BLACK);
    }
}
