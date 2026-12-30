/*
 * snes_pad.c - Dual-port independent Uzebox SNES Joypad driver (P1 + P2).
 */
#include "snes_pad.h"
#include "ft_config.h"

#ifdef __AVR__
#include <avr/io.h>
#include <util/delay.h>

#define PAD_PORT       PORTA
#define PAD_DDR        DDRA
#define PAD_PIN        PINA
#define PAD_DATA1_BIT  0
#define PAD_DATA2_BIT  1
#define PAD_LATCH_BIT  2
#define PAD_CLK_BIT    3

void snes_pad_init(void) {
    PAD_DDR  |=  (1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT);
    PAD_DDR  &= (uint8_t)~((1 << PAD_DATA1_BIT) | (1 << PAD_DATA2_BIT));
    PAD_PORT |=  (1 << PAD_DATA1_BIT) | (1 << PAD_DATA2_BIT);
    PAD_PORT &= (uint8_t)~((1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT));
}

void snes_pad_poll(DualPadState *pads) {
    uint16_t raw[2] = { 0u, 0u };

    PAD_PORT &= (uint8_t)~(1 << PAD_CLK_BIT);
    PAD_PORT |=  (1 << PAD_LATCH_BIT);
    _delay_us(2);
    PAD_PORT &= (uint8_t)~(1 << PAD_LATCH_BIT);
    _delay_us(1);

    for (uint8_t i = 0u; i < 16u; i++) {
        uint8_t pins = PAD_PIN;
        if (!(pins & (1 << PAD_DATA1_BIT))) raw[0] |= (uint16_t)(1u << i);
        if (!(pins & (1 << PAD_DATA2_BIT))) raw[1] |= (uint16_t)(1u << i);
        PAD_PORT |=  (1 << PAD_CLK_BIT);
        _delay_us(1);
        PAD_PORT &= (uint8_t)~(1 << PAD_CLK_BIT);
        _delay_us(1);
    }

    for (uint8_t p = 0u; p < 2u; p++) {
        uint16_t cur = (raw[p] == 0xFFFFu) ? 0u : (raw[p] & 0x0FFFu);
        uint16_t prev = pads->held[p];
        pads->held[p]     = cur;
        pads->pressed[p]  = cur & (uint16_t)(~prev);
        pads->released[p] = prev & (uint16_t)(~cur);
    }
}
#else
void snes_pad_init(void) {}
void snes_pad_poll(DualPadState *pads) {
    pads->pressed[0] = pads->released[0] = 0u;
    pads->pressed[1] = pads->released[1] = 0u;
}
#endif
