#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

#define UZE_RGB(r, g, b) ((uint8_t)(((b) & 0xC0u) | (((g) >> 2) & 0x38u) | ((r) >> 5)))

static const uint8_t k_uoric_palettes[2][16] PROGMEM = {
    /* 0: Authentic Oric-1 / Atmos ULA 8-Color RGB Palette */
    {
        UZE_RGB(0x00, 0x00, 0x00), /* 0: Black */
        UZE_RGB(0xF8, 0x20, 0x20), /* 1: Red */
        UZE_RGB(0x20, 0xE8, 0x38), /* 2: Green */
        UZE_RGB(0xFF, 0xE8, 0x20), /* 3: Yellow */
        UZE_RGB(0x28, 0x58, 0xF8), /* 4: Blue */
        UZE_RGB(0xF8, 0x38, 0xE8), /* 5: Magenta */
        UZE_RGB(0x28, 0xF0, 0xF8), /* 6: Cyan */
        UZE_RGB(0xFF, 0xFF, 0xFF), /* 7: White */
        0x00, 0x52, 0xAD, 0xFF, 0x27, 0x0E, 0xC0, 0x72
    },
    /* 1: Browser / Party Lobby UI Palette */
    {
        0x00, 0x52, 0xAD, 0xFF, 0x14, 0x3F, 0x27, 0x0E,
        0x97, 0xCC, 0xC0, 0xE4, 0xFA, 0x18, 0x72, 0x75
    }
};

void uoric_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UORIC_PAL_ULA;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&k_uoric_palettes[idx][i]);
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uoric_video_set_palette(UORIC_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
