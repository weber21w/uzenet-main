#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <uzebox.h>

#define A2HGR_WIDTH              280u
#define A2HGR_HEIGHT             192u
#define A2HGR_BYTES_PER_ROW       40u
#define A2HGR_LINEAR_BYTES      7680u
#define A2HGR_RENDER_SPAN_BYTES 7682u /* two speculative SPI lookahead bytes */
#define A2HGR_FIRST_RENDER_LINE   36u
#define A2BOOT_SAFE_FIRST_RENDER_LINE 28u
#define A2BOOT_SAFE_LINES         200u

/* The original BASIC snaps horizontal graphics/text positions to multiples of
 * seven (FN X(Z)=INT(Z/7)*7). 40 columns therefore exactly cover 280 pixels.
 * Glyph storage is 7x8, with bit 7 of each cell selecting the alternate
 * foreground/background palette pair for that text row. */
#define A2TEXT_COLUMNS            40u
#define A2TEXT_GLYPH_W             7u
#define A2TEXT_GLYPH_H             8u
#define A2TEXT_MAX_ROWS           24u
#define A2TEXT_STYLE_ALT        0x80u
#define A2TEXT_CHAR_MASK        0x7fu

#define A2VIDEO_HGR_FULL           0u
#define A2VIDEO_HGR_TEXT           1u
#define A2VIDEO_BOOT_SAFE          2u

/* Common BBGGGRRR UI colors. */
#define A2COLOR_BLACK           0x00u
#define A2COLOR_WHITE           0xffu
#define A2COLOR_UI_GREEN        0x2au

/* HGR framebuffer must not cross a 64 KiB SPI-RAM bank boundary, because the
 * classic SPI-RAM API takes bank + 16-bit address. */
void A2HgrSetFramebuffer(uint8_t bank, uint16_t address);
uint8_t A2HgrFramebufferBank(void);
uint16_t A2HgrFramebufferAddress(void);

/* Display configuration. Mixed mode renders HGR through splitLine-1, then
 * starts text row 0 exactly at splitLine. splitLine may be any scanline 1..191;
 * it does not have to be globally 8-line aligned. */
void A2VideoUseHgr(void);
void A2VideoUseBootSafe(void);
/* Enable a full HGR frame at a fresh vertical boundary after blanked SPI work. */
void A2HgrResumeRendering(void);
void A2VideoUseMixedText(uint8_t splitLine);
uint8_t A2VideoMode(void);
uint8_t A2VideoTextSplit(void);

/* 40-column 7x8 text tilemap. One SRAM byte per cell: ASCII 0..127 + style bit.
 * Each text row supplies two 1bpp color pairs, so normal and inverse/banner
 * text can coexist on the same row while another row can use a green field. */
void A2TextClear(uint8_t ch, uint8_t style);
void A2TextClearRow(uint8_t row, uint8_t ch, uint8_t style);
void A2TextPutChar(uint8_t col, uint8_t row, uint8_t ch, uint8_t style);
void A2TextPrint(uint8_t col, uint8_t row, const char *s, uint8_t style);
void A2TextPrintCentered(uint8_t row, const char *s, uint8_t style);
void A2TextFill(uint8_t col, uint8_t row, uint8_t width, uint8_t ch, uint8_t style);
void A2TextSetRowPalette(uint8_t row,
                         uint8_t bg0, uint8_t fg0,
                         uint8_t bg1, uint8_t fg1);

extern volatile uint8_t a2video_mode;
extern volatile uint8_t a2text_split_line;
extern uint8_t a2text_cells[A2TEXT_COLUMNS*A2TEXT_MAX_ROWS];
extern uint8_t a2text_row_palette[A2TEXT_MAX_ROWS*4u];

/* Kernel callbacks supplied by this custom mode. */
void InitializeVideoMode(void);
void VideoModeVsync(void);
void DisplayLogo(void);
