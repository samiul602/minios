/* =============================================================================
 * kernel.c - STAGE 1: the smallest possible kernel.
 *
 * boot.asm sets up a stack and calls kernel_main(). There is no C library,
 * no printf, nothing - so we write characters DIRECTLY into VGA text memory
 * at physical address 0xB8000. Each screen cell is 2 bytes:
 *     low byte  = ASCII character
 *     high byte = colour (4 bits background, 4 bits foreground)
 * In later stages this file grows into the real kernel_main().
 * ========================================================================== */
#include <stdint.h>

#define MULTIBOOT_MAGIC 0x2BADB002      /* value GRUB puts in EAX */

static volatile uint16_t *const vga = (uint16_t *)0xB8000;

/* Write a string at column x, row y with the given colour attribute. */
static void write_at(int x, int y, const char *s, uint8_t color) {
    while (*s) {
        vga[y * 80 + x] = (uint16_t)(uint8_t)*s | ((uint16_t)color << 8);
        s++; x++;
    }
}

void kernel_main(uint32_t magic, void *multiboot_info) {
    (void)multiboot_info;

    /* Clear the screen: 80 x 25 cells of ' ' with grey-on-black */
    for (int i = 0; i < 80 * 25; i++) vga[i] = (uint16_t)' ' | (0x07 << 8);

    write_at(0, 0, " MiniOS - stage 1: booting works!                                              ", 0x1F);
    write_at(2, 2, "Hello from my own kernel!", 0x0A);       /* light green */
    write_at(2, 4, "GRUB loaded us at 1 MB, boot.asm made a stack, and now", 0x07);
    write_at(2, 5, "this C code writes straight into VGA memory at 0xB8000.", 0x07);

    if (magic == MULTIBOOT_MAGIC)
        write_at(2, 7, "Multiboot magic OK (0x2BADB002)", 0x0B);   /* cyan */
    else
        write_at(2, 7, "ERROR: not loaded by a Multiboot bootloader", 0x0C);

    /* Nothing else to do yet: halt the CPU forever. */
    for (;;) __asm__ volatile ("cli; hlt");
}
