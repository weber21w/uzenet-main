/*
 * uzenet_coop.h - 2-Player Online UzeNet Room Lockstep Co-op Client for STOFRAGE.UZE.
 *
 * Uses the unified PA7 0x7E / 0xA5 / 0xA6 UART mux (coproc_client.c) at 1.79 Mbaud
 * to run bit-exact 2-byte/seat (all 12 SNES buttons!) lockstep co-op through the
 * UzeNet Room server (game_id="UZSOR301", compat=2, public automatch).
 */
#ifndef UZENET_COOP_H
#define UZENET_COOP_H

#include <stdint.h>

#define UNET_GAME_ID_STR  "UZSOR301"
#define UNET_COMPAT_VER   2UL

/* Online session states */
#define UNET_ST_OFF        0u
#define UNET_ST_CONNECTING 1u  /* UM_START / UM_POLL waiting for partner */
#define UNET_ST_NAMES      2u  /* Fetching player display names */
#define UNET_ST_PLAYING    3u  /* Matched! UM_EXCHANGE 2-byte/seat lockstep active */
#define UNET_ST_ERROR      4u  /* Disconnected / partner left / UzeNet unavailable */

void        unet_init(void);
uint8_t     unet_begin_match(void);
void        unet_end_match(void);
void        unet_tick_lobby(void);

/* Non-blocking lockstep tick during SCR_SELECT and SCR_PLAY:
 * Sends local 12-bit SNES pad via UM_EXCHANGE; when both seats' pads arrive,
 * writes (*out_p1, *out_p2) and returns 1 (advance simulation 1 tick!).
 * Returns 0 while waiting for partner's packet (render/audio continue smoothly!). */
uint8_t     unet_exchange_step(uint16_t local_pad, uint16_t *out_p1, uint16_t *out_p2);

/* Queue periodic UM_CHECK state hash verification (called every 64 synced ticks) */
void        unet_queue_check(uint32_t frame, uint32_t state_hash);

uint8_t     unet_state(void);
uint8_t     unet_seat(void);        /* 0 = P1, 1 = P2 */
uint32_t    unet_seed(void);
uint32_t    unet_sync_frame(void);
uint8_t     unet_last_err(void);
const char *unet_status_line(void); /* Short uppercase status string (<= 24 chars) */
const char *unet_player_name(uint8_t seat); /* Up to 8 uppercase chars */

#endif
