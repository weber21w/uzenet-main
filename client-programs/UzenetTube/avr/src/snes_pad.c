/*
 * snes_pad.c - Uzebox P1 SNES controller poller (preserves PA4 SPI RAM CS!).
 */
#include "snes_pad.h"

#ifdef __AVR__
#include <avr/io.h>
#include <util/delay.h>

#define PAD_PORT      PORTA
#define PAD_DDR       DDRA
#define PAD_PIN       PINA
#define PAD_DATA_BIT  0   /* PA0: P1 data (active low) */
#define PAD_LATCH_BIT 2   /* PA2 (0x04): latch */
#define PAD_CLK_BIT   3   /* PA3 (0x08): clock */

void snes_pad_init(void) {
    /* Only touch PA0, PA2, PA3 — leave PA4 (SPI RAM CS) untouched! */
    PAD_DDR  |=  (1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT);
    PAD_DDR  &= ~(1 << PAD_DATA_BIT);
    PAD_PORT |=  (1 << PAD_DATA_BIT);
    PAD_PORT &= ~((1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT));
}

void snes_pad_poll(SnesPadState *pad) {
    uint16_t raw = 0;

    /* Latch 16 button states on PA2 rising edge, then drop PA2 low */
    PAD_PORT |=  (1 << PAD_LATCH_BIT);
    _delay_us(6);
    PAD_PORT &= ~(1 << PAD_LATCH_BIT);
    _delay_us(4);

    for (uint8_t i = 0; i < 12; i++) {
        if (!(PAD_PIN & (1 << PAD_DATA_BIT))) {
            raw |= (1u << i);
        }
        /* Shift next button on PA3 rising edge */
        PAD_PORT |=  (1 << PAD_CLK_BIT);
        _delay_us(3);
        PAD_PORT &= ~(1 << PAD_CLK_BIT);
        _delay_us(3);
    }

    uint16_t prev = pad->held;
    pad->held     = raw;
    pad->pressed  = raw & (uint16_t)(~prev);
    pad->released = prev & (uint16_t)(~raw);
}
#else
void snes_pad_init(void) { }
void snes_pad_poll(SnesPadState *pad) {
    pad->pressed = 0;
    pad->released = 0;
}
#endif
