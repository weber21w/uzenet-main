#include <avr/pgmspace.h>
#include <string.h>
#include "gw_terrain.h"
#include "gw_coproc.h"
#include "gw_gfx.h"
#include "uos_spi.h"
#include "videoModeGW/gw_display.h"
#include "videoModeGW/videoModeGW.h"
#include "vm/gw_ai_vm_blob.h"

/* 2-row LRU cache for fast local 1-bit collision mask reads (108 B SRAM) */
static uint8_t  g_mcache_y[2];
static uint8_t  g_mcache_row[2][GW_MASK_STRIDE];
static uint8_t  g_mcache_next = 0u;

/* 27x12 procedural field (324 B <= 336 B g_gw_coproc_scratch; 16px x 20px cells!) */
#define PG_W 27u
#define PG_H 12u
#define PG_SPI_ADDR GW_PROC_ADDR /* Bank 1 0xFD20 (736 B scratch) */

/* 2x2 downsampled AI VM collision mask geometry (216x120 = 3,240 B) */
#define VM_MASK_W      216u
#define VM_MASK_H      120u
#define VM_MASK_STRIDE 27u

static uint8_t g_msk_row[GW_MASK_STRIDE];
static uint8_t g_cur_biome = GW_BIOME_MEADOW;

uint8_t gw_terrain_is_cavern(uint8_t biome) {
    return (uint8_t)(biome == GW_BIOME_MAGMA || biome == GW_BIOME_BUNKER);
}

static void mcache_invalidate(void) {
    g_mcache_y[0] = 0xFFu;
    g_mcache_y[1] = 0xFFu;
    g_mcache_next = 0u;
}

static uint8_t *mcache_get_row(uint8_t y) {
    if (g_mcache_y[0] == y) return g_mcache_row[0];
    if (g_mcache_y[1] == y) return g_mcache_row[1];
    uint8_t slot = g_mcache_next;
    g_mcache_next ^= 1u;
    g_mcache_y[slot] = y;
    UosSpiRead(1u, (uint16_t)(GW_MASK_ADDR + (uint16_t)y * GW_MASK_STRIDE),
               g_mcache_row[slot], GW_MASK_STRIDE);
    return g_mcache_row[slot];
}

uint8_t gw_terrain_is_solid(int16_t x, int16_t y) {
    if (x < 0 || x >= GW_WORLD_W || y < 0 || y >= GW_WORLD_H) return 0u;
    uint8_t *row = mcache_get_row((uint8_t)y);
    return (uint8_t)((row[(uint16_t)x >> 3] >> ((uint8_t)x & 7u)) & 1u);
}

int16_t gw_terrain_find_ground(int16_t x, int16_t start_y) {
    if (x < 0 || x >= GW_WORLD_W) return GW_WORLD_H;
    if (start_y < 0) start_y = 0;
    for (int16_t y = start_y; y < GW_WORLD_H; y++) {
        if (gw_terrain_is_solid(x, y)) return y;
    }
    return GW_WORLD_H;
}

int16_t gw_terrain_find_standable(int16_t x, int16_t min_y, int16_t max_y) {
    if (x < 14 || x >= GW_WORLD_W - 14) return GW_WORLD_H;
    if (min_y < 4) min_y = 4;
    if (max_y > (int16_t)GW_WATER_INIT_Y - 6) max_y = (int16_t)GW_WATER_INIT_Y - 6;
    uint8_t air_run = 0u;
    for (int16_t y = min_y; y <= max_y; y++) {
        if (!gw_terrain_is_solid(x, y)) {
            if (air_run < 60u) air_run++;
        } else {
            if (air_run >= 20u && gw_terrain_is_solid(x, y + 1)) {
                return y;
            }
            air_run = 0u;
        }
    }
    return GW_WORLD_H;
}

uint8_t gw_terrain_vm_boot(void) {
    if (!g_gw_coproc.ready) return 0u;
    if (!gw_coproc_arena_reset()) return 0u;
    if (!gw_coproc_arena_load_pgm(GW_SLOT_VM_CODE, COPROC_BUF_VM_CODE,
                                  GW_VM_CODE_BYTES, 0u, gw_vm_code_pgm, GW_VM_CODE_BYTES)) {
        return 0u;
    }
    if (!gw_coproc_arena_load_pgm(GW_SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                  GW_VM_DATA_BYTES, 0u, gw_vm_data_init_pgm, GW_VM_DATA_INIT_BYTES)) {
        return 0u;
    }
    return gw_coproc_vm_config(GW_VM_ENTRY_main, GW_VM_STACK_TOP);
}

static uint8_t sky_color_at(uint16_t x, uint8_t y) {
    if (gw_terrain_is_cavern(g_cur_biome)) {
        if (y < 150u) return COL_SKY_TOP;
        uint8_t local_y = (uint8_t)(y % 30u);
        uint8_t thr = (uint8_t)((((x & 1u) << 1) | (y & 1u)) * 7u + 4u);
        return (local_y >= thr) ? COL_SKY_MID : COL_SKY_TOP;
    }
    if (y < 60u) return COL_SKY_TOP;
    if (y < 90u) {
        uint8_t local_y = (uint8_t)(y - 60u);
        uint8_t thr = (uint8_t)((((x & 1u) << 1) | (y & 1u)) * 7u + 4u);
        return (local_y >= thr) ? COL_SKY_MID : COL_SKY_TOP;
    }
    return COL_SKY_MID;
}

static uint32_t local_rng(uint32_t *s) {
    uint32_t x = *s;
    x ^= x << 13; x ^= x >> 17; x ^= x << 5;
    *s = x ? x : 0xCAFEBABEUL;
    return *s;
}

static void fallback_proc_gen(uint8_t biome, uint32_t seed, uint8_t *pg) {
    uint32_t s = seed ? seed : 0x12345678UL;
    uint8_t hcol[PG_W];
    int16_t cur = 6;
    for (uint8_t x = 0u; x < PG_W; x++) {
        cur += (int8_t)((local_rng(&s) % 5u) - 2);
        if (cur < 3) cur = 3;
        if (cur > 9) cur = 9;
        hcol[x] = (uint8_t)cur;
    }
    for (uint8_t y = 0u; y < PG_H; y++) {
        for (uint8_t x = 0u; x < PG_W; x++) {
            uint8_t v;
            if (biome == GW_BIOME_MAGMA) {
                v = (y == 0u || (y == 5u && (x % 7u) != 3u) || y >= hcol[x] + 2u) ? 1u : 0u;
            } else if (biome == GW_BIOME_BUNKER) {
                v = ((x % 6u) == 0u && y > 1u && y < 10u) ? 0u : 1u;
            } else {
                v = (y >= hcol[x]) ? 205u : 45u;
            }
            pg[(uint16_t)y * PG_W + x] = v;
        }
    }
}

static inline uint8_t in_ellipse(int16_t x, int16_t y, int16_t cx, int16_t cy,
                                 uint8_t x_shift, uint16_t lim) {
    int16_t dx = x - cx;
    if (dx < 0) dx = -dx;
    if (dx > 120) return 0u;
    int16_t dy = y - cy;
    if (dy < 0) dy = -dy;
    if (dy > 48) return 0u;
    uint16_t e = (uint16_t)((((uint16_t)dx * (uint16_t)dx) >> x_shift) +
                            ((uint16_t)dy * (uint16_t)dy));
    return (e < lim) ? 1u : 0u;
}

/* Sample solidness from two consecutive 27-byte rows of the 27x12 PROC_GEN grid
 * on the 432x240 world (16 px/col x 20 px/row). Produces tall hills, arches,
 * subterranean grottoes, and full enclosed multi-level Worms 2 caverns! */
static uint8_t sample_proc_solid(uint8_t biome, uint32_t seed, uint16_t x, uint8_t y,
                                 const uint8_t *r0, const uint8_t *r1, uint8_t fy) {
    if (y >= GW_WATER_INIT_Y) return 0u;

    uint8_t gx = (uint8_t)(x >> 4);
    uint8_t fx = (uint8_t)(x & 15u);
    uint8_t gx1 = (gx + 1u < PG_W) ? (uint8_t)(gx + 1u) : gx;

    uint16_t v00 = r0[gx], v10 = r0[gx1];
    uint16_t v01 = r1[gx], v11 = r1[gx1];

    if (biome == GW_BIOME_MEADOW) {
        if (x < 12u || x >= GW_WORLD_W - 12u) return 0u;
        uint16_t top = (uint16_t)(v00 * (16u - fx) + v10 * fx) >> 4;
        uint16_t bot = (uint16_t)(v01 * (16u - fx) + v11 * fx) >> 4;
        uint16_t val = (uint16_t)((top * (20u - fy) + bot * fy) * 13u) >> 8; /* /20 approx */
        /* Tall multi-peak rolling archipelago spanning y=50..224 */
        int16_t bias = (int16_t)y - 114;
        /* Central gorge + secondary valley for tactical separation */
        int16_t dv = (x > 216u) ? (int16_t)(x - 216u) : (int16_t)(216u - x);
        if (dv < 42) bias -= (42 - dv);
        uint8_t sol = ((int16_t)val + bias > 148) ? 1u : 0u;
        /* Smooth organic subterranean grottoes & natural stone arches beneath hills */
        if (sol && y >= 130u && y <= 212u) {
            uint16_t lim = (uint16_t)(340u + val);
            if (in_ellipse((int16_t)x, (int16_t)y, (int16_t)(112u + (seed & 15u)), 172, 3u, lim) ||
                in_ellipse((int16_t)x, (int16_t)y, (int16_t)(320u - ((seed >> 4) & 15u)), 168, 3u, lim)) {
                return 0u;
            }
            if ((seed & 1u) == 0u &&
                in_ellipse((int16_t)x, (int16_t)y, 216, 182, 4u, (uint16_t)(280u + (val >> 1)))) {
                return 0u;
            }
        }
        return sol;
    } else if (biome == GW_BIOME_MAGMA) {
        /* FULL ENCLOSED WORMS 2 CAVERN: organic stalactite ceiling + rugged walls + multi-tier caves! */
        uint16_t sum = (uint16_t)(v00 * (16u - fx) * (20u - fy) +
                                  v10 * fx * (20u - fy) +
                                  v01 * (16u - fx) * fy +
                                  v11 * fx * fy);
        /* Smooth organic stalactite ceiling (y=0..18 + dipping stalactites) */
        uint8_t roof_h = (uint8_t)(16u + (uint8_t)(sum >> 5));
        if (y < roof_h) return 1u;
        /* Rugged rock walls on left & right edges down to magma chamber */
        uint8_t wall_w = (uint8_t)(12u + (uint8_t)(sum >> 6));
        if (y < 196u && (x < wall_w || x >= (uint16_t)(GW_WORLD_W - wall_w))) return 1u;
        /* Bottom cavern islands above the glowing magma pool (with central lava chasm) */
        if (y >= 200u && y < 224u) {
            int16_t dxm = (int16_t)x - 216;
            if (dxm < 0) dxm = -dxm;
            if (dxm < 24 + (int16_t)(sum >> 6)) return 0u;
            return 1u;
        }
        /* Organic multi-chamber cavern network: 2 upper chambers, 2 lower chambers, + central hub */
        uint16_t cav_r = (uint16_t)(660u - (sum >> 1));
        if (in_ellipse((int16_t)x, (int16_t)y, 114, 68,  3u, cav_r) ||
            in_ellipse((int16_t)x, (int16_t)y, 318, 72,  3u, cav_r) ||
            in_ellipse((int16_t)x, (int16_t)y, 128, 152, 3u, (uint16_t)(cav_r + 140u)) ||
            in_ellipse((int16_t)x, (int16_t)y, 304, 148, 3u, (uint16_t)(cav_r + 140u)) ||
            in_ellipse((int16_t)x, (int16_t)y, 216, 112, 3u, (uint16_t)(cav_r + 60u))) {
            return 0u;
        }
        /* Blend remaining rock mass smoothly with CAVE_CA cellular automata */
        return (sum >= 120u) ? 1u : 0u;
    } else if (biome == GW_BIOME_FROST) {
        if (x < 12u || x >= GW_WORLD_W - 12u) return 0u;
        uint16_t top = (uint16_t)(v00 * (16u - fx) + v10 * fx) >> 4;
        uint16_t bot = (uint16_t)(v01 * (16u - fx) + v11 * fx) >> 4;
        uint16_t val = (uint16_t)((top * (20u - fy) + bot * fy) * 13u) >> 8;
        /* Dramatic towering glacial crags (y=36..224) with smooth ice caves */
        int16_t thresh = (y < 48u) ? 232 : (y < 118u ? 132 : (y < 176u ? 88 : 64));
        uint8_t sol = ((int16_t)val > thresh) ? 1u : 0u;
        if (sol && y >= 132u && y <= 198u) {
            if (in_ellipse((int16_t)x, (int16_t)y, 148, 166, 3u, 360u) ||
                in_ellipse((int16_t)x, (int16_t)y, 284, 162, 3u, 360u)) {
                return 0u;
            }
        }
        return sol;
    } else {
        /* IRON BUNKER: Full enclosed 3-story subterranean bunker cavern! */
        if (y < 16u) return 1u; /* Armored bunker ceiling */
        if (y < 204u && (x < 12u || x >= GW_WORLD_W - 12u)) return 1u;
        /* 3 reinforced horizontal steel decks with vertical elevator shafts */
        uint8_t shaft1 = (uint8_t)(x >= 134u && x < 164u);
        uint8_t shaft2 = (uint8_t)(x >= 268u && x < 298u);
        if (y >= 202u && y < 224u) return (x >= 198u && x < 234u) ? 0u : 1u; /* Lower floor w/ sump */
        if (y >= 142u && y < 150u) return (shaft1 || shaft2) ? 0u : 1u;       /* Mid deck */
        if (y >= 80u  && y < 88u)  return (shaft1 || shaft2 || (x >= 196u && x < 236u)) ? 0u : 1u; /* Upper deck */
        /* BSP room bulkheads with tall walk-through doorways on every deck */
        if (r0[gx] == 0u && y > 24u && y < 202u) {
            uint8_t doorway = (uint8_t)((y >= 54u && y < 80u) ||
                                        (y >= 116u && y < 142u) ||
                                        (y >= 176u && y < 202u));
            return doorway ? 0u : 1u;
        }
        return 0u;
    }
}

static inline uint8_t depth_get(const uint8_t *buf, uint16_t x) {
    uint8_t b = buf[x >> 1];
    return (x & 1u) ? (uint8_t)(b & 0x0Fu) : (uint8_t)(b >> 4);
}

static inline void depth_set(uint8_t *buf, uint16_t x, uint8_t d) {
    if (d > 15u) d = 15u;
    uint8_t bi = (uint8_t)(x >> 1);
    if (x & 1u) buf[bi] = (uint8_t)((buf[bi] & 0xF0u) | d);
    else        buf[bi] = (uint8_t)((buf[bi] & 0x0Fu) | (uint8_t)(d << 4));
}

void gw_terrain_generate(uint8_t biome, uint32_t seed) {
    biome &= 3u;
    g_cur_biome = biome;
    gw_video_set_theme(biome);
    mcache_invalidate();

    /* 1. Run ESP8266 COPROC_CMD_PROC_GEN (27x12 = 324 B -> g_gw_coproc_scratch -> SPI Bank 1 0xFD20) */
    uint8_t pg_ok = 0u;
    if (g_gw_coproc.ready) {
        uint8_t mode = COPROC_PROC_FBM_NOISE;
        uint8_t p0 = 3u, p1 = 3u;
        if (biome == GW_BIOME_MAGMA)       { mode = COPROC_PROC_CAVE_CA;   p0 = 44u; p1 = 4u; }
        else if (biome == GW_BIOME_FROST)  { mode = COPROC_PROC_VORONOI;   p0 = 14u; p1 = 1u; }
        else if (biome == GW_BIOME_BUNKER) { mode = COPROC_PROC_BSP_ROOMS; p0 = 7u;  p1 = 3u; }
        pg_ok = gw_coproc_proc_gen(0xFFu, mode, PG_W, PG_H, p0, p1, seed,
                                   g_gw_coproc_scratch, PG_W * PG_H);
    }
    if (!pg_ok) {
        fallback_proc_gen(biome, seed, g_gw_coproc_scratch);
    }
    /* Save 324B procedural field into SPI RAM Bank 1 0xFD20 so g_gw_coproc_scratch is free! */
    UosSpiWrite(1u, PG_SPI_ADDR, g_gw_coproc_scratch, PG_W * PG_H);

    /* 2. Render 8 sky/cavern bands on ESP8266 PACKED_4BPP (432x30 = 6.48 KiB) */
    uint8_t fb_ok = 0u;
    if (g_gw_coproc.ready) {
        fb_ok = gw_coproc_fb_config_band(COL_SKY_TOP);
    }
    if (fb_ok) {
        for (uint8_t band = 0u; band < GW_COPROC_BAND_COUNT; band++) {
            uint8_t *ops = g_gw_row_buf;
            uint16_t olen = 0u;
            coproc_fb_op_grad_rect_t gr;
            gr.op = COPROC_FB_OP_GRAD_RECT;
            gr.flags = COPROC_GRAD_FLAG_DITHER;
            gr.x = 0; gr.y = 0;
            gr.w = GW_COPROC_BAND_W; gr.h = GW_COPROC_BAND_H;
            if (gw_terrain_is_cavern(biome)) {
                gr.c0 = COL_SKY_TOP;
                gr.c1 = (band >= 5u) ? COL_SKY_MID : COL_SKY_TOP;
            } else {
                gr.c0 = (band <= 2u) ? COL_SKY_TOP : COL_SKY_MID;
                gr.c1 = (band <= 1u) ? COL_SKY_TOP : COL_SKY_MID;
            }
            memcpy(ops + olen, &gr, sizeof(gr));
            olen = (uint16_t)(olen + sizeof(gr));

            if (band <= 1u && (biome == GW_BIOME_MEADOW || biome == GW_BIOME_FROST)) {
                for (uint8_t c = 0u; c < 3u; c++) {
                    coproc_fb_op_circle_t cl;
                    cl.op = COPROC_FB_OP_CIRCLE;
                    cl.color = (biome == GW_BIOME_MEADOW) ? COL_WHITE : COL_SKY_MID;
                    cl.flags = 0u;
                    cl.radius = (uint8_t)(7u + ((c + band) & 1u) * 3u);
                    cl.cx = (int16_t)(48 + c * 140 + (int16_t)((seed + band * 37u) & 31u));
                    cl.cy = (int16_t)(10 + (c & 1u) * 7);
                    memcpy(ops + olen, &cl, sizeof(cl));
                    olen = (uint16_t)(olen + sizeof(cl));
                }
            }
            (void)gw_coproc_fb_draw(ops, olen);
            (void)gw_coproc_fb_stream_band_to_spiram((uint16_t)band * GW_COPROC_BAND_H, GW_COPROC_BAND_H);
        }
    }

    /* 3. Stamp 16-color biome strata + 1-bit collision mask.
     *    Reuse g_gw_coproc_scratch[0..215] for depth_nib and [216..269] for pg_r0/pg_r1 (0 B stack!). */
    uint8_t *depth_nib = g_gw_coproc_scratch;
    uint8_t *pg_r0 = g_gw_coproc_scratch + GW_WORLD_STRIDE;
    uint8_t *pg_r1 = g_gw_coproc_scratch + GW_WORLD_STRIDE + PG_W;
    memset(depth_nib, 0, GW_WORLD_STRIDE);
    uint8_t loaded_gy = 0xFFu;
    uint32_t tex_rng = seed ^ 0xA55A1234UL;

    for (uint8_t y = 0u; y < GW_WORLD_H; y++) {
        uint8_t gy = (uint8_t)(y / 20u);
        uint8_t fy = (uint8_t)(y % 20u);
        if (gy != loaded_gy) {
            uint8_t gy1 = (gy + 1u < PG_H) ? (uint8_t)(gy + 1u) : gy;
            UosSpiRead(1u, (uint16_t)(PG_SPI_ADDR + (uint16_t)gy * PG_W), pg_r0, PG_W);
            UosSpiRead(1u, (uint16_t)(PG_SPI_ADDR + (uint16_t)gy1 * PG_W), pg_r1, PG_W);
            loaded_gy = gy;
        }

        uint16_t row_off    = (uint16_t)y * GW_WORLD_STRIDE;
        uint16_t clean_addr = (uint16_t)(GW_CLEAN_ADDR + row_off);
        uint16_t live_addr  = (uint16_t)(GW_FIELD_ADDR + row_off);
        if (fb_ok) {
            UosSpiRead(1u, clean_addr, g_gw_row_buf, GW_WORLD_STRIDE);
        } else {
            for (uint16_t x = 0u; x < GW_WORLD_W; x += 2u) {
                uint8_t c0 = sky_color_at(x, y);
                uint8_t c1 = sky_color_at((uint16_t)(x + 1u), y);
                g_gw_row_buf[x >> 1] = (uint8_t)((c0 << 4) | c1);
            }
        }
        memset(g_msk_row, 0, GW_MASK_STRIDE);

        for (uint16_t x = 0u; x < GW_WORLD_W; x++) {
            if (y >= GW_WATER_INIT_Y) {
                uint8_t deep_wc = (biome == GW_BIOME_MAGMA) ? COL_RED :
                                  (biome == GW_BIOME_BUNKER ? COL_GREEN : COL_BLUE);
                uint8_t wc = (y >= (uint8_t)(GW_WATER_INIT_Y + 6u)) ? deep_wc : COL_WATER;
                uint8_t bi = (uint8_t)(x >> 1);
                if (x & 1u) g_gw_row_buf[bi] = (uint8_t)((g_gw_row_buf[bi] & 0xF0u) | wc);
                else        g_gw_row_buf[bi] = (uint8_t)((g_gw_row_buf[bi] & 0x0Fu) | (uint8_t)(wc << 4));
                depth_set(depth_nib, x, 0u);
                continue;
            }
            uint8_t sol = sample_proc_solid(biome, seed, x, y, pg_r0, pg_r1, fy);
            if (sol) {
                g_msk_row[x >> 3] |= (uint8_t)(1u << (x & 7u));
                uint8_t d = depth_get(depth_nib, x);
                if (d < 15u) d++;
                depth_set(depth_nib, x, d);

                uint8_t h = (uint8_t)(((x * 13u) ^ (y * 29u) ^ (uint16_t)tex_rng) & 15u);
                uint8_t col;
                if (d == 1u) {
                    col = COL_BLACK;
                } else if (d <= 4u) {
                    col = (h < 3u) ? COL_TERR_ACCENT : COL_TERR_TOP;
                } else if (d <= 7u) {
                    col = ((x ^ y) & 1u) ? COL_TERR_ACCENT : COL_TERR_MID;
                } else if (d <= 14u) {
                    col = (h == 0u) ? COL_TERR_DEEP : (h == 1u ? COL_TERR_ACCENT : COL_TERR_MID);
                } else {
                    col = (h < 4u) ? COL_TERR_MID : COL_TERR_DEEP;
                }
                if (biome == GW_BIOME_BUNKER && d > 2u && ((x & 15u) == 0u || (y & 7u) == 0u)) {
                    col = COL_BLACK;
                }
                uint8_t bi = (uint8_t)(x >> 1);
                if (x & 1u) g_gw_row_buf[bi] = (uint8_t)((g_gw_row_buf[bi] & 0xF0u) | col);
                else        g_gw_row_buf[bi] = (uint8_t)((g_gw_row_buf[bi] & 0x0Fu) | (uint8_t)(col << 4));
            } else {
                depth_set(depth_nib, x, 0u);
            }
        }

        UosSpiWrite(1u, clean_addr, g_gw_row_buf, GW_WORLD_STRIDE);
        UosSpiWrite(0u, live_addr,  g_gw_row_buf, GW_WORLD_STRIDE);
        UosSpiWrite(1u, (uint16_t)(GW_MASK_ADDR + (uint16_t)y * GW_MASK_STRIDE),
                    g_msk_row, GW_MASK_STRIDE);
    }

    /* 4. Sync 2x2 downsampled 1-bit mask (216x120 = 3,240 B) into ESP8266 VM_DATA g_mask.
     *    Reuse g_gw_row_buf (216 B) for r0_m/r1_m/vm_row (saves 135 B AVR stack!). */
    if (g_gw_coproc.ready && g_gw_coproc.vm_ready) {
        uint8_t *r0_m = g_gw_row_buf;
        uint8_t *r1_m = g_gw_row_buf + GW_MASK_STRIDE;
        uint8_t *vm_row = g_gw_row_buf + (GW_MASK_STRIDE * 2u);
        for (uint8_t vy = 0u; vy < VM_MASK_H; vy++) {
            uint8_t sy = (uint8_t)(vy << 1);
            UosSpiRead(1u, (uint16_t)(GW_MASK_ADDR + (uint16_t)sy * GW_MASK_STRIDE), r0_m, GW_MASK_STRIDE);
            UosSpiRead(1u, (uint16_t)(GW_MASK_ADDR + (uint16_t)(sy + 1u) * GW_MASK_STRIDE), r1_m, GW_MASK_STRIDE);
            memset(vm_row, 0, VM_MASK_STRIDE);
            for (uint8_t i = 0u; i < GW_MASK_STRIDE; i++) {
                uint8_t m = (uint8_t)(r0_m[i] | r1_m[i]);
                if (!m) continue;
                /* Collapse each pair of bits (2*k, 2*k+1) into 1 bit -> 4 bits per input byte */
                uint8_t nib = 0u;
                if (m & 0x03u) nib |= 0x01u;
                if (m & 0x0Cu) nib |= 0x02u;
                if (m & 0x30u) nib |= 0x04u;
                if (m & 0xC0u) nib |= 0x08u;
                if (i & 1u) vm_row[i >> 1] |= (uint8_t)(nib << 4);
                else        vm_row[i >> 1] |= nib;
            }
            (void)gw_coproc_arena_load_ram(GW_SLOT_VM_DATA, COPROC_BUF_VM_DATA,
                                           GW_VM_DATA_BYTES,
                                           (uint16_t)(GW_VM_g_mask + (uint16_t)vy * VM_MASK_STRIDE),
                                           vm_row, VM_MASK_STRIDE);
        }
    }
    mcache_invalidate();
}

void gw_terrain_carve_circle(int16_t cx, int16_t cy, uint8_t radius) {
    if (radius == 0u) return;
    int16_t r = (int16_t)radius;
    int16_t rim = r + 2;
    int16_t r2 = r * r;
    int16_t rim2 = rim * rim;

    int16_t y0 = cy - rim; if (y0 < 0) y0 = 0;
    int16_t y1 = cy + rim; if (y1 >= GW_WORLD_H) y1 = GW_WORLD_H - 1;
    int16_t x0 = cx - rim; if (x0 < 0) x0 = 0;
    int16_t x1 = cx + rim; if (x1 >= GW_WORLD_W) x1 = GW_WORLD_W - 1;
    if (x0 > x1 || y0 > y1) return;

    uint16_t xb0 = (uint16_t)(x0 >> 1);
    uint8_t  nb  = (uint8_t)(((uint16_t)x1 >> 1) - xb0 + 1u);
    uint8_t  mb0 = (uint8_t)(x0 >> 3);
    uint8_t  mnb = (uint8_t)((x1 >> 3) - mb0 + 1u);

    for (int16_t py = y0; py <= y1; py++) {
        int16_t dy = py - cy;
        int16_t dy2 = dy * dy;
        uint16_t row_off = (uint16_t)py * GW_WORLD_STRIDE + xb0;
        uint16_t caddr = (uint16_t)(GW_CLEAN_ADDR + row_off);
        uint16_t paddr = (uint16_t)(GW_FIELD_ADDR + row_off);
        uint16_t maddr = (uint16_t)(GW_MASK_ADDR + (uint16_t)py * GW_MASK_STRIDE + mb0);
        UosSpiRead(1u, caddr, g_gw_row_buf, nb);
        UosSpiRead(1u, maddr, g_msk_row, mnb);

        for (int16_t px = x0; px <= x1; px++) {
            int16_t dx = px - cx;
            int16_t d2 = dx * dx + dy2;
            uint8_t mi = (uint8_t)((px >> 3) - mb0);
            uint8_t mbit = (uint8_t)(1u << (px & 7));
            if (d2 <= r2) {
                if (g_msk_row[mi] & mbit) {
                    g_msk_row[mi] &= (uint8_t)~mbit;
                    uint8_t sc = sky_color_at((uint16_t)px, (uint8_t)py);
                    uint8_t bi = (uint8_t)(((uint16_t)px >> 1) - xb0);
                    if (px & 1) g_gw_row_buf[bi] = (uint8_t)((g_gw_row_buf[bi] & 0xF0u) | sc);
                    else        g_gw_row_buf[bi] = (uint8_t)((g_gw_row_buf[bi] & 0x0Fu) | (uint8_t)(sc << 4));
                }
            } else if (d2 <= rim2 && (g_msk_row[mi] & mbit)) {
                uint8_t rc = ((px ^ py) & 1) ? COL_BLACK : COL_TERR_DEEP;
                uint8_t bi = (uint8_t)(((uint16_t)px >> 1) - xb0);
                if (px & 1) g_gw_row_buf[bi] = (uint8_t)((g_gw_row_buf[bi] & 0xF0u) | rc);
                else        g_gw_row_buf[bi] = (uint8_t)((g_gw_row_buf[bi] & 0x0Fu) | (uint8_t)(rc << 4));
            }
        }
        UosSpiWrite(1u, caddr, g_gw_row_buf, nb);
        UosSpiWrite(0u, paddr, g_gw_row_buf, nb);
        UosSpiWrite(1u, maddr, g_msk_row, mnb);
    }
    mcache_invalidate();

    if (g_gw_coproc.ready && g_gw_coproc.vm_ready) {
        struct {
            uint8_t cmd, p0, p1, p2;
            int16_t x, y;
        } req = { 2u, radius, 0u, 0u, cx, cy };
        (void)gw_coproc_vm_run_to_yield(4u, GW_VM_g_req, &req, sizeof(req),
                                        GW_VM_g_resp, NULL, 0u);
    }
}

void gw_terrain_place_girder(int16_t x0, int16_t y0, uint8_t w, uint8_t h) {
    if (x0 < 2) x0 = 2;
    if (y0 < 2) y0 = 2;
    if (x0 + (int16_t)w > GW_WORLD_W - 2) w = (uint8_t)(GW_WORLD_W - 2 - x0);
    if (y0 + (int16_t)h > GW_WORLD_H - 2) h = (uint8_t)(GW_WORLD_H - 2 - y0);
    if (!w || !h) return;

    uint16_t xb0 = (uint16_t)(x0 >> 1);
    uint8_t  nb  = (uint8_t)(((uint16_t)(x0 + w - 1) >> 1) - xb0 + 1u);
    uint8_t  mb0 = (uint8_t)(x0 >> 3);
    uint8_t  mnb = (uint8_t)(((x0 + w - 1) >> 3) - mb0 + 1u);

    for (uint8_t ry = 0u; ry < h; ry++) {
        int16_t py = y0 + ry;
        uint16_t row_off = (uint16_t)py * GW_WORLD_STRIDE + xb0;
        uint16_t caddr = (uint16_t)(GW_CLEAN_ADDR + row_off);
        uint16_t paddr = (uint16_t)(GW_FIELD_ADDR + row_off);
        uint16_t maddr = (uint16_t)(GW_MASK_ADDR + (uint16_t)py * GW_MASK_STRIDE + mb0);
        UosSpiRead(1u, caddr, g_gw_row_buf, nb);
        UosSpiRead(1u, maddr, g_msk_row, mnb);
        for (uint8_t rx = 0u; rx < w; rx++) {
            int16_t px = x0 + rx;
            g_msk_row[(px >> 3) - mb0] |= (uint8_t)(1u << (px & 7));
            uint8_t col = COL_STEEL;
            if (ry == 0u || ry == h - 1u || rx == 0u || rx == w - 1u) col = COL_BLACK;
            else if (ry == 1u) col = COL_WHITE;
            else if (((rx + ry) & 3u) == 0u) col = COL_TERR_DEEP;
            uint8_t bi = (uint8_t)(((uint16_t)px >> 1) - xb0);
            if (px & 1) g_gw_row_buf[bi] = (uint8_t)((g_gw_row_buf[bi] & 0xF0u) | col);
            else        g_gw_row_buf[bi] = (uint8_t)((g_gw_row_buf[bi] & 0x0Fu) | (uint8_t)(col << 4));
        }
        UosSpiWrite(1u, caddr, g_gw_row_buf, nb);
        UosSpiWrite(0u, paddr, g_gw_row_buf, nb);
        UosSpiWrite(1u, maddr, g_msk_row, mnb);
    }
    mcache_invalidate();

    if (g_gw_coproc.ready && g_gw_coproc.vm_ready) {
        struct {
            uint8_t cmd, p0, p1, p2;
            int16_t x, y;
        } req = { 3u, 0u, w, h, x0, y0 };
        (void)gw_coproc_vm_run_to_yield(4u, GW_VM_g_req, &req, sizeof(req),
                                        GW_VM_g_resp, NULL, 0u);
    }
}

uint8_t gw_terrain_state_hash8(uint32_t game_salt) {
    uint32_t h = 0x811C9DC5UL ^ game_salt;
    if (g_gw_coproc.ready && g_gw_coproc.vm_ready) {
        uint32_t ch = 0u;
        if (gw_coproc_state_hash(&ch, NULL)) h ^= ch;
    }
    return (uint8_t)((h ^ (h >> 8) ^ (h >> 16) ^ (h >> 24)) & 0xFFu);
}
