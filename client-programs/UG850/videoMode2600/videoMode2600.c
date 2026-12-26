#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 built-in 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic Sharp PC-G850V / G850VS Pocket Computer Palette:
 *      0..11  = Matte Japanese graphite body, Sharp teal/orange/blue function keys, ivory QWERTY
 *      12..15 = Crisp Sharp 144x48 STN monochrome/gray-blue LCD
 *   1: Browser / Party Lobby UI Palette */
static const uint8_t k_ug850_palettes[2][16] PROGMEM = {
    /* 0: Sharp PC-G850V + 144x48 LCD */
    {
        0x00, /*  0: Pitch Black (key outline / divider) */
        0x49, /*  1: Sharp Matte Graphite Body */
        0x52, /*  2: Dark Charcoal Key */
        0xFF, /*  3: Pure White (legends) */
        0xAD, /*  4: Light Silver (QWERTY / num keys) */
        0x3F, /*  5: Sharp Amber/Yellow (SHIFT / 2ndF) */
        0x27, /*  6: Bright Orange (cursor highlight / BASIC) */
        0x0E, /*  7: Red (BRK / OFF) */
        0xC0, /*  8: Sharp Cobalt Blue (TEXT / RUN / ENTER) */
        0x92, /*  9: Brushed Steel Bezel */
        0xFA, /* 10: Cyan (active status bar) */
        0x72, /* 11: Sharp Green (C / ASM badge) */
        0xD6, /* 12: LCD_C0 — Crisp Sharp cool silver-sage LCD off */
        0x94, /* 13: LCD_C1 — Light STN pixel */
        0x52, /* 14: LCD_C2 — Dark STN pixel */
        0x40  /* 15: LCD_C3 — Deep crisp Sharp navy-black STN ink! */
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

void ug850_video_set_custom_palette(const uint8_t pal16[16]) {
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = pal16[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = pal16[b & 0x0Fu];
    }
}

void ug850_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UG850_PAL_CALC;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_ug850_palettes[idx][i]);
    }
    ug850_video_set_custom_palette(p);
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    ug850_video_set_palette(UG850_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
