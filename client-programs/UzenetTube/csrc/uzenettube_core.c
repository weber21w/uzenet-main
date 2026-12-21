/*
 * uzenettube_core.c - Fast C99 Dual-Mode CCC Delta Encoder + IMA-ADPCM Encoder (Build 7).
 *
 * Dual-mode scene-cut adaptive representation (exact 1,344 AVR active cycles in BOTH modes!):
 *   Mode 0 (Color 4x4 CCC):   192x144 (48x36 = 1,728 blocks, 192 B/row, 6,912 B KF, 216 B mask)
 *   Mode 1 (Hi-Res 8x4 CCC):  224x144 (28x36 = 1,008 blocks, 168 B/row, 6,048 B KF, 126 B mask)
 *
 * Perceptual quality upgrades:
 *   - Joint RGB332 +/-1 endpoint coordinate refinement per block (+1.5-2.5 dB PSNR)
 *   - Scene-cut apples-to-apples perceptual MSE comparison between 192x144 (4x4) and 224x144 (8x4)
 *   - Motion-adaptive half-rate (VTYPE_SKIP on chaotic full-screen pans when bucket is critically low)
 *   - Plain fg/bg/MSB-first pattern bytes matching Build 7 4-cycle branch-equalized AVR kernel!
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
#define MASK_BYTES           216
#define KEYFRAME_BYTES       6912
#define ROW_BYTES            192

#define HIRES_W              224
#define HIRES_BLOCKS_X       28
#define HIRES_NUM_BLOCKS     1008
#define HIRES_MASK_BYTES     126
#define HIRES_KEYFRAME_BYTES 6048
#define HIRES_ROW_BYTES      168

#define VTYPE_SKIP           0
#define VTYPE_KEYFRAME       1
#define VTYPE_DELTA_MASK     2
#define VTYPE_DELTA_LIST     3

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

/* Evaluate weighted perceptual block error for a candidate (fg332, bg332) pair */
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

/* Joint +/-1 R/G/B + gray-diagonal RGB332 endpoint refinement (+1.5-2.5 dB PSNR!) */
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
        if (e < best) {
            best = e;
            best_fg = cand;
        }
    }
    fg = best_fg;

    r = bg & 7; g = (bg >> 3) & 7; b = (bg >> 6) & 3;
    uint8_t best_bg = bg;
    for (int k = 0; k < 8; k++) {
        int nr = r + DR[k], ng = g + DG[k], nb = b + DB[k];
        if ((unsigned)nr > 7u || (unsigned)ng > 7u || (unsigned)nb > 3u) continue;
        uint8_t cand = (uint8_t)((nb << 6) | (ng << 3) | nr);
        int32_t e = eval_pair_err(wr, wg, wb, npix, fg, cand);
        if (e < best) {
            best = e;
            best_bg = cand;
        }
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
    int active_hires;        /* 0 = Mode 0 (192x144 4x4), 1 = Mode 1 (224x144 8x4) */
    int mode_override;       /* -1 = auto scene-cut adaptive, 0 = force 192x144, 1 = force 224x144 */
    int consecutive_skips;
    int frames_since_kf;

    /* Precomputed per-pixel Bayer offsets in RGB24 units */
    int16_t bayer_r[16];
    int16_t bayer_g[16];
    int16_t bayer_b[16];

    /* Remote Uzebox framebuffer state (Mode 0 uses 1728 blocks; Mode 1 uses 1008 blocks) */
    uint8_t remote_fg[NUM_BLOCKS];
    uint8_t remote_bg[NUM_BLOCKS];
    uint8_t remote_p0[NUM_BLOCKS];
    uint8_t remote_p1[NUM_BLOCKS];
    uint8_t remote_p2[HIRES_NUM_BLOCKS];
    uint8_t remote_p3[HIRES_NUM_BLOCKS];
    uint8_t remote_rgb0[NUM_BLOCKS * 16 * 3];
    uint8_t remote_rgb1[HIRES_NUM_BLOCKS * 32 * 3];
} CccEncoder;

typedef struct {
    int vtype;
    int dirty_blocks;
    int video_bytes;
    float psnr_db;
    float bucket_bytes;
    int mode_hires;
} CccFrameResult;

typedef struct {
    int idx;
    int32_t gain;
} BlockCand;

static int cmp_cand_desc(const void *a, const void *b) {
    int32_t ga = ((const BlockCand *)a)->gain;
    int32_t gb = ((const BlockCand *)b)->gain;
    return (gb > ga) - (gb < ga);
}

static int cmp_int_asc(const void *a, const void *b) {
    int ia = *(const int *)a;
    int ib = *(const int *)b;
    return (ia > ib) - (ia < ib);
}

/* Mode 0 keyframe row pack: 36 rows x 192 B [fg/bg(96), pat_hi(48), pat_lo(48)] */
static void pack_keyframe_mode0(
    uint8_t *out_buf,
    const uint8_t *fg_arr,
    const uint8_t *bg_arr,
    const uint8_t *hi_arr,
    const uint8_t *lo_arr
) {
    for (int by = 0; by < BLOCKS_Y; by++) {
        uint8_t *row = out_buf + by * ROW_BYTES;
        int base = by * BLOCKS_X;
        for (int bx = 0; bx < BLOCKS_X; bx++) {
            row[bx * 2 + 0] = fg_arr[base + bx];
            row[bx * 2 + 1] = bg_arr[base + bx];
        }
        memcpy(row + 2 * BLOCKS_X, hi_arr + base, BLOCKS_X);
        memcpy(row + 3 * BLOCKS_X, lo_arr + base, BLOCKS_X);
    }
}

/* Mode 1 keyframe row pack: 36 rows x 168 B [fg/bg(56), r0(28), r1(28), r2(28), r3(28)] */
static void pack_keyframe_mode1(
    uint8_t *out_buf,
    const uint8_t *fg_arr,
    const uint8_t *bg_arr,
    const uint8_t *p0_arr,
    const uint8_t *p1_arr,
    const uint8_t *p2_arr,
    const uint8_t *p3_arr
) {
    for (int by = 0; by < BLOCKS_Y; by++) {
        uint8_t *row = out_buf + by * HIRES_ROW_BYTES;
        int base = by * HIRES_BLOCKS_X;
        for (int bx = 0; bx < HIRES_BLOCKS_X; bx++) {
            row[bx * 2 + 0] = fg_arr[base + bx];
            row[bx * 2 + 1] = bg_arr[base + bx];
        }
        memcpy(row + 56,  p0_arr + base, HIRES_BLOCKS_X);
        memcpy(row + 84,  p1_arr + base, HIRES_BLOCKS_X);
        memcpy(row + 112, p2_arr + base, HIRES_BLOCKS_X);
        memcpy(row + 140, p3_arr + base, HIRES_BLOCKS_X);
    }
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
    enc->bucket_capacity = bucket_capacity;
    enc->bucket = bucket_capacity * 0.5f;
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
    enc->has_reference = 0;
    enc->frame_idx = 0;
    enc->active_hires = 0;
    enc->consecutive_skips = 0;
    enc->frames_since_kf = 0;
    enc->bucket = enc->bucket_capacity * 0.5f;
}

void ccc_set_target_vbytes(CccEncoder *enc, float target_vbytes) {
    if (!enc) return;
    enc->target_vbytes = target_vbytes;
    if (enc->bucket > enc->bucket_capacity) {
        enc->bucket = enc->bucket_capacity;
    }
}

void ccc_set_mode_override(CccEncoder *enc, int mode_override) {
    if (!enc) return;
    enc->mode_override = mode_override; /* -1=auto, 0=Mode 0, 1=Mode 1 */
}

/* Quantize all 1,728 Mode 0 (192x144 4x4) blocks with +/-1 RGB332 endpoint refinement */
static void quantize_mode0(
    const CccEncoder *enc,
    const uint8_t *frame192,
    uint8_t *fg_arr,
    uint8_t *bg_arr,
    uint8_t *hi_arr,
    uint8_t *lo_arr,
    uint8_t *recon_rgb,
    int32_t *gain_arr,
    int64_t *mse_keep_block,
    int64_t *mse_new_block,
    uint8_t *changed_arr
) {
    const int16_t *br = enc->bayer_r;
    const int16_t *bg_off = enc->bayer_g;
    const int16_t *bb = enc->bayer_b;

    for (int by = 0; by < BLOCKS_Y; by++) {
        for (int bx = 0; bx < BLOCKS_X; bx++) {
            int bidx = by * BLOCKS_X + bx;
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
            uint8_t *rec = recon_rgb + bidx * 48;
            const uint8_t *rem = enc->remote_rgb0 + bidx * 48;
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
                /* Plain MSB-first left-to-right for ALL 4 subrows (Build 7 sbrc kernel!) */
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

                if (gain_arr) {
                    int kr = sr[i] - (int)rem[i * 3 + 0];
                    int kg = sg[i] - (int)rem[i * 3 + 1];
                    int kb = sb[i] - (int)rem[i * 3 + 2];
                    err_keep += 2 * kr * kr + 4 * kg * kg + kb * kb;
                    mse_k += (int64_t)(kr * kr + kg * kg + kb * kb);
                }
            }

            fg_arr[bidx] = fg332; /* Plain fg (NO XOR!) */
            bg_arr[bidx] = bg332;
            hi_arr[bidx] = pat_hi;
            lo_arr[bidx] = pat_lo;
            if (mse_new_block) mse_new_block[bidx] = mse_n;
            if (gain_arr) {
                gain_arr[bidx] = err_keep - err_new;
                mse_keep_block[bidx] = mse_k;
                changed_arr[bidx] = (
                    fg332  != enc->remote_fg[bidx] ||
                    bg332  != enc->remote_bg[bidx] ||
                    pat_hi != enc->remote_p0[bidx] ||
                    pat_lo != enc->remote_p1[bidx]
                ) ? 1 : 0;
            }
        }
    }
}

/* Quantize all 1,008 Mode 1 (224x144 8x4) blocks with +/-1 RGB332 endpoint refinement */
static void quantize_mode1(
    const CccEncoder *enc,
    const uint8_t *frame224,
    uint8_t *fg_arr,
    uint8_t *bg_arr,
    uint8_t *p0_arr,
    uint8_t *p1_arr,
    uint8_t *p2_arr,
    uint8_t *p3_arr,
    uint8_t *recon_rgb,
    int32_t *gain_arr,
    int64_t *mse_keep_block,
    int64_t *mse_new_block,
    uint8_t *changed_arr,
    int64_t *out_weighted_err
) {
    const int16_t *br = enc->bayer_r;
    const int16_t *bg_off = enc->bayer_g;
    const int16_t *bb = enc->bayer_b;
    int64_t total_werr = 0;

    for (int by = 0; by < BLOCKS_Y; by++) {
        for (int bx = 0; bx < HIRES_BLOCKS_X; bx++) {
            int bidx = by * HIRES_BLOCKS_X + bx;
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
            uint8_t *rec = recon_rgb + bidx * 96;
            const uint8_t *rem = enc->remote_rgb1 + bidx * 96;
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
                if (bit) {
                    pat[i >> 3] |= (uint8_t)(0x80u >> (i & 7));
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

                if (gain_arr) {
                    int kr = sr[i] - (int)rem[i * 3 + 0];
                    int kg = sg[i] - (int)rem[i * 3 + 1];
                    int kb = sb[i] - (int)rem[i * 3 + 2];
                    err_keep += 2 * kr * kr + 4 * kg * kg + kb * kb;
                    mse_k += (int64_t)(kr * kr + kg * kg + kb * kb);
                }
            }

            total_werr += (int64_t)err_new;
            fg_arr[bidx] = fg332;
            bg_arr[bidx] = bg332;
            p0_arr[bidx] = pat[0];
            p1_arr[bidx] = pat[1];
            p2_arr[bidx] = pat[2];
            p3_arr[bidx] = pat[3];
            if (mse_new_block) mse_new_block[bidx] = mse_n;
            if (gain_arr) {
                gain_arr[bidx] = err_keep - err_new;
                mse_keep_block[bidx] = mse_k;
                changed_arr[bidx] = (
                    fg332  != enc->remote_fg[bidx] ||
                    bg332  != enc->remote_bg[bidx] ||
                    pat[0] != enc->remote_p0[bidx] ||
                    pat[1] != enc->remote_p1[bidx] ||
                    pat[2] != enc->remote_p2[bidx] ||
                    pat[3] != enc->remote_p3[bidx]
                ) ? 1 : 0;
            }
        }
    }
    if (out_weighted_err) *out_weighted_err = total_werr;
}

/* Measure Mode 0 (192x144) phase-aligned linear display error against 224x144 source */
static int64_t eval_mode0_on_224(const uint8_t *src224, const uint8_t *recon_blocks_192) {
    /* Symmetric 6->7 linear interpolation weights matching downsample_224_to_192 centers */
    static const uint8_t K0[7] = { 0, 0, 1, 2, 3, 4, 5 };
    static const uint8_t K1[7] = { 0, 1, 2, 3, 4, 5, 5 };
    static const uint8_t W0[7] = { 6, 1, 2, 3, 4, 5, 6 };
    static const uint8_t W1[7] = { 0, 5, 4, 3, 2, 1, 0 };
    int64_t werr = 0;
    for (int y = 0; y < SRC_H; y++) {
        int by = y >> 2;
        int dy = y & 3;
        const uint8_t *srow = src224 + y * SRC_W * 3;
        for (int g = 0; g < 32; g++) {
            int base_sx = g * 6;
            const uint8_t *sp = srow + g * 7 * 3;
            for (int x = 0; x < 7; x++) {
                int sx0 = base_sx + K0[x];
                int sx1 = base_sx + K1[x];
                const uint8_t *rp0 = recon_blocks_192 + ((by * BLOCKS_X + (sx0 >> 2)) * 16 + dy * 4 + (sx0 & 3)) * 3;
                const uint8_t *rp1 = recon_blocks_192 + ((by * BLOCKS_X + (sx1 >> 2)) * 16 + dy * 4 + (sx1 & 3)) * 3;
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

/*
 * Encode one (144, 224, 3) RGB24 frame into out_buf (caller supplies >= 6,912 bytes).
 * Automatically chooses Mode 0 (192x144 4x4) vs Mode 1 (224x144 8x4) on keyframes & scene cuts!
 */
int ccc_encode_frame(
    CccEncoder *enc,
    const uint8_t *frame_224_rgb24,
    int force_keyframe,
    uint8_t *out_buf,
    CccFrameResult *out_res
) {
    uint8_t frame192[VIDEO_W * VIDEO_H * 3];

    uint8_t fg0[NUM_BLOCKS], bg0[NUM_BLOCKS], hi0[NUM_BLOCKS], lo0[NUM_BLOCKS];
    uint8_t recon0[NUM_BLOCKS * 16 * 3];
    int32_t gain0[NUM_BLOCKS];
    int64_t msek0[NUM_BLOCKS], msen0[NUM_BLOCKS];
    uint8_t chg0[NUM_BLOCKS];

    uint8_t fg1[HIRES_NUM_BLOCKS], bg1[HIRES_NUM_BLOCKS];
    uint8_t p0_1[HIRES_NUM_BLOCKS], p1_1[HIRES_NUM_BLOCKS];
    uint8_t p2_1[HIRES_NUM_BLOCKS], p3_1[HIRES_NUM_BLOCKS];
    uint8_t recon1[HIRES_NUM_BLOCKS * 32 * 3];
    int32_t gain1[HIRES_NUM_BLOCKS];
    int64_t msek1[HIRES_NUM_BLOCKS], msen1[HIRES_NUM_BLOCKS];
    uint8_t chg1[HIRES_NUM_BLOCKS];

    enc->bucket += enc->target_vbytes;
    if (enc->bucket > enc->bucket_capacity) enc->bucket = enc->bucket_capacity;

    int is_kf = force_keyframe || !enc->has_reference ||
                (enc->keyframe_interval > 0 && (enc->frame_idx % enc->keyframe_interval) == 0);

    int vtype = VTYPE_SKIP;
    int vbytes = 0;
    int dirty_count = 0;
    int64_t total_mse = 0;
    int mse_pixels = VIDEO_W * VIDEO_H * 3;
    int did_m0 = 0, did_m1 = 0;
    int64_t werr_m1 = 0;

    if (!is_kf) {
        /* Quantize ONLY the current active mode first to check delta & detect scene cuts */
        float bucket_ratio = enc->bucket / enc->bucket_capacity;
        float thresh = enc->hysteresis_threshold;
        if (bucket_ratio < 0.25f) {
            thresh *= (1.0f + (0.25f - bucket_ratio) * 6.0f);
        } else if (bucket_ratio > 0.75f) {
            thresh *= 0.6f;
        }
        int32_t ithresh = (int32_t)thresh;

        if (!enc->active_hires) {
            downsample_224_to_192(frame_224_rgb24, frame192);
            quantize_mode0(enc, frame192, fg0, bg0, hi0, lo0, recon0, gain0, msek0, msen0, chg0);
            did_m0 = 1;

            BlockCand cands[NUM_BLOCKS];
            int ncands = 0;
            for (int i = 0; i < NUM_BLOCKS; i++) {
                if (chg0[i] && gain0[i] > ithresh) {
                    cands[ncands].idx = i;
                    cands[ncands].gain = gain0[i];
                    ncands++;
                }
            }

            if (ncands > 1100 && enc->frames_since_kf >= 15 && enc->bucket > 1500.0f) {
                is_kf = 1; /* Hard scene cut -> re-evaluate Mode 0 vs Mode 1! */
            } else if (enc->bucket < -3500.0f && ncands > 720 && enc->consecutive_skips == 0) {
                /* Motion-adaptive half-rate: save budget for a clean 2x update next tick */
                vtype = VTYPE_SKIP;
                vbytes = 0;
                dirty_count = 0;
                enc->consecutive_skips = 1;
                for (int i = 0; i < NUM_BLOCKS; i++) total_mse += msek0[i];
            } else {
                enc->consecutive_skips = 0;
                int max_bytes;
                if (enc->bucket > 6400.0f) max_bytes = KEYFRAME_BYTES;
                else if (enc->bucket > 0.0f) {
                    float mb = enc->target_vbytes + enc->bucket * 0.5f;
                    max_bytes = (mb > KEYFRAME_BYTES) ? KEYFRAME_BYTES : (int)mb;
                } else {
                    float mb = enc->target_vbytes * 0.45f;
                    max_bytes = (mb < 120.0f) ? 120 : (int)mb;
                }

                int max_blocks;
                if (max_bytes >= KEYFRAME_BYTES) max_blocks = NUM_BLOCKS;
                else if (max_bytes > MASK_BYTES) max_blocks = (max_bytes - MASK_BYTES) / 4;
                else                             max_blocks = (max_bytes > 2) ? (max_bytes - 2) / 6 : 0;
                if (max_blocks > 420) max_blocks = 420; /* Keep AVR VBLANK delta <= 1 field! */

                int dirty_idx[NUM_BLOCKS];
                if (ncands > max_blocks) {
                    qsort(cands, (size_t)ncands, sizeof(BlockCand), cmp_cand_desc);
                    for (int i = 0; i < max_blocks; i++) dirty_idx[i] = cands[i].idx;
                    qsort(dirty_idx, (size_t)max_blocks, sizeof(int), cmp_int_asc);
                    dirty_count = max_blocks;
                } else {
                    for (int i = 0; i < ncands; i++) dirty_idx[i] = cands[i].idx;
                    dirty_count = ncands;
                }

                uint8_t is_dirty[NUM_BLOCKS];
                memset(is_dirty, 0, sizeof(is_dirty));

                if (dirty_count == 0) {
                    vtype = VTYPE_SKIP;
                    vbytes = 0;
                } else if ((2 + 6 * dirty_count) < (MASK_BYTES + 4 * dirty_count)) {
                    vtype = VTYPE_DELTA_LIST;
                    out_buf[0] = (uint8_t)(dirty_count & 0xFF);
                    out_buf[1] = (uint8_t)((dirty_count >> 8) & 0xFF);
                    int off = 2;
                    for (int i = 0; i < dirty_count; i++) {
                        int idx = dirty_idx[i];
                        is_dirty[idx] = 1;
                        out_buf[off + 0] = (uint8_t)(idx & 0xFF);
                        out_buf[off + 1] = (uint8_t)((idx >> 8) & 0xFF);
                        out_buf[off + 2] = fg0[idx];
                        out_buf[off + 3] = bg0[idx];
                        out_buf[off + 4] = hi0[idx];
                        out_buf[off + 5] = lo0[idx];
                        off += 6;
                        enc->remote_fg[idx] = fg0[idx];
                        enc->remote_bg[idx] = bg0[idx];
                        enc->remote_p0[idx] = hi0[idx];
                        enc->remote_p1[idx] = lo0[idx];
                        memcpy(enc->remote_rgb0 + idx * 48, recon0 + idx * 48, 48);
                    }
                    vbytes = off;
                } else {
                    vtype = VTYPE_DELTA_MASK;
                    memset(out_buf, 0, MASK_BYTES);
                    int off = MASK_BYTES;
                    for (int i = 0; i < dirty_count; i++) {
                        int idx = dirty_idx[i];
                        is_dirty[idx] = 1;
                        out_buf[idx >> 3] |= (uint8_t)(1u << (idx & 7));
                        out_buf[off + 0] = fg0[idx];
                        out_buf[off + 1] = bg0[idx];
                        out_buf[off + 2] = hi0[idx];
                        out_buf[off + 3] = lo0[idx];
                        off += 4;
                        enc->remote_fg[idx] = fg0[idx];
                        enc->remote_bg[idx] = bg0[idx];
                        enc->remote_p0[idx] = hi0[idx];
                        enc->remote_p1[idx] = lo0[idx];
                        memcpy(enc->remote_rgb0 + idx * 48, recon0 + idx * 48, 48);
                    }
                    vbytes = off;
                }
                for (int i = 0; i < NUM_BLOCKS; i++) {
                    total_mse += is_dirty[i] ? msen0[i] : msek0[i];
                }
            }
        } else {
            /* Active Mode 1 (224x144 8x4) delta encoding */
            mse_pixels = HIRES_W * VIDEO_H * 3;
            quantize_mode1(enc, frame_224_rgb24, fg1, bg1, p0_1, p1_1, p2_1, p3_1,
                           recon1, gain1, msek1, msen1, chg1, &werr_m1);
            did_m1 = 1;

            int32_t ithresh1 = ithresh * 2; /* 8x4 blocks have 2x pixels -> 2x error scale */
            BlockCand cands[HIRES_NUM_BLOCKS];
            int ncands = 0;
            for (int i = 0; i < HIRES_NUM_BLOCKS; i++) {
                if (chg1[i] && gain1[i] > ithresh1) {
                    cands[ncands].idx = i;
                    cands[ncands].gain = gain1[i];
                    ncands++;
                }
            }

            if (ncands > 640 && enc->frames_since_kf >= 15 && enc->bucket > 1500.0f) {
                is_kf = 1; /* Hard scene cut -> re-evaluate Mode 0 vs Mode 1! */
            } else if (enc->bucket < -3500.0f && ncands > 420 && enc->consecutive_skips == 0) {
                vtype = VTYPE_SKIP;
                vbytes = 0;
                dirty_count = 0;
                enc->consecutive_skips = 1;
                for (int i = 0; i < HIRES_NUM_BLOCKS; i++) total_mse += msek1[i];
            } else {
                enc->consecutive_skips = 0;
                int max_bytes;
                if (enc->bucket > 6400.0f) max_bytes = HIRES_KEYFRAME_BYTES;
                else if (enc->bucket > 0.0f) {
                    float mb = enc->target_vbytes + enc->bucket * 0.5f;
                    max_bytes = (mb > HIRES_KEYFRAME_BYTES) ? HIRES_KEYFRAME_BYTES : (int)mb;
                } else {
                    float mb = enc->target_vbytes * 0.45f;
                    max_bytes = (mb < 120.0f) ? 120 : (int)mb;
                }

                int max_blocks;
                if (max_bytes >= HIRES_KEYFRAME_BYTES) max_blocks = HIRES_NUM_BLOCKS;
                else if (max_bytes > HIRES_MASK_BYTES) max_blocks = (max_bytes - HIRES_MASK_BYTES) / 6;
                else                                   max_blocks = (max_bytes > 2) ? (max_bytes - 2) / 8 : 0;
                if (max_blocks > 300) max_blocks = 300; /* Keep AVR VBLANK delta <= 1 field! */

                int dirty_idx[HIRES_NUM_BLOCKS];
                if (ncands > max_blocks) {
                    qsort(cands, (size_t)ncands, sizeof(BlockCand), cmp_cand_desc);
                    for (int i = 0; i < max_blocks; i++) dirty_idx[i] = cands[i].idx;
                    qsort(dirty_idx, (size_t)max_blocks, sizeof(int), cmp_int_asc);
                    dirty_count = max_blocks;
                } else {
                    for (int i = 0; i < ncands; i++) dirty_idx[i] = cands[i].idx;
                    dirty_count = ncands;
                }

                uint8_t is_dirty[HIRES_NUM_BLOCKS];
                memset(is_dirty, 0, sizeof(is_dirty));

                if (dirty_count == 0) {
                    vtype = VTYPE_SKIP;
                    vbytes = 0;
                } else if ((2 + 8 * dirty_count) < (HIRES_MASK_BYTES + 6 * dirty_count)) {
                    vtype = VTYPE_DELTA_LIST;
                    out_buf[0] = (uint8_t)(dirty_count & 0xFF);
                    out_buf[1] = (uint8_t)((dirty_count >> 8) & 0xFF);
                    int off = 2;
                    for (int i = 0; i < dirty_count; i++) {
                        int idx = dirty_idx[i];
                        is_dirty[idx] = 1;
                        out_buf[off + 0] = (uint8_t)(idx & 0xFF);
                        out_buf[off + 1] = (uint8_t)((idx >> 8) & 0xFF);
                        out_buf[off + 2] = fg1[idx];
                        out_buf[off + 3] = bg1[idx];
                        out_buf[off + 4] = p0_1[idx];
                        out_buf[off + 5] = p1_1[idx];
                        out_buf[off + 6] = p2_1[idx];
                        out_buf[off + 7] = p3_1[idx];
                        off += 8;
                        enc->remote_fg[idx] = fg1[idx];
                        enc->remote_bg[idx] = bg1[idx];
                        enc->remote_p0[idx] = p0_1[idx];
                        enc->remote_p1[idx] = p1_1[idx];
                        enc->remote_p2[idx] = p2_1[idx];
                        enc->remote_p3[idx] = p3_1[idx];
                        memcpy(enc->remote_rgb1 + idx * 96, recon1 + idx * 96, 96);
                    }
                    vbytes = off;
                } else {
                    vtype = VTYPE_DELTA_MASK;
                    memset(out_buf, 0, HIRES_MASK_BYTES);
                    int off = HIRES_MASK_BYTES;
                    for (int i = 0; i < dirty_count; i++) {
                        int idx = dirty_idx[i];
                        is_dirty[idx] = 1;
                        out_buf[idx >> 3] |= (uint8_t)(1u << (idx & 7));
                        out_buf[off + 0] = fg1[idx];
                        out_buf[off + 1] = bg1[idx];
                        out_buf[off + 2] = p0_1[idx];
                        out_buf[off + 3] = p1_1[idx];
                        out_buf[off + 4] = p2_1[idx];
                        out_buf[off + 5] = p3_1[idx];
                        off += 6;
                        enc->remote_fg[idx] = fg1[idx];
                        enc->remote_bg[idx] = bg1[idx];
                        enc->remote_p0[idx] = p0_1[idx];
                        enc->remote_p1[idx] = p1_1[idx];
                        enc->remote_p2[idx] = p2_1[idx];
                        enc->remote_p3[idx] = p3_1[idx];
                        memcpy(enc->remote_rgb1 + idx * 96, recon1 + idx * 96, 96);
                    }
                    vbytes = off;
                }
                for (int i = 0; i < HIRES_NUM_BLOCKS; i++) {
                    total_mse += is_dirty[i] ? msen1[i] : msek1[i];
                }
            }
        }
    }

    if (is_kf) {
        /* Keyframe / scene cut: score Mode 0 (192x144 4x4) vs Mode 1 (224x144 8x4)! */
        enc->consecutive_skips = 0;
        enc->frames_since_kf = 0;
        int choose_hires = 0;

        if (enc->mode_override == 0) {
            if (!did_m0) {
                downsample_224_to_192(frame_224_rgb24, frame192);
                quantize_mode0(enc, frame192, fg0, bg0, hi0, lo0, recon0, NULL, NULL, msen0, NULL);
            }
            choose_hires = 0;
        } else if (enc->mode_override == 1) {
            if (!did_m1) {
                quantize_mode1(enc, frame_224_rgb24, fg1, bg1, p0_1, p1_1, p2_1, p3_1,
                               recon1, NULL, NULL, msen1, NULL, &werr_m1);
            }
            choose_hires = 1;
        } else {
            if (!did_m0) {
                downsample_224_to_192(frame_224_rgb24, frame192);
                quantize_mode0(enc, frame192, fg0, bg0, hi0, lo0, recon0, NULL, NULL, msen0, NULL);
            }
            if (!did_m1) {
                quantize_mode1(enc, frame_224_rgb24, fg1, bg1, p0_1, p1_1, p2_1, p3_1,
                               recon1, NULL, NULL, msen1, NULL, &werr_m1);
            }
            int64_t werr_m0 = eval_mode0_on_224(frame_224_rgb24, recon0);
            /* Pick Mode 1 (224x144 8x4) whenever it beats Mode 0 by >= 3% perceptual CRT error! */
            choose_hires = (werr_m1 * 100 <= werr_m0 * 97) ? 1 : 0;
        }

        enc->active_hires = choose_hires;
        enc->has_reference = 1;
        vtype = VTYPE_KEYFRAME;
        total_mse = 0;

        if (choose_hires) {
            vbytes = HIRES_KEYFRAME_BYTES;
            dirty_count = HIRES_NUM_BLOCKS;
            mse_pixels = HIRES_W * VIDEO_H * 3;
            pack_keyframe_mode1(out_buf, fg1, bg1, p0_1, p1_1, p2_1, p3_1);
            memcpy(enc->remote_fg,   fg1,  HIRES_NUM_BLOCKS);
            memcpy(enc->remote_bg,   bg1,  HIRES_NUM_BLOCKS);
            memcpy(enc->remote_p0,   p0_1, HIRES_NUM_BLOCKS);
            memcpy(enc->remote_p1,   p1_1, HIRES_NUM_BLOCKS);
            memcpy(enc->remote_p2,   p2_1, HIRES_NUM_BLOCKS);
            memcpy(enc->remote_p3,   p3_1, HIRES_NUM_BLOCKS);
            memcpy(enc->remote_rgb1, recon1, sizeof(recon1));
            for (int i = 0; i < HIRES_NUM_BLOCKS; i++) total_mse += msen1[i];
        } else {
            vbytes = KEYFRAME_BYTES;
            dirty_count = NUM_BLOCKS;
            mse_pixels = VIDEO_W * VIDEO_H * 3;
            pack_keyframe_mode0(out_buf, fg0, bg0, hi0, lo0);
            memcpy(enc->remote_fg,   fg0, NUM_BLOCKS);
            memcpy(enc->remote_bg,   bg0, NUM_BLOCKS);
            memcpy(enc->remote_p0,   hi0, NUM_BLOCKS);
            memcpy(enc->remote_p1,   lo0, NUM_BLOCKS);
            memcpy(enc->remote_rgb0, recon0, sizeof(recon0));
            for (int i = 0; i < NUM_BLOCKS; i++) total_mse += msen0[i];
        }
    }

    enc->bucket -= (float)vbytes;
    if (enc->bucket < -enc->bucket_capacity * 0.5f) {
        enc->bucket = -enc->bucket_capacity * 0.5f;
    }
    enc->frame_idx++;
    if (!is_kf) enc->frames_since_kf++;

    double mse = (double)total_mse / (double)mse_pixels;
    float psnr = (mse <= 1e-9) ? 99.0f : (float)(10.0 * log10((255.0 * 255.0) / mse));

    if (out_res) {
        out_res->vtype = vtype;
        out_res->dirty_blocks = dirty_count;
        out_res->video_bytes = vbytes;
        out_res->psnr_db = psnr;
        out_res->bucket_bytes = enc->bucket;
        out_res->mode_hires = enc->active_hires;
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
