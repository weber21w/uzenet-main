/*
 * Uzebox PS/2 Keyboard (Uzebus Port 2) driver for UNOS v2 (UOS_COPROC=1).
 *
 * Auto-probes Port 2 via KB_SEND_DEVICE_ID (0x02 -> 0xCC).
 * - When detected: decodes PS/2 Set-2 scancodes while Port 1 retains full
 *   SNES Mouse + SNES Joypad compatibility.
 * - When absent (real hardware without keyboard dongle): never polls Port 2
 *   after boot, preserving Port 2 SNES Joypad / Mouse compatibility too.
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "uos_ps2.h"

#define PS2_CMD_SEND_KEY   0x00u
#define PS2_CMD_SEND_END   0x01u
#define PS2_CMD_DEVICE_ID  0x02u
#define PS2_MAX_SCANCODE   0x7Du

#ifdef __AVR__
#define PS2_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")
#define PS2_WAIT_100NS() asm volatile("lpm\n\t")
#else
#define PS2_WAIT_200NS() do {} while (0)
#define PS2_WAIT_100NS() do {} while (0)
#endif

static uint8_t ps2_present;
static uint8_t ps2_mods;
static uint8_t ps2_is_up;
static uint8_t ps2_is_ext;
static uint8_t ps2_pause;
uint8_t ps2_layout; /* 0=US, 1=UK ISO-102 */

/* Compact PROGMEM PS/2 Set-2 unshifted scancode table (0 B SRAM) */
static const uint8_t ps2_keymap[PS2_MAX_SCANCODE + 1u] PROGMEM = {
    0, 0, 0, UOS_KEY_F5, UOS_KEY_F3, UOS_KEY_F1, UOS_KEY_F2, UOS_KEY_PRTSC,
    0, 0, 0, UOS_KEY_F6, UOS_KEY_F4, UOS_KEY_TAB, '`', 0,
    /* 0x10..0x1F */
    0, 0, 0, 0, 0, 'q', '1', 0,  0, 0, 'z', 's', 'a', 'w', '2', 0,
    /* 0x20..0x2F */
    0, 'c', 'x', 'd', 'e', '4', '3', 0,  0, ' ', 'v', 'f', 't', 'r', '5', 0,
    /* 0x30..0x3F */
    0, 'n', 'b', 'h', 'g', 'y', '6', 0,  0, 0, 'm', 'j', 'u', '7', '8', 0,
    /* 0x40..0x4F */
    0, ',', 'k', 'i', 'o', '0', '9', 0,  0, '.', '/', 'l', ';', 'p', '-', 0,
    /* 0x50..0x5F */
    0, 0, '\'', 0, '[', '=', 0, 0,  0, 0, UOS_KEY_ENTER, ']', 0, '\\', 0, 0,
    /* 0x60..0x6F (0x61 = ISO-102 extra backslash/pipe key next to Left Shift) */
    0, '\\', 0, 0, 0, 0, UOS_KEY_BKSP, 0,  0, '1', 0, '4', '7', 0, 0, 0,
    /* 0x70..0x7D */
    '0', '.', '2', '5', '6', '8', UOS_KEY_ESC, 0,  0, '+', '3', '-', '*', '9'
};
static const char ps2_shift_pairs[] PROGMEM =
    "1!2@3#4$5%6^7&8*9(0)-_=+[{]}\\|;:'\",<.>/?`~";

static void ps2_start_cond(void) __attribute__((noinline));
static void ps2_start_cond(void) {
    /* Uzebus start condition: CLOCK=0, LATCH=1 -> LATCH=0, CLOCK=1 */
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for (uint8_t i = 0; i < 5u; i++) PS2_WAIT_200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    for (uint8_t i = 0; i < 5u; i++) PS2_WAIT_200NS();
}

static uint8_t ps2_xfer_byte(uint8_t cmd) __attribute__((noinline));
static uint8_t ps2_xfer_byte(uint8_t cmd) {
    uint8_t data = 0;
    for (uint8_t i = 0; i < 8u; i++) {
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

uint8_t UosPs2Init(void) {
    /* Ensure controller clock starts idle-high */
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);

    /* Probe Uzebus Device ID on Port 2: byte 1 sends 0x02, byte 2 sends 0x01
     * and clocks back the 0xCC device ID if a Uzebox PS/2 dongle is attached. */
    ps2_start_cond();
    (void)ps2_xfer_byte(PS2_CMD_DEVICE_ID);
    for (uint8_t i = 0; i < 4u; i++) PS2_WAIT_200NS();
    uint8_t id = ps2_xfer_byte(PS2_CMD_SEND_END);

    /* Restore idle bus state (CLOCK=1, LATCH=0) */
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);

    if (id == 0xCCu) {
        ps2_present = 1u;
    }
    return ps2_present;
}

uint8_t UosPs2Present(void) {
    return ps2_present;
}

uint8_t UosPs2Modifiers(void) {
    return ps2_mods;
}

uint8_t UosPs2DecodeByte(uint8_t sc) {
    if (sc == 0u) return 0u;
    if (ps2_pause) {
        ps2_pause--;
        return 0u;
    }
    if (sc == 0xE0u) {
        ps2_is_ext = 1u;
        return 0u;
    }
    if (sc == 0xE1u) {
        ps2_pause = 7u;
        return 0u;
    }
    if (sc == 0xF0u) {
        ps2_is_up = 1u;
        return 0u;
    }

    if (ps2_is_up) {
        ps2_is_up = 0u;
        if (sc == 0x12u || sc == 0x59u)      ps2_mods &= (uint8_t)~UOS_MOD_SHIFT;
        else if (sc == 0x14u)                ps2_mods &= (uint8_t)~UOS_MOD_CTRL;
        else if (sc == 0x11u)                ps2_mods &= (uint8_t)~UOS_MOD_ALT;
        else if (ps2_is_ext && (sc == 0x1Fu || sc == 0x27u))
                                             ps2_mods &= (uint8_t)~UOS_MOD_WIN;
        ps2_is_ext = 0u;
        return 0u;
    }

    /* Key-down (make) code */
    if (sc == 0x12u || sc == 0x59u) { ps2_mods |= UOS_MOD_SHIFT; ps2_is_ext = 0u; return 0u; }
    if (sc == 0x14u)                { ps2_mods |= UOS_MOD_CTRL;  ps2_is_ext = 0u; return 0u; }
    if (sc == 0x11u)                { ps2_mods |= UOS_MOD_ALT;   ps2_is_ext = 0u; return 0u; }

    if (ps2_is_ext) {
        ps2_is_ext = 0u;
        switch (sc) {
            case 0x1Fu:
            case 0x27u: ps2_mods |= UOS_MOD_WIN; return UOS_KEY_ESC; /* Win toggles Start */
            case 0x69u: return UOS_KEY_END;
            case 0x6Bu: return UOS_KEY_LEFT;
            case 0x6Cu: return UOS_KEY_HOME;
            case 0x71u: return UOS_KEY_DEL;
            case 0x72u: return UOS_KEY_DOWN;
            case 0x74u: return UOS_KEY_RIGHT;
            case 0x75u: return UOS_KEY_UP;
            case 0x7Cu: return UOS_KEY_PRTSC;
            case 0x5Au: return UOS_KEY_ENTER;
            case 0x4Au: return '/';
            default:    return 0u;
        }
    }

    if (sc <= PS2_MAX_SCANCODE) {
        uint8_t k = pgm_read_byte(&ps2_keymap[sc]);
        uint8_t sh = (uint8_t)(ps2_mods & UOS_MOD_SHIFT);
        if (sc == 0x61u) return sh ? '|' : '\\';
        if (ps2_layout == 1u) {
            if (sc == 0x5Du) return sh ? '~' : '#';
            if (sh) {
                if (k == '2')  return '"';
                if (k == '\'') return '@';
                if (k == '`')  return '|';
            }
        }
        if (k && sh && sc < 0x60u) {
            if (k >= 'a' && k <= 'z') return (uint8_t)(k - 32u);
            for (uint8_t i = 0u; i < 42u; i += 2u)
                if (pgm_read_byte(&ps2_shift_pairs[i]) == k) return pgm_read_byte(&ps2_shift_pairs[i + 1u]);
        }
        return k;
    }
    return 0u;
}

uint8_t UosPs2PollKey(void) {
    if (!ps2_present) return 0u;
    /* Drain up to 4 scancode bytes per frame so 0xF0/0xE0/Shift+key resolve promptly */
    for (uint8_t tries = 0; tries < 4u; tries++) {
        ps2_start_cond();
        uint8_t sc = ps2_xfer_byte(PS2_CMD_SEND_END);
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
        if (sc == 0u || sc == 0xFFu) break;
        uint8_t k = UosPs2DecodeByte(sc);
        if (k != 0u) return k;
    }
    return 0u;
}
