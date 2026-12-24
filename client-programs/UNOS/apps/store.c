/* UNOS UzeNet ROM Store & Updater (STORE.UAP, kind=5, vmcc)
 * Browses all official UzeNet ROMs over UMX1 Stream 3 (op='M'), checks local
 * SD:/ .UZE filenames & CRC32 for [INST]/[UPD!]/[NEW], and launches or
 * streams-and-installs directly via Bootloader 6 AT+UNBOOT ("UNOS NET LAUNCH")! */
#include "unos_app.h"

#define PG_MAX 6
static char s_fn[PG_MAX][13];
static char s_rid[PG_MAX][9];
static char s_crc[PG_MAX][9];
static char s_tit[PG_MAX][15];
static int s_cnt, s_sel, s_page, s_pages, s_total;
static char s_filt[12];
static int s_flen;
static int s_info_mode, s_apps_mode;
static char info_hdr[22];
static char info_ln[7][29];
static int info_cnt;

/* Local SD ROM filenames + 8-hex CRC32 cache (up to 16) */
#define LOC_MAX 16
static char loc_fn[LOC_MAX][13];
static char loc_crc[LOC_MAX][9];
static int loc_cnt;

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

static char hex_nib(int v) {
    v = v & 15;
    return (char)(v < 10 ? ('0' + v) : ('A' + v - 10));
}

static void scan_local(void) {
    int i, cnt, j;
    loc_cnt = 0;
    host_io(MBOX_SD_LIST, 0, 0, 0);
    cnt = (int)g_io_aux;
    if (cnt > 32) cnt = 32;
    for (i = 0; i < cnt && loc_cnt < LOC_MAX; i++) {
        int r = host_io(MBOX_SD_LIST, 0, i, 0);
        if (r < 18) break;
        if (input.buf[13] == 3) {
            for (j = 0; j < 12; j++) loc_fn[loc_cnt][j] = (char)input.buf[j];
            loc_fn[loc_cnt][12] = 0;
            loc_crc[loc_cnt][0] = 0;
            if (host_io(MBOX_SD_LIST, 1, i, 0) >= 340) {
                host_io(MBOX_FILE_READ, 4, 334, 0);
                for (j = 0; j < 4; j++) {
                    unsigned char b = input.buf[3 - j];
                    loc_crc[loc_cnt][j * 2] = hex_nib(b >> 4);
                    loc_crc[loc_cnt][j * 2 + 1] = hex_nib(b);
                }
                loc_crc[loc_cnt][8] = 0;
            }
            loc_cnt++;
        }
    }
}

/* 0=NEW, 1=INST(match), 2=UPD!(different CRC) */
static int local_state(int idx) {
    int i;
    for (i = 0; i < loc_cnt; i++) {
        if (ci_eq(loc_fn[i], s_fn[idx])) {
            if (loc_crc[i][0] && s_crc[idx][0] && !ci_eq(loc_crc[i], s_crc[idx])) return 2;
            return 1;
        }
    }
    return 0;
}

static void req_page(int pg) {
    char q[22];
    int p = 0, i;
    s_info_mode = 0;
    s_cnt = 0; s_sel = 0;
    q[p++] = s_apps_mode ? 'A' : 'P';
    fmt_int(q + p, pg);
    while (q[p]) p++;
    if (s_flen > 0) {
        q[p++] = ':';
        for (i = 0; i < s_flen && p < 20; i++) q[p++] = s_filt[i];
    }
    q[p] = 0;
    for (i = 0; i < p; i++) input.buf[i] = (unsigned char)q[i];
    host_io(MBOX_UMX_SEND, 3, 'M', p);
}

static void req_info(int idx) {
    int i = 0;
    if (idx < 0 || idx >= s_cnt) return;
    s_info_mode = 1; info_cnt = 0; info_hdr[0] = 0;
    input.buf[0] = 'I';
    while (s_rid[idx][i] && i < 8) { input.buf[1 + i] = (unsigned char)s_rid[idx][i]; i++; }
    host_io(MBOX_UMX_SEND, 3, 'M', 1 + i);
}

static void parse_field(const unsigned char *src, int n, int *pos, char *dst, int cap) {
    int k = 0;
    while (*pos < n && src[*pos] != '|') {
        if (k + 1 < cap) dst[k++] = (char)src[*pos];
        (*pos)++;
    }
    if (*pos < n && src[*pos] == '|') (*pos)++;
    dst[k] = 0;
}

static void pump_rx(void) {
    int t, i;
    for (t = 0; t < 8; t++) {
        int n = host_io(MBOX_UMX_RECV, 1, 0, 48);
        if (n <= 0) break;
        if (input.buf[0] == 'S') {
            if (s_info_mode) {
                int ln = n - 1; if (ln > 21) ln = 21;
                for (i = 0; i < ln; i++) info_hdr[i] = (char)input.buf[1 + i];
                info_hdr[ln] = 0; info_cnt = 0;
            } else {
                int v = 0, fld = 0;
                s_cnt = 0; s_sel = 0;
                for (i = 1; i <= n; i++) {
                    unsigned char c = (i < n) ? input.buf[i] : ' ';
                    if (c >= '0' && c <= '9') v = v * 10 + (c - '0');
                    else {
                        if (fld == 0) s_total = v;
                        else if (fld == 1) s_page = v;
                        else if (fld == 2) s_pages = v;
                        fld++; v = 0;
                    }
                }
            }
        } else if (input.buf[0] == 'L' && n > 1) {
            if (s_info_mode) {
                if (info_cnt < 7) {
                    int ln = n - 1; if (ln > 28) ln = 28;
                    for (i = 0; i < ln; i++) info_ln[info_cnt][i] = (char)input.buf[1 + i];
                    info_ln[info_cnt][ln] = 0;
                    info_cnt++;
                }
            } else if (s_cnt < PG_MAX) {
                int pos = 1;
                char bld[6];
                parse_field(input.buf, n, &pos, s_fn[s_cnt], 13);
                parse_field(input.buf, n, &pos, s_rid[s_cnt], 9);
                parse_field(input.buf, n, &pos, s_crc[s_cnt], 9);
                parse_field(input.buf, n, &pos, bld, 6);
                parse_field(input.buf, n, &pos, s_tit[s_cnt], 15);
                s_cnt++;
            }
        }
    }
}

static void launch_or_get(int idx) {
    int st, i;
    const char *tgt;
    if (idx < 0 || idx >= s_cnt) return;
    if (s_apps_mode) {
        input.buf[0] = 'G';
        for (i = 0; s_fn[idx][i] && i < 12; i++) input.buf[1 + i] = (unsigned char)s_fn[idx][i];
        host_io(MBOX_UMX_SEND, 3, 'M', 1 + i);
        return;
    }
    st = local_state(idx);
    if (st == 1) {
        for (i = 0; s_fn[idx][i] && i < 12; i++) input.buf[i] = (unsigned char)s_fn[idx][i];
        input.buf[i] = 0;
        host_io(MBOX_LAUNCH_UZE, 0, 0, i);
    } else {
        tgt = s_rid[idx][0] ? s_rid[idx] : s_fn[idx];
        for (i = 0; tgt[i] && i < 12; i++) input.buf[i] = (unsigned char)tgt[i];
        input.buf[i] = 0;
        host_io(MBOX_LAUNCH_UZE, 1, 0, i);
    }
}

static void chain_app(const char *nm) {
    int i = 0;
    while (nm[i] && i < 10) { input.buf[i] = (unsigned char)nm[i]; i++; }
    input.buf[i] = 0;
    host_io(MBOX_LAUNCH_UAP, 0, 0, i);
}

static void render(void) {
    int row, st;
    char ln[30], nb[8];
    dw_begin();
    if (s_info_mode) {
        dw_btn(6, 18, 42, 12, "<Back", 0);
        dw_btn(52, 18, 66, 12, "Get / Play", 1);
        dw_text(122, 21, info_hdr, 3);
        dw_bevel(6, 33, 174, 86, 1, 0);
        for (row = 0; row < info_cnt; row++) {
            dw_text(9, 36 + row * 11, info_ln[row], row == 0 ? 3 : 0);
        }
        dl_flush();
        return;
    }
    dw_btn(6,   18, 14, 12, "<", 0);
    dw_btn(22,  18, 14, 12, ">", 0);
    dw_btn(38,  18, 34, 12, s_apps_mode ? "ROMs" : "Apps", s_apps_mode);
    dw_btn(74,  18, 30, 12, "Info", 0);
    dw_btn(106, 18, 42, 12, s_apps_mode ? "Run" : "Play", 1);
    dw_btn(150, 18, 30, 12, "Lib", 0);

    /* Filter + page counter */
    dw_bevel(6, 32, 108, 11, 1, 0);
    dw_text(9, 34, s_flen ? s_filt : "Type to search...", s_flen ? 3 : 2);
    ln[0] = 'P'; fmt_int(ln + 1, s_page + 1);
    {
        int p = 0; while (ln[p]) p++;
        ln[p++] = '/'; fmt_int(nb, s_pages > 0 ? s_pages : 1);
        { int i = 0; while (nb[i]) ln[p++] = nb[i++]; }
        ln[p] = 0;
    }
    dw_text(118, 34, ln, 0);

    dw_bevel(6, 45, 174, 65, 1, 0);
    if (s_cnt == 0) {
        dw_text(12, 68, "Loading UzeNet Store...", 3);
    } else {
        for (row = 0; row < s_cnt; row++) {
            int ry = 47 + row * 10;
            int fg = (row == s_sel) ? 1 : 0;
            if (row == s_sel) dw_rect(8, ry, 170, 10, 3);
            st = local_state(row);
            dw_text(10, ry + 1, s_tit[row][0] ? s_tit[row] : s_fn[row], fg);
            if (s_apps_mode) {
                dw_text(136, ry + 1, "OTA!", row == s_sel ? 1 : 3);
            } else {
                dw_text(136, ry + 1, st == 2 ? "UPD!" : (st == 1 ? "INST" : "NEW"), row == s_sel ? 1 : (st == 2 ? 3 : 0));
            }
        }
    }
    dw_text(8, 113, s_apps_mode ? "OTA installs & runs .UAP!" : "BL6 downloads & boots ROM!", 0);
    dl_flush();
}

int main(void) {
    scan_local();
    req_page(0);
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        pump_rx();
        if ((fl & 4) && (mb & 1)) {
            if (s_info_mode) {
                if (my >= 18 && my < 30) {
                    if (mx < 50) s_info_mode = 0;
                    else if (mx < 120) launch_or_get(s_sel);
                }
            } else if (my >= 18 && my < 30) {
                if (mx < 21 && s_page > 0) req_page(s_page - 1);
                else if (mx >= 22 && mx < 37 && s_page + 1 < s_pages) req_page(s_page + 1);
                else if (mx >= 38 && mx < 73) { s_apps_mode ^= 1; req_page(0); }
                else if (mx >= 74 && mx < 105 && !s_apps_mode) req_info(s_sel);
                else if (mx >= 106 && mx < 149) launch_or_get(s_sel);
                else if (mx >= 150) chain_app("GAMES");
            } else if (my >= 47 && my < 107) {
                int r = (my - 47) / 10;
                if (r >= 0 && r < s_cnt) {
                    if (r == s_sel) launch_or_get(s_sel);
                    else s_sel = r;
                }
            }
        } else if (k) {
            if (s_info_mode) {
                if (k == UOS_KEY_ESC || k == UOS_KEY_BKSP) s_info_mode = 0;
                else if (k == UOS_KEY_ENTER) launch_or_get(s_sel);
            } else if (k == UOS_KEY_UP && s_sel > 0) s_sel--;
            else if (k == UOS_KEY_DOWN && s_sel + 1 < s_cnt) s_sel++;
            else if (k == UOS_KEY_LEFT && s_page > 0) req_page(s_page - 1);
            else if (k == UOS_KEY_RIGHT && s_page + 1 < s_pages) req_page(s_page + 1);
            else if (k == UOS_KEY_BKSP || k == UOS_KEY_DEL) {
                if (s_flen > 0) { s_filt[--s_flen] = 0; req_page(0); }
            } else if (k == UOS_KEY_ENTER) {
                if (s_flen > 0 && s_cnt == 0) req_page(0);
                else launch_or_get(s_sel);
            } else if (k >= 32 && k <= 126 && s_flen < 10) {
                s_filt[s_flen++] = (char)k; s_filt[s_flen] = 0; req_page(0);
            }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
