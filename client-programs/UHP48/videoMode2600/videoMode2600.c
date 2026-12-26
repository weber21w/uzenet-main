#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 built-in 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic HP-48G / 48GX Palette:
 *      0..11  = Matte dark charcoal body, HP-48GX signature teal/cyan & purple shift accents
 *      12..15 = Crisp 4-shade HP-48 green-sage passive LCD (Off / Light / Dark / Deep Ink)
 *   1: Browser / Party Lobby UI Palette */
static const uint8_t k_uhp48_palettes[2][16] PROGMEM = {
    /* 0: HP-48GX + 4-Shade Grayscale LCD */
    {
        0x00, /*  0: Pitch Black (key borders / divider) */
        0x49, /*  1: HP Charcoal Body */
        0x52, /*  2: Dark Slate Key */
        0xFF, /*  3: Pure White (key legends) */
        0x92, /*  4: Pewter Gray (bezel / number keys) */
        0xCC, /*  5: HP-48 Left-Shift Purple! */
        0x27, /*  6: Cursor Orange */
        0x0E, /*  7: Red (ON / Alert) */
        0xA8, /*  8: HP-48GX Signature Teal/Cyan (Right-Shift / Soft-keys!) */
        0x71, /*  9: Olive-Slate Bezel */
        0xFA, /* 10: Bright Cyan (status / active mode) */
        0x72, /* 11: Emerald Green */
        0xB5, /* 12: LCD_C0 — Classic HP-48 pale sage-green LCD off */
        0x95, /* 13: LCD_C1 — Light olive-gray (1/3 shade) */
        0x54, /* 14: LCD_C2 — Dark sage-gray  (2/3 shade) */
        0x08  /* 15: LCD_C3 — Deep crisp HP ink (3/3 shade) */
    },
    /* 1: Browser / Party Lobby UI Palette */
    {
        0x00, /*  0: Black */
        0x52, /*  1: Dark Gray */
        0xAD, /*  2: Light Gray */
        0xFF, /*  3: White */
        0x14, /*  4: Brown */
        0x3F, /*  5: Yellow */
        0x27, /*  6: Orange */
        0x0E, /*  7: Red */
        0x97, /*  8: Pink */
        0xCC, /*  9: Purple */
        0xC0, /* 10: Deep Blue */
        0xE4, /* 11: Light Blue */
        0xFA, /* 12: Cyan */
        0x18, /* 13: Dark Green */
        0x72, /* 14: Bright Green */
        0x75  /* 15: Olive */
    }
};

void uhp48_video_set_custom_palette(const uint8_t pal16[16]) {
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = pal16[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = pal16[b & 0x0Fu];
    }
}

void uhp48_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UHP48_PAL_CALC;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_uhp48_palettes[idx][i]);
    }
    uhp48_video_set_custom_palette(p);
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uhp48_video_set_palette(UHP48_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
