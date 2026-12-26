/*
 * snes_pad.h - Dual-port SNES Joypad + SNES Mouse + PS/2 Keyboard driver.
 */
#ifndef ALCH_SNES_PAD_H
#define ALCH_SNES_PAD_H

#include <stdint.h>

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
#define BTN_L       (1u << 10)
#define BTN_R       (1u << 11)

#define MOUSE_BTN_LEFT   (1u << 0)
#define MOUSE_BTN_RIGHT  (1u << 1)

#define KEY_BACKSPACE    8u
#define KEY_TAB          9u
#define KEY_ENTER        13u
#define KEY_ESC          27u
#define KEY_UP           128u
#define KEY_DOWN         129u
#define KEY_LEFT         130u
#define KEY_RIGHT        131u

typedef struct {
    uint16_t held;
    uint16_t pressed;
    uint16_t released;

    uint8_t  mouse_present;
    int8_t   mouse_dx;
    int8_t   mouse_dy;
    uint8_t  mouse_btn_held;
    uint8_t  mouse_btn_pressed;

    uint8_t  key;
    uint8_t  kbd_move_held; /* bit0=U, bit1=D, bit2=L, bit3=R held via WASD/Arrows */
    uint8_t  kbd_act_held;  /* bit0=Space/J, bit1=K/F */
} SnesPadState;

void snes_pad_init(void);
void snes_pad_poll(SnesPadState *pad);

#endif /* ALCH_SNES_PAD_H */
