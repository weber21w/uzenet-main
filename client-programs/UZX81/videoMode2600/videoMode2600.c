#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/*
 * Authentic Sinclair ZX81 4-CRT + Membrane Browser 16-Color Palette (Uzebox BBGGGRRR):
 *   0..3   : Classic Sinclair Paper White CRT (white, black, light grey, dark grey)
 *   4..7   : P31 Green Phosphor CRT (dark green BG, bright green, dim/mid stipple)
 *   8..11  : P3 Amber Phosphor CRT (dark amber BG, bright amber, dim/mid stipple)
 *   12..15 : Iconic Sinclair ZX81 Case & Membrane Keyboard UI accents
 */
static const uint8_t uzx81_palette[16] PROGMEM = {
    0xFF, /* 0  Sinclair Paper White */
    0x00, /* 1  Jet Black Ink */
    0xAD, /* 2  Light Stipple Grey (0x08/0x09/0x0A) */
    0x52, /* 3  Dark Stipple Grey (0x88/0x89/0x8A) */
    0x08, /* 4  P31 Green Phosphor BG */
    0x7A, /* 5  Bright P31 Green */
    0x18, /* 6  Dim Green Stipple */
    0x29, /* 7  Mid Green Stipple */
    0x01, /* 8  P3 Amber Phosphor BG */
    0x2F, /* 9  Bright P3 Amber */
    0x0B, /* 10 Dim Amber Stipple */
    0x1D, /* 11 Mid Amber Stipple */
    0x49, /* 12 Sinclair Case Charcoal */
    0x06, /* 13 Sinclair Crimson Red */
    0xF2, /* 14 Sinclair Ice Cyan */
    0x77, /* 15 Sinclair Warm Gold */
};

void InitializeVideoMode(void) {
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&uzx81_palette[i]);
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
