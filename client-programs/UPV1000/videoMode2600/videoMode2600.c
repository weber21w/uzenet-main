#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 built-in 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic Casio PV-1000 NEC D65010G031 RGB111 8-color console palette
 *   1: Browser / Party Lobby UI Palette */
static const uint8_t k_upv1000_palettes[2][16] PROGMEM = {
    /* 0: Authentic Casio PV-1000 RGB111 (bit0=R, bit1=G, bit2=B) */
    {
        0x00, /*  0: Black   */
        0x07, /*  1: Red     */
        0x38, /*  2: Green   */
        0x3F, /*  3: Yellow  */
        0xC0, /*  4: Blue    */
        0xC7, /*  5: Magenta */
        0xF8, /*  6: Cyan    */
        0xFF, /*  7: White   */
        0x49, /*  8: Dark Slate (HUD bar bg) */
        0xAD, /*  9: Light Gray */
        0x27, /* 10: Orange  */
        0xE4, /* 11: Sky Blue */
        0x72, /* 12: Mint Green */
        0x14, /* 13: Brown   */
        0x97, /* 14: Pink    */
        0xFF  /* 15: White   */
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

void upv1000_video_set_custom_palette(const uint8_t pal16[16]) {
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = pal16[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = pal16[b & 0x0Fu];
    }
}

void upv1000_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UPV1000_PAL_GAME;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_upv1000_palettes[idx][i]);
    }
    upv1000_video_set_custom_palette(p);
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    upv1000_video_set_palette(UPV1000_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
