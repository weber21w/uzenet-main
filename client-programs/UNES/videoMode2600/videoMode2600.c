#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* Built-in 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Browser Menu UI 16-color palette (NES Red/White/Charcoal theme)
 *   1: Default 2C02 NES boot fallback palette
 * During gameplay, unes_video_set_custom_palette() dynamically syncs the live
 * 16-color palette deduced from NES 2C02 Palette RAM ($3F00-$3F1F) via FB row 200. */
static const uint8_t k_unes_palettes[2][16] PROGMEM = {
    /* 0: Browser Menu UI Palette (matches COL_* indices) */
    {
        0x00, /*  0: Black */
        0x52, /*  1: Dark Gray */
        0xAD, /*  2: Light Gray */
        0xFF, /*  3: White */
        0x14, /*  4: Brown */
        0x3F, /*  5: Yellow */
        0x27, /*  6: Orange */
        0x0E, /*  7: NES Red */
        0x97, /*  8: Pink */
        0xCC, /*  9: Purple */
        0xC0, /* 10: Deep Blue */
        0xE4, /* 11: Sky Blue */
        0xFA, /* 12: Cyan */
        0x18, /* 13: Dark Green */
        0x72, /* 14: Bright Green */
        0x75  /* 15: Olive */
    },
    /* 1: Default NES 2C02 Fallback Palette */
    {
        0x00, 0xFF, 0xE4, 0x0E, 0x3F, 0x27, 0x72, 0x18,
        0x14, 0xAD, 0x52, 0xFA, 0xC0, 0xCC, 0x97, 0x75
    }
};

void unes_video_set_custom_palette(const uint8_t pal16[16]) {
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = pal16[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = pal16[b & 0x0Fu];
    }
}

void unes_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UNES_PAL_MENU;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_unes_palettes[idx][i]);
    }
    unes_video_set_custom_palette(p);
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    unes_video_set_palette(UNES_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
