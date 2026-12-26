/*
 * mb_bot_vm.c - MegaBomber 32-bit Coprocessor VM: Bot AI + SNES 8-Voice Sequencer.
 *
 * Compiled by vmcc.py into data/COPROC_AUDIO.DAT and loaded ONCE into ESP8266
 * DRAM Slot 0/1 (fits comfortably inside the 12 KiB online arena!).
 *
 * Dispatch via mb_bot_req.bot.cmd (offset 0):
 *   MB_VM_CMD_BOT (0)       : 4-player deterministic Bot AI -> MbBotVmResp (12 B)
 *   MB_VM_CMD_SEQ_STEP (1)  : Step 8-voice SNES BRR4 music + 4-ch SFX/Voice via
 *                             COPROC_VM_SYS_APU_WRITE -> MbSeqVmResp (8 B)
 *   MB_VM_CMD_SEQ_RESET (2) : Silence voices 0..7 + reset channel cache -> MbSeqVmResp (8 B)
 */
#include "vmcc.h"
#include "mb_bot_vm_abi.h"

union MbVmReq  mb_bot_req;
union MbVmResp mb_bot_resp;

#define BREQ  (mb_bot_req.bot)
#define BRESP (mb_bot_resp.bot)

static unsigned char bfs_qidx[64];                /* 4-byte aligned; also seq_wb[64] during SEQ cmds */
static unsigned char bfs_qxy[64];                 /* (qy << 4) | qx */
static unsigned char grid[MB_VM_ARENA_CELLS];
static unsigned char danger[MB_VM_ARENA_CELLS];
static unsigned char bomb_at[MB_VM_ARENA_CELLS];
static unsigned char bfs_seen[MB_VM_ARENA_CELLS];
static unsigned char bfs_meta[MB_VM_ARENA_CELLS]; /* (fdir << 4) | dist */
static unsigned char esc_bits[24];                /* 165-bit virtual-bomb blast mask */
static unsigned char b_eff_timer[MB_VM_MAX_BOMBS];
static unsigned char own_bombs[MB_VM_MAX_PLAYERS];
static unsigned char ghost_target[MB_VM_MAX_PLAYERS];
static unsigned char bfs_gen;

/* Persistent 8-voice SNES Flash-streaming sequencer state */
static unsigned char  seq_ch_slot[8];
static unsigned char  seq_ch_vol[8];
static unsigned short seq_ch_pitch[8];
static unsigned char  seq_sfx_rr;
static unsigned char  seq_is_pregame;
static unsigned char  seq_playing;
static unsigned char  seq_wait;
static unsigned char  seq_tempo_delta;
static unsigned int   seq_flash_base;
static unsigned short seq_pos;
static unsigned short seq_len;
static unsigned short seq_loop_off;
static unsigned short seq_fbuf_off;
static unsigned short seq_fbuf_len;
static unsigned int   seq_tick_acc;
static unsigned char  seq_fbuf[128];
static unsigned int   seq_apu_buf[32];

static const signed char k_dx[4] = { 0, 0, -1, 1 };
static const signed char k_dy[4] = { -1, 1, 0, 0 };
static const signed char k_didx[4] = { -15, 15, -1, 1 };
static const unsigned short k_btn[4] = { MB_VBTN_UP, MB_VBTN_DOWN, MB_VBTN_LEFT, MB_VBTN_RIGHT };
static const unsigned char k_opp[4] = { 1, 0, 3, 2 };

#define ST_UP       1
#define ST_DOWN     2
#define ST_LEFT     4
#define ST_RIGHT    8
#define ST_THROWN   16
#define ST_CARRIED  64
#define ST_STUNNED  128
#define ST_EXPLODE  128
#define ST_DYING    255

#define AT_TEAM2    32
#define AT_GLOVE    64
#define AT_BOOT     128
#define AT2_GHOST   128

static unsigned int g_rng;

#define OOB(x, y) ((unsigned)(x) >= 15u || (unsigned)(y) >= 11u)
#define CONV_DIR(c) (((c) >= MB_VCELL_CONV_U && (c) <= MB_VCELL_CONV_R) ? (int)((c) - MB_VCELL_CONV_U) : 255)
#define BREQ_DIFF() ((int)(BREQ.diff_np & 3))
#define BREQ_NP()   ((int)((BREQ.diff_np >> 2) & 7))

static unsigned int next_rng(void) {
    g_rng = (g_rng * 1103515245u + 12345u) & 0x7FFFFFFFu;
    return (g_rng >> 16) & 0x7FFFu;
}

static int is_live_ally(int p, int o) {
    if (p == o || !(BREQ.flags & MB_VREQ_TEAM)) return 0;
    if ((BREQ.players[p].attrb & AT_TEAM2) != (BREQ.players[o].attrb & AT_TEAM2)) return 0;
    struct MbBotVmPlayer *po = &BREQ.players[o];
    return !(po->x == 255 || po->state == ST_DYING || (po->attrb2 & AT2_GHOST));
}

static int is_live_enemy(int p, int o) {
    if (p == o) return 0;
    if ((BREQ.flags & MB_VREQ_TEAM) &&
        ((BREQ.players[p].attrb & AT_TEAM2) == (BREQ.players[o].attrb & AT_TEAM2)))
        return 0;
    struct MbBotVmPlayer *po = &BREQ.players[o];
    return !(po->x == 255 || po->state == ST_DYING || (po->attrb2 & AT2_GHOST));
}

static int facing_dir(unsigned char st) {
    if (st & ST_UP) return 0;
    if (st & ST_LEFT) return 2;
    if (st & ST_RIGHT) return 3;
    return 1;
}

static unsigned char next_bfs_gen(void) {
    if (++bfs_gen == 0) {
        memset(bfs_seen, 0, MB_VM_ARENA_CELLS);
        bfs_gen = 1;
    }
    return bfs_gen;
}

static void unpack_grid_and_danger(void) {
    int i, b, d, r, x, y, idx;
    for (i = 0; i < 82; i++) {
        unsigned char packed = BREQ.cells[i];
        int i2 = i << 1;
        unsigned char c0 = (unsigned char)(packed & 15);
        unsigned char c1 = (unsigned char)(packed >> 4);
        grid[i2] = c0; grid[i2 + 1] = c1;
        danger[i2] = (c0 == MB_VCELL_FIRE) ? 0 : 255;
        danger[i2 + 1] = (c1 == MB_VCELL_FIRE) ? 0 : 255;
        bomb_at[i2] = 255; bomb_at[i2 + 1] = 255;
    }
    unsigned char cl = (unsigned char)(BREQ.cells[82] & 15);
    grid[164] = cl;
    danger[164] = (cl == MB_VCELL_FIRE) ? 0 : 255;
    bomb_at[164] = 255;

    if (BREQ.drop_idx < MB_VM_ARENA_CELLS) {
        grid[BREQ.drop_idx] = MB_VCELL_FIRE;
        danger[BREQ.drop_idx] = 0;
    }
    memset(own_bombs, 0, 4);

    int nb = BREQ.num_bombs;
    if (nb > MB_VM_MAX_BOMBS) nb = MB_VM_MAX_BOMBS;

    for (b = 0; b < nb; b++) {
        struct MbBotVmBomb *bm = &BREQ.bombs[b];
        unsigned char bx = bm->cx, by = bm->cy, bst = bm->state;
        unsigned char own = bm->range_owner & 15;
        if (own < 4) own_bombs[own]++;
        if (bx < 15 && by < 11 && !(bst & ST_CARRIED)) {
            int bi = by * 15 + bx;
            bomb_at[bi] = (unsigned char)b;
            if (grid[bi] < MB_VCELL_SOFT && !(bst & ST_THROWN) && CONV_DIR(grid[bi]) == 255)
                grid[bi] = MB_VCELL_BOMB;
        }
        b_eff_timer[b] = (bst & ST_EXPLODE) ? 0 : (bm->timer < 250 ? bm->timer : 250);
    }

    if (nb >= 2) {
        int pass;
        for (pass = 0; pass < 4; pass++) {
            int changed = 0;
            for (b = 0; b < nb; b++) {
                struct MbBotVmBomb *bm = &BREQ.bombs[b];
                unsigned char bx = bm->cx, by = bm->cy;
                if (bx >= 15 || by >= 11 || (bm->state & ST_CARRIED)) continue;
                int rng = (bm->range_owner >> 4) & 15;
                if (rng < 1) rng = 1;
                unsigned char t = b_eff_timer[b];
                int bidx = by * 15 + bx;
                for (d = 0; d < 4; d++) {
                    x = bx; y = by; idx = bidx;
                    for (r = 1; r <= rng; r++) {
                        x += k_dx[d]; y += k_dy[d]; idx += k_didx[d];
                        if (OOB(x, y)) break;
                        unsigned char c = grid[idx];
                        if (c == MB_VCELL_HARD || c == MB_VCELL_SOFT) break;
                        unsigned char ob = bomb_at[idx];
                        if (ob < nb && b_eff_timer[ob] > t) {
                            b_eff_timer[ob] = t;
                            changed = 1;
                        }
                        if (c == MB_VCELL_BOMB) break;
                    }
                }
            }
            if (!changed) break;
        }
    }

    unsigned char oil_min = 255;
    for (b = 0; b < nb; b++) {
        struct MbBotVmBomb *bm = &BREQ.bombs[b];
        unsigned char bx = bm->cx, by = bm->cy, bst = bm->state;
        if (bx >= 15 || by >= 11 || (bst & ST_CARRIED)) continue;
        int rng = (bm->range_owner >> 4) & 15;
        if (rng < 1) rng = 1;
        unsigned char t = b_eff_timer[b];
        int bidx = by * 15 + bx;
        if (t < danger[bidx]) danger[bidx] = t;
        if (grid[bidx] == MB_VCELL_OIL && t < oil_min) oil_min = t;

        for (d = 0; d < 4; d++) {
            x = bx; y = by; idx = bidx;
            for (r = 1; r <= rng; r++) {
                x += k_dx[d]; y += k_dy[d]; idx += k_didx[d];
                if (OOB(x, y)) break;
                unsigned char c = grid[idx];
                if (c == MB_VCELL_HARD) break;
                if (t < danger[idx]) danger[idx] = t;
                if (c == MB_VCELL_OIL && t < oil_min) oil_min = t;
                if (c == MB_VCELL_SOFT || c == MB_VCELL_BOMB) break;
            }
        }

        if (!(bst & (ST_EXPLODE | ST_THROWN))) {
            int bconv = CONV_DIR(grid[bidx]);
            if (bconv < 4 || (bst & 15)) {
                int md = (bconv < 4) ? bconv : facing_dir(bst);
                unsigned char mt = (t < 32) ? t : 32;
                x = bx; y = by; idx = bidx;
                for (r = 1; r <= 4; r++) {
                    x += k_dx[md]; y += k_dy[md]; idx += k_didx[md];
                    if (OOB(x, y) || grid[idx] >= MB_VCELL_SOFT || bomb_at[idx] < nb) break;
                    if (mt < danger[idx]) danger[idx] = mt;
                    for (d = 0; d < 4; d++) {
                        int sx = x + k_dx[d], sy = y + k_dy[d];
                        if (!OOB(sx, sy)) {
                            int si = idx + k_didx[d];
                            if (grid[si] < MB_VCELL_SOFT && mt + 10 < danger[si])
                                danger[si] = (unsigned char)(mt + 10);
                        }
                    }
                    int next_c = CONV_DIR(grid[idx]);
                    if (bconv < 4) {
                        if (next_c < 4) md = next_c;
                        else break;
                    }
                }
            }
        }
    }
    for (b = 0; b < nb; b++) {
        struct MbBotVmBomb *bm = &BREQ.bombs[b];
        if (bm->cx < 15 && bm->cy < 11 && !(bm->state & (ST_CARRIED | ST_THROWN))) {
            int bi = bm->cy * 15 + bm->cx;
            if (grid[bi] < MB_VCELL_SOFT) grid[bi] = MB_VCELL_BOMB;
        }
    }

    if ((BREQ.flags & MB_VREQ_OIL_RING) && oil_min < 255) {
        for (i = 0; i < MB_VM_ARENA_CELLS; i++) {
            if (grid[i] == MB_VCELL_OIL && oil_min < danger[i]) danger[i] = oil_min;
        }
    }
}

/* Shared escape BFS:
 *   use_esc = 1 -> virtual-bomb escape check (depth <= 5, margin 26, avoids esc_bits, returns dir 0..3 or 255)
 *   use_esc = 0 -> active danger escape (depth <= 7, margin 16, tracks best fallback, returns dir 0..3 or 255)
 */
static int bfs_escape(int sx, int sy, int start, int cur_dir, int frames_per_tile, int use_esc) {
    unsigned char bg = next_bfs_gen();
    bfs_seen[start] = bg;
    bfs_meta[start] = 0xF0;
    bfs_qidx[0] = (unsigned char)start;
    bfs_qxy[0] = (unsigned char)((sy << 4) | sx);
    int head = 0, tail = 1;
    int max_cd = use_esc ? 5 : 7;
    int margin = use_esc ? 26 : 16;
    int fallback_dir = 255, fallback_score = -10000;
    int d;

    while (head < tail) {
        int qi = bfs_qidx[head];
        int xy = bfs_qxy[head++];
        int qx = xy & 15, qy = xy >> 4;
        int meta = bfs_meta[qi];
        int cd = meta & 15;
        if (cd >= max_cd) continue;
        int nd = cd + 1;
        int base_need = nd * frames_per_tile + margin;
        int pdir = meta >> 4;
        int cur_conv = CONV_DIR(grid[qi]);

        for (d = 0; d < 4; d++) {
            int dd = (cur_dir < 4) ? ((cur_dir + d) & 3) : d;
            int nx = qx + k_dx[dd], ny = qy + k_dy[dd];
            if (OOB(nx, ny)) continue;
            int ni = qi + k_didx[dd];
            if (bfs_seen[ni] == bg) continue;
            int need = (cur_conv < 4 && dd == k_opp[cur_conv]) ? (base_need + frames_per_tile) : base_need;
            if (grid[ni] >= MB_VCELL_SOFT || danger[ni] <= need) continue;
            int fd = (cd == 0) ? dd : pdir;
            if (danger[ni] == 255 && (!use_esc || !((esc_bits[ni >> 3] >> (ni & 7)) & 1)))
                return fd;
            if (!use_esc) {
                int sc = (int)danger[ni] * 3 - nd * 12;
                if (sc > fallback_score) { fallback_score = sc; fallback_dir = fd; }
            }
            if (tail < 63) {
                bfs_seen[ni] = bg;
                bfs_meta[ni] = (unsigned char)((fd << 4) | nd);
                bfs_qidx[tail] = (unsigned char)ni;
                bfs_qxy[tail] = (unsigned char)((ny << 4) | nx);
                tail++;
            }
        }
    }
    return use_esc ? 255 : fallback_dir;
}

static int find_virtual_bomb_escape(int bx, int by, int rng, int frames_per_tile, int cur_dir) {
    int i, d, r, x, y, idx;
    memset(esc_bits, 0, 21);
    int start = by * 15 + bx;
    esc_bits[start >> 3] |= (unsigned char)(1 << (start & 7));
    int oil_hit = (grid[start] == MB_VCELL_OIL);
    for (d = 0; d < 4; d++) {
        x = bx; y = by; idx = start;
        for (r = 1; r <= rng; r++) {
            x += k_dx[d]; y += k_dy[d]; idx += k_didx[d];
            if (OOB(x, y)) break;
            unsigned char c = grid[idx];
            if (c == MB_VCELL_HARD) break;
            esc_bits[idx >> 3] |= (unsigned char)(1 << (idx & 7));
            if (c == MB_VCELL_OIL) oil_hit = 1;
            if (c == MB_VCELL_SOFT || c == MB_VCELL_BOMB) break;
        }
    }
    if ((BREQ.flags & MB_VREQ_OIL_RING) && oil_hit) {
        for (i = 0; i < MB_VM_ARENA_CELLS; i++)
            if (grid[i] == MB_VCELL_OIL) esc_bits[i >> 3] |= (unsigned char)(1 << (i & 7));
    }

    int scv = CONV_DIR(grid[start]);
    if (scv < 4) {
        x = bx; y = by; idx = start;
        for (r = 1; r <= 2; r++) {
            x += k_dx[scv]; y += k_dy[scv]; idx += k_didx[scv];
            if (OOB(x, y) || grid[idx] >= MB_VCELL_SOFT) break;
            esc_bits[idx >> 3] |= (unsigned char)(1 << (idx & 7));
            int nc = CONV_DIR(grid[idx]);
            if (nc < 4) scv = nc; else break;
        }
    }

    return bfs_escape(bx, by, start, cur_dir, frames_per_tile, 1);
}

static int bomb_value_at(int p, int bx, int by, int rng, int diff) {
    int d, r, x, y, idx, o, val = 0, hits_ally = 0;
    int np = BREQ_NP();
    int start = by * 15 + bx;
    for (d = 0; d < 4; d++) {
        x = bx; y = by; idx = start;
        for (r = 1; r <= rng; r++) {
            x += k_dx[d]; y += k_dy[d]; idx += k_didx[d];
            if (OOB(x, y)) break;
            unsigned char c = grid[idx];
            if (c == MB_VCELL_HARD) break;
            if (c == MB_VCELL_SOFT) { if (val < 1) val = 1; break; }
            for (o = 0; o < np; o++) {
                struct MbBotVmPlayer *po = &BREQ.players[o];
                if ((po->x >> 1) == x && (po->y >> 1) == y) {
                    if (is_live_enemy(p, o)) { if (val < 2) val = 2; }
                    else if (is_live_ally(p, o)) hits_ally = 1;
                }
            }
            /* Lv 3 chain-detonation: planting near an existing bomb extends threat! */
            if (c == MB_VCELL_BOMB) {
                if (diff >= 3 && val < 2) {
                    unsigned char ob = bomb_at[idx];
                    if (ob < BREQ.num_bombs && b_eff_timer[ob] > 20) val = 2;
                }
                break;
            }
        }
    }
    if (hits_ally && val < 2) return 0; /* avoid friendly fire in Team Mode */
    return val;
}

static int ghost_ring_dist(int a, int b) {
    int d = (a > b) ? (a - b) : (b - a);
    return (d > 27) ? (54 - d) : d;
}

static unsigned short think_ghost(int p) {
    struct MbBotVmPlayer *pl = &BREQ.players[p];
    if (pl->offset != 0) return 0;
    int pos = pl->x;
    int np = BREQ_NP();
    int target = ghost_target[p];
    if (target >= np || !is_live_enemy(p, target)) {
        target = -1;
        int o;
        for (o = 0; o < np; o++) {
            int q = (p + 1 + o) & 3;
            if (q < np && is_live_enemy(p, q)) { target = q; break; }
        }
        if (target < 0) return 0;
        ghost_target[p] = (unsigned char)target;
    }

    int tx = BREQ.players[target].x >> 1;
    int ty = BREQ.players[target].y >> 1;
    if (tx > 14) tx = 14;
    if (ty > 10) ty = 10;

    int bestpos = 10 - ty;
    int bestdist = ghost_ring_dist(pos, bestpos);
    int cands[3];
    cands[0] = 12 + tx; cands[1] = 28 + ty; cands[2] = 53 - tx;
    int i;
    for (i = 0; i < 3; i++) {
        int d = ghost_ring_dist(pos, cands[i]);
        if (d < bestdist) { bestdist = d; bestpos = cands[i]; }
    }

    if (pos != bestpos) {
        int cw = (bestpos >= pos) ? (bestpos - pos) : (54 - pos + bestpos);
        return (cw <= 27) ? MB_VBTN_RIGHT : MB_VBTN_LEFT;
    }

    for (i = 1; i < 4; i++) {
        int q = (target + i) & 3;
        if (q < np && is_live_enemy(p, q)) { ghost_target[p] = (unsigned char)q; break; }
    }
    return MB_VBTN_A;
}

static int dir_hits_ally(int p, int sx, int sy, int d, int max_r) {
    if (!(BREQ.flags & MB_VREQ_TEAM)) return 0;
    int np = BREQ_NP();
    int r, o, x = sx, y = sy;
    for (r = 1; r <= max_r; r++) {
        x += k_dx[d]; y += k_dy[d];
        if (OOB(x, y)) break;
        for (o = 0; o < np; o++) {
            if (is_live_ally(p, o) && (BREQ.players[o].x >> 1) == x && (BREQ.players[o].y >> 1) == y)
                return 1;
        }
    }
    return 0;
}

static int find_boot_kick(int p, int cx, int cy, int cur, int tx, int ty, int diff) {
    int d;
    for (d = 0; d < 4; d++) {
        int nx = cx + k_dx[d], ny = cy + k_dy[d];
        int bx2 = nx + k_dx[d], by2 = ny + k_dy[d];
        if (!OOB(nx, ny) && !OOB(bx2, by2)) {
            int ni = cur + k_didx[d];
            if (grid[ni] == MB_VCELL_BOMB && grid[ni + k_didx[d]] < MB_VCELL_SOFT) {
                if (tx < 0) return d;
                if (dir_hits_ally(p, nx, ny, d, 6)) continue;
                if ((d == 0 && tx == nx && ty < ny) || (d == 1 && tx == nx && ty > ny) ||
                    (d == 2 && ty == ny && tx < nx) || (d == 3 && ty == ny && tx > nx))
                    return d;
                /* Lv 3: kick bombs down clear corridors toward enemy half of arena */
                if (diff >= 3) {
                    int dx = tx - nx, dy = ty - ny;
                    if ((d == 0 && dy < -1 && dx >= -1 && dx <= 1) ||
                        (d == 1 && dy >  1 && dx >= -1 && dx <= 1) ||
                        (d == 2 && dx < -1 && dy >= -1 && dy <= 1) ||
                        (d == 3 && dx >  1 && dy >= -1 && dy <= 1))
                        return d;
                }
            }
        }
    }
    return 255;
}

static int best_throw_dir(int p, int cx, int cy, int cur_fdir) {
    int np = BREQ_NP();
    int best_d = cur_fdir, best_s = -999, d, o;
    for (d = 0; d < 4; d++) {
        int lx = cx + k_dx[d] * 3, ly = cy + k_dy[d] * 3;
        int sc = 0;
        if (OOB(lx, ly)) sc -= 60;
        if (dir_hits_ally(p, cx, cy, d, 5)) sc -= 120;
        for (o = 0; o < np; o++) {
            if (!is_live_enemy(p, o)) continue;
            int ex = BREQ.players[o].x >> 1, ey = BREQ.players[o].y >> 1;
            int dist = (lx > ex ? lx - ex : ex - lx) + (ly > ey ? ly - ey : ey - ly);
            int s = 50 - dist * 8;
            if (s > sc) sc = s;
        }
        if (sc > best_s) { best_s = sc; best_d = d; }
    }
    return best_d;
}

static unsigned short think_midtile(int px, int py, int cur_dir, unsigned char st) {
    int li, ri, pref_hi, lo_btn, hi_btn;
    if (px & 1) {
        int lx = px >> 1, rx = lx + 1, ry = py >> 1;
        if (rx >= 15) rx = 14;
        if (ry >= 11) ry = 10;
        li = ry * 15 + lx; ri = ry * 15 + rx;
        pref_hi = (cur_dir == 3) || ((cur_dir != 2) && (st & ST_RIGHT));
        lo_btn = MB_VBTN_LEFT; hi_btn = MB_VBTN_RIGHT;
    } else {
        int lx = px >> 1, ly = py >> 1, ry = ly + 1;
        if (lx >= 15) lx = 14;
        if (ry >= 11) ry = 10;
        li = ly * 15 + lx; ri = ry * 15 + lx;
        pref_hi = (cur_dir == 1) || ((cur_dir != 0) && (st & ST_DOWN));
        lo_btn = MB_VBTN_UP; hi_btn = MB_VBTN_DOWN;
    }
    if (pref_hi) {
        if (grid[ri] >= MB_VCELL_SOFT || (danger[ri] < 36 && danger[li] > danger[ri] && grid[li] < MB_VCELL_SOFT))
            return (unsigned short)lo_btn;
        return (unsigned short)hi_btn;
    }
    if (grid[li] >= MB_VCELL_SOFT || (danger[li] < 36 && danger[ri] > danger[li] && grid[ri] < MB_VCELL_SOFT))
        return (unsigned short)hi_btn;
    return (unsigned short)lo_btn;
}

static unsigned short think_bot(int p) {
    struct MbBotVmPlayer *pl = &BREQ.players[p];
    unsigned char st = pl->state;
    if (st == ST_DYING || (st & ST_STUNNED) || (pl->flags & MB_VPL_LOCKED)) return 0;
    if (pl->attrb2 & AT2_GHOST) return think_ghost(p);

    int diff = BREQ_DIFF();
    if (diff < 1) diff = 1;
    if (diff > 3) diff = 3;

    int px = pl->x, py = pl->y, cur_dir = pl->cur_dir;
    if (pl->flags & MB_VPL_CARRYING) {
        int td = (diff >= 2) ? best_throw_dir(p, px >> 1, py >> 1, facing_dir(st)) : facing_dir(st);
        return (unsigned short)(k_btn[td] | MB_VBTN_B);
    }

    if ((px | py) & 1) return think_midtile(px, py, cur_dir, st);

    int cx = px >> 1, cy = py >> 1;
    if (cx >= 15) cx = 14;
    if (cy >= 11) cy = 10;
    int cur = cy * 15 + cx;

    int frames_per_tile = 16 - ((pl->attrb2 & 7) << 1);
    if (frames_per_tile < 8) frames_per_tile = 8;

    int rng = (BREQ.flags & MB_VREQ_MAXFIRE) ? 12 : ((pl->attrb & 7) + 1);
    int can_drop_more = (own_bombs[p] < 1 + ((pl->attrb2 >> 3) & 3));
    int d, o, np = BREQ_NP();
    int sd_mode = (BREQ.round_ticks <= 2700u) ? 1 : 0; /* final 45s / Sudden Death spiral */

    int belt_danger = 0;
    int my_conv = CONV_DIR(grid[cur]);
    if (my_conv < 4 && !OOB(cx + k_dx[my_conv], cy + k_dy[my_conv]) &&
        danger[cur + k_didx[my_conv]] < 255)
        belt_danger = 1;
    if (danger[cur] < 255 || belt_danger) {
        int ed = bfs_escape(cx, cy, cur, cur_dir, frames_per_tile, 0);
        if (ed >= 4 && (pl->attrb & AT_BOOT)) ed = find_boot_kick(p, cx, cy, cur, -1, -1, diff);
        return (ed < 4) ? k_btn[ed] : 0;
    }

    if (diff == 1 && (next_rng() & 3) == 0 && cur_dir < 4 &&
        !OOB(cx + k_dx[cur_dir], cy + k_dy[cur_dir])) {
        int ni = cur + k_didx[cur_dir];
        if (grid[ni] < MB_VCELL_SOFT && danger[ni] == 255) return k_btn[cur_dir];
    }

    /* Lv 3 Glove pickup: grab a bomb right under/beside us to hurl over walls at an enemy! */
    if (diff >= 3 && (pl->attrb & AT_GLOVE) && bomb_at[cur] < BREQ.num_bombs &&
        b_eff_timer[bomb_at[cur]] > 30) {
        return (unsigned short)(k_btn[best_throw_dir(p, cx, cy, facing_dir(st))] | MB_VBTN_B);
    }

    if (can_drop_more && bomb_at[cur] == 255 && grid[cur] != MB_VCELL_NOBOMB) {
        int bval = bomb_value_at(p, cx, cy, rng, diff);
        if (bval > 0 && ((bval >= 2) || (diff >= 2) || ((next_rng() & 3) != 0))) {
            int esc_dir = find_virtual_bomb_escape(cx, cy, rng, frames_per_tile, cur_dir);
            if (esc_dir < 4) return (unsigned short)(MB_VBTN_A | k_btn[esc_dir]);
        }
    }

    int target_x = -1, target_y = -1, best_ed = 999;
    for (o = 0; o < np; o++) {
        if (!is_live_enemy(p, o)) continue;
        int ox = BREQ.players[o].x >> 1, oy = BREQ.players[o].y >> 1;
        int md = (ox > cx ? ox - cx : cx - ox) + (oy > cy ? oy - cy : cy - oy);
        if (md < best_ed) { best_ed = md; target_x = ox; target_y = oy; }
    }

    unsigned char bg = next_bfs_gen();
    bfs_seen[cur] = bg;
    bfs_meta[cur] = 0xF0;
    bfs_qidx[0] = (unsigned char)cur;
    bfs_qxy[0] = (unsigned char)((cy << 4) | cx);
    int head = 0, tail = 1;
    int max_d = (diff == 1) ? 6 : 8;
    int best_dir = 255, best_sc = -10000;
    int hunt_w = (diff == 3) ? 10 : ((diff == 2) ? 7 : 4);

    while (head < tail) {
        int qi = bfs_qidx[head];
        int xy = bfs_qxy[head++];
        int qx = xy & 15, qy = xy >> 4;
        int meta = bfs_meta[qi];
        int cd = meta & 15, fdir = meta >> 4;
        int adj_soft = 0, safe_exits = 0, nd = cd + 1;
        int expand = (cd < max_d && tail < 32);

        for (d = 0; d < 4; d++) {
            int nx = qx + k_dx[d], ny = qy + k_dy[d];
            if (OOB(nx, ny)) continue;
            int ni = qi + k_didx[d];
            unsigned char c = grid[ni];
            if (c == MB_VCELL_SOFT) adj_soft++;
            else if (c < MB_VCELL_SOFT && danger[ni] == 255) {
                safe_exits++;
                if (expand && bfs_seen[ni] != bg) {
                    bfs_seen[ni] = bg;
                    bfs_meta[ni] = (unsigned char)((((cd == 0) ? d : fdir) << 4) | nd);
                    bfs_qidx[tail] = (unsigned char)ni;
                    bfs_qxy[tail] = (unsigned char)((ny << 4) | nx);
                    tail++;
                }
            }
        }

        if (cd == 0) continue;
        int sc = -cd * 14;
        if (grid[qi] == MB_VCELL_POWERUP) sc += 260 - cd * 10;
        if (adj_soft > 0 && can_drop_more && grid[qi] != MB_VCELL_NOBOMB) sc += 55 + adj_soft * 12;
        if (diff >= 2 && safe_exits <= 1) sc -= 28;
        if (my_conv < 4 && fdir == k_opp[my_conv]) sc -= 18;
        if (grid[qi] == MB_VCELL_NOBOMB && BREQ.num_bombs > 0) sc -= 16;
        /* Sudden Death spiral awareness: funnel toward center core ahead of crush blocks! */
        if (sd_mode && diff >= 2) {
            int cdx = (qx > 7) ? (qx - 7) : (7 - qx);
            int cdy = (qy > 5) ? (qy - 5) : (5 - qy);
            sc += (12 - cdx - cdy) * 14;
            if (qx <= 1 || qx >= 13 || qy <= 1 || qy >= 9) sc -= 55;
        }
        if (target_x >= 0) {
            int ed = (qx > target_x ? qx - target_x : target_x - qx) +
                     (qy > target_y ? qy - target_y : target_y - qy);
            sc += (32 - ed) * hunt_w;
            if ((qx == target_x || qy == target_y) && ed <= rng && ed >= 1) sc += (diff >= 3 ? 85 : 65);
        }
        if (fdir == cur_dir) sc += 14;
        else if (cur_dir < 4 && fdir == k_opp[cur_dir]) sc -= 12;
        sc += (int)((g_rng ^ (unsigned int)(qi + p * 31)) & 3);
        if (sc > best_sc) { best_sc = sc; best_dir = fdir; }
    }

    if (diff >= 2 && (pl->attrb & AT_BOOT) && target_x >= 0) {
        int kd = find_boot_kick(p, cx, cy, cur, target_x, target_y, diff);
        if (kd < 4) return k_btn[kd];
    }

    return (best_dir < 4) ? k_btn[best_dir] : 0;
}

/* =========================================================================
 * Autonomous Flash-Streaming 8-Voice SNES BRR4 + 4-Ch SFX/Announcer Sequencer
 * - Reads song sequences directly from ESP 4 MiB Flash via __flash_read()
 * - Auto-ticked via vm_apu_tick() inside every COPROC_CMD_APU_RENDER /
 *   COPROC_CMD_VOICE_APU_TICK (0 per-frame UART traffic for music!)
 * - Exact 60.000 Hz sample-locked cadence for 168-sample @ 7,867 Hz chunks
 * ========================================================================= */
static int seq_wn;

static void seq_flush(int need) {
    if (seq_wn + need > 128 && seq_wn > 0) {
        __apu_write(seq_apu_buf, (unsigned)seq_wn);
        seq_wn = 0;
    }
}

static void seq_emit_w(unsigned int w) {
    seq_apu_buf[seq_wn >> 2] = w;
    seq_wn += 4;
}

static unsigned int pack4(int b0, int b1, int b2, int b3) {
    return (unsigned int)(b0 & 255) | ((unsigned int)(b1 & 255) << 8) |
           ((unsigned int)(b2 & 255) << 16) | ((unsigned int)(b3 & 255) << 24);
}

static unsigned int snes_pitch_to_inc(unsigned int p) {
    return (p == 0xFFFFu) ? 0x10000u : ((p << 5) + ((p * 139u) >> 8));
}

static void seq_emit_env(int ch, int mode, int a, int d, int s, int r) {
    seq_flush(12);
    seq_emit_w(pack4(6, ch, mode, 0));
    seq_emit_w(pack4(a, d, s, r));
    seq_emit_w(0);
}

static void seq_emit_trig(int ch, int src, int sid, int interp, int vol, unsigned int inc) {
    seq_flush(16);
    seq_emit_w(pack4(1, ch, src, 0));
    seq_emit_w(pack4(sid, interp, vol, 0));
    seq_emit_w(inc);
    seq_emit_w(13); /* GATE_ON | RST_PHASE | RST_ENV */
}

static int seq_read_u8(void) {
    if (seq_pos >= seq_len) return 0;
    if (seq_pos < seq_fbuf_off || seq_pos >= (unsigned short)(seq_fbuf_off + seq_fbuf_len)) {
        unsigned int rem = (unsigned int)(seq_len - seq_pos);
        unsigned int n = (rem > 128u) ? 128u : rem;
        if (__flash_read(seq_flash_base + (unsigned int)seq_pos, seq_fbuf, n) != 0)
            return 0;
        seq_fbuf_off = seq_pos;
        seq_fbuf_len = (unsigned short)n;
    }
    return seq_fbuf[seq_pos++ - seq_fbuf_off];
}

static void seq_silence_music(void) {
    int ch;
    for (ch = 0; ch < 8; ch++) {
        seq_flush(4);
        seq_emit_w(pack4(2, ch, 2, 0)); /* GATE_OFF */
    }
}

static void seq_step_one_tick(void) {
    if (!seq_playing || seq_len == 0) return;
    if (seq_wait > 0) {
        seq_wait--;
        return;
    }
    int pg = seq_is_pregame;
    int guard = 0;
    while (guard++ < 64 && seq_playing) {
        if (seq_pos >= seq_len) {
            if (seq_loop_off != 0xFFFFu && seq_loop_off < seq_len) {
                seq_pos = seq_loop_off;
                continue;
            }
            seq_playing = 0;
            seq_silence_music();
            break;
        }
        int op = seq_read_u8();
        if (op == 0) {
            if (seq_loop_off != 0xFFFFu && seq_loop_off < seq_len) {
                seq_pos = seq_loop_off;
                continue;
            }
            seq_playing = 0;
            seq_silence_music();
            break;
        }
        if (op < 0x80) {
            seq_wait = (unsigned char)(op - 1);
            break;
        }
        int hi = op & 0xF0;
        int ch = op & 7;
        if (hi == 0x80) {
            seq_flush(4);
            seq_emit_w(pack4(2, ch, 2, 0));
        } else if (hi == 0x90 || hi == 0xA0 || hi == 0xE0) {
            int slot, vol;
            unsigned int pitch;
            if (hi == 0x90) {
                slot = seq_read_u8();
                vol  = seq_read_u8();
                seq_ch_slot[ch] = (unsigned char)slot;
                seq_ch_vol[ch]  = (unsigned char)vol;
            } else {
                slot = seq_ch_slot[ch];
                vol  = seq_ch_vol[ch];
            }
            if (hi != 0xE0) {
                int lo = seq_read_u8();
                int hb = seq_read_u8();
                pitch = (unsigned int)lo | ((unsigned int)hb << 8);
                seq_ch_pitch[ch] = (unsigned short)pitch;
            } else {
                pitch = seq_ch_pitch[ch];
            }
            seq_emit_trig(ch, pg ? 9 : 10, 22 + (slot & 15), pg ? 0 : 2, vol, snes_pitch_to_inc(pitch));
        } else if (hi == 0xB0) {
            int lo = seq_read_u8();
            int hb = seq_read_u8();
            unsigned int pitch = (unsigned int)lo | ((unsigned int)hb << 8);
            seq_ch_pitch[ch] = (unsigned short)pitch;
            seq_flush(8);
            seq_emit_w(pack4(3, ch, 0, 0));
            seq_emit_w(snes_pitch_to_inc(pitch));
        } else if (hi == 0xC0) {
            int vol = seq_read_u8();
            seq_ch_vol[ch] = (unsigned char)vol;
            seq_flush(4);
            seq_emit_w(pack4(4, ch, vol, 0));
        } else if (hi == 0xD0) {
            int a = seq_read_u8();
            int d = seq_read_u8();
            int s = seq_read_u8();
            int r = seq_read_u8();
            seq_emit_env(ch, 6, a, d, s, r);
        }
    }
}

/* Secondary entry point auto-invoked by COPROC_APU_RENDER_VM_TICK */
void vm_apu_tick(void) {
    if (!seq_playing) {
        __halt();
        return;
    }
    seq_wn = 0;
    /* 168 output samples @ 7,867 Hz = 10080/7867 ticks @ 60.000 Hz,
     * smoothly scaled by (256 + seq_tempo_delta)/256 for Hurry-Up tempo ramp! */
    seq_tick_acc += (10080u * (256u + (unsigned int)seq_tempo_delta)) >> 8;
    while (seq_tick_acc >= 7867u) {
        seq_tick_acc -= 7867u;
        seq_step_one_tick();
    }
    if (seq_wn > 0) __apu_write(seq_apu_buf, (unsigned)seq_wn);
    __halt();
}

static void run_seq_cmd(void) {
    seq_wn = 0;
    if (BREQ.cmd == MB_VM_CMD_SEQ_LOAD) {
        struct MbSeqLoadReq *rq = &mb_bot_req.seq_load;
        unsigned int fbase = (unsigned int)rq->fbase_lo | ((unsigned int)rq->fbase_hi << 16);
        unsigned char td[13];
        /* Read 13-byte MbCoprocTrackDef header directly from COPROC_AUDIO.DAT (off=908, stride=30) */
        __flash_read(fbase + 908u + (unsigned int)rq->tid * 30u, td, 13u);
        unsigned int seq_off = (unsigned int)td[0] | ((unsigned int)td[1] << 8) |
                               ((unsigned int)td[2] << 16) | ((unsigned int)td[3] << 24);
        memset(seq_ch_slot, 0, 8);
        memset(seq_ch_vol, 0, 8);
        memset(seq_ch_pitch, 0, 16);
        seq_flash_base  = fbase + seq_off;
        seq_len         = (unsigned int)td[4] | ((unsigned int)td[5] << 8);
        seq_loop_off    = (unsigned int)td[6] | ((unsigned int)td[7] << 8);
        seq_pos         = 0;
        seq_wait        = 0;
        seq_tempo_delta = 0;
        seq_fbuf_off    = 0;
        seq_fbuf_len    = 0;
        seq_tick_acc    = 7867u; /* tick immediately on next render */
        seq_is_pregame  = (unsigned char)(rq->tid == 2 ? 1 : 0);
        seq_playing     = 1;
        seq_silence_music();
        seq_flush(4);
        seq_emit_w(pack4(9, rq->master_vol, 2, 0)); /* MASTER + SOFT_CLIP */
        /* Configure SNES damped echo (COPROC_APU_W_ECHO = 0x0B, 8 B) */
        {
            unsigned int edelay = (unsigned int)td[8] | ((unsigned int)td[9] << 8);
            unsigned char efl = edelay ? 3 : 0; /* ECHO_ENABLE | ECHO_HALF_RATE */
            seq_flush(8);
            seq_emit_w(pack4(11, efl, td[8], td[9]));
            seq_emit_w(pack4(td[12], td[11], 180, td[10]));
        }
        /* Per-arena SNES acoustics: subtle LP warmth on cavern/minecart/pyramid maps */
        {
            int aid = rq->arena_id;
            int cavern = (aid == 4 || aid == 11 || aid == 15 || aid == 20 || aid == 26 || aid == 28);
            if (seq_wn > 0) { __apu_write(seq_apu_buf, (unsigned)seq_wn); seq_wn = 0; }
            unsigned char fop[6];
            fop[0] = 8;
            fop[1] = cavern ? 1 : 0; /* COPROC_APU_FILT_LP1 vs OFF */
            fop[2] = cavern ? 210 : 255;
            fop[3] = 250;
            fop[4] = 0;
            fop[5] = 0;
            __apu_write(fop, 6u);
        }
    } else if (BREQ.cmd == MB_VM_CMD_SEQ_CTL) {
        struct MbSeqCtlReq *rq = &mb_bot_req.seq_ctl;
        if (rq->flags & MB_VM_SEQC_SET_MV) {
            seq_flush(4);
            seq_emit_w(pack4(9, rq->master_vol, 2, 0));
        }
        if (rq->flags & MB_VM_SEQC_SET_PLAY) {
            if (!rq->play_state && seq_playing) seq_silence_music();
            seq_playing = rq->play_state ? 1 : 0;
        }
        if (rq->flags & MB_VM_SEQC_SET_TEMPO) {
            seq_tempo_delta = rq->tempo_delta;
        }
        int nsfx = rq->sfx_count;
        if (nsfx > MB_VM_SEQ_MAX_SFX) nsfx = MB_VM_SEQ_MAX_SFX;
        int i;
        for (i = 0; i < nsfx; i++) {
            int sid = rq->payload[i << 1];
            int vol = rq->payload[(i << 1) + 1];
            int vch = (sid >= 17) ? 11 : (8 + seq_sfx_rr);
            if (sid < 17 && ++seq_sfx_rr >= 3) seq_sfx_rr = 0;
            seq_emit_env(vch, 0, 0, 0, 0, 0);
            seq_emit_trig(vch, 9, sid, 0, vol, 0x10000u);
        }
    }
    if (seq_wn > 0) __apu_write(seq_apu_buf, (unsigned)seq_wn);
}

int main(void) {
    if (BREQ.cmd != MB_VM_CMD_BOT) {
        run_seq_cmd();
        __halt();
        return 0;
    }
    int p;
    g_rng = ((unsigned int)BREQ.prng << 8) ^ (unsigned int)BREQ.tick_id ^ 0x5A3Cu;
    unpack_grid_and_danger();
    for (p = 0; p < MB_VM_MAX_PLAYERS; p++) {
        BRESP.pad[p] = (BREQ.bot_mask & (1 << p)) ? think_bot(p) : 0;
    }
    BRESP.ok_magic = MB_VM_BOT_MAGIC;
    BRESP.reserved = 0;
    __halt();
    return 0;
}
