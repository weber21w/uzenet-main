#ifndef FT_SNES_PAD_H
#define FT_SNES_PAD_H

#include <stdint.h>

typedef struct {
    uint16_t held[2];
    uint16_t pressed[2];
    uint16_t released[2];
} DualPadState;

void snes_pad_init(void);
void snes_pad_poll(DualPadState *pads);

#endif /* FT_SNES_PAD_H */
