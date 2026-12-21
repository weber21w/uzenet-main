/*
 * snes_pad.h - Uzebox dual-port SNES Joypad + SNES Mouse + Uzebus PS/2 Keyboard driver.
 *
 * Pins on PORTA (PA4 SPI RAM CS is NEVER modified):
 *   PA0 = Port 1 Data (Joypad / SNES Mouse / Uzebus Keyboard)
 *   PA1 = Port 2 Data (Joypad / SNES Mouse / Uzebus Keyboard)
 *   PA2 = Latch (shared output)
 *   PA3 = Clock (shared output)
 */
#ifndef SNES_PAD_H
#define SNES_PAD_H

#include <stdint.h>

/* SNES joypad button bitmasks (1 = pressed) */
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

/* SNES Mouse button bitmasks */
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

typedef struct {
    uint16_t held;
    uint16_t pressed;        /* Newly pressed joypad buttons this frame */
    uint16_t released;       /* Newly released joypad buttons this frame */

    /* SNES Mouse state (auto-detected on Port 1 or Port 2 via 0x8000 signature) */
    uint8_t  mouse_present;
    uint8_t  mouse_moved;    /* Non-zero if cursor (x,y) changed this frame */
    uint8_t  mouse_x;        /* Clamped 0..159 (160x88 screen space) */
    uint8_t  mouse_y;        /* Clamped 0..87  (160x88 screen space) */
    uint8_t  mouse_btn_held;
    uint8_t  mouse_btn_pressed;

    /* Uzebus PS/2 Keyboard (auto-polled on non-mouse ports) */
    uint8_t  key;            /* 0 if no new key this frame, else ASCII / KEY_* */
} SnesPadState;

void snes_pad_init(void);
void snes_pad_poll(SnesPadState *pad);

#endif /* SNES_PAD_H */
