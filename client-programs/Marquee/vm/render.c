/* Marquee renderer. See render.h. Builds with vmcc and with a host compiler.
 *
 * Coordinates: world units in integers (Q16.16 for positions), y north.
 * Camera space: z forward, x to the right. Screen: x right, y down, the
 * horizon at row HZ. A wall column for screen x is found by intersecting the
 * ray through the column centre with the wall, so there is one divide per
 * column and no 1/z interpolation.
 *
 * Sectors are drawn front to back from the camera's sector. ytop/ybot hold
 * the still-open rows of each column; a portal narrows them and queues the
 * sector behind it with the columns it covers. Floors and ceilings are
 * recorded per column and turned into horizontal spans once per sector.
 *
 * Mirrors: the first mirror wall the main pass reaches is not drawn; its
 * visible rows are kept. After the main pass the camera is reflected across
 * the mirror line (position, forward and right vectors) and the mirror's
 * sector is drawn again inside those rows only, with the mirror wall itself
 * skipped. A reflection reverses the winding, so the mirror pass swaps wall
 * endpoints and flips sprites. Mirrors seen inside a mirror are drawn as a
 * plain texture.
 *
 * Players are drawn last, far to near, clipped by COL_CLIP to the rows that
 * were open when their sector was entered.
 */
#include "vmcc.h"
#include "map.h"
#include "render.h"
#include "assets.h"

#define W        VIEW_W
#define H        VIEW_H
#define HZ       (VIEW_H / 2)
#define FOC      64                  /* focal length in pixels: a 90 degree view */
#define EYE      40                  /* eye height above the floor */
#define NEARZ    (2 * FIX_ONE)
#define MAXDIST  (4096 * FIX_ONE)
#define MAXRATIO (16 * FIX_ONE)      /* |x/z| beyond this is far off screen */
#define WADE     16                  /* water depth that hides legs */
#define OBSZ     2048                /* = COPROC_MAX_PAYLOAD */
#define MAXQ     48
#define POOL     1536

/* COPROC_FB_OP_* and COPROC_RASTER_* from uzenet_coproc.h */
#define OP_CLEAR          0x01
#define OP_BLEND_STATE    0x0B
#define OP_CLIP           0x0D
#define OP_BILLBOARD_Z    0x12
#define OP_COL_CLIP       0x16
#define OP_TEX_COLUMNS    0x17
#define OP_TEX_SPANS      0x18
#define OP_LIGHT_TABLE    0x19
#define RF_TRANSPARENT    1          /* COPROC_RASTER_*, for columns and spans */
#define RF_FLIP_X         2
#define RF_COLCLIP        4
#define RF_LIGHT          8
#define BB_KEY            0x01       /* COPROC_BB_FLAG_*, for billboards */
#define BB_FLIP_X         0x02
#define BB_COLCLIP        0x20
#define BB_LIGHT          0x40
#define COLCLIP_OPEN      0
#define COLCLIP_SET       1

struct game_in gin;
struct render_stats rstats;
int clear_color;

extern const int sintab[257];

/* coproc_tex_column_t and coproc_tex_span_t */
struct tcol {
    short x, y0, y1;
    unsigned short col;
    int v0, dv;
    unsigned char light, r0, r1, r2;
};

struct tspan {
    short y, x0, x1;
    unsigned char light, r;
    int u0, v0, du, dv;
};

struct cam {
    int x, y;                        /* Q16 */
    int eye;                         /* world units */
    int ang;
    int fx, fy, rx, ry;              /* forward and right, Q16 */
    int flip;                        /* 1 in a mirror: right = -(forward turned right) */
};

static struct cam cam;
static int pass;                     /* 0 main view, 1 mirror */
static int tick;                     /* frames rendered: drives cloud drift and water */

/* ---- op buffer ---------------------------------------------------------- */

static unsigned char ob[OBSZ];
static int olen;
static int ohead = -1;               /* offset of the open batch header, or -1 */
static int okind, oslot, oflags, olg, ocount;
static int wallbatch;                /* 1 while the open batch is wall columns */

static void close_batch(void)
{
    int at;
    if (ohead < 0)
        return;
    at = ohead + (okind == OP_TEX_SPANS ? 6 : 4);
    ob[at] = ocount & 255;
    ob[at + 1] = ocount >> 8;
    ohead = -1;
    wallbatch = 0;
}

static void flush(void)
{
    int e;
    close_batch();
    if (olen) {
        e = __fb_draw(ob, olen);
        if (e)
            rstats.err = e;
        rstats.flushes++;
    }
    olen = 0;
}

/* Appends one record of a batched op (TEX_COLUMNS or TEX_SPANS), opening a
 * new batch when the op parameters change. For TEX_SPANS lg is
 * log2_w | log2_h << 4. Records stay 4-byte aligned. */
static unsigned char *rec(int kind, int slot, int flags, int lg, int size)
{
    unsigned char *p;
    if (ohead >= 0 && (okind != kind || oslot != slot || oflags != flags || olg != lg))
        close_batch();
    if (olen + size + (ohead < 0 ? 8 : 0) > OBSZ)
        flush();
    if (ohead < 0) {
        p = ob + olen;
        p[0] = kind;
        p[1] = slot;
        p[2] = flags;
        if (kind == OP_TEX_SPANS) {
            p[3] = lg & 15;
            p[4] = lg >> 4;
            p[5] = 0;
        } else {
            p[3] = lg;
            p[6] = 0;
            p[7] = 0;
        }
        ohead = olen;
        okind = kind;
        oslot = slot;
        oflags = flags;
        olg = lg;
        ocount = 0;
        olen += 8;
        wallbatch = kind == OP_TEX_COLUMNS && slot == SLOT_WALLS && flags == RF_LIGHT;
    }
    p = ob + olen;
    olen += size;
    ocount++;
    return p;
}

/* Room for a single op of size bytes (a multiple of 4). */
static unsigned char *raw(int size)
{
    unsigned char *p;
    close_batch();
    if (olen + size > OBSZ)
        flush();
    p = ob + olen;
    olen += size;
    return p;
}

static void put16(unsigned char *p, int v)
{
    p[0] = v & 255;
    p[1] = (v >> 8) & 255;
}

/* A BILLBOARD_Z (22 bytes; key colour 0 is transparent) and an empty
 * COL_CLIP after it, so records that follow stay 4-byte aligned. */
static void put_bb(int slot, int src_off, int sw, int sh, int stride,
                   int x, int y, int w, int h, int flags, int light)
{
    unsigned char *o = raw(28);
    o[0] = OP_BILLBOARD_Z;
    o[1] = slot;
    put16(o + 2, src_off);
    put16(o + 4, sw);
    put16(o + 6, sh);
    put16(o + 8, stride);
    put16(o + 10, x);
    put16(o + 12, y);
    put16(o + 14, w);
    put16(o + 16, h);
    o[18] = 0;                                   /* depth: no z-buffer */
    o[19] = 0;                                   /* key colour */
    o[20] = flags | BB_KEY;
    o[21] = light;
    o[22] = OP_COL_CLIP;
    o[23] = COLCLIP_OPEN;
    put16(o + 24, 0);
    put16(o + 26, 0);
}

/* ---- maths -------------------------------------------------------------- */

static int fsin(int a)
{
    a &= 1023;
    if (a < 256) return sintab[a];
    if (a < 512) return sintab[512 - a];
    if (a < 768) return -sintab[a - 512];
    return -sintab[1024 - a];
}

static int fcos(int a)
{
    return fsin(a + 256);
}

/* Angle of (x, y) in 0..1023, within about half a unit. */
static int fatan2(int y, int x)
{
    int ax = x < 0 ? -x : x, ay = y < 0 ? -y : y, mn, mx, t, a;
    if (!ax && !ay)
        return 0;
    while (ax > 32767 || ay > 32767) {
        ax >>= 1;
        ay >>= 1;
    }
    if (ax >= ay) { mn = ay; mx = ax; } else { mn = ax; mx = ay; }
    t = (mn << 8) / mx;                              /* tan, Q8, 0..256 */
    a = ((t * 128) >> 8) + ((44 * t * (256 - t)) >> 16);
    if (ay > ax) a = 256 - a;
    if (x < 0) a = 512 - a;
    if (y < 0) a = -a;
    return a & 1023;
}

#define ROW_AT(y) (((y) + 0x7FFF) >> 16)

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

/* First row whose centre is at or below screen y (Q16). */
static int row_at(int y)
{
    return (y + 0x7FFF) >> 16;
}

static int shade(int base, int dist)
{
    int l = base + (dist >> 22) + pass;              /* one step per 64 units */
    return l < NLIGHT - 1 ? l : NLIGHT - 1;
}

/* ---- world state for one frame ----------------------------------------- */

static short ytop[W], ybot[W];           /* open rows [ytop, ybot) per column */
static short ctop[W], cbot[W];           /* this sector's ceiling rows */
static short ftop[W], fbot[W];           /* this sector's floor rows */
static short spanstart[H];

static short qsec[MAXQ], qx0[MAXQ], qx1[MAXQ];
static int qn;

static int mir_wall, mir_sec, mir_x0, mir_x1;
static short mtop[W], mbot[W];

/* Things are players (0..MAX_PLAYERS-1) and then particles. */
#define NT (MAX_PLAYERS + MAX_FX)
static int psec[NT];                     /* sector of each thing, -1 if none */
static int pvis[NT];                     /* drawn in this pass */
static int vlist[NT], nvis;              /* the things drawn in this pass */
/* The things in each sector, as lists through tnext; a head is valid only when
 * its stamp is this pass's, so nothing needs clearing between passes. */
#define MAX_SECTORS 128
static short shead[MAX_SECTORS];
static int sstamp[MAX_SECTORS];
static short tnext[NT];
static int stamp;
static short snap_main[NT], snap_mir[NT];
static short *snap;                      /* this pass's snapshot offsets */
static unsigned char pool[POOL];         /* x0, x1, tops[n], bots[n] */
static int poolen;

/* ---- walls -------------------------------------------------------------- */

/* Wall column parameters set by draw_wall for put_col. */
static int c_tex, c_u, c_dv, c_light;

/* A wall column of rows [y0, y1) whose texel row 0 is at screen y yanchor (Q16). */
static void put_col(int x, int y0, int y1, int yanchor)
{
    struct tcol *c;
    if (wallbatch && olen <= OBSZ - 20) {
        c = (struct tcol *)(ob + olen);
        olen += 20;
        ocount++;
    } else {
        c = (struct tcol *)rec(OP_TEX_COLUMNS, SLOT_WALLS, RF_LIGHT, LOG2_TEX, 20);
    }
    c->x = x;
    c->y0 = y0;
    c->y1 = y1;
    c->col = c_tex + ((c_u >> (16 + TEX_SHIFT)) & (TEX_SIZE - 1));
    c->v0 = __mulq((y0 << 16) + 0x8000 - yanchor, c_dv) >> TEX_SHIFT;
    c->dv = c_dv >> TEX_SHIFT;
    c->light = c_light;
    rstats.columns++;
}

static void enqueue(int sec, int x0, int x1)
{
    if (qn < MAXQ) {
        qsec[qn] = sec;
        qx0[qn] = x0;
        qx1[qn] = x1;
        qn++;
    }
}

/* Draws wall wi of sector sn inside columns [wx0, wx1).
 *
 * The scale sc = FOC / z (pixels per world unit) and u * sc are linear in
 * screen x, so they are stepped per column; each column then needs two
 * divides (u and the texel step) and no intersection maths. */
static void draw_wall(struct sector *s, int sn, int wi, int wx0, int wx1)
{
    struct wall *w = &map_walls[wi];
    struct wall *w2 = &map_walls[w->point2];
    struct sector *ns = 0;
    int dx, dy, x1, z1, x2, z2, u1, u2, t, sx1, sx2, xa, xb, x;
    int sc, us, scstep, usstep, off, top, bot, a, b, hc, hf, hcn = 0, hfn = 0, base, mirror;
    int yc, yf, cy, fy, cyn, fyn, ycn, yfn, skyskip = 0;

    if (pass == 1 && wi == mir_wall)
        return;
    mirror = (w->flags & WALL_MIRROR) && pass == 0 && (mir_wall < 0 || mir_wall == wi);
    if (w->next >= 0)
        ns = &map_sectors[w->next];

    dx = (w->x << 16) - cam.x;
    dy = (w->y << 16) - cam.y;
    x1 = __mulq(dx, cam.rx) + __mulq(dy, cam.ry);
    z1 = __mulq(dx, cam.fx) + __mulq(dy, cam.fy);
    dx = (w2->x << 16) - cam.x;
    dy = (w2->y << 16) - cam.y;
    x2 = __mulq(dx, cam.rx) + __mulq(dy, cam.ry);
    z2 = __mulq(dx, cam.fx) + __mulq(dy, cam.fy);
    u1 = 0;
    u2 = w->len << 15;                               /* 2 units per texel */
    if (cam.flip) {
        t = x1; x1 = x2; x2 = t;
        t = z1; z1 = z2; z2 = t;
        t = u1; u1 = u2; u2 = t;
    }
    if (z1 < NEARZ && z2 < NEARZ)
        return;
    if (z1 < NEARZ) {
        t = __divq(NEARZ - z1, z2 - z1);
        x1 += __mulq(t, x2 - x1);
        u1 += __mulq(t, u2 - u1);
        z1 = NEARZ;
    } else if (z2 < NEARZ) {
        t = __divq(NEARZ - z2, z1 - z2);
        x2 += __mulq(t, x1 - x2);
        u2 += __mulq(t, u1 - u2);
        z2 = NEARZ;
    }
    sx1 = (W / 2 << 16) + clampi(__divq(x1, z1), -MAXRATIO, MAXRATIO) * FOC;
    sx2 = (W / 2 << 16) + clampi(__divq(x2, z2), -MAXRATIO, MAXRATIO) * FOC;
    xa = ROW_AT(sx1);
    xb = ROW_AT(sx2);
    if (xa < wx0) xa = wx0;
    if (xb > wx1) xb = wx1;
    if (xa >= xb)
        return;                                      /* back face or outside the window */

    a = __divq(FOC << 16, z1);                       /* scale at each end */
    b = __divq(FOC << 16, z2);
    t = sx2 - sx1;
    if (t < 0x1000)
        t = 0x1000;
    scstep = __divq(b - a, t);
    usstep = __divq(__mulq(u2, b) - __mulq(u1, a), t);
    off = (xa << 16) + 0x8000 - sx1;
    sc = a + __mulq(off, scstep);
    us = __mulq(u1, a) + __mulq(off, usstep);

    hc = s->ceilz - cam.eye;
    hf = cam.eye - s->floorz;
    if (ns) {
        hcn = ns->ceilz - cam.eye;
        hfn = cam.eye - ns->floorz;
        skyskip = (s->flags & SECTOR_SKY) && (ns->flags & SECTOR_SKY);
    }
    base = s->light + pass;
    c_tex = w->tex * TEX_SIZE;
    for (x = xa; x < xb; x++, sc += scstep, us += usstep) {
        top = ytop[x];
        bot = ybot[x];
        if (top >= bot)
            continue;
        if (sc < 64)
            sc = 64;
        c_u = __divq(us, sc);
        c_dv = __divq(FIX_ONE / 2, sc);              /* texels per pixel */
        c_light = base + (c_dv >> 15);               /* darker every 64 units */
        if (c_light > NLIGHT - 1)
            c_light = NLIGHT - 1;
        yc = (HZ << 16) - hc * sc;
        yf = (HZ << 16) + hf * sc;
        cy = ROW_AT(yc);
        fy = ROW_AT(yf);

        a = cy < bot ? cy : bot;
        if (top < a) { ctop[x] = top; cbot[x] = a; }
        a = fy > top ? fy : top;
        if (a < bot) { ftop[x] = a; fbot[x] = bot; }

        a = cy > top ? cy : top;
        if (!ns) {
            b = fy < bot ? fy : bot;
            if (mirror) {
                mir_wall = wi;
                mir_sec = sn;
                mtop[x] = a;
                mbot[x] = a < b ? b : a;
                if (x < mir_x0) mir_x0 = x;
                if (x >= mir_x1) mir_x1 = x + 1;
            } else if (a < b) {
                put_col(x, a, b, yc);
            }
            ytop[x] = bot;
            continue;
        }
        cyn = (HZ << 16) - hcn * sc;
        fyn = (HZ << 16) + hfn * sc;
        ycn = ROW_AT(cyn);
        yfn = ROW_AT(fyn);
        if (hcn < hc) {
            b = ycn < bot ? ycn : bot;
            if (skyskip) {                           /* sky meets sky: no wall, more sky */
                if (top < b) { ctop[x] = top; cbot[x] = b; }
            } else if (a < b) {
                put_col(x, a, b, yc);                /* upper wall */
            }
        }
        if (hfn < hf) {                              /* lower wall, texture from the step's top */
            b = fy < bot ? fy : bot;
            a = yfn > top ? yfn : top;
            if (a < b)
                put_col(x, a, b, fyn);
        }
        a = cy > ycn ? cy : ycn;
        b = fy < yfn ? fy : yfn;
        if (a < top) a = top;
        if (b > bot) b = bot;
        if (a > b) a = b;
        ytop[x] = a;
        ybot[x] = b;
    }
    if (ns)
        enqueue(w->next, xa, xb);
}

/* ---- floors, ceilings and sky ------------------------------------------ */

static int plane_h, plane_ceil, plane_slot, plane_light, plane_water;

static void put_span(int y, int x0, int x1)
{
    struct tspan *p;
    int dy, dist, k, lat, wx, wy;
    if (x0 >= x1)
        return;
    dy = ((y << 16) + 0x8000) - (HZ << 16);
    if (plane_ceil)
        dy = -dy;
    if (dy <= 0)
        return;
    dist = __divq(plane_h * FOC << 16, dy);
    if (dist > MAXDIST)
        dist = MAXDIST;
    k = dist / FOC;                                  /* world units per pixel across */
    lat = __mulq(((x0 - W / 2) << 16) + 0x8000, k);
    wx = cam.x + __mulq(dist, cam.fx) + __mulq(lat, cam.rx);
    wy = cam.y + __mulq(dist, cam.fy) + __mulq(lat, cam.ry);
    p = (struct tspan *)rec(OP_TEX_SPANS, plane_slot, RF_LIGHT, LOG2_TEX | (LOG2_TEX << 4), 24);
    p->y = y;
    p->x0 = x0;
    p->x1 = x1;
    p->light = shade(plane_light, dist);
    p->r = 0;
    p->u0 = wx >> (1 + TEX_SHIFT);
    p->v0 = wy >> (1 + TEX_SHIFT);
    if (plane_water) {                               /* the current runs north */
        p->u0 += tick << (12 - TEX_SHIFT);
        p->v0 += tick << (14 - TEX_SHIFT);
    }
    p->du = __mulq(k, cam.rx) >> (1 + TEX_SHIFT);
    p->dv = __mulq(k, cam.ry) >> (1 + TEX_SHIFT);
    rstats.spans++;
}

/* Turns per-column row ranges [pt, pb) over x0..x1-1 into horizontal spans. */
static void make_spans(short *pt, short *pb, int x0, int x1)
{
    int x, t1 = H, b1 = -1, t2, b2, nt, nb;
    for (x = x0; x <= x1; x++) {
        if (x < x1 && pt[x] < pb[x]) {
            t2 = pt[x];
            b2 = pb[x] - 1;
        } else {
            t2 = H;
            b2 = -1;
        }
        nt = t2;
        nb = b2;
        while (t1 < t2 && t1 <= b1) { put_span(t1, spanstart[t1], x); t1++; }
        while (b1 > b2 && b1 >= t1) { put_span(b1, spanstart[b1], x); b1--; }
        while (t2 < t1 && t2 <= b2) { spanstart[t2] = x; t2++; }
        while (b2 > b1 && b2 >= t2) { spanstart[b2] = x; b2--; }
        t1 = nt;
        b1 = nb;
    }
}

/* Two parallax layers, both scrolled by view angle like a skybox: clouds
 * turn slowly and drift with time, the rooftop layer in front turns twice as
 * fast and has transparent sky between the roofs. */
static void sky_columns(int x0, int x1)
{
    struct tcol *c;
    int x, d, layer, col, dvs = (SKY_H << 16) / HZ;
    int base = ((cam.ang * SKY_W) >> 10) + (tick >> 3);
    int base2 = (cam.ang * SKY_W) >> 9;
    for (layer = 0; layer < 2; layer++) {
        for (x = x0; x < x1; x++) {
            if (ctop[x] >= cbot[x])
                continue;
            d = layer ? (x - W / 2) >> 1 : (x - W / 2) >> 2;
            if (cam.flip)
                d = -d;
            col = layer ? SKY_W + ((base2 - d) & (SKY_W - 1)) : ((base - d) & (SKY_W - 1));
            c = (struct tcol *)rec(OP_TEX_COLUMNS, SLOT_SKY, layer ? RF_TRANSPARENT : 0, LOG2_SKY_H, 20);
            c->x = x;
            c->y0 = ctop[x];
            c->y1 = cbot[x];
            c->col = col;
            c->v0 = ctop[x] * dvs;
            c->dv = dvs;
            c->light = 0;
            rstats.columns++;
        }
    }
}

/* ---- sectors ------------------------------------------------------------ */

static void snapshot(int sn, int x0, int x1)
{
    int p, x, off = -1, n = x1 - x0;
    if (sstamp[sn] != stamp)
        return;                                  /* nothing to draw in this sector */
    for (p = shead[sn]; p >= 0; p = tnext[p]) {
        if (snap[p] >= 0)
            continue;
        if (off < 0) {
            if (poolen + 2 + 2 * n > POOL)
                return;
            off = poolen;
            pool[poolen++] = x0;
            pool[poolen++] = x1;
            for (x = x0; x < x1; x++)
                pool[poolen++] = ytop[x];
            for (x = x0; x < x1; x++)
                pool[poolen++] = ybot[x];
        }
        snap[p] = off;
    }
}

static void draw_sector(int sn, int x0, int x1)
{
    struct sector *s = &map_sectors[sn];
    int i, x;
    rstats.sectors++;
    snapshot(sn, x0, x1);
    for (x = x0; x < x1; x++) {
        ctop[x] = 0; cbot[x] = 0;
        ftop[x] = 0; fbot[x] = 0;
    }
    for (i = 0; i < s->nwalls; i++)
        draw_wall(s, sn, s->wall0 + i, x0, x1);

    plane_light = s->light;
    if (s->flags & SECTOR_SKY) {
        sky_columns(x0, x1);
    } else if (s->ceilz > cam.eye) {
        plane_h = clampi(s->ceilz - cam.eye, 1, 255);
        plane_ceil = 1;
        plane_water = 0;
        plane_slot = SLOT_FLAT0 + s->ctex;
        make_spans(ctop, cbot, x0, x1);
    }
    if (s->floorz < cam.eye) {
        plane_h = clampi(cam.eye - s->floorz, 1, 255);
        plane_ceil = 0;
        plane_water = (s->flags & SECTOR_WATER) != 0;
        plane_slot = SLOT_FLAT0 + s->ftex;
        make_spans(ftop, fbot, x0, x1);
    }
}

static void run_pass(int sn, int x0, int x1)
{
    int qh = 0;
    qn = 0;
    enqueue(sn, x0, x1);
    while (qh < qn) {
        draw_sector(qsec[qh], qx0[qh], qx1[qh]);
        qh++;
    }
}

/* ---- particles ---------------------------------------------------------- */

static void put_clip(int so, int cx0, int cx1, int wl);

/* Rockets, fireballs, smoke, sparks and burning chunks. Simulated here, one
 * step per rendered frame, so the game only reports that someone fired. */
#define FX_ROCKET 1
#define FX_PUFF   2                  /* fireball: white-hot to smoke */
#define FX_TRAIL  3                  /* small smoke behind rockets and chunks */
#define FX_SPARK  4
#define FX_CHUNK  5                  /* burning debris that smokes as it flies */
#define FX_BEAM   6                  /* a segment of the particle cannon's beam; v = its length */
#define FX_PLASMA 7                  /* a plasma bolt in flight */
#define FX_PSPARK 8                  /* cyan sparkle behind and around plasma */
#define FX_PBURST 9                  /* a plasma bolt bursting on a wall */
#define BEAM_R    (5 * FIX_ONE)      /* the beam's radius at full strength */
#define GRAV      (FIX_ONE / 3)      /* units per frame per frame */

static int fx_kind[MAX_FX], fx_age[MAX_FX], fx_life[MAX_FX], fx_size[MAX_FX];
static int fx_x[MAX_FX], fx_y[MAX_FX], fx_z[MAX_FX];        /* Q16.16 */
static int fx_vx[MAX_FX], fx_vy[MAX_FX], fx_vz[MAX_FX];
static int fx_sec[MAX_FX];
static int rng = 1;
static int flash;                    /* frames of muzzle flash left */
static int recoil;                   /* pixels the weapon is kicked down this frame */

/* per weapon: frames of muzzle flash, recoil in pixels, spread between
 * traced shots (1024 = full turn), and how many traces show the spread */
static const int wflash[NWEAPONS]  = { 4, 2, 3, 1, 1, 3, 3 };   /* knife: frames of slash */
static const int wkick[NWEAPONS]   = { 0, 3, 5, 1, 1, 2, 3 };
static const int wspread[NWEAPONS] = { 0, 8, 14, 0, 0, 0, 0 };
static const int wtraces[NWEAPONS] = { 1, 3, 5, 1, 0, 0, 1 };
static const int wrange[NWEAPONS]  = { 40, 640, 640, 640, 0, 0, 640 };

static int rnd(int n)
{
    rng = (rng * 75 + 74) % 65537;   /* small enough never to overflow */
    return rng % n;
}

static int fx_new(int kind, int x, int y, int z, int sec, int life, int size)
{
    int f;
    for (f = 0; f < MAX_FX; f++) {
        if (!fx_kind[f]) {
            fx_kind[f] = kind;
            fx_x[f] = x;
            fx_y[f] = y;
            fx_z[f] = z;
            fx_vx[f] = fx_vy[f] = fx_vz[f] = 0;
            fx_sec[f] = sec;
            fx_age[f] = 0;
            fx_life[f] = life;
            fx_size[f] = size;
            return f;
        }
    }
    return -1;
}

static int in_sector(int sn, int x, int y)
{
    struct sector *s = &map_sectors[sn];
    struct wall *w, *w2;
    int i, px, py;
    for (i = 0; i < s->nwalls; i++) {
        w = &map_walls[s->wall0 + i];
        w2 = &map_walls[w->point2];
        px = (x - (w->x << 16)) >> 8;
        py = (y - (w->y << 16)) >> 8;
        if ((w2->x - w->x) * py - (w2->y - w->y) * px > 0)
            return 0;
    }
    return 1;
}

/* The sector at (x, y), looking only at sn and its neighbours; -1 if neither. */
static int locate(int sn, int x, int y)
{
    struct sector *s = &map_sectors[sn];
    struct wall *w;
    int i;
    if (in_sector(sn, x, y))
        return sn;
    for (i = 0; i < s->nwalls; i++) {
        w = &map_walls[s->wall0 + i];
        if (w->next >= 0 && in_sector(w->next, x, y))
            return w->next;
    }
    return -1;
}

static void explode(int x, int y, int z, int sec)
{
    int i, f, a, sp, ox, oy, oz, life;
    /* one rnd() per statement: C leaves argument order open, and gcc and
     * vmcc pick different ones */
    for (i = 0; i < 8; i++) {
        ox = rnd(33) - 16;
        oy = rnd(33) - 16;
        oz = rnd(29) - 8;
        life = 18 + rnd(6);
        f = fx_new(FX_PUFF, x + ox * FIX_ONE, y + oy * FIX_ONE, z + oz * FIX_ONE, sec,
                   life, 30 + rnd(18));
        if (f >= 0) {
            fx_age[f] = -rnd(5);                         /* staggered bursts */
            fx_vz[f] = FIX_ONE / 2;
        }
    }
    for (i = 0; i < 10; i++) {
        f = fx_new(i < 6 ? FX_SPARK : FX_CHUNK, x, y, z + 4 * FIX_ONE, sec,
                   i < 6 ? 10 + rnd(8) : 18 + rnd(8), i < 6 ? 6 : 10);
        if (f >= 0) {
            a = rnd(1024);
            sp = (i < 6 ? 4 : 2) + rnd(3);
            fx_vx[f] = fcos(a) * sp;
            fx_vy[f] = fsin(a) * sp;
            fx_vz[f] = (2 + rnd(5)) * FIX_ONE;
        }
    }
}

/* Hitscan: march from (x, y) along angle a until a wall, or a floor or
 * ceiling at height z, or maxd units. Leaves the last open point in
 * tr_x/tr_y and returns its sector. Steps 16 units, then 8 before giving
 * up, so a thin sector is not stepped over. With beads, drops a beam bead
 * every other step, in the sector it is passing through. */
static int tr_x, tr_y;

static int trace(int x, int y, int z, int sn, int a, int maxd, int beads)
{
    struct sector *s;
    int d, ns, step, dx = fcos(a), dy = fsin(a), bx = x, by = y, bs = sn, bd = 0, f;
    for (d = 0; d < maxd; d += step) {
        step = 16;
        ns = locate(sn, x + dx * step, y + dy * step);
        if (ns < 0) {
            step = 8;
            ns = locate(sn, x + dx * step, y + dy * step);
        }
        if (ns < 0)
            break;
        s = &map_sectors[ns];
        if (z < s->floorz * FIX_ONE || (!(s->flags & SECTOR_SKY) && z > s->ceilz * FIX_ONE))
            break;
        x += dx * step;
        y += dy * step;
        sn = ns;
        if (beads && d + step - bd >= 32) {
            if (bd >= 16) {                      /* nothing in the shooter's face */
                f = fx_new(FX_BEAM, bx, by, z, bs, 7, 0);
                if (f >= 0) {
                    fx_vx[f] = x - bx;
                    fx_vy[f] = y - by;
                }
            }
            bx = x;
            by = y;
            bs = sn;
            bd = d + step;
        }
    }
    if (beads && bd >= 16 && (x != bx || y != by)) {
        f = fx_new(FX_BEAM, bx, by, z, bs, 7, 0);
        if (f >= 0) {
            fx_vx[f] = x - bx;
            fx_vy[f] = y - by;
        }
    }
    tr_x = x;
    tr_y = y;
    return sn;
}

/* a bullet or pellet hitting a wall: a hot flash, a spark and dust */
static void impact(int x, int y, int z, int sec)
{
    int f, a;
    f = fx_new(FX_PUFF, x, y, z, sec, 3, 10);
    f = fx_new(FX_SPARK, x, y, z, sec, 5 + rnd(4), 8);
    if (f >= 0) {
        a = rnd(1024);
        fx_vx[f] = fcos(a) * 2;
        fx_vy[f] = fsin(a) * 2;
        fx_vz[f] = (1 + rnd(3)) * FIX_ONE;
    }
    f = fx_new(FX_TRAIL, x, y, z, sec, 12, 10);
    if (f >= 0)
        fx_vz[f] = FIX_ONE / 3;
}

/* a plasma bolt bursting: a flash of cyan and sparks thrown back */
static void plasma_burst(int x, int y, int z, int sec)
{
    int i, f, a;
    fx_new(FX_PBURST, x, y, z, sec, 5, 12);
    for (i = 0; i < 3; i++) {
        f = fx_new(FX_PSPARK, x, y, z, sec, 6 + rnd(4), 6);
        if (f >= 0) {
            a = rnd(1024);
            fx_vx[f] = fcos(a) * 2;
            fx_vy[f] = fsin(a) * 2;
            fx_vz[f] = (rnd(5) - 1) * FIX_ONE / 2;
        }
    }
}

/* Player p fires weapon w from sector sn. Everyone's shots make the same
 * effects; only the viewer's own gets a muzzle flash and recoil. */
static void fire_weapon(int p, int w, int sn)
{
    struct player *me = &gin.pl[p];
    int f, i, j, n, a, z, hs;
    z = (map_sectors[sn].floorz + EYE - 3) * FIX_ONE;
    if (p == gin.self) {
        flash = wflash[w];
        recoil = wkick[w];
    }
    if (w == WPN_LAUNCHER) {
        f = fx_new(FX_ROCKET, me->x + fcos(me->ang) * 10, me->y + fsin(me->ang) * 10,
                   z, sn, 90, 8);
        if (f >= 0) {
            fx_vx[f] = fcos(me->ang) * 10;
            fx_vy[f] = fsin(me->ang) * 10;
        }
        return;
    }
    if (w == WPN_PLASMA) {                       /* medium speed: 14 units a frame */
        a = (me->ang + rnd(5) - 2) & 1023;
        f = fx_new(FX_PLASMA, me->x + fcos(a) * 12, me->y + fsin(a) * 12, z, sn, 60, 11);
        if (f >= 0) {
            fx_vx[f] = fcos(a) * 14;
            fx_vy[f] = fsin(a) * 14;
        }
        return;
    }
    n = wtraces[w];
    for (i = 0; i < n; i++) {
        a = me->ang + (i - n / 2) * wspread[w];
        if (w == WPN_SMG)
            a += rnd(9) - 4;                     /* a little wander */
        hs = trace(me->x, me->y, z, sn, a & 1023, wrange[w], w == WPN_CANNON);
        if (w == WPN_KNIFE && ((tr_x - me->x) >> 16) * ((tr_x - me->x) >> 16) +
                              ((tr_y - me->y) >> 16) * ((tr_y - me->y) >> 16) >= 36 * 36)
            continue;                            /* the slash met nothing */
        impact(tr_x, tr_y, z, hs);
        if (w == WPN_CANNON) {                   /* a small blast where the beam lands */
            for (j = 0; j < 3; j++) {
                f = fx_new(FX_PUFF, tr_x, tr_y, z, hs, 12, 16 + rnd(8));
                if (f >= 0)
                    fx_age[f] = -j;
            }
            for (j = 0; j < 3; j++)
                impact(tr_x, tr_y, z, hs);
        }
    }
}

static void fx_kill(int f)
{
    fx_kind[f] = 0;
}

static void fx_step(void)
{
    struct sector *s;
    struct player *pl;
    int f, ns, nx, ny, nz, p;
    if (flash > 0)
        flash--;
    recoil = 0;
    for (p = 0; p < MAX_PLAYERS; p++) {
        pl = &gin.pl[p];
        if (pl->fire && pl->alive && pl->weapon >= 0 && pl->weapon < NWEAPONS && psec[p] >= 0)
            fire_weapon(p, pl->weapon, psec[p]);
    }
    for (f = 0; f < MAX_FX; f++) {
        if (!fx_kind[f])
            continue;
        if (++fx_age[f] > fx_life[f]) {
            fx_kill(f);
            continue;
        }
        if (fx_age[f] <= 0 || fx_kind[f] == FX_BEAM)
            continue;                            /* beams do not move: v is their length */
        if (fx_kind[f] == FX_SPARK || fx_kind[f] == FX_CHUNK)
            fx_vz[f] -= GRAV;
        nx = fx_x[f] + fx_vx[f];
        ny = fx_y[f] + fx_vy[f];
        nz = fx_z[f] + fx_vz[f];
        ns = fx_sec[f];
        if (fx_vx[f] || fx_vy[f])
            ns = locate(fx_sec[f], nx, ny);
        s = ns >= 0 ? &map_sectors[ns] : 0;
        if (fx_kind[f] == FX_ROCKET) {
            if (!s || nz < s->floorz * FIX_ONE ||
                (!(s->flags & SECTOR_SKY) && nz > s->ceilz * FIX_ONE)) {
                explode(fx_x[f], fx_y[f], fx_z[f], fx_sec[f]);
                fx_kill(f);
                continue;
            }
            if (fx_age[f] > 3)                           /* not in the shooter's face */
                fx_new(FX_TRAIL, fx_x[f], fx_y[f], fx_z[f], fx_sec[f], 10, 7);
        } else if (fx_kind[f] == FX_PLASMA) {
            if (!s || nz < s->floorz * FIX_ONE ||
                (!(s->flags & SECTOR_SKY) && nz > s->ceilz * FIX_ONE)) {
                plasma_burst(fx_x[f], fx_y[f], fx_z[f], fx_sec[f]);
                fx_kill(f);
                continue;
            }
            if (fx_age[f] > 1 && (fx_age[f] & 1))
                fx_new(FX_PSPARK, fx_x[f], fx_y[f], fx_z[f] + (rnd(5) - 2) * FIX_ONE,
                       fx_sec[f], 5, 6);
        } else if (!s) {                                 /* hit a wall: stop dead */
            fx_vx[f] = fx_vy[f] = 0;
            continue;
        } else if (nz < s->floorz * FIX_ONE) {           /* bounce, losing most speed */
            nz = s->floorz * FIX_ONE;
            fx_vz[f] = -fx_vz[f] / 3;
            fx_vx[f] /= 2;
            fx_vy[f] /= 2;
        }
        if (fx_kind[f] == FX_CHUNK && (fx_age[f] & 1))
            fx_new(FX_TRAIL, fx_x[f], fx_y[f], fx_z[f], fx_sec[f], 12, 5);
        fx_x[f] = nx;
        fx_y[f] = ny;
        fx_z[f] = nz;
        fx_sec[f] = ns;
    }
    rstats.fx = 0;
    for (f = 0; f < MAX_FX; f++)
        if (fx_kind[f])
            rstats.fx++;
}

/* sprite frame and size in world units for a particle's age */
static int fx_frame(int f, int *size)
{
    int a = fx_age[f], k = fx_kind[f];
    *size = fx_size[f];
    if (k == FX_ROCKET)
        return 7;
    if (k == FX_PLASMA)
        return 9;
    if (k == FX_PSPARK) {
        *size = fx_size[f] - (a >> 1);
        return 10;
    }
    if (k == FX_PBURST) {
        *size = fx_size[f] + 2 * a;
        return a < 3 ? 9 : 10;
    }
    if (k == FX_SPARK) {
        *size = fx_size[f] - (a >> 2);
        return 6;
    }
    if (k == FX_CHUNK)
        return a < 8 ? 1 : 3;
    if (k == FX_TRAIL) {
        *size = fx_size[f] + (a >> 1);
        return a < 5 ? 4 : 5;
    }
    *size = fx_size[f] + a;                              /* puffs swell as they cool */
    if (a < 2) return 0;
    if (a < 4) return 1;
    if (a < 7) return 2;
    if (a < 10) return 3;
    if (a < 14) return 4;
    return 5;
}

/* Distance level of detail, decided before any projection or clipping work:
 * nothing behind the camera or off the side of the view, nothing under
 * FX_MIN_PX wide, and once fireballs and smoke are small only every other one
 * (they overlap, so the cloud still reads). Sizes compare without a divide:
 * width in pixels = size * FOC / z. */
#define FX_MIN_PX  2
#define FX_THIN_PX 8

static int fx_visible(int f)
{
    int dx, dy, tx, tz, size, k = fx_kind[f];
    if (!k || fx_age[f] <= 0 || fx_sec[f] < 0)
        return 0;
    if (k == FX_BEAM)
        return 1;                                        /* draw_beam does its own culling */
    fx_frame(f, &size);
    if (size < 1)
        return 0;
    dx = (fx_x[f] - cam.x) >> 8;                         /* Q8, so far points fit */
    dy = (fx_y[f] - cam.y) >> 8;
    tz = (__mulq(dx, cam.fx) + __mulq(dy, cam.fy)) >> 8; /* whole units */
    if (tz < 8)
        return 0;
    tx = (__mulq(dx, cam.rx) + __mulq(dy, cam.ry)) >> 8;
    if (tx < 0)
        tx = -tx;
    if (tx > tz + size)                                  /* outside the 90 degree view */
        return 0;
    if (size * FOC < FX_MIN_PX * tz)
        return 0;
    if ((f & 1) && (k == FX_PUFF || k == FX_TRAIL) && size * FOC < FX_THIN_PX * tz)
        return 0;
    return 1;
}

static void draw_beam(int f);

static void draw_fx(int f)
{
    int dx, dy, tx, tz, sc, r, sxc, w, x0, yc, cx0, cx1, so, frame, size, i, lit;
    so = snap[MAX_PLAYERS + f];
    if (so < 0)
        return;
    if (fx_kind[f] == FX_BEAM) {
        draw_beam(f);
        return;
    }
    frame = fx_frame(f, &size);
    if (size < 1)
        return;
    dx = fx_x[f] - cam.x;
    dy = fx_y[f] - cam.y;
    tx = __mulq(dx, cam.rx) + __mulq(dy, cam.ry);
    tz = __mulq(dx, cam.fx) + __mulq(dy, cam.fy);
    if (tz < NEARZ * 4)
        return;
    sc = __divq(FOC << 16, tz);
    r = clampi(__divq(tx, tz), -MAXRATIO, MAXRATIO);
    sxc = (W / 2 << 16) + r * FOC;
    w = (size * sc) >> 16;
    if (w < 1)
        return;
    if (w > 256) w = 256;
    x0 = (sxc >> 16) - w / 2;
    yc = row_at((HZ << 16) + __mulq((cam.eye << 16) - fx_z[f], sc));
    cx0 = x0 < 0 ? 0 : x0;
    cx1 = x0 + w > W ? W : x0 + w;
    if (cx0 >= cx1)
        return;
    put_clip(so, cx0, cx1, H);
    lit = frame == 4 || frame == 5;                      /* smoke is lit, fire glows */
    i = map_sectors[psec[MAX_PLAYERS + f]].light + pass + (tz >> 22);
    put_bb(SLOT_FX, frame * FXS, FXS, FXS, FX_STRIDE, x0, yc - w / 2, w, w,
           BB_COLCLIP | (lit ? BB_LIGHT : 0) | (cam.flip ? BB_FLIP_X : 0),
           i < NLIGHT - 1 ? i : NLIGHT - 1);
    rstats.sprites++;
}

/* One segment of the particle cannon's beam, from (x, y) to (x, y) + v at
 * height z. Both ends are projected (the near one cut at the near plane),
 * then each screen column it crosses gets one textured column through the
 * beam's cross-section, clipped to its sector's snapshot like a sprite. The
 * beam thins and cools over its few frames. */
static void draw_beam(int f)
{
    struct tcol *c;
    int ax, ay, bx, by, atx, atz, btx, btz, t, sc, r, so, span, slope, tslope;
    int sxa, sxb, sya, syb, tha, thb, x, cx0, cx1, xl, xr, yl, yr, th, top, bot, col;
    so = snap[MAX_PLAYERS + f];
    ax = fx_x[f] - cam.x;
    ay = fx_y[f] - cam.y;
    bx = ax + fx_vx[f];
    by = ay + fx_vy[f];
    atz = __mulq(ax, cam.fx) + __mulq(ay, cam.fy);
    atx = __mulq(ax, cam.rx) + __mulq(ay, cam.ry);
    btz = __mulq(bx, cam.fx) + __mulq(by, cam.fy);
    btx = __mulq(bx, cam.rx) + __mulq(by, cam.ry);
    if (atz < NEARZ && btz < NEARZ)
        return;
    if (atz < NEARZ) {
        t = __divq(NEARZ - atz, btz - atz);
        atx += __mulq(btx - atx, t);
        atz = NEARZ;
    }
    if (btz < NEARZ) {
        t = __divq(NEARZ - btz, atz - btz);
        btx += __mulq(atx - btx, t);
        btz = NEARZ;
    }
    r = (BEAM_R >> 3) * (8 - fx_age[f]);
    if (r < FIX_ONE / 2)
        r = FIX_ONE / 2;
    sc = __divq(FOC << 16, atz);
    sxa = (W / 2 << 16) + clampi(__divq(atx, atz), -MAXRATIO, MAXRATIO) * FOC;
    sya = (HZ << 16) + __mulq((cam.eye << 16) - fx_z[f], sc);
    tha = __mulq(r, sc);
    sc = __divq(FOC << 16, btz);
    sxb = (W / 2 << 16) + clampi(__divq(btx, btz), -MAXRATIO, MAXRATIO) * FOC;
    syb = (HZ << 16) + __mulq((cam.eye << 16) - fx_z[f], sc);
    thb = __mulq(r, sc);
    if (sxa > sxb) {                                     /* left to right */
        t = sxa; sxa = sxb; sxb = t;
        t = sya; sya = syb; syb = t;
        t = tha; tha = thb; thb = t;
    }
    cx0 = sxa >> 16;
    cx1 = (sxb >> 16) + 1;
    if (cx0 < 0) cx0 = 0;
    if (cx1 > W) cx1 = W;
    if (cx0 >= cx1)
        return;
    put_clip(so, cx0, cx1, H);
    span = sxb - sxa;
    slope = tslope = 0;
    if (span > FIX_ONE) {
        slope = __divq(syb - sya, span);
        tslope = __divq(thb - tha, span);
    }
    col = fx_age[f] >> 1;
    if (col > 3)
        col = 3;
    for (x = cx0; x < cx1; x++) {
        if (span > FIX_ONE) {
            xl = x << 16 < sxa ? sxa : x << 16;
            xr = (x + 1) << 16 > sxb ? sxb : (x + 1) << 16;
            yl = sya + __mulq(xl - sxa, slope);
            yr = sya + __mulq(xr - sxa, slope);
            th = tha + __mulq(xr - sxa, tslope);
        } else {                                         /* end-on: one column covers it */
            yl = sya;
            yr = syb;
            th = tha > thb ? tha : thb;
        }
        if (yl > yr) {
            t = yl; yl = yr; yr = t;
        }
        top = ROW_AT(yl - th);
        bot = ROW_AT(yr + th);
        if (bot <= top)
            bot = top + 1;
        if (top < 0) top = 0;
        if (bot > H) bot = H;
        if (top >= bot)
            continue;
        c = (struct tcol *)rec(OP_TEX_COLUMNS, SLOT_BEAM, RF_TRANSPARENT | RF_COLCLIP, 4, 20);
        c->x = x;
        c->y0 = top;
        c->y1 = bot;
        c->col = col;
        c->v0 = 0;
        c->dv = (16 << 16) / (bot - top);
        c->light = 0;
        rstats.columns++;
    }
}

/* ---- players ------------------------------------------------------------ */


static void draw_player(int p)
{
    struct player *pl = &gin.pl[p];
    int dx, dy, tx, tz, sc, r, sxc, w, h, x0, y1, cx0, cx1, i, rel, frame;
    int so, wl;

    so = snap[p];
    if (so < 0)
        return;
    dx = pl->x - cam.x;
    dy = pl->y - cam.y;
    tx = __mulq(dx, cam.rx) + __mulq(dy, cam.ry);
    tz = __mulq(dx, cam.fx) + __mulq(dy, cam.fy);
    if (tz < NEARZ)
        return;
    sc = __divq(FOC << 16, tz);
    r = clampi(__divq(tx, tz), -MAXRATIO, MAXRATIO);
    sxc = (W / 2 << 16) + r * FOC;
    w = (PLAYER_W * sc) >> 16;
    h = (PLAYER_H * sc) >> 16;
    if (w < 1 || h < 1)
        return;
    if (w > 1024) w = 1024;
    if (h > 1024) h = 1024;
    x0 = (sxc >> 16) - w / 2;
    y1 = row_at((HZ << 16) + (cam.eye - map_sectors[psec[p]].floorz) * sc);
    cx0 = x0 < 0 ? 0 : x0;
    cx1 = x0 + w > W ? W : x0 + w;
    if (cx0 >= cx1)
        return;

    /* in water the legs disappear below the surface */
    wl = H;
    if (map_sectors[psec[p]].flags & SECTOR_WATER)
        wl = row_at((HZ << 16) + (cam.eye - map_sectors[psec[p]].floorz - WADE) * sc);
    put_clip(so, cx0, cx1, wl);

    /* which way it faces relative to the camera: 0 front, 1 right, 2 back, 3 left */
    rel = (fatan2(cam.y - pl->y, cam.x - pl->x) - pl->ang) & 1023;
    frame = (4 - ((rel + 128) >> 8)) & 3;

    i = ((map_sectors[psec[p]].light + pass + (tz >> 22)) >> 1) * NPSHADE >> 2;
    put_bb(SLOT_SPRITES, frame * SPR_W, SPR_W, SPR_H, SPR_STRIDE, x0, y1 - h, w, h,
           BB_COLCLIP | BB_LIGHT | (cam.flip ? BB_FLIP_X : 0),
           LIGHT_PLAYER0 + p * NPSHADE + (i < NPSHADE - 1 ? i : NPSHADE - 1));
    rstats.sprites++;
}

/* COL_CLIP SET over columns [cx0, cx1) from snapshot so, rows also cut at wl,
 * then an empty COL_CLIP so the buffer stays 4-byte aligned. */
static void put_clip(int so, int cx0, int cx1, int wl)
{
    unsigned char *o;
    int sx0, sx1, n, i, x, b;
    sx0 = pool[so];
    sx1 = pool[so + 1];
    n = cx1 - cx0;
    o = raw(12 + 4 * n);
    o[0] = OP_COL_CLIP;
    o[1] = COLCLIP_SET;
    put16(o + 2, cx0);
    put16(o + 4, n);
    for (i = 0; i < n; i++) {
        x = cx0 + i;
        if (x >= sx0 && x < sx1) {
            put16(o + 6 + 4 * i, pool[so + 2 + x - sx0]);
            b = pool[so + 2 + (sx1 - sx0) + x - sx0];
            put16(o + 8 + 4 * i, b < wl ? b : wl);
        } else {
            put16(o + 6 + 4 * i, 0);
            put16(o + 8 + 4 * i, 0);
        }
    }
    o += 6 + 4 * n;
    o[0] = OP_COL_CLIP;
    o[1] = COLCLIP_SET;
    put16(o + 2, 0);
    put16(o + 4, 0);
}

static void draw_fx(int f);

/* Players and particles together, far to near. */
static void draw_players(void)
{
    int order[NT], depth[NT], n = 0, p, i, j, k, dx, dy, d;
    for (k = 0; k < nvis; k++) {
        p = vlist[k];
        if (snap[p] < 0)
            continue;
        if (p < MAX_PLAYERS) {
            dx = (gin.pl[p].x - cam.x) >> 8;
            dy = (gin.pl[p].y - cam.y) >> 8;
        } else {
            dx = (fx_x[p - MAX_PLAYERS] - cam.x) >> 8;
            dy = (fx_y[p - MAX_PLAYERS] - cam.y) >> 8;
        }
        d = __mulq(dx, cam.fx) + __mulq(dy, cam.fy);
        for (i = n; i > 0 && depth[i - 1] < d; i--) {   /* far first */
            order[i] = order[i - 1];
            depth[i] = depth[i - 1];
        }
        order[i] = p;
        depth[i] = d;
        n++;
    }
    for (j = 0; j < n; j++) {
        if (order[j] < MAX_PLAYERS)
            draw_player(order[j]);
        else
            draw_fx(order[j] - MAX_PLAYERS);
    }
}

/* The first-person weapon, lit like the room the viewer stands in. */
static void draw_weapon(int light)
{
    int k, w = gin.pl[gin.self].weapon;
    if (w < 0 || w >= NWEAPONS)
        return;
    if (w == WPN_KNIFE) {                                /* held right; a slash sweeps left */
        put_bb(SLOT_WEAPON, (flash ? 1 : 0) * WPN_W, WPN_W, WPN_H, WPN_STRIDE,
               W / 2 - WPN_W / 2 + (flash ? flash * 10 - 18 : 30), H - WPN_H + (flash ? 2 : 4),
               WPN_W, WPN_H, BB_LIGHT, light);
        return;
    }
    /* the flash first and unshaded, then the weapon over it: fire leaves the
     * muzzle away from us, so the barrel is always in front of it */
    for (k = flash ? 1 : 0; k >= 0; k--)
        put_bb(SLOT_WEAPON, ((WPN_RESIDENT ? 0 : w * 2) + k) * WPN_W, WPN_W, WPN_H, WPN_STRIDE,
               W / 2 - WPN_W / 2, H - WPN_H + recoil - (k ? FLASH_LIFT : 0),
               WPN_W, WPN_H, k ? 0 : BB_LIGHT, light);
}

/* ---- frame -------------------------------------------------------------- */

int find_sector(int x, int y)
{
    struct sector *s;
    struct wall *w, *w2;
    int sn, i, inside, px, py;
    for (sn = 0; sn < map_nsectors; sn++) {
        s = &map_sectors[sn];
        inside = 1;
        for (i = 0; i < s->nwalls && inside; i++) {
            w = &map_walls[s->wall0 + i];
            w2 = &map_walls[w->point2];
            px = (x - (w->x << 16)) >> 8;
            py = (y - (w->y << 16)) >> 8;
            if ((w2->x - w->x) * py - (w2->y - w->y) * px > 0)
                inside = 0;                          /* left of a clockwise wall */
        }
        if (inside)
            return sn;
    }
    return -1;
}

/* Chooses who is drawn in this pass and which snapshot table it uses. */
static void set_players(int with_self, short *s, int reset)
{
    int p;
    snap = s;
    nvis = 0;
    stamp++;
    for (p = 0; p < NT; p++) {
        if (p < MAX_PLAYERS)
            pvis[p] = gin.pl[p].alive && psec[p] >= 0 && (with_self || p != gin.self);
        else
            pvis[p] = fx_visible(p - MAX_PLAYERS);
        if (pvis[p]) {
            vlist[nvis++] = p;
            if (sstamp[psec[p]] != stamp) {
                sstamp[psec[p]] = stamp;
                shead[psec[p]] = -1;
            }
            tnext[p] = shead[psec[p]];
            shead[psec[p]] = p;
        }
        if (reset)
            snap[p] = -1;
    }
}

static int reflect(int v, int d, int other, int dother)
{
    /* the component along d of 2 (v . d) d - v, for a unit d */
    return 2 * __mulq(__mulq(v, d) + __mulq(other, dother), d) - v;
}

static void mirror_pass(void)
{
    struct wall *w = &map_walls[mir_wall];
    struct cam c;
    int dx = fcos(w->ang), dy = fsin(w->ang), vx, vy, x;
    c = cam;
    vx = cam.x - (w->x << 16);
    vy = cam.y - (w->y << 16);
    cam.x = (w->x << 16) + reflect(vx, dx, vy, dy);
    cam.y = (w->y << 16) + reflect(vy, dy, vx, dx);
    cam.fx = reflect(c.fx, dx, c.fy, dy);
    cam.fy = reflect(c.fy, dy, c.fx, dx);
    cam.rx = reflect(c.rx, dx, c.ry, dy);
    cam.ry = reflect(c.ry, dy, c.rx, dx);
    cam.ang = (2 * w->ang - c.ang) & 1023;
    cam.flip = !c.flip;
    for (x = 0; x < W; x++) {
        if (x >= mir_x0 && x < mir_x1) {
            ytop[x] = mtop[x];
            ybot[x] = mbot[x];
        } else {
            ytop[x] = 0;
            ybot[x] = 0;
        }
    }
    pass = 1;
    set_players(1, snap_mir, 1);
    run_pass(mir_sec, mir_x0, mir_x1);
    draw_players();
    pass = 0;
    cam = c;
}

void render_frame(void)
{
    struct player *me = &gin.pl[gin.self];
    unsigned char *o;
    int sn, p, x;

    rstats.sectors = rstats.columns = rstats.spans = rstats.sprites = 0;
    rstats.flushes = rstats.mirror = rstats.err = 0;
    tick++;
    olen = 0;
    ohead = -1;
    /* BLEND_STATE replace, LIGHT_TABLE, CLIP reset, CLEAR: 4 + 4 + 10 + 2 bytes */
    o = raw(20);
    for (x = 0; x < 20; x++)
        o[x] = 0;
    o[0] = OP_BLEND_STATE;
    o[4] = OP_LIGHT_TABLE;
    o[5] = SLOT_LIGHT;
    o[6] = NLIGHT_TABLES;
    o[8] = OP_CLIP;
    o[18] = OP_CLEAR;
    o[19] = clear_color;

    sn = find_sector(me->x, me->y);
    if (sn < 0) {
        flush();
        return;
    }
    for (p = 0; p < MAX_PLAYERS; p++)
        psec[p] = find_sector(gin.pl[p].x, gin.pl[p].y);
    fx_step();
    for (p = 0; p < MAX_FX; p++)
        psec[MAX_PLAYERS + p] = fx_kind[p] ? fx_sec[p] : -1;

    cam.x = me->x;
    cam.y = me->y;
    cam.eye = map_sectors[sn].floorz + EYE;
    cam.ang = me->ang & 1023;
    cam.fx = fcos(cam.ang);
    cam.fy = fsin(cam.ang);
    cam.rx = cam.fy;
    cam.ry = -cam.fx;
    cam.flip = 0;
    pass = 0;
    poolen = 0;
    mir_wall = -1;
    mir_x0 = W;
    mir_x1 = 0;
    for (x = 0; x < W; x++) {
        ytop[x] = 0;
        ybot[x] = H;
        mtop[x] = 0;
        mbot[x] = 0;
    }
    set_players(0, snap_main, 1);
    run_pass(sn, 0, W);
    if (mir_wall >= 0) {
        rstats.mirror = 1;
        mirror_pass();
        set_players(0, snap_main, 0);
    }
    draw_players();
    draw_weapon(map_sectors[sn].light);
    flush();
}
