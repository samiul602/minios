/* keyboard.h - PS/2 keyboard driver (stage 2: POLLING version). */
#ifndef KEYBOARD_H
#define KEYBOARD_H
/* Special key codes returned by kbd_getchar() */
#define KEY_UP    0x80
#define KEY_DOWN  0x81
#define KEY_LEFT  0x82
#define KEY_RIGHT 0x83

int kbd_poll(void);       /* returns a key, or -1 if none (non-blocking) */
int kbd_getchar(void);    /* waits until a key is pressed                */
#endif
