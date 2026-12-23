/*
 * pool_3d_render.h - 256-color ESP8266 Coprocessor 3D Billiards Scene Builder.
 *
 * Builds batched COPROC_CMD_FB_DRAW command streams for:
 *   - 360-degree free-orbit 3D pool table (mahogany wood rails, brass corners,
 *     ivory diamond sights, woven emerald baize felt with overhead spotlight,
 *     beveled cushions, 6 recessed pockets)
 *   - 16 glossy 3D rolling billiard balls via COPROC_FB_OP_SPHERE_Z
 *   - 3D tapered cue stick, aim laser & ghost cue ball
 *   - 256-color Title / VS / Waiting / Pause / Win / Disconnect overlays
 */
#ifndef POOL_3D_RENDER_H
#define POOL_3D_RENDER_H

#include <stdint.h>
#include "pool_ccc_config.h"
#include "../uze_billiards.h"

typedef struct {
    uint8_t  yaw;            /* 0..255 smooth 360-deg orbit angle */
    uint8_t  pitch_mode;     /* 0=Broadcast 3D, 1=Pro Low, 2=Overhead */
    uint8_t  show_aim;       /* 1=draw aim line + ghost ball + cue stick */
    uint16_t aim_deg;        /* 0..359 shot direction in table world space */
    uint8_t  pullback_px;    /* 0..24 cue pullback */
    uint8_t  call_pocket;    /* 0..5 highlight called pocket, 0xFF=none */
    uint8_t  ball_in_hand;   /* 1=highlight cue ball placement ring */
    uint8_t  frame_tick;     /* animation counter for pulsing highlights */
} Pool3dViewState;

/* Set vertical band slice (y_off = 0, band_h = VIEW_H for single-band) */
void pool_3d_set_band(int16_t y_off, uint8_t band_h);

/* Render the live 3D pool table + 16 rolling spheres + cue stick to ESP FB */
uint8_t pool_3d_render_table(const Ball *balls, uint8_t ball_count,
                             const Pool3dViewState *view);

/* Render 256-color 3D Title screen with spinning hero 8-ball & menu card */
uint8_t pool_3d_render_title(uint8_t sel_idx, uint8_t tick, uint8_t net_ready);

/* Render 256-color modal card over table (Waiting / VS / Pause / Disconnect / Win) */
uint8_t pool_3d_render_modal(const char *title, const char *line1,
                             const char *line2, const char *line3,
                             uint8_t accent_col, uint8_t spin_tick);

#endif /* POOL_3D_RENDER_H */
