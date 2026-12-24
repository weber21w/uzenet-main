#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/*
 * Authentic 16-Hue Commodore 16 TED 7360 Palette (Uzebox BBGGGRRR):
 *   0  Black       1  White       2  Red         3  Cyan
 *   4  Lilac/Purp  5  Green       6  Blue        7  Yellow
 *   8  Orange      9  Brown       10 Yellow-Grn  11 Pink
 *   12 Blue-Green  13 Light Blue  14 Dark Grey   15 Light Green
 */
static const uint8_t uc16_palette[16] PROGMEM = {
    0x00, /* 0  TED Black */
    0xFF, /* 1  TED White (C16 BASIC Paper) */
    0x07, /* 2  TED Red */
    0xF8, /* 3  TED Cyan */
    0xDD, /* 4  TED Purple / Lilac (C16 BASIC Border!) */
    0x31, /* 5  TED Green */
    0xC9, /* 6  TED Blue */
    0x3F, /* 7  TED Yellow */
    0x27, /* 8  TED Orange */
    0x14, /* 9  TED Brown */
    0x3D, /* 10 TED Yellow-Green */
    0xDF, /* 11 TED Pink */
    0xB1, /* 12 TED Blue-Green */
    0xEB, /* 13 TED Light Blue */
    0x49, /* 14 TED Dark Charcoal (C16 Case!) */
    0x7B, /* 15 TED Light Green / Mint */
};

void InitializeVideoMode(void) {
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&uc16_palette[i]);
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
