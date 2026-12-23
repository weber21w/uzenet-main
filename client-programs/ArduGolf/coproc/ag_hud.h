/*
 * ag_hud.h - Pixel-exact 16-color 4bpp 4x8 HUD & menu renderer (40 cols x 14 rows)
 *            for ArduGolf 16-Color Coprocessor Edition.
 */
#ifndef AG_HUD_H
#define AG_HUD_H

#include <stdint.h>
#include "ag_config.h"

/* Set target SPI RAM framebuffer base for HUD/UI drawing (or 0xFFFFFFFF for both). */
void ag_hud_set_target_fb(uint32_t fb_base);

/* Fill scanlines [y0 .. y0 + line_count - 1] with 4-bit palette color index. */
void ag_hud_fill_lines(uint8_t y0, uint8_t line_count, uint8_t bg_idx);

/* Low-level 40-column 4x8 text band helpers (40 chars x 8 scanlines, zero color clash). */
void ag_hud_begin_band(uint8_t bg_idx);
void ag_hud_band_char(uint8_t col, char ch, uint8_t fg_idx, uint8_t bg_idx);
void ag_hud_band_str(uint8_t col, const char *s, uint8_t fg_idx, uint8_t bg_idx);
void ag_hud_band_pstr(uint8_t col, const char *ps, uint8_t fg_idx, uint8_t bg_idx);
void ag_hud_band_u16(uint8_t col, uint16_t val, uint8_t min_digits, uint8_t fg_idx, uint8_t bg_idx);
void ag_hud_band_bar(uint8_t col0, uint8_t cols, uint8_t fill_px,
                     uint8_t fill_idx, uint8_t track_idx, uint8_t border_idx);
void ag_hud_flush_band(uint8_t y0);

/* High-level ArduGolf 16-color HUD panels */
void ag_hud_draw_topbar(const char *course_name, uint8_t hole_num, uint8_t total_holes,
                        uint8_t par, uint8_t stroke, uint8_t online_mode,
                        uint8_t is_my_turn, uint8_t fine_aim);
void ag_hud_draw_bottom(uint8_t power, uint8_t fine_aim, uint8_t guide_on,
                        uint8_t music_on, uint8_t audio_on,
                        uint8_t online_mode, uint8_t peer_strokes,
                        const char *toast_p);

/* Full 160x112 splash / message banner (PROGMEM strings) */
void ag_hud_draw_banner_screen(const char *title_p, const char *line1_p,
                               const char *line2_p, uint8_t accent_idx);

#endif
