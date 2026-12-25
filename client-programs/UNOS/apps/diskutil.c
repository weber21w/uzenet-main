/*
 * UNOS Disk Utility (DISKUTIL.UAP, kind=5, compiled w/ vmcc)
 * 4 Tabs: [Info] SD+U:+EEPROM+Bench | [U:Map] Bitmap+fsck+Defrag+Resize+Format
 *         [Hex] Raw 4K Block Hex+ASCII Inspector | [EEPR] 8x8 64-Block EEPROM Map
 */
#include "unos_app.h"

static unsigned char tele[20], bmap[128], hexb[48], eids[128], eblk[32];
static char st[24];
static unsigned char tab, farm, esel, hblk, hpg, eusd;
static unsigned short bkbs, gaps;

static void b12(int x, int y, int w, const char *s, int a) { dw_btn(x, y, w, 12, s, a); }
static int u16(const unsigned char *p) { return (int)p[0] | ((int)p[1] << 8); }
static void scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; }
static void scat(char *d, const char *s) { int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < 28) d[i++] = s[j++]; d[i] = 0; }
static void scati(char *d, int v) { char nb[10]; fmt_int(nb, v); scat(d, nb); }

static void ref_tele(void) {
    int i, k, b, tot, prev = 1;
    host_io(MBOX_SD_LIST, 4, 0, 0); for (i = 0; i < 20; i++) tele[i] = input.buf[i];
    for (i = 0; i < 128; i += 44) {
        int c = (128 - i > 44) ? 44 : (128 - i);
        host_io(MBOX_SD_LIST, 5, 12 + i, 0);
        for (k = 0; k < c; k++) bmap[i + k] = input.buf[k];
    }
    tot = u16(tele + 4); if (tot > 960) tot = 960;
    gaps = 0;
    for (b = 1; b < tot; b++) { int u = (bmap[b >> 3] >> (b & 7)) & 1; if (u && !prev) gaps++; prev = u; }
}

static void ref_ee(void) {
    int base, i; eusd = 0;
    for (base = 0; base < 64; base += 24) {
        int r = host_io(MBOX_EEPROM, 2, base, 0);
        for (i = 0; i < r && base * 2 + i < 128; i++) eids[base * 2 + i] = input.buf[i];
    }
    for (i = 2; i < 64; i++) { int id = u16(eids + i * 2); if (id != 0xFFFF && id) eusd++; }
    host_io(MBOX_EEPROM, 0, esel, 0); for (i = 0; i < 32; i++) eblk[i] = input.buf[i];
}

static void ld_hex(void) {
    int tot = u16(tele + 4), i;
    if (tot < 1) tot = 1;
    if (hblk >= tot) hblk = (unsigned char)(tot - 1);
    host_io(MBOX_SD_LIST, 7, ((int)hblk << 8) | ((int)hpg * 3), 0);
    for (i = 0; i < 48; i++) hexb[i] = input.buf[i];
}

static void wr_sb(int off, const unsigned char *src, int n) {
    int i;
    input.buf[0] = (unsigned char)(off & 255); input.buf[1] = (unsigned char)(off >> 8); input.buf[2] = (unsigned char)n;
    for (i = 0; i < n; i++) input.buf[3 + i] = src[i];
    host_io(MBOX_SD_LIST, 6, 1, 3 + n);
}

static void do_fsck(void) {
    unsigned char exp[128]; int i, b, fc = 0, fx = 0;
    for (i = 0; i < 128; i++) exp[i] = 0; exp[0] = 1;
    for (i = 0; i < 48; i++) {
        host_io(MBOX_SD_LIST, 5, 256 + i * 32, 0);
        if (input.buf[0]) {
            int sb = u16(input.buf + 14), bc = u16(input.buf + 16); fc++;
            for (b = sb; b < sb + bc && b < 960; b++) exp[b >> 3] |= (unsigned char)(1 << (b & 7));
        }
    }
    for (i = 0; i < 128; i++) { unsigned char d = (unsigned char)(bmap[i] ^ exp[i]); while (d) { if (d & 1) fx++; d >>= 1; } }
    if (fx) {
        for (i = 0; i < 128; i += 32) wr_sb(12 + i, exp + i, 32);
        { unsigned char c = (unsigned char)fc; wr_sb(8, &c, 1); }
        host_io(MBOX_SD_LIST, 6, 2, 0);
    }
    ref_tele(); st[0] = 0;
    if (!fx) scat(st, "fsck OK: 0 errs"); else { scat(st, "Fixed "); scati(st, fx); }
}

static void do_defrag(void) {
    int nb = 1, mv = 0, i, k;
    for (;;) {
        int best = -1, bb = 9999, bbc = 0;
        for (i = 0; i < 48; i++) {
            host_io(MBOX_SD_LIST, 5, 256 + i * 32, 0);
            if (input.buf[0]) {
                int sb = u16(input.buf + 14), bc = u16(input.buf + 16);
                if (sb >= nb && sb < bb) { bb = sb; bbc = bc; best = i; }
            }
        }
        if (best < 0) break;
        if (bb > nb) {
            unsigned char p2[2];
            for (k = 0; k < bbc; k++) {
                int s = bb + k, d = nb + k;
                input.buf[0] = (unsigned char)(s & 255); input.buf[1] = (unsigned char)(s >> 8);
                input.buf[2] = (unsigned char)(d & 255); input.buf[3] = (unsigned char)(d >> 8);
                host_io(MBOX_SD_LIST, 6, 4, 4);
            }
            p2[0] = (unsigned char)(nb & 255); p2[1] = (unsigned char)(nb >> 8);
            wr_sb(256 + best * 32 + 14, p2, 2); mv++;
        }
        nb += bbc;
    }
    do_fsck(); st[0] = 0; scat(st, "Defrag: "); scati(st, mv); scat(st, " mv");
}

static void draw_bar(int x, int y, int w, int u, int tot) {
    int fw = (tot > 0) ? ((u * (w - 2)) / tot) : 0;
    if (fw > w - 2) fw = w - 2;
    dw_bevel(x, y, w, 9, 1, 0); if (fw > 0) dw_rect(x + 1, y + 1, fw, 7, 3);
}

static void fmt_hx(char *ln, const unsigned char *src, int n, int asc) {
    static const char hx[] = "0123456789ABCDEF";
    int c, p = 0;
    for (c = 0; c < n; c++) { unsigned char v = src[c]; ln[p++] = hx[v >> 4]; ln[p++] = hx[v & 15]; ln[p++] = ' '; }
    if (asc) for (c = 0; c < n; c++) { unsigned char v = src[c]; ln[p++] = (v >= 32 && v <= 126) ? (char)v : '.'; }
    ln[p] = 0;
}

void main(void) {
    static const char *tlbl[4] = { "Info", "U:Map", "Hex", "EEPR" };
    static const unsigned char tx[4] = { 6, 44, 88, 124 };
    static const unsigned char tw[4] = { 36, 42, 34, 44 };
    static const char *mlbl[5] = { "Chck", "Dfrg", "-32K", "+32K", "Fmt" };
    static const unsigned char mx0[5] = { 6, 42, 78, 110, 142 };
    static const unsigned char mw0[5] = { 34, 34, 30, 30, 38 };
    tab = 0; farm = 0; esel = 2; hblk = 0; hpg = 0; bkbs = 0;
    scpy(st, "Disk Utility Ready", 22);
    ref_tele(); ref_ee(); ld_hex();

    for (;;) {
        int full = (input.win_x == 0 && input.win_y == 0), mx = (int)input.ctl[0], my = (int)input.ctl[1];
        int bw = full ? 280 : 178, bh = full ? 180 : 108, sy = full ? 168 : 114, i;
        char ln[32];

        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (my >= 17 && my < 29) {
                farm = 0;
                if (mx < 42) { tab = 0; ref_tele(); } else if (mx < 86) { tab = 1; ref_tele(); }
                else if (mx < 122) { tab = 2; ld_hex(); } else if (mx < 168) { tab = 3; ref_ee(); }
            } else if (tab == 0) {
                int by = full ? 148 : 98;
                if (my >= by && my < by + 12) {
                    if (mx < 52) {
                        int ok = 0, t0, dt;
                        host_io(MBOX_SYSINFO, 0, 0, 0); t0 = u16(input.buf + 4);
                        for (i = 0; i < 8; i++) { input.buf[0] = (unsigned char)i; if (host_io(MBOX_SD_LIST, 6, 6, 1) > 0) ok++; __yield(); }
                        host_io(MBOX_SYSINFO, 0, 0, 0); dt = u16(input.buf + 4) - t0; if (dt < 1) dt = 1;
                        bkbs = (unsigned short)((ok * 240) / dt);
                        st[0] = 0; scat(st, "SD: "); scati(st, (int)bkbs); scat(st, " KB/s");
                    } else if (mx < 98) { scpy((char *)input.buf, "FILES", 6); host_io(MBOX_LAUNCH_UAP, 0, 0, 5); }
                    else if (mx < 140) { ref_tele(); ref_ee(); }
                }
            } else if (tab == 1) {
                int by = full ? 124 : 91, ckb = u16(tele + 4) * 4;
                if (my >= by && my < by + 12) {
                    if (mx < 40) { farm = 0; do_fsck(); }
                    else if (mx < 76) { farm = 0; do_defrag(); }
                    else if (mx < 108) { farm = 0; scpy(st, (ckb >= 64 && host_io(MBOX_SD_LIST, 6, ckb - 32, 0)) ? "Shrunk -32K" : "Defrag/min", 22); ref_tele(); }
                    else if (mx < 140) { farm = 0; scpy(st, host_io(MBOX_SD_LIST, 6, ckb + 32, 0) ? "Grew +32K" : "At max", 22); ref_tele(); }
                    else if (mx < 180) {
                        if (!farm) { farm = 1; scpy(st, "Click SURE?", 22); }
                        else { farm = 0; host_io(MBOX_SD_LIST, 6, 3, 0); ref_tele(); scpy(st, "Formatted!", 22); }
                    }
                }
            } else if (tab == 2) {
                int tb = u16(tele + 4);
                if (my >= 32 && my < 44) {
                    if (mx < 28 && hblk) { hblk--; ld_hex(); }
                    else if (mx < 54 && hblk + 1 < tb) { hblk++; ld_hex(); }
                    else if (mx < 78 && hpg) { hpg--; ld_hex(); }
                    else if (mx < 102 && hpg < 84) { hpg++; ld_hex(); }
                }
            } else {
                int cs = full ? 12 : 8, gw = 8 * (cs + 1), ix = 8 + gw + 6;
                if (mx >= 8 && mx < 8 + gw && my >= 34 && my < 34 + gw) {
                    esel = (unsigned char)(((my - 34) / (cs + 1)) * 8 + ((mx - 8) / (cs + 1)));
                    host_io(MBOX_EEPROM, 0, esel, 0); for (i = 0; i < 32; i++) eblk[i] = input.buf[i];
                } else if (mx >= ix && mx < ix + 52 && my >= 96 && my < 108) {
                    scpy((char *)input.buf, "SAVES", 6); host_io(MBOX_LAUNCH_UAP, 0, 0, 5);
                }
            }
        }

        g_wx = input.win_x; g_wy = input.win_y; dl_pos = 0;
        fb_clip(full ? 4 : g_wx + 4, full ? 16 : g_wy + 16, bw, bh);
        dw_rect(4, 16, bw, bh, 1); dw_rect(6, 17, bw - 4, 13, 3);
        for (i = 0; i < 4; i++) b12(tx[i], 17, tw[i], tlbl[i], tab == i);

        if (tab == 0) {
            int tb = u16(tele + 4), ub = u16(tele + 6), barw = full ? 264 : 166, by = full ? 148 : 98;
            ln[0] = 0; scat(ln, tele[0] == 2 ? "U:/IMG " : "U:/ROM "); scati(ln, ub * 4); scat(ln, "/"); scati(ln, tb * 4); scat(ln, "K "); scati(ln, (int)tele[3]); scat(ln, "f");
            dw_text(8, 34, ln, 0); draw_bar(8, 43, barw, ub, tb);
            ln[0] = 0; scat(ln, "SD:"); scat(ln, (tele[1] & 1) ? "FAT32" : "FAT16"); if (tele[1] & 2) scat(ln, " SDHC"); scat(ln, " c="); scati(ln, (int)tele[2]);
            dw_text(8, 56, ln, 0);
            ln[0] = 0; scat(ln, "Sav@"); scati(ln, u16(tele + 10)); scat(ln, " Max:"); scati(ln, u16(tele + 8) * 4); scat(ln, "K");
            dw_text(8, 66, ln, 3);
            ln[0] = 0; scat(ln, "EEPROM:"); scati(ln, (int)eusd + 2); scat(ln, "/64 (2K)");
            dw_text(8, 77, ln, 0); draw_bar(8, 86, barw, (int)eusd + 2, 64);
            b12(8, by, 44, "Bench", 0); b12(54, by, 44, "Files", 0); b12(100, by, 40, "Refr", 0);
            if (bkbs) { ln[0] = 0; scati(ln, (int)bkbs); scat(ln, "K/s"); dw_text(144, by + 3, ln, 3); }
        } else if (tab == 1) {
            int tb = u16(tele + 4), sb = (tb > 64) ? 64 : tb, cs = full ? 14 : 9, by = full ? 124 : 91;
            for (i = 0; i < sb; i++) { int u = (bmap[i >> 3] >> (i & 7)) & 1; dw_rect(10 + (i & 15) * (cs + 1), 35 + (i >> 4) * (cs + 1), cs, cs, !i ? 0 : (u ? 3 : 2)); }
            ln[0] = 0; scat(ln, "Blk:"); scati(ln, u16(tele + 6)); scat(ln, "/"); scati(ln, tb); scat(ln, " Gap:"); scati(ln, (int)gaps);
            dw_text(8, full ? 104 : 78, ln, 0);
            for (i = 0; i < 5; i++) b12(mx0[i], by, mw0[i], (i == 4 && farm) ? "SURE?" : mlbl[i], i == 4 && farm);
        } else if (tab == 2) {
            b12(6, 32, 22, "B-", 0); b12(30, 32, 22, "B+", 0); b12(56, 32, 22, "P-", 0); b12(80, 32, 22, "P+", 0);
            ln[0] = 0; scat(ln, "B"); scati(ln, (int)hblk); scat(ln, " @"); scati(ln, (int)hpg * 48); dw_text(106, 34, ln, 3);
            dw_bevel(6, 45, bw - 10, full ? 108 : 66, 1, 0);
            for (i = 0; i < 6; i++) { fmt_hx(ln, hexb + i * 8, 6, 1); dw_text(9, 48 + i * 10, ln, 0); }
        } else {
            int cs = full ? 12 : 8, ix = 8 + 8 * (cs + 1) + 6;
            for (i = 0; i < 64; i++) {
                int id = u16(eids + i * 2), cx = 8 + (i & 7) * (cs + 1), cy = 34 + (i >> 3) * (cs + 1);
                dw_rect(cx, cy, cs, cs, i < 2 ? 0 : ((id != 0xFFFF && id) ? 3 : 2));
                if (i == esel) dw_rect(cx + 2, cy + 2, cs - 4, cs - 4, 1);
            }
            ln[0] = 0; scat(ln, "Blk#"); scati(ln, (int)esel); dw_text(ix, 35, ln, 3);
            fmt_hx(ln, eids + esel * 2, 2, 0); dw_text(ix, 45, esel < 2 ? "SYS/BL6" : ln, 0);
            for (i = 0; i < 4; i++) { fmt_hx(ln, eblk + i * 4, 4, 0); dw_text(ix, 57 + i * 9, ln, 0); }
            b12(ix, 96, 52, "Saves", 0);
        }

        dw_text(8, sy, st, 0);
        dl_flush();
        input.status = APP_ST_DIRTY;
        __yield();
    }
}
