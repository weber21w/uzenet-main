#ifndef AG_HUD_H
#define AG_HUD_H

#include <stdint.h>
#include "ag_config.h"

/* Set target SPI RAM framebuffer base for HUD/UI drawing (or 0xFFFFFFFF for both). */
void ag_hud_set_target_fb(uint32_t fb_base);

/* Low-level 4x8 CCC text & band helpers (each char = 1x2 CCC blocks = 4x8 px). */
void ag_hud_fill_rows(uint8_t row0, uint8_t count, uint8_t bg);
void ag_hud_begin_band(uint8_t bg);
void ag_hud_band_char(uint8_t col, char ch, uint8_t fg, uint8_t bg);
void ag_hud_band_str(uint8_t col, const char *s, uint8_t fg, uint8_t bg);
void ag_hud_band_pstr(uint8_t col, const char *ps, uint8_t fg, uint8_t bg);
void ag_hud_band_u16(uint8_t col, uint16_t val, uint8_t min_digits, uint8_t fg, uint8_t bg);
void ag_hud_band_hline(uint8_t sub_row, uint8_t col0, uint8_t cols, uint8_t fg, uint8_t bg);
void ag_hud_flush_band(uint8_t row0);

/* High-level ArduGolf 256-color HUD panels */
void ag_hud_draw_topbar(const char *course_name, uint8_t hole_num, uint8_t total_holes,
                        uint8_t par, uint8_t stroke, uint8_t online_mode,
                        uint8_t is_my_turn, uint8_t fine_aim);
void ag_hud_draw_bottom(uint8_t power, uint8_t fine_aim, uint8_t guide_on,
                        uint8_t music_on, uint8_t audio_on,
                        uint8_t online_mode, uint8_t peer_strokes,
                        const char *toast_p);

/* Clean 256-color splash / message banner on full 192x112 screen (PROGMEM strings) */
void ag_hud_draw_banner_screen(const char *title_p, const char *line1_p,
                               const char *line2_p, uint8_t accent_col);

#endif
