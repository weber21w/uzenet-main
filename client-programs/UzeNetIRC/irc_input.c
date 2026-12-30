/*
 * UzeNetIRC — Uzebus PS/2 Keyboard (Port 2) + SNES Controller (Port 1/2)
 * Auto-probes Port 2 for the Uzebus 0xCC PS/2 adapter at boot.
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "irc_config.h"
#include "irc_input.h"

#define PS2_CMD_SEND_END   0x01u
#define PS2_CMD_DEVICE_ID  0x02u
#define PS2_MAX_SCANCODE   0x7Du

#define PS2_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")
#define PS2_WAIT_100NS() asm volatile("lpm\n\t")

static uint8_t  ps2_mods;
static uint8_t  ps2_up;
static uint8_t  ps2_ext;
static uint8_t  ps2_pause;
static uint16_t pad_prev;
static uint16_t pad_rep_btn;
static uint8_t  pad_rep_cnt;

static const uint8_t ps2_keymap[PS2_MAX_SCANCODE + 1u] PROGMEM = {
    /* 0x00..0x0F */
    0, 0, 0, KEY_F5, KEY_F3, KEY_F1, KEY_F2, 0,
    0, 0, KEY_F8, KEY_F6, KEY_F4, KEY_TAB, '`', 0,
    /* 0x10..0x1F */
    0, 0, 0, 0, 0, 'q', '1', 0,  0, 0, 'z', 's', 'a', 'w', '2', 0,
    /* 0x20..0x2F */
    0, 'c', 'x', 'd', 'e', '4', '3', 0,  0, ' ', 'v', 'f', 't', 'r', '5', 0,
    /* 0x30..0x3F */
    0, 'n', 'b', 'h', 'g', 'y', '6', 0,  0, 0, 'm', 'j', 'u', '7', '8', 0,
    /* 0x40..0x4F */
    0, ',', 'k', 'i', 'o', '0', '9', 0,  0, '.', '/', 'l', ';', 'p', '-', 0,
    /* 0x50..0x5F */
    0, 0, '\'', 0, '[', '=', 0, 0,  0, 0, KEY_ENTER, ']', 0, '\\', 0, 0,
    /* 0x60..0x6F */
    0, 0, 0, 0, 0, 0, KEY_BKSP, 0,  0, '1', 0, '4', '7', 0, 0, 0,
    /* 0x70..0x7D */
    '0', '.', '2', '5', '6', '8', KEY_ESC, 0,  0, '+', '3', '-', '*', '9'
};

static const char ps2_shift_pairs[] PROGMEM =
    "1!2@3#4$5%6^7&8*9(0)-_=+[{]}\\|;:'\",<.>/?`~";

static void ps2_start_cond(void) {
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for (uint8_t i = 0u; i < 5u; i++) PS2_WAIT_200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    for (uint8_t i = 0u; i < 5u; i++) PS2_WAIT_200NS();
}

static uint8_t ps2_xfer_byte(uint8_t cmd) {
    uint8_t data = 0u;
    for (uint8_t i = 0u; i < 8u; i++) {
        data <<= 1;
        if (cmd & 0x80u) JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
        else             JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        cmd <<= 1;
        PS2_WAIT_100NS();
        if (JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) data |= 1u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    }
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    return data;
}

static uint8_t ps2_decode(uint8_t sc) {
    if (sc == 0u) return 0u;
    if (ps2_pause) { ps2_pause--; return 0u; }
    if (sc == 0xE0u) { ps2_ext = 1u; return 0u; }
    if (sc == 0xE1u) { ps2_pause = 7u; return 0u; }
    if (sc == 0xF0u) { ps2_up = 1u; return 0u; }

    if (ps2_up) {
        ps2_up = 0u;
        if (sc == 0x12u || sc == 0x59u) ps2_mods &= (uint8_t)~KEY_MOD_SHIFT;
        else if (sc == 0x14u)           ps2_mods &= (uint8_t)~KEY_MOD_CTRL;
        else if (sc == 0x11u)           ps2_mods &= (uint8_t)~KEY_MOD_ALT;
        ps2_ext = 0u;
        return 0u;
    }

    if (sc == 0x12u || sc == 0x59u) { ps2_mods |= KEY_MOD_SHIFT; ps2_ext = 0u; return 0u; }
    if (sc == 0x14u)                { ps2_mods |= KEY_MOD_CTRL;  ps2_ext = 0u; return 0u; }
    if (sc == 0x11u)                { ps2_mods |= KEY_MOD_ALT;   ps2_ext = 0u; return 0u; }

    if (ps2_ext) {
        ps2_ext = 0u;
        switch (sc) {
            case 0x69u: return KEY_END;
            case 0x6Bu: return KEY_LEFT;
            case 0x6Cu: return KEY_HOME;
            case 0x71u: return KEY_DEL;
            case 0x72u: return KEY_DOWN;
            case 0x74u: return KEY_RIGHT;
            case 0x75u: return KEY_UP;
            case 0x7Au: return KEY_PGDN;
            case 0x7Du: return KEY_PGUP;
            case 0x5Au: return KEY_ENTER;
            case 0x4Au: return '/';
            default:    return 0u;
        }
    }

    if (sc == 0x83u) return KEY_F7;
    if (sc <= PS2_MAX_SCANCODE) {
        uint8_t k = pgm_read_byte(&ps2_keymap[sc]);
        if (k && (ps2_mods & KEY_MOD_SHIFT) && sc < 0x60u) {
            if (k >= 'a' && k <= 'z') return (uint8_t)(k - 32u);
            for (uint8_t i = 0u; i < 42u; i += 2u) {
                if (pgm_read_byte(&ps2_shift_pairs[i]) == k)
                    return pgm_read_byte(&ps2_shift_pairs[i + 1u]);
            }
        }
        return k;
    }
    return 0u;
}

void IrcInputInit(void) {
    ps2_mods = ps2_up = ps2_ext = ps2_pause = 0u;
    pad_prev = 0u;
    pad_rep_btn = 0u;
    pad_rep_cnt = 0u;
    g_ps2_ok = 0u;

    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);

    ps2_start_cond();
    (void)ps2_xfer_byte(PS2_CMD_DEVICE_ID);
    for (uint8_t i = 0u; i < 4u; i++) PS2_WAIT_200NS();
    uint8_t id = ps2_xfer_byte(PS2_CMD_SEND_END);

    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);

    if (id == 0xCCu) g_ps2_ok = 1u;
}

void IrcInputPoll(irc_input_ev_t *ev) {
    ev->key = KEY_NONE;
    ev->mods = ps2_mods;

    if (g_ps2_ok) {
        for (uint8_t tries = 0u; tries < 4u; tries++) {
            ps2_start_cond();
            uint8_t sc = ps2_xfer_byte(PS2_CMD_SEND_END);
            JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
            JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
            if (sc == 0u || sc == 0xFFu) break;
            uint8_t k = ps2_decode(sc);
            if (k != KEY_NONE) {
                ev->key = k;
                ev->mods = ps2_mods;
                break;
            }
        }
    }

    uint16_t p1 = ReadJoypad(0);
    if (!g_ps2_ok) p1 |= ReadJoypad(1);
    uint16_t edge = (uint16_t)(p1 & (uint16_t)~pad_prev);
    pad_prev = p1;

    /* Smooth D-Pad auto-repeat for scrolling & OSK navigation */
    uint16_t dpad = (uint16_t)(p1 & (BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT));
    if (dpad) {
        if (dpad == pad_rep_btn) {
            if (++pad_rep_cnt >= 16u) {
                pad_rep_cnt = 12u; /* repeat every 4 frames (~15 Hz) */
                edge |= dpad;
            }
        } else {
            pad_rep_btn = dpad;
            pad_rep_cnt = 0u;
        }
    } else {
        pad_rep_btn = 0u;
        pad_rep_cnt = 0u;
    }

    ev->pad_now  = p1;
    ev->pad_edge = edge;
}
