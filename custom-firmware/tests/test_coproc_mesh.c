/* Flat triangles against a per-pixel reference, and the 3D mesh op (0x26). */
#include "uzenet_coproc.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); exit(1); } } while (0)

typedef struct { coproc_ctx_t ctx; uint8_t op, data[4096]; int deny; uint32_t arena[4096]; } rig_t;
static rig_t A, B;
static uint64_t rng = 0x9E3779B97F4A7C15ull;

static int rnd(int lo, int hi) {
    rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17;
    return lo + (int)((uint32_t)(rng >> 16) % (uint32_t)(hi - lo + 1));
}
static void *rig_alloc(void *u, size_t n) { return ((rig_t *)u)->deny ? NULL : malloc(n); }
static void rig_free(void *u, void *p) { (void)u; free(p); }
static void rig_send(void *u, uint8_t op, uint8_t seq, const void *d, uint16_t len) {
    rig_t *r = (rig_t *)u;
    (void)seq;
    r->op = op;
    if (len && d) memcpy(r->data, d, len > sizeof(r->data) ? sizeof(r->data) : len);
}
static void rig_init(rig_t *r) {
    coproc_platform_t p;
    memset(&p, 0, sizeof(p));
    p.user = r; p.alloc_fn = rig_alloc; p.free_fn = rig_free;
    coproc_ctx_init(&r->ctx, &p, (uint8_t *)r->arena, sizeof(r->arena));
}
static void send_cmd(rig_t *r, uint8_t op, const void *d, size_t n) {
    coproc_hdr_t h;
    memset(&h, 0, sizeof(h));
    h.opcode = op; h.length = (uint16_t)n;
    coproc_handle_packet(&r->ctx, &h, (const uint8_t *)d, rig_send);
}
static void draw(rig_t *r, const void *d, size_t n) {
    send_cmd(r, COPROC_CMD_FB_DRAW, d, n);
    CHECK(r->op == COPROC_RSP_ACK);
}
static void screen(rig_t *r, int w, int h, uint8_t fmt, uint8_t flags) {
    coproc_cmd_fb_config_t c;
    memset(&c, 0, sizeof(c));
    c.width = (uint16_t)w; c.height = (uint16_t)h; c.out_fmt = fmt; c.flags = flags;
    send_cmd(r, COPROC_CMD_FB_CONFIG, &c, sizeof(c));
    CHECK(r->op == COPROC_RSP_ACK);
    uint8_t clr[2] = { COPROC_FB_OP_CLEAR, 0 };
    draw(r, clr, 2);
}
static void slot(rig_t *r, uint8_t id, uint8_t type, const void *d, size_t total) {
    for (size_t off = 0; off < total;) {
        uint8_t b[sizeof(coproc_cmd_arena_load_t) + 1024];
        size_t n = total - off > 1024u ? 1024u : total - off;
        coproc_cmd_arena_load_t h = { id, type, (uint16_t)off, (uint16_t)total };
        memcpy(b, &h, sizeof(h)); memcpy(b + sizeof(h), (const uint8_t *)d + off, n);
        send_cmd(r, COPROC_CMD_ARENA_LOAD, b, sizeof(h) + n);
        CHECK(r->op == COPROC_RSP_ACK);
        off += n;
    }
}
static uint8_t px(rig_t *r, int x, int y) { return r->ctx.fb_pixels[y * r->ctx.fb_w + x]; }
static void same(void) {
    CHECK(A.ctx.fb_bytes == B.ctx.fb_bytes);
    CHECK(!memcmp(A.ctx.fb_pixels, B.ctx.fb_pixels, A.ctx.fb_bytes));
    CHECK(!memcmp(A.ctx.fb_dirty_rows, B.ctx.fb_dirty_rows, sizeof(A.ctx.fb_dirty_rows)));
    if (A.ctx.fb_zbuf) CHECK(!memcmp(A.ctx.fb_zbuf, B.ctx.fb_zbuf, A.ctx.fb_bytes));
}

/* One pixel through the ordinary clip/blend path. */
static void dot(rig_t *r, int x, int y, uint8_t c) {
    coproc_fb_op_line_t l;
    memset(&l, 0, sizeof(l));
    l.op = COPROC_FB_OP_LINE; l.color = c;
    l.x0 = l.x1 = (int16_t)x; l.y0 = l.y1 = (int16_t)y;
    draw(r, &l, sizeof(l));
}
/* Every pixel whose centre is inside; a centre exactly on an edge belongs to the pixel
 * run on its right. Tested one at a time. */
static void reference(rig_t *r, const int16_t *v, uint8_t c, int depth) {
    int32_t area = (v[2] - v[0]) * (v[5] - v[1]) - (v[3] - v[1]) * (v[4] - v[0]);
    if (!area) return;
    for (int y = r->ctx.clip_y0; y < r->ctx.clip_y1; y++) for (int x = r->ctx.clip_x0; x < r->ctx.clip_x1; x++) {
        int in = 1;
        for (int e = 0; e < 3; e++) {
            const int16_t *p = v + 2 * e, *q = v + 2 * ((e + 1) % 3);
            int32_t dy = q[1] - p[1];
            int32_t s = (q[0] - p[0]) * (2 * (y - p[1]) + 1) - dy * (2 * (x - p[0]) + 1);
            if (area < 0) { s = -s; dy = -dy; }
            if (s < 0 || (s == 0 && dy > 0)) in = 0;
        }
        if (!in) continue;
        if (depth >= 0) {
            uint8_t *z = &r->ctx.fb_zbuf[y * r->ctx.fb_w + x];
            if (depth >= *z) continue;
            *z = (uint8_t)depth;
        }
        dot(r, x, y, c);
    }
}
static int test_triangles(void) {
    static const uint8_t fmt[4] = { COPROC_FMT_8BPP, COPROC_FMT_2BPP, COPROC_FMT_4BPP, COPROC_FMT_8BPP };
    static const uint8_t flg[4] = { 0, COPROC_FB_FLAG_PACKED_2BPP, COPROC_FB_FLAG_PACKED_4BPP, COPROC_FB_FLAG_ZBUFFER };
    int n = 0;
    for (int m = 0; m < 4; m++) for (int round = 0; round < 12; round++) {
        int w = rnd(5, 40), h = rnd(5, 30);
        screen(&A, w, h, fmt[m], flg[m]);
        screen(&B, w, h, fmt[m], flg[m]);
        for (int i = 0; i < 40; i++, n++) {
            if (i % 8 == 7) {
                coproc_fb_op_clip_t k;
                memset(&k, 0, sizeof(k));
                k.op = COPROC_FB_OP_CLIP; k.x = (int16_t)rnd(-5, w); k.y = (int16_t)rnd(-5, h);
                k.w = (uint16_t)rnd(0, w); k.h = (uint16_t)rnd(0, h);
                draw(&A, &k, sizeof(k)); draw(&B, &k, sizeof(k));
                coproc_fb_op_blend_state_t b = { COPROC_FB_OP_BLEND_STATE, (uint8_t)rnd(0, 9), 0, (uint8_t)rnd(0, 255) };
                draw(&A, &b, sizeof(b)); draw(&B, &b, sizeof(b));
            }
            int16_t v[6];
            int s = i % 5 == 0 ? 3000 : 25;
            for (int k = 0; k < 6; k++) v[k] = (int16_t)rnd(-s, s + 25);
            if (i % 4 == 1) v[3] = v[1];
            if (i % 4 == 2) v[5] = v[3];
            uint8_t c = (uint8_t)rnd(0, 255), z = (uint8_t)rnd(0, 255);
            if (m == 3 && (i & 1)) {
                coproc_fb_op_tri_z_t t = { COPROC_FB_OP_TRI_Z, c, z, 0, v[0], v[1], v[2], v[3], v[4], v[5] };
                draw(&A, &t, sizeof(t));
                reference(&B, v, c, z);
            } else {
                coproc_fb_op_tri_t t;
                memset(&t, 0, sizeof(t));
                t.op = COPROC_FB_OP_TRI_FLAT; t.color = c;
                t.x0 = v[0]; t.y0 = v[1]; t.x1 = v[2]; t.y1 = v[3]; t.x2 = v[4]; t.y2 = v[5];
                draw(&A, &t, sizeof(t));
                reference(&B, v, c, -1);
            }
            same();
        }
    }
    return n;
}

static coproc_fb_op_mesh_t mesh(uint8_t flags) {
    coproc_fb_op_mesh_t m;
    memset(&m, 0, sizeof(m));
    m.op = COPROC_FB_OP_MESH; m.vert_slot = 0; m.prim_slot = 1; m.norm_slot = 0xFFu;
    m.flags = flags; m.focal = 60; m.half_w = 40; m.half_h = 30; m.near_z = 10;
    return m;
}

/* Unlit and unsorted must match an independent reference projection + TRI_FLAT. */
static void ref_rot90(int32_t *a, int32_t *b, uint16_t ang) {
    int32_t x = *a, y = *b;
    if (ang == 0x4000u) { *a = -y; *b = x; }
    else if (ang == 0x8000u) { *a = -x; *b = -y; }
    else if (ang == 0xC000u) { *a = y; *b = -x; }
}
static int test_against_xform(void) {
    int shown = 0;
    for (int round = 0; round < 60; round++) {
        coproc_vert3d_t v[40];
        coproc_prim3d_t p[40];
        for (int i = 0; i < 40; i++) {
            v[i].x = (int16_t)rnd(-90, 90); v[i].y = (int16_t)rnd(-90, 90); v[i].z = (int16_t)rnd(-90, 90);
            v[i].reserved = 0;
            p[i].v0 = (uint16_t)rnd(0, 41); /* 40 and 41 do not exist: skipped */
            p[i].v1 = (uint16_t)rnd(0, 39); p[i].v2 = (uint16_t)rnd(0, 39);
            p[i].color = (uint8_t)rnd(1, 255); p[i].flags = 0;
        }
        for (rig_t *r = &A; r; r = (r == &A) ? &B : NULL) {
            send_cmd(r, COPROC_CMD_ARENA_RESET, NULL, 0);
            slot(r, 0, COPROC_BUF_VERTS_3D, v, sizeof(v));
            slot(r, 1, COPROC_BUF_PRIMS_3D, p, sizeof(p));
            screen(r, 80, 60, COPROC_FMT_8BPP, 0);
        }
        coproc_fb_op_mesh_t m = mesh((uint8_t)(COPROC_MESH_FLAG_NO_SORT | (round & 1)));
        /* Quarter turns are exact, so both roundings agree. */
        m.cam_yaw = (uint16_t)(rnd(0, 3) * 0x4000); m.cam_pitch = (uint16_t)(rnd(0, 3) * 0x4000);
        m.cam_x = (int16_t)rnd(-60, 60); m.cam_y = (int16_t)rnd(-60, 60); m.cam_z = (int16_t)rnd(-200, 60);
        m.prim_count = (uint16_t)rnd(0, 45);
        draw(&A, &m, sizeof(m));
        int np = m.prim_count && m.prim_count < 40 ? m.prim_count : 40;
        int32_t nz = m.near_z > 0 ? m.near_z : 1;
        for (int i = 0; i < np; i++) {
            if (p[i].v0 >= 40u || p[i].v1 >= 40u || p[i].v2 >= 40u) continue;
            int32_t tv[3][3], cl[4][3];
            uint16_t idx[3] = { p[i].v0, p[i].v1, p[i].v2 };
            for (int k = 0; k < 3; k++) {
                tv[k][0] = (int32_t)v[idx[k]].x - m.cam_x;
                tv[k][1] = (int32_t)v[idx[k]].y - m.cam_y;
                tv[k][2] = (int32_t)v[idx[k]].z - m.cam_z;
                ref_rot90(&tv[k][0], &tv[k][2], m.cam_yaw);
                ref_rot90(&tv[k][1], &tv[k][2], m.cam_pitch);
            }
            int nc = 0;
            for (int k = 0; k < 3; k++) {
                const int32_t *a = tv[k], *b = tv[(k + 1) % 3];
                int ina = a[2] >= nz, inb = b[2] >= nz;
                if (ina && nc < 4) { memcpy(cl[nc++], a, sizeof(cl[0])); }
                if (ina != inb && nc < 4) {
                    int64_t num = (int64_t)(nz - a[2]), den = (int64_t)(b[2] - a[2]);
                    cl[nc][0] = a[0] + (int32_t)((int64_t)(b[0] - a[0]) * num / den);
                    cl[nc][1] = a[1] + (int32_t)((int64_t)(b[1] - a[1]) * num / den);
                    cl[nc][2] = nz;
                    nc++;
                }
            }
            for (int j = 0; j < (nc == 4 ? 2 : nc == 3 ? 1 : 0); j++) {
                const int32_t *q[3] = { cl[0], cl[1 + j], cl[2 + j] };
                int16_t sp[6];
                for (int k = 0; k < 3; k++) {
                    int32_t sx = (q[k][0] * m.focal) / q[k][2];
                    int32_t sy = (q[k][1] * m.focal) / q[k][2];
                    sx = sx < -8000 ? -8000 : sx > 8000 ? 8000 : sx;
                    sy = sy < -8000 ? -8000 : sy > 8000 ? 8000 : sy;
                    sp[2 * k] = (int16_t)(m.half_w + sx);
                    sp[2 * k + 1] = (int16_t)(m.half_h - sy);
                }
                if ((round & 1) && (int32_t)(sp[2] - sp[0]) * (sp[5] - sp[1]) - (int32_t)(sp[3] - sp[1]) * (sp[4] - sp[0]) <= 0)
                    continue;
                coproc_fb_op_tri_t t;
                memset(&t, 0, sizeof(t));
                t.op = COPROC_FB_OP_TRI_FLAT; t.color = p[i].color;
                t.x0 = sp[0]; t.y0 = sp[1]; t.x1 = sp[2]; t.y1 = sp[3]; t.x2 = sp[4]; t.y2 = sp[5];
                draw(&B, &t, sizeof(t));
                shown++;
            }
        }
        same();
    }
    CHECK(shown > 500);
    return shown;
}

static void test_mesh_features(void) {
    /* Two overlapping triangles facing the camera, nearest listed first. */
    coproc_vert3d_t v[6] = { { -20, -20, 0, 0 }, { 0, 20, 0, 0 }, { 20, -20, 0, 0 },
                             { -20, -20, 40, 0 }, { 0, 20, 40, 0 }, { 20, -20, 40, 0 } };
    coproc_prim3d_t p[2] = { { 0, 1, 2, 0x10, 0 }, { 3, 4, 5, 0x20, 0 } };
    int8_t nrm[6] = { 0, 0, -127, 0, 0, -127 };
    static uint8_t bank[1024];
    for (int i = 0; i < 1024; i++) bank[i] = (uint8_t)(0xC0 + (i >> 8));
    send_cmd(&A, COPROC_CMD_ARENA_RESET, NULL, 0);
    slot(&A, 0, COPROC_BUF_VERTS_3D, v, sizeof(v));
    slot(&A, 1, COPROC_BUF_PRIMS_3D, p, sizeof(p));
    slot(&A, 2, COPROC_BUF_RAW, nrm, sizeof(nrm));
    slot(&A, 3, COPROC_BUF_RAW, bank, sizeof(bank));
    screen(&A, 80, 60, COPROC_FMT_8BPP, 0);
    uint8_t clr[2] = { COPROC_FB_OP_CLEAR, 0 };

    coproc_fb_op_mesh_t m = mesh(COPROC_MESH_FLAG_CULL);
    m.z = 100;
    draw(&A, &m, sizeof(m));
    CHECK(px(&A, 40, 30) == 0x10);                    /* sorted: nearest wins */
    m.flags |= COPROC_MESH_FLAG_NO_SORT;
    draw(&A, &m, sizeof(m));
    CHECK(px(&A, 40, 30) == 0x20);                    /* list order: last wins */
    m.flags = COPROC_MESH_FLAG_CULL;
    draw(&A, clr, 2);
    m.yaw = 0x8000u;
    draw(&A, &m, sizeof(m));
    CHECK(px(&A, 40, 30) == 0);                       /* turned round: culled */
    m.yaw = 0;
    m.prim_first = 1;
    draw(&A, &m, sizeof(m));
    CHECK(px(&A, 40, 30) == 0x20);                    /* prim_first skips the near one */
    m.prim_first = 0; m.prim_count = 1;

    draw(&A, clr, 2);
    draw(&A, &m, sizeof(m));                          /* corners at columns 28 and 52, row 42 */
    CHECK(px(&A, 30, 41) == 0x10 && px(&A, 49, 41) == 0x10);
    m.aspect = 32;                                    /* pixels twice as wide: 34 and 46 */
    draw(&A, clr, 2);
    draw(&A, &m, sizeof(m));
    CHECK(px(&A, 33, 41) == 0 && px(&A, 35, 41) == 0x10);
    CHECK(px(&A, 44, 41) == 0x10 && px(&A, 46, 41) == 0);
    m.aspect = 0;

    m.norm_slot = 2; m.shades = 8; m.lz = -127;       /* lit from the camera side */
    draw(&A, &m, sizeof(m));
    CHECK(px(&A, 40, 30) == 0x17);
    m.lz = 127;                                       /* lit from behind */
    draw(&A, &m, sizeof(m));
    CHECK(px(&A, 40, 30) == 0x10);
    m.lz = -90; m.ly = 90;                            /* 45 degrees: about 0.7 */
    draw(&A, &m, sizeof(m));
    CHECK(px(&A, 40, 30) == 0x15);
    /* The light stays put when the model rolls or the camera turns. */
    m.roll = 0x4000u;
    draw(&A, &m, sizeof(m));
    CHECK(px(&A, 40, 30) == 0x15);
    m.roll = 0; m.ly = 0; m.lz = -127;
    /* Camera looking along +x at the model turned to face it: light is in world space. */
    m.x = 100; m.z = 0; m.lz = 0; m.yaw = 0xC000u; m.cam_yaw = 0x4000u;
    for (int q = 0; q < 2; q++) {
        m.lx = q ? 127 : -127;
        draw(&A, clr, 2);
        draw(&A, &m, sizeof(m));
        CHECK(px(&A, 40, 30) == (q ? 0x10 : 0x17));
    }

    m = mesh(COPROC_MESH_FLAG_CULL);
    m.z = 100; m.norm_slot = 2; m.shades = 4; m.lz = -127; m.prim_count = 1;
    coproc_fb_op_light_table_t lt;
    memset(&lt, 0, sizeof(lt));
    lt.op = COPROC_FB_OP_LIGHT_TABLE; lt.slot = 3; lt.count = 4;
    draw(&A, &lt, sizeof(lt));
    draw(&A, &m, sizeof(m));
    CHECK(px(&A, 40, 30) == 0xC3);                    /* brightest bank */

    /* Failures are reported and leave the picture and context usable. */
    m.vert_slot = 9;
    send_cmd(&A, COPROC_CMD_FB_DRAW, &m, sizeof(m));
    CHECK(A.op == COPROC_RSP_ERROR && A.data[0] == COPROC_ERR_BAD_SLOT);
    m.vert_slot = 0; m.norm_slot = 9;
    send_cmd(&A, COPROC_CMD_FB_DRAW, &m, sizeof(m));
    CHECK(A.op == COPROC_RSP_ERROR && A.data[0] == COPROC_ERR_BAD_SLOT);
    m.norm_slot = 0xFFu; A.deny = 1;
    send_cmd(&A, COPROC_CMD_FB_DRAW, &m, sizeof(m));
    CHECK(A.op == COPROC_RSP_ERROR && A.data[0] == COPROC_ERR_ARENA_OOM);
    A.deny = 0;
    send_cmd(&A, COPROC_CMD_FB_DRAW, &m, sizeof(m) - 1u);
    CHECK(A.op == COPROC_RSP_ERROR);
    draw(&A, &m, sizeof(m));
    CHECK(px(&A, 40, 30) == 0x10);
}

/* A quad must fill exactly what triangles 0-1-2 and 0-2-3 with its colour and normal fill. */
static int test_quads(void) {
    static const uint8_t fmt[3] = { COPROC_FMT_8BPP, COPROC_FMT_2BPP, COPROC_FMT_4BPP };
    static const uint8_t flg[3] = { 0, COPROC_FB_FLAG_PACKED_2BPP, COPROC_FB_FLAG_PACKED_4BPP };
    enum { NQ = 30, NV = 1200 };
    static coproc_vert3d_t v[NV];
    int drawn = 0;
    for (int round = 0; round < 600; round++) {
        coproc_prim3d_t q[NQ], t[2 * NQ];
        int8_t nq[NQ][3], nt[2 * NQ][3];
        int size = round % 3 == 0 ? 12 : 90;
        memset(v, 0, sizeof(v));
        for (int i = 0; i < NQ; i++) {
            int k[4], base = rnd(0, NV / 4 - 1) * 4;    /* numbers above 255 too */
            int16_t p[4][3];
            for (int c = 0; c < 4; c++) for (int a = 0; a < 3; a++) p[c][a] = (int16_t)rnd(-size, size);
            if (i % 3) for (int a = 0; a < 3; a++) {    /* flat: any convex a + s*u + t*w */
                int u = p[1][a] - p[0][a], w = p[3][a] - p[0][a];
                p[2][a] = (int16_t)(p[0][a] + u + (i % 3 == 1 ? w : w / 2));
            }
            if (i % 7 == 0) memcpy(p[rnd(1, 3)], p[0], sizeof(p[0]));   /* two corners meet */
            for (int c = 0; c < 4; c++) {
                k[c] = base + c;
                v[k[c]].x = p[c][0]; v[k[c]].y = p[c][1]; v[k[c]].z = p[c][2];
            }
            if (i % 11 == 0) k[rnd(0, 3)] = NV + rnd(0, 9);             /* does not exist */
            uint8_t col = (uint8_t)rnd(1, 255);
            coproc_prim3d_t r = { COPROC_QUAD3D(k[0], k[1], k[2], k[3], col) };
            q[i] = r;
            int gone = i % 11 == 0;     /* then the whole quad goes, not half of it */
            for (int h = 0; h < 2; h++) {
                coproc_prim3d_t w = { (uint16_t)(gone ? NV : k[0]), (uint16_t)k[1 + h], (uint16_t)k[2 + h], col, 0 };
                t[2 * i + h] = w;
            }
            for (int a = 0; a < 3; a++) nq[i][a] = nt[2 * i][a] = nt[2 * i + 1][a] = (int8_t)rnd(-73, 73);
        }
        coproc_fb_op_mesh_t m = mesh((uint8_t)(COPROC_MESH_FLAG_NO_SORT | (round & 1)));
        m.yaw = (uint16_t)rnd(0, 65535); m.pitch = (uint16_t)rnd(0, 65535); m.roll = (uint16_t)rnd(0, 65535);
        m.z = (int16_t)rnd(size / 2, 3 * size + 20);    /* near ones cross the near plane */
        m.aspect = (uint8_t)(round & 2 ? 30 : 0);
        m.norm_slot = 2; m.shades = 7; m.lx = -60; m.ly = 80; m.lz = -70;
        coproc_fb_op_clip_t k;
        memset(&k, 0, sizeof(k));
        k.op = COPROC_FB_OP_CLIP; k.x = (int16_t)rnd(-5, 30); k.y = (int16_t)rnd(-5, 30); k.w = 60; k.h = 40;
        coproc_fb_op_blend_state_t b = { COPROC_FB_OP_BLEND_STATE, (uint8_t)rnd(0, 9), 0, (uint8_t)rnd(0, 255) };
        for (rig_t *r = &A; r; r = (r == &A) ? &B : NULL) {
            send_cmd(r, COPROC_CMD_ARENA_RESET, NULL, 0);
            slot(r, 0, COPROC_BUF_VERTS_3D, v, sizeof(v));
            slot(r, 1, COPROC_BUF_PRIMS_3D, r == &A ? q : t, r == &A ? sizeof(q) : sizeof(t));
            slot(r, 2, COPROC_BUF_RAW, r == &A ? (void *)nq : (void *)nt, r == &A ? sizeof(nq) : sizeof(nt));
            screen(r, 80, 60, fmt[round % 3], flg[round % 3]);
            if (round & 4) draw(r, &k, sizeof(k));
            if (round & 8) draw(r, &b, sizeof(b));
        }
        for (int i = 0; i < NQ; i++) {                  /* one at a time: overdraw hides mistakes */
            uint8_t clr[2] = { COPROC_FB_OP_CLEAR, 0 };
            draw(&A, clr, 2); draw(&B, clr, 2);
            m.prim_first = (uint16_t)i; m.prim_count = 1; draw(&A, &m, sizeof(m));
            m.prim_first = (uint16_t)(2 * i); m.prim_count = 2; draw(&B, &m, sizeof(m));
            same();
            for (uint32_t z = 0; z < A.ctx.fb_bytes; z++) if (A.ctx.fb_pixels[z]) { drawn++; break; }
        }
        m.prim_first = m.prim_count = 0;
        draw(&A, &m, sizeof(m)); draw(&B, &m, sizeof(m));
        same();
    }
    CHECK(drawn > 6000);
    return drawn;
}

/* Quads and triangles sort together by mean depth. */
static void test_mixed_sort(void) {
    coproc_vert3d_t v[7] = { { -20, -20, 40, 0 }, { -20, 20, 40, 0 }, { 20, 20, 40, 0 }, { 20, -20, 40, 0 },
                             { -20, -20, 0, 0 }, { 0, 20, 0, 0 }, { 20, -20, 0, 0 } };
    coproc_prim3d_t p[2] = { { 4, 5, 6, 0x10, 0 }, { COPROC_QUAD3D(0, 1, 2, 3, 0x20) } };
    for (int near_quad = 0; near_quad < 2; near_quad++) for (int order = 0; order < 2; order++) {
        for (int i = 0; i < 4; i++) v[i].z = near_quad ? -40 : 40;
        coproc_prim3d_t o[2] = { p[order], p[!order] };
        send_cmd(&A, COPROC_CMD_ARENA_RESET, NULL, 0);
        slot(&A, 0, COPROC_BUF_VERTS_3D, v, sizeof(v));
        slot(&A, 1, COPROC_BUF_PRIMS_3D, o, sizeof(o));
        screen(&A, 80, 60, COPROC_FMT_8BPP, 0);
        coproc_fb_op_mesh_t m = mesh(COPROC_MESH_FLAG_CULL);
        m.z = 100;
        draw(&A, &m, sizeof(m));
        CHECK(px(&A, 40, 30) == (near_quad ? 0x20 : 0x10));
        CHECK(px(&A, 32, 22) == 0x20);                  /* a corner only the quad covers */
        m.yaw = 0x8000u;
        uint8_t clr[2] = { COPROC_FB_OP_CLEAR, 0 };
        draw(&A, clr, 2);
        draw(&A, &m, sizeof(m));
        CHECK(px(&A, 40, 30) == 0 && px(&A, 32, 22) == 0);  /* turned round: both culled */
    }
}

/* Arbitrary fields must never write outside the picture (run under ASan too). */
static void test_mesh_fuzz(void) {
    uint8_t junk[40 * 8 + 16 * 8 + 40 * 3];             /* 40 faces of either kind, 16 vertices */
    for (size_t k = 0; k < sizeof(junk); k++) junk[k] = (uint8_t)rnd(0, 255);
    for (int k = 0; k < 40 * 8; k++) if ((k & 7) < 6) junk[k] = (uint8_t)(k & 1 ? rnd(0, 1) << 4 : rnd(0, 16));
    send_cmd(&A, COPROC_CMD_ARENA_RESET, NULL, 0);
    slot(&A, 1, COPROC_BUF_PRIMS_3D, junk, 40 * 8);
    slot(&A, 0, COPROC_BUF_VERTS_3D, junk + 40 * 8, 16 * 8);
    slot(&A, 2, COPROC_BUF_RAW, junk + 56 * 8, 40 * 3);
    screen(&A, 80, 60, COPROC_FMT_8BPP, 0);
    for (int i = 0; i < 3000; i++) {
        coproc_fb_op_mesh_t m;
        uint8_t *b = (uint8_t *)&m;
        for (size_t k = 0; k < sizeof(m); k++) b[k] = (uint8_t)rnd(0, 255);
        m.op = COPROC_FB_OP_MESH; m.vert_slot = 0; m.prim_slot = 1; m.norm_slot = i & 1 ? 2 : 0xFFu;
        m.prim_first &= 7u;
        draw(&A, &m, sizeof(m));
    }
}

int main(void) {
    CHECK(sizeof(coproc_fb_op_mesh_t) == 44u && sizeof(coproc_prim3d_t) == 8u);
    rig_init(&A); rig_init(&B);
    int t = test_triangles(), x = test_against_xform();
    test_mesh_features();
    int q = test_quads();
    test_mixed_sort();
    test_mesh_fuzz();
    coproc_ctx_free(&A.ctx); coproc_ctx_free(&B.ctx);
    printf("PASS: flat/Z triangles match per-pixel reference (%d), mesh op matches reference projection (%d), "
           "quads match triangle pairs (%d), sort, cull, light, clip, errors, fuzz\n", t, x, q);
    return 0;
}
