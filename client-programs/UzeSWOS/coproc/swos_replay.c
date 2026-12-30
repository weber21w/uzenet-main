/*
 * swos_replay.c - Instant Zoomed Slow-Motion Goal Replay ring buffer stored in
 *                 free 23LC1024 SPI RAM (0x1C000..0x1FFFF = 16 KiB, 128 x 128 B).
 *
 * Records compact 128-byte SwosVmFrame match snapshots at 30 Hz with zero
 * AVR SRAM overhead and plays them back at half speed (15 Hz) with the VM
 * camera automatically zoomed to 1.47x broadcast close-up + ACTION REPLAY badge.
 */
#include "swos_replay.h"
#include "swos_config.h"
#include "spiram.h"

static uint8_t g_wr_head;
static uint8_t g_recorded;
static uint8_t g_playing;
static uint8_t g_rd_idx;
static uint8_t g_rem_frames;
static uint8_t g_sub_tick;
static uint8_t g_first_frame;

void swos_replay_reset(void) {
    g_wr_head     = 0u;
    g_recorded    = 0u;
    g_playing     = 0u;
    g_rd_idx      = 0u;
    g_rem_frames  = 0u;
    g_sub_tick    = 0u;
    g_first_frame = 0u;
}

void swos_replay_record(const SwosVmFrame *frame) {
    if (g_playing) return;
    uint32_t addr = SPIRAM_REPLAY_BASE + ((uint32_t)g_wr_head << 7);
    spiram_write_block(addr, (const uint8_t *)frame, REPLAY_FRAME_BYTES);
    g_wr_head = (uint8_t)((g_wr_head + 1u) & (REPLAY_CAP_FRAMES - 1u));
    if (g_recorded < REPLAY_CAP_FRAMES) g_recorded++;
}

uint8_t swos_replay_start(uint8_t max_frames) {
    if (g_recorded < 12u) return 0u;
    uint8_t span = (g_recorded < max_frames) ? g_recorded : max_frames;
    g_rd_idx      = (uint8_t)((g_wr_head - span) & (REPLAY_CAP_FRAMES - 1u));
    g_rem_frames  = span;
    g_sub_tick    = 0u;
    g_first_frame = 1u;
    g_playing     = 1u;
    return 1u;
}

void swos_replay_stop(void) {
    g_playing = 0u;
    g_rem_frames = 0u;
}

uint8_t swos_replay_active(void) {
    return g_playing;
}

uint8_t swos_replay_step(SwosVmFrame *out_frame) {
    if (!g_playing || g_rem_frames == 0u) {
        g_playing = 0u;
        return 0u;
    }

    uint32_t addr = SPIRAM_REPLAY_BASE + ((uint32_t)g_rd_idx << 7);
    spiram_read_block(addr, (uint8_t *)out_frame, REPLAY_FRAME_BYTES);

    out_frame->flags = (uint8_t)((out_frame->flags & ~(SWOS_VMF_RADAR | SWOS_VMF_PAUSED)) | SWOS_VMF_REPLAY);
    if (g_first_frame) {
        out_frame->flags |= SWOS_VMF_SNAP_CAM;
        g_first_frame = 0u;
    }
    /* Animate the red recording dot steadily during half-speed slow motion */
    out_frame->tick = (uint8_t)(g_rem_frames ^ g_sub_tick);

    /* Half-speed slow motion: advance one recorded frame every 2 render steps */
    g_sub_tick ^= 1u;
    if (g_sub_tick == 0u) {
        g_rd_idx = (uint8_t)((g_rd_idx + 1u) & (REPLAY_CAP_FRAMES - 1u));
        g_rem_frames--;
        if (g_rem_frames == 0u) g_playing = 0u;
    }
    return 1u;
}
