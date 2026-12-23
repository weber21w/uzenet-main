/*
 * ag_render3d.c - Crisp 160x88 Pixel-Exact 16-Color 4bpp 3D Renderer for ArduGolf.
 *
 * Uses exact ArduGolf fixed-point math (extern fsin/fsin16/rotation16/inv16),
 * overflow-free FDIST_CAMY_MOD painter's sort (far-to-near) with exact 3D ball
 * occlusion, directional sunlight shading, clean 3-band sky + coastal ocean +
 * orbiting sun + rolling hills, glowing cyan shot guide + golden bounce diamonds,
 * and stateless COPROC_FB_PACK_RLE streaming (zero color clash, zero stale tiles!).
 */
#include "ag_render3d.h"
#include "ag_coproc.h"
#include "spiram.h"

/* External ArduGolf fast fixed-point math helpers (defined in ag_main.c) */
extern int8_t   fsin(uint8_t angle);
extern int8_t   fcos(uint8_t angle);
extern int16_t  fsin16(uint16_t angle);
extern int16_t  fcos16(uint16_t angle);
extern uint16_t inv16(uint16_t x);
extern void     rotation16(int16_t m[9], uint16_t yaw, int16_t pitch);
extern int16_t  mul_f15_s16(int16_t a, int16_t b);

#define AG_ZNEAR 256

typedef struct {
    int16_t  x, y, z;
    uint16_t vdist; /* (dx^2 + dy^2 + dz^2) >> 18: max ~4000, sum of 3 + vy2 never overflows u16! */
} CamVert;

static CamVert CAM_VERTS[92];

static void xform_pt(const int16_t m[9], int16_t cx, int16_t cy, int16_t cz,
                     int16_t wx, int16_t wy, int16_t wz, CamVert *out) {
    int16_t dx = (int16_t)(wx - cx);
    int16_t dy = (int16_t)(wy - cy);
    int16_t dz = (int16_t)(wz - cz);
    out->x = (int16_t)(mul_f15_s16(dx, m[0]) + mul_f15_s16(dy, m[1]) + mul_f15_s16(dz, m[2]));
    out->y = (int16_t)(mul_f15_s16(dx, m[3]) + mul_f15_s16(dy, m[4]) + mul_f15_s16(dz, m[5]));
    out->z = (int16_t)(-(mul_f15_s16(dx, m[6]) + mul_f15_s16(dy, m[7]) + mul_f15_s16(dz, m[8])));
    int32_t ddx = dx, ddy = dy, ddz = dz;
    uint32_t q = (uint32_t)(ddx * ddx + ddy * ddy + ddz * ddz) >> 17;
    out->vdist = (q > 12000UL) ? 12000u : (uint16_t)q;
}

static uint16_t calc_ady_sq_q17(int16_t cy, int16_t wy) {
    int32_t dy = (int32_t)wy - cy;
    uint32_t ady = (uint32_t)(dy < 0 ? -dy : dy);
    if (ady > 32767UL) ady = 32767UL;
    uint32_t q = (ady * ady) >> 17;
    return (q > 1800UL) ? 1800u : (uint16_t)q;
}

static void project_cam(const CamVert *v, int16_t *sx, int16_t *sy) {
    uint16_t z = (v->z < AG_ZNEAR) ? (uint16_t)AG_ZNEAR : (uint16_t)v->z;
    uint16_t iz = inv16(z);
    /* Original ArduGolf 128x64: px = (iz * v.x) >> 18.
     * Scale by 1.25x (px + px/4) for crisp 160x88 framing without extra 32b mul! */
    int32_t px = ((int32_t)iz * (int32_t)v->x) >> 18;
    int32_t py = ((int32_t)iz * (int32_t)v->y) >> 18;
    int32_t nx = px + (px >> 2);
    int32_t ny = py + (py >> 2);
    if (nx < -320L) nx = -320L; else if (nx > 320L) nx = 320L;
    if (ny < -240L) ny = -240L; else if (ny > 240L) ny = 240L;
    *sx = (int16_t)((int16_t)(VIEW_W / 2) + (int16_t)nx);
    *sy = (int16_t)((int16_t)(VIEW_H / 2) - (int16_t)ny);
}

static uint8_t pat_for_face(const AgRenderScene *sc, uint8_t fi) {
    uint8_t acc = 0u;
    for (uint8_t p = 0u; p < 5u; p++) {
        acc = (uint8_t)(acc + sc->pat_faces[p]);
        if (fi < acc) return p;
    }
    return 4u;
}

/* ==================== Coprocessor 4bpp Draw Op Emitters ==================== */
static void emit_clear(uint8_t col) {
    coproc_fb_op_clear_t op = { COPROC_FB_OP_CLEAR, col };
    ag_coproc_draw_append(&op, (uint8_t)sizeof(op));
}

static void emit_fill_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t col) {
    if (w == 0u || h == 0u) return;
    coproc_fb_op_rect_t op;
    op.op    = COPROC_FB_OP_RECT;
    op.color = col;
    op.x     = x;
    op.y     = y;
    op.w     = w;
    op.h     = h;
    ag_coproc_draw_append(&op, (uint8_t)sizeof(op));
}

static void emit_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col) {
    coproc_fb_op_line_t op;
    op.op    = COPROC_FB_OP_LINE;
    op.color = col;
    op.x0    = x0;
    op.y0    = y0;
    op.x1    = x1;
    op.y1    = y1;
    ag_coproc_draw_append(&op, (uint8_t)sizeof(op));
}

static void emit_circle(int16_t cx, int16_t cy, uint8_t r, uint8_t col, uint8_t filled) {
    coproc_fb_op_circle_t op;
    op.op     = COPROC_FB_OP_CIRCLE;
    op.color  = col;
    op.flags  = filled ? 0u : 1u;
    op.radius = r;
    op.cx     = cx;
    op.cy     = cy;
    ag_coproc_draw_append(&op, (uint8_t)sizeof(op));
}

static void emit_tri(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2,
                     uint8_t col) {
    if (x0 < 0 && x1 < 0 && x2 < 0) return;
    if (x0 >= (int16_t)VIEW_W && x1 >= (int16_t)VIEW_W && x2 >= (int16_t)VIEW_W) return;
    if (y0 < 0 && y1 < 0 && y2 < 0) return;
    if (y0 >= (int16_t)VIEW_H && y1 >= (int16_t)VIEW_H && y2 >= (int16_t)VIEW_H) return;
    if ((x0 == x1 && x1 == x2) || (y0 == y1 && y1 == y2)) return;
    coproc_fb_op_tri_t op;
    op.op    = COPROC_FB_OP_TRI_FLAT;
    op.color = col;
    op.x0 = x0; op.y0 = y0;
    op.x1 = x1; op.y1 = y1;
    op.x2 = x2; op.y2 = y2;
    ag_coproc_draw_append(&op, (uint8_t)sizeof(op));
}

/* ==================== Crisp 16-Color Sky, Sun, Hills & Ocean ==================== */
static void draw_backdrop(const AgRenderScene *sc) {
    int16_t hy = (int16_t)((int16_t)(VIEW_H / 2) - (sc->pitch / 170));
    if (hy < 14) hy = 14;
    if (hy > (int16_t)(VIEW_H - 14)) hy = (int16_t)(VIEW_H - 14);

    uint8_t serene = (sc->course_id != 0u);
    int16_t b1 = (int16_t)(hy / 3);
    int16_t b2 = (int16_t)((hy * 2) / 3);

    /* Clean 3-band sky + 2-band ocean (zero dither -> razor-sharp & ultra-fast RLE!) */
    emit_clear(COL_SKY_TOP);
    if (b2 > b1) emit_fill_rect(0, b1, VIEW_W, (uint16_t)(b2 - b1), COL_SKY_MID);
    if (hy > b2) emit_fill_rect(0, b2, VIEW_W, (uint16_t)(hy - b2), COL_SKY_HORIZ);

    int16_t water_h = (int16_t)(VIEW_H - hy);
    int16_t mid_w = (int16_t)(water_h / 3);
    emit_fill_rect(0, hy, VIEW_W, (uint16_t)mid_w, COL_SKY_TOP);
    emit_fill_rect(0, (int16_t)(hy + mid_w), VIEW_W, (uint16_t)(water_h - mid_w), COL_WATER_DEEP);

    /* Orbiting Sun / Golden Sunset Orb (tracks camera yaw) */
    int16_t rel_yaw = (int16_t)(sc->yaw - 14000u);
    int16_t sun_x = (int16_t)((VIEW_W / 2) - (rel_yaw / 200));
    int16_t sun_y = serene ? (int16_t)(hy - 6) : (int16_t)(hy - 14);
    if (sun_x > -16 && sun_x < (int16_t)(VIEW_W + 16) && sun_y > -12 && sun_y < (int16_t)(hy + 4)) {
        emit_circle(sun_x, sun_y, serene ? 7u : 5u, COL_GOLD, 1u);
        emit_circle(sun_x, sun_y, 3u, COL_WHITE, 1u);
        for (uint8_t s = 0u; s < 3u; s++) {
            int16_t wy = (int16_t)(hy + 3 + s * 4);
            if (wy >= (int16_t)VIEW_H) break;
            int16_t half = (int16_t)(7 - s * 2 + ((sc->frame_num >> 3) & 1));
            emit_line((int16_t)(sun_x - half), wy, (int16_t)(sun_x + half), wy,
                      serene ? COL_GOLD : COL_SKY_HORIZ);
        }
    }

    /* Crisp drifting parallax clouds in upper sky */
    for (uint8_t c = 0u; c < 3u; c++) {
        uint16_t cyaw = (uint16_t)(sc->yaw + (uint16_t)c * 21845u + ((uint16_t)sc->frame_num << 3));
        int16_t cx = (int16_t)((VIEW_W / 2) - ((int16_t)cyaw / 200));
        int16_t cy = (int16_t)(hy - 13 - (int16_t)(c & 1u) * 6);
        if (cx > -20 && cx < (int16_t)(VIEW_W + 20) && cy > 2 && cy < (int16_t)(hy - 4)) {
            uint8_t ccol = serene ? COL_SKY_HORIZ : COL_WHITE;
            emit_circle(cx, cy, 4u, ccol, 1u);
            emit_circle((int16_t)(cx - 4), (int16_t)(cy + 1), 3u, ccol, 1u);
            emit_circle((int16_t)(cx + 4), (int16_t)(cy + 1), 3u, ccol, 1u);
        }
    }

    /* Rolling distant hills along the horizon */
    for (uint8_t h = 0u; h < 4u; h++) {
        uint16_t hyaw = (uint16_t)(sc->yaw + (uint16_t)h * 16384u);
        int16_t hx = (int16_t)((VIEW_W / 2) - ((int16_t)hyaw / 180));
        if (hx > -40 && hx < (int16_t)(VIEW_W + 40)) {
            int16_t peak_h = (int16_t)(6 + (h & 1u) * 4);
            emit_tri((int16_t)(hx - 30), hy, hx, (int16_t)(hy - peak_h), (int16_t)(hx + 30), hy, COL_HILL);
        }
    }
}

/* ==================== Near-Plane Clipping & Triangle Emission ==================== */
static void interp_cam_near(const CamVert *a, const CamVert *b, CamVert *out) {
    int32_t dz = (int32_t)b->z - (int32_t)a->z;
    if (dz == 0) { *out = *a; return; }
    int32_t t = (((int32_t)AG_ZNEAR - (int32_t)a->z) << 8) / dz;
    out->x = (int16_t)(a->x + (((int32_t)(b->x - a->x) * t) >> 8));
    out->y = (int16_t)(a->y + (((int32_t)(b->y - a->y) * t) >> 8));
    out->z = AG_ZNEAR;
    out->vdist = 0u;
}

static void emit_clipped_tri(const CamVert *c0, const CamVert *c1, const CamVert *c2, uint8_t col) {
    uint8_t b0 = (c0->z < AG_ZNEAR) ? 1u : 0u;
    uint8_t b1 = (c1->z < AG_ZNEAR) ? 1u : 0u;
    uint8_t b2 = (c2->z < AG_ZNEAR) ? 1u : 0u;
    uint8_t behind = (uint8_t)(b0 + b1 + b2);
    if (behind == 3u) return;

    const CamVert *pa = c0, *pb = c1, *pc = c2;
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
        CamVert q1, q2;
        interp_cam_near(pa, pb, &q1);
        interp_cam_near(pa, pc, &q2);
        int16_t x0, y0, x1, y1, x2, y2;
        project_cam(pa, &x0, &y0);
        project_cam(&q1, &x1, &y1);
        project_cam(&q2, &x2, &y2);
        emit_tri(x0, y0, x1, y1, x2, y2, col);
        return;
    }

    if (b1)      { pa = c1; pb = c2; pc = c0; }
    else if (b2) { pa = c2; pb = c0; pc = c1; }
    CamVert q1, q2;
    interp_cam_near(pa, pb, &q1);
    interp_cam_near(pa, pc, &q2);
    int16_t xb, yb, xc, yc, xq1, yq1, xq2, yq2;
    project_cam(pb, &xb, &yb);
    project_cam(pc, &xc, &yc);
    project_cam(&q1, &xq1, &yq1);
    project_cam(&q2, &xq2, &yq2);
    emit_tri(xq1, yq1, xb, yb, xc, yc, col);
    emit_tri(xq1, yq1, xc, yc, xq2, yq2, col);
}

/* ==================== Golf Ball & Flag Drawing ==================== */
static void draw_ball_only(const AgRenderScene *sc, const int16_t m[9]) {
    if (sc->ball_in_hole) return;
    CamVert bc, bs;
    xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z, sc->ball_x, sc->ball_y, sc->ball_z, &bc);
    if (bc.z < AG_ZNEAR) return;
    int16_t bx, by, brx, bry;
    project_cam(&bc, &bx, &by);
    CamVert be = bc;
    be.x = (int16_t)(be.x + 128);
    project_cam(&be, &brx, &bry);
    int16_t r = (int16_t)(brx - bx);
    if (r < 2) r = 2;
    if (r > 14) r = 14;

    /* Crisp dark ground contact shadow */
    xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z, sc->ball_x, (int16_t)(sc->ball_y - 110), sc->ball_z, &bs);
    if (bs.z >= AG_ZNEAR) {
        int16_t sx, sy;
        project_cam(&bs, &sx, &sy);
        emit_circle((int16_t)(sx + 1), (int16_t)(sy + 1), (uint8_t)r, COL_BLACK, 1u);
    }

    /* 3D shaded golf ball: dark rim -> cool tint -> pure white lit core */
    emit_circle(bx, by, (uint8_t)(r + 1), COL_BLACK, 1u);
    emit_circle(bx, by, (uint8_t)r, COL_SKY_HORIZ, 1u);
    if (r >= 3) {
        emit_circle((int16_t)(bx - 1), (int16_t)(by - 1), (uint8_t)(r - 1), COL_WHITE, 1u);
    } else {
        emit_circle(bx, by, (uint8_t)(r - 1), COL_WHITE, 1u);
    }
}

static void draw_flag_guide_confetti(const AgRenderScene *sc, const int16_t m[9]) {
    /* 1. Crisp Flagpole + Animated Waving Crimson Pennant */
    CamVert fb, ft, fp;
    xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z, sc->flag_x, (int16_t)(sc->flag_y + 64), sc->flag_z, &fb);
    xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z, sc->flag_x, (int16_t)(sc->flag_y + 256 * 5), sc->flag_z, &ft);
    int16_t wave = (int16_t)fsin((uint8_t)(sc->frame_num << 3)) * 2;
    xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z,
             (int16_t)(sc->flag_x + wave), (int16_t)(sc->flag_y + 256 * 4), (int16_t)(sc->flag_z - 256 * 2), &fp);

    if (fb.z >= AG_ZNEAR && ft.z >= AG_ZNEAR) {
        int16_t x0, y0, x1, y1;
        project_cam(&fb, &x0, &y0);
        project_cam(&ft, &x1, &y1);
        emit_line(x0, y0, x1, y1, COL_WHITE);
        emit_circle(x1, y1, 1u, COL_GOLD, 1u);
        if (fp.z >= AG_ZNEAR) {
            CamVert fm;
            xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z, sc->flag_x, (int16_t)(sc->flag_y + 256 * 3), sc->flag_z, &fm);
            if (fm.z >= AG_ZNEAR) {
                int16_t xm, ym, xp, yp;
                project_cam(&fm, &xm, &ym);
                project_cam(&fp, &xp, &yp);
                emit_tri(x1, y1, xm, ym, xp, yp, COL_RED);
            }
        }
    }

    /* 2. Crisp Glowing Cyan Dotted Physics Shot Guide + Golden Bounce Diamonds */
    if (sc->guide_pts && sc->guide_count > 0u) {
        int16_t prev_x = -99, prev_y = -99;
        for (uint8_t i = 0u; i < sc->guide_count; i++) {
            CamVert gp;
            xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z,
                     sc->guide_pts[i].x, (int16_t)(sc->guide_pts[i].y + 40), sc->guide_pts[i].z, &gp);
            if (gp.z < AG_ZNEAR) continue;
            int16_t gx, gy;
            project_cam(&gp, &gx, &gy);
            if (gx < 2 || gx >= (int16_t)(VIEW_W - 2) || gy < 2 || gy >= (int16_t)(VIEW_H - 2)) continue;
            if (sc->guide_pts[i].flags & 1u) {
                emit_line(gx, (int16_t)(gy - 3), (int16_t)(gx + 3), gy, COL_GOLD);
                emit_line((int16_t)(gx + 3), gy, gx, (int16_t)(gy + 3), COL_GOLD);
                emit_line(gx, (int16_t)(gy + 3), (int16_t)(gx - 3), gy, COL_GOLD);
                emit_line((int16_t)(gx - 3), gy, gx, (int16_t)(gy - 3), COL_WHITE);
                prev_x = gx; prev_y = gy;
            } else if (i > 0u) {
                int16_t adx = gx > prev_x ? (gx - prev_x) : (prev_x - gx);
                int16_t ady = gy > prev_y ? (gy - prev_y) : (prev_y - gy);
                if (adx + ady >= 5) {
                    emit_circle(gx, (int16_t)(gy + 1), 1u, COL_BLACK, 1u);
                    emit_circle(gx, gy, 1u, COL_CYAN, 1u);
                    prev_x = gx; prev_y = gy;
                }
            }
        }
    }

    /* 3. Sunk-Putt Confetti Burst */
    if (sc->hole_celebrate > 0u && fb.z >= AG_ZNEAR) {
        int16_t cx, cy;
        project_cam(&fb, &cx, &cy);
        uint8_t t = sc->hole_celebrate;
        static const uint8_t pcols[4] = { COL_GOLD, COL_RED, COL_CYAN, COL_WHITE };
        for (uint8_t p = 0u; p < 12u; p++) {
            int16_t vx = (int16_t)fsin((uint8_t)(p * 21u + 7u)) >> 4;
            int16_t px = (int16_t)(cx + ((vx * (int16_t)t) >> 2));
            int16_t py = (int16_t)(cy - (int16_t)t * 2 + (((int16_t)t * (int16_t)t) >> 4) - (int16_t)(p & 3u) * 2);
            if (px >= 1 && px < (int16_t)(VIEW_W - 1) && py >= 1 && py < (int16_t)(VIEW_H - 1)) {
                emit_circle(px, py, 1u, pcols[p & 3u], 1u);
            }
        }
    }
}

/* ==================== Painter-Sorted Course Geometry (Exact 3D Occlusion) ==================== */
static void draw_course_and_ball(const AgRenderScene *sc, const int16_t m[9]) {
    uint8_t nv = sc->num_verts;
    if (nv > 92u) nv = 92u;
    uint8_t nf = sc->num_faces;
    if (nf > 96u) nf = 96u;

    for (uint8_t i = 0u; i < nv; i++) {
        int16_t wx = (int16_t)sc->vxz[(uint8_t)(i * 2u + 0u)] * 64;
        int16_t wy = (int16_t)sc->vy[i] * 64;
        int16_t wz = (int16_t)sc->vxz[(uint8_t)(i * 2u + 1u)] * 64;
        xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z, wx, wy, wz, &CAM_VERTS[i]);
    }

    /* Ball depth metric using exact ArduGolf FDIST_CAMY_MOD (*16) vertical weight */
    CamVert btmp;
    xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z, sc->ball_x, sc->ball_y, sc->ball_z, &btmp);
    uint16_t b_vy2 = calc_ady_sq_q17(sc->cam_y, sc->ball_y);
    uint16_t ball_fdist = (uint16_t)(btmp.vdist * 3u + b_vy2 * 16u);
    if (ball_fdist > 48u) ball_fdist = (uint16_t)(ball_fdist - 48u);

    uint8_t  *faces_buf = &g_shared_scratch[0];
    uint8_t  *vis_idx   = &g_shared_scratch[288];
    uint16_t *vis_key   = (uint16_t *)&g_shared_scratch[384];

    if (sc->faces) {
        for (uint16_t b = 0u; b < (uint16_t)nf * 3u; b++) faces_buf[b] = sc->faces[b];
    } else if (nf > 0u) {
        spiram_read_block(SPIRAM_HOLE_BASE + (uint32_t)sc->faces_spi_off,
                          faces_buf, (uint16_t)nf * 3u);
    }

    uint8_t nvis = 0u;
    for (uint8_t fi = 0u; fi < nf; fi++) {
        uint8_t i0 = faces_buf[(uint16_t)fi * 3u + 0u];
        uint8_t i1 = faces_buf[(uint16_t)fi * 3u + 1u];
        uint8_t i2 = faces_buf[(uint16_t)fi * 3u + 2u];
        if (i0 >= nv || i1 >= nv || i2 >= nv) continue;
        if (CAM_VERTS[i0].z < AG_ZNEAR && CAM_VERTS[i1].z < AG_ZNEAR && CAM_VERTS[i2].z < AG_ZNEAR)
            continue;

        uint16_t a0 = calc_ady_sq_q17(sc->cam_y, (int16_t)sc->vy[i0] * 64);
        uint16_t a1 = calc_ady_sq_q17(sc->cam_y, (int16_t)sc->vy[i1] * 64);
        uint16_t a2 = calc_ady_sq_q17(sc->cam_y, (int16_t)sc->vy[i2] * 64);
        uint16_t amin = a0;
        if (a1 < amin) amin = a1;
        if (a2 < amin) amin = a2;
        uint16_t key = (uint16_t)(CAM_VERTS[i0].vdist + CAM_VERTS[i1].vdist + CAM_VERTS[i2].vdist + amin * 16u);
        if (pat_for_face(sc, fi) == 0u && key > 24u) key = (uint16_t)(key - 24u);

        uint8_t pos = nvis++;
        while (pos > 0u && vis_key[pos - 1u] < key) {
            vis_key[pos] = vis_key[pos - 1u];
            vis_idx[pos] = vis_idx[pos - 1u];
            pos--;
        }
        vis_key[pos] = key;
        vis_idx[pos] = fi;
    }

    /* Mark vertices referenced by any near-plane-straddling face so we keep
     * their raw 3D camera coords; pre-project EVERY other vertex ONCE (~4x faster!). */
    for (uint8_t i = 0u; i < nv; i++) CAM_VERTS[i].vdist = 0u;
    for (uint8_t k = 0u; k < nvis; k++) {
        uint8_t fi = vis_idx[k];
        uint8_t i0 = faces_buf[(uint16_t)fi * 3u + 0u];
        uint8_t i1 = faces_buf[(uint16_t)fi * 3u + 1u];
        uint8_t i2 = faces_buf[(uint16_t)fi * 3u + 2u];
        if (CAM_VERTS[i0].z < AG_ZNEAR || CAM_VERTS[i1].z < AG_ZNEAR || CAM_VERTS[i2].z < AG_ZNEAR) {
            CAM_VERTS[i0].vdist = 1u;
            CAM_VERTS[i1].vdist = 1u;
            CAM_VERTS[i2].vdist = 1u;
        }
    }
    for (uint8_t i = 0u; i < nv; i++) {
        if (CAM_VERTS[i].vdist == 0u && CAM_VERTS[i].z >= AG_ZNEAR) {
            int16_t sx, sy;
            project_cam(&CAM_VERTS[i], &sx, &sy);
            CAM_VERTS[i].x = sx;
            CAM_VERTS[i].y = sy;
            CAM_VERTS[i].vdist = 0xFFFFu;
        }
    }

    uint8_t ball_drawn = 0u;
    for (uint8_t k = 0u; k < nvis; k++) {
        if (!ball_drawn && vis_key[k] < ball_fdist) {
            draw_ball_only(sc, m);
            ball_drawn = 1u;
        }
        uint8_t fi  = vis_idx[k];
        uint8_t pat = pat_for_face(sc, fi);
        uint8_t i0  = faces_buf[(uint16_t)fi * 3u + 0u];
        uint8_t i1  = faces_buf[(uint16_t)fi * 3u + 1u];
        uint8_t i2  = faces_buf[(uint16_t)fi * 3u + 2u];

        int8_t x0 = sc->vxz[(uint8_t)(i0 * 2u + 0u)], z0 = sc->vxz[(uint8_t)(i0 * 2u + 1u)], y0 = sc->vy[i0];
        int8_t x1 = sc->vxz[(uint8_t)(i1 * 2u + 0u)], z1 = sc->vxz[(uint8_t)(i1 * 2u + 1u)], y1 = sc->vy[i1];
        int8_t x2 = sc->vxz[(uint8_t)(i2 * 2u + 0u)], z2 = sc->vxz[(uint8_t)(i2 * 2u + 1u)], y2 = sc->vy[i2];

        int16_t e1x = (int16_t)((int16_t)x1 - x0) >> 1;
        int16_t e1y = (int16_t)((int16_t)y1 - y0);
        int16_t e1z = (int16_t)((int16_t)z1 - z0) >> 1;
        int16_t e2x = (int16_t)((int16_t)x2 - x0) >> 1;
        int16_t e2y = (int16_t)((int16_t)y2 - y0);
        int16_t e2z = (int16_t)((int16_t)z2 - z0) >> 1;
        int16_t nx = (int16_t)(e1y * e2z - e1z * e2y);
        int16_t ny = (int16_t)(e1z * e2x - e1x * e2z);
        int16_t nz = (int16_t)(e1x * e2y - e1y * e2x);
        if (ny < 0) { nx = (int16_t)-nx; ny = (int16_t)-ny; nz = (int16_t)-nz; }
        int16_t anx = nx < 0 ? (int16_t)-nx : nx;
        int16_t any = ny;
        int16_t anz = nz < 0 ? (int16_t)-nz : nz;

        uint8_t is_floor = (any >= anx && any >= anz && any > 0) ? 1u : 0u;
        uint8_t is_slope = (!is_floor && any > 0 && (any * 3 >= anx && any * 3 >= anz)) ? 1u : 0u;

        uint8_t col;
        if (pat == 0u) {
            col = COL_BLACK;
        } else if (is_floor) {
            if (pat >= 4u)      col = ((((int16_t)z0 + z1 + z2) / 18) & 1) ? COL_GRASS_LIT : COL_GRASS_MID;
            else if (pat == 3u) col = COL_GRASS_LIT;
            else if (pat == 2u) col = COL_GRASS_DARK;
            else                col = COL_WALL_LIT;
        } else if (is_slope && pat >= 2u) {
            int16_t sun = (int16_t)(nx + ny + (nz >> 1));
            col = (sun > 0) ? COL_GRASS_LIT : COL_GRASS_DARK;
        } else {
            int16_t sun = (int16_t)(nx + (ny >> 1) + (nz >> 1));
            if (anx >= anz) {
                if (pat >= 3u)      col = (sun >= 0) ? COL_WALL_LIT : COL_WALL_MID;
                else if (pat == 2u) col = (sun >= 0) ? COL_WALL_MID : COL_WALL_DARK;
                else                col = COL_WALL_MID;
            } else {
                if (pat >= 3u)      col = COL_WALL_MID;
                else                col = COL_WALL_DARK;
            }
        }

        if (CAM_VERTS[i0].vdist == 0xFFFFu && CAM_VERTS[i1].vdist == 0xFFFFu && CAM_VERTS[i2].vdist == 0xFFFFu) {
            emit_tri(CAM_VERTS[i0].x, CAM_VERTS[i0].y,
                     CAM_VERTS[i1].x, CAM_VERTS[i1].y,
                     CAM_VERTS[i2].x, CAM_VERTS[i2].y, col);
        } else {
            emit_clipped_tri(&CAM_VERTS[i0], &CAM_VERTS[i1], &CAM_VERTS[i2], col);
        }
    }

    if (!ball_drawn) draw_ball_only(sc, m);
}

uint8_t ag_render3d_frame(const AgRenderScene *sc, uint32_t dst_fb_base) {
    if (!g_coproc_info.ready) return 0u;

    int16_t m[9];
    rotation16(m, sc->yaw, sc->pitch);

    ag_coproc_draw_begin();
    draw_backdrop(sc);
    draw_course_and_ball(sc, m);
    draw_flag_guide_confetti(sc, m);
    if (!ag_coproc_draw_flush()) return 0u;

    return ag_coproc_stream_4bpp_rle(dst_fb_base, VIEW_Y_START, 0u, VIEW_H);
}
