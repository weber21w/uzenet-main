/*
 * pool_pad.c - Dual-port SNES Joypad + SNES Mouse + Uzebus PS/2 Set-2 Keyboard
 *              with Port-2 isolation once keyboard is probed.
 */
#include "pool_pad.h"
#include "pool_ccc_config.h"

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
    0,    0,    0,    0,    0, POOL_KEY_TAB, 0, 0,
    0,    0,    0,    0,    0,   'Q',  '1',   0,
    0,    0,   'Z',  'S',  'A',  'W',  '2',   0,
    0,   'C',  'X',  'D',  'E',  '4',  '3',   0,
    0,   ' ',  'V',  'F',  'T',  'R',  '5',   0,
    0,   'N',  'B',  'H',  'G',  'Y',  '6',   0,
    0,    0,   'M',  'J',  'U',  '7',  '8',   0,
    0,   ',',  'K',  'I',  'O',  '0',  '9',   0,
    0,   '.',  '/',  'L',  ';',  'P',  '-',   0,
    0,    0,  '\'',   0,   '[',  '=',   0,    0,
    0,    0, POOL_KEY_ENTER, ']', 0, '\\', 0, 0,
    0,    0,    0,    0,    0,    0, POOL_KEY_BACKSPACE, 0,
    0,   '1',   0,   '4',  '7',   0,    0,    0,
   '0',  '.',  '2',  '5',  '6',  '8', POOL_KEY_ESC, 0,
    0,   '+',  '3',  '-',  '*',  '9',   0,    0
};

static uint8_t g_kbd_up, g_kbd_ext, g_kbd_pause;

static inline int8_t decode_mouse_delta(uint8_t raw) {
    int8_t mag = (int8_t)(raw & 0x7Fu);
    return (raw & 0x80u) ? (int8_t)(-mag) : mag;
}

static uint16_t kbd_btn_for_scan(uint8_t scan, uint8_t ext) {
    if (ext) {
        if (scan == 0x75u) return BTN_UP;
        if (scan == 0x72u) return BTN_DOWN;
        if (scan == 0x6Bu) return BTN_LEFT;
        if (scan == 0x74u) return BTN_RIGHT;
        if (scan == 0x14u) return BTN_A;  /* Right Ctrl */
        if (scan == 0x11u) return BTN_B;  /* Right Alt */
        return 0u;
    }
    if (scan == 0x12u || scan == 0x59u) return BTN_Y;      /* Shift -> power/boost */
    if (scan == 0x14u) return BTN_A;                       /* Left Ctrl -> shoot */
    if (scan == 0x11u) return BTN_B;                       /* Left Alt -> back/cancel */
    if (scan == 0x0Du) return BTN_SELECT;                  /* Tab -> camera/orbit */
    if (scan == 0x76u) return BTN_START;                   /* Esc -> start/pause */
    if (scan == 0x54u) return BTN_SL;                      /* '[' -> orbit left */
    if (scan == 0x5Bu) return BTN_SR;                      /* ']' -> orbit right */
    return 0u;
}

static void kbd_feed(PoolPadState *st, uint8_t scan, uint8_t chat_typing) {
    if (scan == 0u || scan == 0xFFu) return;
    st->kbd_probed = 1u;
    if (g_kbd_pause) { g_kbd_pause--; return; }
    if (scan == 0xE1u) { g_kbd_pause = 7u; return; }
    if (scan == 0xE0u) { g_kbd_ext = 1u; return; }
    if (scan == 0xF0u) { g_kbd_up = 1u; return; }
    uint8_t up = g_kbd_up;
    uint8_t ext = g_kbd_ext;
    g_kbd_up = 0u;
    g_kbd_ext = 0u;

    uint16_t btn = kbd_btn_for_scan(scan, ext);
    if (up) {
        st->kbd_held &= (uint16_t)~btn;
        return;
    }
    if (btn && !chat_typing) st->kbd_held |= btn;

    if (ext) {
        if (scan == 0x5Au && !st->key_char) st->key_char = POOL_KEY_ENTER;
        return;
    }
    if (scan < sizeof(PS2_KEYMAP)) {
        uint8_t ch = pgm_read_byte(&PS2_KEYMAP[scan]);
        if (ch && !st->key_char) st->key_char = ch;
    }
}

/* Exact hardware-verified Uzebus PS/2 Set-2 keyboard transceive on Port 2
 * (sends KB_SEND_END = 0x01 on LATCH while clocking DATA2). */
static uint8_t kbd_read_byte_p2(void) {
    uint8_t data = 0u, cmd = 0x01u;
    PAD_PORT &= (uint8_t)~(1 << PAD_CLK_BIT);
    PAD_PORT |=  (1 << PAD_LATCH_BIT);
    for (uint8_t d = 0; d < 5u; d++) asm volatile("lpm\n\tlpm\n\t");
    PAD_PORT &= (uint8_t)~(1 << PAD_LATCH_BIT);
    PAD_PORT |=  (1 << PAD_CLK_BIT);
    for (uint8_t d = 0; d < 5u; d++) asm volatile("lpm\n\tlpm\n\t");
    for (uint8_t i = 0; i < 8u; i++) {
        data <<= 1;
        if (cmd & 0x80u) PAD_PORT |=  (1 << PAD_LATCH_BIT);
        else             PAD_PORT &= (uint8_t)~(1 << PAD_LATCH_BIT);
        PAD_PORT &= (uint8_t)~(1 << PAD_CLK_BIT);
        cmd <<= 1;
        asm volatile("lpm\n\t");
        if (PAD_PIN & (1 << PAD_DATA2_BIT)) data |= 1u;
        PAD_PORT |= (1 << PAD_CLK_BIT);
    }
    PAD_PORT &= (uint8_t)~(1 << PAD_LATCH_BIT);
    return data;
}

void pool_pad_init(void) {
    PAD_DDR  |=  (1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT);
    PAD_DDR  &= ~((1 << PAD_DATA1_BIT) | (1 << PAD_DATA2_BIT));
    PAD_PORT |=  (1 << PAD_DATA1_BIT) | (1 << PAD_DATA2_BIT);
    PAD_PORT &= ~((1 << PAD_LATCH_BIT) | (1 << PAD_CLK_BIT));
    g_kbd_up = g_kbd_ext = g_kbd_pause = 0u;
}

void pool_pad_poll(PoolPadState *st, uint8_t chat_typing) {
    uint16_t raw1 = 0u, raw2 = 0u;

    PAD_PORT &= ~(1 << PAD_CLK_BIT);
    PAD_PORT |=  (1 << PAD_LATCH_BIT);
    _delay_us(2);
    PAD_PORT &= ~(1 << PAD_LATCH_BIT);
    _delay_us(1);

    for (uint8_t i = 0; i < 16u; i++) {
        uint8_t pins = PAD_PIN;
        if (!(pins & (1 << PAD_DATA1_BIT))) raw1 |= (uint16_t)(1u << i);
        if (!(pins & (1 << PAD_DATA2_BIT))) raw2 |= (uint16_t)(1u << i);
        PAD_PORT |=  (1 << PAD_CLK_BIT);
        _delay_us(1);
        PAD_PORT &= ~(1 << PAD_CLK_BIT);
        _delay_us(1);
    }

    uint8_t m1 = ((raw1 & 0xF0FFu) == SNES_MOUSE_SIG) ? 1u : 0u;
    uint8_t m2 = ((raw2 & 0xF0FFu) == SNES_MOUSE_SIG) ? 1u : 0u;
    uint8_t dy1 = 0u, dx1 = 0u, dy2 = 0u, dx2 = 0u;
    if (m1 || m2) {
        for (uint8_t i = 0; i < 8u; i++) {
            uint8_t pins = PAD_PIN;
            dy1 = (uint8_t)((dy1 << 1) | ((pins & (1 << PAD_DATA1_BIT)) ? 0u : 1u));
            dy2 = (uint8_t)((dy2 << 1) | ((pins & (1 << PAD_DATA2_BIT)) ? 0u : 1u));
            PAD_PORT |=  (1 << PAD_CLK_BIT); _delay_us(1);
            PAD_PORT &= ~(1 << PAD_CLK_BIT); _delay_us(1);
        }
        for (uint8_t i = 0; i < 8u; i++) {
            uint8_t pins = PAD_PIN;
            dx1 = (uint8_t)((dx1 << 1) | ((pins & (1 << PAD_DATA1_BIT)) ? 0u : 1u));
            dx2 = (uint8_t)((dx2 << 1) | ((pins & (1 << PAD_DATA2_BIT)) ? 0u : 1u));
            PAD_PORT |=  (1 << PAD_CLK_BIT); _delay_us(1);
            PAD_PORT &= ~(1 << PAD_CLK_BIT); _delay_us(1);
        }
    }

    st->mouse_dx = 0;
    st->mouse_dy = 0;
    st->mouse_btn = 0u;
    if (m1 || m2) {
        st->mouse_present = 1u;
        uint16_t mr = m1 ? raw1 : raw2;
        st->mouse_dx = decode_mouse_delta(m1 ? dx1 : dx2);
        st->mouse_dy = decode_mouse_delta(m1 ? dy1 : dy2);
        if (mr & BTN_X) st->mouse_btn |= 1u;
        if (mr & BTN_A) st->mouse_btn |= 2u;
    } else {
        st->mouse_present = 0u;
    }

    st->p1_held = (!m1 && raw1 != 0xFFFFu) ? (uint16_t)(raw1 & 0x0FFFu) : 0u;
    st->p2_held = (!m2 && !st->kbd_probed && raw2 != 0xFFFFu) ? (uint16_t)(raw2 & 0x0FFFu) : 0u;
    st->key_char = 0u;

    /* Probe Uzebus PS/2 keyboard on Port 2 when P2 isn't a mouse */
    if (!m2 && (st->kbd_probed || raw2 == 0xFFFFu || raw2 == 0u)) {
        for (uint8_t k = 0; k < 4u; k++) {
            uint8_t sc = kbd_read_byte_p2();
            if (sc == 0u || sc == 0xFFu) break;
            kbd_feed(st, sc, chat_typing);
        }
    }
    if (chat_typing) st->kbd_held = 0u;
}
#else
void pool_pad_init(void) { }
void pool_pad_poll(PoolPadState *st, uint8_t chat_typing) { (void)st; (void)chat_typing; }
#endif
