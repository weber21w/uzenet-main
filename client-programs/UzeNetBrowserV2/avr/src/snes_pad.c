/*
 * snes_pad.c - Ultra-fast dual-port Uzebox Joypad + SNES Mouse + Uzebus PS/2 Keyboard.
 *
 * Includes full Shift modifier support for URL/form entry (lowercase, ':', '?', '&', '_', etc.)
 * and Mode 0 (192x144) / Mode 1 (224x144) mouse coordinate clamping.
 */
#include "snes_pad.h"
#include "uzenettube_config.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <util/delay.h>

extern volatile uint8_t g_video_mode;

#define PAD_PORT       PORTA
#define PAD_DDR        DDRA
#define PAD_PIN        PINA
#define PAD_DATA1_BIT  0   /* PA0: P1 data (active low) */
#define PAD_DATA2_BIT  1   /* PA1: P2 data (active low) */
#define PAD_LATCH_BIT  2   /* PA2: latch */
#define PAD_CLK_BIT    3   /* PA3: clock */

#define SNES_MOUSE_SIG 0x8000u

/* PS/2 Set-2 unshifted scan-code -> lowercase ASCII / KEY_* (128 B PROGMEM) */
static const uint8_t PS2_UNSHIFT[0x80] PROGMEM = {
    0,    0,    0,    0,    0,    0,    0,    0,    /* 0x00..0x07 */
    0,    0,    0,    0,    0,    KEY_TAB, '`', 0,  /* 0x08..0x0F */
    0,    0,    0,    0,    0,   'q',  '1',   0,    /* 0x10..0x17 */
    0,    0,   'z',  's',  'a',  'w',  '2',   0,    /* 0x18..0x1F */
    0,   'c',  'x',  'd',  'e',  '4',  '3',   0,    /* 0x20..0x27 */
    0,   ' ',  'v',  'f',  't',  'r',  '5',   0,    /* 0x28..0x2F */
    0,   'n',  'b',  'h',  'g',  'y',  '6',   0,    /* 0x30..0x37 */
    0,    0,   'm',  'j',  'u',  '7',  '8',   0,    /* 0x38..0x3F */
    0,   ',',  'k',  'i',  'o',  '0',  '9',   0,    /* 0x40..0x47 */
    0,   '.',  '/',  'l',  ';',  'p',  '-',   0,    /* 0x48..0x4F */
    0,    0,  '\'',   0,   '[',  '=',   0,    0,    /* 0x50..0x57 */
    0,    0, KEY_ENTER, ']', 0,  '\\',  0,    0,    /* 0x58..0x5F */
    0,    0,    0,    0,    0,    0, KEY_BACKSPACE, 0, /* 0x60..0x67 */
    0,   '1',   0,   '4',  '7',   0,    0,    0,    /* 0x68..0x6F */
   '0',  '.',  '2',  '5',  '6',  '8', KEY_ESC, 0,   /* 0x70..0x77 */
    0,   '+',  '3',  '-',  '*',  '9',   0,    0     /* 0x78..0x7F */
};

/* Shifted overrides for URL / form punctuation */
static uint8_t apply_shift(uint8_t ch) {
    if (ch >= 'a' && ch <= 'z') return (uint8_t)(ch - 'a' + 'A');
    switch (ch) {
        case '1': return '!';
        case '2': return '@';
        case '3': return '#';
        case '4': return '$';
        case '5': return '%';
        case '6': return '^';
        case '7': return '&';
        case '8': return '*';
        case '9': return '(';
        case '0': return ')';
        case '-': return '_';
        case '=': return '+';
        case ';': return ':';
        case '\'': return '"';
        case ',': return '<';
        case '.': return '>';
        case '/': return '?';
        case '[': return '{';
        case ']': return '}';
        case '\\': return '|';
        case '`': return '~';
        default: return ch;
    }
}

typedef struct {
    uint8_t up;
    uint8_t extended;
    uint8_t pause;
    uint8_t shift;
} KbdDecodeState;

static KbdDecodeState g_kbd[2];

static uint8_t kbd_decode_byte(uint8_t port, uint8_t scan) {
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

    if (!ext && (scan == 0x12u || scan == 0x59u)) {
        if (up) s->shift &= (uint8_t)~((scan == 0x12u) ? 1u : 2u);
        else    s->shift |= (uint8_t)((scan == 0x12u) ? 1u : 2u);
        return 0;
    }
    if (up) return 0;
    if (ext) {
        if (scan == 0x75u) return KEY_UP;
        if (scan == 0x72u) return KEY_DOWN;
        if (scan == 0x6Bu) return KEY_LEFT;
        if (scan == 0x74u) return KEY_RIGHT;
        if (scan == 0x7Du) return KEY_PGUP;
        if (scan == 0x7Au) return KEY_PGDN;
        if (scan == 0x5Au) return KEY_ENTER;
        if (scan == 0x4Au) return '/';
        return 0;
    }
    if (scan >= sizeof(PS2_UNSHIFT)) return 0;
    uint8_t ch = pgm_read_byte(&PS2_UNSHIFT[scan]);
    if (ch && s->shift) ch = apply_shift(ch);
    return ch;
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
    for (uint8_t i = 0; i < 2; i++) {
        g_kbd[i].up = g_kbd[i].extended = g_kbd[i].pause = g_kbd[i].shift = 0;
    }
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

    uint8_t max_w = g_video_mode ? HIRES_W : VIDEO_W;
    pad->mouse_moved = 0;
    uint8_t mbtn = 0;
    if (m1 || m2) {
        if (!pad->mouse_present) {
            pad->mouse_present = 1;
            pad->mouse_x = (uint8_t)(max_w / 2u);
            pad->mouse_y = VIDEO_H / 2;
        }
        uint16_t mraw = m1 ? raw1 : raw2;
        int8_t dx = decode_snes_mouse_delta(m1 ? dx1 : dx2);
        int8_t dy = decode_snes_mouse_delta(m1 ? dy1 : dy2);
        if (mraw & BTN_X) mbtn |= MOUSE_BTN_LEFT;
        if (mraw & BTN_A) mbtn |= MOUSE_BTN_RIGHT;
        if (dx != 0 || dy != 0) {
            int16_t nx = (int16_t)pad->mouse_x + dx;
            int16_t ny = (int16_t)pad->mouse_y + dy;
            if (nx < 0) nx = 0;
            if (nx >= max_w) nx = (int16_t)(max_w - 1);
            if (ny < 0) ny = 0;
            if (ny >= VIDEO_H) ny = VIDEO_H - 1;
            if ((uint8_t)nx != pad->mouse_x || (uint8_t)ny != pad->mouse_y) {
                pad->mouse_x = (uint8_t)nx;
                pad->mouse_y = (uint8_t)ny;
                pad->mouse_moved = 1;
            }
        }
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
            uint8_t k = kbd_decode_byte(0, kb0);
            if (k) pad->key = k;
        }
        if (!m2) {
            uint8_t k = kbd_decode_byte(1, kb1);
            if (k && !pad->key) pad->key = k;
        }
    }
}
#else
void snes_pad_init(void) { }
void snes_pad_poll(SnesPadState *pad) {
    pad->pressed = 0;
    pad->released = 0;
    pad->mouse_moved = 0;
    pad->mouse_btn_pressed = 0;
    pad->key = 0;
}
#endif
