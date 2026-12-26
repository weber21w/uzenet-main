#pragma once
#include <stdint.h>
#include "videoModeGW/gw_display.h"

/* 16-color 4bpp SPI-RAM HUD & Playfield Renderer with non-destructive
 * Bank 1 -> Bank 0 dirty-rectangle sprite compositing. */

extern uint8_t g_gw_row_buf[GW_WORLD_STRIDE];

void gw_gfx_init(void);

/* Fixed Top/Bottom HUD drawing (Bank 0 @ 0x0000 / 0x0800, 160x24 each) */
void gw_hud_clear(uint8_t is_bottom, uint8_t col);
void gw_hud_rect(uint8_t is_bottom, uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t col);
void gw_hud_frame(uint8_t is_bottom, uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t col);
void gw_hud_text(uint8_t is_bottom, uint8_t x, uint8_t y, const char *s, uint8_t fg, uint8_t bg);
void gw_hud_text_p(uint8_t is_bottom, uint8_t x, uint8_t y, const char *pgm_s, uint8_t fg, uint8_t bg);

/* Live Playfield (320x160 @ Bank 0 0x1000) non-destructive overlay system */
void gw_overlay_set_tracking(uint8_t enable);
void gw_overlay_restore_rect(int16_t x, int16_t y, uint8_t w, uint8_t h);
void gw_overlay_restore_all(void);
void gw_overlay_restore_full_world(void);
uint8_t gw_overlay_dirty_overlaps(int16_t x, int16_t y, uint8_t w, uint8_t h);
void gw_overlay_mark_dirty(int16_t x, int16_t y, uint8_t w, uint8_t h);
void gw_field_put_px(int16_t x, int16_t y, uint8_t col);
void gw_field_rect(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t col);
void gw_field_circle(int16_t cx, int16_t cy, uint8_t r, uint8_t col, uint8_t outline);
void gw_field_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col);
void gw_field_text(int16_t x, int16_t y, const char *s, uint8_t fg, uint8_t bg);
void gw_field_text_p(int16_t x, int16_t y, const char *pgm_s, uint8_t fg, uint8_t bg);
void gw_field_draw_grub(int16_t x, int16_t y, int8_t facing, uint8_t team,
                        uint8_t active, uint8_t hp, int8_t aim_deg, uint8_t walk_anim);
/* Single-pass atomic Bank 1 -> Bank 0 composite over union(old, new) box (0% flicker!) */
void gw_field_draw_grub_atomic(int16_t x, int16_t y, int16_t prev_x, int16_t prev_y,
                               int8_t facing, uint8_t team, uint8_t active,
                               uint8_t hp, uint8_t walk_anim);
void gw_field_draw_crosshair_atomic(int16_t cx, int16_t cy, int16_t prev_cx, int16_t prev_cy);
void gw_field_draw_crate(int16_t x, int16_t y, uint8_t kind);
void gw_field_draw_barrel(int16_t x, int16_t y);
void gw_field_draw_mine(int16_t x, int16_t y, uint8_t armed, uint8_t blink);
void gw_field_draw_water(uint8_t water_y, uint8_t anim_tick, uint16_t cam_x_px);

/* Full-screen panel helper (for title screen, menus, weapon overlay) */
void gw_panel_rect(int16_t vx, int16_t vy, uint8_t w, uint8_t h, uint8_t fill, uint8_t border);
void gw_panel_text(int16_t vx, int16_t vy, const char *s, uint8_t fg, uint8_t bg);
void gw_panel_text_p(int16_t vx, int16_t vy, const char *pgm_s, uint8_t fg, uint8_t bg);
