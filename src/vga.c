/* =============================================================================
 * vga.c - Text output.
 *
 * In VGA text mode the screen is a 80x25 array of 16-bit cells located at
 * physical address 0xB8000. Each cell = 1 byte ASCII character + 1 byte
 * colour attribute (4 bits foreground, 4 bits background). Writing to that
 * memory immediately changes what is on screen - no driver calls needed!
 *
 * Row 0 is reserved for the status bar, so the console scrolls rows 1..24.
 * ========================================================================== */
#include "vga.h"
#include "io.h"

#define FIRST_ROW 1            /* row 0 = status bar */

static volatile uint16_t *const vga = (uint16_t *)0xB8000;
static int cur_x = 0, cur_y = FIRST_ROW;
static uint8_t color = ATTR(LIGHT_GREY, BLACK);

static inline uint16_t cell(char c, uint8_t attr) {
    return (uint16_t)(uint8_t)c | ((uint16_t)attr << 8);
}

/* Move the blinking hardware cursor through the VGA controller ports. */
static void update_cursor(void) {
    uint16_t pos = cur_y * VGA_WIDTH + cur_x;
    outb(0x3D4, 0x0F); outb(0x3D5, (uint8_t)(pos & 0xFF));
    outb(0x3D4, 0x0E); outb(0x3D5, (uint8_t)(pos >> 8));
}

void vga_hide_cursor(int hide) {
    outb(0x3D4, 0x0A);
    outb(0x3D5, hide ? 0x20 : 0x0E);   /* bit 5 = cursor disabled */
    if (!hide) { outb(0x3D4, 0x0B); outb(0x3D5, 0x0F); }
}

void vga_set_color(uint8_t fg, uint8_t bg) { color = ATTR(fg, bg); }

void vga_clear(void) {
    for (int y = FIRST_ROW; y < VGA_HEIGHT; y++)
        for (int x = 0; x < VGA_WIDTH; x++)
            vga[y * VGA_WIDTH + x] = cell(' ', color);
    cur_x = 0; cur_y = FIRST_ROW;
    update_cursor();
}

void vga_init(void) {
    vga_clear();
    vga_fill_row(0, ' ', ATTR(WHITE, BLUE));
    vga_hide_cursor(0);
}

/* Scroll the console one line up when we reach the bottom. */
static void scroll(void) {
    for (int y = FIRST_ROW; y < VGA_HEIGHT - 1; y++)
        for (int x = 0; x < VGA_WIDTH; x++)
            vga[y * VGA_WIDTH + x] = vga[(y + 1) * VGA_WIDTH + x];
    for (int x = 0; x < VGA_WIDTH; x++)
        vga[(VGA_HEIGHT - 1) * VGA_WIDTH + x] = cell(' ', color);
    cur_y = VGA_HEIGHT - 1;
}

void vga_putc(char c) {
    uint32_t f = irq_save();
    if (c == '\n') {
        cur_x = 0; cur_y++;
    } else if (c == '\r') {
        cur_x = 0;
    } else if (c == '\t') {
        cur_x = (cur_x + 4) & ~3;
    } else {
        vga[cur_y * VGA_WIDTH + cur_x] = cell(c, color);
        cur_x++;
    }
    if (cur_x >= VGA_WIDTH) { cur_x = 0; cur_y++; }
    if (cur_y >= VGA_HEIGHT) scroll();
    update_cursor();
    irq_restore(f);
}

void vga_backspace(void) {
    if (cur_x > 0) cur_x--;
    else if (cur_y > FIRST_ROW) { cur_y--; cur_x = VGA_WIDTH - 1; }
    vga[cur_y * VGA_WIDTH + cur_x] = cell(' ', color);
    update_cursor();
}

void vga_puts(const char *s) { while (*s) vga_putc(*s++); }

void vga_put_at(int x, int y, char c, uint8_t attr) {
    if (x >= 0 && x < VGA_WIDTH && y >= 0 && y < VGA_HEIGHT)
        vga[y * VGA_WIDTH + x] = cell(c, attr);
}

void vga_write_at(int x, int y, const char *s, uint8_t attr) {
    while (*s && x < VGA_WIDTH) vga_put_at(x++, y, *s++, attr);
}

void vga_fill_row(int y, char c, uint8_t attr) {
    for (int x = 0; x < VGA_WIDTH; x++) vga_put_at(x, y, c, attr);
}
