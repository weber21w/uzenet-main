/*
 * uzenettube_core.c - Fast C99 Codec v2 (Build 10): Per-Row Dual-Mode CCC + Global Pan +
 *                     Compact Delta + VFR/VBV Reservoir + Priority Aging + IMA-ADPCM.
 *
 * Per-row dual-mode representation (exact 1,344 AVR active cycles, uniform 192 B/row SPI!):
 *   Mode 0 row (row_mode[by] == 0): 48 x 4x4 blocks (192x4 px, 192 B/row, 4 B/block)
 *   Mode 1 row (row_mode[by] == 1): 28 x 8x4 blocks (224x4 px, 168 B/row, 6 B/block)
 *
 * Bandwidth-multiplying features (all inside the exact same UART rate):
 *   1. Server-driven rolling VFR (30 / 15 / 10 FPS via VTYPE_SKIP) + 28 KB VBV bit reservoir
 *   2. Temporal block hysteresis + per-block error aging + center/contrast saliency weighting
 *   3. Compact delta stream (VTYPE_DELTA_COMPACT): 1-byte skip, 1-byte row jump, solid-color
 *      runs (1..32 blocks in 2 B!), color-only (3 B), pattern-only (3/5 B), and full runs!
 *   4. Global integer block-pan (dx, dy in -2..+2): shifts FB & sends only revealed edge strip!
 *   5. Per-row Mode 0/Mode 1 mixing (5-byte row_mode_mask) for crisp 224-px text + 192-px color!
 *   6. Accepts audio-borrowing bonus bytes (ATYPE_SILENCE / ATYPE_ADPCM4_7867) into VBV!
 */

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define SRC_W                224
#define SRC_H                144

#define VIDEO_W              192
#define VIDEO_H              144
#define BLOCKS_X             48
#define BLOCKS_Y             36
#define NUM_BLOCKS           1728
#define KEYFRAME_BYTES       6912
#define ROW_BYTES            192

#define HIRES_W              224
#define HIRES_BLOCKS_X       28
#define HIRES_NUM_BLOCKS     1008
#define HIRES_KEYFRAME_BYTES 6048
#define HIRES_ROW_BYTES      168

#define ROW_MODE_MASK_BYTES  5

#define VTYPE_SKIP           0
#define VTYPE_KEYFRAME       1
#define VTYPE_DELTA_COMPACT  2
#define VTYPE_DELTA_LIST     3

#define DELTA_FLAG_PAN       0x80
#define DELTA_FLAG_ROW_MODES 0x40

static const int8_t IMA_INDEX_TABLE[16] = {
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
};

static const int16_t IMA_STEP_TABLE[89] = {
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

/* Normalized 4x4 Bayer matrix in [-0.5, +0.5) */
static const float BAYER_4X4[16] = {
    (0.0f / 16.0f) - 0.5f,  (8.0f / 16.0f) - 0.5f,  (2.0f / 16.0f) - 0.5f,  (10.0f / 16.0f) - 0.5f,
    (12.0f / 16.0f) - 0.5f, (4.0f / 16.0f) - 0.5f,  (14.0f / 16.0f) - 0.5f, (6.0f / 16.0f) - 0.5f,
    (3.0f / 16.0f) - 0.5f,  (11.0f / 16.0f) - 0.5f, (1.0f / 16.0f) - 0.5f,  (9.0f / 16.0f) - 0.5f,
    (15.0f / 16.0f) - 0.5f, (7.0f / 16.0f) - 0.5f,  (13.0f / 16.0f) - 0.5f, (5.0f / 16.0f) - 0.5f
};

static uint8_t PAL_R[256];
static uint8_t PAL_G[256];
static uint8_t PAL_B[256];
static uint8_t PAL_LUMA[256];
static int PAL_INIT = 0;

static void init_palette(void) {
    if (PAL_INIT) return;
    for (int i = 0; i < 256; i++) {
        int r3 = i & 0x07;
        int g3 = (i >> 3) & 0x07;
        int b2 = (i >> 6) & 0x03;
        PAL_R[i] = (uint8_t)((r3 * 255 + 3) / 7);
        PAL_G[i] = (uint8_t)((g3 * 255 + 3) / 7);
        PAL_B[i] = (uint8_t)((b2 * 255 + 1) / 3);
        PAL_LUMA[i] = (uint8_t)((77 * PAL_R[i] + 150 * PAL_G[i] + 29 * PAL_B[i]) >> 8);
    }
    PAL_INIT = 1;
}

static inline uint8_t rgb_to_332(int r, int g, int b) {
    if (r < 0) r = 0; else if (r > 255) r = 255;
    if (g < 0) g = 0; else if (g > 255) g = 255;
    if (b < 0) b = 0; else if (b > 255) b = 255;
    int r3 = (r * 7 + 127) / 255;
    int g3 = (g * 7 + 127) / 255;
    int b2 = (b * 3 + 127) / 255;
    return (uint8_t)((b2 << 6) | (g3 << 3) | r3);
}

static inline int clamp255(int v) {
    if (v < 0) return 0;
    if (v > 255) return 255;
    return v;
}

/* Exact 7->6 horizontal area resampler: 224x144 RGB24 -> 192x144 RGB24 */
static void downsample_224_to_192(const uint8_t *src224, uint8_t *dst192) {
    static const uint8_t W0[6] = { 6, 5, 4, 3, 2, 1 };
    static const uint8_t W1[6] = { 1, 2, 3, 4, 5, 6 };
    for (int y = 0; y < SRC_H; y++) {
        const uint8_t *srow = src224 + y * SRC_W * 3;
        uint8_t *drow = dst192 + y * VIDEO_W * 3;
        for (int g = 0; g < 32; g++) {
            const uint8_t *sp = srow + g * 7 * 3;
            uint8_t *dp = drow + g * 6 * 3;
            for (int k = 0; k < 6; k++) {
                int w0 = W0[k], w1 = W1[k];
                const uint8_t *p0 = sp + k * 3;
                const uint8_t *p1 = sp + (k + 1) * 3;
                dp[k * 3 + 0] = (uint8_t)((p0[0] * w0 + p1[0] * w1 + 3) / 7);
                dp[k * 3 + 1] = (uint8_t)((p0[1] * w0 + p1[1] * w1 + 3) / 7);
                dp[k * 3 + 2] = (uint8_t)((p0[2] * w0 + p1[2] * w1 + 3) / 7);
            }
        }
    }
}

static inline int32_t eval_pair_err(
    const int *wr, const int *wg, const int *wb, int npix,
    uint8_t fg332, uint8_t bg332
) {
    int qfr = PAL_R[fg332], qfg = PAL_G[fg332], qfb = PAL_B[fg332];
    int qbr = PAL_R[bg332], qbg = PAL_G[bg332], qbb = PAL_B[bg332];
    int32_t err = 0;
    for (int i = 0; i < npix; i++) {
        int dr0 = wr[i] - qfr, dg0 = wg[i] - qfg, db0 = wb[i] - qfb;
        int dr1 = wr[i] - qbr, dg1 = wg[i] - qbg, db1 = wb[i] - qbb;
        int d0 = 2 * dr0 * dr0 + 4 * dg0 * dg0 + db0 * db0;
        int d1 = 2 * dr1 * dr1 + 4 * dg1 * dg1 + db1 * db1;
        err += (d0 <= d1) ? d0 : d1;
    }
    return err;
}

static void refine_endpoints_332(
    const int *wr, const int *wg, const int *wb, int npix,
    uint8_t *fg_io, uint8_t *bg_io
) {
    static const int8_t DR[8] = { -1,  1,  0,  0,  0,  0, -1,  1 };
    static const int8_t DG[8] = {  0,  0, -1,  1,  0,  0, -1,  1 };
    static const int8_t DB[8] = {  0,  0,  0,  0, -1,  1,  0,  0 };

    uint8_t fg = *fg_io;
    uint8_t bg = *bg_io;
    int32_t best = eval_pair_err(wr, wg, wb, npix, fg, bg);

    int r = fg & 7, g = (fg >> 3) & 7, b = (fg >> 6) & 3;
    uint8_t best_fg = fg;
    for (int k = 0; k < 8; k++) {
        int nr = r + DR[k], ng = g + DG[k], nb = b + DB[k];
        if ((unsigned)nr > 7u || (unsigned)ng > 7u || (unsigned)nb > 3u) continue;
        uint8_t cand = (uint8_t)((nb << 6) | (ng << 3) | nr);
        int32_t e = eval_pair_err(wr, wg, wb, npix, cand, bg);
        if (e < best) { best = e; best_fg = cand; }
    }
    fg = best_fg;

    r = bg & 7; g = (bg >> 3) & 7; b = (bg >> 6) & 3;
    uint8_t best_bg = bg;
    for (int k = 0; k < 8; k++) {
        int nr = r + DR[k], ng = g + DG[k], nb = b + DB[k];
        if ((unsigned)nr > 7u || (unsigned)ng > 7u || (unsigned)nb > 3u) continue;
        uint8_t cand = (uint8_t)((nb << 6) | (ng << 3) | nr);
        int32_t e = eval_pair_err(wr, wg, wb, npix, fg, cand);
        if (e < best) { best = e; best_bg = cand; }
    }
    *fg_io = fg;
    *bg_io = best_bg;
}

typedef struct {
    float target_vbytes;
    float dither_strength;
    float hysteresis_threshold;
    float bucket_capacity;
    float bucket;
    int keyframe_interval;
    int frame_idx;
    int has_reference;
    int mode_override;       /* -1 = per-row adaptive, 0 = force Mode 0, 1 = force Mode 1 */
    int consecutive_skips;
    int frames_since_kf;

    int16_t bayer_r[16];
    int16_t bayer_g[16];
    int16_t bayer_b[16];

    /* Per-row active mode (0 = 192x144 4x4 [48 blks], 1 = 224x144 8x4 [28 blks]) */
    uint8_t row_mode[BLOCKS_Y];

    /* Per-row remote Uzebox framebuffer state (indexed [by][bx], bx < 48 or 28) */
    uint8_t remote_fg[BLOCKS_Y][BLOCKS_X];
    uint8_t remote_bg[BLOCKS_Y][BLOCKS_X];
    uint8_t remote_p0[BLOCKS_Y][BLOCKS_X];
    uint8_t remote_p1[BLOCKS_Y][BLOCKS_X];
    uint8_t remote_p2[BLOCKS_Y][HIRES_BLOCKS_X];
    uint8_t remote_p3[BLOCKS_Y][HIRES_BLOCKS_X];

    /* Reconstructed pixel rows for fast error/pan comparison (row_mode selects layout) */
    uint8_t remote_rgb0[BLOCKS_Y][BLOCKS_X * 16 * 3];
    uint8_t remote_rgb1[BLOCKS_Y][HIRES_BLOCKS_X * 32 * 3];

    /* Per-block priority aging accumulator (prevents stale ghost trails!) */
    float block_age[BLOCKS_Y][BLOCKS_X];
} CccEncoder;

typedef struct {
    int vtype;
    int dirty_blocks;
    int video_bytes;
    float psnr_db;
    float bucket_bytes;
    int mode_hires; /* bit0 = majority hires, bit1 = mixed per-row (FLAG_ROW_MODES) */
} CccFrameResult;

typedef struct {
    int by;
    int bx;
    float priority;
    int cost;
} BlockCand;

static int cmp_cand_desc(const void *a, const void *b) {
    float pa = ((const BlockCand *)a)->priority;
    float pb = ((const BlockCand *)b)->priority;
    return (pb > pa) - (pb < pa);
}

static void pack_row_mode_mask(const uint8_t row_mode[BLOCKS_Y], uint8_t mask5[ROW_MODE_MASK_BYTES]) {
    memset(mask5, 0, ROW_MODE_MASK_BYTES);
    for (int by = 0; by < BLOCKS_Y; by++) {
        if (row_mode[by]) mask5[by >> 3] |= (uint8_t)(1u << (by & 7));
    }
}

static void pack_row_mode0(
    uint8_t *dst192,
    const uint8_t *fg_r, const uint8_t *bg_r, const uint8_t *hi_r, const uint8_t *lo_r
) {
    for (int bx = 0; bx < BLOCKS_X; bx++) {
        dst192[bx * 2 + 0] = fg_r[bx];
        dst192[bx * 2 + 1] = bg_r[bx];
    }
    memcpy(dst192 + 96,  hi_r, BLOCKS_X);
    memcpy(dst192 + 144, lo_r, BLOCKS_X);
}

static void pack_row_mode1(
    uint8_t *dst168,
    const uint8_t *fg_r, const uint8_t *bg_r,
    const uint8_t *p0_r, const uint8_t *p1_r, const uint8_t *p2_r, const uint8_t *p3_r
) {
    for (int bx = 0; bx < HIRES_BLOCKS_X; bx++) {
        dst168[bx * 2 + 0] = fg_r[bx];
        dst168[bx * 2 + 1] = bg_r[bx];
    }
    memcpy(dst168 + 56,  p0_r, HIRES_BLOCKS_X);
    memcpy(dst168 + 84,  p1_r, HIRES_BLOCKS_X);
    memcpy(dst168 + 112, p2_r, HIRES_BLOCKS_X);
    memcpy(dst168 + 140, p3_r, HIRES_BLOCKS_X);
}

CccEncoder *ccc_create(
    float target_vbytes,
    float dither_strength,
    float hysteresis_threshold,
    int keyframe_interval,
    float bucket_capacity
) {
    init_palette();
    CccEncoder *enc = (CccEncoder *)calloc(1, sizeof(CccEncoder));
    if (!enc) return NULL;
    enc->target_vbytes = target_vbytes;
    enc->dither_strength = dither_strength;
    enc->hysteresis_threshold = hysteresis_threshold;
    enc->keyframe_interval = keyframe_interval;
    enc->bucket_capacity = (bucket_capacity > 4000.0f) ? bucket_capacity : 28000.0f;
    enc->bucket = 6600.0f; /* Covers initial keyframe without startup bitrate overshoot */
    enc->mode_override = -1;

    float step_rg = (255.0f / 7.0f) * dither_strength;
    float step_b  = (255.0f / 3.0f) * dither_strength;
    for (int i = 0; i < 16; i++) {
        enc->bayer_r[i] = (int16_t)lroundf(BAYER_4X4[i] * step_rg);
        enc->bayer_g[i] = (int16_t)lroundf(BAYER_4X4[i] * step_rg);
        enc->bayer_b[i] = (int16_t)lroundf(BAYER_4X4[i] * step_b);
    }
    return enc;
}

void ccc_destroy(CccEncoder *enc) {
    free(enc);
}

void ccc_reset(CccEncoder *enc) {
    if (!enc) return;
    enc->has_reference = 0;
    enc->frame_idx = 0;
    enc->consecutive_skips = 0;
    enc->frames_since_kf = 0;
    enc->bucket = 6600.0f; /* Covers initial keyframe without startup bitrate overshoot */
    memset(enc->row_mode, 0, sizeof(enc->row_mode));
    memset(enc->block_age, 0, sizeof(enc->block_age));
}

void ccc_set_target_vbytes(CccEncoder *enc, float target_vbytes) {
    if (!enc) return;
    enc->target_vbytes = target_vbytes;
    if (enc->bucket > enc->bucket_capacity) enc->bucket = enc->bucket_capacity;
}

void ccc_add_bonus_vbytes(CccEncoder *enc, float bonus_bytes) {
    if (!enc || bonus_bytes <= 0.0f) return;
    enc->bucket += bonus_bytes;
    if (enc->bucket > enc->bucket_capacity) enc->bucket = enc->bucket_capacity;
}

void ccc_set_mode_override(CccEncoder *enc, int mode_override) {
    if (!enc) return;
    enc->mode_override = mode_override; /* -1=per-row auto, 0=Mode 0, 1=Mode 1 */
}

/* Quantize ONE block-row `by` in Mode 0 (192x4 = 48 blocks of 4x4) */
static void quantize_row_mode0(
    const CccEncoder *enc,
    int by,
    const uint8_t *frame192,
    uint8_t fg_r[BLOCKS_X],
    uint8_t bg_r[BLOCKS_X],
    uint8_t hi_r[BLOCKS_X],
    uint8_t lo_r[BLOCKS_X],
    uint8_t recon_r[BLOCKS_X * 16 * 3],
    int32_t gain_r[BLOCKS_X],
    int64_t msek_r[BLOCKS_X],
    int64_t msen_r[BLOCKS_X],
    uint8_t chg_r[BLOCKS_X]
) {
    const int16_t *br = enc->bayer_r;
    const int16_t *bg_off = enc->bayer_g;
    const int16_t *bb = enc->bayer_b;

    for (int bx = 0; bx < BLOCKS_X; bx++) {
        int sr[16], sg[16], sb[16];
        int wr[16], wg[16], wb[16];
        int luma[16];
        int luma_sum = 0, mean_r = 0, mean_g = 0, mean_b = 0;

        int p = 0;
        for (int dy = 0; dy < 4; dy++) {
            const uint8_t *row_ptr = frame192 + ((by * 4 + dy) * VIDEO_W + bx * 4) * 3;
            for (int dx = 0; dx < 4; dx++) {
                int r = row_ptr[dx * 3 + 0];
                int g = row_ptr[dx * 3 + 1];
                int b = row_ptr[dx * 3 + 2];
                sr[p] = r; sg[p] = g; sb[p] = b;

                int dr = clamp255(r + br[p]);
                int dg = clamp255(g + bg_off[p]);
                int db = clamp255(b + bb[p]);
                wr[p] = dr; wg[p] = dg; wb[p] = db;
                mean_r += dr; mean_g += dg; mean_b += db;

                int ly = 77 * dr + 150 * dg + 29 * db;
                luma[p] = ly;
                luma_sum += ly;
                p++;
            }
        }

        uint16_t mask = 0;
        for (int i = 0; i < 16; i++) {
            if (luma[i] * 16 >= luma_sum) mask |= (uint16_t)(1u << i);
        }

        int cfg_r = mean_r >> 4, cfg_g = mean_g >> 4, cfg_b = mean_b >> 4;
        int cbg_r = cfg_r, cbg_g = cfg_g, cbg_b = cfg_b;
        for (int iter = 0; iter < 2; iter++) {
            int sfg_r = 0, sfg_g = 0, sfg_b = 0, nfg = 0;
            int sbg_r = 0, sbg_g = 0, sbg_b = 0, nbg = 0;
            for (int i = 0; i < 16; i++) {
                if (mask & (1u << i)) { sfg_r += wr[i]; sfg_g += wg[i]; sfg_b += wb[i]; nfg++; }
                else                  { sbg_r += wr[i]; sbg_g += wg[i]; sbg_b += wb[i]; nbg++; }
            }
            if (nfg > 0) { cfg_r = sfg_r / nfg; cfg_g = sfg_g / nfg; cfg_b = sfg_b / nfg; }
            else         { cfg_r = mean_r >> 4; cfg_g = mean_g >> 4; cfg_b = mean_b >> 4; }
            if (nbg > 0) { cbg_r = sbg_r / nbg; cbg_g = sbg_g / nbg; cbg_b = sbg_b / nbg; }
            else         { cbg_r = mean_r >> 4; cbg_g = mean_g >> 4; cbg_b = mean_b >> 4; }

            uint16_t next_mask = 0;
            for (int i = 0; i < 16; i++) {
                int dr0 = wr[i] - cfg_r, dg0 = wg[i] - cfg_g, db0 = wb[i] - cfg_b;
                int dr1 = wr[i] - cbg_r, dg1 = wg[i] - cbg_g, db1 = wb[i] - cbg_b;
                int d0 = 2 * dr0 * dr0 + 4 * dg0 * dg0 + db0 * db0;
                int d1 = 2 * dr1 * dr1 + 4 * dg1 * dg1 + db1 * db1;
                if (d0 <= d1) next_mask |= (uint16_t)(1u << i);
            }
            mask = next_mask;
        }
        {
            int sfg_r = 0, sfg_g = 0, sfg_b = 0, nfg = 0;
            int sbg_r = 0, sbg_g = 0, sbg_b = 0, nbg = 0;
            for (int i = 0; i < 16; i++) {
                if (mask & (1u << i)) { sfg_r += wr[i]; sfg_g += wg[i]; sfg_b += wb[i]; nfg++; }
                else                  { sbg_r += wr[i]; sbg_g += wg[i]; sbg_b += wb[i]; nbg++; }
            }
            if (nfg > 0) { cfg_r = sfg_r / nfg; cfg_g = sfg_g / nfg; cfg_b = sfg_b / nfg; }
            else         { cfg_r = mean_r >> 4; cfg_g = mean_g >> 4; cfg_b = mean_b >> 4; }
            if (nbg > 0) { cbg_r = sbg_r / nbg; cbg_g = sbg_g / nbg; cbg_b = sbg_b / nbg; }
            else         { cbg_r = mean_r >> 4; cbg_g = mean_g >> 4; cbg_b = mean_b >> 4; }
        }

        uint8_t fg332 = rgb_to_332(cfg_r, cfg_g, cfg_b);
        uint8_t bg332 = rgb_to_332(cbg_r, cbg_g, cbg_b);
        refine_endpoints_332(wr, wg, wb, 16, &fg332, &bg332);

        int qfg_r = PAL_R[fg332], qfg_g = PAL_G[fg332], qfg_b = PAL_B[fg332];
        int qbg_r = PAL_R[bg332], qbg_g = PAL_G[bg332], qbg_b = PAL_B[bg332];

        uint8_t pat_hi = 0, pat_lo = 0;
        uint8_t *rec = recon_r + bx * 48;
        const uint8_t *rem = enc->remote_rgb0[by] + bx * 48;
        int32_t err_keep = 0, err_new = 0;
        int64_t mse_k = 0, mse_n = 0;

        for (int i = 0; i < 16; i++) {
            int bit = 0;
            if (fg332 != bg332) {
                int dr0 = wr[i] - qfg_r, dg0 = wg[i] - qfg_g, db0 = wb[i] - qfg_b;
                int dr1 = wr[i] - qbg_r, dg1 = wg[i] - qbg_g, db1 = wb[i] - qbg_b;
                int d0 = 2 * dr0 * dr0 + 4 * dg0 * dg0 + db0 * db0;
                int d1 = 2 * dr1 * dr1 + 4 * dg1 * dg1 + db1 * db1;
                bit = (d0 <= d1) ? 1 : 0;
            }
            if (bit) {
                if (i < 4)       pat_hi |= (uint8_t)(0x80u >> i);
                else if (i < 8)  pat_hi |= (uint8_t)(0x08u >> (i - 4));
                else if (i < 12) pat_lo |= (uint8_t)(0x80u >> (i - 8));
                else             pat_lo |= (uint8_t)(0x08u >> (i - 12));
            }

            int rr = bit ? qfg_r : qbg_r;
            int rg = bit ? qfg_g : qbg_g;
            int rb = bit ? qfg_b : qbg_b;
            rec[i * 3 + 0] = (uint8_t)rr;
            rec[i * 3 + 1] = (uint8_t)rg;
            rec[i * 3 + 2] = (uint8_t)rb;

            int nr = sr[i] - rr, ng = sg[i] - rg, nb = sb[i] - rb;
            err_new += 2 * nr * nr + 4 * ng * ng + nb * nb;
            mse_n += (int64_t)(nr * nr + ng * ng + nb * nb);

            if (gain_r) {
                int kr = sr[i] - (int)rem[i * 3 + 0];
                int kg = sg[i] - (int)rem[i * 3 + 1];
                int kb = sb[i] - (int)rem[i * 3 + 2];
                err_keep += 2 * kr * kr + 4 * kg * kg + kb * kb;
                mse_k += (int64_t)(kr * kr + kg * kg + kb * kb);
            }
        }

        /* Canonicalize solid blocks (all-0 or all-1 pattern -> fg == bg, pat == 0) for solid runs! */
        if (pat_hi == 0 && pat_lo == 0) {
            fg332 = bg332;
        } else if (pat_hi == 0xFFu && pat_lo == 0xFFu) {
            bg332 = fg332;
            pat_hi = 0;
            pat_lo = 0;
        }

        fg_r[bx] = fg332;
        bg_r[bx] = bg332;
        hi_r[bx] = pat_hi;
        lo_r[bx] = pat_lo;
        if (msen_r) msen_r[bx] = mse_n;
        if (gain_r) {
            gain_r[bx] = err_keep - err_new;
            msek_r[bx] = mse_k;
            chg_r[bx] = (
                fg332  != enc->remote_fg[by][bx] ||
                bg332  != enc->remote_bg[by][bx] ||
                pat_hi != enc->remote_p0[by][bx] ||
                pat_lo != enc->remote_p1[by][bx]
            ) ? 1 : 0;
        }
    }
}

/* Quantize ONE block-row `by` in Mode 1 (224x4 = 28 blocks of 8x4) */
static void quantize_row_mode1(
    const CccEncoder *enc,
    int by,
    const uint8_t *frame224,
    uint8_t fg_r[HIRES_BLOCKS_X],
    uint8_t bg_r[HIRES_BLOCKS_X],
    uint8_t p0_r[HIRES_BLOCKS_X],
    uint8_t p1_r[HIRES_BLOCKS_X],
    uint8_t p2_r[HIRES_BLOCKS_X],
    uint8_t p3_r[HIRES_BLOCKS_X],
    uint8_t recon_r[HIRES_BLOCKS_X * 32 * 3],
    int32_t gain_r[HIRES_BLOCKS_X],
    int64_t msek_r[HIRES_BLOCKS_X],
    int64_t msen_r[HIRES_BLOCKS_X],
    uint8_t chg_r[HIRES_BLOCKS_X],
    int64_t *out_row_werr
) {
    const int16_t *br = enc->bayer_r;
    const int16_t *bg_off = enc->bayer_g;
    const int16_t *bb = enc->bayer_b;
    int64_t row_werr = 0;

    for (int bx = 0; bx < HIRES_BLOCKS_X; bx++) {
        int sr[32], sg[32], sb[32];
        int wr[32], wg[32], wb[32];
        int luma[32];
        int luma_sum = 0, mean_r = 0, mean_g = 0, mean_b = 0;

        int p = 0;
        for (int dy = 0; dy < 4; dy++) {
            const uint8_t *row_ptr = frame224 + ((by * 4 + dy) * HIRES_W + bx * 8) * 3;
            for (int dx = 0; dx < 8; dx++) {
                int r = row_ptr[dx * 3 + 0];
                int g = row_ptr[dx * 3 + 1];
                int b = row_ptr[dx * 3 + 2];
                sr[p] = r; sg[p] = g; sb[p] = b;

                int bp = (dy << 2) | (dx & 3);
                int dr = clamp255(r + br[bp]);
                int dg = clamp255(g + bg_off[bp]);
                int db = clamp255(b + bb[bp]);
                wr[p] = dr; wg[p] = dg; wb[p] = db;
                mean_r += dr; mean_g += dg; mean_b += db;

                int ly = 77 * dr + 150 * dg + 29 * db;
                luma[p] = ly;
                luma_sum += ly;
                p++;
            }
        }

        uint32_t mask = 0;
        for (int i = 0; i < 32; i++) {
            if (luma[i] * 32 >= luma_sum) mask |= (1u << i);
        }

        int cfg_r = mean_r >> 5, cfg_g = mean_g >> 5, cfg_b = mean_b >> 5;
        int cbg_r = cfg_r, cbg_g = cfg_g, cbg_b = cfg_b;
        for (int iter = 0; iter < 2; iter++) {
            int sfg_r = 0, sfg_g = 0, sfg_b = 0, nfg = 0;
            int sbg_r = 0, sbg_g = 0, sbg_b = 0, nbg = 0;
            for (int i = 0; i < 32; i++) {
                if (mask & (1u << i)) { sfg_r += wr[i]; sfg_g += wg[i]; sfg_b += wb[i]; nfg++; }
                else                  { sbg_r += wr[i]; sbg_g += wg[i]; sbg_b += wb[i]; nbg++; }
            }
            if (nfg > 0) { cfg_r = sfg_r / nfg; cfg_g = sfg_g / nfg; cfg_b = sfg_b / nfg; }
            else         { cfg_r = mean_r >> 5; cfg_g = mean_g >> 5; cfg_b = mean_b >> 5; }
            if (nbg > 0) { cbg_r = sbg_r / nbg; cbg_g = sbg_g / nbg; cbg_b = sbg_b / nbg; }
            else         { cbg_r = mean_r >> 5; cbg_g = mean_g >> 5; cbg_b = mean_b >> 5; }

            uint32_t next_mask = 0;
            for (int i = 0; i < 32; i++) {
                int dr0 = wr[i] - cfg_r, dg0 = wg[i] - cfg_g, db0 = wb[i] - cfg_b;
                int dr1 = wr[i] - cbg_r, dg1 = wg[i] - cbg_g, db1 = wb[i] - cbg_b;
                int d0 = 2 * dr0 * dr0 + 4 * dg0 * dg0 + db0 * db0;
                int d1 = 2 * dr1 * dr1 + 4 * dg1 * dg1 + db1 * db1;
                if (d0 <= d1) next_mask |= (1u << i);
            }
            mask = next_mask;
        }
        {
            int sfg_r = 0, sfg_g = 0, sfg_b = 0, nfg = 0;
            int sbg_r = 0, sbg_g = 0, sbg_b = 0, nbg = 0;
            for (int i = 0; i < 32; i++) {
                if (mask & (1u << i)) { sfg_r += wr[i]; sfg_g += wg[i]; sfg_b += wb[i]; nfg++; }
                else                  { sbg_r += wr[i]; sbg_g += wg[i]; sbg_b += wb[i]; nbg++; }
            }
            if (nfg > 0) { cfg_r = sfg_r / nfg; cfg_g = sfg_g / nfg; cfg_b = sfg_b / nfg; }
            else         { cfg_r = mean_r >> 5; cfg_g = mean_g >> 5; cfg_b = mean_b >> 5; }
            if (nbg > 0) { cbg_r = sbg_r / nbg; cbg_g = sbg_g / nbg; cbg_b = sbg_b / nbg; }
            else         { cbg_r = mean_r >> 5; cbg_g = mean_g >> 5; cbg_b = mean_b >> 5; }
        }

        uint8_t fg332 = rgb_to_332(cfg_r, cfg_g, cfg_b);
        uint8_t bg332 = rgb_to_332(cbg_r, cbg_g, cbg_b);
        refine_endpoints_332(wr, wg, wb, 32, &fg332, &bg332);

        int qfg_r = PAL_R[fg332], qfg_g = PAL_G[fg332], qfg_b = PAL_B[fg332];
        int qbg_r = PAL_R[bg332], qbg_g = PAL_G[bg332], qbg_b = PAL_B[bg332];

        uint8_t pat[4] = { 0, 0, 0, 0 };
        uint8_t *rec = recon_r + bx * 96;
        const uint8_t *rem = enc->remote_rgb1[by] + bx * 96;
        int32_t err_keep = 0, err_new = 0;
        int64_t mse_k = 0, mse_n = 0;

        for (int i = 0; i < 32; i++) {
            int bit = 0;
            if (fg332 != bg332) {
                int dr0 = wr[i] - qfg_r, dg0 = wg[i] - qfg_g, db0 = wb[i] - qfg_b;
                int dr1 = wr[i] - qbg_r, dg1 = wg[i] - qbg_g, db1 = wb[i] - qbg_b;
                int d0 = 2 * dr0 * dr0 + 4 * dg0 * dg0 + db0 * db0;
                int d1 = 2 * dr1 * dr1 + 4 * dg1 * dg1 + db1 * db1;
                bit = (d0 <= d1) ? 1 : 0;
            }
            if (bit) pat[i >> 3] |= (uint8_t)(0x80u >> (i & 7));

            int rr = bit ? qfg_r : qbg_r;
            int rg = bit ? qfg_g : qbg_g;
            int rb = bit ? qfg_b : qbg_b;
            rec[i * 3 + 0] = (uint8_t)rr;
            rec[i * 3 + 1] = (uint8_t)rg;
            rec[i * 3 + 2] = (uint8_t)rb;

            int nr = sr[i] - rr, ng = sg[i] - rg, nb = sb[i] - rb;
            err_new += 2 * nr * nr + 4 * ng * ng + nb * nb;
            mse_n += (int64_t)(nr * nr + ng * ng + nb * nb);

            if (gain_r) {
                int kr = sr[i] - (int)rem[i * 3 + 0];
                int kg = sg[i] - (int)rem[i * 3 + 1];
                int kb = sb[i] - (int)rem[i * 3 + 2];
                err_keep += 2 * kr * kr + 4 * kg * kg + kb * kb;
                mse_k += (int64_t)(kr * kr + kg * kg + kb * kb);
            }
        }

        if ((pat[0] | pat[1] | pat[2] | pat[3]) == 0u) {
            fg332 = bg332;
        } else if ((pat[0] & pat[1] & pat[2] & pat[3]) == 0xFFu) {
            bg332 = fg332;
            pat[0] = pat[1] = pat[2] = pat[3] = 0;
        }

        row_werr += (int64_t)err_new;
        fg_r[bx] = fg332;
        bg_r[bx] = bg332;
        p0_r[bx] = pat[0];
        p1_r[bx] = pat[1];
        p2_r[bx] = pat[2];
        p3_r[bx] = pat[3];
        if (msen_r) msen_r[bx] = mse_n;
        if (gain_r) {
            gain_r[bx] = err_keep - err_new;
            msek_r[bx] = mse_k;
            chg_r[bx] = (
                fg332  != enc->remote_fg[by][bx] ||
                bg332  != enc->remote_bg[by][bx] ||
                pat[0] != enc->remote_p0[by][bx] ||
                pat[1] != enc->remote_p1[by][bx] ||
                pat[2] != enc->remote_p2[by][bx] ||
                pat[3] != enc->remote_p3[by][bx]
            ) ? 1 : 0;
        }
    }
    if (out_row_werr) *out_row_werr = row_werr;
}

/* Per-row phase-aligned CRT error of Mode 0 row `by` against 224x144 source */
static int64_t eval_mode0_row_on_224(
    int by,
    const uint8_t *src224,
    const uint8_t recon_row0[BLOCKS_X * 16 * 3]
) {
    static const uint8_t K0[7] = { 0, 0, 1, 2, 3, 4, 5 };
    static const uint8_t K1[7] = { 0, 1, 2, 3, 4, 5, 5 };
    static const uint8_t W0[7] = { 6, 1, 2, 3, 4, 5, 6 };
    static const uint8_t W1[7] = { 0, 5, 4, 3, 2, 1, 0 };
    int64_t werr = 0;
    for (int dy = 0; dy < 4; dy++) {
        const uint8_t *srow = src224 + (by * 4 + dy) * SRC_W * 3;
        for (int g = 0; g < 32; g++) {
            int base_sx = g * 6;
            const uint8_t *sp = srow + g * 7 * 3;
            for (int x = 0; x < 7; x++) {
                int sx0 = base_sx + K0[x];
                int sx1 = base_sx + K1[x];
                const uint8_t *rp0 = recon_row0 + ((sx0 >> 2) * 16 + dy * 4 + (sx0 & 3)) * 3;
                const uint8_t *rp1 = recon_row0 + ((sx1 >> 2) * 16 + dy * 4 + (sx1 & 3)) * 3;
                int rr = (rp0[0] * W0[x] + rp1[0] * W1[x] + 3) / 6;
                int rg = (rp0[1] * W0[x] + rp1[1] * W1[x] + 3) / 6;
                int rb = (rp0[2] * W0[x] + rp1[2] * W1[x] + 3) / 6;
                int dr = (int)sp[x * 3 + 0] - rr;
                int dg = (int)sp[x * 3 + 1] - rg;
                int db = (int)sp[x * 3 + 2] - rb;
                werr += (int64_t)(2 * dr * dr + 4 * dg * dg + db * db);
            }
        }
    }
    return werr;
}

/* Apply integer block-pan (dx, dy) to server's remote FB (exact mirror of AVR fb_apply_pan!) */
static void apply_pan_remote(CccEncoder *enc, int dx, int dy) {
    if (dx == 0 && dy == 0) return;

    uint8_t new_rm[BLOCKS_Y];
    memcpy(new_rm, enc->row_mode, sizeof(new_rm));

    uint8_t tmp_fg[BLOCKS_Y][BLOCKS_X];
    uint8_t tmp_bg[BLOCKS_Y][BLOCKS_X];
    uint8_t tmp_p0[BLOCKS_Y][BLOCKS_X];
    uint8_t tmp_p1[BLOCKS_Y][BLOCKS_X];
    uint8_t tmp_p2[BLOCKS_Y][HIRES_BLOCKS_X];
    uint8_t tmp_p3[BLOCKS_Y][HIRES_BLOCKS_X];
    uint8_t tmp_rgb0[BLOCKS_Y][BLOCKS_X * 16 * 3];
    uint8_t tmp_rgb1[BLOCKS_Y][HIRES_BLOCKS_X * 32 * 3];
    float   tmp_age[BLOCKS_Y][BLOCKS_X];

    memcpy(tmp_fg, enc->remote_fg, sizeof(tmp_fg));
    memcpy(tmp_bg, enc->remote_bg, sizeof(tmp_bg));
    memcpy(tmp_p0, enc->remote_p0, sizeof(tmp_p0));
    memcpy(tmp_p1, enc->remote_p1, sizeof(tmp_p1));
    memcpy(tmp_p2, enc->remote_p2, sizeof(tmp_p2));
    memcpy(tmp_p3, enc->remote_p3, sizeof(tmp_p3));
    memcpy(tmp_rgb0, enc->remote_rgb0, sizeof(tmp_rgb0));
    memcpy(tmp_rgb1, enc->remote_rgb1, sizeof(tmp_rgb1));
    memcpy(tmp_age, enc->block_age, sizeof(tmp_age));

    for (int dst_y = 0; dst_y < BLOCKS_Y; dst_y++) {
        int src_y = dst_y - dy;
        if (src_y < 0 || src_y >= BLOCKS_Y) continue;
        uint8_t m = enc->row_mode[src_y];
        new_rm[dst_y] = m;
        int rw = m ? HIRES_BLOCKS_X : BLOCKS_X;
        for (int dst_x = 0; dst_x < rw; dst_x++) {
            int src_x = dst_x - dx;
            if (src_x < 0 || src_x >= rw) continue;
            tmp_fg[dst_y][dst_x] = enc->remote_fg[src_y][src_x];
            tmp_bg[dst_y][dst_x] = enc->remote_bg[src_y][src_x];
            tmp_p0[dst_y][dst_x] = enc->remote_p0[src_y][src_x];
            tmp_p1[dst_y][dst_x] = enc->remote_p1[src_y][src_x];
            tmp_age[dst_y][dst_x] = enc->block_age[src_y][src_x];
            if (!m) {
                memcpy(tmp_rgb0[dst_y] + dst_x * 48, enc->remote_rgb0[src_y] + src_x * 48, 48);
            } else {
                tmp_p2[dst_y][dst_x] = enc->remote_p2[src_y][src_x];
                tmp_p3[dst_y][dst_x] = enc->remote_p3[src_y][src_x];
                memcpy(tmp_rgb1[dst_y] + dst_x * 96, enc->remote_rgb1[src_y] + src_x * 96, 96);
            }
        }
    }

    memcpy(enc->row_mode, new_rm, sizeof(new_rm));
    memcpy(enc->remote_fg, tmp_fg, sizeof(tmp_fg));
    memcpy(enc->remote_bg, tmp_bg, sizeof(tmp_bg));
    memcpy(enc->remote_p0, tmp_p0, sizeof(tmp_p0));
    memcpy(enc->remote_p1, tmp_p1, sizeof(tmp_p1));
    memcpy(enc->remote_p2, tmp_p2, sizeof(tmp_p2));
    memcpy(enc->remote_p3, tmp_p3, sizeof(tmp_p3));
    memcpy(enc->remote_rgb0, tmp_rgb0, sizeof(tmp_rgb0));
    memcpy(enc->remote_rgb1, tmp_rgb1, sizeof(tmp_rgb1));
    memcpy(enc->block_age, tmp_age, sizeof(tmp_age));
}

/* Fast coarse block-pan search (dx, dy in -2..+2). Returns 1 if pan cuts SAD by >= 32%. */
static int estimate_global_pan(
    const CccEncoder *enc,
    const uint8_t *frame192,
    const uint8_t *frame224,
    int *out_dx,
    int *out_dy
) {
    /* Allow horizontal pan dx != 0 only if all 36 rows share one mode (exact grid match!) */
    int uniform_mode = enc->row_mode[0];
    int all_same = 1;
    for (int by = 1; by < BLOCKS_Y; by++) {
        if (enc->row_mode[by] != uniform_mode) { all_same = 0; break; }
    }

    int min_dx = all_same ? -2 : 0;
    int max_dx = all_same ?  2 : 0;
    int64_t zero_sad = 0;
    int64_t best_sad = INT64_MAX;
    int best_dx = 0, best_dy = 0;

    for (int dy = -2; dy <= 2; dy++) {
        for (int dx = min_dx; dx <= max_dx; dx++) {
            int64_t sad = 0;
            int cnt = 0;
            for (int by = 2; by < BLOCKS_Y - 2; by += 2) {
                int sy = by - dy;
                if (sy < 0 || sy >= BLOCKS_Y) continue;
                uint8_t m = enc->row_mode[sy];
                if (!m) {
                    const uint8_t *srow = frame192 + (by * 4 + 1) * VIDEO_W * 3;
                    for (int bx = 2; bx < BLOCKS_X - 2; bx += 2) {
                        int sx = bx - dx;
                        if (sx < 0 || sx >= BLOCKS_X) continue;
                        const uint8_t *sp = srow + (bx * 4 + 1) * 3;
                        const uint8_t *rp = enc->remote_rgb0[sy] + (sx * 16 + 5) * 3;
                        sad += abs((int)sp[0] - (int)rp[0])
                             + abs((int)sp[1] - (int)rp[1])
                             + abs((int)sp[2] - (int)rp[2]);
                        cnt++;
                    }
                } else {
                    const uint8_t *srow = frame224 + (by * 4 + 1) * HIRES_W * 3;
                    for (int bx = 2; bx < HIRES_BLOCKS_X - 2; bx += 1) {
                        int sx = bx - dx;
                        if (sx < 0 || sx >= HIRES_BLOCKS_X) continue;
                        const uint8_t *sp = srow + (bx * 8 + 3) * 3;
                        const uint8_t *rp = enc->remote_rgb1[sy] + (sx * 32 + 11) * 3;
                        sad += abs((int)sp[0] - (int)rp[0])
                             + abs((int)sp[1] - (int)rp[1])
                             + abs((int)sp[2] - (int)rp[2]);
                        cnt++;
                    }
                }
            }
            if (cnt <= 0) continue;
            int64_t norm = sad / cnt;
            if (dx == 0 && dy == 0) zero_sad = norm;
            else if (norm < best_sad) {
                best_sad = norm;
                best_dx = dx;
                best_dy = dy;
            }
        }
    }

    if (zero_sad > 18 && best_sad * 100 <= zero_sad * 68) {
        *out_dx = best_dx;
        *out_dy = best_dy;
        return 1;
    }
    *out_dx = 0;
    *out_dy = 0;
    return 0;
}

/* Estimate compact delta byte cost of one block (solid=2, color-only=3, pat-only=3/5, full=4/6) */
static inline int block_compact_kind(
    const CccEncoder *enc, int by, int bx, uint8_t hires,
    uint8_t fg, uint8_t bg, uint8_t p0, uint8_t p1, uint8_t p2, uint8_t p3
) {
    if (fg == bg) return 1; /* SOLID (1 B col + shared op) */
    if (!hires) {
        if (p0 == enc->remote_p0[by][bx] && p1 == enc->remote_p1[by][bx]) return 2; /* COLOR-ONLY */
        if (fg == enc->remote_fg[by][bx] && bg == enc->remote_bg[by][bx]) return 3; /* PAT-ONLY */
        return 4; /* FULL 4 B */
    } else {
        if (p0 == enc->remote_p0[by][bx] && p1 == enc->remote_p1[by][bx] &&
            p2 == enc->remote_p2[by][bx] && p3 == enc->remote_p3[by][bx]) return 2; /* COLOR-ONLY */
        if (fg == enc->remote_fg[by][bx] && bg == enc->remote_bg[by][bx]) return 3; /* PAT-ONLY */
        return 4; /* FULL 6 B */
    }
}

/* Advance raster cursor & emit optimal row-jump / 1-byte skip opcodes */
static int emit_cursor_move(
    uint8_t *out, int off,
    const uint8_t row_mode[BLOCKS_Y],
    int *cur_by, int *cur_bx,
    int dst_by, int dst_bx
) {
    if (*cur_by == dst_by && *cur_bx == dst_bx) return off;

    /* Compute linear block distance across possibly mixed-width rows */
    int lin_skip = 0;
    if (*cur_by == dst_by) {
        lin_skip = dst_bx - *cur_bx;
    } else {
        int rw = row_mode[*cur_by] ? HIRES_BLOCKS_X : BLOCKS_X;
        lin_skip = rw - *cur_bx;
        for (int r = *cur_by + 1; r < dst_by; r++) {
            lin_skip += row_mode[r] ? HIRES_BLOCKS_X : BLOCKS_X;
        }
        lin_skip += dst_bx;
    }

    int skip_cost = (lin_skip + 127) / 128;
    int jump_cost = 1 + (dst_bx > 0 ? 1 : 0);

    if (*cur_by != dst_by && jump_cost <= skip_cost) {
        out[off++] = (uint8_t)(0xC0u + (uint8_t)dst_by);
        if (dst_bx > 0) {
            out[off++] = (uint8_t)(dst_bx - 1);
        }
    } else {
        while (lin_skip > 0) {
            int step = (lin_skip > 128) ? 128 : lin_skip;
            out[off++] = (uint8_t)(step - 1);
            lin_skip -= step;
        }
    }
    *cur_by = dst_by;
    *cur_bx = dst_bx;
    return off;
}

static inline void advance_cursor_one(const uint8_t row_mode[BLOCKS_Y], int *by, int *bx) {
    int rw = row_mode[*by] ? HIRES_BLOCKS_X : BLOCKS_X;
    (*bx)++;
    if (*bx >= rw) {
        *bx = 0;
        (*by)++;
    }
}

/*
 * Encode one (144, 224, 3) RGB24 frame into out_buf (caller supplies >= 7,200 bytes).
 */
int ccc_encode_frame(
    CccEncoder *enc,
    const uint8_t *frame_224_rgb24,
    int force_keyframe,
    uint8_t *out_buf,
    CccFrameResult *out_res
) {
    uint8_t frame192[VIDEO_W * VIDEO_H * 3];

    uint8_t fg0[BLOCKS_Y][BLOCKS_X], bg0[BLOCKS_Y][BLOCKS_X];
    uint8_t hi0[BLOCKS_Y][BLOCKS_X], lo0[BLOCKS_Y][BLOCKS_X];
    uint8_t recon0[BLOCKS_Y][BLOCKS_X * 16 * 3];
    int32_t gain0[BLOCKS_Y][BLOCKS_X];
    int64_t msek0[BLOCKS_Y][BLOCKS_X], msen0[BLOCKS_Y][BLOCKS_X];
    uint8_t chg0[BLOCKS_Y][BLOCKS_X];

    uint8_t fg1[BLOCKS_Y][HIRES_BLOCKS_X], bg1[BLOCKS_Y][HIRES_BLOCKS_X];
    uint8_t p0_1[BLOCKS_Y][HIRES_BLOCKS_X], p1_1[BLOCKS_Y][HIRES_BLOCKS_X];
    uint8_t p2_1[BLOCKS_Y][HIRES_BLOCKS_X], p3_1[BLOCKS_Y][HIRES_BLOCKS_X];
    uint8_t recon1[BLOCKS_Y][HIRES_BLOCKS_X * 32 * 3];
    int32_t gain1[BLOCKS_Y][HIRES_BLOCKS_X];
    int64_t msek1[BLOCKS_Y][HIRES_BLOCKS_X], msen1[BLOCKS_Y][HIRES_BLOCKS_X];
    uint8_t chg1[BLOCKS_Y][HIRES_BLOCKS_X];
    int64_t werr_m1_row[BLOCKS_Y];

    enc->bucket += enc->target_vbytes;
    if (enc->bucket > enc->bucket_capacity) enc->bucket = enc->bucket_capacity;

    int is_kf = force_keyframe || !enc->has_reference ||
                (enc->keyframe_interval > 0 && (enc->frame_idx % enc->keyframe_interval) == 0);

    int vtype = VTYPE_SKIP;
    int vbytes = 0;
    int dirty_count = 0;
    int64_t total_mse = 0;
    int64_t mse_pixels = 0;
    int did_192 = 0;
    uint8_t did_m0_row[BLOCKS_Y], did_m1_row[BLOCKS_Y];
    memset(did_m0_row, 0, sizeof(did_m0_row));
    memset(did_m1_row, 0, sizeof(did_m1_row));

    if (!is_kf) {
        /* 1. Check whether any row uses Mode 0 -> downsample 224->192 once if needed */
        int any_m0 = 0;
        for (int by = 0; by < BLOCKS_Y; by++) {
            if (!enc->row_mode[by]) { any_m0 = 1; break; }
        }
        if (any_m0) {
            downsample_224_to_192(frame_224_rgb24, frame192);
            did_192 = 1;
        }

        /* 2. Check global integer block-pan FIRST if frame changed significantly */
        int pan_dx = 0, pan_dy = 0;
        int has_pan = estimate_global_pan(enc, frame192, frame_224_rgb24, &pan_dx, &pan_dy);
        if (has_pan) {
            apply_pan_remote(enc, pan_dx, pan_dy);
        }

        /* 3. Quantize each row in its current active mode */
        for (int by = 0; by < BLOCKS_Y; by++) {
            if (!enc->row_mode[by]) {
                quantize_row_mode0(enc, by, frame192, fg0[by], bg0[by], hi0[by], lo0[by],
                                   recon0[by], gain0[by], msek0[by], msen0[by], chg0[by]);
                did_m0_row[by] = 1;
            } else {
                quantize_row_mode1(enc, by, frame_224_rgb24, fg1[by], bg1[by],
                                   p0_1[by], p1_1[by], p2_1[by], p3_1[by],
                                   recon1[by], gain1[by], msek1[by], msen1[by], chg1[by],
                                   &werr_m1_row[by]);
                did_m1_row[by] = 1;
            }
        }

        /* 4. Adaptive temporal hysteresis + aging + center/edge saliency scoring */
        float bucket_ratio = enc->bucket / enc->bucket_capacity;
        float thresh = enc->hysteresis_threshold;
        if (bucket_ratio < 0.20f) {
            thresh *= (1.0f + (0.20f - bucket_ratio) * 5.0f);
        } else if (bucket_ratio > 0.70f) {
            thresh *= 0.65f;
        }

        BlockCand cands[NUM_BLOCKS];
        int ncands = 0;
        int total_blocks_screen = 0;
        int est_all_bytes = 2;

        for (int by = 0; by < BLOCKS_Y; by++) {
            uint8_t hires = enc->row_mode[by];
            int rw = hires ? HIRES_BLOCKS_X : BLOCKS_X;
            total_blocks_screen += rw;
            float row_thresh = hires ? (thresh * 1.9f) : thresh;
            int center_y = (by >= 5 && by <= 30);

            for (int bx = 0; bx < rw; bx++) {
                uint8_t chg = hires ? chg1[by][bx] : chg0[by][bx];
                int32_t g   = hires ? gain1[by][bx] : gain0[by][bx];
                if (!chg || g <= 0) {
                    enc->block_age[by][bx] = 0.0f;
                    continue;
                }
                float eff_gain = (float)g + enc->block_age[by][bx];
                if (eff_gain <= row_thresh) continue;

                /* Center + high-contrast edge saliency boost */
                float sal = 1.0f;
                if (center_y && bx * 5 >= rw && bx * 5 <= rw * 4) sal *= 1.25f;
                uint8_t fgc = hires ? fg1[by][bx] : fg0[by][bx];
                uint8_t bgc = hires ? bg1[by][bx] : bg0[by][bx];
                int contrast = abs((int)PAL_LUMA[fgc] - (int)PAL_LUMA[bgc]);
                if (contrast > 60) sal *= 1.20f;

                int kind = hires
                    ? block_compact_kind(enc, by, bx, 1, fgc, bgc, p0_1[by][bx], p1_1[by][bx], p2_1[by][bx], p3_1[by][bx])
                    : block_compact_kind(enc, by, bx, 0, fgc, bgc, hi0[by][bx], lo0[by][bx], 0, 0);
                int bcost = (kind == 1) ? 2 : (kind == 2) ? 3 : (kind == 3) ? (hires ? 5 : 3) : (hires ? 6 : 4);

                cands[ncands].by = by;
                cands[ncands].bx = bx;
                cands[ncands].priority = (eff_gain * sal) / (float)bcost; /* Rate-distortion gain/byte! */
                cands[ncands].cost = bcost;
                ncands++;
                est_all_bytes += bcost + 1;
            }
        }

        /* 5. Scene cut detection vs rolling VFR (30 / 15 / 10 FPS) vs VBV reservoir! */
        if (!has_pan && ncands * 100 > total_blocks_screen * 62 &&
            enc->frames_since_kf >= 15 && enc->bucket > 1200.0f) {
            is_kf = 1; /* Hard scene cut -> re-evaluate per-row Mode 0 vs Mode 1! */
        } else {
            /* Compute available byte budget for this tick from VBV reservoir.
             * Cap single-field delta to <=1050 B / <=150 blocks so ATmega644 Field 1
             * ALWAYS finishes well inside 1 VBLANK (exact 100.0% 30.027 Hz speed!). */
            float tick_budget;
            if (enc->bucket > 6500.0f) {
                tick_budget = 1050.0f;
            } else if (enc->bucket > 0.0f) {
                tick_budget = enc->target_vbytes + enc->bucket * 0.35f;
            } else {
                tick_budget = enc->target_vbytes * 0.50f;
            }
            if (tick_budget > 1050.0f) tick_budget = 1050.0f;
            if (tick_budget < 140.0f)  tick_budget = 140.0f;

            /* Rolling VFR cadence: if heavy full-screen motion would exceed budget by >2.1x,
             * skip this tick (15 FPS or 10 FPS) to bank bytes for a 2x-3x sharper coherent update! */
            int do_vfr_skip = 0;
            if (!has_pan && ncands > 120) {
                if ((float)est_all_bytes > tick_budget * 2.15f && enc->consecutive_skips == 0 && enc->bucket < 2200.0f) {
                    do_vfr_skip = 1;
                } else if ((float)est_all_bytes > tick_budget * 3.4f && enc->consecutive_skips == 1 && enc->bucket < 400.0f) {
                    do_vfr_skip = 1;
                }
            }

            if (do_vfr_skip) {
                vtype = VTYPE_SKIP;
                vbytes = 0;
                dirty_count = 0;
                enc->consecutive_skips++;
                /* Age all skipped dirty blocks so they get priority next tick */
                for (int i = 0; i < ncands; i++) {
                    int by = cands[i].by, bx = cands[i].bx;
                    int32_t g = enc->row_mode[by] ? gain1[by][bx] : gain0[by][bx];
                    float na = enc->block_age[by][bx] + (float)g * 0.35f;
                    float cap = thresh * 8.0f;
                    enc->block_age[by][bx] = (na > cap) ? cap : na;
                }
                for (int by = 0; by < BLOCKS_Y; by++) {
                    if (!enc->row_mode[by]) {
                        mse_pixels += VIDEO_W * 4 * 3;
                        for (int bx = 0; bx < BLOCKS_X; bx++) total_mse += msek0[by][bx];
                    } else {
                        mse_pixels += HIRES_W * 4 * 3;
                        for (int bx = 0; bx < HIRES_BLOCKS_X; bx++) total_mse += msek1[by][bx];
                    }
                }
            } else {
                enc->consecutive_skips = 0;
                uint8_t sel[BLOCKS_Y][BLOCKS_X];
                memset(sel, 0, sizeof(sel));

                /* Select highest gain/byte blocks fitting tick_budget (and <=130 blocks so Field 1
                 * ALWAYS finishes cleanly inside 1 VBLANK -> exact 100.0% real-time playback!) */
                int max_vbytes = (int)tick_budget;
                int max_blks = has_pan ? 96 : 130;
                if (est_all_bytes <= max_vbytes && ncands <= max_blks) {
                    for (int i = 0; i < ncands; i++) {
                        sel[cands[i].by][cands[i].bx] = 1;
                        dirty_count++;
                    }
                } else {
                    qsort(cands, (size_t)ncands, sizeof(BlockCand), cmp_cand_desc);
                    int used_b = has_pan ? 4 : 2;
                    for (int i = 0; i < ncands && dirty_count < max_blks; i++) {
                        int c = cands[i].cost + 1;
                        if (used_b + c > max_vbytes && dirty_count >= 16) continue;
                        sel[cands[i].by][cands[i].bx] = 1;
                        used_b += c;
                        dirty_count++;
                    }
                    /* Accumulate age on dirty blocks that were NOT selected this tick */
                    for (int i = 0; i < ncands; i++) {
                        int by = cands[i].by, bx = cands[i].bx;
                        if (!sel[by][bx]) {
                            int32_t g = enc->row_mode[by] ? gain1[by][bx] : gain0[by][bx];
                            float na = enc->block_age[by][bx] + (float)g * 0.45f;
                            float cap = thresh * 8.0f;
                            enc->block_age[by][bx] = (na > cap) ? cap : na;
                        }
                    }
                }

                if (dirty_count == 0 && !has_pan) {
                    vtype = VTYPE_SKIP;
                    vbytes = 0;
                } else {
                    /* Emit VTYPE_DELTA_COMPACT stream in raster order! */
                    vtype = VTYPE_DELTA_COMPACT;
                    int off = 0;
                    uint8_t dflags = has_pan ? DELTA_FLAG_PAN : 0u;
                    out_buf[off++] = dflags;
                    if (has_pan) {
                        uint8_t pan_xy = (uint8_t)((((uint8_t)pan_dy) << 4) | (((uint8_t)pan_dx) & 0x0Fu));
                        out_buf[off++] = pan_xy;
                    }

                    int cur_by = 0, cur_bx = 0;
                    for (int by = 0; by < BLOCKS_Y; by++) {
                        uint8_t hires = enc->row_mode[by];
                        int rw = hires ? HIRES_BLOCKS_X : BLOCKS_X;
                        int bx = 0;
                        while (bx < rw) {
                            if (!sel[by][bx]) { bx++; continue; }

                            off = emit_cursor_move(out_buf, off, enc->row_mode, &cur_by, &cur_bx, by, bx);

                            uint8_t fg = hires ? fg1[by][bx] : fg0[by][bx];
                            uint8_t bg = hires ? bg1[by][bx] : bg0[by][bx];
                            uint8_t p0 = hires ? p0_1[by][bx] : hi0[by][bx];
                            uint8_t p1 = hires ? p1_1[by][bx] : lo0[by][bx];
                            uint8_t p2 = hires ? p2_1[by][bx] : 0;
                            uint8_t p3 = hires ? p3_1[by][bx] : 0;

                            int kind = block_compact_kind(enc, by, bx, hires, fg, bg, p0, p1, p2, p3);

                            if (kind == 1) {
                                /* SOLID RUN (1..32 consecutive solid blocks of the SAME color in 2 bytes!) */
                                int run = 1;
                                while (run < 32 && bx + run < rw && sel[by][bx + run]) {
                                    uint8_t nf = hires ? fg1[by][bx + run] : fg0[by][bx + run];
                                    uint8_t nb = hires ? bg1[by][bx + run] : bg0[by][bx + run];
                                    if (nf != fg || nb != fg) break;
                                    run++;
                                }
                                out_buf[off++] = (uint8_t)(0x80u + (uint8_t)(run - 1));
                                out_buf[off++] = fg;
                                for (int k = 0; k < run; k++) {
                                    int x = bx + k;
                                    enc->remote_fg[by][x] = fg;
                                    enc->remote_bg[by][x] = fg;
                                    enc->remote_p0[by][x] = 0;
                                    enc->remote_p1[by][x] = 0;
                                    enc->block_age[by][x] = 0.0f;
                                    if (!hires) {
                                        memcpy(enc->remote_rgb0[by] + x * 48, recon0[by] + x * 48, 48);
                                    } else {
                                        enc->remote_p2[by][x] = 0;
                                        enc->remote_p3[by][x] = 0;
                                        memcpy(enc->remote_rgb1[by] + x * 96, recon1[by] + x * 96, 96);
                                    }
                                    advance_cursor_one(enc->row_mode, &cur_by, &cur_bx);
                                }
                                bx += run;
                            } else if (kind == 2) {
                                /* COLOR-ONLY (3 bytes: 0xA0, fg, bg) */
                                out_buf[off++] = 0xA0u;
                                out_buf[off++] = fg;
                                out_buf[off++] = bg;
                                enc->remote_fg[by][bx] = fg;
                                enc->remote_bg[by][bx] = bg;
                                enc->block_age[by][bx] = 0.0f;
                                if (!hires) memcpy(enc->remote_rgb0[by] + bx * 48, recon0[by] + bx * 48, 48);
                                else        memcpy(enc->remote_rgb1[by] + bx * 96, recon1[by] + bx * 96, 96);
                                advance_cursor_one(enc->row_mode, &cur_by, &cur_bx);
                                bx++;
                            } else if (kind == 3) {
                                /* PATTERN-ONLY (3 B Mode 0 / 5 B Mode 1) */
                                out_buf[off++] = 0xA1u;
                                out_buf[off++] = p0;
                                out_buf[off++] = p1;
                                enc->remote_p0[by][bx] = p0;
                                enc->remote_p1[by][bx] = p1;
                                enc->block_age[by][bx] = 0.0f;
                                if (!hires) {
                                    memcpy(enc->remote_rgb0[by] + bx * 48, recon0[by] + bx * 48, 48);
                                } else {
                                    out_buf[off++] = p2;
                                    out_buf[off++] = p3;
                                    enc->remote_p2[by][bx] = p2;
                                    enc->remote_p3[by][bx] = p3;
                                    memcpy(enc->remote_rgb1[by] + bx * 96, recon1[by] + bx * 96, 96);
                                }
                                advance_cursor_one(enc->row_mode, &cur_by, &cur_bx);
                                bx++;
                            } else {
                                /* FULL RUN (1..30 consecutive full blocks with 1 shared header byte!) */
                                int run = 1;
                                while (run < 30 && bx + run < rw && sel[by][bx + run]) {
                                    int x = bx + run;
                                    uint8_t nf = hires ? fg1[by][x] : fg0[by][x];
                                    uint8_t nb = hires ? bg1[by][x] : bg0[by][x];
                                    uint8_t np0 = hires ? p0_1[by][x] : hi0[by][x];
                                    uint8_t np1 = hires ? p1_1[by][x] : lo0[by][x];
                                    uint8_t np2 = hires ? p2_1[by][x] : 0;
                                    uint8_t np3 = hires ? p3_1[by][x] : 0;
                                    int nk = block_compact_kind(enc, by, x, hires, nf, nb, np0, np1, np2, np3);
                                    if (nk != 4) break;
                                    run++;
                                }
                                out_buf[off++] = (uint8_t)(0xA2u + (uint8_t)(run - 1));
                                for (int k = 0; k < run; k++) {
                                    int x = bx + k;
                                    uint8_t xf = hires ? fg1[by][x] : fg0[by][x];
                                    uint8_t xb = hires ? bg1[by][x] : bg0[by][x];
                                    uint8_t xp0 = hires ? p0_1[by][x] : hi0[by][x];
                                    uint8_t xp1 = hires ? p1_1[by][x] : lo0[by][x];
                                    out_buf[off++] = xf;
                                    out_buf[off++] = xb;
                                    out_buf[off++] = xp0;
                                    out_buf[off++] = xp1;
                                    enc->remote_fg[by][x] = xf;
                                    enc->remote_bg[by][x] = xb;
                                    enc->remote_p0[by][x] = xp0;
                                    enc->remote_p1[by][x] = xp1;
                                    enc->block_age[by][x] = 0.0f;
                                    if (!hires) {
                                        memcpy(enc->remote_rgb0[by] + x * 48, recon0[by] + x * 48, 48);
                                    } else {
                                        uint8_t xp2 = p2_1[by][x], xp3 = p3_1[by][x];
                                        out_buf[off++] = xp2;
                                        out_buf[off++] = xp3;
                                        enc->remote_p2[by][x] = xp2;
                                        enc->remote_p3[by][x] = xp3;
                                        memcpy(enc->remote_rgb1[by] + x * 96, recon1[by] + x * 96, 96);
                                    }
                                    advance_cursor_one(enc->row_mode, &cur_by, &cur_bx);
                                }
                                bx += run;
                            }
                        }
                    }
                    vbytes = off;
                }

                for (int by = 0; by < BLOCKS_Y; by++) {
                    if (!enc->row_mode[by]) {
                        mse_pixels += VIDEO_W * 4 * 3;
                        for (int bx = 0; bx < BLOCKS_X; bx++) {
                            total_mse += sel[by][bx] ? msen0[by][bx] : msek0[by][bx];
                        }
                    } else {
                        mse_pixels += HIRES_W * 4 * 3;
                        for (int bx = 0; bx < HIRES_BLOCKS_X; bx++) {
                            total_mse += sel[by][bx] ? msen1[by][bx] : msek1[by][bx];
                        }
                    }
                }
            }
        }
    }

    if (is_kf) {
        /* Per-row Mode 0 (192x144 4x4) vs Mode 1 (224x144 8x4) optimal keyframe! */
        enc->consecutive_skips = 0;
        enc->frames_since_kf = 0;
        memset(enc->block_age, 0, sizeof(enc->block_age));

        if (!did_192 && enc->mode_override != 1) {
            downsample_224_to_192(frame_224_rgb24, frame192);
            did_192 = 1;
        }

        for (int by = 0; by < BLOCKS_Y; by++) {
            if (enc->mode_override == 0) {
                if (!did_m0_row[by]) {
                    quantize_row_mode0(enc, by, frame192, fg0[by], bg0[by], hi0[by], lo0[by],
                                       recon0[by], NULL, NULL, msen0[by], NULL);
                }
                enc->row_mode[by] = 0;
            } else if (enc->mode_override == 1) {
                if (!did_m1_row[by]) {
                    quantize_row_mode1(enc, by, frame_224_rgb24, fg1[by], bg1[by],
                                       p0_1[by], p1_1[by], p2_1[by], p3_1[by],
                                       recon1[by], NULL, NULL, msen1[by], NULL, &werr_m1_row[by]);
                }
                enc->row_mode[by] = 1;
            } else {
                if (!did_m0_row[by]) {
                    quantize_row_mode0(enc, by, frame192, fg0[by], bg0[by], hi0[by], lo0[by],
                                       recon0[by], NULL, NULL, msen0[by], NULL);
                }
                if (!did_m1_row[by]) {
                    quantize_row_mode1(enc, by, frame_224_rgb24, fg1[by], bg1[by],
                                       p0_1[by], p1_1[by], p2_1[by], p3_1[by],
                                       recon1[by], NULL, NULL, msen1[by], NULL, &werr_m1_row[by]);
                }
                int64_t w0 = eval_mode0_row_on_224(by, frame_224_rgb24, recon0[by]);
                /* Pick Mode 1 (224x144 8x4) on every row where it beats Mode 0 by >= 2% CRT error! */
                enc->row_mode[by] = (werr_m1_row[by] * 100 <= w0 * 98) ? 1 : 0;
            }
        }

        enc->has_reference = 1;
        vtype = VTYPE_KEYFRAME;
        total_mse = 0;
        mse_pixels = 0;
        dirty_count = 0;

        /* Pack 5-byte row_mode_mask + 36 rows (168 B Mode 1 / 192 B Mode 0) */
        pack_row_mode_mask(enc->row_mode, out_buf);
        int off = ROW_MODE_MASK_BYTES;
        for (int by = 0; by < BLOCKS_Y; by++) {
            if (!enc->row_mode[by]) {
                pack_row_mode0(out_buf + off, fg0[by], bg0[by], hi0[by], lo0[by]);
                off += ROW_BYTES;
                memcpy(enc->remote_fg[by], fg0[by], BLOCKS_X);
                memcpy(enc->remote_bg[by], bg0[by], BLOCKS_X);
                memcpy(enc->remote_p0[by], hi0[by], BLOCKS_X);
                memcpy(enc->remote_p1[by], lo0[by], BLOCKS_X);
                memcpy(enc->remote_rgb0[by], recon0[by], sizeof(recon0[by]));
                for (int bx = 0; bx < BLOCKS_X; bx++) total_mse += msen0[by][bx];
                mse_pixels += VIDEO_W * 4 * 3;
                dirty_count += BLOCKS_X;
            } else {
                pack_row_mode1(out_buf + off, fg1[by], bg1[by], p0_1[by], p1_1[by], p2_1[by], p3_1[by]);
                off += HIRES_ROW_BYTES;
                memcpy(enc->remote_fg[by], fg1[by], HIRES_BLOCKS_X);
                memcpy(enc->remote_bg[by], bg1[by], HIRES_BLOCKS_X);
                memcpy(enc->remote_p0[by], p0_1[by], HIRES_BLOCKS_X);
                memcpy(enc->remote_p1[by], p1_1[by], HIRES_BLOCKS_X);
                memcpy(enc->remote_p2[by], p2_1[by], HIRES_BLOCKS_X);
                memcpy(enc->remote_p3[by], p3_1[by], HIRES_BLOCKS_X);
                memcpy(enc->remote_rgb1[by], recon1[by], sizeof(recon1[by]));
                for (int bx = 0; bx < HIRES_BLOCKS_X; bx++) total_mse += msen1[by][bx];
                mse_pixels += HIRES_W * 4 * 3;
                dirty_count += HIRES_BLOCKS_X;
            }
        }
        vbytes = off;
    }

    enc->bucket -= (float)vbytes;
    if (enc->bucket < -enc->bucket_capacity * 0.4f) {
        enc->bucket = -enc->bucket_capacity * 0.4f;
    }
    enc->frame_idx++;
    if (!is_kf) enc->frames_since_kf++;

    int hires_rows = 0;
    for (int by = 0; by < BLOCKS_Y; by++) hires_rows += enc->row_mode[by];

    double mse = (mse_pixels > 0) ? ((double)total_mse / (double)mse_pixels) : 0.0;
    float psnr = (mse <= 1e-9) ? 99.0f : (float)(10.0 * log10((255.0 * 255.0) / mse));

    if (out_res) {
        out_res->vtype = vtype;
        out_res->dirty_blocks = dirty_count;
        out_res->video_bytes = vbytes;
        out_res->psnr_db = psnr;
        out_res->bucket_bytes = enc->bucket;
        /* mode_hires: bit0 = majority hires, bit1 = FLAG_ROW_MODES (always 1 on v2 keyframes!) */
        out_res->mode_hires = ((hires_rows * 2 >= BLOCKS_Y) ? 1 : 0) | (is_kf ? 2 : 0);
    }
    return vbytes;
}

/* ==================== 4-bit IMA-ADPCM Encoder ==================== */

typedef struct {
    int32_t predictor;
    int32_t index;
} AdpcmEncoder;

AdpcmEncoder *adpcm_create(void) {
    return (AdpcmEncoder *)calloc(1, sizeof(AdpcmEncoder));
}

void adpcm_destroy(AdpcmEncoder *enc) {
    free(enc);
}

void adpcm_reset(AdpcmEncoder *enc, int32_t predictor, int32_t index) {
    enc->predictor = predictor;
    if (index < 0) index = 0;
    else if (index > 88) index = 88;
    enc->index = index;
}

static inline uint8_t adpcm_encode_sample(int16_t sample, int32_t *pred_io, int32_t *idx_io) {
    int32_t pred = *pred_io;
    int32_t idx = *idx_io;
    int32_t step = IMA_STEP_TABLE[idx];
    int32_t diff = (int32_t)sample - pred;
    uint8_t nibble = 0;
    if (diff < 0) {
        nibble = 8;
        diff = -diff;
    }
    int32_t vpdiff = step >> 3;
    if (diff >= step) {
        nibble |= 4;
        diff -= step;
        vpdiff += step;
    }
    int32_t step_h = step >> 1;
    if (diff >= step_h) {
        nibble |= 2;
        diff -= step_h;
        vpdiff += step_h;
    }
    int32_t step_q = step >> 2;
    if (diff >= step_q) {
        nibble |= 1;
        vpdiff += step_q;
    }
    if (nibble & 8) {
        pred -= vpdiff;
        if (pred < -32768) pred = -32768;
    } else {
        pred += vpdiff;
        if (pred > 32767) pred = 32767;
    }
    idx += IMA_INDEX_TABLE[nibble];
    if (idx < 0) idx = 0;
    else if (idx > 88) idx = 88;
    *pred_io = pred;
    *idx_io = idx;
    return nibble;
}

int adpcm_encode_chunk(
    AdpcmEncoder *enc,
    const int16_t *samples,
    int n_samples,
    int include_sync,
    uint8_t *out_buf
) {
    int off = 0;
    if (include_sync) {
        int16_t p16 = (int16_t)enc->predictor;
        out_buf[0] = (uint8_t)(p16 & 0xFF);
        out_buf[1] = (uint8_t)((p16 >> 8) & 0xFF);
        out_buf[2] = (uint8_t)enc->index;
        off = 3;
    }
    int32_t pred = enc->predictor;
    int32_t idx = enc->index;
    for (int i = 0; i < n_samples; i += 2) {
        int16_t s0 = samples[i];
        int16_t s1 = (i + 1 < n_samples) ? samples[i + 1] : s0;
        uint8_t n0 = adpcm_encode_sample(s0, &pred, &idx);
        uint8_t n1 = adpcm_encode_sample(s1, &pred, &idx);
        out_buf[off++] = (uint8_t)(n0 | (n1 << 4));
    }
    enc->predictor = pred;
    enc->index = idx;
    return off;
}
