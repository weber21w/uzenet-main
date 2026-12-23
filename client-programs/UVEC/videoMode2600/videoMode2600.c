#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 5 selectable 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Color CRT Overlay (1..5 Cyan/Blue, 6..10 Green/Yellow, 11..15 Red/Orange)
 *   1: P4 Classic White Vectrex CRT phosphor ramp
 *   2: P31 Green Oscilloscope/Arcade CRT phosphor ramp
 *   3: P3 Amber CRT phosphor ramp
 *   4: Browser UI 16-color palette */
static const uint8_t k_uvec_palettes[5][16] PROGMEM = {
    /* 0: Color CRT Overlay */
    {
        0x00,
        0x40, 0x88, 0xD0, 0xF1, 0xFF, /* 1..5:  Cyan/Blue playfield */
        0x08, 0x18, 0x32, 0x3F, 0xBF, /* 6..10: Green/Yellow top HUD */
        0x02, 0x05, 0x0E, 0x27, 0x7F  /* 11..15: Red/Orange lower danger */
    },
    /* 1: P4 Classic White Phosphor */
    {
        0x00, 0x40, 0x41, 0x49, 0x52, 0x92, 0x93, 0x9B,
        0xA4, 0xAD, 0xB6, 0xF6, 0xFE, 0xFF, 0xFF, 0xFF
    },
    /* 2: P31 Green Phosphor */
    {
        0x00, 0x08, 0x10, 0x10, 0x18, 0x20, 0x28, 0x28,
        0x30, 0x38, 0x39, 0x72, 0x7A, 0xBB, 0xFB, 0xFF
    },
    /* 3: P3 Amber Phosphor */
    {
        0x00, 0x02, 0x04, 0x0C, 0x0D, 0x14, 0x15, 0x1D,
        0x25, 0x26, 0x2E, 0x36, 0x37, 0x3F, 0x7F, 0xFF
    },
    /* 4: Browser Menu UI Palette (matches U2600 COL_* indices) */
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

void uvec_video_set_palette(uint8_t idx) {
    if (idx >= 5u) idx = 4u;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_uvec_palettes[idx][i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    uvec_video_set_palette(UVEC_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
