/*
 * duke_hud.h - Pixel-exact 160x112 2bpp 4-shade HUD, Title/Setup menu,
 *              and 4-player UzeNet scoreboard (40-column 4x8 font, 0 color clash).
 */
#ifndef UZEDUKE_HUD_H
#define UZEDUKE_HUD_H

#include <stdint.h>

typedef struct {
    uint8_t     health;
    uint8_t     armor;
    uint8_t     ammo;
    uint8_t     weapon;       /* 0..4 */
    uint8_t     weapon_mask;
    uint8_t     frags;
    uint8_t     jet_fuel;     /* 0..100 */
    uint8_t     jet_active;
    uint8_t     med_charge;   /* 0..100 */
    uint8_t     cam_active;   /* 0=normal POV, 1..N=camera */
    uint8_t     cam_count;
    uint8_t     fps;
    uint8_t     render_mode;  /* 0=TEX, 1=OUT, 2=SLD */
    uint8_t     online;
    uint8_t     local_seat;
    uint8_t     active_mask;
    uint8_t     joining;
    const char *map_code;
    const char *toast;
} DukeHudState;

typedef struct {
    uint8_t     sel_row;      /* 0=MODE, 1=MAP, 2=FRAGS, 3=BOTS/MUSIC */
    uint8_t     mode;         /* 0=UZENET 4P, 1=BOT DM, 2=SOLO */
    uint8_t     map_idx;
    uint8_t     map_count;
    char        map_code[8];
    char        map_title[16];
    uint8_t     frag_limit;
    uint8_t     bot_count;
    uint8_t     music_on;
    uint8_t     coproc_ok;
    uint8_t     baud_tier;    /* 3=3.58M, 2=1.79M, 1=895k, 0=115k */
    uint8_t     has_portal;
    uint32_t    arena_cap;
    const char *status_line;
} DukeTitleState;

void duke_hud_set_single_fb(uint8_t single);
void duke_hud_clear_screen(uint8_t shade);
void duke_hud_draw_top_bar(const DukeHudState *hud);
void duke_hud_draw_status_bar(const DukeHudState *hud);
void duke_hud_draw_title(const DukeTitleState *ts);
void duke_hud_draw_scoreboard(const char *heading_pgm, uint8_t active_mask,
                              const uint8_t frags[4], uint8_t local_seat,
                              uint8_t is_online, uint8_t sel_quit);

#endif /* UZEDUKE_HUD_H */
