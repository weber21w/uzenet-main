#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/*
 * Casio PV-1000 (1983) Exact RGB111 8-Color Palette (indices 0..7) + UI Palette (8..15)
 * Uzebox DAC format: BBGGGRRR
 */
static const uint8_t pv1000_palette[16] PROGMEM = {
    /* 0..7: Hardware NEC D65010G031 RGB111 */
    0x00, /*  0: Black   (000) */
    0x07, /*  1: Red     (001) */
    0x38, /*  2: Green   (010) */
    0x3F, /*  3: Yellow  (011) */
    0xC0, /*  4: Blue    (100) */
    0xC7, /*  5: Magenta (101) */
    0xF8, /*  6: Cyan    (110) */
    0xFF, /*  7: White   (111) */
    /* 8..15: Casio PV-1000 Console UI Accents */
    0x49, /*  8: Charcoal Slate */
    0xAD, /*  9: Casio Brushed Silver */
    0x80, /* 10: Deep Casio Navy */
    0xC9, /* 11: Royal Casio Blue */
    0x27, /* 12: Amber Orange */
    0x71, /* 13: Emerald Green */
    0xDB, /* 14: Sky Blue */
    0x1B  /* 15: Dark Gold */
};

void InitializeVideoMode(void) {
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&pv1000_palette[i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void InitMusicPlayer(const struct PatchStruct *patchPointersParam) { (void)patchPointersParam; }
void ProcessMusic(void) {}
