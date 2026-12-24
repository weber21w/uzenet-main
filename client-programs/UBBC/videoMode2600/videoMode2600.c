#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/*
 * Authentic Acorn BBC Micro Model B 16-Color Palette (Uzebox BBGGGRRR):
 *   0..7  : Exact 8 BBC Micro RGB hardware colors (MODE 0/1/2/4/5/7!)
 *   8..15 : Authentic BBC Micro Cream/Charcoal/Crimson-F-Key Browser & HUD colors
 */
static const uint8_t ubbc_palette[16] PROGMEM = {
    0x00, /* 0  BBC Black */
    0x07, /* 1  BBC Red */
    0x38, /* 2  BBC Green */
    0x3F, /* 3  BBC Yellow */
    0xC0, /* 4  BBC Blue */
    0xC7, /* 5  BBC Magenta */
    0xF8, /* 6  BBC Cyan */
    0xFF, /* 7  BBC White */
    0x52, /* 8  BBC Charcoal Chassis (neutral dark grey) */
    0xBF, /* 9  BBC Classic Cream Shell */
    0x05, /* 10 BBC Crimson Function-Key Red */
    0x40, /* 11 Deep Acorn Navy HUD BG */
    0xAD, /* 12 Silver Keycap Grey */
    0x1F, /* 13 Warm Acorn Orange */
    0x18, /* 14 Forest Green */
    0x80, /* 15 Royal Slate Blue */
};

void InitializeVideoMode(void) {
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&ubbc_palette[i]);
    }
    for (uint16_t b = 0u; b < 256u; b++) {
        coleco_pal_hi[b] = p[(b >> 4) & 0x0Fu];
        coleco_pal_lo[b] = p[b & 0x0Fu];
    }
}

void DisplayLogo(void) {}
void VideoModeVsync(void) {}
void InitMusicPlayer(const struct PatchStruct *patchPointersParam) { (void)patchPointersParam; }
void ProcessMusic(void) {}
