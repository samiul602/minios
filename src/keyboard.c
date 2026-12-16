/* =============================================================================
 * keyboard.c - PS/2 keyboard driver.
 *
 * When a key is pressed or released the keyboard controller raises IRQ1 and
 * we read a "scancode" from port 0x60. We translate scancodes (set 1, US
 * layout) to ASCII and put them into a circular buffer.
 *
 * A task that wants input and finds the buffer empty is put into the
 * BLOCKED state, so it uses NO CPU while waiting. The interrupt handler wakes
 * it up when a key arrives. This is exactly how real OSes do blocking I/O.
 * ========================================================================== */
#include "keyboard.h"
#include "idt.h"
#include "io.h"
#include "task.h"

#define BUF_SIZE 128
static volatile char buf[BUF_SIZE];
static volatile int head = 0, tail = 0;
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

static void push_key(char c) {
    int next = (head + 1) % BUF_SIZE;
    if (next != tail) { buf[head] = c; head = next; }   /* drop if full */
}

static regs_t *keyboard_handler(regs_t *r) {
    uint8_t sc = inb(0x60);

    if (sc == 0xE0) { extended = 1; return r; }         /* arrow keys etc. */
    if (extended) {
        extended = 0;
        if      (sc == 0x48) push_key((char)KEY_UP);
        else if (sc == 0x50) push_key((char)KEY_DOWN);
        else if (sc == 0x4B) push_key((char)KEY_LEFT);
        else if (sc == 0x4D) push_key((char)KEY_RIGHT);
        task_wake_keyboard();
        return r;
    }
    if (sc == 0x2A || sc == 0x36) { shift = 1; return r; }  /* shift down */
    if (sc == 0xAA || sc == 0xB6) { shift = 0; return r; }  /* shift up   */
    if (sc == 0x3A) { caps = !caps; return r; }             /* caps lock  */
    if (sc & 0x80) return r;                                /* key release*/

    char c = shift ? map_shift[sc] : map_normal[sc];
    if (caps && c >= 'a' && c <= 'z') c -= 32;
    else if (caps && c >= 'A' && c <= 'Z') c += 32;
    if (c) {
        push_key(c);
        task_wake_keyboard();      /* unblock tasks waiting for input */
    }
    return r;
}

int kbd_poll(void) {
    uint32_t f = irq_save();
    int c = -1;
    if (tail != head) { c = (uint8_t)buf[tail]; tail = (tail + 1) % BUF_SIZE; }
    irq_restore(f);
    return c;
}

int kbd_getchar(void) {
    for (;;) {
        int c = kbd_poll();
        if (c >= 0) return c;
        /* Check-and-sleep must be atomic, otherwise a key could arrive
         * between the check and the sleep and we would miss the wake-up. */
        uint32_t f = irq_save();
        if (head == tail) task_block_keyboard();  /* sleep until IRQ1 */
        irq_restore(f);
    }
}

void keyboard_init(void) { irq_install(1, keyboard_handler); }
