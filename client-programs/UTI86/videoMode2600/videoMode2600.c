#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 built-in 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic TI-86 / TI-83 Plus Palette:
 *      0..11  = Calculator case, dark/light keycaps, 2nd yellow, ALPHA green/blue, accents
 *      12..15 = 4-shade classic olive-green passive-matrix LCD (Off / Light / Dark / Ink)
 *   1: Browser / Party Lobby UI Palette */
static const uint8_t k_uti86_palettes[2][16] PROGMEM = {
    /* 0: Authentic TI Calculator + 4-Shade Olive LCD */
    {
        0x00, /*  0: Pitch Black (key outline / shadow) */
        0x49, /*  1: Charcoal Body (TI-86 / TI-83+ casing) */
        0x52, /*  2: Dark Slate (function keys) */
        0xFF, /*  3: Pure White (keycap legend / highlights) */
        0x92, /*  4: Medium Gray (number keys) */
        0x3F, /*  5: TI Yellow (2nd key!) */
        0x27, /*  6: Orange (cursor highlight) */
        0x0E, /*  7: Red (alert / error) */
        0xD2, /*  8: TI Blue (op/enter keys) */
        0xC0, /*  9: Deep Navy (bezel) */
        0xFA, /* 10: Cyan (active mode badge) */
        0x72, /* 11: TI Green (ALPHA key!) */
        0xB4, /* 12: LCD_C0 — Classic pale olive-sage LCD background */
        0x73, /* 13: LCD_C1 — Light LCD gray-green (1/3 shade) */
        0x6A, /* 14: LCD_C2 — Dark LCD gray-green  (2/3 shade) */
        0x08  /* 15: LCD_C3 — Deep crisp LCD black-green ink */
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

void uti86_video_set_custom_palette(const uint8_t pal16[16]) {
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = pal16[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = pal16[b & 0x0Fu];
    }
}

void uti86_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UTI86_PAL_CALC;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_uti86_palettes[idx][i]);
    }
    uti86_video_set_custom_palette(p);
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uti86_video_set_palette(UTI86_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
