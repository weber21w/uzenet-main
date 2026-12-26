#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 built-in 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic TMS9918A 16-color palette (for SG-1000 / Mode 0..3 fallback)
 *   1: Browser Menu UI 16-color palette (Sega Master System blue/red theme)
 * In SMS/Game Gear Mode 4, usms_video_set_custom_palette() updates coleco_pal_hi/lo
 * dynamically from the live SMS/GG CRAM palette every time pal_gen advances. */
static const uint8_t k_usms_palettes[2][16] PROGMEM = {
    /* 0: TMS9918A 16-Color Palette (SG-1000 / legacy VDP modes) */
    {
        0x00, /*  0: Transparent / Black */
        0x00, /*  1: Black               */
        0x31, /*  2: Medium Green        */
        0x7B, /*  3: Light Green         */
        0xD2, /*  4: Dark Blue           */
        0xEC, /*  5: Light Blue          */
        0x15, /*  6: Dark Red            */
        0xFA, /*  7: Cyan                */
        0x1F, /*  8: Medium Red          */
        0x6F, /*  9: Light Red           */
        0x2E, /* 10: Dark Yellow         */
        0x77, /* 11: Light Yellow        */
        0x21, /* 12: Dark Green          */
        0x95, /* 13: Magenta             */
        0xAD, /* 14: Gray                */
        0xFF  /* 15: White               */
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
        0xC0, /* 10: Sega Blue */
        0xE4, /* 11: Light Blue */
        0xFA, /* 12: Cyan */
        0x18, /* 13: Dark Green */
        0x72, /* 14: Bright Green */
        0x75  /* 15: Olive */
    }
};

void usms_video_set_custom_palette(const uint8_t pal16[16]) {
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = pal16[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = pal16[b & 0x0Fu];
    }
}

void usms_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = USMS_PAL_MENU;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_usms_palettes[idx][i]);
    }
    usms_video_set_custom_palette(p);
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    usms_video_set_palette(USMS_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
