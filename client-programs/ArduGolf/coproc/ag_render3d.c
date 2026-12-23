/*
 * ag_render3d.c - 256-Color RGB332 Z-Buffered Textured & Directional-Lit 3D
 *                 Golf Renderer for the UzeNet ESP8266 Coprocessor (192x84).
 */
#include "ag_render3d.h"
#include "ag_coproc.h"
#include "spiram.h"
#include <string.h>

/* External ArduGolf fast fixed-point math helpers */
extern int8_t  fsin(uint8_t angle);
extern int8_t  fcos(uint8_t angle);
extern int16_t fsin16(uint16_t angle);
extern int16_t fcos16(uint16_t angle);
extern uint16_t inv16(uint16_t x);
extern void    rotation16(int16_t m[9], uint16_t yaw, int16_t pitch);
extern int16_t mul_f15_s16(int16_t a, int16_t b);

#define AG_ZNEAR 256

typedef struct {
    int16_t vx, vy, vz; /* camera-space coordinates */
    int16_t sx, sy;     /* screen-space pixels (192x84) */
    uint8_t depth;      /* 8-bit Z-buffer depth (1..252) */
    uint8_t valid;      /* 1 if vz >= AG_ZNEAR */
} ProjVert;

/* Use g_shared_scratch? No — we have ~1 KB free SRAM or keep a tiny 100-entry
 * camera cache? Let's size it carefully: 100 * 6 B = 600 B! Better yet, store
 * camera-space {vx,vy,vz} ONLY if needed, or compute sx/sy/depth lazily!
 * Actually 92 verts * 6 B = 552 B fits INSIDE g_shared_scratch[592]!! */
typedef struct {
    int16_t x, y, z;
} CamVert;

#define CAM_VERTS ((CamVert *)g_shared_scratch) /* 96 * 6 = 576 B <= 592 B! */

static inline uint8_t depth_from_z(int16_t z) {
    if (z <= AG_ZNEAR) return 1u;
    uint16_t uz = (uint16_t)(z - AG_ZNEAR);
    uint16_t d;
    if (uz < 1024u)      d = (uint16_t)(1u + (uz >> 4));
    else if (uz < 4096u) d = (uint16_t)(65u + ((uz - 1024u) >> 5));
    else                 d = (uint16_t)(161u + ((uz - 4096u) >> 7));
    return (d > 252u) ? 252u : (uint8_t)d;
}

static void xform_pt(const int16_t m[9], int16_t cx, int16_t cy, int16_t cz,
                     int16_t wx, int16_t wy, int16_t wz, CamVert *out) {
    int16_t dx = (int16_t)(wx - cx);
    int16_t dy = (int16_t)(wy - cy);
    int16_t dz = (int16_t)(wz - cz);
    out->x = (int16_t)(mul_f15_s16(dx, m[0]) + mul_f15_s16(dy, m[1]) + mul_f15_s16(dz, m[2]));
    out->y = (int16_t)(mul_f15_s16(dx, m[3]) + mul_f15_s16(dy, m[4]) + mul_f15_s16(dz, m[5]));
    out->z = (int16_t)(-(mul_f15_s16(dx, m[6]) + mul_f15_s16(dy, m[7]) + mul_f15_s16(dz, m[8])));
}

static void project_cam(const CamVert *v, int16_t *sx, int16_t *sy) {
    uint16_t z = (v->z < AG_ZNEAR) ? (uint16_t)AG_ZNEAR : (uint16_t)v->z;
    uint16_t iz = inv16(z);
    /* Original ArduGolf 128x64: px = (iz * v.x) >> 18.
     * Scale by 1.375x (11/8) for crisp 192x84 widescreen framing! */
    int32_t nx = ((int32_t)iz * (int32_t)v->x) >> 15;
    int32_t ny = ((int32_t)iz * (int32_t)v->y) >> 15;
    nx = (nx * 11L) >> 6;
    ny = (ny * 11L) >> 6;
    if (nx < -400L) nx = -400L; else if (nx > 400L) nx = 400L;
    if (ny < -300L) ny = -300L; else if (ny > 300L) ny = 300L;
    *sx = (int16_t)((int16_t)(VIEW_W / 2) + (int16_t)nx);
    *sy = (int16_t)((int16_t)(VIEW_H / 2) - (int16_t)ny);
}

static void emit_clear(uint8_t col) {
    coproc_fb_op_clear_t op = { COPROC_FB_OP_CLEAR, col };
    ag_coproc_draw_append(&op, sizeof(op));
}

static void emit_grad(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t c0, uint8_t c1, uint8_t flags) {
    if (h == 0u || w == 0u) return;
    coproc_fb_op_grad_rect_t op;
    op.op = COPROC_FB_OP_GRAD_RECT;
    op.flags = flags;
    op.x = x; op.y = y; op.w = w; op.h = h;
    op.c0 = c0; op.c1 = c1;
    ag_coproc_draw_append(&op, sizeof(op));
}

static void emit_blend(uint8_t mode) {
    coproc_fb_op_blend_state_t op = { COPROC_FB_OP_BLEND_STATE, mode, 0u, 0u };
    ag_coproc_draw_append(&op, sizeof(op));
}

static void emit_circle(int16_t cx, int16_t cy, uint8_t r, uint8_t col, uint8_t filled) {
    coproc_fb_op_circle_t op;
    op.op = COPROC_FB_OP_CIRCLE;
    op.color = col;
    op.cx = cx; op.cy = cy;
    op.radius = r;
    op.flags = filled ? 0u : 1u;
    ag_coproc_draw_append(&op, sizeof(op));
}

static void emit_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col) {
    coproc_fb_op_line_t op;
    op.op = COPROC_FB_OP_LINE;
    op.color = col;
    op.x0 = x0; op.y0 = y0; op.x1 = x1; op.y1 = y1;
    ag_coproc_draw_append(&op, sizeof(op));
}

static void emit_tri_z(int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                       int16_t x2, int16_t y2, uint8_t col, uint8_t depth) {
    if (x0 < 0 && x1 < 0 && x2 < 0) return;
    if (x0 >= (int16_t)VIEW_W && x1 >= (int16_t)VIEW_W && x2 >= (int16_t)VIEW_W) return;
    if (y0 < 0 && y1 < 0 && y2 < 0) return;
    if (y0 >= (int16_t)VIEW_H && y1 >= (int16_t)VIEW_H && y2 >= (int16_t)VIEW_H) return;
    coproc_fb_op_tri_z_t op;
    op.op = COPROC_FB_OP_TRI_Z;
    op.color = col;
    op.depth = depth;
    op.x0 = x0; op.y0 = y0;
    op.x1 = x1; op.y1 = y1;
    op.x2 = x2; op.y2 = y2;
    ag_coproc_draw_append(&op, sizeof(op));
}

static void emit_tri_tex(uint8_t slot, int16_t x0, int16_t y0, int16_t x1, int16_t y1,
                         int16_t x2, int16_t y2,
                         uint8_t u0, uint8_t v0, uint8_t u1, uint8_t v1, uint8_t u2, uint8_t v2,
                         uint8_t depth) {
    if (x0 < 0 && x1 < 0 && x2 < 0) return;
    if (x0 >= (int16_t)VIEW_W && x1 >= (int16_t)VIEW_W && x2 >= (int16_t)VIEW_W) return;
    if (y0 < 0 && y1 < 0 && y2 < 0) return;
    if (y0 >= (int16_t)VIEW_H && y1 >= (int16_t)VIEW_H && y2 >= (int16_t)VIEW_H) return;
    coproc_fb_op_tri_tex_t op;
    op.op = COPROC_FB_OP_TRI_TEX;
    op.tex_slot = slot;
    op.tex_off = 0u;
    op.tex_w = 32u;
    op.tex_h = 32u;
    op.tex_stride = 32u;
    op.depth = depth;
    op.key_color = 0u;
    op.flags = COPROC_TRITEX_FLAG_WRAP | COPROC_TRITEX_FLAG_ZTEST | COPROC_TRITEX_FLAG_ZWRITE;
    op.reserved = 0u;
    op.x0 = x0; op.y0 = y0;
    op.x1 = x1; op.y1 = y1;
    op.x2 = x2; op.y2 = y2;
    op.u0 = u0; op.v0 = v0;
    op.u1 = u1; op.v1 = v1;
    op.u2 = u2; op.v2 = v2;
    ag_coproc_draw_append(&op, sizeof(op));
}

static void draw_backdrop(const AgRenderScene *sc) {
    /* Pitch-reactive horizon line */
    int16_t hy = (int16_t)(30 + (sc->pitch >> 7));
    if (hy < 8) hy = 8;
    if (hy > 66) hy = 66;
    uint16_t mid_sky = (uint16_t)(hy >> 1);
    uint8_t serene = (sc->course_id != 0u);

    /* Clear FB + Z-buffer (0xFF) first */
    emit_clear(serene ? RGB332(0, 1, 2) : RGB332(0, 2, 3));

    if (!serene) {
        /* Classic Sunny Meadow Sky: deep azure -> sky blue -> warm cream horizon */
        emit_grad(0, 0, VIEW_W, mid_sky, RGB332(1, 3, 3), RGB332(2, 6, 3), COPROC_GRAD_FLAG_DITHER);
        emit_grad(0, (int16_t)mid_sky, VIEW_W, (uint16_t)(hy - mid_sky),
                  RGB332(2, 6, 3), RGB332(6, 7, 3), COPROC_GRAD_FLAG_DITHER);
        /* Sparkling coastal ocean below horizon */
        emit_grad(0, hy, VIEW_W, (uint16_t)(VIEW_H - hy),
                  RGB332(0, 5, 3), RGB332(0, 2, 2), COPROC_GRAD_FLAG_DITHER);
    } else {
        /* Serene Golden Sunset: twilight indigo -> rose coral -> golden amber */
        emit_grad(0, 0, VIEW_W, mid_sky, RGB332(1, 1, 2), RGB332(5, 2, 2), COPROC_GRAD_FLAG_DITHER);
        emit_grad(0, (int16_t)mid_sky, VIEW_W, (uint16_t)(hy - mid_sky),
                  RGB332(5, 2, 2), RGB332(7, 5, 1), COPROC_GRAD_FLAG_DITHER);
        /* Calm reflective twilight water below horizon */
        emit_grad(0, hy, VIEW_W, (uint16_t)(VIEW_H - hy),
                  RGB332(3, 2, 2), RGB332(0, 1, 2), COPROC_GRAD_FLAG_DITHER);
    }

    /* Orbiting Sun / Sunset Orb (tracks camera yaw naturally!) */
    int16_t rel_yaw = (int16_t)(sc->yaw - 14000u);
    int16_t sun_x = (int16_t)(96 - (rel_yaw / 170));
    int16_t sun_y = serene ? (int16_t)(hy - 7) : (int16_t)(hy - 17);
    if (sun_x > -20 && sun_x < (int16_t)(VIEW_W + 20) && sun_y > -14 && sun_y < (int16_t)(hy + 6)) {
        emit_blend(COPROC_BLEND_ALPHA50);
        emit_circle(sun_x, sun_y, serene ? 11u : 9u, serene ? RGB332(7, 4, 0) : RGB332(7, 7, 1), 1u);
        emit_blend(COPROC_BLEND_REPLACE);
        emit_circle(sun_x, sun_y, serene ? 6u : 5u, serene ? RGB332(7, 6, 1) : RGB332(7, 7, 2), 1u);
        emit_circle(sun_x, sun_y, 3u, RGB332(7, 7, 3), 1u);
        /* Gentle shimmer reflection on water directly below sun */
        for (uint8_t s = 0u; s < 4u; s++) {
            int16_t wy = (int16_t)(hy + 3 + s * 4);
            if (wy >= (int16_t)VIEW_H) break;
            int16_t half = (int16_t)(10 - s * 2 + ((sc->frame_num >> 2) & 1));
            emit_line((int16_t)(sun_x - half), wy, (int16_t)(sun_x + half), wy,
                      serene ? RGB332(7, 5, 1) : RGB332(6, 7, 3));
        }
    }

    /* Soft drifting parallax clouds in upper sky */
    emit_blend(COPROC_BLEND_ALPHA50);
    for (uint8_t c = 0u; c < 3u; c++) {
        uint16_t cyaw = (uint16_t)(sc->yaw + (uint16_t)c * 21845u + ((uint16_t)sc->frame_num << 3));
        int16_t cx = (int16_t)(96 - ((int16_t)cyaw / 170));
        int16_t cy = (int16_t)(hy - 14 - (int16_t)(c & 1u) * 6);
        if (cx > -24 && cx < (int16_t)(VIEW_W + 24) && cy > 2 && cy < (int16_t)(hy - 3)) {
            uint8_t ccol = serene ? RGB332(7, 5, 2) : RGB332(7, 7, 3);
            emit_circle(cx, cy, 5u, ccol, 1u);
            emit_circle((int16_t)(cx - 5), (int16_t)(cy + 1), 4u, ccol, 1u);
            emit_circle((int16_t)(cx + 5), (int16_t)(cy + 1), 4u, ccol, 1u);
        }
    }
    emit_blend(COPROC_BLEND_REPLACE);

    /* Distant rolling hills silhouette right along the horizon (depth=254, behind all course) */
    uint8_t hill_col = serene ? RGB332(2, 2, 2) : RGB332(1, 4, 2);
    for (uint8_t h = 0u; h < 4u; h++) {
        uint16_t hyaw = (uint16_t)(sc->yaw + (uint16_t)h * 16384u);
        int16_t hx = (int16_t)(96 - ((int16_t)hyaw / 150));
        if (hx > -50 && hx < (int16_t)(VIEW_W + 50)) {
            int16_t peak_h = (int16_t)(6 + (h & 1u) * 4);
            emit_tri_z((int16_t)(hx - 34), hy, hx, (int16_t)(hy - peak_h), (int16_t)(hx + 34), hy, hill_col, 254u);
        }
    }
}

static void interp_cam_near(const CamVert *a, const CamVert *b, CamVert *out,
                            uint8_t ua, uint8_t va, uint8_t ub, uint8_t vb,
                            uint8_t *uo, uint8_t *vo) {
    int32_t dz = (int32_t)b->z - (int32_t)a->z;
    if (dz == 0) { *out = *a; *uo = ua; *vo = va; return; }
    int32_t t = (((int32_t)AG_ZNEAR - (int32_t)a->z) << 8) / dz;
    out->x = (int16_t)(a->x + (((int32_t)(b->x - a->x) * t) >> 8));
    out->y = (int16_t)(a->y + (((int32_t)(b->y - a->y) * t) >> 8));
    out->z = AG_ZNEAR;
    *uo = (uint8_t)(ua + (((int16_t)ub - (int16_t)ua) * (int16_t)t >> 8));
    *vo = (uint8_t)(va + (((int16_t)vb - (int16_t)va) * (int16_t)t >> 8));
}

static void emit_clipped_tri(const CamVert *c0, const CamVert *c1, const CamVert *c2,
                             uint8_t u0, uint8_t v0, uint8_t u1, uint8_t v1, uint8_t u2, uint8_t v2,
                             uint8_t use_tex, uint8_t tex_slot, uint8_t flat_col, int8_t depth_bias) {
    uint8_t b0 = (c0->z < AG_ZNEAR) ? 1u : 0u;
    uint8_t b1 = (c1->z < AG_ZNEAR) ? 1u : 0u;
    uint8_t b2 = (c2->z < AG_ZNEAR) ? 1u : 0u;
    uint8_t behind = (uint8_t)(b0 + b1 + b2);
    if (behind == 3u) return;

    const CamVert *pa = c0, *pb = c1, *pc = c2;
    uint8_t ua = u0, va = v0, ub = u1, vb = v1, uc = u2, vc = v2;

    if (behind == 0u) {
        int16_t x0, y0, x1, y1, x2, y2;
        project_cam(pa, &x0, &y0);
        project_cam(pb, &x1, &y1);
        project_cam(pc, &x2, &y2);
        int16_t avg_z = (int16_t)(((int32_t)pa->z + (int32_t)pb->z + (int32_t)pc->z) / 3L);
        int16_t d = (int16_t)depth_from_z(avg_z) + depth_bias;
        if (d < 1) d = 1; else if (d > 252) d = 252;
        if (use_tex) emit_tri_tex(tex_slot, x0, y0, x1, y1, x2, y2, ua, va, ub, vb, uc, vc, (uint8_t)d);
        else         emit_tri_z(x0, y0, x1, y1, x2, y2, flat_col, (uint8_t)d);
        return;
    }

    if (behind == 2u) {
        /* Rotate so pa is the single vertex in front */
        if (!b1) { pa = c1; pb = c2; pc = c0; ua = u1; va = v1; ub = u2; vb = v2; uc = u0; vc = v0; }
        else if (!b2) { pa = c2; pb = c0; pc = c1; ua = u2; va = v2; ub = u0; vb = v0; uc = u1; vc = v1; }
        CamVert q1, q2;
        uint8_t uq1, vq1, uq2, vq2;
        interp_cam_near(pa, pb, &q1, ua, va, ub, vb, &uq1, &vq1);
        interp_cam_near(pa, pc, &q2, ua, va, uc, vc, &uq2, &vq2);
        int16_t x0, y0, x1, y1, x2, y2;
        project_cam(pa, &x0, &y0);
        project_cam(&q1, &x1, &y1);
        project_cam(&q2, &x2, &y2);
        int16_t avg_z = (int16_t)(((int32_t)pa->z + (int32_t)AG_ZNEAR * 2L) / 3L);
        int16_t d = (int16_t)depth_from_z(avg_z) + depth_bias;
        if (d < 1) d = 1; else if (d > 252) d = 252;
        if (use_tex) emit_tri_tex(tex_slot, x0, y0, x1, y1, x2, y2, ua, va, uq1, vq1, uq2, vq2, (uint8_t)d);
        else         emit_tri_z(x0, y0, x1, y1, x2, y2, flat_col, (uint8_t)d);
        return;
    }

    /* behind == 1: rotate so pa is the single vertex behind ZNEAR -> emit 2 triangles */
    if (b1) { pa = c1; pb = c2; pc = c0; ua = u1; va = v1; ub = u2; vb = v2; uc = u0; vc = v0; }
    else if (b2) { pa = c2; pb = c0; pc = c1; ua = u2; va = v2; ub = u0; vb = v0; uc = u1; vc = v1; }
    CamVert q1, q2;
    uint8_t uq1, vq1, uq2, vq2;
    interp_cam_near(pa, pb, &q1, ua, va, ub, vb, &uq1, &vq1);
    interp_cam_near(pa, pc, &q2, ua, va, uc, vc, &uq2, &vq2);
    int16_t xb, yb, xc, yc, xq1, yq1, xq2, yq2;
    project_cam(pb, &xb, &yb);
    project_cam(pc, &xc, &yc);
    project_cam(&q1, &xq1, &yq1);
    project_cam(&q2, &xq2, &yq2);
    int16_t z1 = (int16_t)(((int32_t)pb->z + (int32_t)pc->z + AG_ZNEAR) / 3L);
    int16_t z2 = (int16_t)(((int32_t)pc->z + AG_ZNEAR * 2L) / 3L);
    int16_t d1 = (int16_t)depth_from_z(z1) + depth_bias;
    int16_t d2 = (int16_t)depth_from_z(z2) + depth_bias;
    if (d1 < 1) d1 = 1; else if (d1 > 252) d1 = 252;
    if (d2 < 1) d2 = 1; else if (d2 > 252) d2 = 252;
    if (use_tex) {
        emit_tri_tex(tex_slot, xq1, yq1, xb, yb, xc, yc, uq1, vq1, ub, vb, uc, vc, (uint8_t)d1);
        emit_tri_tex(tex_slot, xq1, yq1, xc, yc, xq2, yq2, uq1, vq1, uc, vc, uq2, vq2, (uint8_t)d2);
    } else {
        emit_tri_z(xq1, yq1, xb, yb, xc, yc, flat_col, (uint8_t)d1);
        emit_tri_z(xq1, yq1, xc, yc, xq2, yq2, flat_col, (uint8_t)d2);
    }
}

static void draw_course_geometry(const AgRenderScene *sc, const int16_t m[9]) {
    uint8_t nv = sc->num_verts;
    if (nv > 96u) nv = 96u;
    for (uint8_t i = 0u; i < nv; i++) {
        int16_t wx = (int16_t)sc->vxz[(uint8_t)(i * 2u + 0u)] * 64;
        int16_t wy = (int16_t)sc->vy[i] * 64;
        int16_t wz = (int16_t)sc->vxz[(uint8_t)(i * 2u + 1u)] * 64;
        xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z, wx, wy, wz, &CAM_VERTS[i]);
    }

    uint8_t serene = (sc->course_id != 0u);
    uint8_t fi = 0u;
    uint8_t tnf = 0u;
    uint8_t face_chunk[48]; /* 16 faces per SPI RAM read -> saves 288 B static SRAM! */
    uint8_t chunk_base = 0xFFu;
    for (uint8_t pat = 0u; pat < 5u; pat++) {
        tnf = (uint8_t)(tnf + sc->pat_faces[pat]);
        if (tnf > sc->num_faces) tnf = sc->num_faces;
        for (; fi < tnf; fi++) {
            uint8_t i0, i1, i2;
            if (sc->faces) {
                i0 = sc->faces[fi * 3u + 0u];
                i1 = sc->faces[fi * 3u + 1u];
                i2 = sc->faces[fi * 3u + 2u];
            } else {
                uint8_t cb = (uint8_t)(fi & 0xF0u);
                if (cb != chunk_base) {
                    uint8_t cnt = (uint8_t)(sc->num_faces - cb);
                    if (cnt > 16u) cnt = 16u;
                    spiram_read_block(SPIRAM_HOLE_BASE + (uint32_t)sc->faces_spi_off + (uint32_t)cb * 3u,
                                      face_chunk, (uint16_t)cnt * 3u);
                    chunk_base = cb;
                }
                uint8_t ofs = (uint8_t)((fi - chunk_base) * 3u);
                i0 = face_chunk[ofs + 0u];
                i1 = face_chunk[ofs + 1u];
                i2 = face_chunk[ofs + 2u];
            }
            if (i0 >= nv || i1 >= nv || i2 >= nv) continue;
            const CamVert *c0 = &CAM_VERTS[i0];
            const CamVert *c1 = &CAM_VERTS[i1];
            const CamVert *c2 = &CAM_VERTS[i2];
            if (c0->z < AG_ZNEAR && c1->z < AG_ZNEAR && c2->z < AG_ZNEAR) continue;

            /* World-space coordinates (in 1/64 units) for exact 3D normals + UVs */
            int16_t x0 = sc->vxz[(uint8_t)(i0 * 2u + 0u)], z0 = sc->vxz[(uint8_t)(i0 * 2u + 1u)], y0 = sc->vy[i0];
            int16_t x1 = sc->vxz[(uint8_t)(i1 * 2u + 0u)], z1 = sc->vxz[(uint8_t)(i1 * 2u + 1u)], y1 = sc->vy[i1];
            int16_t x2 = sc->vxz[(uint8_t)(i2 * 2u + 0u)], z2 = sc->vxz[(uint8_t)(i2 * 2u + 1u)], y2 = sc->vy[i2];

            int16_t e1x = (int16_t)(x1 - x0), e1y = (int16_t)(y1 - y0), e1z = (int16_t)(z1 - z0);
            int16_t e2x = (int16_t)(x2 - x0), e2y = (int16_t)(y2 - y0), e2z = (int16_t)(z2 - z0);
            int32_t nx = (int32_t)e1y * e2z - (int32_t)e1z * e2y;
            int32_t ny = (int32_t)e1z * e2x - (int32_t)e1x * e2z;
            int32_t nz = (int32_t)e1x * e2y - (int32_t)e1y * e2x;
            if (ny < 0) { nx = -nx; ny = -ny; nz = -nz; }
            int32_t anx = nx < 0 ? -nx : nx;
            int32_t any = ny;
            int32_t anz = nz < 0 ? -nz : nz;

            uint8_t is_floor = (any >= anx && any >= anz && any > 0) ? 1u : 0u;
            uint8_t is_slope = (!is_floor && any > 0 && (any * 3L >= anx && any * 3L >= anz)) ? 1u : 0u;

            uint8_t use_tex = 0u, slot = 0u, col = RGB332(1, 5, 0);
            int8_t  bias = 0;
            uint8_t u0 = 0, v0 = 0, u1 = 0, v1 = 0, u2 = 0, v2 = 0;

            if (pat == 0u) {
                /* Recessed golf cup interior — bias slightly closer to prevent Z-fighting */
                col = RGB332(0, 0, 0);
                bias = -2;
            } else if (is_floor) {
                /* World-space tiled UVs (locked to course geometry!)
                 * ArduGolf pattern semantics:
                 *   pat 4 (brightest) = main sunlit mowed fairway grass!
                 *   pat 3 (light)     = fairway green / upper terrace grass
                 *   pat 2 (medium)    = darker rough / fringe grass
                 *   pat 1 (dark)      = cedar rail top / border cap */
                u0 = (uint8_t)((uint8_t)x0 * 3u); v0 = (uint8_t)((uint8_t)z0 * 3u);
                u1 = (uint8_t)((uint8_t)x1 * 3u); v1 = (uint8_t)((uint8_t)z1 * 3u);
                u2 = (uint8_t)((uint8_t)x2 * 3u); v2 = (uint8_t)((uint8_t)z2 * 3u);
                use_tex = 1u;
                if (pat >= 3u)      slot = serene ? UCP_SLOT_TEX_GRASS_SERENE : UCP_SLOT_TEX_GRASS_CLASSIC;
                else if (pat == 2u) slot = UCP_SLOT_TEX_GRASS_DARK;
                else                slot = UCP_SLOT_TEX_WOOD_TOP;
            } else if (is_slope && pat >= 2u) {
                /* Sloped green ramp: directional sunlight makes every slope readable! */
                int32_t sun = nx * 2L + ny * 3L + nz;
                if (!serene) {
                    col = (sun > 0) ? RGB332(2, 7, 1) : RGB332(0, 5, 0);
                } else {
                    col = (sun > 0) ? RGB332(1, 6, 1) : RGB332(0, 4, 1);
                }
            } else {
                /* Upright walls / borders / obstacles: crisp 3D corner contrast */
                if (anx >= anz) {
                    /* East/West-facing sunlit wall: crisp architectural limestone/brick */
                    u0 = (uint8_t)((uint8_t)z0 * 4u); v0 = (uint8_t)((uint8_t)(-y0) * 4u);
                    u1 = (uint8_t)((uint8_t)z1 * 4u); v1 = (uint8_t)((uint8_t)(-y1) * 4u);
                    u2 = (uint8_t)((uint8_t)z2 * 4u); v2 = (uint8_t)((uint8_t)(-y2) * 4u);
                    if (pat >= 2u) {
                        use_tex = 1u;
                        slot = UCP_SLOT_TEX_BRICK_WALL;
                    } else {
                        col = serene ? RGB332(4, 3, 2) : RGB332(5, 3, 1);
                    }
                } else {
                    /* North/South-facing shaded wall: rich terracotta/cedar contrast */
                    if (pat >= 3u)      col = serene ? RGB332(5, 3, 2) : RGB332(5, 3, 1);
                    else if (pat == 2u) col = serene ? RGB332(3, 2, 2) : RGB332(4, 2, 1);
                    else                col = serene ? RGB332(2, 1, 2) : RGB332(3, 2, 1);
                }
            }

            emit_clipped_tri(c0, c1, c2, u0, v0, u1, v1, u2, v2, use_tex, slot, col, bias);
        }
    }
}

static void draw_flag_and_ball(const AgRenderScene *sc, const int16_t m[9]) {
    /* 1. Metallic Flagpole + Animated Waving Crimson Pennant */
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
        /* Crisp bright white/silver pole (2px wide at base) */
        emit_line(x0, y0, x1, y1, RGB332(7, 7, 3));
        emit_line((int16_t)(x0 + 1), y0, (int16_t)(x1 + 1), y1, RGB332(5, 5, 2));
        /* Golden finial cap */
        emit_circle(x1, y1, 1u, RGB332(7, 6, 0), 1u);
        if (fp.z >= AG_ZNEAR) {
            CamVert fm;
            xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z, sc->flag_x, (int16_t)(sc->flag_y + 256 * 3), sc->flag_z, &fm);
            if (fm.z >= AG_ZNEAR) {
                int16_t xm, ym, xp, yp;
                project_cam(&fm, &xm, &ym);
                project_cam(&fp, &xp, &yp);
                uint8_t fd = depth_from_z(ft.z);
                if (fd > 2u) fd = (uint8_t)(fd - 2u);
                emit_tri_z(x1, y1, xm, ym, xp, yp, RGB332(7, 1, 0), fd);
                emit_line(x1, y1, xp, yp, RGB332(7, 5, 1));
            }
        }
    }

    /* 2. Glowing Dotted Physics Shot Guide + Golden Bounce Diamonds */
    if (sc->guide_pts && sc->guide_count > 0u) {
        int16_t prev_x = 0, prev_y = 0;
        uint8_t prev_ok = 0u;
        for (uint8_t i = 0u; i < sc->guide_count; i++) {
            CamVert gp;
            xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z,
                     sc->guide_pts[i].x, (int16_t)(sc->guide_pts[i].y + 32), sc->guide_pts[i].z, &gp);
            if (gp.z < AG_ZNEAR) { prev_ok = 0u; continue; }
            int16_t gx, gy;
            project_cam(&gp, &gx, &gy);
            if (prev_ok) {
                /* Midpoint stepping dot for crisp glowing trajectory */
                int16_t mx = (int16_t)((prev_x + gx) >> 1);
                int16_t my = (int16_t)((prev_y + gy) >> 1);
                if (mx >= 2 && mx < (int16_t)(VIEW_W - 2) && my >= 2 && my < (int16_t)(VIEW_H - 2)) {
                    emit_circle(mx, (int16_t)(my + 1), 1u, RGB332(0, 2, 1), 1u);
                    emit_circle(mx, my, 1u, RGB332(4, 7, 3), 1u);
                }
            }
            prev_x = gx; prev_y = gy; prev_ok = 1u;
            if (gx < 2 || gx >= (int16_t)(VIEW_W - 2) || gy < 2 || gy >= (int16_t)(VIEW_H - 2)) continue;
            if (sc->guide_pts[i].flags & 1u) {
                /* Hollow golden rebound diamond! */
                emit_line(gx, (int16_t)(gy - 3), (int16_t)(gx + 3), gy, RGB332(7, 6, 0));
                emit_line((int16_t)(gx + 3), gy, gx, (int16_t)(gy + 3), RGB332(7, 4, 0));
                emit_line(gx, (int16_t)(gy + 3), (int16_t)(gx - 3), gy, RGB332(7, 4, 0));
                emit_line((int16_t)(gx - 3), gy, gx, (int16_t)(gy - 3), RGB332(7, 7, 1));
            } else if (i > 0u) {
                emit_circle(gx, (int16_t)(gy + 1), 1u, RGB332(0, 2, 1), 1u);
                emit_circle(gx, gy, 1u, RGB332(5, 7, 3), 1u);
            }
        }
    }

    /* 3. 3D Shaded Golf Ball + Translucent Drop Shadow */
    if (!sc->ball_in_hole) {
        CamVert bc, bs;
        xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z, sc->ball_x, sc->ball_y, sc->ball_z, &bc);
        if (bc.z >= AG_ZNEAR) {
            int16_t bx, by, brx, bry;
            project_cam(&bc, &bx, &by);
            CamVert be = bc;
            be.x = (int16_t)(be.x + 128);
            project_cam(&be, &brx, &bry);
            int16_t r = (int16_t)(brx - bx);
            if (r < 2) r = 2;
            if (r > 18) r = 18;

            /* Soft translucent ground drop-shadow right underneath the ball */
            xform_pt(m, sc->cam_x, sc->cam_y, sc->cam_z, sc->ball_x, (int16_t)(sc->ball_y - 110), sc->ball_z, &bs);
            if (bs.z >= AG_ZNEAR) {
                int16_t sx, sy;
                project_cam(&bs, &sx, &sy);
                emit_blend(COPROC_BLEND_ALPHA50);
                emit_circle((int16_t)(sx + 1), (int16_t)(sy + 1), (uint8_t)r, RGB332(0, 1, 0), 1u);
                emit_blend(COPROC_BLEND_REPLACE);
            }

            /* 3D shaded sphere: dark rim -> cool sky shadow -> pure white lit -> specular glint */
            emit_circle(bx, by, (uint8_t)(r + 1), RGB332(1, 2, 1), 1u);
            emit_circle(bx, by, (uint8_t)r, RGB332(5, 6, 3), 1u);
            if (r >= 3) {
                emit_circle((int16_t)(bx - 1), (int16_t)(by - 1), (uint8_t)(r - 1), RGB332(7, 7, 3), 1u);
            } else {
                emit_circle(bx, by, (uint8_t)(r - 1), RGB332(7, 7, 3), 1u);
            }
            if (r >= 5) {
                emit_circle((int16_t)(bx - (r >> 1)), (int16_t)(by - (r >> 1)), 1u, RGB332(7, 7, 3), 1u);
            }
        }
    }

    /* 4. Celebratory Sunk-Putt Confetti Burst! */
    if (sc->hole_celebrate > 0u && fb.z >= AG_ZNEAR) {
        int16_t cx, cy;
        project_cam(&fb, &cx, &cy);
        uint8_t t = sc->hole_celebrate;
        static const uint8_t pcols[4] = {
            RGB332(7, 7, 1), RGB332(7, 2, 1), RGB332(2, 7, 3), RGB332(7, 7, 3)
        };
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

uint8_t ag_render3d_frame(const AgRenderScene *sc, uint32_t dst_fb_base, uint8_t force_full) {
    if (!g_coproc_info.ready) return 0u;

    int16_t m[9];
    rotation16(m, sc->yaw, sc->pitch);

    ag_coproc_draw_begin();
    draw_backdrop(sc);
    draw_course_geometry(sc, m);
    draw_flag_and_ball(sc, m);
    if (!ag_coproc_draw_flush()) return 0u;

    return ag_coproc_stream_ccc(dst_fb_base, VIEW_ROW_START, 0u, VIEW_ROW_COUNT, force_full);
}
