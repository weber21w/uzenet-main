#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 built-in 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic TI-89 / TI-89 Titanium Palette:
 *      0..11  = Slate-silver titanium body, cobalt 2nd, green Diamond, white alpha, keycaps
 *      12..15 = Crisp 4-shade TI-89 high-contrast silver-sage LCD (Off / Light / Dark / Ink)
 *   1: Browser / Party Lobby UI Palette */
static const uint8_t k_uti89_palettes[2][16] PROGMEM = {
    /* 0: TI-89 Titanium + 4-Shade Grayscale LCD */
    {
        0x00, /*  0: Pitch Black (key outline / divider) */
        0x4A, /*  1: Titanium Dark Slate (casing body) */
        0x52, /*  2: Dark Charcoal (function keys) */
        0xFF, /*  3: Pure White (alpha / number keys) */
        0xAD, /*  4: Brushed Silver (number keycap / accents) */
        0xE4, /*  5: TI-89 Sky Blue (2ND key!) */
        0x27, /*  6: Bright Orange (cursor highlight) */
        0x0E, /*  7: Red (ESC / alert) */
        0xC0, /*  8: Deep Cobalt (ENTER / op keys) */
        0x92, /*  9: Steel Gray (bezel trim) */
        0xFA, /* 10: Cyan (active mode badge) */
        0x72, /* 11: TI-89 Diamond Green (DIAMOND key!) */
        0xB5, /* 12: LCD_C0 — High-contrast pale silver-sage LCD off */
        0x92, /* 13: LCD_C1 — Light gray (Plane 1 only) */
        0x52, /* 14: LCD_C2 — Dark gray  (Plane 0 only) */
        0x08  /* 15: LCD_C3 — Crisp deep black-green ink (Both planes) */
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

void uti89_video_set_custom_palette(const uint8_t pal16[16]) {
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = pal16[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = pal16[b & 0x0Fu];
    }
}

void uti89_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UTI89_PAL_CALC;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_uti89_palettes[idx][i]);
    }
    uti89_video_set_custom_palette(p);
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uti89_video_set_palette(UTI89_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
