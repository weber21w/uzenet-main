#include <avr/pgmspace.h>
#include <stdint.h>
#include <uzebox.h>
#include "videoMode2600.h"

unsigned char vram[1];
uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

/*
 * UCHIP8 — 4 Switchable CHIP-8 / SCHIP CRT Themes (0..7) + COSMAC VIP UI Accents (8..15)
 * Uzebox DAC format: BBGGGRRR
 */
static const uint8_t chip8_palette[16] PROGMEM = {
    /* 0..7: 4 Switchable CRT Display Pairs (bg, fg) */
    0x09, /*  0: COSMAC Amber Background (Deep Obsidian Umber) */
    0x2F, /*  1: COSMAC Amber Foreground (Warm Amber Gold) */
    0x00, /*  2: Classic B&W Background (Black) */
    0xFF, /*  3: Classic B&W Foreground (Crisp White) */
    0x08, /*  4: P31 Green CRT Background (Deep Green) */
    0x3B, /*  5: P31 Green CRT Foreground (Bright Phosphor Green) */
    0x40, /*  6: Octo Navy Background (Deep Midnight Blue) */
    0xF8, /*  7: Octo Cyan Foreground (Electric Cyan) */
    /* 8..15: COSMAC VIP Obsidian / Amber / Cyan UI Accents */
    0x00, /*  8: Deep Black */
    0x49, /*  9: Slate Charcoal */
    0x2F, /* 10: Warm Amber Gold */
    0x3F, /* 11: Bright Yellow */
    0x07, /* 12: Signal Red */
    0x38, /* 13: Emerald Green */
    0xF8, /* 14: Bright Cyan */
    0xFF  /* 15: Pure White */
};

void InitializeVideoMode(void) {
    uint8_t p[16];
    for (uint8_t i = 0u; i < 16u; i++) {
        p[i] = pgm_read_byte(&chip8_palette[i]);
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
