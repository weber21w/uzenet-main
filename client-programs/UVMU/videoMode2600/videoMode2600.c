#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 built-in 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic 1998 Sega Dreamcast VMU Pearl-White / Dreamcast Blue / Orange + Sage-Green LCD
 *   1: Browser / Party Lobby UI Palette */
static const uint8_t k_uvmu_palettes[2][16] PROGMEM = {
    /* 0: Dreamcast VMU Shell + 48x32 Reflective LCD */
    {
        0x00, /*  0: Black */
        0xF6, /*  1: Pearl Dreamcast Shell White-Gray */
        0xAD, /*  2: Shell Shadow Gray */
        0xFF, /*  3: Pure White */
        0xC0, /*  4: Sega Dreamcast Blue */
        0x27, /*  5: Dreamcast Swirl Orange */
        0x52, /*  6: Dark Charcoal Button */
        0x3F, /*  7: Active Button Highlight Yellow */
        0x49, /*  8: LCD Bezel Charcoal */
        0xD6, /*  9: Silver Trim */
        0xFA, /* 10: Cyan Accent */
        0x72, /* 11: Green Accent */
        0xB6, /* 12: C_LCD_BG — Classic Dreamcast VMU sage-green LCD off */
        0x94, /* 13: C_LCD_SH — Dim inactive VMU icon */
        0x52, /* 14: C_LCD_MD — Mid shadow */
        0x40  /* 15: C_LCD_PX — Deep crisp VMU LCD ink! */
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

void uvmu_video_set_custom_palette(const uint8_t pal16[16]) {
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = pal16[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = pal16[b & 0x0Fu];
    }
}

void uvmu_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UVMU_PAL_SHELL;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&k_uvmu_palettes[idx][i]);
    uvmu_video_set_custom_palette(p);
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uvmu_video_set_palette(UVMU_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
