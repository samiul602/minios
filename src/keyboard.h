#ifndef KEYBOARD_H
#define KEYBOARD_H
/* Special key codes returned by kbd_getchar() */
#define KEY_UP    0x80
#define KEY_DOWN  0x81
#define KEY_LEFT  0x82
#define KEY_RIGHT 0x83

void keyboard_init(void);
int  kbd_getchar(void);     /* blocks the calling task until a key arrives */
int  kbd_poll(void);        /* returns a key, or -1 if none (non-blocking) */
#endif
