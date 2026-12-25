/*
 * UNOS Uzebox Sprite & Tile Studio (SPRITE.UAP, kind=5, compiled w/ vmcc)
 * 8x8 (4 animation frames) & 16x16 pixel-art editor in the 4+4 UNOS palette,
 * click/drag painting, live animated 2x preview, Flip/Clear, and 1-click
 * Export to C PROGMEM array (SPRITE.H in U:/ for UZEIDE!).
 */
#include "unos_app.h"

static unsigned char pix[256]; /* 4 frames x 8x8 OR 1 frame x 16x16 */
static char outb[384], st[24];
static unsigned char col, frm, m16, anim, atick, afrm;

static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }
static void scat(char *d, const char *s, int cap) { int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < cap) d[i++] = s[j++]; d[i] = 0; }
static void hex2(char *d, int v) {
    const char *h = "0123456789ABCDEF";
    d[0] = '0'; d[1] = 'x'; d[2] = h[(v >> 4) & 15]; d[3] = h[v & 15]; d[4] = 0;
}

static void seed_demo(void) {
    /* Cute Uzebox spaceship / alien 8x8 demo across 4 frames */
    static const unsigned char d[8] = { 0x18, 0x3C, 0x7E, 0xDB, 0xFF, 0x5A, 0x81, 0x42 };
    int f, y, x;
    for (f = 0; f < 4; f++) {
        for (y = 0; y < 8; y++) {
            unsigned char r = d[(y + (f & 1)) & 7];
            for (x = 0; x < 8; x++) {
                int bit = (r >> (7 - x)) & 1;
                pix[f * 64 + y * 8 + x] = (unsigned char)(bit ? ((y == 3 && (x == 2 || x == 5)) ? 1 : (f == 2 ? 0 : 3)) : 1);
            }
        }
    }
    scpy(st, "Ready: click/drag to draw", 23);
}

static void export_c(void) {
    int y, x, off, k, n;
    char hx[6];
    outb[0] = 0;
    scat(outb, "/* UNOS Sprite Studio */\n", 380);
    if (m16) {
        scat(outb, "const uint8_t spr16[64] PROGMEM={\n", 380);
        for (y = 0; y < 16; y++) {
            for (x = 0; x < 16; x += 4) {
                int v = (pix[y * 16 + x] & 3) | ((pix[y * 16 + x + 1] & 3) << 2) |
                        ((pix[y * 16 + x + 2] & 3) << 4) | ((pix[y * 16 + x + 3] & 3) << 6);
                hex2(hx, v); scat(outb, hx, 380); scat(outb, ",", 380);
            }
            scat(outb, "\n", 380);
        }
    } else {
        scat(outb, "const uint8_t spr8[16] PROGMEM={\n", 380);
        for (y = 0; y < 8; y++) {
            for (x = 0; x < 8; x += 4) {
                int b = frm * 64 + y * 8 + x;
                int v = (pix[b] & 3) | ((pix[b + 1] & 3) << 2) |
                        ((pix[b + 2] & 3) << 4) | ((pix[b + 3] & 3) << 6);
                hex2(hx, v); scat(outb, hx, 380); scat(outb, ",", 380);
            }
            scat(outb, "\n", 380);
        }
    }
    scat(outb, "};\n", 380);
    n = 0; while (outb[n]) n++;
    for (off = 0; off < n; off += 48) {
        int c = (n - off > 48) ? 48 : (n - off);
        for (k = 0; k < c; k++) input.buf[k] = (unsigned char)outb[off + k];
        host_io(MBOX_FILE_WRITE, c, off, c);
    }
    host_io(MBOX_FILE_WRITE, 0, n, scpy((char *)input.buf, "SPRITE.H", 12));
    scpy(st, "Saved U:/SPRITE.H!", 23);
    input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 15, 1);
    host_io(MBOX_BL6_PREF, 1, 22, scpy((char *)input.buf, "Exported U:/SPRITE.H", 20));
}

static void flip_h(void) {
    int sz = m16 ? 16 : 8, base = m16 ? 0 : (frm * 64), y, x;
    for (y = 0; y < sz; y++) {
        for (x = 0; x < (sz >> 1); x++) {
            int a = base + y * sz + x, b = base + y * sz + (sz - 1 - x);
            unsigned char t = pix[a]; pix[a] = pix[b]; pix[b] = t;
        }
    }
}

void main(void) {
    col = 3; frm = 0; m16 = 0; anim = 1;
    seed_demo();

    for (;;) {
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        int sz = m16 ? 16 : 8, cs = m16 ? 4 : 8, base = m16 ? 0 : (frm * 64);
        int x, y;

        if ((input.flags & 8) && anim && !m16) {
            if (++atick >= 8) { atick = 0; afrm = (unsigned char)((afrm + 1) & 3); }
        }

        if ((input.flags & 4) && (mb & 5)) {
            if (mx >= 8 && mx < 72 && my >= 33 && my < 97) {
                int gx = (mx - 8) / cs, gy = (my - 33) / cs;
                if (gx >= 0 && gx < sz && gy >= 0 && gy < sz) pix[base + gy * sz + gx] = col;
            } else if (mb & 1) {
                if (my >= 17 && my < 29) {
                    if (mx < 38) { m16 ^= 1; scpy(st, m16 ? "16x16 Tile Mode" : "8x8 4-Frame Mode", 23); }
                    else if (mx < 70) { anim ^= 1; }
                    else if (mx < 104) flip_h();
                    else if (mx < 136) {
                        int n = m16 ? 256 : 64, i;
                        for (i = 0; i < n; i++) pix[base + i] = 1;
                        scpy(st, "Canvas cleared", 23);
                    } else export_c();
                } else if (my >= 34 && my < 50 && mx >= 80 && mx < 176) {
                    int c = (mx - 80) / 24;
                    if (c >= 0 && c < 4) col = (unsigned char)c;
                } else if (!m16 && my >= 54 && my < 68 && mx >= 80 && mx < 176) {
                    int f = (mx - 80) / 24;
                    if (f >= 0 && f < 4) frm = (unsigned char)f;
                }
            }
        }

        dw_begin();
        dw_rect(6, 17, 174, 13, 3);
        dw_btn(6,   17, 32, 12, m16 ? "16x" : "8x8", m16);
        dw_btn(40,  17, 30, 12, anim ? "Stp" : "Ply", anim);
        dw_btn(72,  17, 30, 12, "Flp", 0);
        dw_btn(104, 17, 30, 12, "Clr", 0);
        dw_btn(136, 17, 44, 12, "ExpC", 1);

        /* Canvas 64x64 */
        dw_bevel(7, 32, 66, 66, 1, 0);
        for (y = 0; y < sz; y++) {
            for (x = 0; x < sz; x++) {
                dw_rect(8 + x * cs, 33 + y * cs, cs, cs, (int)pix[base + y * sz + x]);
            }
        }

        /* Palette swatches (0..3) */
        for (x = 0; x < 4; x++) {
            dw_bevel(80 + x * 24, 34, 22, 14, x, (x != col));
            if (x == col) dw_text(87 + x * 24, 37, "*", x == 1 ? 0 : 1);
        }

        /* Frame buttons F1..F4 */
        if (!m16) {
            char fl[3]; fl[0] = 'F'; fl[2] = 0;
            for (x = 0; x < 4; x++) {
                fl[1] = (char)('1' + x);
                dw_btn(80 + x * 24, 54, 22, 12, fl, x == frm);
            }
        } else {
            dw_text(80, 56, "16x16 Meta-Tile", 3);
        }

        /* Live 2x animated preview box */
        dw_text(80, 70, "Preview:", 0);
        dw_bevel(128, 70, 36, 36, 1, 0);
        {
            int pf = m16 ? 0 : (anim ? afrm : frm);
            int pb = m16 ? 0 : (pf * 64);
            int ps = m16 ? 2 : 4;
            for (y = 0; y < sz; y++)
                for (x = 0; x < sz; x++)
                    dw_rect(130 + x * ps, 72 + y * ps, ps, ps, (int)pix[pb + y * sz + x]);
        }

        dw_text(8, 102, st, 3);
        dw_text(8, 112, "Export -> U:/SPRITE.H", 0);
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | (anim ? APP_ST_WANT_TICK : 0));
        __yield();
    }
}
