/*
 * snes_pad.h - Uzebox dual-port SNES Joypad + SNES Mouse + Uzebus PS/2 Keyboard driver.
 *
 * Supports Shift modifier for full lowercase/uppercase & URL punctuation on PS/2 keyboard,
 * and automatic dual-mode (192x144 / 224x144) mouse coordinate clamping.
 */
#ifndef SNES_PAD_H
#define SNES_PAD_H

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

/* Decoded special PS/2 keys (printable ASCII is 0x20..0x7E) */
#define KEY_BACKSPACE    8u
#define KEY_TAB          9u
#define KEY_ENTER        13u
#define KEY_ESC          27u
#define KEY_UP           128u
#define KEY_DOWN         129u
#define KEY_LEFT         130u
#define KEY_RIGHT        131u
#define KEY_PGUP         132u
#define KEY_PGDN         133u

typedef struct {
    uint16_t held;
    uint16_t pressed;
    uint16_t released;

    uint8_t  mouse_present;
    uint8_t  mouse_moved;
    uint8_t  mouse_x;        /* 0..191 (Mode 0) or 0..223 (Mode 1) */
    uint8_t  mouse_y;        /* 0..143 */
    uint8_t  mouse_btn_held;
    uint8_t  mouse_btn_pressed;

    uint8_t  key;            /* 0 if no new key this frame, else ASCII / KEY_* */
} SnesPadState;

void snes_pad_init(void);
void snes_pad_poll(SnesPadState *pad);

#endif /* SNES_PAD_H */
