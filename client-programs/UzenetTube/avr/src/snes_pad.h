/*
 * snes_pad.h - Standard Uzebox SNES controller driver (PA3=latch, PA2=clock, PA0=P1 data).
 */
#ifndef SNES_PAD_H
#define SNES_PAD_H

#include <stdint.h>

/* SNES button bitmasks (1 = pressed) */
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

typedef struct {
    uint16_t held;
    uint16_t pressed;   /* Newly pressed this frame (rising edge) */
    uint16_t released;  /* Newly released this frame */
} SnesPadState;

void snes_pad_init(void);
void snes_pad_poll(SnesPadState *pad);

#endif /* SNES_PAD_H */
