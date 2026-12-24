/* UNOS Game Library & Favorites Launcher (GAMES.UAP, kind=5, vmcc)
 * Scans SD:/ .UZE ROMs via MBOX_SD_LIST, parses real 512B .UZE headers
 * (title, author, year, mouse/SPI flags), persists Favorites in U:/GAMES.CFG,
 * and launches via Bootloader 6 with automatic UNOS return & themed bar! */
#include "unos_app.h"

#define MAX_G 20
static char g_fn[MAX_G][13];
static unsigned char g_idx[MAX_G];
static unsigned char g_fav[MAX_G];
static int g_cnt, g_sel, g_scr, g_only_fav;
static int g_hdr_for;
static char h_title[25];
static char h_auth[17];
static int h_year, h_flags;
static char fav_buf[128];

static int ci_eq(const char *a, const char *b) {
    int i = 0;
    for (;;) {
        unsigned char ca = (unsigned char)a[i], cb = (unsigned char)b[i];
        if (ca >= 'a' && ca <= 'z') ca = (unsigned char)(ca - 32);
        if (cb >= 'a' && cb <= 'z') cb = (unsigned char)(cb - 32);
        if (ca != cb) return 0;
        if (!ca) return 1;
        i++;
    }
}

static void load_favs(void) {
    int n, i, p, k;
    char tok[14];
    const char *fn = "GAMES.CFG";
    for (i = 0; fn[i]; i++) input.buf[i] = (unsigned char)fn[i];
    input.buf[i] = 0;
    n = host_io(MBOX_FILE_READ, 0, 0, i);
    if (n <= 0) return;
    if (n > 127) n = 127;
    for (i = 0; i < n; i += 48) {
        int c = n - i;
        if (c > 48) c = 48;
        host_io(MBOX_FILE_READ, c, i, 0);
        for (k = 0; k < c; k++) fav_buf[i + k] = (char)input.buf[k];
    }
    fav_buf[n] = 0;
    p = 0;
    while (p < n) {
        k = 0;
        while (p < n && fav_buf[p] != '\n' && fav_buf[p] != '\r' && k < 12) {
            tok[k++] = fav_buf[p++];
        }
        tok[k] = 0;
        while (p < n && (fav_buf[p] == '\n' || fav_buf[p] == '\r')) p++;
        if (k > 0) {
            for (i = 0; i < g_cnt; i++) {
                if (ci_eq(g_fn[i], tok)) g_fav[i] = 1;
            }
        }
    }
}

static void save_favs(void) {
    int i, j, pos = 0, k;
    const char *fn = "GAMES.CFG";
    for (i = 0; i < g_cnt; i++) {
        if (!g_fav[i]) continue;
        for (j = 0; g_fn[i][j] && pos < 125; j++) fav_buf[pos++] = g_fn[i][j];
        fav_buf[pos++] = '\n';
    }
    for (i = 0; i < pos; i += 48) {
        int c = pos - i;
        if (c > 48) c = 48;
        for (k = 0; k < c; k++) input.buf[k] = (unsigned char)fav_buf[i + k];
        host_io(MBOX_FILE_WRITE, c, i, c);
    }
    for (i = 0; fn[i]; i++) input.buf[i] = (unsigned char)fn[i];
    input.buf[i] = 0;
    host_io(MBOX_FILE_WRITE, 0, pos, i);
}

static void scan_sd(void) {
    int i, cnt, j;
    g_cnt = 0; g_sel = 0; g_scr = 0; g_hdr_for = -1;
    host_io(MBOX_SD_LIST, 0, 0, 0);
    cnt = (int)g_io_aux;
    if (cnt > 32) cnt = 32;
    for (i = 0; i < cnt && g_cnt < MAX_G; i++) {
        int r = host_io(MBOX_SD_LIST, 0, i, 0);
        if (r < 18) break;
        if (input.buf[13] == 3) { /* FS_TYPE_UZE */
            for (j = 0; j < 12; j++) g_fn[g_cnt][j] = (char)input.buf[j];
            g_fn[g_cnt][12] = 0;
            g_idx[g_cnt] = (unsigned char)i;
            g_fav[g_cnt] = 0;
            g_cnt++;
        }
    }
    load_favs();
}

static void load_sel_hdr(int gi) {
    int r, i;
    if (gi == g_hdr_for || gi < 0 || gi >= g_cnt) return;
    g_hdr_for = gi;
    h_title[0] = 0; h_auth[0] = 0; h_year = 0; h_flags = 0;
    r = host_io(MBOX_SD_LIST, 1, (int)g_idx[gi], 0);
    if (r < 64) {
        for (i = 0; g_fn[gi][i] && i < 22; i++) h_title[i] = g_fn[gi][i];
        h_title[i] = 0;
        return;
    }
    host_io(MBOX_FILE_READ, 48, 0, 0);
    if (input.buf[0] != 'U' || input.buf[1] != 'Z' || input.buf[2] != 'E') {
        for (i = 0; g_fn[gi][i] && i < 22; i++) h_title[i] = g_fn[gi][i];
        h_title[i] = 0;
        return;
    }
    h_year = (int)input.buf[12] | ((int)input.buf[13] << 8);
    for (i = 0; i < 24; i++) {
        unsigned char c = input.buf[14 + i];
        if (!c) break;
        h_title[i] = (c >= 32 && c <= 126) ? (char)c : ' ';
    }
    h_title[i] = 0;
    host_io(MBOX_FILE_READ, 16, 46, 0);
    for (i = 0; i < 16; i++) {
        unsigned char c = input.buf[i];
        if (!c) break;
        h_auth[i] = (c >= 32 && c <= 126) ? (char)c : ' ';
    }
    h_auth[i] = 0;
    host_io(MBOX_FILE_READ, 4, 338, 0);
    if (input.buf[0] & 1) h_flags |= 1; /* mouse */
    host_io(MBOX_FILE_READ, 2, 409, 0);
    if (input.buf[0]) h_flags |= 2; /* SPI RAM */
}

static int vis_map(int v) {
    int i, c = 0;
    for (i = 0; i < g_cnt; i++) {
        if (g_only_fav && !g_fav[i]) continue;
        if (c == v) return i;
        c++;
    }
    return -1;
}

static int vis_count(void) {
    int i, c = 0;
    for (i = 0; i < g_cnt; i++) if (!g_only_fav || g_fav[i]) c++;
    return c;
}

static void launch_game(int gi) {
    int i;
    if (gi < 0 || gi >= g_cnt) return;
    for (i = 0; g_fn[gi][i] && i < 12; i++) input.buf[i] = (unsigned char)g_fn[gi][i];
    input.buf[i] = 0;
    host_io(MBOX_LAUNCH_UZE, 0, 0, i);
}

static void chain_app(const char *nm) {
    int i = 0;
    while (nm[i] && i < 10) { input.buf[i] = (unsigned char)nm[i]; i++; }
    input.buf[i] = 0;
    host_io(MBOX_LAUNCH_UAP, 0, 0, i);
}

static void render(void) {
    int vc = vis_count(), row, gi, cur_gi;
    char ln[30], yr[8];
    if (g_sel >= vc && vc > 0) g_sel = vc - 1;
    if (g_sel < 0) g_sel = 0;
    if (g_scr > g_sel) g_scr = g_sel;
    if (g_sel >= g_scr + 5) g_scr = g_sel - 4;
    cur_gi = vis_map(g_sel);
    if (cur_gi >= 0) load_sel_hdr(cur_gi);

    dw_begin();
    dw_btn(6,   18, 36, 12, "Play", 1);
    dw_btn(44,  18, 34, 12, "Fav*", 0);
    dw_btn(80,  18, 32, 12, g_only_fav ? "Favs" : "All", g_only_fav);
    dw_btn(114, 18, 38, 12, "Store", 0);
    dw_btn(154, 18, 26, 12, "Rf", 0);

    dw_bevel(6, 32, 174, 56, 1, 0);
    if (vc == 0) {
        dw_text(10, 46, g_only_fav ? "No favorites yet" : "No .UZE on SD:/", 0);
        dw_text(10, 58, "Try [Store] to get ROMs", 3);
    } else {
        for (row = 0; row < 5; row++) {
            int vi = g_scr + row;
            int ry = 34 + row * 10;
            gi = vis_map(vi);
            if (gi < 0) break;
            if (vi == g_sel) dw_rect(8, ry, 170, 10, 3);
            ln[0] = g_fav[gi] ? '*' : ' ';
            ln[1] = ' ';
            {
                int k = 0;
                while (g_fn[gi][k] && k < 12) { ln[2 + k] = g_fn[gi][k]; k++; }
                ln[2 + k] = 0;
            }
            dw_text(10, ry + 1, ln, vi == g_sel ? 1 : 0);
        }
    }

    dw_bevel(6, 90, 174, 30, 2, 0);
    if (cur_gi >= 0) {
        dw_text(9, 93, h_title[0] ? h_title : g_fn[cur_gi], 3);
        ln[0] = 0;
        {
            int p = 0, i = 0;
            while (h_auth[i] && p < 14) ln[p++] = h_auth[i++];
            if (h_year >= 1980 && h_year <= 2099) {
                ln[p++] = ' ';
                fmt_int(yr, h_year);
                for (i = 0; yr[i] && p < 22; i++) ln[p++] = yr[i];
            }
            if (h_flags & 1) { ln[p++] = ' '; ln[p++] = 'M'; }
            if (h_flags & 2) { ln[p++] = ' '; ln[p++] = 'S'; }
            ln[p] = 0;
        }
        dw_text(9, 105, ln, 0);
    } else {
        dw_text(9, 98, "Select a game to launch", 0);
    }
    dl_flush();
}

int main(void) {
    scan_sd();
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        int vc = vis_count();
        if ((fl & 4) && (mb & 1)) {
            if (my >= 18 && my < 30) {
                if (mx < 43) launch_game(vis_map(g_sel));
                else if (mx < 79) {
                    int gi = vis_map(g_sel);
                    if (gi >= 0) { g_fav[gi] = (unsigned char)!g_fav[gi]; save_favs(); }
                } else if (mx < 113) { g_only_fav = !g_only_fav; g_sel = 0; g_scr = 0; }
                else if (mx < 153) chain_app("STORE");
                else scan_sd();
            } else if (my >= 34 && my < 84) {
                int r = (my - 34) / 10;
                int vi = g_scr + r;
                if (vi < vc) {
                    if (vi == g_sel) launch_game(vis_map(g_sel));
                    else g_sel = vi;
                }
            }
        } else if (k) {
            if (k == UOS_KEY_UP && g_sel > 0) g_sel--;
            else if (k == UOS_KEY_DOWN && g_sel + 1 < vc) g_sel++;
            else if (k == UOS_KEY_ENTER) launch_game(vis_map(g_sel));
            else if (k == 'f' || k == 'F') {
                int gi = vis_map(g_sel);
                if (gi >= 0) { g_fav[gi] = (unsigned char)!g_fav[gi]; save_favs(); }
            }
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
