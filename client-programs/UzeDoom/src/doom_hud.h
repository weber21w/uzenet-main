/*
 * doom_hud.h - Direct-to-CCC-SPI-RAM 256-color Doom HUD, Doomguy portrait,
 *              top message banner, and title screen.
 */
#ifndef UZEDOOM_HUD_H
#define UZEDOOM_HUD_H

#include <stdint.h>
#include "uzedoom_config.h"

typedef struct {
    uint8_t  health;
    uint8_t  armor;
    uint16_t ammo;
    uint8_t  weapon;       /* 0..4 */
    uint8_t  weapon_mask;  /* bit i = owned */
    uint8_t  frags;
    uint8_t  fps;
    uint8_t  render_mode;  /* 0=TEX, 1=TEX+OUT, 2=SOLID */
    uint8_t  face_state;   /* 0=center, 1=left, 2=right, 3=grin, 4=hurt, 5=dead */
    char     map_code[8];
    char     map_title[16];
    char     toast[24];
} DoomHudState;

/* Draw boot/title + interactive SD map selector screen into both SPI RAM buffers */
void doom_hud_draw_title(uint8_t coproc_ok, uint8_t turbo, uint8_t has_portal,
                         uint32_t arena_cap, uint8_t map_count, uint8_t sel_idx,
                         const char *map_code, const char *map_title,
                         const char *status_line);

/* Draw compact 2-row top status/toast bar (rows 0..1) */
void doom_hud_draw_top_bar(const DoomHudState *hud);

/* Draw compact half-height Doom steel status bar (rows 23..27) */
void doom_hud_draw_status_bar(const DoomHudState *hud);

/* When set, HUD updates only write FB0 (single-buffer CCC delta mode) */
void doom_hud_set_single_fb(uint8_t single);

#endif /* UZEDOOM_HUD_H */
