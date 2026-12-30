#ifndef SWOS_SNES_PAD_H
#define SWOS_SNES_PAD_H

#include <stdint.h>

/* Standard SNES raw joypad bitmask */
#define SNES_BTN_B      (1u << 0)
#define SNES_BTN_Y      (1u << 1)
#define SNES_BTN_SELECT (1u << 2)
#define SNES_BTN_START  (1u << 3)
#define SNES_BTN_UP     (1u << 4)
#define SNES_BTN_DOWN   (1u << 5)
#define SNES_BTN_LEFT   (1u << 6)
#define SNES_BTN_RIGHT  (1u << 7)
#define SNES_BTN_A      (1u << 8)
#define SNES_BTN_X      (1u << 9)
#define SNES_BTN_L      (1u << 10)
#define SNES_BTN_R      (1u << 11)

typedef struct {
    uint16_t held;      /* Mapped to SWIN_* bits */
    uint16_t pressed;   /* Edge-latched SWIN_* bits until consumed */
    uint16_t prev;
} SwosPadState;

void swos_pad_init(SwosPadState *pad);
void swos_pad_poll(SwosPadState *pad);
void swos_pad_consume(SwosPadState *pad);

#endif /* SWOS_SNES_PAD_H */
