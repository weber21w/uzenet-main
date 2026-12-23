/* UNOS Multi-Mode Screen Saver (SAVER.UAP, kind=5, compiled w/ vmcc)
 * 4 Classic Retro Modes: 3D Starfield, Bouncing UNOS Logo, Matrix Rain, Mystify Polygons!
 * Click top tabs or press 1-4 / Space to switch modes. Uses APP_ST_WANT_TICK! */
#include "unos_app.h"

#define NSTARS 28
#define NCOLS  22
#define NMTR   4

static unsigned char mode, hide_ui;
static short tick_n;
static unsigned short rng_s;

/* Mode 0: 3D Starfield */
static short sx[NSTARS], sy[NSTARS], sz[NSTARS];
/* Mode 1: Bouncing UNOS Logo */
static short lx, ly, ldx, ldy, lcol, corners;
/* Mode 2: Matrix Rain */
static short my_y[NCOLS];
static unsigned char my_spd[NCOLS], my_len[NCOLS];
/* Mode 3: Mystify Polygons (4 vertices x 4 trails) */
static short px[NMTR][4], py[NMTR][4], vx[4], vy[4];

static int rand_u(void) {
    rng_s = (unsigned short)(rng_s * 25173 + 13849);
    return (int)((rng_s >> 8) & 255);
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
    for (i = 0; i < NCOLS; i++) {
        my_y[i] = (short)(32 + (rand_u() % 96));
        my_spd[i] = (unsigned char)(3 + (rand_u() & 3));
        my_len[i] = (unsigned char)(4 + (rand_u() & 3));
    }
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
        for (i = 0; i < NCOLS; i++) {
            my_y[i] += (short)my_spd[i];
            if (my_y[i] > 140) {
                my_y[i] = (short)(-(rand_u() & 31));
                my_spd[i] = (unsigned char)(3 + (rand_u() & 3));
            }
        }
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
    char ch[2], cb[8];
    dw_begin();
    /* Black space backdrop */
    dw_rect(4, 16, 178, 108, 0);

    if (!hide_ui) {
        dw_rect(4, 16, 178, 14, 2);
        dw_btn(6,  17, 36, 12, "Stars", mode == 0);
        dw_btn(44, 17, 34, 12, "Logo",  mode == 1);
        dw_btn(80, 17, 42, 12, "Matrix", mode == 2);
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
        ch[1] = 0;
        for (i = 0; i < NCOLS; i++) {
            int gx = 6 + i * 8;
            int head = my_y[i];
            int k;
            for (k = 0; k < (int)my_len[i]; k++) {
                int gy = head - k * 8;
                if (gy >= top_y && gy < 117) {
                    int g = ((tick_n >> 1) + i * 7 + k * 13) & 31;
                    ch[0] = (char)((g < 10) ? ('0' + g) : ('A' + g - 10));
                    dw_text(gx, gy, ch, (k == 0) ? 1 : ((k < 3) ? 3 : 2));
                }
            }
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
