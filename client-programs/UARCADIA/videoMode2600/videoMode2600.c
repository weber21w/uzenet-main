#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

#define UZE_RGB(r, g, b) ((uint8_t)(((b) & 0xC0u) | (((g) >> 2) & 0x38u) | ((r) >> 5)))

static const uint8_t k_uarcadia_palettes[2][16] PROGMEM = {
    /* 0: Authentic Signetics 2637 UVI 8-Color Palette + 1982 Arcadia Bezel */
    {
        UZE_RGB(0xFF, 0xFF, 0xFF), /* 0: White */
        UZE_RGB(0xFF, 0xE8, 0x20), /* 1: Yellow */
        UZE_RGB(0x28, 0xF0, 0xF8), /* 2: Cyan */
        UZE_RGB(0x28, 0xE0, 0x40), /* 3: Green */
        UZE_RGB(0xE8, 0x40, 0xE0), /* 4: Magenta */
        UZE_RGB(0xF0, 0x28, 0x28), /* 5: Red */
        UZE_RGB(0x28, 0x48, 0xE0), /* 6: Blue */
        UZE_RGB(0x00, 0x00, 0x00), /* 7: Black */
        UZE_RGB(0x28, 0x20, 0x28), /* 8: Arcadia Charcoal Bezel */
        UZE_RGB(0xB8, 0xB8, 0xC0), /* 9: Silver Trim */
        0x00, 0x52, 0xAD, 0xFF, 0x27, 0x0E
    },
    /* 1: Browser / Party Lobby UI Palette */
    {
        0x00, 0x52, 0xAD, 0xFF, 0x14, 0x3F, 0x27, 0x0E,
        0x97, 0xCC, 0xC0, 0xE4, 0xFA, 0x18, 0x72, 0x75
    }
};

void uarcadia_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UARCADIA_PAL_UVI;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&k_uarcadia_palettes[idx][i]);
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uarcadia_video_set_palette(UARCADIA_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
