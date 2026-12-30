/*
 * duke_game.h - Deterministic 4-player UzeDuke gameplay engine backed by
 *               ESP8266 COPROC_CMD_PORTAL_RENDER + 4P UzeNet v4 lockstep.
 */
#ifndef UZEDUKE_GAME_H
#define UZEDUKE_GAME_H

#include <stdint.h>
#include "snes_pad.h"
#include "duke_hud.h"
#include "duke_map_types.h"

#define DUKE_MAX_PLAYERS 4u

/* Deterministic 3-byte input sample bits */
#define DINP_FWD      (1u << 0)
#define DINP_BACK     (1u << 1)
#define DINP_LEFT     (1u << 2)
#define DINP_RIGHT    (1u << 3)
#define DINP_STRAFE_L (1u << 4)
#define DINP_STRAFE_R (1u << 5)
#define DINP_FIRE     (1u << 6)
#define DINP_USE      (1u << 7)

#define DAUX_JUMP     (1u << 0)
#define DAUX_WEAP     (1u << 1)
#define DAUX_JET      (1u << 2)
#define DAUX_MED      (1u << 3)
/* bits 4..7: signed 4-bit mouse turn delta (-7..+7) */

/* Load map `map_idx` from SD/UZFILES1 into SPI RAM */
uint8_t duke_game_load_map(uint8_t map_idx);

/* Upload active SPI RAM map + adaptive 256-color Duke assets to ESP8266 arena */
uint8_t duke_game_upload_scene(void);

/* Initialize a match (mode: 0=online 4P, 1=bot DM, 2=solo) */
void duke_game_init(uint8_t mode, uint8_t local_seat, uint8_t active_mask,
                    uint8_t bot_count, uint8_t frag_limit, uint16_t seed);

/* Sample local pad/mouse/keyboard into deterministic 3-byte net input */
void duke_game_sample_local(const SnesPadState *pad, uint8_t *out_inp,
                            uint8_t *out_aux, int8_t *out_pitch);

/* Advance simulation by one 30 Hz tick using 4-seat inputs (12 B: 3 B/seat).
 * For offline/bot modes, pass NULL and bots + local player are stepped automatically. */
void duke_game_step_30hz(const uint8_t *net_inputs_12b, const SnesPadState *local_pad);

/* Local UI toggles (render mode cycle, camera view exit) */
void duke_game_cycle_render_mode(void);
void duke_game_sync_online_mask(uint8_t mask);

/* Pipelined ESP8266 3D Portal Render + FB_DRAW overlay kick */
void    duke_game_render_kick(uint8_t fps_now);
uint8_t duke_game_render_frame(uint8_t fps_now);

/* HUD & scoreboard queries */
uint8_t duke_game_poll_hud(DukeHudState *out, uint8_t *out_top_dirty, uint8_t *out_bar_dirty);
void    duke_game_get_scores(uint8_t *out_mask, uint8_t out_frags[4], uint8_t *out_over, uint8_t *out_winner);
const DukeMapHeader *duke_game_map_hdr(void);

#endif /* UZEDUKE_GAME_H */
