#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 selectable 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic Apple II NTSC 16-color palette (Lo-Res 0..15 + Hi-Res 6-color + Phosphor Text!)
 *   1: Browser Menu UI 16-color palette */
static const uint8_t k_uapple2_palettes[2][16] PROGMEM = {
    /* 0: Authentic Apple II NTSC Lo-Res (0..15) & Hi-Res (0,3,6,9,12,15) Palette */
    {
        0x00, /*  0: Black */
        0x46, /*  1: Magenta / Deep Red */
        0x80, /*  2: Dark Blue */
        0xCD, /*  3: Purple / Violet  (Hi-Res Violet) */
        0x18, /*  4: Dark Green */
        0x5B, /*  5: Dark Gray */
        0xE1, /*  6: Medium Blue      (Hi-Res Blue) */
        0xEB, /*  7: Light Blue */
        0x13, /*  8: Brown */
        0x1F, /*  9: Orange / Amber   (Hi-Res Orange / Amber CRT) */
        0xAD, /* 10: Light Gray */
        0xA7, /* 11: Pink */
        0x39, /* 12: Bright Green     (Hi-Res Green / Green CRT) */
        0x3F, /* 13: Yellow */
        0xBA, /* 14: Aqua */
        0xFF  /* 15: White            (Hi-Res White / White CRT) */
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

void uapple2_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UAPPLE2_PAL_MENU;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_uapple2_palettes[idx][i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uapple2_video_set_palette(UAPPLE2_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
