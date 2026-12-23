/*
 * doom_hud.h - Pixel-exact 160x132 16-color 4bpp Doom HUD, Doomguy portrait,
 *              top message banner, title screen, and hardware palette tint.
 */
#ifndef UZEDOOM_HUD_H
#define UZEDOOM_HUD_H

#include <stdint.h>
#include "uzedoom_config.h"

typedef struct {
    uint8_t  health;
    uint8_t  armor;
    uint16_t ammo;
    uint8_t  weapon;       /* 0..7 */
    uint8_t  weapon_mask;  /* bit i = owned */
    uint8_t  frags;
    uint8_t  fps;
    uint8_t  render_mode;  /* 0=TEX, 1=CEL, 2=SOLID */
    uint8_t  face_state;   /* 0=center, 1=left, 2=right, 3=grin, 4=hurt, 5=dead */
    uint8_t  pal_tint;     /* 0=normal, 1=hurt red, 2=pickup gold */
    char     map_code[8];
    char     map_title[16];
    char     toast[24];
} DoomHudState;

/* Load 16-color RGB332 master palette into g_pal_hi/g_pal_lo.
 * mode: 0=in-game normal, 1=red pain tint, 2=gold pickup tint, 3=title crimson banner. */
void doom_hud_set_palette(uint8_t mode);

/* Draw boot/title + interactive SD map selector screen into SPI RAM buffers */
void doom_hud_draw_title(uint8_t coproc_ok, uint8_t baud_mode, uint8_t has_portal,
                         uint32_t arena_cap, uint8_t map_count, uint8_t sel_idx,
                         const char *map_code, const char *map_title,
                         const char *status_line);

/* Draw crisp 8-line top status/toast bar (y = 0..7) */
void doom_hud_draw_top_bar(const DoomHudState *hud);

/* Draw crisp 24-line Doom steel status bar + pixel-exact Doomguy portrait (y = 108..131) */
void doom_hud_draw_status_bar(const DoomHudState *hud);

/* When set, HUD updates only write FB0 (single-buffer DIRTY_XOR mode) */
void doom_hud_set_single_fb(uint8_t single);

#endif /* UZEDOOM_HUD_H */
