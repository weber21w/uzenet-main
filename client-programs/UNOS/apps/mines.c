/* UNOS Embedded Minesweeper (MINES.UAP, kind=5, compiled w/ vmcc) */
#include "unos_app.h"

#define MW 8
#define MH 6
#define MN 48
#define MTOTAL 7
#define MC_MINE 0x80
#define MC_OPEN 0x40
#define MC_FLAG 0x20

static unsigned char grid[MN];
static unsigned char m_state, m_flags, m_open;
static unsigned short rng_s;

static void m_reset(unsigned int seed) {
    int i, r, c, dr, dc, placed = 0;
    for (i = 0; i < MN; i++) grid[i] = 0;
    rng_s = (unsigned short)(seed * 37 + 17);
    while (placed < MTOTAL) {
        int idx;
        rng_s = (unsigned short)(rng_s * 251 + 13);
        idx = (rng_s >> 4) % MN;
        if (!(grid[idx] & MC_MINE)) { grid[idx] |= MC_MINE; placed++; }
    }
    for (r = 0; r < MH; r++) {
        for (c = 0; c < MW; c++) {
            int idx = r * MW + c, n = 0;
            if (grid[idx] & MC_MINE) continue;
            for (dr = -1; dr <= 1; dr++) {
                for (dc = -1; dc <= 1; dc++) {
                    int nr = r + dr, nc = c + dc;
                    if (nr >= 0 && nr < MH && nc >= 0 && nc < MW && (grid[nr * MW + nc] & MC_MINE)) n++;
                }
            }
            grid[idx] = (unsigned char)n;
        }
    }
    m_state = 0; m_flags = 0; m_open = 0;
}

static void m_reveal(int idx) {
    unsigned char q[MN];
    int qh = 0, qt = 0, i;
    if (m_state || idx < 0 || idx >= MN) return;
    if (grid[idx] & (MC_OPEN | MC_FLAG)) return;
    if (grid[idx] & MC_MINE) {
        m_state = 2;
        for (i = 0; i < MN; i++) if (grid[i] & MC_MINE) grid[i] |= MC_OPEN;
        return;
    }
    q[qt++] = (unsigned char)idx;
    grid[idx] |= MC_OPEN;
    m_open++;
    while (qh < qt) {
        int cur = q[qh++], r, c, dr, dc;
        if ((grid[cur] & 15) != 0) continue;
        r = cur / MW; c = cur % MW;
        for (dr = -1; dr <= 1; dr++) {
            for (dc = -1; dc <= 1; dc++) {
                int nr = r + dr, nc = c + dc;
                if (nr >= 0 && nr < MH && nc >= 0 && nc < MW) {
                    int ni = nr * MW + nc;
                    if (!(grid[ni] & (MC_OPEN | MC_FLAG | MC_MINE))) {
                        grid[ni] |= MC_OPEN;
                        m_open++;
                        q[qt++] = (unsigned char)ni;
                    }
                }
            }
        }
    }
    if (m_open >= MN - MTOTAL) m_state = 1;
}

static void render(void) {
    char b[8], ch[2];
    int r, c;
    dw_begin();
    dw_bevel(12, 19, 36, 13, 0, 0);
    fmt_int(b, MTOTAL - m_flags);
    dw_text(24, 22, b, 1);
    dw_btn(76, 19, 32, 13, m_state == 1 ? "B)" : (m_state == 2 ? "X(" : ":)"), 0);
    dw_text(118, 22, "R:Flag", 0);
    ch[1] = 0;
    for (r = 0; r < MH; r++) {
        for (c = 0; c < MW; c++) {
            int gx = 16 + c * 19, gy = 36 + r * 14;
            unsigned char cell = grid[r * MW + c];
            if (cell & MC_OPEN) {
                dw_bevel(gx, gy, 18, 13, 1, 0);
                if (cell & MC_MINE) dw_rect(gx + 6, gy + 4, 6, 5, 0);
                else if (cell & 15) {
                    ch[0] = (char)('0' + (cell & 15));
                    dw_text(gx + 6, gy + 3, ch, (cell & 15) == 1 ? 3 : 0);
                }
            } else {
                dw_bevel(gx, gy, 18, 13, 2, 1);
                if (cell & MC_FLAG) { ch[0] = 'F'; dw_text(gx + 6, gy + 3, ch, 3); }
            }
        }
    }
    dl_flush();
}

int main(void) {
    m_reset(1);
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (k == 'r' || k == 'R' || k == UOS_KEY_ENTER) {
            m_reset((unsigned int)input.ctl[3] + 1);
        } else if ((fl & 4) && (mb & 3)) {
            if ((mb & 1) && my >= 19 && my < 32 && mx >= 76 && mx < 108) {
                m_reset((unsigned int)input.ctl[3] + 1);
            } else if (my >= 36 && mx >= 16) {
                int col = (mx - 16) / 19, row = (my - 36) / 14;
                if (col < MW && row < MH) {
                    int idx = row * MW + col;
                    if (mb & 2) {
                        if (!m_state && !(grid[idx] & MC_OPEN)) {
                            if (grid[idx] & MC_FLAG) { grid[idx] &= (unsigned char)~MC_FLAG; if (m_flags) m_flags--; }
                            else if (m_flags < MTOTAL) { grid[idx] |= MC_FLAG; m_flags++; }
                        }
                    } else {
                        m_reveal(idx);
                    }
                }
            }
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
