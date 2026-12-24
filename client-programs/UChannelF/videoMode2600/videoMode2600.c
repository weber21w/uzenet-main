#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/*
 * Fairchild Channel F (1976) Authentic 8-Color Palette (indices 0..7) + 1976 Woodgrain UI (8..15)
 * Uzebox DAC format: BBGGGRRR
 */
static const uint8_t channelf_palette[16] PROGMEM = {
    /* 0..7: Hardware Fairchild Channel F 8 Colors */
    0x00, /*  0: Black       (#101010) */
    0xFF, /*  1: White       (#FCFCFC) */
    0x47, /*  2: Vivid Red   (#FF3153) */
    0xD2, /*  3: Cobalt Blue (#4B3FFF) */
    0x78, /*  4: Vivid Green (#02CC5D) */
    0xBC, /*  5: Light Green (#91FFAA) */
    0xFE, /*  6: Light Blue  (#CECDFF) */
    0xF6, /*  7: Light Gray  (#E0E0E0) */
    /* 8..15: 1976 Fairchild Woodgrain / Brass Console UI Accents */
    0x03, /*  8: Deep Walnut Woodgrain */
    0x1B, /*  9: Warm Brass / Gold */
    0x49, /* 10: Console Charcoal */
    0x3F, /* 11: Bright Yellow */
    0x07, /* 12: Signal Red */
    0x38, /* 13: Emerald Green */
    0xF8, /* 14: Bright Cyan */
    0xC9  /* 15: Royal Blue */
};

void InitializeVideoMode(void) {
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&channelf_palette[i]);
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
