/*
 * doom_game.h - Lean ATmega644 Doom gameplay engine backed by ESP8266 Portal 3D.
 */
#ifndef UZEDOOM_GAME_H
#define UZEDOOM_GAME_H

#include <stdint.h>
#include "snes_pad.h"
#include "doom_hud.h"

/* Load map `map_idx` from SD (UZEDOOM.DAT) into SPI RAM, upload to ESP8266, and init match. */
uint8_t doom_game_load_map(uint8_t map_idx);
uint8_t doom_game_last_fail_step(void);

/* Upload active SPI RAM map + 256-color Freedoom assets to ESP8266. */
uint8_t doom_game_upload_scene(void);

/* Reset player, bots, doors, lifts, pickups, and weapons for a new match. */
void doom_game_init(void);

/* Step simulation by dt_ticks (1..4 60Hz ticks) with current input. */
void doom_game_tick(const SnesPadState *pad, uint8_t dt_ticks);

/* Pipelined render kick: issue PORTAL_RENDER + FB_DRAW without blocking for ACK. */
void doom_game_render_kick(uint8_t fps_now);

/* Issue COPROC_CMD_PORTAL_RENDER + weapon/crosshair/tint FB_DRAW and wait for ESP ACK. */
uint8_t doom_game_render_frame(uint8_t fps_now);

/* Returns non-zero if top banner or bottom HUD needs SPI RAM redraw, filling `out`. */
uint8_t doom_game_poll_hud(DoomHudState *out, uint8_t *out_top_dirty, uint8_t *out_bar_dirty);

#endif /* UZEDOOM_GAME_H */
