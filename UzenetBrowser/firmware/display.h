/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef BROWSER_DISPLAY_H
#define BROWSER_DISPLAY_H

#include <stdbool.h>
#include <stdint.h>

#define BROWSER_TEXT_COLUMNS 64u
#define BROWSER_TEXT_ROWS 28u
#define BROWSER_SCREEN_HEIGHT 224u
#define BROWSER_MONO_STRIDE 48u
#define BROWSER_IMAGE_STRIDE 72u
#define BROWSER_MONO_BASE 0x0000u
#define BROWSER_IMAGE_BASE 0x4000u
#define BROWSER_ROW_IMAGE 5u
#define BROWSER_ROW_TEXT 7u
#define BROWSER_TEXT_INVERSE 1u

/* Initializes SD/SPI RAM, clears both canvases, and leaves video disabled.
 * Kernel initialization has already enabled interrupts before main(). */
void BrowserDisplayInit(void);
bool BrowserDisplayReady(void);
bool BrowserDisplayEnable(uint8_t enabled);
void BrowserDisplayClear(void);

/* Rows are eight physical scanlines. Switching retains both canvases. */
bool BrowserDisplayRowMode(uint8_t row, uint8_t mode);
bool BrowserDisplayText(uint8_t row, uint8_t col, uint8_t flags,
                        uint8_t count, const uint8_t *chars);
/* Native Mode 748 row-mode-5 bytes: 60006111 62227333 74447555.
 * A write must fit within one physical scanline (72 bytes). */
bool BrowserDisplayImage(uint8_t y, uint8_t byteOffset,
                         uint8_t count, const uint8_t *bytes);
/* Eight raw Uzebox BBGGGRRR colors; text remains white on black. */
bool BrowserDisplayPalette(const uint8_t colors[8]);
/* A reversible crosshair over either raster format. Drawing commands hide it
 * before updating the underlying canvas; the foreground shows it again. */
void BrowserDisplayCursor(unsigned int x,uint8_t y,uint8_t visible);

#endif
