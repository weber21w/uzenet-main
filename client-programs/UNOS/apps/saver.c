/* UNOS Multi-Mode Screen Saver (SAVER.UAP, kind=5, compiled w/ vmcc)
 * 4 Classic Retro Modes: 3D Starfield, Bouncing UNOS Logo, 3D Pipes, Mystify Polygons!
 * Click top tabs or press 1-4 / Space to switch modes. Uses APP_ST_WANT_TICK! */
#include "unos_app.h"

#define NSTARS 28
#define NMTR   4
#define PGX    9
#define PGY    9
#define PGZ    6
#define NPIPE  56

static unsigned char mode, hide_ui;
static short tick_n;
static unsigned short rng_s;

/* Mode 0: 3D Starfield */
static short sx[NSTARS], sy[NSTARS], sz[NSTARS];
/* Mode 1: Bouncing UNOS Logo */
static short lx, ly, ldx, ldy, lcol, corners;
/* Mode 2: 3D Isometric Pipes */
static unsigned char p_occ[64];
static unsigned char p_x[NPIPE], p_y[NPIPE], p_z[NPIPE], p_d[NPIPE], p_c[NPIPE];
static unsigned char p_cnt, p_cx, p_cy, p_cz, p_cd, p_col, p_run, p_hold, p_need_start;
/* Mode 3: Mystify Polygons (4 vertices x 4 trails) */
static short px[NMTR][4], py[NMTR][4], vx[4], vy[4];

static int rand_u(void) {
    rng_s = (unsigned short)(rng_s * 25173 + 13849);
    return (int)((rng_s >> 8) & 255);
}

static int p_idx(int x, int y, int z) {
    return (z * PGY + y) * PGX + x;
}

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
    p_run = 0;
    p_need_start = 1;
    for (tries = 0; tries < 24; tries++) {
        x = rand_u() % PGX;
        y = rand_u() % PGY;
        z = rand_u() % PGZ;
        if (!p_is_occ(x, y, z)) {
            p_cx = (unsigned char)x;
            p_cy = (unsigned char)y;
            p_cz = (unsigned char)z;
            p_cd = (unsigned char)(rand_u() % 6);
            p_set_occ(x, y, z);
            return;
        }
    }
    p_hold = 14;
}

static void pipes_reset(void) {
    int i;
    for (i = 0; i < 64; i++) p_occ[i] = 0;
    p_cnt = 0;
    p_hold = 0;
    p_col = 2;
    pipes_spawn();
}

static void pipes_step(void) {
    int d, nx, ny, nz, nd, cands[6], ncand, i, jnt;
    if (p_hold > 0) {
        p_hold--;
        if (p_hold == 0) pipes_reset();
        return;
    }
    if (p_cnt >= NPIPE) {
        p_hold = 16;
        return;
    }
    nd = -1;
    if (p_run > 0 && p_run < 12 && (rand_u() & 7) < 3) {
        nx = (int)p_cx + p_dx((int)p_cd);
        ny = (int)p_cy + p_dy((int)p_cd);
        nz = (int)p_cz + p_dz((int)p_cd);
        if (!p_is_occ(nx, ny, nz)) nd = (int)p_cd;
    }
    if (nd < 0) {
        ncand = 0;
        for (d = 0; d < 6; d++) {
            if (p_run > 0 && (d ^ 1) == (int)p_cd) continue;
            nx = (int)p_cx + p_dx(d);
            ny = (int)p_cy + p_dy(d);
            nz = (int)p_cz + p_dz(d);
            if (!p_is_occ(nx, ny, nz)) cands[ncand++] = d;
        }
        if (ncand == 0 || p_run >= 14) {
            if (p_cnt > 0) p_c[p_cnt - 1] = (unsigned char)(p_c[p_cnt - 1] | 0x20);
            pipes_spawn();
            return;
        }
        nd = cands[rand_u() % ncand];
    }
    jnt = 0;
    if (p_need_start) {
        jnt = 1;
        p_need_start = 0;
    } else if (nd != (int)p_cd) {
        jnt = ((rand_u() % 5) == 0) ? 2 : 1;
    }
    i = (int)p_cnt;
    p_x[i] = p_cx;
    p_y[i] = p_cy;
    p_z[i] = p_cz;
    p_d[i] = (unsigned char)nd;
    p_c[i] = (unsigned char)(p_col | (jnt << 2));
    p_cnt++;
    p_cx = (unsigned char)((int)p_cx + p_dx(nd));
    p_cy = (unsigned char)((int)p_cy + p_dy(nd));
    p_cz = (unsigned char)((int)p_cz + p_dz(nd));
    p_cd = (unsigned char)nd;
    p_set_occ((int)p_cx, (int)p_cy, (int)p_cz);
    p_run++;
}

static void draw_joint(int x, int y, int col, int big) {
    if (big) {
        dw_circle(x, y, 4, 0, 1);
        dw_circle(x, y, 3, col, 0);
        dw_rect(x - 2, y - 2, 2, 2, 1);
    } else {
        dw_circle(x, y, 3, 0, 1);
        dw_circle(x, y, 2, col, 0);
        dw_rect(x - 1, y - 1, 2, 1, 1);
    }
}

static void init_star(int i, int far_only) {
    sx[i] = (short)(rand_u() - 128);
    sy[i] = (short)(((rand_u() - 128) * 3) >> 2);
    if (sx[i] > -8 && sx[i] < 8 && sy[i] > -8 && sy[i] < 8) sx[i] = 28;
    sz[i] = (short)(far_only ? (48 + (rand_u() & 15)) : (10 + (rand_u() % 54)));
}

static void init_all(void) {
    int i, t;
    for (i = 0; i < NSTARS; i++) init_star(i, 0);
    lx = 54; ly = 56; ldx = 3; ldy = 2; lcol = 3; corners = 0;
    pipes_reset();
    for (i = 0; i < 4; i++) {
        px[0][i] = (short)(20 + (rand_u() % 140));
        py[0][i] = (short)(32 + (rand_u() % 76));
        vx[i] = (short)((rand_u() & 1) ? (2 + (i & 1)) : -(2 + (i & 1)));
        vy[i] = (short)((rand_u() & 2) ? (2 + ((i + 1) & 1)) : -(2 + ((i + 1) & 1)));
        for (t = 1; t < NMTR; t++) { px[t][i] = px[0][i]; py[t][i] = py[0][i]; }
    }
}

static void step_sim(void) {
    int i, t;
    tick_n++;
    if (mode == 0) {
        for (i = 0; i < NSTARS; i++) {
            sz[i] -= 3;
            if (sz[i] <= 3) init_star(i, 1);
        }
    } else if (mode == 1) {
        int hit = 0;
        lx += ldx; ly += ldy;
        if (lx <= 8) { lx = 8; ldx = -ldx; hit++; }
        if (lx >= 122) { lx = 122; ldx = -ldx; hit++; }
        if (ly <= (hide_ui ? 20 : 32)) { ly = (short)(hide_ui ? 20 : 32); ldy = -ldy; hit++; }
        if (ly >= 98) { ly = 98; ldy = -ldy; hit++; }
        if (hit) {
            lcol = (short)((lcol == 3) ? 2 : 3);
            if (hit >= 2) corners++;
        }
    } else if (mode == 2) {
        pipes_step();
        if (p_hold == 0 && p_cnt < NPIPE) pipes_step();
    } else {
        for (t = NMTR - 1; t > 0; t--) {
            for (i = 0; i < 4; i++) { px[t][i] = px[t - 1][i]; py[t][i] = py[t - 1][i]; }
        }
        for (i = 0; i < 4; i++) {
            px[0][i] += vx[i]; py[0][i] += vy[i];
            if (px[0][i] < 8) { px[0][i] = 8; vx[i] = -vx[i]; }
            if (px[0][i] > 176) { px[0][i] = 176; vx[i] = -vx[i]; }
            if (py[0][i] < (hide_ui ? 20 : 32)) { py[0][i] = (short)(hide_ui ? 20 : 32); vy[i] = -vy[i]; }
            if (py[0][i] > 119) { py[0][i] = 119; vy[i] = -vy[i]; }
        }
    }
}

static void render(void) {
    int i, t, top_y = hide_ui ? 16 : 30;
    char cb[8];
    dw_begin();
    /* Black space backdrop */
    dw_rect(4, 16, 178, 108, 0);

    if (!hide_ui) {
        dw_rect(4, 16, 178, 14, 2);
        dw_btn(6,  17, 36, 12, "Stars", mode == 0);
        dw_btn(44, 17, 34, 12, "Logo",  mode == 1);
        dw_btn(80, 17, 42, 12, "Pipes", mode == 2);
        dw_btn(124, 17, 34, 12, "Myst", mode == 3);
        dw_btn(160, 17, 20, 12, "Fs", 0);
    }

    if (mode == 0) {
        int cx = 93, cy = (top_y + 124) >> 1;
        for (i = 0; i < NSTARS; i++) {
            int z = sz[i];
            int px0 = cx + (sx[i] * 24) / z;
            int py0 = cy + (sy[i] * 16) / z;
            if (px0 >= 6 && px0 < 179 && py0 >= top_y + 1 && py0 < 122) {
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
            dw_text(8, 115, "CRN:", 2);
            fmt_int(cb, (int)corners);
            dw_text(32, 115, cb, 1);
        }
    } else if (mode == 2) {
        int base_y = hide_ui ? 66 : 73;
        for (i = 0; i < (int)p_cnt; i++) {
            int gx0 = (int)p_x[i], gy0 = (int)p_y[i], gz0 = (int)p_z[i];
            int d = (int)p_d[i];
            int gx1 = gx0 + p_dx(d), gy1 = gy0 + p_dy(d), gz1 = gz0 + p_dz(d);
            int x0 = 93 + (gx0 - gy0) * 9;
            int y0 = base_y + (gx0 + gy0) * 3 - gz0 * 7;
            int x1 = 93 + (gx1 - gy1) * 9;
            int y1 = base_y + (gx1 + gy1) * 3 - gz1 * 7;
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
            int col = (t == 0) ? 1 : ((t == 1) ? 3 : 2);
            for (i = 0; i < 4; i++) {
                int j = (i + 1) & 3;
                dw_line(px[t][i], py[t][i], px[t][j], py[t][j], col);
            }
        }
    }
    dl_flush();
}

int main(void) {
    mode = 0; hide_ui = 0; tick_n = 0; rng_s = 0x71A3u;
    init_all();
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if ((fl & 4) && (mb & 1)) {
            if (hide_ui) {
                hide_ui = 0;
            } else if (my >= 16 && my < 30) {
                if (mx < 43) mode = 0;
                else if (mx < 79) mode = 1;
                else if (mx < 123) mode = 2;
                else if (mx < 159) mode = 3;
                else hide_ui = 1;
            } else {
                mode = (unsigned char)((mode + 1) & 3);
            }
        }
        if (k >= '1' && k <= '4') mode = (unsigned char)(k - '1');
        else if (k == ' ') mode = (unsigned char)((mode + 1) & 3);
        else if (k == 'f' || k == 'F' || k == UOS_KEY_ENTER) hide_ui = (unsigned char)(!hide_ui);
        else if (k == UOS_KEY_ESC) hide_ui = 0;
        step_sim();
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
