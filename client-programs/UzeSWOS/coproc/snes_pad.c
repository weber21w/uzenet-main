/*
 * snes_pad.c - Dual-port SNES joypad driver mapped directly to SWIN_* bits.
 */
#include "snes_pad.h"
#include "swos_config.h"
#include "../uzeswos_config.h"

#ifdef __AVR__
#include <avr/io.h>
#include <util/delay.h>

#define PAD_PORT      PORTA
#define PAD_DDR       DDRA
#define PAD_PIN       PINA
#define PAD_DATA1_BIT 0
#define PAD_DATA2_BIT 1
#define PAD_LATCH_BIT 2
#define PAD_CLK_BIT   3

void swos_pad_init(SwosPadState *pad) {
    PAD_DDR  |=  (1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT);
    PAD_DDR  &= ~((1 << PAD_DATA1_BIT) | (1 << PAD_DATA2_BIT));
    PAD_PORT |=  (1 << PAD_DATA1_BIT) | (1 << PAD_DATA2_BIT);
    PAD_PORT &= ~((1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT));
    pad->held = 0u;
    pad->pressed = 0u;
    pad->prev = 0u;
}

static uint16_t map_snes_to_swin(uint16_t raw) {
    uint16_t out = 0u;
    if (raw & SNES_BTN_LEFT)   out |= SWIN_LEFT;
    if (raw & SNES_BTN_RIGHT)  out |= SWIN_RIGHT;
    if (raw & SNES_BTN_UP)     out |= SWIN_UP;
    if (raw & SNES_BTN_DOWN)   out |= SWIN_DOWN;
    if (raw & SNES_BTN_A)      out |= SWIN_A;
    if (raw & SNES_BTN_B)      out |= SWIN_B;
    if (raw & SNES_BTN_X)      out |= SWIN_X;
    if (raw & SNES_BTN_Y)      out |= SWIN_Y;
    if (raw & SNES_BTN_L)      out |= SWIN_L;
    if (raw & SNES_BTN_R)      out |= SWIN_R;
    if (raw & SNES_BTN_START)  out |= SWIN_START;
    if (raw & SNES_BTN_SELECT) out |= SWIN_SELECT;
    return out;
}

void swos_pad_poll(SwosPadState *pad) {
    uint16_t raw1 = 0u, raw2 = 0u;

    PAD_PORT &= ~(1 << PAD_CLK_BIT);
    PAD_PORT |=  (1 << PAD_LATCH_BIT);
    _delay_us(2);
    PAD_PORT &= ~(1 << PAD_LATCH_BIT);
    _delay_us(1);

    for (uint8_t i = 0u; i < 16u; i++) {
        uint8_t pins = PAD_PIN;
        if (!(pins & (1 << PAD_DATA1_BIT))) raw1 |= (1u << i);
        if (!(pins & (1 << PAD_DATA2_BIT))) raw2 |= (1u << i);
        PAD_PORT |=  (1 << PAD_CLK_BIT);
        _delay_us(1);
        PAD_PORT &= ~(1 << PAD_CLK_BIT);
        _delay_us(1);
    }

    uint16_t combined = 0u;
    if (raw1 != 0xFFFFu) combined |= (raw1 & 0x0FFFu);
    if (raw2 != 0xFFFFu) combined |= (raw2 & 0x0FFFu);

    uint16_t sw = map_snes_to_swin(combined);
    pad->pressed |= (uint16_t)(sw & (uint16_t)(~pad->prev));
    pad->held = sw;
    pad->prev = sw;
}

void swos_pad_consume(SwosPadState *pad) {
    pad->pressed = 0u;
}
#endif
