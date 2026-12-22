/*
 * UzeNet Bootloader 6 - SPI RAM Custom Loading Screen & Bar Mailbox ('B','S')
 * Licensed under GPL-3.0-or-later.
 *
 * Allows any Uzebox game with >=128 KiB SPI RAM to publish a full custom
 * loading screen (text above/below the bar, custom fonts, 16-color per-scanline
 * gradients, 16x16 full-RGB332 icon/logo, custom bar position/width/glyphs,
 * optional 4-frame animated leading tip, and optional skippable post-flash hold)
 * immediately before calling BootLib's Bootld_Request().
 *
 * SPI RAM Layout (top 3 KiB of 128 KiB SPI RAM):
 *   0x1F400..0x1F7FF (1024 B): ram_font[1024]  (8 rows x 128 glyphs, row-interleaved)
 *   0x1F800..0x1FB8F  (912 B): vram[912]       (38 x 24 tile indices)
 *   0x1FB90..0x1FC4F  (192 B): linecol[192]    (per-scanline (fg_slot << 4) | bg_slot)
 *   0x1FC50..0x1FC5F   (16 B): pal_fg[16]      (16 RGB332 foreground colors)
 *   0x1FC60..0x1FC6F   (16 B): pal_bg[16]      (16 RGB332 background colors)
 *   0x1FC70..0x1FC7F   (16 B): ui_ctrl[16]     (icon_y, hl_line, hl_color, bar_flags, hold_frames...)
 *   0x1FC80..0x1FCFF  (128 B): reserved pad    (unused during Bootld_Request)
 *   0x1FD00..0x1FDFF  (256 B): icon_buf[256]   (16x16 full RGB332 sprite/logo)
 *   0x1FF00..0x1FF04    (5 B): header: 'B','S', bar_row(0..23), bar_col(0..37), bar_cells(1..38)
 *
 * Bar glyph indices in ram_font:
 *   111 = matched/skipped segment (when BL_BAR_MATCH=1, default), 112 = written/filled segment,
 *   113 = empty segment, 114 = half-step segment
 *   115..118 = optional 4-frame animated leading tip (when UZENET_BAR_ANIM_TIP is set)
 *
 * Caller must have detected >=128 KiB SPI RAM and ensure ISRs do not access SPI.
 */
#ifndef UZENET_BAR_H
#define UZENET_BAR_H

#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdint.h>

#define UZENET_BAR_HEADER_ADDR    0x1FF00UL
#define UZENET_BAR_PAYLOAD_ADDR   0x1F400UL
#define UZENET_BAR_OFF_RAM_FONT   0x0000U
#define UZENET_BAR_OFF_VRAM       0x0400U
#define UZENET_BAR_OFF_LINECOL    0x0790U
#define UZENET_BAR_OFF_PAL_FG     0x0850U
#define UZENET_BAR_OFF_PAL_BG     0x0860U
#define UZENET_BAR_OFF_UI_CTRL    0x0870U
#define UZENET_BAR_OFF_ICON_BUF   0x0900U
#define UZENET_BAR_PAYLOAD_SIZE   0x0A00U /* 2,560 B (0x0100..0x0AFF) */

#define UZENET_BAR_COLS           38U
#define UZENET_BAR_ROWS           24U
#define UZENET_BAR_HIDDEN         200U

#define UZENET_BAR_GLYPH_MATCH    111U /* Verified/already-matching segment (BL_BAR_MATCH=1) */
#define UZENET_BAR_GLYPH_FILL     112U
#define UZENET_BAR_GLYPH_EMPTY    113U
#define UZENET_BAR_GLYPH_HALF     114U
#define UZENET_BAR_GLYPH_TIP0     115U /* 4-frame animated leading tip (115..118) */

#define UZENET_BAR_FLAG_ANIM_TIP  (1U << 0)

/* Crisp 6x8 ASCII font (' '..'~', 7 rows x 95 glyphs, bits 7..2) in PROGMEM.
 * Only linked if UzenetLoadingLoadDefaultFont() is called. */
static const uint8_t uzenet_bar_font_6x8[7U * 95U] PROGMEM = {
    0x00, 0x20, 0x50, 0x50, 0x70, 0x90, 0x20, 0x20, 0x18, 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10,
    0x70, 0x10, 0x70, 0x70, 0x30, 0xF8, 0x70, 0xF8, 0x70, 0x70, 0x00, 0x00, 0x18, 0x00, 0xC0, 0x70,
    0x70, 0x20, 0xF0, 0x70, 0xF0, 0xF8, 0xF8, 0x70, 0x88, 0x70, 0xF8, 0x98, 0x80, 0x88, 0x88, 0x70,
    0xF0, 0x70, 0xF0, 0x70, 0xF8, 0x88, 0x88, 0x88, 0x88, 0x88, 0xF8, 0x38, 0x80, 0xE0, 0x20, 0x00,
    0x20, 0x00, 0x80, 0x00, 0x08, 0x00, 0x30, 0x00, 0x80, 0x20, 0x00, 0x80, 0x60, 0x00, 0x00, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x18, 0x20, 0xC0, 0x40,
    0x00, 0x20, 0x50, 0x50, 0xA8, 0xB0, 0x50, 0x60, 0x30, 0x60, 0xA8, 0x20, 0x00, 0x00, 0x00, 0x30,
    0xD8, 0x30, 0x98, 0x98, 0x60, 0x80, 0xC8, 0x18, 0x88, 0x98, 0x00, 0x20, 0x30, 0x00, 0x60, 0x98,
    0x88, 0x70, 0x88, 0xC8, 0x98, 0x80, 0x80, 0xC8, 0x88, 0x20, 0x08, 0xB0, 0x80, 0xD8, 0xC8, 0xD8,
    0x88, 0xD8, 0x88, 0x88, 0x20, 0x88, 0x88, 0x88, 0xD8, 0xD8, 0x18, 0x20, 0xC0, 0x20, 0x70, 0x00,
    0x30, 0x00, 0x80, 0x00, 0x08, 0x00, 0x48, 0x70, 0x80, 0x00, 0x70, 0x80, 0x20, 0x00, 0x00, 0x00,
    0xF0, 0x78, 0x00, 0x00, 0x40, 0x00, 0x00, 0x00, 0x00, 0x88, 0x00, 0x20, 0x20, 0x20, 0xE8,
    0x00, 0x20, 0x50, 0xF8, 0xA0, 0x20, 0x50, 0x40, 0x20, 0x20, 0xF8, 0x20, 0x00, 0x00, 0x00, 0x20,
    0x88, 0x70, 0x18, 0x08, 0xC0, 0x80, 0x80, 0x30, 0x88, 0x88, 0x20, 0x00, 0x60, 0xF8, 0x30, 0x18,
    0xB8, 0xD8, 0x88, 0x80, 0x88, 0x80, 0x80, 0x80, 0x88, 0x20, 0x08, 0xE0, 0x80, 0xF8, 0xE8, 0x88,
    0x88, 0x88, 0x88, 0xC0, 0x20, 0x88, 0x88, 0x88, 0x70, 0x70, 0x30, 0x20, 0x40, 0x20, 0x50, 0x00,
    0x10, 0x70, 0xF0, 0x70, 0x78, 0x70, 0x40, 0x88, 0xF0, 0x70, 0x10, 0x98, 0x20, 0xF0, 0xF0, 0x70,
    0x88, 0x88, 0x70, 0x70, 0x40, 0x88, 0x88, 0x88, 0xD8, 0x88, 0xF8, 0x20, 0x20, 0x20, 0xB8,
    0x00, 0x20, 0x00, 0x50, 0x70, 0x60, 0x60, 0x00, 0x20, 0x20, 0x70, 0xF8, 0x00, 0xF8, 0x00, 0x60,
    0xA8, 0xD0, 0x30, 0x10, 0x90, 0xF0, 0xF0, 0x60, 0x70, 0x78, 0x00, 0x00, 0xC0, 0x00, 0x18, 0x30,
    0xA8, 0x88, 0xF0, 0x80, 0x88, 0xF0, 0xF0, 0xB8, 0xF8, 0x20, 0x08, 0xC0, 0x80, 0xA8, 0xB8, 0x88,
    0xF0, 0x88, 0xF0, 0x70, 0x20, 0x88, 0x88, 0x88, 0x20, 0x20, 0x60, 0x20, 0x60, 0x20, 0x00, 0x00,
    0x00, 0x08, 0x98, 0xC8, 0xC8, 0x88, 0xE0, 0x88, 0x98, 0x20, 0x10, 0xB0, 0x20, 0xA8, 0x98, 0xD8,
    0x88, 0x88, 0x48, 0x80, 0xE0, 0x88, 0x88, 0x88, 0x70, 0xC8, 0x98, 0x60, 0x20, 0x30, 0x10,
    0x00, 0x20, 0x00, 0x50, 0x28, 0x40, 0xA8, 0x00, 0x20, 0x20, 0xF8, 0x20, 0x20, 0x00, 0x00, 0x40,
    0x88, 0x10, 0x60, 0x08, 0xF8, 0x08, 0x88, 0xC0, 0x88, 0x08, 0x00, 0x20, 0x60, 0xF8, 0x30, 0x20,
    0xB0, 0xF8, 0x88, 0x80, 0x88, 0x80, 0x80, 0x88, 0x88, 0x20, 0x08, 0xE0, 0x80, 0x88, 0x98, 0x88,
    0x80, 0x98, 0xE0, 0x18, 0x20, 0x88, 0xD8, 0xA8, 0x70, 0x20, 0xC0, 0x20, 0x20, 0x20, 0x00, 0x00,
    0x00, 0x78, 0x88, 0x80, 0x88, 0xF8, 0x40, 0x78, 0x88, 0x20, 0x10, 0xE0, 0x20, 0xA8, 0x88, 0x88,
    0xF0, 0x78, 0x40, 0x70, 0x40, 0x88, 0xD8, 0xA8, 0x20, 0x78, 0x30, 0x20, 0x20, 0x20, 0x00,
    0x00, 0x00, 0x00, 0xF8, 0xA8, 0xD0, 0x90, 0x00, 0x30, 0x60, 0xA8, 0x20, 0x60, 0x00, 0x20, 0xC0,
    0xD8, 0x10, 0xC0, 0x98, 0x10, 0x98, 0xC8, 0x80, 0x88, 0x98, 0x20, 0x60, 0x30, 0x00, 0x60, 0x00,
    0x80, 0x88, 0x88, 0xC8, 0x98, 0x80, 0x80, 0xC8, 0x88, 0x20, 0x98, 0xB0, 0x80, 0x88, 0x88, 0xD8,
    0x80, 0xD8, 0xB0, 0x88, 0x20, 0xD8, 0x70, 0xF8, 0xD8, 0x20, 0x80, 0x20, 0x30, 0x20, 0x00, 0x00,
    0x00, 0x88, 0x98, 0xC8, 0xC8, 0x80, 0x40, 0x08, 0x88, 0x20, 0x10, 0xB0, 0x20, 0xA8, 0x88, 0xD8,
    0x80, 0x08, 0x40, 0x08, 0x48, 0xD8, 0x70, 0xF8, 0x70, 0x08, 0x60, 0x20, 0x20, 0x20, 0x00,
    0x00, 0x20, 0x00, 0x50, 0x70, 0x90, 0x68, 0x00, 0x18, 0xC0, 0x00, 0x00, 0x40, 0x00, 0x20, 0x80,
    0x70, 0x78, 0xF8, 0x70, 0x10, 0x70, 0x70, 0x80, 0x70, 0x70, 0x00, 0x40, 0x18, 0x00, 0xC0, 0x20,
    0x70, 0x88, 0xF0, 0x70, 0xF0, 0xF8, 0x80, 0x78, 0x88, 0x70, 0x70, 0x98, 0xF8, 0x88, 0x88, 0x70,
    0x80, 0x78, 0x98, 0x70, 0x20, 0x70, 0x20, 0x50, 0x88, 0x20, 0xF8, 0x38, 0x10, 0xE0, 0x00, 0xF8,
    0x00, 0x78, 0xF0, 0x70, 0x78, 0x70, 0x40, 0x70, 0x88, 0x70, 0x60, 0x98, 0x70, 0xA8, 0x88, 0x70,
    0x80, 0x08, 0x40, 0x70, 0x30, 0x78, 0x20, 0x50, 0xD8, 0x70, 0xF8, 0x18, 0x20, 0xC0, 0x00,
};

static inline uint8_t uzenet_bar_spi(uint8_t value) {
    SPDR = value;
    while (!(SPSR & _BV(SPIF))) {}
    return SPDR;
}

static inline void uzenet_bar_spi_init(void) {
    PORTD |= _BV(PD6);              /* Deselect SD card */
    PORTA |= _BV(PA4);
    DDRA  |= _BV(PA4);
    SPCR   = _BV(SPE) | _BV(MSTR) | _BV(SPR0);
    SPSR   = _BV(SPI2X);            /* SD-compatible fCPU/8 */
    (void)SPSR;
    (void)SPDR;
    PORTA &= ~_BV(PA4);
    uzenet_bar_spi(0x01);           /* WRMR: sequential mode */
    uzenet_bar_spi(0x40);
    PORTA |= _BV(PA4);
}

static inline void uzenet_bar_begin_write(uint32_t addr) {
    PORTA &= ~_BV(PA4);
    uzenet_bar_spi(0x02);
    uzenet_bar_spi((uint8_t)(addr >> 16));
    uzenet_bar_spi((uint8_t)(addr >> 8));
    uzenet_bar_spi((uint8_t)(addr));
}

static inline void uzenet_bar_end_write(void) {
    PORTA |= _BV(PA4);
}

/* Step 1: Initialize SPI RAM, invalidate any prior mailbox, clear the 2,560 B
 * screen payload, set default palette[0] (fg=white, bg=bg_color), default smooth
 * bar glyphs (112/113/114), and hide icon/highlight/cursor. */
static inline void UzenetLoadingBegin(uint8_t bg_color) {
    uzenet_bar_spi_init();
    /* Invalidate header while building payload */
    uzenet_bar_begin_write(UZENET_BAR_HEADER_ADDR);
    uzenet_bar_spi(0);
    uzenet_bar_spi(0);
    uzenet_bar_end_write();

    /* Zero entire 2,560 B display payload */
    uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR);
    for (uint16_t i = 0; i < UZENET_BAR_PAYLOAD_SIZE; ++i) {
        uzenet_bar_spi(0);
    }
    uzenet_bar_end_write();

    /* Default palette slot 0 (white on bg_color) */
    uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_PAL_FG);
    uzenet_bar_spi(0xFF);
    uzenet_bar_end_write();
    uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_PAL_BG);
    uzenet_bar_spi(bg_color);
    uzenet_bar_end_write();

    /* Default ui_ctrl: icon/hl/cursor hidden (200), text mode */
    uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_UI_CTRL);
    uzenet_bar_spi(UZENET_BAR_HIDDEN); /* +0 icon_y */
    uzenet_bar_spi(1);                 /* +1 cur_col_p1 */
    uzenet_bar_spi(UZENET_BAR_HIDDEN); /* +2 hl_line */
    uzenet_bar_spi(0);                 /* +3 hl_color */
    uzenet_bar_spi(0);                 /* +4 video_flags */
    uzenet_bar_spi(0);                 /* +5 prog_val */
    uzenet_bar_spi(0);                 /* +6 audio_wr_pair */
    uzenet_bar_spi(UZENET_BAR_HIDDEN); /* +7 cur_y */
    uzenet_bar_end_write();

    /* Default crisp 6x8 bar glyphs 111 (MATCH), 112 (FILL), 113 (EMPTY), 114 (HALF) */
    for (uint8_t r = 1; r <= 6; ++r) {
        uint8_t match = (r == 1 || r == 6) ? 0xFC : 0xA8;
        uint8_t rail  = (r == 1 || r == 6) ? 0xFC : 0x00;
        uint8_t half  = (r == 1 || r == 6) ? 0xFC : 0xE0;
        uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_RAM_FONT + (uint16_t)r * 128U + UZENET_BAR_GLYPH_MATCH);
        uzenet_bar_spi(match);
        uzenet_bar_spi(0xFC);
        uzenet_bar_spi(rail);
        uzenet_bar_spi(half);
        uzenet_bar_end_write();
    }
}

/* Upload the built-in 95-glyph 6x8 ASCII font (' '..'~' -> glyphs 0..94) into SPI RAM. */
static inline void UzenetLoadingLoadDefaultFont(void) {
    for (uint8_t r = 0; r < 7; ++r) {
        uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_RAM_FONT + (uint16_t)r * 128U);
        const uint8_t *src = uzenet_bar_font_6x8 + (uint16_t)r * 95U;
        for (uint8_t g = 0; g < 95; ++g) {
            uzenet_bar_spi(pgm_read_byte(src + g));
        }
        uzenet_bar_end_write();
    }
}

/* Upload one custom 6x8 glyph (bits 7..2) to glyph index 0..127. */
static inline void UzenetLoadingSetGlyph(uint8_t glyph, const uint8_t rows[8]) {
    if (glyph >= 128U) return;
    for (uint8_t r = 0; r < 8; ++r) {
        uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_RAM_FONT + (uint16_t)r * 128U + glyph);
        uzenet_bar_spi(rows[r] & 0xFC);
        uzenet_bar_end_write();
    }
}

/* Set RGB332 FG and BG colors for palette slot 0..15. */
static inline void UzenetLoadingSetPalette(uint8_t slot, uint8_t fg, uint8_t bg) {
    if (slot >= 16U) return;
    uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_PAL_FG + slot);
    uzenet_bar_spi(fg);
    uzenet_bar_end_write();
    uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_PAL_BG + slot);
    uzenet_bar_spi(bg);
    uzenet_bar_end_write();
}

/* Set per-scanline palette indices (fg_slot, bg_slot in 0..15) for scanlines [y, y+count). */
static inline void UzenetLoadingSetLineColor(uint8_t y, uint8_t count, uint8_t fg_slot, uint8_t bg_slot) {
    if (y >= 192U) return;
    uint8_t max_n = (uint8_t)(192U - y);
    if (count > max_n) count = max_n;
    uint8_t packed = (uint8_t)(((fg_slot & 0x0FU) << 4) | (bg_slot & 0x0FU));
    uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_LINECOL + y);
    for (uint8_t i = 0; i < count; ++i) {
        uzenet_bar_spi(packed);
    }
    uzenet_bar_end_write();
}

/* Convenience: color an entire 8-scanline text/bar row (0..23). */
static inline void UzenetLoadingSetRowColor(uint8_t row, uint8_t fg_slot, uint8_t bg_slot) {
    if (row >= UZENET_BAR_ROWS) return;
    UzenetLoadingSetLineColor((uint8_t)(row * 8U), 8U, fg_slot, bg_slot);
}

/* Write an ASCII string at (row, col) in 38x24 VRAM (uses default font glyphs 0..94). */
static inline void UzenetLoadingText(uint8_t row, uint8_t col, const char *str) {
    if (row >= UZENET_BAR_ROWS || col >= UZENET_BAR_COLS || !str) return;
    uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_VRAM + (uint16_t)row * UZENET_BAR_COLS + col);
    while (*str && col < UZENET_BAR_COLS) {
        uint8_t c = (uint8_t)*str++;
        uzenet_bar_spi((c >= 32U && c <= 126U) ? (uint8_t)(c - 32U) : 0U);
        ++col;
    }
    uzenet_bar_end_write();
}

/* Write a centered ASCII string on row (0..23). */
static inline void UzenetLoadingTextCentered(uint8_t row, const char *str) {
    if (!str) return;
    uint8_t len = 0;
    while (str[len] && len < UZENET_BAR_COLS) ++len;
    UzenetLoadingText(row, (uint8_t)((UZENET_BAR_COLS - len) / 2U), str);
}

/* Upload a 16x16 full-RGB332 icon/logo (cols 0..3 at icon_y..icon_y+15). */
static inline void UzenetLoadingIcon(const uint8_t rgb332[256]) {
    if (!rgb332) return;
    uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_ICON_BUF);
    for (uint16_t i = 0; i < 256U; ++i) {
        uzenet_bar_spi(rgb332[i]);
    }
    uzenet_bar_end_write();
}

/* Upload custom 6x8 progress bar glyphs: filled (112), half (114), empty (113). */
static inline void UzenetLoadingBarGlyphs(const uint8_t filled[8], const uint8_t half[8], const uint8_t empty[8]) {
    if (filled) UzenetLoadingSetGlyph(UZENET_BAR_GLYPH_FILL, filled);
    if (empty)  UzenetLoadingSetGlyph(UZENET_BAR_GLYPH_EMPTY, empty);
    if (half)   UzenetLoadingSetGlyph(UZENET_BAR_GLYPH_HALF, half);
}

/* Upload 4-frame animated leading tip glyphs (115..118) used with UZENET_BAR_FLAG_ANIM_TIP. */
static inline void UzenetLoadingBarAnimTip(const uint8_t frames[4][8]) {
    if (!frames) return;
    for (uint8_t f = 0; f < 4; ++f) {
        UzenetLoadingSetGlyph((uint8_t)(UZENET_BAR_GLYPH_TIP0 + f), frames[f]);
    }
}

/* Final Step: configure icon/highlight/bar flags/hold_frames and atomically publish
 * the one-shot 'B','S' mailbox at 0x1FF00. Call immediately before Bootld_Request().
 *   row: 0..23, col: 0..37, cells: 1..38 (col + cells <= 38)
 *   icon_y: 0..176 or UZENET_BAR_HIDDEN (200)
 *   hl_line: 0..184 or UZENET_BAR_HIDDEN (200), hl_color: (fg_slot << 4) | bg_slot
 *   bar_flags: 0 (smooth half-step) or UZENET_BAR_FLAG_ANIM_TIP (4-frame animated tip)
 *   hold_frames: 0 (instant boot) or 1..255 (post-flash hold, skippable by any button/key) */
static inline uint8_t UzenetLoadingPublish(
        uint8_t row, uint8_t col, uint8_t cells,
        uint8_t icon_y, uint8_t hl_line, uint8_t hl_color,
        uint8_t bar_flags, uint8_t hold_frames) {
    if (row >= UZENET_BAR_ROWS || !cells || (uint16_t)col + cells > UZENET_BAR_COLS) {
        return 0;
    }
    /* Write ui_ctrl fields inside payload */
    uzenet_bar_begin_write(UZENET_BAR_PAYLOAD_ADDR + UZENET_BAR_OFF_UI_CTRL);
    uzenet_bar_spi(icon_y);            /* +0 icon_y */
    uzenet_bar_spi(1);                 /* +1 cur_col_p1 */
    uzenet_bar_spi(hl_line);           /* +2 hl_line */
    uzenet_bar_spi(hl_color);          /* +3 hl_color */
    uzenet_bar_spi(0);                 /* +4 video_flags (text mode) */
    uzenet_bar_spi(0);                 /* +5 prog_val */
    uzenet_bar_spi(0);                 /* +6 audio_wr_pair */
    uzenet_bar_spi(UZENET_BAR_HIDDEN); /* +7 cur_y */
    uzenet_bar_spi(row);               /* +8 bar_row */
    uzenet_bar_spi(col);               /* +9 bar_col */
    uzenet_bar_spi(cells);             /* +10 bar_cells */
    uzenet_bar_spi(bar_flags);         /* +11 bar_flags */
    uzenet_bar_spi(hold_frames);       /* +12 hold_frames */
    uzenet_bar_end_write();

    /* Publish 5-byte atomic header at 0x1FF00 */
    uzenet_bar_begin_write(UZENET_BAR_HEADER_ADDR);
    uzenet_bar_spi('B');
    uzenet_bar_spi('S');
    uzenet_bar_spi(row);
    uzenet_bar_spi(col);
    uzenet_bar_spi(cells);
    uzenet_bar_end_write();
    return 1;
}

#endif /* UZENET_BAR_H */
