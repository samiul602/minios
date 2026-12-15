/* vga.h - VGA text mode driver (80 x 25 characters). */
#ifndef VGA_H
#define VGA_H
#include <stdint.h>

#define VGA_WIDTH  80
#define VGA_HEIGHT 25

/* The 16 VGA colours */
enum {
    BLACK = 0, BLUE, GREEN, CYAN, RED, MAGENTA, BROWN, LIGHT_GREY,
    DARK_GREY, LIGHT_BLUE, LIGHT_GREEN, LIGHT_CYAN, LIGHT_RED,
    LIGHT_MAGENTA, YELLOW, WHITE
};
#define ATTR(fg, bg) ((uint8_t)((fg) | ((bg) << 4)))

void vga_init(void);
void vga_clear(void);                    /* clear the console area      */
void vga_putc(char c);                   /* print at the cursor         */
void vga_puts(const char *s);
void vga_set_color(uint8_t fg, uint8_t bg);
void vga_backspace(void);
/* Direct drawing, without moving the cursor (used by dashboard/status). */
void vga_put_at(int x, int y, char c, uint8_t attr);
void vga_write_at(int x, int y, const char *s, uint8_t attr);
void vga_fill_row(int y, char c, uint8_t attr);
void vga_hide_cursor(int hide);

#endif
