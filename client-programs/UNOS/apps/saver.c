/* UNOS Multi-Mode Screen Saver (SAVER.UAP, kind=5, compiled w/ vmcc)
 * 4 Classic Retro Modes: 3D Starfield, Bouncing UNOS Logo, 3D Pipes, Mystify Polygons!
 * Supports Windowed (178x108), Maximized (280x180), and TRUE Full-Screen (288x216)! */
#include "unos_app.h"

#define NSTARS 32
#define NMTR   10
#define PGX    11
#define PGY    11
#define PGZ    7
#define NPIPE  150

static unsigned char mode, hide_ui, fs_auto;
static short tick_n;
static unsigned short rng_s;
static int gx0, gy0, gw, gh;

/* Mode 0: 3D Starfield */
static short sx[NSTARS], sy[NSTARS], sz[NSTARS];
/* Mode 1: Bouncing UNOS Logo */
static short lx, ly, ldx, ldy, lcol, corners;
/* Mode 2: 3D Isometric Pipes (packed 3B/seg: xy, zd, flags) */
static unsigned char p_occ[108];
static unsigned char p_xy[NPIPE], p_zd[NPIPE], p_c[NPIPE];
static unsigned char p_cnt, p_cx, p_cy, p_cz, p_cd, p_col, p_run, p_hold, p_need_start;
/* Mode 3: Mystify Polygons (4 vertices x 10 trails) */
static short px[NMTR][4], py[NMTR][4], vx[4], vy[4];

static int rand_u(void) {
    rng_s = (unsigned short)(rng_s * 25173 + 13849);
    return (int)((rng_s >> 8) & 255);
}

static void upd_bounds(void) {
    if (fs_auto) {
        gx0 = 0; gy0 = 0; gw = 288; gh = 216;
    } else if (input.win_x == 0 && input.win_y == 0) {
        gx0 = 4; gy0 = 16; gw = 280; gh = 180;
    } else {
        gx0 = 4; gy0 = 16; gw = 178; gh = 108;
    }
}

static int p_idx(int x, int y, int z) { return (z * PGY + y) * PGX + x; }

static int p_is_occ(int x, int y, int z) {
    int id;
    if (x < 0 || x >= PGX || y < 0 || y >= PGY || z < 0 || z >= PGZ) return 1;
    id = p_idx(x, y, z);
    return (p_occ[id >> 3] >> (id & 7)) & 1;
}

static void p_set_occ(int x, int y, int z) {
    int id = p_idx(x, y, z);
    p_occ[id >> 3] = (unsigned char)(p_occ[id >> 3] | (1 << (id & 7)));
}

static int p_dx(int d) { return (d == 0) ? 1 : ((d == 1) ? -1 : 0); }
static int p_dy(int d) { return (d == 2) ? 1 : ((d == 3) ? -1 : 0); }
static int p_dz(int d) { return (d == 4) ? 1 : ((d == 5) ? -1 : 0); }

static void pipes_spawn(void) {
    int tries, x, y, z;
    p_col = (unsigned char)((p_col == 3) ? 2 : 3);
    p_run = 0; p_need_start = 1;
    for (tries = 0; tries < 24; tries++) {
        x = rand_u() % PGX; y = rand_u() % PGY; z = rand_u() % PGZ;
        if (!p_is_occ(x, y, z)) {
            p_cx = (unsigned char)x; p_cy = (unsigned char)y; p_cz = (unsigned char)z;
            p_cd = (unsigned char)(rand_u() % 6);
            p_set_occ(x, y, z);
            return;
        }
    }
    p_hold = 75;
}

static void pipes_reset(void) {
    int i;
    for (i = 0; i < 108; i++) p_occ[i] = 0;
    p_cnt = 0; p_hold = 0; p_col = 2;
    pipes_spawn();
}

static void pipes_step(void) {
    int d, nx, ny, nz, nd, cands[6], ncand, jnt;
    if (p_hold > 0) { if (--p_hold == 0) pipes_reset(); return; }
    if (p_cnt >= NPIPE) { p_hold = 75; return; }
    nd = -1;
    if (p_run < 3 && (rand_u() & 3) != 0) {
        nx = (int)p_cx + p_dx((int)p_cd);
        ny = (int)p_cy + p_dy((int)p_cd);
        nz = (int)p_cz + p_dz((int)p_cd);
        if (!p_is_occ(nx, ny, nz)) nd = (int)p_cd;
    }
    if (nd < 0) {
        ncand = 0;
        for (d = 0; d < 6; d++) {
            if (d == ((int)p_cd ^ 1)) continue;
            nx = (int)p_cx + p_dx(d); ny = (int)p_cy + p_dy(d); nz = (int)p_cz + p_dz(d);
            if (!p_is_occ(nx, ny, nz)) cands[ncand++] = d;
        }
        if (ncand == 0) {
            if (p_cnt > 0) p_c[p_cnt - 1] = (unsigned char)(p_c[p_cnt - 1] | 0x20);
            pipes_spawn();
            return;
        }
        nd = cands[rand_u() % ncand];
    }
    jnt = p_need_start ? 1 : ((nd != (int)p_cd) ? (((rand_u() & 7) == 0) ? 2 : 1) : 0);
    p_xy[p_cnt] = (unsigned char)((p_cx & 15) | ((p_cy & 15) << 4));
    p_zd[p_cnt] = (unsigned char)((p_cz & 15) | ((nd & 15) << 4));
    p_c[p_cnt] = (unsigned char)((p_col & 3) | (jnt << 2));
    p_cnt++;
    p_cx = (unsigned char)((int)p_cx + p_dx(nd));
    p_cy = (unsigned char)((int)p_cy + p_dy(nd));
    p_cz = (unsigned char)((int)p_cz + p_dz(nd));
    p_set_occ((int)p_cx, (int)p_cy, (int)p_cz);
    p_run = (nd == (int)p_cd) ? (unsigned char)(p_run + 1) : 1;
    p_cd = (unsigned char)nd;
    p_need_start = 0;
}

static void draw_joint(int x, int y, int col, int big) {
    if (big) {
        dw_rect(x - 3, y - 3, 7, 7, 0);
        dw_rect(x - 2, y - 2, 5, 5, col);
        dw_rect(x - 2, y - 2, 2, 2, 1);
    } else {
        dw_rect(x - 2, y - 2, 5, 5, 0);
        dw_rect(x - 1, y - 1, 3, 3, col);
        dw_rect(x - 1, y - 1, 1, 1, 1);
    }
}

static void init_star(int i, int far) {
    sx[i] = (short)((rand_u() % 180) - 90);
    sy[i] = (short)((rand_u() % 120) - 60);
    if (sx[i] == 0 && sy[i] == 0) sx[i] = 17;
    sz[i] = (short)(far ? 56 : (6 + (rand_u() % 50)));
}

static void init_all(void) {
    int i, t;
    for (i = 0; i < NSTARS; i++) init_star(i, 0);
    lx = 36; ly = 44; ldx = 3; ldy = 2; lcol = 3; corners = 0;
    pipes_reset();
    for (i = 0; i < 4; i++) {
        px[0][i] = (short)(20 + (rand_u() % 140));
        py[0][i] = (short)(30 + (rand_u() % 80));
        vx[i] = (short)(((i & 1) ? 3 : -3) + (i - 1));
        vy[i] = (short)(((i & 2) ? 2 : -2) + ((i & 1) ? 1 : -1));
        if (vx[i] == 0) vx[i] = 2;
        if (vy[i] == 0) vy[i] = -2;
        for (t = 1; t < NMTR; t++) { px[t][i] = px[0][i]; py[t][i] = py[0][i]; }
    }
}

static void step_sim(void) {
    int i, t;
    int top_y = (fs_auto || hide_ui) ? gy0 : (gy0 + 14);
    int x_max = gx0 + gw - 4, y_max = gy0 + gh - 4;
    tick_n++;
    if (mode == 0) {
        for (i = 0; i < NSTARS; i++) {
            sz[i] -= 3;
            if (sz[i] <= 3) init_star(i, 1);
        }
    } else if (mode == 1) {
        int hit = 0;
        lx += ldx; ly += ldy;
        if (lx <= gx0 + 2) { lx = (short)(gx0 + 2); ldx = -ldx; hit++; }
        if (lx >= gx0 + gw - 58) { lx = (short)(gx0 + gw - 58); ldx = -ldx; hit++; }
        if (ly <= top_y + 2) { ly = (short)(top_y + 2); ldy = -ldy; hit++; }
        if (ly >= gy0 + gh - 24) { ly = (short)(gy0 + gh - 24); ldy = -ldy; hit++; }
        if (hit) {
            lcol = (short)((lcol == 3) ? 2 : 3);
            if (hit >= 2) corners++;
        }
    } else if (mode == 2) {
        if (p_hold > 0 || (tick_n & 1) == 0) pipes_step();
    } else {
        for (t = NMTR - 1; t > 0; t--) {
            for (i = 0; i < 4; i++) { px[t][i] = px[t - 1][i]; py[t][i] = py[t - 1][i]; }
        }
        for (i = 0; i < 4; i++) {
            px[0][i] += vx[i]; py[0][i] += vy[i];
            if (px[0][i] < gx0 + 2) { px[0][i] = (short)(gx0 + 2); vx[i] = -vx[i]; }
            if (px[0][i] > x_max) { px[0][i] = (short)x_max; vx[i] = -vx[i]; }
            if (py[0][i] < top_y + 2) { py[0][i] = (short)(top_y + 2); vy[i] = -vy[i]; }
            if (py[0][i] > y_max) { py[0][i] = (short)y_max; vy[i] = -vy[i]; }
        }
    }
}

static void render(void) {
    int i, t, no_bar = (fs_auto || hide_ui);
    int top_y = no_bar ? gy0 : (gy0 + 14);
    int cx = gx0 + (gw >> 1), cy = (top_y + gy0 + gh) >> 1;
    char cb[8];

    g_wx = fs_auto ? 0 : input.win_x;
    g_wy = fs_auto ? 0 : input.win_y;
    dl_pos = 0;
    fb_clip(g_wx + gx0, g_wy + gy0, gw, gh);
    dw_rect(gx0, gy0, gw, gh, 0);

    if (!no_bar) {
        dw_rect(gx0, gy0, gw, 14, 2);
        dw_btn(gx0 + 2,   gy0 + 1, 36, 12, "Stars", mode == 0);
        dw_btn(gx0 + 40,  gy0 + 1, 34, 12, "Logo",  mode == 1);
        dw_btn(gx0 + 76,  gy0 + 1, 42, 12, "Pipes", mode == 2);
        dw_btn(gx0 + 120, gy0 + 1, 34, 12, "Myst",  mode == 3);
        dw_btn(gx0 + 156, gy0 + 1, 20, 12, "Fs",    0);
    }

    if (mode == 0) {
        int sx_m = (gw > 200) ? 38 : 24;
        int sy_m = (gh > 140) ? 28 : 16;
        for (i = 0; i < NSTARS; i++) {
            int z = sz[i];
            int px0 = cx + (sx[i] * sx_m) / z;
            int py0 = cy + (sy[i] * sy_m) / z;
            if (px0 >= gx0 + 1 && px0 < gx0 + gw - 2 && py0 >= top_y + 1 && py0 < gy0 + gh - 2) {
                int c = (z < 18) ? 1 : ((z < 36) ? 3 : 2);
                int szp = (z < 16) ? 2 : 1;
                dw_rect(px0, py0, szp, szp, c);
            }
        }
    } else if (mode == 1) {
        dw_bevel(lx, ly, 56, 22, lcol, 1);
        dw_text(lx + 14, ly + 4, "UNOS", 1);
        dw_text(lx + 8, ly + 13, "Uzebox", 0);
        if (corners > 0) {
            dw_text(gx0 + 4, gy0 + gh - 10, "CRN:", 2);
            fmt_int(cb, (int)corners);
            dw_text(gx0 + 28, gy0 + gh - 10, cb, 1);
        }
    } else if (mode == 2) {
        int kx = (gw > 200) ? 12 : 8;
        int ky = (gh > 140) ? 4 : 3;
        int kz = (gh > 140) ? 10 : 6;
        for (i = 0; i < (int)p_cnt; i++) {
            int xy = (int)p_xy[i], zd = (int)p_zd[i];
            int gx_a = xy & 15, gy_a = (xy >> 4) & 15, gz_a = zd & 15;
            int d = (zd >> 4) & 7;
            int gx_b = gx_a + p_dx(d), gy_b = gy_a + p_dy(d), gz_b = gz_a + p_dz(d);
            int x0 = cx + (gx_a - gy_a) * kx;
            int y0 = cy + (gx_a + gy_a - 10) * ky - (gz_a - 3) * kz;
            int x1 = cx + (gx_b - gy_b) * kx;
            int y1 = cy + (gx_b + gy_b - 10) * ky - (gz_b - 3) * kz;
            int col = (int)(p_c[i] & 3);
            int jnt = (int)((p_c[i] >> 2) & 3);
            if (d >= 4) {
                dw_line(x0 - 2, y0, x1 - 2, y1, 0);
                dw_line(x0 + 2, y0, x1 + 2, y1, 0);
                dw_line(x0 - 1, y0, x1 - 1, y1, 1);
                dw_line(x0,     y0, x1,     y1, col);
                dw_line(x0 + 1, y0, x1 + 1, y1, col);
            } else {
                dw_line(x0, y0 - 2, x1, y1 - 2, 0);
                dw_line(x0, y0 + 2, x1, y1 + 2, 0);
                dw_line(x0, y0 - 1, x1, y1 - 1, 1);
                dw_line(x0, y0,     x1, y1,     col);
                dw_line(x0, y0 + 1, x1, y1 + 1, col);
            }
            if (jnt > 0) draw_joint(x0, y0, col, jnt == 2);
            if ((p_c[i] & 0x20) || i == (int)p_cnt - 1) draw_joint(x1, y1, col, 0);
        }
    } else {
        for (t = NMTR - 1; t >= 0; t--) {
            int col = (t < 2) ? 1 : ((t < 6) ? 3 : 2);
            for (i = 0; i < 4; i++) {
                int j = (i + 1) & 3;
                dw_line(px[t][i], py[t][i], px[t][j], py[t][j], col);
            }
        }
    }
    dl_flush();
}

int main(void) {
    mode = 2; /* Default to classic 3D Pipes! */
    hide_ui = 0; fs_auto = 0; tick_n = 0; rng_s = 0x71A3u;
    if (host_io(MBOX_BL6_PREF, 0, 0, 0) >= 20) fs_auto = input.buf[19];
    upd_bounds();
    init_all();

    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (host_io(MBOX_BL6_PREF, 0, 0, 0) >= 20) fs_auto = input.buf[19];
        upd_bounds();

        if (!fs_auto && (fl & 4) && (mb & 1)) {
            if (hide_ui) {
                hide_ui = 0;
            } else if (my >= gy0 && my < gy0 + 14) {
                if (mx < gx0 + 39) mode = 0;
                else if (mx < gx0 + 75) mode = 1;
                else if (mx < gx0 + 119) mode = 2;
                else if (mx < gx0 + 155) mode = 3;
                else {
                    input.buf[0] = 1;
                    host_io(MBOX_BL6_PREF, 1, 19, 1);
                    fs_auto = 1;
                    upd_bounds();
                }
            } else {
                mode = (unsigned char)((mode + 1) & 3);
            }
        }
        if (!fs_auto) {
            if (k >= '1' && k <= '4') mode = (unsigned char)(k - '1');
            else if (k == ' ') mode = (unsigned char)((mode + 1) & 3);
            else if (k == 'f' || k == 'F' || k == UOS_KEY_ENTER) {
                input.buf[0] = 1;
                host_io(MBOX_BL6_PREF, 1, 19, 1);
                fs_auto = 1;
                upd_bounds();
            } else if (k == UOS_KEY_ESC) hide_ui = 0;
        }
        if ((fl & 8) || !(fl & 1)) step_sim();
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
