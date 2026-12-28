#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/* Default Amstrad CPC 464 Firmware Palette (16 Pens from 27-color Gate Array) */
static const uint8_t ucpc_pal_def[16] PROGMEM = {
    0x80, /* 0  Blue (CPC BASIC paper) */
    0x3F, /* 1  Bright Yellow (CPC BASIC ink) */
    0xF8, /* 2  Bright Cyan */
    0x07, /* 3  Bright Red */
    0xFF, /* 4  Bright White */
    0x00, /* 5  Black */
    0xC0, /* 6  Bright Blue */
    0xC7, /* 7  Bright Magenta */
    0xA0, /* 8  Cyan */
    0x24, /* 9  Yellow */
    0x38, /* 10 Bright Green */
    0x27, /* 11 Orange */
    0x20, /* 12 Green */
    0xE0, /* 13 Sky Blue */
    0x04, /* 14 Red */
    0xE7, /* 15 Pastel Magenta */
};

/* Crisp 16-color UI Browser Menu palette */
static const uint8_t ucpc_pal_menu[16] PROGMEM = {
    0x00, /* 0  Black */
    0x52, /* 1  Dark Gray */
    0xAD, /* 2  Light Gray */
    0xFF, /* 3  White */
    0x14, /* 4  Brown */
    0x3F, /* 5  Bright Yellow */
    0x27, /* 6  Orange */
    0x07, /* 7  Bright Red */
    0xCF, /* 8  Bright Magenta */
    0xC8, /* 9  Purple */
    0x80, /* 10 Amstrad Royal Blue */
    0xE9, /* 11 Sky Blue */
    0xF8, /* 12 Bright Cyan */
    0x18, /* 13 Dark Green */
    0x38, /* 14 Bright Green */
    0x40, /* 15 Deep Navy */
};

void ucpc_video_set_custom_palette(const uint8_t pal16[16]) {
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = pal16[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = pal16[b & 0x0Fu];
    }
}

void ucpc_video_set_palette(uint8_t idx) {
    const uint8_t *src = (idx == UCPC_PAL_MENU) ? ucpc_pal_menu : ucpc_pal_def;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&src[i]);
    ucpc_video_set_custom_palette(p);
}

void InitializeVideoMode(void) {
    ucpc_video_set_palette(UCPC_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void InitMusicPlayer(const struct PatchStruct *patchPointersParam) { (void)patchPointersParam; }
void ProcessMusic(void) {}
