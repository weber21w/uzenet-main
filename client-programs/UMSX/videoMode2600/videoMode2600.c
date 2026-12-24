#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/* Authentic Texas Instruments TMS9918A 16-color MSX1 Palette (Uzebox BBGGGRRR) */
static const uint8_t umsx_pal_tms[16] PROGMEM = {
    0x00, /* 0  Transparent (Backdrop) */
    0x00, /* 1  Black */
    0x18, /* 2  Medium Green */
    0x3B, /* 3  Light Green */
    0xC1, /* 4  Dark Blue (Iconic MSX-BASIC Paper!) */
    0xE3, /* 5  Light Blue */
    0x05, /* 6  Dark Red */
    0xF2, /* 7  Cyan */
    0x0F, /* 8  Medium Red */
    0x5F, /* 9  Light Red / Coral */
    0x2E, /* 10 Dark Yellow */
    0x7F, /* 11 Light Yellow */
    0x10, /* 12 Dark Green */
    0xC5, /* 13 Magenta */
    0xAD, /* 14 Gray / Silver */
    0xFF, /* 15 White */
};

/* Crisp 16-color MSX1 UI Browser Menu Palette */
static const uint8_t umsx_pal_menu[16] PROGMEM = {
    0x00, /* 0  Black */
    0x52, /* 1  Dark Gray */
    0xAD, /* 2  Light Gray / Silver */
    0xFF, /* 3  White */
    0x14, /* 4  Brown */
    0x3F, /* 5  Bright Yellow */
    0x27, /* 6  Orange */
    0x07, /* 7  Bright Red */
    0xCF, /* 8  Magenta */
    0xC8, /* 9  Purple */
    0xC1, /* 10 Classic MSX Royal Blue */
    0xE3, /* 11 MSX Light Blue */
    0xF8, /* 12 Electric Cyan */
    0x18, /* 13 Medium Green */
    0x38, /* 14 Bright Green */
    0x40, /* 15 Deep Midnight Blue */
};

void umsx_video_set_palette(uint8_t idx) {
    const uint8_t *src = (idx == UMSX_PAL_MENU) ? umsx_pal_menu : umsx_pal_tms;
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) p[i] = pgm_read_byte(&src[i]);
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void InitializeVideoMode(void) {
    umsx_video_set_palette(UMSX_PAL_MENU);
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void InitMusicPlayer(const struct PatchStruct *patchPointersParam) { (void)patchPointersParam; }
void ProcessMusic(void) {}
