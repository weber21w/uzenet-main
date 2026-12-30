#ifndef FT_HUD_H
#define FT_HUD_H

#include <stdint.h>
#include "ft_config.h"

void ft_hud_set_target_fb(uint32_t fb_base);
void ft_hud_fill_lines(uint8_t y0, uint8_t line_count, uint8_t bg_idx);

void ft_hud_begin_band(uint8_t bg_idx);
void ft_hud_band_char(uint8_t col, char ch, uint8_t fg_idx, uint8_t bg_idx);
void ft_hud_band_str(uint8_t col, const char *s, uint8_t fg_idx, uint8_t bg_idx);
void ft_hud_band_pstr(uint8_t col, const char *ps, uint8_t fg_idx, uint8_t bg_idx);
void ft_hud_band_u16(uint8_t col, uint16_t val, uint8_t min_digits, uint8_t fg_idx, uint8_t bg_idx);
void ft_hud_band_bar(uint8_t slot, uint8_t col0, uint8_t cols, uint8_t fill_px,
                     uint8_t fill_idx, uint8_t track_idx, uint8_t border_idx);
void ft_hud_flush_band(uint8_t y0);

void ft_hud_draw_banner_screen(const char *title_p, const char *line1_p,
                               const char *line2_p, uint8_t accent_idx);

#endif /* FT_HUD_H */
