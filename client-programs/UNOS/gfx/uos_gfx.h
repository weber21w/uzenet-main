#pragma once
#include <stdint.h>
#include "uos_display.h"

/* UNOS packed graphics API, selected by UZEOS_BPP.
 * 1bpp retains indices 0/1. 2bpp accepts indices 0..3; default palette is
 * 0 black, 1 white, 2 gray, 3 blue. Indexed inversion XORs all color bits.
 * Coordinates are screen pixels.
 *
 * Pass 14 contract: callers only draw while video scanout is disabled or from a
 * future kernel-controlled blanking/VBlank graphics phase. These functions use
 * full 47-byte scanline transactions, never per-pixel SPI transactions. */

typedef struct {
    int16_t left;
    int16_t top;
    int16_t right;   /* exclusive */
    int16_t bottom;  /* exclusive */
} UosRect;

enum {
    UOS_GFX_COPY = 0,
    UOS_GFX_OR   = 1,
    UOS_GFX_XOR  = 2,
    UOS_GFX_BIC  = 3
};

void UosGfxGlyph(char c,uint8_t out[5]);
void UosGfxBegin(void);
void UosGfxEnd(void);
void UosGfxFlush(void);

void UosGfxClear(uint8_t black);
void UosGfxSetPixel(int16_t x, int16_t y, uint8_t black);
void UosGfxHLine(int16_t x, int16_t y, int16_t w, uint8_t black);
void UosGfxVLine(int16_t x, int16_t y, int16_t h, uint8_t black);
void UosGfxLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t black);
void UosGfxFillRect(const UosRect *r, uint8_t black);
void UosGfxFrameRect(const UosRect *r, uint8_t black);
void UosGfxInvertRect(const UosRect *r);
void UosGfxPatternRect(const UosRect *r, const uint8_t pattern[8]);

/* Shared 5x7 ASCII glyphs, including lowercase, with one-pixel text spacing. */
uint16_t UosGfxMeasureString(const char *s);
void UosGfxDrawString(int16_t x, int16_t y, const char *s, uint8_t opaque);

/* Packed MSB-first 1bpp bitmap in PROGMEM. src_stride is bytes per source row. */
void UosGfxBlitP(int16_t x, int16_t y, uint8_t w, uint8_t h,
                 const uint8_t *bitmap, uint8_t src_stride, uint8_t mode);
