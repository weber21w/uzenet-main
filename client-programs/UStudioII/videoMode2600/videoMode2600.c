#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/*
 * RCA Studio II (1977) 4 Switchable CRT Phosphor Themes (0..7) + 1977 RCA Console UI (8..15)
 * Uzebox DAC format: BBGGGRRR
 */
static const uint8_t studio2_palette[16] PROGMEM = {
    /* 0..7: 4 Switchable CDP1861 Pixie CRT Phosphor Pairs (bg, fg) */
    0x00, /*  0: 1977 B&W TV Background (Black) */
    0xFF, /*  1: 1977 B&W TV Foreground (Crisp White) */
    0x08, /*  2: P31 Green CRT Background (Deep Green) */
    0x3B, /*  3: P31 Green CRT Foreground (Bright Phosphor Green) */
    0x09, /*  4: Amber CRT Background (Dark Warm Umber) */
    0x2F, /*  5: Amber CRT Foreground (Bright Warm Amber) */
    0x80, /*  6: Studio III / Victory Background (Deep Cobalt Blue) */
    0x3F, /*  7: Studio III / Victory Foreground (Bright Gold) */
    /* 8..15: 1977 RCA Studio II Charcoal / Brushed Silver / Crimson UI Accents */
    0x49, /*  8: Console Charcoal */
    0xAD, /*  9: Brushed Silver */
    0x07, /* 10: RCA Crimson Red */
    0x3F, /* 11: Bright Yellow */
    0x38, /* 12: Emerald Green */
    0xF8, /* 13: Bright Cyan */
    0xC9, /* 14: Royal Highlight Blue */
    0xFF  /* 15: Pure White */
};

void InitializeVideoMode(void) {
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&studio2_palette[i]);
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
