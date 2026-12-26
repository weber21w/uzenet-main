#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 selectable 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic Commodore VIC-20 (6560/6561 VIC-I) 16-color palette (8 primary + 8 pastel)
 *   1: Browser Menu UI 16-color palette */
static const uint8_t k_uvic20_palettes[2][16] PROGMEM = {
    /* 0: Authentic VIC-20 16-Color Palette (indices 0..15) */
    {
        0x00, /*  0: Black        */
        0xFF, /*  1: White        */
        0x0D, /*  2: Red          */
        0xFA, /*  3: Cyan         */
        0x95, /*  4: Purple       */
        0x72, /*  5: Green        */
        0x89, /*  6: Blue         */
        0x76, /*  7: Yellow       */
        0x1E, /*  8: Orange       */
        0x6F, /*  9: Light Orange */
        0xA7, /* 10: Pink         */
        0xFD, /* 11: Light Cyan   */
        0xE6, /* 12: Light Purple */
        0xBC, /* 13: Light Green  */
        0xE4, /* 14: Light Blue   */
        0xBF  /* 15: Light Yellow */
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
        0x89, /* 10: VIC Blue */
        0xE4, /* 11: Light Blue */
        0xFA, /* 12: VIC Cyan */
        0x18, /* 13: Dark Green */
        0x72, /* 14: Bright Green */
        0x75  /* 15: Olive */
    }
};

void uvic20_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UVIC20_PAL_MENU;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_uvic20_palettes[idx][i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uvic20_video_set_palette(UVIC20_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
