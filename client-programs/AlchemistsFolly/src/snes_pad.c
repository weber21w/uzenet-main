/*
 * snes_pad.c - Dual-port Uzebox Joypad + SNES Mouse + PS/2 Keyboard driver.
 *              Strictly preserves PA4 (SPI RAM CS) and PA7 (ESP8266 GPIO0)!
 */
#include "snes_pad.h"
#include "alch_config.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/delay.h>

#define PAD_PORT       PORTA
#define PAD_DDR        DDRA
#define PAD_PIN        PINA
#define PAD_DATA1_BIT  0
#define PAD_DATA2_BIT  1
#define PAD_LATCH_BIT  2
#define PAD_CLK_BIT    3
#define SNES_MOUSE_SIG 0x8000u

static const uint8_t PS2_KEYMAP[0x80] PROGMEM = {
    0,    0,    0,    0,    0,    0,    0,    0,
    0,    0,    0,    0,    0,    KEY_TAB, 0, 0,
    0,    0,    0,    0,    0,   'Q',  '1',   0,
    0,    0,   'Z',  'S',  'A',  'W',  '2',   0,
    0,   'C',  'X',  'D',  'E',  '4',  '3',   0,
    0,   ' ',  'V',  'F',  'T',  'R',  '5',   0,
    0,   'N',  'B',  'H',  'G',  'Y',  '6',   0,
    0,    0,   'M',  'J',  'U',  '7',  '8',   0,
    0,   ',',  'K',  'I',  'O',  '0',  '9',   0,
    0,   '.',  '/',  'L',  ';',  'P',  '-',   0,
    0,    0,  '\'',   0,   '[',  '=',   0,    0,
    0,    0, KEY_ENTER, ']', 0,  '\\',  0,    0,
    0,    0,    0,    0,    0,    0, KEY_BACKSPACE, 0,
    0,   '1',   0,   '4',  '7',   0,    0,    0,
   '0',  '.',  '2',  '5',  '6',  '8', KEY_ESC, 0,
    0,   '+',  '3',  '-',  '*',  '9',   0,    0
};

typedef struct {
    uint8_t up;
    uint8_t extended;
    uint8_t pause;
} KbdDecodeState;

static KbdDecodeState g_kbd[2];

static uint8_t kbd_decode_byte(uint8_t port, uint8_t scan, SnesPadState *pad) {
    KbdDecodeState *s = &g_kbd[port];
    if (scan == 0u || scan == 0xFFu) return 0;
    if (s->pause) { s->pause--; return 0; }
    if (scan == 0xE1u) { s->pause = 7; return 0; }
    if (scan == 0xE0u) { s->extended = 1; return 0; }
    if (scan == 0xF0u) { s->up = 1; return 0; }
    uint8_t up = s->up;
    uint8_t ext = s->extended;
    s->up = 0;
    s->extended = 0;

    uint8_t k = 0;
    if (ext) {
        if (scan == 0x75u) k = KEY_UP;
        else if (scan == 0x72u) k = KEY_DOWN;
        else if (scan == 0x6Bu) k = KEY_LEFT;
        else if (scan == 0x74u) k = KEY_RIGHT;
        else if (scan == 0x5Au) k = KEY_ENTER;
    } else if (scan < sizeof(PS2_KEYMAP)) {
        k = pgm_read_byte(&PS2_KEYMAP[scan]);
    }

    /* Track held movement & action keys for smooth WASD/Arrow ARPG control */
    uint8_t mbit = 0, abit = 0;
    if (k == 'W' || k == KEY_UP)    mbit = 1u << 0;
    if (k == 'S' || k == KEY_DOWN)  mbit = 1u << 1;
    if (k == 'A' || k == KEY_LEFT)  mbit = 1u << 2;
    if (k == 'D' || k == KEY_RIGHT) mbit = 1u << 3;
    if (k == ' ' || k == 'J')       abit = 1u << 0;
    if (k == 'K' || k == 'F')       abit = 1u << 1;
    if (k == 'V')                   abit = 1u << 2; /* Push-to-Talk voice key */

    if (up) {
        pad->kbd_move_held &= (uint8_t)~mbit;
        pad->kbd_act_held  &= (uint8_t)~abit;
        return 0;
    }
    pad->kbd_move_held |= mbit;
    pad->kbd_act_held  |= abit;
    return k;
}

static inline int8_t decode_snes_mouse_delta(uint8_t raw) {
    int8_t mag = (int8_t)(raw & 0x7Fu);
    return (raw & 0x80u) ? (int8_t)(-mag) : mag;
}

void snes_pad_init(void) {
    PAD_DDR  |=  (1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT);
    PAD_DDR  &= ~((1 << PAD_DATA1_BIT) | (1 << PAD_DATA2_BIT));
    PAD_PORT |=  (1 << PAD_DATA1_BIT) | (1 << PAD_DATA2_BIT);
    PAD_PORT &= ~((1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT));
    g_kbd[0].up = g_kbd[0].extended = g_kbd[0].pause = 0;
    g_kbd[1].up = g_kbd[1].extended = g_kbd[1].pause = 0;
}

void snes_pad_poll(SnesPadState *pad) {
    uint16_t raw1 = 0, raw2 = 0;

    PAD_PORT &= ~(1 << PAD_CLK_BIT);
    PAD_PORT |=  (1 << PAD_LATCH_BIT);
    _delay_us(2);
    PAD_PORT &= ~(1 << PAD_LATCH_BIT);
    _delay_us(1);

    for (uint8_t i = 0; i < 16; i++) {
        uint8_t pins = PAD_PIN;
        if (!(pins & (1 << PAD_DATA1_BIT))) raw1 |= (1u << i);
        if (!(pins & (1 << PAD_DATA2_BIT))) raw2 |= (1u << i);
        PAD_PORT |=  (1 << PAD_CLK_BIT);
        _delay_us(1);
        PAD_PORT &= ~(1 << PAD_CLK_BIT);
        _delay_us(1);
    }

    uint8_t m1 = ((raw1 & 0xF0FFu) == SNES_MOUSE_SIG) ? 1u : 0u;
    uint8_t m2 = ((raw2 & 0xF0FFu) == SNES_MOUSE_SIG) ? 1u : 0u;

    uint8_t dy1 = 0, dx1 = 0, dy2 = 0, dx2 = 0;
    if (m1 || m2) {
        for (uint8_t i = 0; i < 8; i++) {
            uint8_t pins = PAD_PIN;
            dy1 = (uint8_t)((dy1 << 1) | ((pins & (1 << PAD_DATA1_BIT)) ? 0u : 1u));
            dy2 = (uint8_t)((dy2 << 1) | ((pins & (1 << PAD_DATA2_BIT)) ? 0u : 1u));
            PAD_PORT |=  (1 << PAD_CLK_BIT);
            _delay_us(1);
            PAD_PORT &= ~(1 << PAD_CLK_BIT);
            _delay_us(1);
        }
        for (uint8_t i = 0; i < 8; i++) {
            uint8_t pins = PAD_PIN;
            dx1 = (uint8_t)((dx1 << 1) | ((pins & (1 << PAD_DATA1_BIT)) ? 0u : 1u));
            dx2 = (uint8_t)((dx2 << 1) | ((pins & (1 << PAD_DATA2_BIT)) ? 0u : 1u));
            PAD_PORT |=  (1 << PAD_CLK_BIT);
            _delay_us(1);
            PAD_PORT &= ~(1 << PAD_CLK_BIT);
            _delay_us(1);
        }
    }

    pad->mouse_dx = 0;
    pad->mouse_dy = 0;
    uint8_t mbtn = 0;
    if (m1 || m2) {
        pad->mouse_present = 1;
        uint16_t mraw = m1 ? raw1 : raw2;
        pad->mouse_dx = decode_snes_mouse_delta(m1 ? dx1 : dx2);
        pad->mouse_dy = decode_snes_mouse_delta(m1 ? dy1 : dy2);
        if (mraw & BTN_X) mbtn |= MOUSE_BTN_LEFT;
        if (mraw & BTN_A) mbtn |= MOUSE_BTN_RIGHT;
    } else {
        pad->mouse_present = 0;
    }
    uint8_t prev_mbtn = pad->mouse_btn_held;
    pad->mouse_btn_held = mbtn;
    pad->mouse_btn_pressed = (uint8_t)(mbtn & (uint8_t)(~prev_mbtn));

    uint16_t pad_raw = 0;
    if (!m1 && raw1 != 0xFFFFu) pad_raw |= (raw1 & 0x0FFFu);
    if (!m2 && raw2 != 0xFFFFu) pad_raw |= (raw2 & 0x0FFFu);
    uint16_t prev = pad->held;
    pad->held     = pad_raw;
    pad->pressed  = pad_raw & (uint16_t)(~prev);
    pad->released = prev & (uint16_t)(~pad_raw);

    pad->key = 0;
    if (!m1 || !m2) {
        uint8_t kb0 = 0, kb1 = 0;
        PAD_PORT &= ~(1 << PAD_CLK_BIT);
        PAD_PORT |=  (1 << PAD_LATCH_BIT);
        _delay_us(1);
        PAD_PORT &= ~(1 << PAD_LATCH_BIT);
        PAD_PORT |=  (1 << PAD_CLK_BIT);
        _delay_us(1);
        for (uint8_t i = 0; i < 8; i++) {
            if (i == 7) PAD_PORT |= (1 << PAD_LATCH_BIT);
            PAD_PORT &= ~(1 << PAD_CLK_BIT);
            __asm__ __volatile__ ("nop\n\tnop\n\tnop\n\t");
            uint8_t pins = PAD_PIN;
            kb0 = (uint8_t)((kb0 << 1) | ((pins & (1 << PAD_DATA1_BIT)) ? 1u : 0u));
            kb1 = (uint8_t)((kb1 << 1) | ((pins & (1 << PAD_DATA2_BIT)) ? 1u : 0u));
            PAD_PORT |=  (1 << PAD_CLK_BIT);
        }
        PAD_PORT &= ~((1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT));
        if (!m1) {
            uint8_t k = kbd_decode_byte(0, kb0, pad);
            if (k) pad->key = k;
        }
        if (!m2) {
            uint8_t k = kbd_decode_byte(1, kb1, pad);
            if (k && !pad->key) pad->key = k;
        }
    }
}
#else
void snes_pad_init(void) { }
void snes_pad_poll(SnesPadState *pad) {
    pad->pressed = 0; pad->released = 0;
    pad->mouse_dx = 0; pad->mouse_dy = 0;
    pad->mouse_btn_pressed = 0; pad->key = 0;
}
#endif
