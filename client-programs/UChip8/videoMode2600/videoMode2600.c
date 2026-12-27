#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 16-color Octo / Retro CRT Master Palette (Uzebox BBGGGRRR DAC)
 * Shared by both the UChip8 Browser UI and all 4 selectable CHIP-8/XO-CHIP palettes! */
static const uint8_t k_uchip8_palette[16] PROGMEM = {
    0x00, /*  0: Pure Black */
    0x80, /*  1: Octo Midnight Indigo (R=0,G=0,B=2) */
    0x08, /*  2: Dark CRT Green       (R=0,G=1,B=0) */
    0x0A, /*  3: Dark Amber CRT       (R=2,G=1,B=0) */
    0x49, /*  4: Slate Bezel Dark     (R=1,G=1,B=1) */
    0x9B, /*  5: Steel Bezel Light    (R=3,G=3,B=2) */
    0x28, /*  6: Mid Phosphor Green   (R=0,G=5,B=0) */
    0x7A, /*  7: Bright CRT Green     (R=2,G=7,B=1) */
    0x1E, /*  8: Warm Amber Mid       (R=6,G=3,B=0) */
    0x2F, /*  9: Bright Gold / Amber  (R=7,G=5,B=0) */
    0x47, /* 10: Octo Crimson Coral   (R=7,G=0,B=1) */
    0xFA, /* 11: Electric Cyan / Aqua (R=2,G=7,B=3) */
    0xE2, /* 12: Sky Blue             (R=2,G=4,B=3) */
    0xCD, /* 13: Neon Purple          (R=5,G=1,B=3) */
    0x7F, /* 14: Bright Lemon Yellow  (R=7,G=7,B=1) */
    0xFF  /* 15: Pure Crisp White     (R=7,G=7,B=3) */
};

void uchip8_video_init_palette(void) {
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_uchip8_palette[i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uchip8_video_init_palette();
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
