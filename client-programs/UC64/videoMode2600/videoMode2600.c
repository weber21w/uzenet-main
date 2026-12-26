#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 selectable 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic Commodore 64 Pepto 16-color VIC-II palette
 *   1: Browser Menu UI 16-color palette */
static const uint8_t k_uc64_palettes[2][16] PROGMEM = {
    /* 0: Authentic Commodore 64 Pepto 16-color Palette (VIC-II indices 0..15) */
    {
        0x00, /*  0: Black       */
        0xFF, /*  1: White       */
        0x54, /*  2: Red         */
        0xAB, /*  3: Cyan        */
        0x94, /*  4: Purple      */
        0x62, /*  5: Green       */
        0x8A, /*  6: Blue        */
        0x75, /*  7: Yellow      */
        0x14, /*  8: Orange      */
        0x12, /*  9: Brown       */
        0x5D, /* 10: Light Red   */
        0x52, /* 11: Dark Gray   */
        0x5B, /* 12: Med Gray    */
        0xB4, /* 13: Light Green */
        0xDB, /* 14: Light Blue  */
        0xA4  /* 15: Light Gray  */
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
        0x8A, /* 10: C64 Blue */
        0xDB, /* 11: C64 Light Blue */
        0xF1, /* 12: Cyan */
        0x18, /* 13: Dark Green */
        0x72, /* 14: Bright Green */
        0x75  /* 15: Olive */
    }
};

void uc64_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UC64_PAL_MENU;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_uc64_palettes[idx][i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uc64_video_set_palette(UC64_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
