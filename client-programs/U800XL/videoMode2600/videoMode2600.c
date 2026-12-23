#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 selectable 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic Atari 800XL NTSC 16-color palette (GTIA hues + GRAPHICS 0 blue + HUD)
 *   1: Browser Menu UI 16-color palette */
static const uint8_t k_u800_palettes[2][16] PROGMEM = {
    /* 0: Authentic Atari 800XL NTSC Palette */
    {
        0x00, /*  0: Black */
        0x88, /*  1: Atari Deep Blue (GRAPHICS 0 BG / HUD BG) */
        0xEA, /*  2: Atari Sky Blue  (GRAPHICS 0 Text) */
        0xFF, /*  3: White */
        0x52, /*  4: Dark Gray */
        0xAD, /*  5: Light Gray */
        0x3F, /*  6: Gold / Yellow */
        0x27, /*  7: Orange */
        0x0E, /*  8: Red */
        0xCF, /*  9: Magenta */
        0xC8, /* 10: Purple */
        0xF1, /* 11: Cyan */
        0x18, /* 12: Dark Green */
        0x38, /* 13: Bright Green */
        0x14, /* 14: Brown */
        0x75  /* 15: Olive */
    },
    /* 1: Browser Menu UI Palette (matches COL_* indices) */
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
        0x88, /* 10: Dark Blue */
        0xEA, /* 11: Sky Blue */
        0xF1, /* 12: Cyan */
        0x18, /* 13: Dark Green */
        0x72, /* 14: Bright Green */
        0x75  /* 15: Olive */
    }
};

void u800_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = U800_PAL_MENU;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_u800_palettes[idx][i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    u800_video_set_palette(U800_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
