/*
 * pool_3d_render.c - 256-color ESP8266 Coprocessor 3D Billiards Scene Builder.
 *
 * Uses COPROC_FB_OP_TRI_TEX (mahogany wood + emerald baize felt),
 * COPROC_FB_OP_GRAD_RECT, COPROC_FB_OP_BLEND_STATE (ALPHA50/ALPHA25),
 * COPROC_FB_OP_SPHERE_Z (16 true 3D rolling glossy billiard balls),
 * COPROC_FB_OP_LINE / CIRCLE / GLYPH_RUN — zero Z-buffer RAM needed thanks to
 * exact back-to-front painter sorting of the 16 spheres!
 */
#include "pool_3d_render.h"
#include "pool_coproc_link.h"
#include "../network/vendor/uzenet_coproc.h"
#include <string.h>

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

/* Quarter-wave sine table (0..64 -> 0..127) for smooth 256-step 360-deg orbit */
static const uint8_t kSin64[65] PROGMEM = {
      0,  3,  6,  9, 12, 16, 19, 22, 25, 28, 31, 34, 37, 40, 43, 46,
     49, 51, 54, 57, 60, 63, 65, 68, 71, 73, 76, 78, 81, 83, 85, 88,
     90, 92, 94, 96, 98,100,102,104,106,107,109,111,112,113,115,116,
    117,118,120,121,122,122,123,124,125,125,126,126,126,127,127,127,127
};

static int8_t sin256(uint8_t a) {
    uint8_t q = (uint8_t)(a & 63u);
    if (a < 64u)  return (int8_t)pgm_read_byte(&kSin64[q]);
    if (a < 128u) return (int8_t)pgm_read_byte(&kSin64[64u - q]);
    if (a < 192u) return (int8_t)-(int8_t)pgm_read_byte(&kSin64[q]);
    return (int8_t)-(int8_t)pgm_read_byte(&kSin64[64u - q]);
}

static inline int8_t cos256(uint8_t a) {
    return sin256((uint8_t)(a + 64u));
}

/* Authentic 256-color RGB332 billiard ball colors (index 0=cue, 1..7=solids, 8=black, 9..15=stripes) */
static const uint8_t kBallRgb332[16] PROGMEM = {
    RGB332(7, 7, 3), /* 0:  Cue (ivory white) */
    RGB332(7, 6, 0), /* 1:  Yellow */
    RGB332(0, 2, 3), /* 2:  Royal Blue */
    RGB332(7, 1, 0), /* 3:  Crimson Red */
    RGB332(4, 1, 3), /* 4:  Royal Purple */
    RGB332(7, 3, 0), /* 5:  Tangerine Orange */
    RGB332(0, 5, 1), /* 6:  Forest Green */
    RGB332(5, 0, 1), /* 7:  Burgundy Maroon */
    0x00u,           /* 8:  Jet Black */
    RGB332(7, 6, 0), /* 9:  Yellow stripe */
    RGB332(0, 2, 3), /* 10: Blue stripe */
    RGB332(7, 1, 0), /* 11: Red stripe */
    RGB332(4, 1, 3), /* 12: Purple stripe */
    RGB332(7, 3, 0), /* 13: Orange stripe */
    RGB332(0, 5, 1), /* 14: Green stripe */
    RGB332(5, 0, 1)  /* 15: Maroon stripe */
};

/* Command batch builder reusing g_shared_scratch[384].
 * Cap each FB_DRAW batch to 96 B (6 B hdr + 96 B = 102 B <= 128 B ESP8266
 * hardware UART0 RX FIFO!) so real ESP8266 never drops bytes at 894,886 bps. */
#define OP_BUF_CAP 96u
#define g_op_buf   g_shared_scratch
static uint16_t g_op_len = 0u;
static int16_t  g_band_y = 0;
static uint8_t  g_band_h = VIEW_H;

void pool_3d_set_band(int16_t y_off, uint8_t band_h) {
    g_band_y = y_off;
    g_band_h = band_h ? band_h : VIEW_H;
}

static void op_begin(void) { g_op_len = 0u; }

static uint8_t op_flush(void) {
    if (g_op_len == 0u) return 1u;
    uint8_t ok = pool_coproc_fb_draw(g_op_buf, g_op_len);
    g_op_len = 0u;
    return ok;
}

static void op_emit(const void *data, uint16_t len) {
    if (g_op_len + len > OP_BUF_CAP) (void)op_flush();
    if (len <= OP_BUF_CAP) {
        memcpy(g_op_buf + g_op_len, data, len);
        g_op_len = (uint16_t)(g_op_len + len);
    }
}

static void op_blend(uint8_t mode) {
    coproc_fb_op_blend_state_t b = { COPROC_FB_OP_BLEND_STATE, mode, 0u, 0u };
    op_emit(&b, sizeof(b));
}

static void op_grad(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t c0, uint8_t c1, uint8_t flags) {
    int16_t by = (int16_t)(y - g_band_y);
    if (by >= (int16_t)g_band_h || by + (int16_t)h <= 0) return;
    coproc_fb_op_grad_rect_t g = { COPROC_FB_OP_GRAD_RECT, flags, x, by, w, h, c0, c1 };
    op_emit(&g, sizeof(g));
}

static void op_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t col) {
    int16_t by = (int16_t)(y - g_band_y);
    if (by >= (int16_t)g_band_h || by + (int16_t)h <= 0) return;
    coproc_fb_op_rect_t r = { COPROC_FB_OP_RECT, col, x, by, w, h };
    op_emit(&r, sizeof(r));
}

static void op_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col) {
    int16_t by0 = (int16_t)(y0 - g_band_y), by1 = (int16_t)(y1 - g_band_y);
    if ((by0 < 0 && by1 < 0) || (by0 >= (int16_t)g_band_h && by1 >= (int16_t)g_band_h)) return;
    coproc_fb_op_line_t l = { COPROC_FB_OP_LINE, col, x0, by0, x1, by1 };
    op_emit(&l, sizeof(l));
}

static void op_tri(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t col) {
    int16_t by0 = (int16_t)(y0 - g_band_y), by1 = (int16_t)(y1 - g_band_y), by2 = (int16_t)(y2 - g_band_y);
    if ((by0 < 0 && by1 < 0 && by2 < 0) ||
        (by0 >= (int16_t)g_band_h && by1 >= (int16_t)g_band_h && by2 >= (int16_t)g_band_h)) return;
    coproc_fb_op_tri_t t = { COPROC_FB_OP_TRI_FLAT, col, x0, by0, x1, by1, x2, by2 };
    op_emit(&t, sizeof(t));
}

static void op_quad(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                    int16_t x2, int16_t y2, int16_t x3, int16_t y3, uint8_t col) {
    op_tri(x0, y0, x1, y1, x2, y2, col);
    op_tri(x0, y0, x2, y2, x3, y3, col);
}

static void op_tri_tex(uint8_t slot,
                       int16_t x0, int16_t y0, uint8_t u0, uint8_t v0,
                       int16_t x1, int16_t y1, uint8_t u1, uint8_t v1,
                       int16_t x2, int16_t y2, uint8_t u2, uint8_t v2) {
    int16_t by0 = (int16_t)(y0 - g_band_y), by1 = (int16_t)(y1 - g_band_y), by2 = (int16_t)(y2 - g_band_y);
    if ((by0 < 0 && by1 < 0 && by2 < 0) ||
        (by0 >= (int16_t)g_band_h && by1 >= (int16_t)g_band_h && by2 >= (int16_t)g_band_h)) return;
    coproc_fb_op_tri_tex_t t = {
        COPROC_FB_OP_TRI_TEX, slot, 0u, 16u, 16u, 16u, 0u, 0u,
        COPROC_TRITEX_FLAG_WRAP, 0u,
        x0, by0, x1, by1, x2, by2, u0, v0, u1, v1, u2, v2
    };
    op_emit(&t, sizeof(t));
}

static void op_quad_tex(uint8_t slot,
                        int16_t x0, int16_t y0, uint8_t u0, uint8_t v0,
                        int16_t x1, int16_t y1, uint8_t u1, uint8_t v1,
                        int16_t x2, int16_t y2, uint8_t u2, uint8_t v2,
                        int16_t x3, int16_t y3, uint8_t u3, uint8_t v3) {
    op_tri_tex(slot, x0, y0, u0, v0, x1, y1, u1, v1, x2, y2, u2, v2);
    op_tri_tex(slot, x0, y0, u0, v0, x2, y2, u2, v2, x3, y3, u3, v3);
}

static void op_circle(int16_t cx, int16_t cy, uint8_t r, uint8_t col, uint8_t outline) {
    int16_t by = (int16_t)(cy - g_band_y);
    if (by - (int16_t)r >= (int16_t)g_band_h || by + (int16_t)r < 0) return;
    coproc_fb_op_circle_t c = { COPROC_FB_OP_CIRCLE, col, outline, r, cx, by };
    op_emit(&c, sizeof(c));
}

static void op_sphere_emit(coproc_fb_op_sphere_z_t *sp) {
    sp->cy = (int16_t)(sp->cy - g_band_y);
    int16_t margin = (int16_t)sp->radius + 8;
    if (sp->cy - margin >= (int16_t)g_band_h || sp->cy + margin < 0) return;
    op_emit(sp, sizeof(*sp));
}

static void op_text_P(int16_t x, int16_t y, const char *ps, uint8_t fg) {
    int16_t by = (int16_t)(y - g_band_y);
    if (by >= (int16_t)g_band_h || by + 8 <= 0) return;
    uint8_t len = 0u;
    while (pgm_read_byte(ps + len) && len < 44u) len++;
    if (!len) return;
    uint16_t tot = (uint16_t)(sizeof(coproc_fb_op_glyph_run_t) + len);
    if (g_op_len + tot > OP_BUF_CAP) (void)op_flush();
    coproc_fb_op_glyph_run_t gr = {
        COPROC_FB_OP_GLYPH_RUN, UCP_SLOT_FONT, fg, 0u,
        4u, 8u, 4u, 32u, 8u, 0u, x, by, len
    };
    op_emit(&gr, sizeof(gr));
    for (uint8_t i = 0; i < len; i++) {
        uint8_t ch = pgm_read_byte(ps + i);
        if (ch >= 'a' && ch <= 'z') ch = (uint8_t)(ch - 'a' + 'A');
        if (ch < 32u || ch > 95u) ch = 32u;
        op_emit(&ch, 1u);
    }
}

static void op_text(int16_t x, int16_t y, const char *s, uint8_t fg) {
    int16_t by = (int16_t)(y - g_band_y);
    if (by >= (int16_t)g_band_h || by + 8 <= 0) return;
    uint8_t len = 0u;
    while (s[len] && len < 44u) len++;
    if (!len) return;
    uint16_t tot = (uint16_t)(sizeof(coproc_fb_op_glyph_run_t) + len);
    if (g_op_len + tot > OP_BUF_CAP) (void)op_flush();
    coproc_fb_op_glyph_run_t gr = {
        COPROC_FB_OP_GLYPH_RUN, UCP_SLOT_FONT, fg, 0u,
        4u, 8u, 4u, 32u, 8u, 0u, x, by, len
    };
    op_emit(&gr, sizeof(gr));
    for (uint8_t i = 0; i < len; i++) {
        uint8_t ch = (uint8_t)s[i];
        if (ch >= 'a' && ch <= 'z') ch = (uint8_t)(ch - 'a' + 'A');
        if (ch < 32u || ch > 95u) ch = 32u;
        op_emit(&ch, 1u);
    }
}

/* ==================== 3D Camera Projection ==================== */
typedef struct {
    int8_t  cy, sy;      /* cos(yaw), sin(yaw) Q7 */
    int8_t  cp, sp;      /* cos(pitch), sin(pitch) Q7 */
    int16_t cam_dist;    /* distance from table center */
    int16_t focal;       /* perspective focal length */
    int16_t vp_cy;       /* screen center Y */
} Cam3d;

static void cam_setup(Cam3d *c, uint8_t yaw, uint8_t pitch_mode) {
    c->cy = cos256(yaw);
    c->sy = sin256(yaw);
    /* Smooth adaptive zoom: when looking lengthwise (yaw near 64/192), pull slightly back */
    int16_t abs_s = (c->sy < 0) ? (int16_t)-c->sy : (int16_t)c->sy;
    if (pitch_mode == 1u) {
        /* Pro Low-Angle */
        c->cp = 114; c->sp = 56;
        c->cam_dist = (int16_t)(215 + ((abs_s * 50) >> 7));
        c->focal    = 196;
        c->vp_cy    = 47;
    } else if (pitch_mode == 2u) {
        /* High Overhead Tactical */
        c->cp = 44; c->sp = 119;
        c->cam_dist = (int16_t)(235 + ((abs_s * 65) >> 7));
        c->focal    = 192;
        c->vp_cy    = 42;
    } else {
        /* Classic Broadcast 3D */
        c->cp = 98; c->sp = 81;
        c->cam_dist = (int16_t)(210 + ((abs_s * 58) >> 7));
        c->focal    = 188;
        c->vp_cy    = 44;
    }
}

/* World coords: wx in [-98..98], wy in [-50..50], wz = height above felt (+up) */
static void cam_proj(const Cam3d *c, int16_t wx, int16_t wy, int16_t wz,
                     int16_t *sx, int16_t *sy, int16_t *cz_out) {
    int16_t rx = (int16_t)(((int32_t)wx * c->cy - (int32_t)wy * c->sy) >> 7);
    int16_t ry = (int16_t)(((int32_t)wx * c->sy + (int32_t)wy * c->cy) >> 7);
    int16_t ey = (int16_t)((((int32_t)ry * c->sp) >> 7) - (((int32_t)wz * c->cp) >> 7));
    int16_t ez = (int16_t)(c->cam_dist - (((int32_t)ry * c->cp) >> 7) - (((int32_t)wz * c->sp) >> 7));
    if (ez < 56) ez = 56;
    *sx = (int16_t)(96 + ((int32_t)rx * c->focal) / ez);
    *sy = (int16_t)(c->vp_cy + ((int32_t)ey * c->focal) / ez);
    if (cz_out) *cz_out = ez;
}

/* Draw a 3D vertical apron/cushion quad only if front-facing (signed screen area) */
static void draw_front_quad(const Cam3d *c,
                            int16_t ax, int16_t ay, int16_t az,
                            int16_t bx, int16_t by, int16_t bz,
                            int16_t cx, int16_t cy, int16_t cz,
                            int16_t dx, int16_t dy, int16_t dz,
                            uint8_t col, uint8_t use_wood_tex) {
    int16_t x0, y0, x1, y1, x2, y2, x3, y3;
    cam_proj(c, ax, ay, az, &x0, &y0, 0);
    cam_proj(c, bx, by, bz, &x1, &y1, 0);
    cam_proj(c, cx, cy, cz, &x2, &y2, 0);
    cam_proj(c, dx, dy, dz, &x3, &y3, 0);
    int32_t cross = (int32_t)(x1 - x0) * (y2 - y0) - (int32_t)(y1 - y0) * (x2 - x0);
    if (cross <= 0) return;
    if (use_wood_tex) {
        op_quad_tex(UCP_SLOT_WOOD, x0, y0, 0, 0, x1, y1, 64, 0, x2, y2, 64, 16, x3, y3, 0, 16);
    } else {
        op_quad(x0, y0, x1, y1, x2, y2, x3, y3, col);
    }
}

uint8_t pool_3d_render_table(const Ball *balls, uint8_t ball_count,
                             const Pool3dViewState *view) {
    Cam3d cam;
    cam_setup(&cam, view->yaw, view->pitch_mode);

    op_begin();

    /* 1. Moody pool-hall room backdrop gradient */
    op_blend(COPROC_BLEND_REPLACE);
    op_grad(0, 0, VIEW_W, VIEW_H, RGB332(0, 0, 1), RGB332(1, 0, 1), COPROC_GRAD_FLAG_DITHER);

    /* Table dimensions in centered world units (felt: +-88 x +-40, rail outer: +-98 x +-50) */
    const int16_t FX = 88, FY = 40;
    const int16_t OX = 98, OY = 50;
    const int16_t RL = 4;    /* rail top height */
    const int16_t AP = -10;  /* outer apron skirt bottom */

    /* 2. Soft floor shadow under table */
    {
        int16_t sx0, sy0, sx1, sy1, sx2, sy2, sx3, sy3;
        cam_proj(&cam, -OX - 4, -OY - 4, AP - 2, &sx0, &sy0, 0);
        cam_proj(&cam,  OX + 4, -OY - 4, AP - 2, &sx1, &sy1, 0);
        cam_proj(&cam,  OX + 4,  OY + 4, AP - 2, &sx2, &sy2, 0);
        cam_proj(&cam, -OX - 4,  OY + 4, AP - 2, &sx3, &sy3, 0);
        op_blend(COPROC_BLEND_ALPHA50);
        op_quad(sx0, sy0, sx1, sy1, sx2, sy2, sx3, sy3, 0x00u);
        op_blend(COPROC_BLEND_REPLACE);
    }

    /* 3. Outer mahogany wood skirts (3D thickness, backface-culled!) */
    draw_front_quad(&cam, -OX,  OY, RL,   OX,  OY, RL,   OX,  OY, AP,  -OX,  OY, AP, RGB332(3,1,0), 0);
    draw_front_quad(&cam,  OX, -OY, RL,  -OX, -OY, RL,  -OX, -OY, AP,   OX, -OY, AP, RGB332(2,1,0), 0);
    draw_front_quad(&cam,  OX,  OY, RL,   OX, -OY, RL,   OX, -OY, AP,   OX,  OY, AP, RGB332(2,1,0), 0);
    draw_front_quad(&cam, -OX, -OY, RL,  -OX,  OY, RL,  -OX,  OY, AP,  -OX, -OY, AP, RGB332(3,1,0), 0);

    /* 4. Top mahogany wood rail deck (4 textured strips around felt) */
    {
        int16_t ox0, oy0, ox1, oy1, ox2, oy2, ox3, oy3;
        int16_t ix0, iy0, ix1, iy1, ix2, iy2, ix3, iy3;
        cam_proj(&cam, -OX, -OY, RL, &ox0, &oy0, 0);
        cam_proj(&cam,  OX, -OY, RL, &ox1, &oy1, 0);
        cam_proj(&cam,  OX,  OY, RL, &ox2, &oy2, 0);
        cam_proj(&cam, -OX,  OY, RL, &ox3, &oy3, 0);
        cam_proj(&cam, -FX, -FY, RL, &ix0, &iy0, 0);
        cam_proj(&cam,  FX, -FY, RL, &ix1, &iy1, 0);
        cam_proj(&cam,  FX,  FY, RL, &ix2, &iy2, 0);
        cam_proj(&cam, -FX,  FY, RL, &ix3, &iy3, 0);

        /* North, South, East, West rich mahogany rails (clean shaded planes for crisp CCC) */
        op_quad(ox0, oy0, ox1, oy1, ix1, iy1, ix0, iy0, RGB332(5, 2, 0));
        op_quad(ix3, iy3, ix2, iy2, ox2, oy2, ox3, oy3, RGB332(4, 1, 0));
        op_quad(ox0, oy0, ix0, iy0, ix3, iy3, ox3, oy3, RGB332(5, 1, 0));
        op_quad(ix1, iy1, ox1, oy1, ox2, oy2, ix2, iy2, RGB332(3, 1, 0));

        /* Brass outer trim bevel lines */
        op_line(ox0, oy0, ox1, oy1, RGB332(7, 5, 1));
        op_line(ox1, oy1, ox2, oy2, RGB332(5, 3, 0));
        op_line(ox2, oy2, ox3, oy3, RGB332(6, 4, 1));
        op_line(ox3, oy3, ox0, oy0, RGB332(5, 3, 0));
    }

    /* 5. Ivory diamond sights along all 4 rails */
    {
        static const int8_t kDimX[6] PROGMEM = { -66, -44, -22, 22, 44, 66 };
        static const int8_t kDimY[3] PROGMEM = { -20, 0, 20 };
        for (uint8_t i = 0; i < 6u; i++) {
            int16_t dx = (int8_t)pgm_read_byte(&kDimX[i]);
            int16_t sx, sy;
            cam_proj(&cam, dx, -FY - 5, RL, &sx, &sy, 0);
            op_rect(sx, sy, 2, 1, RGB332(7, 7, 2));
            cam_proj(&cam, dx,  FY + 5, RL, &sx, &sy, 0);
            op_rect(sx, sy, 2, 1, RGB332(7, 7, 2));
        }
        for (uint8_t i = 0; i < 3u; i++) {
            int16_t dy = (int8_t)pgm_read_byte(&kDimY[i]);
            int16_t sx, sy;
            cam_proj(&cam, -FX - 5, dy, RL, &sx, &sy, 0);
            op_rect(sx, sy, 2, 1, RGB332(7, 7, 2));
            cam_proj(&cam,  FX + 5, dy, RL, &sx, &sy, 0);
            op_rect(sx, sy, 2, 1, RGB332(7, 7, 2));
        }
    }

    /* 6. Silky tournament emerald baize felt + overhead pool-lamp spotlight glow */
    {
        int16_t fx0, fy0, fx1, fy1, fx2, fy2, fx3, fy3;
        cam_proj(&cam, -FX, -FY, 0, &fx0, &fy0, 0);
        cam_proj(&cam,  FX, -FY, 0, &fx1, &fy1, 0);
        cam_proj(&cam,  FX,  FY, 0, &fx2, &fy2, 0);
        cam_proj(&cam, -FX,  FY, 0, &fx3, &fy3, 0);
        op_quad(fx0, fy0, fx1, fy1, fx2, fy2, fx3, fy3, RGB332(0, 4, 0));

        /* Warm overhead lamp center pool-of-light highlight */
        int16_t lx0, ly0, lx1, ly1, lx2, ly2, lx3, ly3;
        cam_proj(&cam, -58, -24, 0, &lx0, &ly0, 0);
        cam_proj(&cam,  58, -24, 0, &lx1, &ly1, 0);
        cam_proj(&cam,  58,  24, 0, &lx2, &ly2, 0);
        cam_proj(&cam, -58,  24, 0, &lx3, &ly3, 0);
        op_quad(lx0, ly0, lx1, ly1, lx2, ly2, lx3, ly3, RGB332(0, 5, 0));

        /* Headstring baulk line & foot spot */
        int16_t hx0, hy0, hx1, hy1, fpx, fpy;
        cam_proj(&cam, -44, -FY + 2, 0, &hx0, &hy0, 0);
        cam_proj(&cam, -44,  FY - 2, 0, &hx1, &hy1, 0);
        op_blend(COPROC_BLEND_ALPHA25);
        op_line(hx0, hy0, hx1, hy1, RGB332(5, 7, 2));
        op_blend(COPROC_BLEND_REPLACE);
        cam_proj(&cam, 44, 0, 0, &fpx, &fpy, 0);
        op_rect(fpx, fpy, 2, 2, RGB332(6, 7, 2));
    }

    /* 7. Inner beveled green cushion walls (backface-culled so only visible inner walls draw) */
    draw_front_quad(&cam, -FX, -FY, RL,   FX, -FY, RL,   FX, -FY, 0,  -FX, -FY, 0, RGB332(0,3,0), 0);
    draw_front_quad(&cam,  FX,  FY, RL,  -FX,  FY, RL,  -FX,  FY, 0,   FX,  FY, 0, RGB332(0,2,0), 0);
    draw_front_quad(&cam, -FX,  FY, RL,  -FX, -FY, RL,  -FX, -FY, 0,  -FX,  FY, 0, RGB332(0,3,1), 0);
    draw_front_quad(&cam,  FX, -FY, RL,   FX,  FY, RL,   FX,  FY, 0,   FX, -FY, 0, RGB332(0,2,0), 0);

    /* 8. Six recessed leather/brass pockets */
    {
        static const int8_t kPkX[6] PROGMEM = { -88,   0,  88, -88,   0,  88 };
        static const int8_t kPkY[6] PROGMEM = { -40, -42, -40,  40,  42,  40 };
        for (uint8_t p = 0; p < 6u; p++) {
            int16_t px = (int8_t)pgm_read_byte(&kPkX[p]);
            int16_t py = (int8_t)pgm_read_byte(&kPkY[p]);
            int16_t sx, sy, cz;
            cam_proj(&cam, px, py, 1, &sx, &sy, &cz);
            uint8_t pr = (uint8_t)((6 * (int32_t)cam.focal) / cz);
            if (pr < 3u) pr = 3u;
            if (pr > 7u) pr = 7u;
            /* Brass outer pocket rim + deep black pocket mouth */
            op_circle(sx, sy, (uint8_t)(pr + 1u), RGB332(5, 3, 0), 1u);
            op_circle(sx, sy, pr, 0x00u, 0u);
            if (view->call_pocket == p) {
                uint8_t ring_col = (view->frame_tick & 8u) ? RGB332(7, 7, 1) : RGB332(7, 4, 0);
                op_circle(sx, sy, (uint8_t)(pr + 2u), ring_col, 1u);
            }
        }
    }

    /* 9. Aim laser & ghost cue ball (drawn on felt BEFORE balls) */
    if (view->show_aim && ball_count > 0u && !balls[0].pocketed) {
        int16_t cwx = (int16_t)(FX_TO_INT(balls[0].x) - (TABLE_W / 2));
        int16_t cwy = (int16_t)(FX_TO_INT(balls[0].y) - (TABLE_H / 2));
        /* Convert 0..359 deg -> 0..255 angle */
        uint8_t a256 = (uint8_t)(((uint32_t)view->aim_deg * 256u + 180u) / 360u);
        int16_t dx = cos256(a256);
        int16_t dy = sin256(a256);

        /* Ray-march in 3-unit steps to find first ball or cushion hit */
        int16_t best_t = 160;
        uint8_t hit_ball = 0xFFu;
        for (int16_t t = 6; t <= 160; t += 3) {
            int16_t rx = (int16_t)(cwx + ((int32_t)dx * t >> 7));
            int16_t ry = (int16_t)(cwy + ((int32_t)dy * t >> 7));
            if (rx <= -(FX - 4) || rx >= (FX - 4) || ry <= -(FY - 4) || ry >= (FY - 4)) {
                best_t = t;
                break;
            }
            for (uint8_t i = 1u; i < ball_count; i++) {
                if (balls[i].pocketed) continue;
                int16_t bx = (int16_t)(FX_TO_INT(balls[i].x) - (TABLE_W / 2));
                int16_t by = (int16_t)(FX_TO_INT(balls[i].y) - (TABLE_H / 2));
                int16_t ex = (int16_t)(rx - bx);
                int16_t ey = (int16_t)(ry - by);
                if (ex > -9 && ex < 9 && ey > -9 && ey < 9 &&
                    (int32_t)ex * ex + (int32_t)ey * ey <= 68) {
                    best_t = t;
                    hit_ball = i;
                    goto ray_done;
                }
            }
        }
ray_done:;
        int16_t gwx = (int16_t)(cwx + ((int32_t)dx * best_t >> 7));
        int16_t gwy = (int16_t)(cwy + ((int32_t)dy * best_t >> 7));
        int16_t p0x, p0y, p1x, p1y, gcz;
        cam_proj(&cam, cwx, cwy, 3, &p0x, &p0y, 0);
        cam_proj(&cam, gwx, gwy, 3, &p1x, &p1y, &gcz);
        op_blend(COPROC_BLEND_ALPHA50);
        op_line(p0x, p0y, p1x, p1y, RGB332(7, 7, 3));
        uint8_t gr = (uint8_t)((4 * (int32_t)cam.focal) / gcz);
        if (gr < 2u) gr = 2u;
        if (gr > 6u) gr = 6u;
        op_circle(p1x, p1y, gr, RGB332(7, 7, 3), 1u);
        /* Object-ball deflection guide line when aiming at a target ball */
        if (hit_ball != 0xFFu) {
            int16_t bx = (int16_t)(FX_TO_INT(balls[hit_ball].x) - (TABLE_W / 2));
            int16_t by = (int16_t)(FX_TO_INT(balls[hit_ball].y) - (TABLE_H / 2));
            int16_t tx = (int16_t)(bx + (bx - gwx) * 3);
            int16_t ty = (int16_t)(by + (by - gwy) * 3);
            int16_t b0x, b0y, b1x, b1y;
            cam_proj(&cam, bx, by, 3, &b0x, &b0y, 0);
            cam_proj(&cam, tx, ty, 3, &b1x, &b1y, 0);
            op_line(b0x, b0y, b1x, b1y, RGB332(7, 6, 0));
        }
        op_blend(COPROC_BLEND_REPLACE);
    }

    /* 10. Sort all active balls back-to-front by camera depth Z and draw via COPROC_FB_OP_SPHERE_Z! */
    typedef struct {
        uint8_t idx;
        int16_t sx, sy, cz;
    } BallSort;
    BallSort order[16];
    uint8_t nvis = 0u;
    for (uint8_t i = 0; i < ball_count && i < 16u; i++) {
        if (balls[i].pocketed && balls[i].drop_t == 0u) continue;
        int16_t wx = (int16_t)(FX_TO_INT(balls[i].x) - (TABLE_W / 2));
        int16_t wy = (int16_t)(FX_TO_INT(balls[i].y) - (TABLE_H / 2));
        int16_t wz = (int16_t)(4 + (balls[i].z_q8 >> 8));
        if (balls[i].pocketed) wz = (int16_t)(wz - (int16_t)(balls[i].drop_t >> 1));
        int16_t sx, sy, cz;
        cam_proj(&cam, wx, wy, wz, &sx, &sy, &cz);
        order[nvis].idx = i;
        order[nvis].sx  = sx;
        order[nvis].sy  = sy;
        order[nvis].cz  = cz;
        nvis++;
    }
    /* Insertion sort descending by cz (farthest first -> exact painter's order!) */
    for (uint8_t i = 1u; i < nvis; i++) {
        BallSort key = order[i];
        int8_t j = (int8_t)(i - 1u);
        while (j >= 0 && order[j].cz < key.cz) {
            order[j + 1] = order[j];
            j--;
        }
        order[j + 1] = key;
    }

    for (uint8_t k = 0; k < nvis; k++) {
        const Ball *b = &balls[order[k].idx];
        uint8_t num = b->number & 15u;
        uint8_t rpx = (uint8_t)((4 * (int32_t)cam.focal + (order[k].cz >> 1)) / order[k].cz);
        if (b->pocketed && b->drop_t < 16u) {
            uint8_t shrink = (uint8_t)((18u - b->drop_t) >> 2);
            rpx = (rpx > shrink + 2u) ? (uint8_t)(rpx - shrink) : 2u;
        }
        if (rpx < 3u) rpx = 3u;
        if (rpx > 9u) rpx = 9u;

        /* Ball-in-hand cue highlight ring */
        if (order[k].idx == 0u && view->ball_in_hand) {
            uint8_t hc = (view->frame_tick & 8u) ? RGB332(7, 7, 1) : RGB332(2, 7, 3);
            op_circle(order[k].sx, order[k].sy, (uint8_t)(rpx + 2u), hc, 1u);
        }

        /* Rotate world spin normal (b->nx, b->ny, b->nz) into camera/screen space */
        int16_t wnx = (int16_t)(b->nx >> 9); /* Q0.16 -> Q0.7 (-128..127) */
        int16_t wny = (int16_t)(b->ny >> 9);
        int16_t wnz = (int16_t)(b->nz >> 9);
        int16_t rnx = (int16_t)(((int32_t)wnx * cam.cy - (int32_t)wny * cam.sy) >> 7);
        int16_t rny = (int16_t)(((int32_t)wnx * cam.sy + (int32_t)wny * cam.cy) >> 7);
        int16_t snx = rnx;
        int16_t sny = (int16_t)((((int32_t)rny * cam.sp) >> 7) - (((int32_t)wnz * cam.cp) >> 7));
        int16_t snz = (int16_t)((((int32_t)rny * cam.cp) >> 7) + (((int32_t)wnz * cam.sp) >> 7));
        if (snx < -127) snx = -127; else if (snx > 127) snx = 127;
        if (sny < -127) sny = -127; else if (sny > 127) sny = 127;
        if (snz < -127) snz = -127; else if (snz > 127) snz = 127;

        uint8_t flags = COPROC_SPHERE_FLAG_SPECULAR | COPROC_SPHERE_FLAG_DITHER;
        uint8_t alt_col = RGB332(7, 7, 3);
        if (!b->pocketed) flags |= COPROC_SPHERE_FLAG_SHADOW;
        if (num == 0u) {
            flags |= COPROC_SPHERE_FLAG_CUE_DOTS;
            alt_col = RGB332(7, 0, 0); /* Pro-cup red spin dots! */
        } else if (b->kind == BALL_STRIPE) {
            flags |= COPROC_SPHERE_FLAG_STRIPE;
        } else {
            flags |= COPROC_SPHERE_FLAG_SPOT;
        }

        int8_t jump_px = (int8_t)(b->z_q8 >> 8);
        coproc_fb_op_sphere_z_t sp;
        sp.op         = COPROC_FB_OP_SPHERE_Z;
        sp.base_color = pgm_read_byte(&kBallRgb332[num]);
        sp.alt_color  = alt_col;
        sp.flags      = flags;
        sp.cx         = order[k].sx;
        sp.cy         = order[k].sy;
        sp.radius     = rpx;
        sp.depth      = 0u;
        sp.ax         = (int8_t)snx;
        sp.ay         = (int8_t)sny;
        sp.az         = (int8_t)snz;
        sp.lx         = -32;
        sp.ly         = -54;
        sp.lz         = 110;
        sp.sh_dx      = (int8_t)(2 + (jump_px >> 1));
        sp.sh_dy      = (int8_t)(2 + jump_px);
        op_sphere_emit(&sp);
    }

    /* 11. 3D Tapered Cue Stick (behind cue ball along shot line) */
    if (view->show_aim && ball_count > 0u && !balls[0].pocketed) {
        int16_t cwx = (int16_t)(FX_TO_INT(balls[0].x) - (TABLE_W / 2));
        int16_t cwy = (int16_t)(FX_TO_INT(balls[0].y) - (TABLE_H / 2));
        uint8_t a256 = (uint8_t)(((uint32_t)view->aim_deg * 256u + 180u) / 360u);
        int16_t dx = cos256(a256);
        int16_t dy = sin256(a256);
        int16_t back0 = (int16_t)(8 + view->pullback_px);
        int16_t back1 = (int16_t)(back0 + 36);
        int16_t back2 = (int16_t)(back0 + 68);

        int16_t t0x = (int16_t)(cwx - ((int32_t)dx * back0 >> 7));
        int16_t t0y = (int16_t)(cwy - ((int32_t)dy * back0 >> 7));
        int16_t t1x = (int16_t)(cwx - ((int32_t)dx * back1 >> 7));
        int16_t t1y = (int16_t)(cwy - ((int32_t)dy * back1 >> 7));
        int16_t t2x = (int16_t)(cwx - ((int32_t)dx * back2 >> 7));
        int16_t t2y = (int16_t)(cwy - ((int32_t)dy * back2 >> 7));

        /* Subtle cue shadow on felt */
        int16_t sh0x, sh0y, sh2x, sh2y;
        cam_proj(&cam, t0x + 2, t0y + 2, 1, &sh0x, &sh0y, 0);
        cam_proj(&cam, t2x + 2, t2y + 2, 1, &sh2x, &sh2y, 0);
        op_blend(COPROC_BLEND_ALPHA50);
        op_line(sh0x, sh0y, sh2x, sh2y, 0x00u);
        op_blend(COPROC_BLEND_REPLACE);

        /* 3D cue elevated gently from tip (Z=5) to butt (Z=13) */
        int16_t s0x, s0y, s1x, s1y, s2x, s2y;
        cam_proj(&cam, t0x, t0y, 5,  &s0x, &s0y, 0);
        cam_proj(&cam, t1x, t1y, 9,  &s1x, &s1y, 0);
        cam_proj(&cam, t2x, t2y, 13, &s2x, &s2y, 0);

        /* Butt (mahogany thick double line) + maple shaft + blue chalk tip */
        op_line(s1x, s1y, s2x, s2y, RGB332(5, 1, 0));
        op_line(s1x, (int16_t)(s1y + 1), s2x, (int16_t)(s2y + 1), RGB332(3, 1, 0));
        op_line(s0x, s0y, s1x, s1y, RGB332(7, 6, 2));
        op_line(s0x, (int16_t)(s0y + 1), s1x, (int16_t)(s1y + 1), RGB332(6, 5, 1));
        op_rect(s0x, s0y, 2, 2, RGB332(1, 5, 3)); /* blue chalk tip */
    }

    return op_flush();
}

uint8_t pool_3d_render_title(uint8_t sel_idx, uint8_t tick, uint8_t net_ready) {
    op_begin();
    op_blend(COPROC_BLEND_REPLACE);
    op_grad(0, 0, VIEW_W, VIEW_H, RGB332(0, 1, 1), RGB332(0, 0, 1), COPROC_GRAD_FLAG_DITHER);

    /* Decorative emerald felt table slice & mahogany rail at bottom */
    op_quad_tex(UCP_SLOT_FELT, 0, 56, 0, 0, 191, 56, 96, 0, 191, 83, 96, 24, 0, 83, 0, 24);
    op_quad_tex(UCP_SLOT_WOOD, 0, 50, 0, 0, 191, 50, 96, 0, 191, 56, 96, 8,  0, 56, 0, 8);
    op_line(0, 50, 191, 50, RGB332(7, 6, 1));

    /* Left hero: large glossy spinning 3D 8-ball! */
    int8_t a8x = cos256((uint8_t)(tick * 2u));
    int8_t a8z = sin256((uint8_t)(tick * 2u));
    coproc_fb_op_sphere_z_t sp8 = {
        COPROC_FB_OP_SPHERE_Z, 0x00u, RGB332(7, 7, 3),
        COPROC_SPHERE_FLAG_SPOT | COPROC_SPHERE_FLAG_SPECULAR |
        COPROC_SPHERE_FLAG_DITHER | COPROC_SPHERE_FLAG_SHADOW,
        32, 46, 16, 0u, a8x, 18, a8z, -42, -58, 104, 5, 6
    };
    op_sphere_emit(&sp8);

    /* Right hero: spinning striped 9-ball & red 3-ball */
    coproc_fb_op_sphere_z_t sp9 = {
        COPROC_FB_OP_SPHERE_Z, RGB332(7, 6, 0), RGB332(7, 7, 3),
        COPROC_SPHERE_FLAG_STRIPE | COPROC_SPHERE_FLAG_SPECULAR |
        COPROC_SPHERE_FLAG_DITHER | COPROC_SPHERE_FLAG_SHADOW,
        162, 48, 13, 0u, sin256((uint8_t)(tick * 3u)), cos256((uint8_t)(tick * 3u)), 30, -42, -58, 104, 4, 5
    };
    op_sphere_emit(&sp9);
    coproc_fb_op_sphere_z_t sp0 = {
        COPROC_FB_OP_SPHERE_Z, RGB332(7, 7, 3), RGB332(7, 0, 0),
        COPROC_SPHERE_FLAG_CUE_DOTS | COPROC_SPHERE_FLAG_SPECULAR |
        COPROC_SPHERE_FLAG_DITHER | COPROC_SPHERE_FLAG_SHADOW,
        156, 68, 8, 0u, cos256((uint8_t)(tick * 4u)), 40, sin256((uint8_t)(tick * 4u)), -42, -58, 104, 3, 4
    };
    op_sphere_emit(&sp0);

    /* Center menu panel with translucent backdrop & brass frame */
    op_blend(COPROC_BLEND_ALPHA50);
    op_rect(54, 4, 84, 74, 0x00u);
    op_blend(COPROC_BLEND_REPLACE);
    op_line(54, 4,  137, 4,  RGB332(7, 6, 1));
    op_line(54, 77, 137, 77, RGB332(7, 6, 1));
    op_line(54, 4,  54,  77, RGB332(5, 3, 0));
    op_line(137, 4, 137, 77, RGB332(5, 3, 0));

    op_text_P(62, 8,  PSTR("3D BILLIARDS"), RGB332(7, 6, 1));
    op_text_P(64, 17, PSTR("COPROC 256C"),  RGB332(2, 6, 3));

    static const char kIt0[] PROGMEM = "1P VS CPU";
    static const char kIt1[] PROGMEM = "2P LOCAL";
    static const char kIt2[] PROGMEM = "PRACTICE";
    static const char kIt3[] PROGMEM = "UZENET 2P";
    const char *kItems[4] = { kIt0, kIt1, kIt2, kIt3 };
    for (uint8_t i = 0; i < 4u; i++) {
        int16_t yy = (int16_t)(30 + i * 11);
        uint8_t col = (i == sel_idx) ? RGB332(7, 7, 1) : RGB332(5, 5, 2);
        if (i == 3u && !net_ready) col = RGB332(3, 3, 1);
        if (i == sel_idx) {
            op_rect(58, (int16_t)(yy - 1), 76, 9, RGB332(0, 3, 1));
            op_text_P(60, yy, PSTR(">"), RGB332(7, 6, 0));
        }
        op_text_P(66, yy, kItems[i], col);
    }

    return op_flush();
}

uint8_t pool_3d_render_modal(const char *title, const char *line1,
                             const char *line2, const char *line3,
                             uint8_t accent_col, uint8_t spin_tick) {
    op_begin();
    op_blend(COPROC_BLEND_REPLACE);
    op_grad(0, 0, VIEW_W, VIEW_H, RGB332(0, 1, 1), RGB332(0, 0, 1), COPROC_GRAD_FLAG_DITHER);

    /* Spinning mini 3D 8-ball emblem on left */
    coproc_fb_op_sphere_z_t sp = {
        COPROC_FB_OP_SPHERE_Z, 0x00u, RGB332(7, 7, 3),
        COPROC_SPHERE_FLAG_SPOT | COPROC_SPHERE_FLAG_SPECULAR |
        COPROC_SPHERE_FLAG_DITHER | COPROC_SPHERE_FLAG_SHADOW,
        24, 42, 12, 0u, cos256((uint8_t)(spin_tick * 3u)), 24, sin256((uint8_t)(spin_tick * 3u)),
        -40, -56, 108, 4, 5
    };
    op_sphere_emit(&sp);

    /* Centered card */
    op_blend(COPROC_BLEND_ALPHA50);
    op_rect(42, 10, 140, 64, 0x00u);
    op_blend(COPROC_BLEND_REPLACE);
    op_line(42, 10, 181, 10, accent_col);
    op_line(42, 73, 181, 73, accent_col);
    op_line(42, 10, 42,  73, accent_col);
    op_line(181, 10, 181, 73, accent_col);

    if (title && title[0]) op_text(50, 16, title, accent_col);
    if (line1 && line1[0]) op_text(50, 30, line1, RGB332(7, 7, 3));
    if (line2 && line2[0]) op_text(50, 44, line2, RGB332(2, 6, 3));
    if (line3 && line3[0]) op_text(50, 58, line3, RGB332(7, 6, 1));

    return op_flush();
}
