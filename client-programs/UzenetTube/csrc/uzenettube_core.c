/*
 * uzenettube_core.c - Fast C99 4x4 Color Cell Compression (CCC) delta encoder
 *                     and 4-bit IMA-ADPCM encoder for UzenetTube.
 *
 * Wire-compatible with uzenettube/ccc.py, uzenettube/adpcm.py, and uzenettube/protocol.py.
 */

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define VIDEO_W 160
#define VIDEO_H 144
#define BLOCKS_X 40
#define BLOCKS_Y 36
#define NUM_BLOCKS 1440
#define MASK_BYTES 180
#define KEYFRAME_BYTES 5760
#define ROW_BYTES 160

#define VTYPE_SKIP       0
#define VTYPE_KEYFRAME   1
#define VTYPE_DELTA_MASK 2
#define VTYPE_DELTA_LIST 3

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

typedef struct {
    float target_vbytes;
    float dither_strength;
    float hysteresis_threshold;
    float bucket_capacity;
    float bucket;
    int keyframe_interval;
    int frame_idx;
    int has_reference;

    /* Precomputed per-pixel Bayer offsets in RGB24 units */
    int16_t bayer_r[16];
    int16_t bayer_g[16];
    int16_t bayer_b[16];

    /* Remote Uzebox framebuffer state */
    uint8_t remote_fg[NUM_BLOCKS];
    uint8_t remote_bg[NUM_BLOCKS];
    uint8_t remote_hi[NUM_BLOCKS];
    uint8_t remote_lo[NUM_BLOCKS];
    uint8_t remote_rgb[NUM_BLOCKS * 16 * 3];
} CccEncoder;

typedef struct {
    int vtype;
    int dirty_blocks;
    int video_bytes;
    float psnr_db;
    float bucket_bytes;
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

/* Pack 22 block-rows x 160 B: [fg0,bg0,...,fg39,bg39, pat_hi[0..39], pat_lo[0..39]]
 * Matches ATmega644 SPI-RAM framebuffer layout directly (zero repacking on AVR!). */
static void pack_keyframe_rows(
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
    enc->bucket = enc->bucket_capacity * 0.5f;
}

void ccc_set_target_vbytes(CccEncoder *enc, float target_vbytes) {
    if (!enc) return;
    enc->target_vbytes = target_vbytes;
    if (enc->bucket > enc->bucket_capacity) {
        enc->bucket = enc->bucket_capacity;
    }
}

/*
 * Encode one (72, 128, 3) RGB24 frame into out_buf (caller supplies >= 2304 bytes).
 */
int ccc_encode_frame(
    CccEncoder *enc,
    const uint8_t *frame_rgb24,
    int force_keyframe,
    uint8_t *out_buf,
    CccFrameResult *out_res
) {
    uint8_t fg_arr[NUM_BLOCKS];
    uint8_t bg_arr[NUM_BLOCKS];
    uint8_t hi_arr[NUM_BLOCKS];
    uint8_t lo_arr[NUM_BLOCKS];
    uint8_t recon_rgb[NUM_BLOCKS * 16 * 3];

    int32_t gain_arr[NUM_BLOCKS];
    int64_t mse_keep_block[NUM_BLOCKS];
    int64_t mse_new_block[NUM_BLOCKS];
    uint8_t changed_arr[NUM_BLOCKS];

    const int16_t *br = enc->bayer_r;
    const int16_t *bg_off = enc->bayer_g;
    const int16_t *bb = enc->bayer_b;

    /* 1. Quantize all 576 4x4 blocks */
    for (int by = 0; by < BLOCKS_Y; by++) {
        for (int bx = 0; bx < BLOCKS_X; bx++) {
            int bidx = by * BLOCKS_X + bx;
            int sr[16], sg[16], sb[16];
            int wr[16], wg[16], wb[16];
            int luma[16];
            int luma_sum = 0;
            int mean_r = 0, mean_g = 0, mean_b = 0;

            int p = 0;
            for (int dy = 0; dy < 4; dy++) {
                const uint8_t *row_ptr = frame_rgb24 + ((by * 4 + dy) * VIDEO_W + bx * 4) * 3;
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

                    /* Approximate 0.299R + 0.587G + 0.114B scaled by 256 */
                    int ly = 77 * dr + 150 * dg + 29 * db;
                    luma[p] = ly;
                    luma_sum += ly;
                    p++;
                }
            }

            uint16_t mask = 0;
            for (int i = 0; i < 16; i++) {
                if (luma[i] * 16 >= luma_sum) {
                    mask |= (uint16_t)(1u << i);
                }
            }

            /* 2 iterations of 2-means refinement */
            int cfg_r = mean_r >> 4, cfg_g = mean_g >> 4, cfg_b = mean_b >> 4;
            int cbg_r = cfg_r, cbg_g = cfg_g, cbg_b = cfg_b;

            for (int iter = 0; iter < 2; iter++) {
                int sfg_r = 0, sfg_g = 0, sfg_b = 0, nfg = 0;
                int sbg_r = 0, sbg_g = 0, sbg_b = 0, nbg = 0;
                for (int i = 0; i < 16; i++) {
                    if (mask & (1u << i)) {
                        sfg_r += wr[i]; sfg_g += wg[i]; sfg_b += wb[i]; nfg++;
                    } else {
                        sbg_r += wr[i]; sbg_g += wg[i]; sbg_b += wb[i]; nbg++;
                    }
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

            /* Final cluster means -> quantize to RGB332 */
            {
                int sfg_r = 0, sfg_g = 0, sfg_b = 0, nfg = 0;
                int sbg_r = 0, sbg_g = 0, sbg_b = 0, nbg = 0;
                for (int i = 0; i < 16; i++) {
                    if (mask & (1u << i)) {
                        sfg_r += wr[i]; sfg_g += wg[i]; sfg_b += wb[i]; nfg++;
                    } else {
                        sbg_r += wr[i]; sbg_g += wg[i]; sbg_b += wb[i]; nbg++;
                    }
                }
                if (nfg > 0) { cfg_r = sfg_r / nfg; cfg_g = sfg_g / nfg; cfg_b = sfg_b / nfg; }
                else         { cfg_r = mean_r >> 4; cfg_g = mean_g >> 4; cfg_b = mean_b >> 4; }
                if (nbg > 0) { cbg_r = sbg_r / nbg; cbg_g = sbg_g / nbg; cbg_b = sbg_b / nbg; }
                else         { cbg_r = mean_r >> 4; cbg_g = mean_g >> 4; cbg_b = mean_b >> 4; }
            }

            uint8_t fg332 = rgb_to_332(cfg_r, cfg_g, cfg_b);
            uint8_t bg332 = rgb_to_332(cbg_r, cbg_g, cbg_b);
            int qfg_r = PAL_R[fg332], qfg_g = PAL_G[fg332], qfg_b = PAL_B[fg332];
            int qbg_r = PAL_R[bg332], qbg_g = PAL_G[bg332], qbg_b = PAL_B[bg332];

            uint8_t pat_hi = 0, pat_lo = 0;
            uint8_t *rec = recon_rgb + bidx * 48;
            const uint8_t *rem = enc->remote_rgb + bidx * 48;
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
                    else if (i < 8)  pat_hi |= (uint8_t)(0x01u << (i - 4));
                    else if (i < 12) pat_lo |= (uint8_t)(0x80u >> (i - 8));
                    else             pat_lo |= (uint8_t)(0x01u << (i - 12));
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

                int kr = sr[i] - (int)rem[i * 3 + 0];
                int kg = sg[i] - (int)rem[i * 3 + 1];
                int kb = sb[i] - (int)rem[i * 3 + 2];
                err_keep += 2 * kr * kr + 4 * kg * kg + kb * kb;
                mse_k += (int64_t)(kr * kr + kg * kg + kb * kb);
            }

            uint8_t diff332 = (uint8_t)(fg332 ^ bg332);
            fg_arr[bidx] = diff332;
            bg_arr[bidx] = bg332;
            hi_arr[bidx] = pat_hi;
            lo_arr[bidx] = pat_lo;
            gain_arr[bidx] = err_keep - err_new;
            mse_keep_block[bidx] = mse_k;
            mse_new_block[bidx] = mse_n;
            changed_arr[bidx] = (
                diff332 != enc->remote_fg[bidx] ||
                bg332 != enc->remote_bg[bidx] ||
                pat_hi != enc->remote_hi[bidx] ||
                pat_lo != enc->remote_lo[bidx]
            ) ? 1 : 0;
        }
    }

    /* 2. Replenish VBR bucket */
    enc->bucket += enc->target_vbytes;
    if (enc->bucket > enc->bucket_capacity) enc->bucket = enc->bucket_capacity;

    int is_kf = force_keyframe || !enc->has_reference ||
                (enc->keyframe_interval > 0 && (enc->frame_idx % enc->keyframe_interval) == 0);

    int vtype = VTYPE_SKIP;
    int vbytes = 0;
    int dirty_count = 0;
    int64_t total_mse = 0;

    if (is_kf) {
        vtype = VTYPE_KEYFRAME;
        vbytes = KEYFRAME_BYTES;
        dirty_count = NUM_BLOCKS;
        pack_keyframe_rows(out_buf, fg_arr, bg_arr, hi_arr, lo_arr);
        memcpy(enc->remote_fg,  fg_arr, NUM_BLOCKS);
        memcpy(enc->remote_bg,  bg_arr, NUM_BLOCKS);
        memcpy(enc->remote_hi,  hi_arr, NUM_BLOCKS);
        memcpy(enc->remote_lo,  lo_arr, NUM_BLOCKS);
        memcpy(enc->remote_rgb, recon_rgb, sizeof(recon_rgb));
        enc->has_reference = 1;
        for (int i = 0; i < NUM_BLOCKS; i++) total_mse += mse_new_block[i];
    } else {
        float bucket_ratio = enc->bucket / enc->bucket_capacity;
        float thresh = enc->hysteresis_threshold;
        if (bucket_ratio < 0.25f) {
            thresh *= (1.0f + (0.25f - bucket_ratio) * 6.0f);
        } else if (bucket_ratio > 0.75f) {
            thresh *= 0.6f;
        }
        int32_t ithresh = (int32_t)thresh;

        BlockCand cands[NUM_BLOCKS];
        int ncands = 0;
        for (int i = 0; i < NUM_BLOCKS; i++) {
            if (changed_arr[i] && gain_arr[i] > ithresh) {
                cands[ncands].idx = i;
                cands[ncands].gain = gain_arr[i];
                ncands++;
            }
        }

        int max_bytes;
        if (enc->bucket > 6400.0f) {
            max_bytes = KEYFRAME_BYTES;
        } else if (enc->bucket > 0.0f) {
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
        if (max_blocks > NUM_BLOCKS) max_blocks = NUM_BLOCKS;
        /* Cap single-tick delta frames to 450 blocks so AVR SPI RAM writes always fit inside
         * 1 VBLANK (never slipping audio phase); true full-screen scene cuts (>900 blocks) still
         * promote to a 2-field split VTYPE_KEYFRAME when bucket allows! */
        int allow_scene_kf = (ncands > 900 && max_bytes >= KEYFRAME_BYTES);
        if (!allow_scene_kf && max_blocks > 450) {
            max_blocks = 450;
        }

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
        } else if (allow_scene_kf || dirty_count > (NUM_BLOCKS - 50)) {
            vtype = VTYPE_KEYFRAME;
            vbytes = KEYFRAME_BYTES;
            dirty_count = NUM_BLOCKS;
            pack_keyframe_rows(out_buf, fg_arr, bg_arr, hi_arr, lo_arr);
            memcpy(enc->remote_fg,  fg_arr, NUM_BLOCKS);
            memcpy(enc->remote_bg,  bg_arr, NUM_BLOCKS);
            memcpy(enc->remote_hi,  hi_arr, NUM_BLOCKS);
            memcpy(enc->remote_lo,  lo_arr, NUM_BLOCKS);
            memcpy(enc->remote_rgb, recon_rgb, sizeof(recon_rgb));
            memset(is_dirty, 1, sizeof(is_dirty));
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
                out_buf[off + 2] = fg_arr[idx];
                out_buf[off + 3] = bg_arr[idx];
                out_buf[off + 4] = hi_arr[idx];
                out_buf[off + 5] = lo_arr[idx];
                off += 6;
                enc->remote_fg[idx] = fg_arr[idx];
                enc->remote_bg[idx] = bg_arr[idx];
                enc->remote_hi[idx] = hi_arr[idx];
                enc->remote_lo[idx] = lo_arr[idx];
                memcpy(enc->remote_rgb + idx * 48, recon_rgb + idx * 48, 48);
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
                out_buf[off + 0] = fg_arr[idx];
                out_buf[off + 1] = bg_arr[idx];
                out_buf[off + 2] = hi_arr[idx];
                out_buf[off + 3] = lo_arr[idx];
                off += 4;
                enc->remote_fg[idx] = fg_arr[idx];
                enc->remote_bg[idx] = bg_arr[idx];
                enc->remote_hi[idx] = hi_arr[idx];
                enc->remote_lo[idx] = lo_arr[idx];
                memcpy(enc->remote_rgb + idx * 48, recon_rgb + idx * 48, 48);
            }
            vbytes = off;
        }

        for (int i = 0; i < NUM_BLOCKS; i++) {
            total_mse += is_dirty[i] ? mse_new_block[i] : mse_keep_block[i];
        }
    }

    enc->bucket -= (float)vbytes;
    if (enc->bucket < -enc->bucket_capacity * 0.5f) {
        enc->bucket = -enc->bucket_capacity * 0.5f;
    }
    enc->frame_idx++;

    double mse = (double)total_mse / (double)(VIDEO_W * VIDEO_H * 3);
    float psnr = (mse <= 1e-9) ? 99.0f : (float)(10.0 * log10((255.0 * 255.0) / mse));

    if (out_res) {
        out_res->vtype = vtype;
        out_res->dirty_blocks = dirty_count;
        out_res->video_bytes = vbytes;
        out_res->psnr_db = psnr;
        out_res->bucket_bytes = enc->bucket;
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
