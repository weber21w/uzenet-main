#include <avr/pgmspace.h>
#include <string.h>
#include "gw_gfx.h"
#include "uos_spi.h"
#include "videoModeGW/videoModeGW.h"
static const uint8_t font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* Dirty rectangle list for non-destructive Bank 1 -> Bank 0 sprite restore */
#define GW_MAX_DIRTY 24u

typedef struct {
    uint16_t x_byte; /* even pixel offset / 2 */
    uint8_t  y;
    uint8_t  w_bytes;
    uint8_t  h;
} GwDirtyRect;

static GwDirtyRect g_dirty[GW_MAX_DIRTY];
static uint8_t g_dirty_cnt = 0u;
static uint8_t g_dirty_track = 1u;
uint8_t g_gw_row_buf[GW_WORLD_STRIDE];
#define g_row_buf g_gw_row_buf

void gw_gfx_init(void) {
    g_dirty_cnt = 0u;
    g_dirty_track = 1u;
}

void gw_overlay_set_tracking(uint8_t enable) {
    g_dirty_track = enable ? 1u : 0u;
}

static inline uint8_t pack2(uint8_t c) {
    c &= 0x0Fu;
    return (uint8_t)((c << 4) | c);
}

/* ---- Fixed Top & Bottom HUD (160x24 each, Bank 0 0x0000 / 0x0800) ---- */

void gw_hud_clear(uint8_t is_bottom, uint8_t col) {
    uint16_t base = is_bottom ? GW_BOT_ADDR : GW_TOP_ADDR;
    memset(g_row_buf, pack2(col), GW_HUD_STRIDE);
    for (uint8_t y = 0u; y < GW_TOP_H; y++) {
        UosSpiWrite(0u, (uint16_t)(base + (uint16_t)y * GW_HUD_STRIDE), g_row_buf, GW_HUD_STRIDE);
    }
}

void gw_hud_rect(uint8_t is_bottom, uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t col) {
    uint16_t base = is_bottom ? GW_BOT_ADDR : GW_TOP_ADDR;
    if (x >= GW_VIEW_W || y >= GW_TOP_H || !w || !h) return;
    if ((uint16_t)x + w > GW_VIEW_W) w = (uint8_t)(GW_VIEW_W - x);
    if ((uint16_t)y + h > GW_TOP_H)  h = (uint8_t)(GW_TOP_H - y);
    uint8_t x0b = (uint8_t)(x >> 1);
    uint8_t x1b = (uint8_t)((x + w - 1u) >> 1);
    uint8_t nb = (uint8_t)(x1b - x0b + 1u);
    uint8_t p2 = pack2(col);
    uint8_t lo_odd = (uint8_t)(x & 1u);
    uint8_t hi_odd = (uint8_t)((x + w) & 1u);
    if (!lo_odd && !hi_odd) {
        memset(g_row_buf, p2, nb);
        for (uint8_t r = 0u; r < h; r++) {
            uint16_t addr = (uint16_t)(base + (uint16_t)(y + r) * GW_HUD_STRIDE + x0b);
            UosSpiWrite(0u, addr, g_row_buf, nb);
        }
        return;
    }
    memset(g_row_buf, p2, nb);
    for (uint8_t r = 0u; r < h; r++) {
        uint16_t addr = (uint16_t)(base + (uint16_t)(y + r) * GW_HUD_STRIDE + x0b);
        if (nb == 1u) {
            uint8_t b = 0u;
            UosSpiRead(0u, addr, &b, 1u);
            if (lo_odd) b = (uint8_t)((b & 0xF0u) | (col & 0x0Fu));
            else        b = (uint8_t)((b & 0x0Fu) | ((col & 0x0Fu) << 4));
            UosSpiWrite(0u, addr, &b, 1u);
            continue;
        }
        if (lo_odd) {
            uint8_t b = 0u;
            UosSpiRead(0u, addr, &b, 1u);
            g_row_buf[0] = (uint8_t)((b & 0xF0u) | (col & 0x0Fu));
        }
        if (hi_odd) {
            uint8_t b = 0u;
            UosSpiRead(0u, (uint16_t)(addr + nb - 1u), &b, 1u);
            g_row_buf[nb - 1u] = (uint8_t)((b & 0x0Fu) | ((col & 0x0Fu) << 4));
        }
        UosSpiWrite(0u, addr, g_row_buf, nb);
    }
}

void gw_hud_frame(uint8_t is_bottom, uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t col) {
    if (w < 2u || h < 2u) return;
    gw_hud_rect(is_bottom, x, y, w, 1u, col);
    gw_hud_rect(is_bottom, x, (uint8_t)(y + h - 1u), w, 1u, col);
    gw_hud_rect(is_bottom, x, y, 1u, h, col);
    gw_hud_rect(is_bottom, (uint8_t)(x + w - 1u), y, 1u, h, col);
}

static void hud_text_impl(uint8_t is_bottom, uint8_t x, uint8_t y,
                          const char *s, uint8_t is_pgm, uint8_t fg, uint8_t bg) {
    uint16_t base = is_bottom ? GW_BOT_ADDR : GW_TOP_ADDR;
    if (y >= GW_TOP_H || x >= GW_VIEW_W) return;
    uint8_t len = 0u;
    while (len < 26u) {
        char ch = is_pgm ? (char)pgm_read_byte(s + len) : s[len];
        if (!ch) break;
        len++;
    }
    if (!len) return;
    uint16_t x1 = (uint16_t)x + (uint16_t)len * 6u;
    if (x1 > GW_VIEW_W) x1 = GW_VIEW_W;
    uint8_t x0b = (uint8_t)(x >> 1);
    uint8_t x1b = (uint8_t)((x1 - 1u) >> 1);
    uint8_t nb = (uint8_t)(x1b - x0b + 1u);
    uint8_t opaque_even = (uint8_t)(bg != 0xFFu && !(x & 1u) && !(x1 & 1u));
    uint8_t bg2 = pack2(bg);
    uint8_t rows = 7u;
    if (y + rows > GW_TOP_H) rows = (uint8_t)(GW_TOP_H - y);
    for (uint8_t ry = 0u; ry < rows; ry++) {
        uint16_t addr = (uint16_t)(base + (uint16_t)(y + ry) * GW_HUD_STRIDE + x0b);
        if (opaque_even) {
            memset(g_row_buf, bg2, nb);
        } else {
            UosSpiRead(0u, addr, g_row_buf, nb);
        }
        uint8_t cx = x;
        for (uint8_t ci = 0u; ci < len && cx < x1; ci++) {
            uint8_t ch = is_pgm ? pgm_read_byte(s + ci) : (uint8_t)s[ci];
            if (ch < 32u || ch > 126u) ch = 32u;
            uint8_t gi = (uint8_t)(ch - 32u);
            for (uint8_t col_i = 0u; col_i < 5u && (uint16_t)(cx + col_i) < x1; col_i++) {
                uint8_t bits = pgm_read_byte(&font5x7[gi][col_i]);
                uint8_t px = (uint8_t)(cx + col_i);
                uint8_t bi = (uint8_t)((px >> 1) - x0b);
                if (bits & (1u << ry)) {
                    if (px & 1u) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | (fg & 0x0Fu));
                    else         g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | ((fg & 0x0Fu) << 4));
                } else if (bg != 0xFFu && !opaque_even) {
                    if (px & 1u) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | (bg & 0x0Fu));
                    else         g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | ((bg & 0x0Fu) << 4));
                }
            }
            if (bg != 0xFFu && !opaque_even && (uint16_t)(cx + 5u) < x1) {
                uint8_t px = (uint8_t)(cx + 5u);
                uint8_t bi = (uint8_t)((px >> 1) - x0b);
                if (px & 1u) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | (bg & 0x0Fu));
                else         g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | ((bg & 0x0Fu) << 4));
            }
            cx = (uint8_t)(cx + 6u);
        }
        UosSpiWrite(0u, addr, g_row_buf, nb);
    }
}

void gw_hud_text(uint8_t is_bottom, uint8_t x, uint8_t y, const char *s, uint8_t fg, uint8_t bg) {
    hud_text_impl(is_bottom, x, y, s, 0u, fg, bg);
}

void gw_hud_text_p(uint8_t is_bottom, uint8_t x, uint8_t y, const char *pgm_s, uint8_t fg, uint8_t bg) {
    hud_text_impl(is_bottom, x, y, pgm_s, 1u, fg, bg);
}

/* ---- Non-destructive Playfield Overlay (320x160 @ Bank 0 0x1000) ---- */

void gw_overlay_mark_dirty(int16_t x, int16_t y, uint8_t w, uint8_t h) {
    if (!g_dirty_track || g_dirty_cnt >= GW_MAX_DIRTY) return;
    if (x >= GW_WORLD_W || y >= GW_WORLD_H || x + (int16_t)w <= 0 || y + (int16_t)h <= 0) return;
    int16_t x0 = x < 0 ? 0 : x;
    int16_t y0 = y < 0 ? 0 : y;
    int16_t x1 = x + (int16_t)w; if (x1 > GW_WORLD_W) x1 = GW_WORLD_W;
    int16_t y1 = y + (int16_t)h; if (y1 > GW_WORLD_H) y1 = GW_WORLD_H;
    uint16_t xb0 = (uint16_t)(x0 >> 1);
    uint16_t xb1 = (uint16_t)((x1 + 1) >> 1);
    if (xb1 > GW_WORLD_STRIDE) xb1 = GW_WORLD_STRIDE;
    g_dirty[g_dirty_cnt].x_byte = xb0;
    g_dirty[g_dirty_cnt].y = (uint8_t)y0;
    g_dirty[g_dirty_cnt].w_bytes = (uint8_t)(xb1 - xb0);
    g_dirty[g_dirty_cnt].h = (uint8_t)(y1 - y0);
    g_dirty_cnt++;
}

uint8_t gw_overlay_dirty_overlaps(int16_t x, int16_t y, uint8_t w, uint8_t h) {
    int16_t x0 = x < 0 ? 0 : x;
    int16_t y0 = y < 0 ? 0 : y;
    int16_t x1 = x + (int16_t)w; if (x1 > GW_WORLD_W) x1 = GW_WORLD_W;
    int16_t y1 = y + (int16_t)h; if (y1 > GW_WORLD_H) y1 = GW_WORLD_H;
    uint16_t xb0 = (uint16_t)(x0 >> 1);
    uint16_t xb1 = (uint16_t)((x1 + 1) >> 1);
    for (uint8_t i = 0u; i < g_dirty_cnt; i++) {
        GwDirtyRect *d = &g_dirty[i];
        if (xb0 < (uint16_t)(d->x_byte + d->w_bytes) && xb1 > d->x_byte &&
            y0 < (int16_t)(d->y + d->h) && y1 > (int16_t)d->y) {
            return 1u;
        }
    }
    return 0u;
}

void gw_overlay_restore_rect(int16_t x, int16_t y, uint8_t w, uint8_t h) {
    if (x >= GW_WORLD_W || y >= GW_WORLD_H || x + (int16_t)w <= 0 || y + (int16_t)h <= 0) return;
    int16_t x0 = x < 0 ? 0 : x;
    int16_t y0 = y < 0 ? 0 : y;
    int16_t x1 = x + (int16_t)w; if (x1 > GW_WORLD_W) x1 = GW_WORLD_W;
    int16_t y1 = y + (int16_t)h; if (y1 > GW_WORLD_H) y1 = GW_WORLD_H;
    uint16_t xb0 = (uint16_t)(x0 >> 1);
    uint16_t xb1 = (uint16_t)((x1 + 1) >> 1);
    if (xb1 > GW_WORLD_STRIDE) xb1 = GW_WORLD_STRIDE;
    uint8_t nb = (uint8_t)(xb1 - xb0);
    if (!nb) return;
    for (int16_t py = y0; py < y1; py++) {
        uint16_t off = (uint16_t)((uint16_t)py * GW_WORLD_STRIDE + xb0);
        UosSpiRead(1u, (uint16_t)(GW_CLEAN_ADDR + off), g_row_buf, nb);
        UosSpiWrite(0u, (uint16_t)(GW_FIELD_ADDR + off), g_row_buf, nb);
    }
}

void gw_overlay_restore_full_world(void) {
    for (uint8_t y = 0u; y < GW_WORLD_H; y++) {
        uint16_t off = (uint16_t)((uint16_t)y * GW_WORLD_STRIDE);
        UosSpiRead(1u, (uint16_t)(GW_CLEAN_ADDR + off), g_row_buf, GW_WORLD_STRIDE);
        UosSpiWrite(0u, (uint16_t)(GW_FIELD_ADDR + off), g_row_buf, GW_WORLD_STRIDE);
    }
    g_dirty_cnt = 0u;
}

void gw_overlay_restore_all(void) {
    for (uint8_t i = 0u; i < g_dirty_cnt; i++) {
        GwDirtyRect *d = &g_dirty[i];
        if (!d->w_bytes || !d->h) continue;
        for (uint8_t r = 0u; r < d->h; r++) {
            uint16_t off = (uint16_t)((uint16_t)(d->y + r) * GW_WORLD_STRIDE + d->x_byte);
            UosSpiRead(1u, (uint16_t)(GW_CLEAN_ADDR + off), g_row_buf, d->w_bytes);
            UosSpiWrite(0u, (uint16_t)(GW_FIELD_ADDR + off), g_row_buf, d->w_bytes);
        }
    }
    g_dirty_cnt = 0u;
}

void gw_field_put_px(int16_t x, int16_t y, uint8_t col) {
    if (x < 0 || x >= GW_WORLD_W || y < 0 || y >= GW_WORLD_H) return;
    uint16_t addr = (uint16_t)(GW_FIELD_ADDR + (uint16_t)y * GW_WORLD_STRIDE + ((uint16_t)x >> 1));
    uint8_t b = 0u;
    UosSpiRead(0u, addr, &b, 1u);
    if (x & 1) b = (uint8_t)((b & 0xF0u) | (col & 0x0Fu));
    else       b = (uint8_t)((b & 0x0Fu) | ((col & 0x0Fu) << 4));
    UosSpiWrite(0u, addr, &b, 1u);
}

void gw_field_rect(int16_t x, int16_t y, uint8_t w, uint8_t h, uint8_t col) {
    if (x >= GW_WORLD_W || y >= GW_WORLD_H || x + (int16_t)w <= 0 || y + (int16_t)h <= 0) return;
    int16_t x0 = x < 0 ? 0 : x;
    int16_t y0 = y < 0 ? 0 : y;
    int16_t x1 = x + (int16_t)w; if (x1 > GW_WORLD_W) x1 = GW_WORLD_W;
    int16_t y1 = y + (int16_t)h; if (y1 > GW_WORLD_H) y1 = GW_WORLD_H;
    uint16_t xb0 = (uint16_t)(x0 >> 1);
    uint16_t xb1 = (uint16_t)((x1 - 1) >> 1);
    uint8_t nb = (uint8_t)(xb1 - xb0 + 1u);
    uint8_t p2 = pack2(col);
    uint8_t lo_odd = (uint8_t)(x0 & 1);
    uint8_t hi_odd = (uint8_t)(x1 & 1);
    if (!lo_odd && !hi_odd) {
        memset(g_row_buf, p2, nb);
        for (int16_t py = y0; py < y1; py++) {
            uint16_t addr = (uint16_t)(GW_FIELD_ADDR + (uint16_t)py * GW_WORLD_STRIDE + xb0);
            UosSpiWrite(0u, addr, g_row_buf, nb);
        }
        return;
    }
    memset(g_row_buf, p2, nb);
    for (int16_t py = y0; py < y1; py++) {
        uint16_t addr = (uint16_t)(GW_FIELD_ADDR + (uint16_t)py * GW_WORLD_STRIDE + xb0);
        if (nb == 1u) {
            uint8_t b = 0u;
            UosSpiRead(0u, addr, &b, 1u);
            if (lo_odd) b = (uint8_t)((b & 0xF0u) | (col & 0x0Fu));
            else        b = (uint8_t)((b & 0x0Fu) | ((col & 0x0Fu) << 4));
            UosSpiWrite(0u, addr, &b, 1u);
            continue;
        }
        if (lo_odd) {
            uint8_t b = 0u;
            UosSpiRead(0u, addr, &b, 1u);
            g_row_buf[0] = (uint8_t)((b & 0xF0u) | (col & 0x0Fu));
        }
        if (hi_odd) {
            uint8_t b = 0u;
            UosSpiRead(0u, (uint16_t)(addr + nb - 1u), &b, 1u);
            g_row_buf[nb - 1u] = (uint8_t)((b & 0x0Fu) | ((col & 0x0Fu) << 4));
        }
        UosSpiWrite(0u, addr, g_row_buf, nb);
    }
}

void gw_field_circle(int16_t cx, int16_t cy, uint8_t r, uint8_t col, uint8_t outline) {
    int16_t ri = (int16_t)r;
    int16_t r2 = ri * ri;
    int16_t inner = (ri > 1) ? (ri - 1) * (ri - 1) : 0;
    for (int16_t dy = -ri; dy <= ri; dy++) {
        int16_t py = cy + dy;
        if (py < 0 || py >= GW_WORLD_H) continue;
        int16_t x0 = cx - ri; if (x0 < 0) x0 = 0;
        int16_t x1 = cx + ri; if (x1 >= GW_WORLD_W) x1 = GW_WORLD_W - 1;
        if (x0 > x1) continue;
        uint16_t xb0 = (uint16_t)(x0 >> 1);
        uint8_t nb = (uint8_t)(((uint16_t)x1 >> 1) - xb0 + 1u);
        uint16_t addr = (uint16_t)(GW_FIELD_ADDR + (uint16_t)py * GW_WORLD_STRIDE + xb0);
        UosSpiRead(0u, addr, g_row_buf, nb);
        for (int16_t px = x0; px <= x1; px++) {
            int16_t dx = px - cx;
            int16_t d2 = dx * dx + dy * dy;
            if (d2 <= r2 && (!outline || d2 >= inner)) {
                uint8_t bi = (uint8_t)(((uint16_t)px >> 1) - xb0);
                if (px & 1) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | (col & 0x0Fu));
                else        g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | ((col & 0x0Fu) << 4));
            }
        }
        UosSpiWrite(0u, addr, g_row_buf, nb);
    }
}

void gw_field_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col) {
    int16_t dx = x1 - x0; if (dx < 0) dx = -dx;
    int16_t dy = y1 - y0; if (dy < 0) dy = -dy;
    int16_t sx = (x0 < x1) ? 1 : -1;
    int16_t sy = (y0 < y1) ? 1 : -1;
    int16_t err = dx - dy;
    for (uint16_t steps = 0u; steps < 200u; steps++) {
        gw_field_put_px(x0, y0, col);
        if (x0 == x1 && y0 == y1) break;
        int16_t e2 = err * 2;
        if (e2 > -dy) { err -= dy; x0 += sx; }
        if (e2 <  dx) { err += dx; y0 += sy; }
    }
}

static void field_text_impl(int16_t x, int16_t y, const char *s, uint8_t is_pgm, uint8_t fg, uint8_t bg) {
    uint8_t len = 0u;
    while (len < 24u) {
        char ch = is_pgm ? (char)pgm_read_byte(s + len) : s[len];
        if (!ch) break;
        len++;
    }
    if (!len) return;
    int16_t tw = (int16_t)len * 6;
    if (x >= GW_WORLD_W || y >= GW_WORLD_H || x + tw <= 0 || y + 7 <= 0) return;
    int16_t x0 = x < 0 ? 0 : x;
    int16_t x1 = x + tw; if (x1 > GW_WORLD_W) x1 = GW_WORLD_W;
    uint16_t xb0 = (uint16_t)(x0 >> 1);
    uint8_t nb = (uint8_t)(((uint16_t)(x1 - 1) >> 1) - xb0 + 1u);

    for (uint8_t ry = 0u; ry < 7u; ry++) {
        int16_t py = y + ry;
        if (py < 0 || py >= GW_WORLD_H) continue;
        uint16_t addr = (uint16_t)(GW_FIELD_ADDR + (uint16_t)py * GW_WORLD_STRIDE + xb0);
        UosSpiRead(0u, addr, g_row_buf, nb);
        for (uint8_t ci = 0u; ci < len; ci++) {
            uint8_t ch = is_pgm ? pgm_read_byte(s + ci) : (uint8_t)s[ci];
            if (ch < 32u || ch > 126u) ch = 32u;
            uint8_t gi = (uint8_t)(ch - 32u);
            for (uint8_t col_i = 0u; col_i < 6u; col_i++) {
                int16_t px = x + (int16_t)ci * 6 + col_i;
                if (px < x0 || px >= x1) continue;
                uint8_t on = (col_i < 5u) ? (uint8_t)(pgm_read_byte(&font5x7[gi][col_i]) & (1u << ry)) : 0u;
                uint8_t c = on ? fg : bg;
                if (c == 0xFFu) continue;
                uint8_t bi = (uint8_t)(((uint16_t)px >> 1) - xb0);
                if (px & 1) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | (c & 0x0Fu));
                else        g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | ((c & 0x0Fu) << 4));
            }
        }
        UosSpiWrite(0u, addr, g_row_buf, nb);
    }
}

void gw_field_text(int16_t x, int16_t y, const char *s, uint8_t fg, uint8_t bg) {
    field_text_impl(x, y, s, 0u, fg, bg);
}

void gw_field_text_p(int16_t x, int16_t y, const char *pgm_s, uint8_t fg, uint8_t bg) {
    field_text_impl(x, y, pgm_s, 1u, fg, bg);
}

/* 8x10 expressive 16-color Grub sprite + floating mini HP tag + team headband! */
static const uint8_t k_grub_spr[10][8] PROGMEM = {
    {0,0,1,1,1,1,0,0},
    {0,1,4,4,4,4,1,0}, /* Team headband row (4 remapped to team col) */
    {0,1,3,2,3,2,1,0}, /* Eyes! */
    {0,1,3,1,3,1,1,0}, /* Pupils */
    {0,1,3,3,3,3,1,0}, /* Cheeks */
    {0,0,1,3,3,1,0,0}, /* Neck */
    {0,1,3,3,3,3,1,0}, /* Torso */
    {1,3,3,3,3,3,1,0}, /* Tail curve */
    {1,3,3,3,3,1,0,0},
    {0,1,1,1,1,0,0,0}
};

/* Ultra-fast 3x5 micro-digit font for crisp zero-read HP badges (5 rows x 1 write!) */
static const uint8_t k_micro_dig[10][5] PROGMEM = {
    {7,5,5,5,7}, {2,6,2,2,7}, {7,1,7,4,7}, {7,1,7,1,7}, {5,5,7,1,1},
    {7,4,7,1,7}, {7,4,7,5,7}, {7,1,1,2,2}, {7,5,7,5,7}, {7,5,7,1,7}
};

/* Single-pass atomic Bank 1 -> Bank 0 composite for Grub + HP badge + active arrow
 * over the union of (prev_x, prev_y) and (x, y). Never leaves an erased frame on Bank 0! */
void gw_field_draw_grub_atomic(int16_t x, int16_t y, int16_t prev_x, int16_t prev_y,
                               int8_t facing, uint8_t team, uint8_t active,
                               uint8_t hp, uint8_t walk_anim) {
    int16_t sx = x - 4;
    int16_t sy = y - 10 - (int16_t)(walk_anim & 1u);
    uint8_t team_col = (team == 0u) ? COL_RED : COL_BLUE;
    uint8_t body_col = (team == 0u) ? COL_GRUB_PINK : COL_YELLOW;

    uint8_t digs[3], nd = 0u;
    if (hp >= 100u) { digs[0] = 1u; digs[1] = 0u; digs[2] = 0u; nd = 3u; }
    else if (hp >= 10u) { digs[0] = (uint8_t)(hp / 10u); digs[1] = (uint8_t)(hp % 10u); nd = 2u; }
    else { digs[0] = hp; nd = 1u; }
    uint8_t bw = (uint8_t)(nd * 4u + 2u); /* 6, 10, or 14 px */
    int16_t bx = (int16_t)((x - (int16_t)(bw >> 1)) & ~1);
    if (bx < 0) bx = 0;
    if (bx + (int16_t)bw > GW_WORLD_W) bx = GW_WORLD_W - (int16_t)bw;
    int16_t by0 = sy - 6;
    int16_t ay0 = sy - 9;

    /* Compute union bounding box covering both previous and new grub/HP/arrow */
    int16_t ux0 = x - 8;
    int16_t ux1 = x + 9;
    int16_t uy0 = sy - 10;
    int16_t uy1 = y + 1;
    if (prev_x >= 0) {
        if (prev_x - 8 < ux0) ux0 = prev_x - 8;
        if (prev_x + 9 > ux1) ux1 = prev_x + 9;
        if (prev_y - 21 < uy0) uy0 = prev_y - 21;
        if (prev_y + 1 > uy1) uy1 = prev_y + 1;
    }
    if (ux0 < 0) ux0 = 0;
    if (uy0 < 0) uy0 = 0;
    if (ux1 > GW_WORLD_W) ux1 = GW_WORLD_W;
    if (uy1 > GW_WORLD_H) uy1 = GW_WORLD_H;
    if (ux0 >= ux1 || uy0 >= uy1) return;

    uint16_t xb0 = (uint16_t)(ux0 >> 1);
    uint16_t xb1 = (uint16_t)((ux1 + 1) >> 1);
    if (xb1 > GW_WORLD_STRIDE) xb1 = GW_WORLD_STRIDE;
    uint8_t nb = (uint8_t)(xb1 - xb0);
    if (!nb) return;

    for (int16_t py = uy0; py < uy1; py++) {
        uint16_t off = (uint16_t)((uint16_t)py * GW_WORLD_STRIDE + xb0);
        UosSpiRead(1u, (uint16_t)(GW_CLEAN_ADDR + off), g_row_buf, nb);

        /* 1. Active pointer arrow (2 rows at ay0, ay0 + 1) */
        if (active) {
            if (py == ay0) {
                for (int16_t px = x - 1; px <= x + 1; px++) {
                    if (px < ux0 || px >= ux1) continue;
                    uint8_t bi = (uint8_t)(((uint16_t)px >> 1) - xb0);
                    if (px & 1) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | COL_YELLOW);
                    else        g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | (COL_YELLOW << 4));
                }
            } else if (py == ay0 + 1 && x >= ux0 && x < ux1) {
                uint8_t bi = (uint8_t)(((uint16_t)x >> 1) - xb0);
                if (x & 1) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | COL_WHITE);
                else       g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | (COL_WHITE << 4));
            }
        }

        /* 2. Crisp 3x5 HP badge (5 rows at by0 .. by0 + 4) */
        if (py >= by0 && py < by0 + 5) {
            uint8_t ry = (uint8_t)(py - by0);
            for (uint8_t lx = 0u; lx < bw; lx++) {
                int16_t px = bx + lx;
                if (px < ux0 || px >= ux1) continue;
                uint8_t c = team_col;
                if (lx >= 1u) {
                    uint8_t rel = (uint8_t)(lx - 1u);
                    uint8_t di = (uint8_t)(rel >> 2);
                    uint8_t ci = (uint8_t)(rel & 3u);
                    if (di < nd && ci < 3u) {
                        uint8_t bits = pgm_read_byte(&k_micro_dig[digs[di]][ry]);
                        if (bits & (4u >> ci)) c = COL_WHITE;
                    }
                }
                uint8_t bi = (uint8_t)(((uint16_t)px >> 1) - xb0);
                if (px & 1) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | c);
                else        g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | (uint8_t)(c << 4));
            }
        }

        /* 3. 8x10 Grub sprite (10 rows at sy .. sy + 9) */
        if (py >= sy && py < sy + 10) {
            uint8_t ry = (uint8_t)(py - sy);
            for (uint8_t rx = 0u; rx < 8u; rx++) {
                int16_t px = sx + rx;
                if (px < ux0 || px >= ux1) continue;
                uint8_t src_x = (facing >= 0) ? rx : (uint8_t)(7u - rx);
                uint8_t p = pgm_read_byte(&k_grub_spr[ry][src_x]);
                if (!p) continue;
                if (p == 4u) p = team_col;
                else if (p == 3u) p = body_col;
                uint8_t bi = (uint8_t)(((uint16_t)px >> 1) - xb0);
                if (px & 1) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | p);
                else        g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | (uint8_t)(p << 4));
            }
        }

        UosSpiWrite(0u, (uint16_t)(GW_FIELD_ADDR + off), g_row_buf, nb);
    }
}

void gw_field_draw_crosshair_atomic(int16_t cx, int16_t cy, int16_t prev_cx, int16_t prev_cy) {
    /* If moved far away, restore old crosshair cleanly first */
    if (prev_cx >= 0 && (prev_cx - cx > 12 || cx - prev_cx > 12 || prev_cy - cy > 12 || cy - prev_cy > 12)) {
        gw_overlay_restore_rect(prev_cx - 3, prev_cy - 3, 7u, 7u);
        prev_cx = -1;
    }
    int16_t ux0 = cx - 2, ux1 = cx + 3, uy0 = cy - 2, uy1 = cy + 3;
    if (prev_cx >= 0) {
        if (prev_cx - 2 < ux0) ux0 = prev_cx - 2;
        if (prev_cx + 3 > ux1) ux1 = prev_cx + 3;
        if (prev_cy - 2 < uy0) uy0 = prev_cy - 2;
        if (prev_cy + 3 > uy1) uy1 = prev_cy + 3;
    }
    if (ux0 < 0) ux0 = 0;
    if (uy0 < 0) uy0 = 0;
    if (ux1 > GW_WORLD_W) ux1 = GW_WORLD_W;
    if (uy1 > GW_WORLD_H) uy1 = GW_WORLD_H;
    if (ux0 >= ux1 || uy0 >= uy1) return;
    uint16_t xb0 = (uint16_t)(ux0 >> 1);
    uint16_t xb1 = (uint16_t)((ux1 + 1) >> 1);
    if (xb1 > GW_WORLD_STRIDE) xb1 = GW_WORLD_STRIDE;
    uint8_t nb = (uint8_t)(xb1 - xb0);
    if (!nb) return;
    for (int16_t py = uy0; py < uy1; py++) {
        uint16_t off = (uint16_t)((uint16_t)py * GW_WORLD_STRIDE + xb0);
        UosSpiRead(1u, (uint16_t)(GW_CLEAN_ADDR + off), g_row_buf, nb);
        int16_t px = -1;
        uint8_t c = 0u;
        if (py == cy - 2 || py == cy + 2) { px = cx; c = COL_RED; }
        else if (py == cy) {
            int16_t xs[3] = { cx - 2, cx, cx + 2 };
            uint8_t cs[3] = { COL_RED, COL_YELLOW, COL_RED };
            for (uint8_t k = 0u; k < 3u; k++) {
                if (xs[k] >= ux0 && xs[k] < ux1) {
                    uint8_t bi = (uint8_t)(((uint16_t)xs[k] >> 1) - xb0);
                    if (xs[k] & 1) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | cs[k]);
                    else           g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | (uint8_t)(cs[k] << 4));
                }
            }
        }
        if (px >= ux0 && px < ux1) {
            uint8_t bi = (uint8_t)(((uint16_t)px >> 1) - xb0);
            if (px & 1) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | c);
            else        g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | (uint8_t)(c << 4));
        }
        UosSpiWrite(0u, (uint16_t)(GW_FIELD_ADDR + off), g_row_buf, nb);
    }
}

void gw_field_draw_grub(int16_t x, int16_t y, int8_t facing, uint8_t team,
                        uint8_t active, uint8_t hp, int8_t aim_deg, uint8_t walk_anim) {
    (void)aim_deg;
    gw_overlay_mark_dirty(x - 8, y - 20 - (int16_t)(walk_anim & 1u), 18, 21);
    gw_field_draw_grub_atomic(x, y, -1, -1, facing, team, active, hp, walk_anim);
}

void gw_field_draw_crate(int16_t x, int16_t y, uint8_t kind) {
    /* kind 0 = weapon crate (wood/yellow), 1 = medkit (white/red cross) */
    gw_overlay_mark_dirty(x - 4, y - 8, 9, 9);
    gw_field_rect(x - 3, y - 7, 7, 7, COL_BLACK);
    gw_field_rect(x - 2, y - 6, 5, 5, kind ? COL_WHITE : COL_ORANGE);
    if (kind) {
        gw_field_rect(x, y - 5, 1, 3, COL_RED);
        gw_field_rect(x - 1, y - 4, 3, 1, COL_RED);
    } else {
        gw_field_rect(x - 1, y - 5, 3, 3, COL_YELLOW);
    }
}

void gw_field_draw_barrel(int16_t x, int16_t y) {
    gw_overlay_mark_dirty(x - 4, y - 9, 9, 10);
    gw_field_rect(x - 3, y - 8, 7, 8, COL_BLACK);
    gw_field_rect(x - 2, y - 7, 5, 6, COL_RED);
    gw_field_rect(x - 2, y - 5, 5, 2, COL_YELLOW);
}

void gw_field_draw_mine(int16_t x, int16_t y, uint8_t armed, uint8_t blink) {
    gw_overlay_mark_dirty(x - 3, y - 4, 7, 5);
    gw_field_rect(x - 2, y - 3, 5, 3, COL_BLACK);
    gw_field_rect(x - 1, y - 2, 3, 2, COL_STEEL);
    gw_field_put_px(x, y - 3, (armed && blink) ? COL_RED : (armed ? COL_ORANGE : COL_GREEN));
}

void gw_field_draw_water(uint8_t water_y, uint8_t anim_tick, uint16_t cam_x_px) {
    if (water_y >= GW_WORLD_H) return;
    /* Fast 2-row animated foam crest on visible 160px viewport slice */
    uint16_t xb0 = (uint16_t)(cam_x_px >> 1);
    uint8_t nb = GW_HUD_STRIDE; /* 80 bytes = 160 visible px */
    for (uint8_t dy = 0u; dy < 2u && (uint16_t)(water_y + dy) < GW_WORLD_H; dy++) {
        uint8_t y = (uint8_t)(water_y + dy);
        uint8_t phase = (uint8_t)((anim_tick >> 2) + dy * 2u);
        for (uint8_t i = 0u; i < nb; i++) {
            uint8_t wave = (uint8_t)(((i + phase) & 3u) == 0u);
            g_row_buf[i] = wave ? ((COL_WHITE << 4) | COL_WATER) : pack2(COL_WATER);
        }
        uint16_t addr = (uint16_t)(GW_FIELD_ADDR + (uint16_t)y * GW_WORLD_STRIDE + xb0);
        UosSpiWrite(0u, addr, g_row_buf, nb);
    }
}

void gw_panel_rect(int16_t vx, int16_t vy, uint8_t w, uint8_t h, uint8_t fill, uint8_t border) {
    int16_t wx = (int16_t)((uint16_t)gw_cam_x_bytes << 1) + vx;
    int16_t wy = (int16_t)gw_cam_y + vy;
    gw_overlay_mark_dirty(wx, wy, w, h);
    if (w < 2u || h < 2u) {
        gw_field_rect(wx, wy, w, h, border);
        return;
    }
    /* Fast single-pass border + interior (zero double-fill flash!) */
    gw_field_rect(wx, wy, w, 1u, border);
    gw_field_rect(wx, (int16_t)(wy + h - 1u), w, 1u, border);
    gw_field_rect(wx + 1, wy + 1, (uint8_t)(w - 2u), (uint8_t)(h - 2u), fill);
    gw_field_rect(wx, wy + 1, 1u, (uint8_t)(h - 2u), border);
    gw_field_rect((int16_t)(wx + w - 1u), wy + 1, 1u, (uint8_t)(h - 2u), border);
}

void gw_panel_text(int16_t vx, int16_t vy, const char *s, uint8_t fg, uint8_t bg) {
    int16_t wx = (int16_t)((uint16_t)gw_cam_x_bytes << 1) + vx;
    int16_t wy = (int16_t)gw_cam_y + vy;
    gw_field_text(wx, wy, s, fg, bg);
}

void gw_panel_text_p(int16_t vx, int16_t vy, const char *pgm_s, uint8_t fg, uint8_t bg) {
    int16_t wx = (int16_t)((uint16_t)gw_cam_x_bytes << 1) + vx;
    int16_t wy = (int16_t)gw_cam_y + vy;
    gw_field_text_p(wx, wy, pgm_s, fg, bg);
}
