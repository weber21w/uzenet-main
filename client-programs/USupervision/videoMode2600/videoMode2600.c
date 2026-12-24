#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/*
 * Watara Supervision 4-Shade Live LCD Palettes (indices 0..3) + Fixed Bezel/UI (4..15)
 * Uzebox DAC format: BBGGGRRR
 */
static const uint8_t sv_lcd_palettes[4][4] PROGMEM = {
    /* 0: Classic Olive STN LCD (1992 Watara Supervision) */
    { 0x7E, 0x74, 0x2A, 0x08 },
    /* 1: TV-Link Color (Cream / Cyan / Orange / Deep Navy) */
    { 0xFF, 0xF8, 0x2F, 0x80 },
    /* 2: Pocket Silver (Crisp 4-shade monochrome) */
    { 0xFF, 0xB6, 0x6D, 0x00 },
    /* 3: Backlit Amber Matrix */
    { 0x7F, 0x3F, 0x17, 0x01 }
};

static const uint8_t sv_ui_palette[12] PROGMEM = {
    0x00, /*  4: Black */
    0xFF, /*  5: Bright White */
    0xAD, /*  6: Supervision Light Slate Gray */
    0x49, /*  7: Supervision Dark Charcoal Bezel */
    0x07, /*  8: Crimson Red (Power LED / Accent) */
    0x3F, /*  9: Gold / Yellow */
    0x71, /* 10: Emerald Green */
    0xF9, /* 11: Cyan */
    0xC9, /* 12: Watara Royal Blue */
    0xDB, /* 13: Light Blue */
    0xD5, /* 14: Magenta */
    0x27  /* 15: Orange */
};

void sv_video_set_lcd_palette(uint8_t pal_idx) {
    uint8_t p[16];
    pal_idx &= 3u;
    for (uint8_t i = 0u; i < 4u; i++) {
        p[i] = pgm_read_byte(&sv_lcd_palettes[pal_idx][i]);
    }
    for (uint8_t i = 0u; i < 12u; i++) {
        p[4u + i] = pgm_read_byte(&sv_ui_palette[i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    sv_video_set_lcd_palette(0u);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void InitMusicPlayer(const struct PatchStruct *patchPointersParam) { (void)patchPointersParam; }
void ProcessMusic(void) {}
