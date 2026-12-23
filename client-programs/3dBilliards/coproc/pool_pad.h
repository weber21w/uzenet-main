/*
 * pool_pad.h - Dual-port SNES Joypad + SNES Mouse + Uzebus PS/2 Set-2 Keyboard.
 */
#ifndef POOL_PAD_H
#define POOL_PAD_H

#include <stdint.h>

#ifndef BTN_B
#define BTN_B       (1u << 0)
#define BTN_Y       (1u << 1)
#define BTN_SELECT  (1u << 2)
#define BTN_START   (1u << 3)
#define BTN_UP      (1u << 4)
#define BTN_DOWN    (1u << 5)
#define BTN_LEFT    (1u << 6)
#define BTN_RIGHT   (1u << 7)
#define BTN_A       (1u << 8)
#define BTN_X       (1u << 9)
#define BTN_SL      (1u << 10)
#define BTN_SR      (1u << 11)
#endif

#define POOL_KEY_ENTER     0x0Au
#define POOL_KEY_BACKSPACE 0x08u
#define POOL_KEY_ESC       0x1Bu
#define POOL_KEY_TAB       0x09u
#define POOL_KEY_UP        0x81u
#define POOL_KEY_DOWN      0x82u
#define POOL_KEY_LEFT      0x83u
#define POOL_KEY_RIGHT     0x84u

typedef struct {
    uint16_t p1_held;
    uint16_t p2_held;
    uint16_t kbd_held;     /* held gameplay keys when not typing chat */
    uint8_t  kbd_probed;   /* 1 once Uzebus keyboard seen on Port 2 -> isolates P2 pad */
    uint8_t  mouse_present;
    int8_t   mouse_dx;
    int8_t   mouse_dy;
    uint8_t  mouse_btn;
    uint8_t  key_char;     /* ASCII or POOL_KEY_* press event this frame (0=none) */
} PoolPadState;

void pool_pad_init(void);
void pool_pad_poll(PoolPadState *st, uint8_t chat_typing);

#endif /* POOL_PAD_H */
