/* =============================================================================
 * keyboard.c - PS/2 keyboard driver, STAGE 2: POLLING.
 *
 * The keyboard controller (Intel 8042) has two I/O ports:
 *   0x64 = status register : bit 0 is 1 when a byte is waiting for us
 *   0x60 = data register   : the "scancode" of the key event
 *
 * Every key press sends a "make" code, every release a "break" code
 * (make code + 0x80). We translate scancodes (set 1, US layout) to ASCII.
 *
 * In this stage we have NO interrupts yet, so kbd_getchar() keeps asking
 * the controller "is there a key?" in a loop - this is called POLLING and
 * wastes 100% CPU. In stage 3 we replace it with an interrupt (IRQ1).
 * ========================================================================== */
#include "keyboard.h"
#include "io.h"

static int shift = 0, caps = 0, extended = 0;

static const char map_normal[128] = {
    0, 27, '1','2','3','4','5','6','7','8','9','0','-','=', '\b',
    '\t','q','w','e','r','t','y','u','i','o','p','[',']','\n',
    0, 'a','s','d','f','g','h','j','k','l',';','\'','`',
    0, '\\','z','x','c','v','b','n','m',',','.','/', 0,
    '*', 0, ' '
};
static const char map_shift[128] = {
    0, 27, '!','@','#','$','%','^','&','*','(',')','_','+', '\b',
    '\t','Q','W','E','R','T','Y','U','I','O','P','{','}','\n',
    0, 'A','S','D','F','G','H','J','K','L',':','"','~',
    0, '|','Z','X','C','V','B','N','M','<','>','?', 0,
    '*', 0, ' '
};

/* Turn one scancode into a key, or -1 if it is not a printable key press. */
static int translate(uint8_t sc) {
    if (sc == 0xE0) { extended = 1; return -1; }           /* arrow keys etc. */
    if (extended) {
        extended = 0;
        if (sc == 0x48) return KEY_UP;
        if (sc == 0x50) return KEY_DOWN;
        if (sc == 0x4B) return KEY_LEFT;
        if (sc == 0x4D) return KEY_RIGHT;
        return -1;
    }
    if (sc == 0x2A || sc == 0x36) { shift = 1; return -1; }  /* shift down */
    if (sc == 0xAA || sc == 0xB6) { shift = 0; return -1; }  /* shift up   */
    if (sc == 0x3A) { caps = !caps; return -1; }             /* caps lock  */
    if (sc & 0x80) return -1;                                /* key release*/

    char c = shift ? map_shift[sc] : map_normal[sc];
    if (caps && c >= 'a' && c <= 'z') c -= 32;
    else if (caps && c >= 'A' && c <= 'Z') c += 32;
    return c ? (uint8_t)c : -1;
}

int kbd_poll(void) {
    while (inb(0x64) & 1) {             /* is a byte waiting? */
        int c = translate(inb(0x60));
        if (c >= 0) return c;
    }
    return -1;
}

int kbd_getchar(void) {
    int c;
    while ((c = kbd_poll()) < 0) { }    /* busy-wait (polling) */
    return c;
}
