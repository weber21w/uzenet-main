#pragma once

#include <stdint.h>

/* Modifier bitmask */
#define UOS_MOD_SHIFT  0x01u
#define UOS_MOD_CTRL   0x02u
#define UOS_MOD_ALT    0x04u
#define UOS_MOD_WIN    0x08u

/* Special non-ASCII key codes returned by UosPs2PollKey() */
#define UOS_KEY_NONE   0x00u
#define UOS_KEY_DEL    0x06u
#define UOS_KEY_HOME   0x07u
#define UOS_KEY_BKSP   0x08u
#define UOS_KEY_TAB    0x09u
#define UOS_KEY_END    0x0Au
#define UOS_KEY_ENTER  0x0Du
#define UOS_KEY_F1     0x0Eu
#define UOS_KEY_F2     0x0Fu
#define UOS_KEY_F3     0x10u
#define UOS_KEY_F4     0x11u
#define UOS_KEY_F5     0x12u
#define UOS_KEY_F6     0x13u
#define UOS_KEY_PRTSC  0x14u
#define UOS_KEY_UP     0x1Au
#define UOS_KEY_ESC    0x1Bu
#define UOS_KEY_DOWN   0x1Cu
#define UOS_KEY_LEFT   0x1Du
#define UOS_KEY_RIGHT  0x1Eu

/* Probe Port 2 for a Uzebox PS/2 keyboard dongle (Device ID == 0xCC).
 * Returns 1 if detected, 0 if absent (leaving Port 2 free for Joypad/Mouse). */
uint8_t UosPs2Init(void);
uint8_t UosPs2Present(void);

/* Poll Port 2 Uzebus PS/2 keyboard (no-op returning 0 if not present).
 * Returns decoded ASCII (0x20..0x7E) or UOS_KEY_* code, or 0 if no key. */
uint8_t UosPs2PollKey(void);

/* Feed a raw PS/2 Set-2 scancode byte through the decoder (returns decoded key or 0). */
uint8_t UosPs2DecodeByte(uint8_t sc);

/* Current modifier bitmask (UOS_MOD_*). */
uint8_t UosPs2Modifiers(void);

/* Keyboard layout: 0=US ANSI, 1=UK ISO-102. */
extern uint8_t ps2_layout;
