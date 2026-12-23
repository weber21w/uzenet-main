#include <avr/pgmspace.h>
#include <uzebox.h>
#include "videoMode2600.h"

extern volatile unsigned char uzos_video_prearm_enable;

/* 2 selectable 16-color palettes (Uzebox BBGGGRRR DAC):
 *   0: Authentic MC6847 CoCo 16-color palette (ALL 8 SG4 + Text + Artifact + HUD!)
 *   1: Browser Menu UI 16-color palette */
static const uint8_t k_ucoco_palettes[2][16] PROGMEM = {
    /* 0: Authentic TRS-80 CoCo MC6847 Palette */
    {
        0x00, /*  0: Black */
        0x38, /*  1: MC6847 Bright Green (CSS0 C0 / Text BG / SG4 0) */
        0x3F, /*  2: MC6847 Yellow       (CSS0 C1 / SG4 1) */
        0xC8, /*  3: MC6847 Blue         (CSS0 C2 / SG4 2) */
        0x0E, /*  4: MC6847 Red          (CSS0 C3 / SG4 3) */
        0xFF, /*  5: MC6847 Buff/White   (CSS1 C0 / SG4 4) */
        0xF1, /*  6: MC6847 Cyan         (CSS1 C1 / SG4 5) */
        0xCF, /*  7: MC6847 Magenta      (CSS1 C2 / SG4 6) */
        0x27, /*  8: MC6847 Orange       (CSS1 C3 / SG4 7) */
        0x08, /*  9: MC6847 Dark Green   (Text FG on Green screen) */
        0x14, /* 10: MC6847 Dark Orange  (CSS1 Text FG on Orange) */
        0xEA, /* 11: NTSC Artifact Blue  (PMODE 4 Artifact C1) */
        0x88, /* 12: HUD Dark Blue */
        0xAD, /* 13: HUD Light Gray */
        0x52, /* 14: HUD Dark Gray */
        0x72  /* 15: HUD Bright Emerald */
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

void ucoco_video_set_palette(uint8_t idx) {
    if (idx >= 2u) idx = UCOCO_PAL_MENU;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&k_ucoco_palettes[idx][i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    uzos_video_prearm_enable = 0;
    ucoco_video_set_palette(UCOCO_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void ProcessMouseMovement(void) {}
