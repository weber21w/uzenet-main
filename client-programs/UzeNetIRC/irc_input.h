/*
 * UzeNetIRC — Unified PS/2 Keyboard (Uzebus Port 2) & SNES Joypad Driver
 */
#ifndef IRC_INPUT_H
#define IRC_INPUT_H

#include <stdint.h>

/* Modifier flags */
#define KEY_MOD_SHIFT  0x01u
#define KEY_MOD_CTRL   0x02u
#define KEY_MOD_ALT    0x04u

/* Special keycodes (0x80..0x9F so ASCII 0x20..0x7E stays clean) */
#define KEY_NONE       0x00u
#define KEY_BKSP       0x08u
#define KEY_TAB        0x09u
#define KEY_ENTER      0x0Du
#define KEY_ESC        0x1Bu

#define KEY_UP         0x80u
#define KEY_DOWN       0x81u
#define KEY_LEFT       0x82u
#define KEY_RIGHT      0x83u
#define KEY_HOME       0x84u
#define KEY_END        0x85u
#define KEY_PGUP       0x86u
#define KEY_PGDN       0x87u
#define KEY_DEL        0x88u
#define KEY_F1         0x91u
#define KEY_F2         0x92u
#define KEY_F3         0x93u
#define KEY_F4         0x94u
#define KEY_F5         0x95u
#define KEY_F6         0x96u
#define KEY_F7         0x97u
#define KEY_F8         0x98u

typedef struct {
    uint8_t  key;       /* ASCII or KEY_* */
    uint8_t  mods;      /* KEY_MOD_* */
    uint16_t pad_now;   /* Held SNES buttons */
    uint16_t pad_edge;  /* Newly pressed or auto-repeated D-Pad buttons */
} irc_input_ev_t;

void IrcInputInit(void);
void IrcInputPoll(irc_input_ev_t *ev);

#endif /* IRC_INPUT_H */
