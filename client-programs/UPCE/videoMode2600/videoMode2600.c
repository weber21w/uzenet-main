#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* Authentic 16-color NEC PC Engine / TurboGrafx-16 (HuC6260 VCE RGB333) master palette
 * in Uzebox BBGGGRRR DAC format — shared cleanly by both Menu UI and PCE games! */
static const uint8_t k_upce_palette[16] PROGMEM = {
    0x00, /*  0: Deep Black / Transparent */
    0x88, /*  1: Deep Midnight / Ocean Blue */
    0xD9, /*  2: Vibrant Sky Blue */
    0xFA, /*  3: Electric Cyan */
    0x18, /*  4: Forest Jungle Green */
    0x71, /*  5: Bright Emerald Grass */
    0x3C, /*  6: Neon Lime / Leaf */
    0x0C, /*  7: Rich Terracotta / Brick */
    0x1E, /*  8: Warm Orange */
    0x6F, /*  9: Peach / Skin / Gold */
    0x3F, /* 10: Bright Arcade Yellow */
    0x07, /* 11: Crimson Arcade Red */
    0x97, /* 12: Hot Magenta / Anime Pink */
    0xCC, /* 13: Royal Purple / Nebula */
    0xA4, /* 14: Cool Steel / Silver Gray */
    0xFF  /* 15: Pure Crisp White */
};

void upce_video_init_palette(void) {
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_upce_palette[i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    upce_video_init_palette();
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
