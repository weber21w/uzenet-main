/*
 * ft_render3d.c - True 3D 160x144 16-Color 4bpp Stadium & Tennis Renderer
 *                 for FreeTennis Coprocessor Edition.
 *
 * Uses ESP8266 COPROC_FB_FLAG_PACKED_4BPP (160x144, 11,520 B) + arena-resident
 * 16-color FreeTennis 0.4.8 animation frames rendered with COPROC_FB_OP_ROTOZOOM
 * continuous 3D depth scaling, near-plane clipped 3D court/stadium/net geometry,
 * 3D shaded optic-yellow ball with trail & bounce ring, and stateless RLE stream.
 */
#include "ft_render3d.h"
#include "ft_coproc.h"
#include "ft_config.h"
#include "../TennisData.h"

#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif

/* Q7 signed sine LUT for 256-step circle (-127..+127) */
static const int8_t SIN256[256] PROGMEM = {
       0,   3,   6,   9,  12,  16,  19,  22,  25,  28,  31,  34,  37,  40,  43,  46,
      49,  51,  54,  57,  60,  63,  65,  68,  71,  73,  76,  78,  81,  83,  85,  88,
      90,  92,  94,  96,  98, 100, 102, 104, 106, 107, 109, 111, 112, 113, 115, 116,
     117, 118, 120, 121, 122, 122, 123, 124, 125, 125, 126, 126, 126, 127, 127, 127,
     127, 127, 127, 127, 126, 126, 126, 125, 125, 124, 123, 122, 122, 121, 120, 118,
     117, 116, 115, 113, 112, 111, 109, 107, 106, 104, 102, 100,  98,  96,  94,  92,
      90,  88,  85,  83,  81,  78,  76,  73,  71,  68,  65,  63,  60,  57,  54,  51,
      49,  46,  43,  40,  37,  34,  31,  28,  25,  22,  19,  16,  12,   9,   6,   3,
       0,  -3,  -6,  -9, -12, -16, -19, -22, -25, -28, -31, -34, -37, -40, -43, -46,
     -49, -51, -54, -57, -60, -63, -65, -68, -71, -73, -76, -78, -81, -83, -85, -88,
     -90, -92, -94, -96, -98,-100,-102,-104,-106,-107,-109,-111,-112,-113,-115,-116,
    -117,-118,-120,-121,-122,-122,-123,-124,-125,-125,-126,-126,-126,-127,-127,-127,
    -127,-127,-127,-127,-126,-126,-126,-125,-125,-124,-123,-122,-122,-121,-120,-118,
    -117,-116,-115,-113,-112,-111,-109,-107,-106,-104,-102,-100, -98, -96, -94, -92,
     -90, -88, -85, -83, -81, -78, -76, -73, -71, -68, -65, -63, -60, -57, -54, -51,
     -49, -46, -43, -40, -37, -34, -31, -28, -25, -22, -19, -16, -12,  -9,  -6,  -3
};

/* Q18 reciprocal LUT: INV_Z_Q18[i] = 262144 / (i * 32) for z = 160..5120 cm.
 * Replaces slow 650-cycle 32-bit AVR division with a 15-cycle interpolated lookup! */
static const uint16_t INV_Z_Q18[161] PROGMEM = {
    65535, 65535, 65535, 65535, 65535, 1638, 1365, 1170, 1024,  910,  819,  744,  682,  630,  585,  546,
      512,   481,   455,   431,   409,  390,  372,  356,  341,  327,  315,  303,  292,  282,  273,  264,
      256,   248,   240,   234,   227,  221,  215,  210,  204,  199,  195,  190,  186,  182,  178,  174,
      170,   167,   163,   160,   157,  154,  151,  148,  146,  143,  141,  138,  136,  134,  132,  130,
      128,   126,   124,   122,   120,  118,  117,  115,  113,  112,  110,  109,  107,  106,  105,  103,
      102,   101,    99,    98,    97,   96,   95,   94,   93,   92,   91,   90,   89,   88,   87,   86,
       85,    84,    83,    82,    81,   81,   80,   79,   78,   78,   77,   76,   75,   75,   74,   73,
       73,    72,    71,    71,    70,   70,   69,   68,   68,   67,   67,   66,   66,   65,   65,   64,
       64,    63,    63,    62,    62,   61,   61,   60,   60,   59,   59,   58,   58,   58,   57,   57,
       56,    56,    56,    55,    55,   54,   54,   54,   53,   53,   53,   52,   52,   52,   51,   51,
       51
};

static inline int16_t sin_q7(uint8_t a) { return (int16_t)(int8_t)pgm_read_byte(&SIN256[a]); }
static inline int16_t cos_q7(uint8_t a) { return (int16_t)(int8_t)pgm_read_byte(&SIN256[(uint8_t)(a + 64u)]); }

/* Bit-exact 13-cycle AVR hardware (int16_t * int8_t) >> 7 using MULS + MULSU. */
static inline int16_t mul_s16_s8_shr7(int16_t a, int8_t b) {
#ifdef __AVR__
    int16_t res;
    uint8_t sgn;
    __asm__ __volatile__ (
        "muls  %B[a], %[b]\n\t"
        "movw  %A[r], r0\n\t"
        "lsl   %A[r]\n\t"
        "rol   %B[r]\n\t"
        "mulsu %[b], %A[a]\n\t"
        "lsl   r0\n\t"
        "rol   r1\n\t"
        "sbc   %[t], %[t]\n\t"
        "add   %A[r], r1\n\t"
        "adc   %B[r], %[t]\n\t"
        "clr   __zero_reg__\n\t"
        : [r] "=&r" (res), [t] "=&r" (sgn)
        : [a] "a" (a), [b] "a" (b)
        : "r0", "r1", "cc"
    );
    return res;
#else
    return (int16_t)(((int32_t)a * (int32_t)b) >> 7);
#endif
}

static inline uint16_t fast_inv_z_q18(uint16_t z) {
    if (z < 160u) z = 160u;
    if (z >= 5088u) return 51u;
    uint8_t idx = (uint8_t)(z >> 5);
    uint8_t rem = (uint8_t)(z & 31u);
#ifdef __AVR__
    uint16_t v0 = pgm_read_word(&INV_Z_Q18[idx]);
    uint16_t v1 = pgm_read_word(&INV_Z_Q18[idx + 1u]);
#else
    uint16_t v0 = INV_Z_Q18[idx];
    uint16_t v1 = INV_Z_Q18[idx + 1u];
#endif
    return (uint16_t)(v0 - (((uint16_t)(v0 - v1) * rem) >> 5));
}

#define CAM_ZNEAR    160
#define FOCAL_X      256L
#define FOCAL_Y      92L
#define SCREEN_CX    ((int16_t)(VIEW_W / 2))
#define SCREEN_CY    38

/* Smoothed high-angle near-top-down broadcast camera state (world centimeters) */
static int16_t g_cam_x = 0;
static int16_t g_cam_y = 2520;
static int16_t g_cam_z = 1920;
static int16_t g_cam_yaw_q4 = 0;   /* 256*16 = full circle */
static int16_t g_cam_sy = 0, g_cam_cy = 127;
static int16_t g_cam_sp = 102, g_cam_cp = 76;
static uint8_t g_flip_view = 0u;

typedef struct {
    int16_t x, y, z;
} CamPt;

void ft_render3d_reset_cam(void) {
    g_cam_x = 0;
    g_cam_y = 2520;
    g_cam_z = 1920;
    g_cam_yaw_q4 = 0;
}

static inline int16_t approach_smooth(int16_t cur, int16_t tgt, uint8_t shift) {
    int16_t diff = (int16_t)(tgt - cur);
    int16_t step = (int16_t)(diff >> shift);
    if (step == 0 && diff != 0) step = (diff > 0) ? 1 : -1;
    return (int16_t)(cur + step);
}

static void update_camera(const FtRenderScene *sc) {
    g_flip_view = sc->flip_view;

    int16_t bx_cm = (int16_t)(sc->ball->pos.x >> FT_SHIFT);
    int16_t bz_cm = (int16_t)(sc->ball->pos.z >> FT_SHIFT);
    if (g_flip_view) { bx_cm = (int16_t)-bx_cm; bz_cm = (int16_t)-bz_cm; }

    int16_t tx = 0, ty = 2520, tz = 1920;
    int16_t tyaw_q4 = 0;
    uint8_t pitch_a = 38u; /* ~53.4 deg high near-top-down full-court broadcast angle */

    if (sc->cam_mode == FT_CAM_ORBIT) {
        /* Smooth grand stadium showcase sweep on title screen */
        int16_t sw = sin_q7((uint8_t)(sc->frame_num >> 1));
        int16_t cw = cos_q7((uint8_t)(sc->frame_num >> 1));
        tx = (int16_t)(((int32_t)sw * 380L) >> 7);
        tz = (int16_t)(1920 + (((int32_t)cw * 100L) >> 7));
        ty = (int16_t)(2460 + (((int32_t)cw * 80L) >> 7));
        tyaw_q4 = (int16_t)(-((int32_t)sw * 84L) >> 7);
        pitch_a = 38u;
        g_cam_x = tx; g_cam_y = ty; g_cam_z = tz; g_cam_yaw_q4 = tyaw_q4;
    } else {
        if (sc->cam_mode == FT_CAM_CLOSE) {
            /* Action 45 deg broadcast angle: closer while still showing full court */
            tx = (int16_t)(bx_cm / 5);
            ty = 2060;
            tz = 2060;
            tyaw_q4 = (int16_t)(-(bx_cm / 30));
            pitch_a = 32u;
        } else if (sc->cam_mode == FT_CAM_BROADCAST) {
            /* Locked 58 deg steep top-down pro camera: zero sway, entire court + apron */
            tx = 0;
            ty = 2760;
            tz = 1720;
            tyaw_q4 = 0;
            pitch_a = 41u;
        } else {
            /* FT_CAM_DYNAMIC: 53.4 deg high near-top-down camera with subtle tracking */
            tx = (int16_t)(bx_cm / 8);
            ty = 2520;
            tz = 1920;
            if (bz_cm > 600) tz = 1980;
            tyaw_q4 = (int16_t)(-(bx_cm / 44));
            pitch_a = 38u;
        }
        if (tx < -140) tx = -140; else if (tx > 140) tx = 140;
        g_cam_x      = approach_smooth(g_cam_x, tx, 2u);
        g_cam_y      = approach_smooth(g_cam_y, ty, 2u);
        g_cam_z      = approach_smooth(g_cam_z, tz, 2u);
        g_cam_yaw_q4 = approach_smooth(g_cam_yaw_q4, tyaw_q4, 2u);
    }

    uint8_t ya = (uint8_t)((g_cam_yaw_q4 >> 4) & 0xFF);
    g_cam_sy = sin_q7(ya);
    g_cam_cy = cos_q7(ya);
    g_cam_sp = sin_q7(pitch_a);
    g_cam_cp = cos_q7(pitch_a);
}

static void xform_world(int16_t wx, int16_t wy, int16_t wz, CamPt *out) {
    if (g_flip_view) {
        wx = (int16_t)-wx;
        wz = (int16_t)-wz;
    }
    int16_t dx = (int16_t)(wx - g_cam_x);
    int16_t dy = (int16_t)(wy - g_cam_y);
    int16_t dz = (int16_t)(wz - g_cam_z);

    /* Camera looks along -Z when yaw=0, so forward depth fz = -dz.
     * Uses 12-cycle AVR MULS/MULSU instead of 65-cycle __mulsi3! */
    int8_t sy = (int8_t)g_cam_sy;
    int8_t cy = (int8_t)g_cam_cy;
    int8_t sp = (int8_t)g_cam_sp;
    int8_t cp = (int8_t)g_cam_cp;

    int16_t rx, rz0;
    if (sy == 0) {
        rx  = dx;
        rz0 = (int16_t)-dz;
    } else {
        rx  = (int16_t)(mul_s16_s8_shr7(dx, cy) - mul_s16_s8_shr7(dz, sy));
        rz0 = (int16_t)(mul_s16_s8_shr7((int16_t)-dx, sy) - mul_s16_s8_shr7(dz, cy));
    }

    int16_t ry = (int16_t)(mul_s16_s8_shr7(dy, cp) + mul_s16_s8_shr7(rz0, sp));
    int16_t rz = (int16_t)(mul_s16_s8_shr7((int16_t)-dy, sp) + mul_s16_s8_shr7(rz0, cp));

    out->x = rx;
    out->y = ry;
    out->z = rz;
}

static void project_cam(const CamPt *p, int16_t *sx, int16_t *sy) {
    uint16_t z = (p->z < CAM_ZNEAR) ? (uint16_t)CAM_ZNEAR : (uint16_t)p->z;
    /* 15-cycle interpolated Q18 LUT replaces 650-cycle 32-bit division! */
    uint16_t inv_z = fast_inv_z_q18(z);
    int16_t px = (int16_t)(((int32_t)p->x * (int32_t)inv_z) >> 10);
    int16_t py = (int16_t)(((((int32_t)p->y * (int32_t)inv_z) >> 10) * 23L) >> 6);
    if (px < -300) px = -300; else if (px > 300) px = 300;
    if (py < -260) py = -260; else if (py > 260) py = 260;
    *sx = (int16_t)(SCREEN_CX + px);
    *sy = (int16_t)(SCREEN_CY - py);
}

static inline void project_world(int16_t wx, int16_t wy, int16_t wz, int16_t *sx, int16_t *sy) {
    CamPt c;
    xform_world(wx, wy, wz, &c);
    project_cam(&c, sx, sy);
}

static void interp_near(const CamPt *a, const CamPt *b, CamPt *out) {
    int32_t dz = (int32_t)b->z - (int32_t)a->z;
    if (dz == 0L) { *out = *a; return; }
    int32_t t = (((int32_t)CAM_ZNEAR - (int32_t)a->z) << 8) / dz;
    out->x = (int16_t)(a->x + (((int32_t)(b->x - a->x) * t) >> 8));
    out->y = (int16_t)(a->y + (((int32_t)(b->y - a->y) * t) >> 8));
    out->z = CAM_ZNEAR;
}

/* ==================== Coprocessor 4bpp Op Emitters ==================== */
static void emit_clear(uint8_t col) {
    coproc_fb_op_clear_t op = { COPROC_FB_OP_CLEAR, col };
    ft_coproc_draw_append(&op, (uint8_t)sizeof(op));
}

static void emit_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t col) {
    if (w == 0u || h == 0u) return;
    coproc_fb_op_rect_t op = { COPROC_FB_OP_RECT, col, x, y, w, h };
    ft_coproc_draw_append(&op, (uint8_t)sizeof(op));
}

static void emit_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col) {
    coproc_fb_op_line_t op = { COPROC_FB_OP_LINE, col, x0, y0, x1, y1 };
    ft_coproc_draw_append(&op, (uint8_t)sizeof(op));
}

static void emit_circle(int16_t cx, int16_t cy, uint8_t r, uint8_t col, uint8_t filled) {
    coproc_fb_op_circle_t op = { COPROC_FB_OP_CIRCLE, col, filled ? 0u : 1u, r, cx, cy };
    ft_coproc_draw_append(&op, (uint8_t)sizeof(op));
}

static void emit_tri(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t col) {
    if (x0 < 0 && x1 < 0 && x2 < 0) return;
    if (x0 >= (int16_t)VIEW_W && x1 >= (int16_t)VIEW_W && x2 >= (int16_t)VIEW_W) return;
    if (y0 < 0 && y1 < 0 && y2 < 0) return;
    if (y0 >= (int16_t)VIEW_H && y1 >= (int16_t)VIEW_H && y2 >= (int16_t)VIEW_H) return;
    if ((x0 == x1 && x1 == x2) || (y0 == y1 && y1 == y2)) return;
    coproc_fb_op_tri_t op = { COPROC_FB_OP_TRI_FLAT, col, x0, y0, x1, y1, x2, y2 };
    ft_coproc_draw_append(&op, (uint8_t)sizeof(op));
}

static void emit_clipped_tri3d(const CamPt *c0, const CamPt *c1, const CamPt *c2, uint8_t col) {
    uint8_t b0 = (c0->z < CAM_ZNEAR) ? 1u : 0u;
    uint8_t b1 = (c1->z < CAM_ZNEAR) ? 1u : 0u;
    uint8_t b2 = (c2->z < CAM_ZNEAR) ? 1u : 0u;
    uint8_t behind = (uint8_t)(b0 + b1 + b2);
    if (behind == 3u) return;

    const CamPt *pa = c0, *pb = c1, *pc = c2;
    if (behind == 0u) {
        int16_t x0, y0, x1, y1, x2, y2;
        project_cam(pa, &x0, &y0);
        project_cam(pb, &x1, &y1);
        project_cam(pc, &x2, &y2);
        emit_tri(x0, y0, x1, y1, x2, y2, col);
        return;
    }
    if (behind == 2u) {
        if (!b1)      { pa = c1; pb = c2; pc = c0; }
        else if (!b2) { pa = c2; pb = c0; pc = c1; }
        CamPt q1, q2;
        interp_near(pa, pb, &q1);
        interp_near(pa, pc, &q2);
        int16_t x0, y0, x1, y1, x2, y2;
        project_cam(pa, &x0, &y0);
        project_cam(&q1, &x1, &y1);
        project_cam(&q2, &x2, &y2);
        emit_tri(x0, y0, x1, y1, x2, y2, col);
        return;
    }
    if (b1)      { pa = c1; pb = c2; pc = c0; }
    else if (b2) { pa = c2; pb = c0; pc = c1; }
    CamPt q1, q2;
    interp_near(pa, pb, &q1);
    interp_near(pa, pc, &q2);
    int16_t xb, yb, xc, yc, xq1, yq1, xq2, yq2;
    project_cam(pb, &xb, &yb);
    project_cam(pc, &xc, &yc);
    project_cam(&q1, &xq1, &yq1);
    project_cam(&q2, &xq2, &yq2);
    emit_tri(xq1, yq1, xb, yb, xc, yc, col);
    emit_tri(xq1, yq1, xc, yc, xq2, yq2, col);
}

static void emit_quad3d(int16_t x0, int16_t y0, int16_t z0,
                        int16_t x1, int16_t y1, int16_t z1,
                        int16_t x2, int16_t y2, int16_t z2,
                        int16_t x3, int16_t y3, int16_t z3, uint8_t col) {
    CamPt c0, c1, c2, c3;
    xform_world(x0, y0, z0, &c0);
    xform_world(x1, y1, z1, &c1);
    xform_world(x2, y2, z2, &c2);
    xform_world(x3, y3, z3, &c3);
    /* Fast path when all 4 corners are in front of near plane: project each corner ONCE! */
    if (c0.z >= CAM_ZNEAR && c1.z >= CAM_ZNEAR && c2.z >= CAM_ZNEAR && c3.z >= CAM_ZNEAR) {
        int16_t sx0, sy0, sx1, sy1, sx2, sy2, sx3, sy3;
        project_cam(&c0, &sx0, &sy0);
        project_cam(&c1, &sx1, &sy1);
        project_cam(&c2, &sx2, &sy2);
        project_cam(&c3, &sx3, &sy3);
        emit_tri(sx0, sy0, sx1, sy1, sx2, sy2, col);
        emit_tri(sx0, sy0, sx2, sy2, sx3, sy3, col);
        return;
    }
    emit_clipped_tri3d(&c0, &c1, &c2, col);
    emit_clipped_tri3d(&c0, &c2, &c3, col);
}

static void emit_line3d(int16_t x0, int16_t y0, int16_t z0,
                        int16_t x1, int16_t y1, int16_t z1, uint8_t col) {
    CamPt c0, c1;
    xform_world(x0, y0, z0, &c0);
    xform_world(x1, y1, z1, &c1);
    if (c0.z < CAM_ZNEAR && c1.z < CAM_ZNEAR) return;
    if (c0.z < CAM_ZNEAR) interp_near(&c0, &c1, &c0);
    else if (c1.z < CAM_ZNEAR) interp_near(&c1, &c0, &c1);
    int16_t sx0, sy0, sx1, sy1;
    project_cam(&c0, &sx0, &sy0);
    project_cam(&c1, &sx1, &sy1);
    emit_line(sx0, sy0, sx1, sy1, col);
}

/* ==================== 1. Clean RLE-Optimized High-Angle 3D Stadium ==================== */
static void draw_sky_and_stadium(const FtRenderScene *sc) {
    /* Single-op court surround clear (super RLE-friendly!) */
    emit_clear(COL_SURROUND);

    /* Sleek courtside backwall + tiered grandstands generously behind far baseline */
    int16_t wz_wall = g_flip_view ? 1780 : -1780;
    int16_t wz_top  = g_flip_view ? 2220 : -2220;

    /* Upper stadium concourse + tiered seating */
    emit_quad3d(-960, 160, wz_wall,  960, 160, wz_wall,
                 1080, 340, wz_top, -1080, 340, wz_top, COL_STADIUM);
    /* Animated crowd color band (RLE-clean horizontal cheering ribbon!) */
    uint8_t crowd_c = sc->cheer_timer
        ? (((sc->frame_num >> 1) & 1u) ? COL_GOLD : COL_P1_HI)
        : COL_SHADE;
    emit_quad3d(-980, 210, (int16_t)(wz_wall + (g_flip_view ? 140 : -140)),
                 980, 210, (int16_t)(wz_wall + (g_flip_view ? 140 : -140)),
                1040, 290, (int16_t)(wz_wall + (g_flip_view ? 310 : -310)),
               -1040, 290, (int16_t)(wz_wall + (g_flip_view ? 310 : -310)), crowd_c);

    /* Side courtside walls framing left & right of apron */
    emit_quad3d(-860, 0,   wz_wall, -860, 130, wz_wall,
                -860, 110,  900,    -860,   0,  900, COL_SHADE);
    emit_quad3d( 860, 0,   wz_wall,  860,   0,  900,
                 860, 110,  900,     860, 130, wz_wall, COL_SHADE);

    /* Courtside sponsorship backwall + crisp white top rail */
    emit_quad3d(-860, 0,   wz_wall,  860, 0,   wz_wall,
                 860, 155, wz_wall, -860, 155, wz_wall,
                (sc->surface == TENNIS_SURFACE_CLAY) ? COL_P2_MAIN : COL_SKY_TOP);
    emit_line3d(-860, 155, wz_wall,  860, 155, wz_wall, COL_WHITE);

    /* Center Digital Stadium Scoreboard on backwall */
    int16_t sb_z = (int16_t)(wz_wall + (g_flip_view ? -12 : 12));
    emit_quad3d(-240, 55,  sb_z,  240, 55,  sb_z,
                 240, 145, sb_z, -240, 145, sb_z, COL_BLACK);
    emit_line3d(-240, 145, sb_z,  240, 145, sb_z, COL_GOLD);
    emit_line3d(-190, 110, sb_z,  -30, 110, sb_z, COL_P1_HI);
    emit_line3d(  30, 110, sb_z,  190, 110, sb_z, COL_P2_MAIN);

    /* Compact 3D Umpire High Chair on left sideline (x = -640, z = 0) */
    int16_t ux = g_flip_view ? 640 : -640;
    emit_quad3d(ux - 26, 2, -28, ux + 26, 2, -28,
                ux + 26, 2,  28, ux - 26, 2,  28, COL_SHADE);
    emit_line3d(ux - 18, 0, -22, ux - 14, 160, -18, COL_STADIUM);
    emit_line3d(ux + 18, 0,  22, ux + 14, 160,  18, COL_STADIUM);
    emit_quad3d(ux - 26, 160, -24, ux + 26, 160, -24,
                ux + 26, 160,  24, ux - 26, 160,  24, COL_WHITE);
    emit_quad3d(ux - 26, 160, -24, ux - 26, 160,  24,
                ux - 26, 225,  24, ux - 26, 225, -24, COL_GOLD);
}

/* ==================== 2. True 3D ITF Regulation Tennis Court ==================== */
static void draw_3d_court(const FtRenderScene *sc) {
    /* Project each unique court grid vertex ONCE (21 points total instead of 46!). */
    int16_t sx[5][5], sy[5][5];
    static const int16_t CX[5] = { -549, -412, 0, 412, 549 };
    static const int16_t CZ[5] = { -1189, -594, 0, 594, 1189 };
    for (uint8_t iz = 0u; iz < 5u; iz++) {
        for (uint8_t ix = 0u; ix < 5u; ix++) {
            if (iz == 2u && (ix == 1u || ix == 3u)) continue;
            if ((iz == 1u || iz == 3u) && ix == 2u) {
                project_world(CX[ix], 0, CZ[iz], &sx[iz][ix], &sy[iz][ix]);
                continue;
            }
            project_world(CX[ix], 0, CZ[iz], &sx[iz][ix], &sy[iz][ix]);
        }
    }

    /* Full doubles court base + 2 mowed service-zone bands (6 tris, 0 extra transforms!) */
    emit_tri(sx[0][0], sy[0][0], sx[0][4], sy[0][4], sx[4][4], sy[4][4], COL_COURT_A);
    emit_tri(sx[0][0], sy[0][0], sx[4][4], sy[4][4], sx[4][0], sy[4][0], COL_COURT_A);
    emit_tri(sx[1][0], sy[1][0], sx[1][4], sy[1][4], sx[2][4], sy[2][4], COL_COURT_B);
    emit_tri(sx[1][0], sy[1][0], sx[2][4], sy[2][4], sx[2][0], sy[2][0], COL_COURT_B);
    emit_tri(sx[3][0], sy[3][0], sx[3][4], sy[3][4], sx[4][4], sy[4][4], COL_COURT_B);
    emit_tri(sx[3][0], sy[3][0], sx[4][4], sy[4][4], sx[4][0], sy[4][0], COL_COURT_B);

    /* Official ITF White Regulation Lines */
    emit_line(sx[0][0], sy[0][0], sx[4][0], sy[4][0], COL_WHITE); /* Doubles L */
    emit_line(sx[0][4], sy[0][4], sx[4][4], sy[4][4], COL_WHITE); /* Doubles R */
    emit_line(sx[0][1], sy[0][1], sx[4][1], sy[4][1], COL_WHITE); /* Singles L */
    emit_line(sx[0][3], sy[0][3], sx[4][3], sy[4][3], COL_WHITE); /* Singles R */
    emit_line(sx[0][0], sy[0][0], sx[0][4], sy[0][4], COL_WHITE); /* Far baseline */
    emit_line(sx[4][0], sy[4][0], sx[4][4], sy[4][4], COL_WHITE); /* Near baseline */
    emit_line(sx[1][1], sy[1][1], sx[1][3], sy[1][3], COL_WHITE); /* Far service */
    emit_line(sx[3][1], sy[3][1], sx[3][3], sy[3][3], COL_WHITE); /* Near service */
    emit_line(sx[1][2], sy[1][2], sx[3][2], sy[3][2], COL_WHITE); /* Center service */
    /* Baseline center hash marks */
    emit_line(sx[0][2], sy[0][2], sx[0][2], (int16_t)(sy[0][2] + 1), COL_WHITE);
    emit_line(sx[4][2], sy[4][2], sx[4][2], (int16_t)(sy[4][2] - 2), COL_WHITE);

    /* Expanding court bounce impact ring (dust on clay, spark on grass/hard!) */
    if (sc->bounce_timer > 0u) {
        CamPt bp;
        xform_world(sc->bounce_x_cm, 2, sc->bounce_z_cm, &bp);
        if (bp.z >= CAM_ZNEAR) {
            int16_t bx, by;
            project_cam(&bp, &bx, &by);
            uint8_t r = (uint8_t)(2u + ((16u - sc->bounce_timer) >> 2));
            uint8_t bcol = (sc->surface == TENNIS_SURFACE_CLAY) ? COL_GOLD : COL_WHITE;
            emit_circle(bx, by, r, bcol, 0u);
        }
    }
}

/* ==================== 3. True 3D Sagging Tennis Net & Posts ==================== */
static void draw_3d_net(void) {
    /* Project ONLY 6 net endpoints (left/center/right at base & top), interpolate cords! */
    int16_t bx[3], by[3], tx[3], ty[3];
    project_world(-503,   0, 0, &bx[0], &by[0]);
    project_world(   0,   0, 0, &bx[1], &by[1]);
    project_world( 503,   0, 0, &bx[2], &by[2]);
    project_world(-503, 107, 0, &tx[0], &ty[0]);
    project_world(   0,  91, 0, &tx[1], &ty[1]);
    project_world( 503, 107, 0, &tx[2], &ty[2]);

    /* Shadow & horizontal net mesh cords */
    emit_line(bx[0], (int16_t)(by[0] + 1), bx[2], (int16_t)(by[2] + 1), COL_SHADE);
    emit_line((int16_t)((bx[0] + tx[0]) >> 1), (int16_t)((by[0] + ty[0]) >> 1),
              (int16_t)((bx[2] + tx[2]) >> 1), (int16_t)((by[2] + ty[2]) >> 1), COL_SHADE);

    /* Vertical net mesh strands (left-mid, center strap, right-mid) + 3D net posts */
    emit_line(bx[0], by[0], tx[0], ty[0], COL_STADIUM);
    emit_line(bx[2], by[2], tx[2], ty[2], COL_STADIUM);
    emit_line((int16_t)((bx[0] + bx[1]) >> 1), (int16_t)((by[0] + by[1]) >> 1),
              (int16_t)((tx[0] + tx[1]) >> 1), (int16_t)((ty[0] + ty[1]) >> 1), COL_SHADE);
    emit_line((int16_t)((bx[1] + bx[2]) >> 1), (int16_t)((by[1] + by[2]) >> 1),
              (int16_t)((tx[1] + tx[2]) >> 1), (int16_t)((ty[1] + ty[2]) >> 1), COL_SHADE);
    emit_line(bx[1], by[1], tx[1], ty[1], COL_WHITE);

    /* Bright White Top Net Tape (2-piece V-sag) */
    emit_line(tx[0], ty[0], tx[1], ty[1], COL_WHITE);
    emit_line(tx[1], ty[1], tx[2], ty[2], COL_WHITE);
}

/* ==================== 4. Perspective-Scaled 16-Color Player Sprites ==================== */
enum {
    POSE_IDLE = 0,
    POSE_MOVE0,
    POSE_MOVE1,
    POSE_PREP_FORE,
    POSE_HIT_FORE,
    POSE_PREP_BACK,
    POSE_HIT_BACK,
    POSE_VOLLEY_FORE,
    POSE_VOLLEY_BACK,
    POSE_SERVE_TROPHY,
    POSE_SERVE_HIT,
    POSE_SMASH,
    POSE_STRETCH_FORE,
    POSE_DIVE_FORE
};

static void select_player_pose(const TennisPlayer *p, const TennisStrokeState *st,
                               const TennisPlayState *play, uint8_t *out_pose, uint8_t *out_flip_x) {
    uint8_t back = (uint8_t)(!st->forehand);
    uint8_t stretch = (uint8_t)(st->reach_kind == TENNIS_REACH_STRETCH && st->anim_frames);
    uint8_t dive = (uint8_t)(st->reach_kind == TENNIS_REACH_DIVE && st->recovery_frames > 12u);

    *out_flip_x = 0u;
    if (dive) {
        *out_pose = POSE_DIVE_FORE;
        *out_flip_x = back;
        return;
    }
    if (play->phase == TENNIS_PHASE_SERVE_TOSS && play->score.server == p->player_no) {
        *out_pose = (play->serve_timer >= 18u) ? POSE_SERVE_HIT : POSE_SERVE_TROPHY;
        return;
    }
    if (stretch) {
        *out_pose = POSE_STRETCH_FORE;
        *out_flip_x = back;
        return;
    }
    if (st->anim_frames) {
        if (st->shot_kind == TENNIS_SHOT_SMASH)       *out_pose = POSE_SMASH;
        else if (st->shot_kind == TENNIS_SHOT_VOLLEY) *out_pose = back ? POSE_VOLLEY_BACK : POSE_VOLLEY_FORE;
        else                                          *out_pose = back ? POSE_HIT_BACK : POSE_HIT_FORE;
        return;
    }
    if (st->arm_frames) {
        *out_pose = back ? POSE_PREP_BACK : POSE_PREP_FORE;
        return;
    }
    if (p->vel_x || p->vel_z) {
        *out_pose = ((p->point_distance_cm / 22u) & 1u) ? POSE_MOVE1 : POSE_MOVE0;
        if (p->vel_x < 0) *out_flip_x = 1u;
        return;
    }
    *out_pose = POSE_IDLE;
}

static void draw_player_3d(const FtRenderScene *sc, uint8_t p_idx, uint8_t is_near) {
    const TennisPlayer *p = &sc->players[p_idx];
    const TennisStrokeState *st = &sc->play->strokes[p_idx];

    int16_t wx = (int16_t)(p->pos.x >> FT_SHIFT);
    int16_t wz = (int16_t)(p->pos.z >> FT_SHIFT);

    CamPt foot;
    xform_world(wx, 0, wz, &foot);
    if (foot.z < CAM_ZNEAR) return;

    int16_t fx, fy;
    project_cam(&foot, &fx, &fy);

    /* Continuous 3D depth-scaled player height (crisp & readable from high top-down angle!) */
    int16_t target_h = (int16_t)(48000L / foot.z);
    if (is_near) {
        if (target_h < 14) target_h = 14;
        if (target_h > 24) target_h = 24;
    } else {
        if (target_h < 11) target_h = 11;
        if (target_h > 17) target_h = 17;
    }

    /* Crisp dark ground contact shadow beneath player */
    uint8_t sr = (uint8_t)(target_h >> 2);
    if (sr < 3u) sr = 3u;
    if (sr > 8u) sr = 8u;
    emit_rect((int16_t)(fx - sr), (int16_t)(fy - 1), (uint16_t)(sr * 2u + 1u), 3u, COL_SHADE);

    uint8_t pose = POSE_IDLE, flip_x = 0u;
    select_player_pose(p, st, sc->play, &pose, &flip_x);
    if (g_flip_view) flip_x ^= 1u;

    uint8_t is_dive = (pose == POSE_DIVE_FORE) ? 1u : 0u;
    if (g_coproc_info.sprites_loaded) {
        uint16_t src_w, src_h, src_ofs;
        if (is_near) {
            src_w   = is_dive ? FT_BACK_DIVE_W : FT_BACK_STAND_W;
            src_h   = is_dive ? FT_BACK_DIVE_H : FT_BACK_STAND_H;
            src_ofs = (uint16_t)pose * FT_BACK_FRAME_BYTES;
        } else {
            src_w   = is_dive ? FT_FRONT_DIVE_W : FT_FRONT_STAND_W;
            src_h   = is_dive ? FT_FRONT_DIVE_H : FT_FRONT_STAND_H;
            src_ofs = (uint16_t)(FT_FRONT_SHEET_OFS + (uint16_t)pose * FT_FRONT_FRAME_BYTES);
        }

        uint16_t scale_q8;
        if (is_dive) {
            scale_q8 = (uint16_t)(((uint32_t)target_h * 200UL) / src_h);
        } else {
            scale_q8 = (uint16_t)(((uint32_t)target_h * 256UL) / src_h);
        }
        if (scale_q8 < 128u) scale_q8 = 128u;
        if (scale_q8 > 460u) scale_q8 = 460u;

        uint16_t draw_h = (uint16_t)(((uint32_t)src_h * scale_q8) >> 8);
        uint16_t draw_w = (uint16_t)(((uint32_t)src_w * scale_q8) >> 8);

        coproc_fb_op_rotozoom_t rz;
        rz.op           = COPROC_FB_OP_ROTOZOOM;
        rz.sheet_slot   = 0u;
        rz.src_offset   = src_ofs;
        rz.src_w        = src_w;
        rz.src_h        = src_h;
        rz.sheet_stride = src_w;
        rz.dst_cx       = fx;
        rz.dst_cy       = (int16_t)(fy - (int16_t)(draw_h >> 1));
        rz.dst_w        = draw_w;
        rz.dst_h        = draw_h;
        rz.angle        = 0u;
        rz.scale_x_q8   = scale_q8;
        rz.scale_y_q8   = scale_q8;
        rz.flags        = (uint8_t)(COPROC_ROTO_FLAG_KEY_TRANS | (flip_x ? COPROC_ROTO_FLAG_FLIP_X : 0u));
        rz.key_color    = COL_BLACK;
        ft_coproc_draw_append(&rz, (uint8_t)sizeof(rz));
    } else {
        /* Clean fallback geometric player silhouette if sprites not loaded */
        uint8_t jcol = is_near ? COL_P1_MAIN : COL_P2_MAIN;
        int16_t bw = (int16_t)(target_h / 3);
        if (bw < 3) bw = 3;
        emit_rect((int16_t)(fx - bw / 2), (int16_t)(fy - target_h + 4), (uint16_t)bw, (uint16_t)(target_h - 4), jcol);
        emit_circle(fx, (int16_t)(fy - target_h + 2), 2u, COL_SKIN, 1u);
    }

    /* Subtle bright racket impact flash arc on contact frames */
    if (st->anim_frames >= 7u) {
        int16_t rx = (int16_t)(fx + (flip_x ? -((target_h >> 1) + 2) : ((target_h >> 1) + 2)));
        int16_t ry = (int16_t)(fy - ((target_h * 2) / 3));
        emit_circle(rx, ry, 2u, COL_WHITE, 0u);
    }
}

/* ==================== 5. 3D Shaded Tennis Ball, Trail & Ground Shadow ==================== */
static void draw_ball_3d(const FtRenderScene *sc) {
    const TennisBall *b = sc->ball;
    int16_t bx_cm = (int16_t)(b->pos.x >> FT_SHIFT);
    int16_t by_cm = (int16_t)(b->pos.y >> FT_SHIFT);
    int16_t bz_cm = (int16_t)(b->pos.z >> FT_SHIFT);
    if (by_cm < 0) by_cm = 0;

    /* 1. Ground shadow on court plane (y = 0) */
    CamPt sh;
    xform_world(bx_cm, 2, bz_cm, &sh);
    if (sh.z >= CAM_ZNEAR) {
        int16_t sx, sy;
        project_cam(&sh, &sx, &sy);
        uint8_t sr = (sh.z < 1400) ? 3u : (sh.z < 2400 ? 2u : 1u);
        if (by_cm > 220 && sr > 1u) sr--;
        emit_rect((int16_t)(sx - sr), sy, (uint16_t)(sr * 2u + 1u), 2u, COL_SHADE);
    }

    /* 2. Dynamic 3D speed trail (color-coded for smash/topspin/slice/lob!) */
    if (sc->play->phase == TENNIS_PHASE_RALLY && !(b->flags & TENNIS_BALL_STOPPED)) {
        int16_t prev_x = -999, prev_y = -999;
        CamPt bp0;
        xform_world(bx_cm, (int16_t)(by_cm + 6), bz_cm, &bp0);
        if (bp0.z >= CAM_ZNEAR) project_cam(&bp0, &prev_x, &prev_y);

        uint8_t tcol = COL_BALL;
        if (b->spin.y > 40) tcol = COL_GOLD;
        else if (b->spin.y < -30) tcol = COL_P1_HI;

        for (uint8_t i = 0u; i < 3u; i++) {
            if (!sc->trail[i].valid) continue;
            CamPt tp;
            xform_world(sc->trail[i].x_cm, (int16_t)(sc->trail[i].y_cm + 6), sc->trail[i].z_cm, &tp);
            if (tp.z < CAM_ZNEAR) continue;
            int16_t tx, ty;
            project_cam(&tp, &tx, &ty);
            if (prev_x > -500) {
                emit_line(prev_x, prev_y, tx, ty, (i == 0u) ? COL_WHITE : tcol);
            }
            prev_x = tx; prev_y = ty;
        }
    }

    /* 3. Crisp 3D Shaded Optic-Yellow Tennis Ball (realistic court proportions!) */
    CamPt bp;
    xform_world(bx_cm, (int16_t)(by_cm + 8), bz_cm, &bp);
    if (bp.z < CAM_ZNEAR) return;
    int16_t px, py;
    project_cam(&bp, &px, &py);

    uint8_t r = (bp.z < 1250) ? 2u : 1u;
    if (r >= 2u) {
        emit_circle(px, py, 3u, COL_BLACK, 1u);
        emit_circle(px, py, 2u, COL_BALL, 1u);
        emit_rect((int16_t)(px - 1), (int16_t)(py - 1), 1u, 1u, COL_WHITE);
    } else {
        emit_circle(px, py, 2u, COL_BLACK, 1u);
        emit_circle(px, py, 1u, COL_BALL, 1u);
        emit_rect(px, py, 1u, 1u, COL_WHITE);
    }
}

uint8_t ft_render3d_frame(const FtRenderScene *sc, uint32_t dst_fb_base) {
    if (!g_coproc_info.ready) return 0u;

    update_camera(sc);

    uint8_t near_idx = sc->flip_view ? 1u : 0u;
    uint8_t far_idx  = sc->flip_view ? 0u : 1u;

    /* Determine whether ball is on far side of net in current camera view */
    int16_t bz_view = (int16_t)(sc->ball->pos.z >> FT_SHIFT);
    if (sc->flip_view) bz_view = (int16_t)-bz_view;
    uint8_t ball_behind_net = (bz_view < 0) ? 1u : 0u;

    ft_coproc_draw_begin();
    draw_sky_and_stadium(sc);
    draw_3d_court(sc);

    /* Painter's depth order: Far player -> Ball (if far) -> 3D Net -> Ball (if near) -> Near player */
    draw_player_3d(sc, far_idx, 0u);
    if (ball_behind_net) draw_ball_3d(sc);
    draw_3d_net();
    if (!ball_behind_net) draw_ball_3d(sc);
    draw_player_3d(sc, near_idx, 1u);

    if (!ft_coproc_draw_flush()) return 0u;
    return ft_coproc_stream_4bpp_rle(dst_fb_base, VIEW_Y_START, 0u, VIEW_H);
}
