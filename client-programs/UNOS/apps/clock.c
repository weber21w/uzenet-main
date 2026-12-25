/* UNOS Day-Planner Calendar, World Clock & Alarm/Pomodoro Timer (CLOCK.UAP, kind=5)
 * Click any day to view or edit persistent event notes (saved to H:/.unos_cal.json)!
 * Honors 12h/24h & DD/MM locale flags and uses real ESP8266 NTP UTC + APU alarm chime. */
#include "unos_app.h"

static unsigned char pref[18];
static int utc_base;
static int view_y, view_m; /* 1..12 */
static int cur_y, cur_m, cur_d;
static int sel_d;          /* selected day 1..31 */
static unsigned char tab;
static unsigned char editing;
static unsigned int ev_mask; /* bit (d-1) set when day d has a saved event */
static char ev_text[26];
static char ev_in[24];
static int ev_len;
static char rx_line[48];
static int rx_pos;
static int tmr_sec;
static unsigned char tmr_run, tmr_ring;
static int tick_div;

static const int kMd[12] = { 31,28,31,30,31,30,31,31,30,31,30,31 };
static const char *const kMon[12] = {
    "Jan","Feb","Mar","Apr","May","Jun","Jul","Aug","Sep","Oct","Nov","Dec"
};
static const char *const kCity[6] = { "UTC", "London", "NewYork", "Chicago", "Tokyo", "Sydney" };
static const int kCityOff[6] = { 0, 0, -5, -6, 9, 10 };

static int is_leap(int y) { return ((y % 4 == 0) && (y % 100 != 0)) || (y % 400 == 0); }

static int days_in_m(int y, int m) {
    if (m == 2 && is_leap(y)) return 29;
    return kMd[m - 1];
}

static void days_to_ymd(int z, int *oy, int *om, int *od) {
    int era, doe, yoe, y, doy, mp, d, m;
    z = z + 719468;
    era = (z >= 0 ? z : z - 146096) / 146097;
    doe = z - era * 146097;
    yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    y = yoe + era * 400;
    doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    mp = (5 * doy + 2) / 153;
    d = doy - (153 * mp + 2) / 5 + 1;
    m = mp + (mp < 10 ? 3 : -9);
    if (m <= 2) y = y + 1;
    *oy = y; *om = m; *od = d;
}

static int dow(int y, int m, int d) {
    static const int t[12] = { 0,3,2,5,0,3,5,1,4,6,2,4 };
    if (m < 3) y = y - 1;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

static void fmt2(char *dst, int v) {
    if (v < 0) v = 0;
    dst[0] = (char)('0' + (v / 10) % 10);
    dst[1] = (char)('0' + (v % 10));
}

static void fmt_hm(char *dst, int h, int m, int clk12) {
    int hh = h;
    if (clk12) { hh = h % 12; if (hh == 0) hh = 12; }
    fmt2(dst, hh); dst[2] = ':'; fmt2(dst + 3, m);
    if (clk12) { dst[5] = (h >= 12) ? 'p' : 'a'; dst[6] = 0; }
    else dst[5] = 0;
}

static void cal_open(void) {
    const char *s = "calendar";
    int i;
    for (i = 0; i < 8; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 8);
}

static void cal_send(const char *s) {
    int n = 0, i = 0, k;
    while (s[n]) n++;
    while (i < n) {
        int ch = (n - i > 26) ? 26 : (n - i);
        for (k = 0; k < ch; k++) input.buf[k] = (unsigned char)s[i + k];
        host_io(MBOX_NET_SEND, 0, 0, ch);
        i += ch;
    }
}

static void cal_req_month(void) {
    char cmd[18]; int p = 0;
    cmd[p++] = 'M'; cmd[p++] = ' ';
    fmt_int(cmd + p, view_y); while (cmd[p]) p++;
    cmd[p++] = ' '; fmt_int(cmd + p, view_m); while (cmd[p]) p++;
    cmd[p++] = '\n'; cmd[p] = 0;
    cal_send(cmd);
}

static void cal_req_day(void) {
    char cmd[20]; int p = 0;
    cmd[p++] = 'G'; cmd[p++] = ' ';
    fmt_int(cmd + p, view_y); while (cmd[p]) p++;
    cmd[p++] = '-'; fmt2(cmd + p, view_m); p += 2;
    cmd[p++] = '-'; fmt2(cmd + p, sel_d); p += 2;
    cmd[p++] = '\n'; cmd[p] = 0;
    cal_send(cmd);
}

static void cal_save_day(void) {
    char cmd[44]; int p = 0, i = 0;
    cmd[p++] = 'S'; cmd[p++] = ' ';
    fmt_int(cmd + p, view_y); while (cmd[p]) p++;
    cmd[p++] = '-'; fmt2(cmd + p, view_m); p += 2;
    cmd[p++] = '-'; fmt2(cmd + p, sel_d); p += 2;
    cmd[p++] = ' ';
    while (ev_in[i] && p < 41) cmd[p++] = ev_in[i++];
    cmd[p++] = '\n'; cmd[p] = 0;
    cal_send(cmd);
}

static void poll_net(void) {
    int t, i, n;
    for (t = 0; t < 8; t++) {
        n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (b == '\n') {
                rx_line[rx_pos] = 0;
                if (rx_pos >= 2 && rx_line[0] == 'M') {
                    unsigned int m = 0;
                    int k = 1;
                    while (rx_line[k]) {
                        char c = rx_line[k++];
                        unsigned int v = (c >= '0' && c <= '9') ? (unsigned int)(c - '0') :
                                         (c >= 'A' && c <= 'F') ? (unsigned int)(c - 'A' + 10) : 0;
                        m = (m << 4) | v;
                    }
                    ev_mask = m;
                } else if (rx_pos >= 1 && rx_line[0] == 'E') {
                    int k = 0;
                    while (rx_line[1 + k] && k < 25) { ev_text[k] = rx_line[1 + k]; k++; }
                    ev_text[k] = 0;
                }
                rx_pos = 0;
            } else if (b != '\r' && rx_pos < 46) rx_line[rx_pos++] = (char)b;
        }
    }
}

static void sync_prefs(void) {
    int i, u, tz, loc_u;
    host_io(MBOX_BL6_PREF, 0, 0, 0);
    for (i = 0; i < 18; i++) pref[i] = input.buf[i];
    u = ((int)pref[14]) | ((int)pref[15] << 8) | ((int)pref[16] << 16) | ((int)pref[17] << 24);
    if (u > 1700000000) utc_base = u;
    else if (!utc_base) utc_base = 1798156800;
    tz = (signed char)pref[7];
    if (tz == 127) tz = -6;
    loc_u = utc_base + tz * 3600;
    days_to_ymd(loc_u / 86400, &cur_y, &cur_m, &cur_d);
    if (!view_y) { view_y = cur_y; view_m = cur_m; sel_d = cur_d; }
}

static void render(void) {
    int clk12 = (pref[10] & 2) != 0;
    char buf[28];
    int i;
    dw_begin();

    dw_btn(6,   17, 56, 12, "Calendar", tab == 0);
    dw_btn(65,  17, 56, 12, "World",    tab == 1);
    dw_btn(124, 17, 56, 12, "Timer",    tab == 2);

    if (tab == 0) {
        int fd, nd, r, c, d;
        dw_btn(6, 31, 16, 11, "<", 0);
        dw_btn(116, 31, 16, 11, ">", 0);
        dw_btn(135, 31, 45, 11, editing ? "Save" : "+Note", editing);
        buf[0] = kMon[view_m - 1][0]; buf[1] = kMon[view_m - 1][1]; buf[2] = kMon[view_m - 1][2];
        buf[3] = ' '; fmt_int(buf + 4, view_y);
        dw_text(34, 33, buf, 0);
        if (editing) {
            dw_bevel(6, 48, 174, 34, 2, 1);
            buf[0] = 'E'; buf[1] = 'v'; buf[2] = 'e'; buf[3] = 'n'; buf[4] = 't'; buf[5] = ' ';
            fmt2(buf + 6, view_m); buf[8] = '/'; fmt2(buf + 9, sel_d); buf[11] = ':'; buf[12] = 0;
            dw_text(10, 51, buf, 0);
            dw_bevel(10, 63, 166, 13, 1, 0);
            for (i = 0; i < ev_len && i < 22; i++) buf[i] = ev_in[i];
            buf[i] = '_'; buf[i + 1] = 0;
            dw_text(13, 66, buf, 0);
            dw_text(10, 88, "Enter=Save (blank clears)", 3);
            dw_text(10, 100, "Saved to H:/.unos_cal.json", 3);
            dl_flush();
            return;
        }
        dw_text(10, 44, "Su Mo Tu We Th Fr Sa", 3);
        fd = dow(view_y, view_m, 1);
        nd = days_in_m(view_y, view_m);
        d = 1;
        for (r = 0; r < 6 && d <= nd; r++) {
            for (c = 0; c < 7 && d <= nd; c++) {
                int x, y, is_today, is_sel, has_ev;
                if (r == 0 && c < fd) continue;
                x = 10 + c * 24;
                y = 54 + r * 9;
                is_today = (view_y == cur_y && view_m == cur_m && d == cur_d);
                is_sel = (d == sel_d);
                has_ev = ((ev_mask >> (d - 1)) & 1u) != 0;
                if (is_today) dw_rect(x - 2, y - 1, 16, 8, 3);
                else if (is_sel) dw_rect(x - 2, y - 1, 16, 8, 2);
                fmt2(buf, d); buf[2] = 0;
                dw_text(x, y, buf, is_today ? 1 : 0);
                if (has_ev) dw_rect(x + 12, y, 2, 2, is_today ? 1 : 3);
                d++;
            }
        }
        /* Event note bar at bottom */
        dw_rect(6, 109, 174, 11, 2);
        fmt2(buf, sel_d); buf[2] = ':'; buf[3] = ' ';
        if (ev_text[0]) {
            i = 0; while (ev_text[i] && i < 21) { buf[4 + i] = ev_text[i]; i++; }
            buf[4 + i] = 0;
        } else {
            const char *no = "Click day / +Note";
            i = 0; while (no[i]) { buf[4 + i] = no[i]; i++; }
            buf[4 + i] = 0;
        }
        dw_text(9, 111, buf, 0);
    } else if (tab == 1) {
        int sec_day = utc_base % 86400;
        if (sec_day < 0) sec_day += 86400;
        for (i = 0; i < 6; i++) {
            int cs = sec_day + kCityOff[i] * 3600;
            int h, m, y = 34 + i * 13;
            while (cs < 0) cs += 86400;
            cs = cs % 86400;
            h = cs / 3600; m = (cs % 3600) / 60;
            dw_rect(6, y, 174, 11, (i & 1) ? 2 : 1);
            dw_text(10, y + 2, kCity[i], 0);
            fmt_hm(buf, h, m, clk12);
            dw_text(120, y + 2, buf, 3);
        }
        dw_text(8, 113, clk12 ? "12-Hr (Settings>Locale)" : "24-Hr (Settings>Locale)", 3);
    } else {
        int mm = tmr_sec / 60, ss = tmr_sec % 60;
        dw_bevel(34, 34, 118, 22, tmr_ring ? 3 : 2, 0);
        fmt2(buf, mm); buf[2] = ':'; fmt2(buf + 3, ss); buf[5] = 0;
        dw_text(74, 41, buf, tmr_ring ? 1 : 0);
        dw_btn(8,   62, 54, 13, tmr_run ? "Pause" : "Start", tmr_run);
        dw_btn(66,  62, 54, 13, "Reset", 0);
        dw_btn(124, 62, 54, 13, "Chime", 0);
        dw_btn(8,   80, 54, 12, "25m Pom", 0);
        dw_btn(66,  80, 54, 12, "5m Brk",  0);
        dw_btn(124, 80, 54, 12, "+1 Min",  0);
        dw_text(8, 102, tmr_ring ? "TIME UP! (APU Chime)" : (tmr_run ? "Timer running..." : "Pomodoro / Countdown"), 3);
    }
    dl_flush();
}

int main(void) {
    tmr_sec = 25 * 60; tmr_run = 0; tmr_ring = 0; tab = 0; editing = 0; tick_div = 0;
    ev_mask = 0; ev_text[0] = 0; ev_in[0] = 0; ev_len = 0; rx_pos = 0;
    sync_prefs();
    cal_open();
    cal_req_month();
    cal_req_day();

    for (;;) {
        unsigned char fl = input.flags;
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (fl & 8) {
            if (++tick_div >= 10) {
                tick_div = 0; utc_base++;
                if (tmr_run && tmr_sec > 0) {
                    if (--tmr_sec == 0) {
                        tmr_run = 0; tmr_ring = 1;
                        input.buf[0] = 1; host_io(MBOX_BL6_PREF, 1, 15, 1);
                    }
                }
            }
        }
        poll_net();
        if (k && tab == 0) {
            if (editing) {
                if (k == UOS_KEY_ESC) editing = 0;
                else if (k == UOS_KEY_ENTER) { editing = 0; cal_save_day(); }
                else if (k == UOS_KEY_BKSP) { if (ev_len > 0) ev_in[--ev_len] = 0; }
                else if (k >= 32 && k < 127 && ev_len < 22) { ev_in[ev_len++] = (char)k; ev_in[ev_len] = 0; }
            } else if (k == 'n' || k == 'N') {
                int i = 0; editing = 1;
                while (ev_text[i] && i < 22) { ev_in[i] = ev_text[i]; i++; }
                ev_in[i] = 0; ev_len = i;
            }
        }
        if ((fl & 4) && (mb & 1)) {
            if (my >= 17 && my < 29) {
                editing = 0;
                if (mx < 64) tab = 0;
                else if (mx < 123) { tab = 1; sync_prefs(); }
                else tab = 2;
            } else if (tab == 0 && my >= 31 && my < 42) {
                if (mx < 28) { editing = 0; if (--view_m < 1) { view_m = 12; view_y--; } sel_d = 1; cal_req_month(); cal_req_day(); }
                else if (mx >= 114 && mx < 134) { editing = 0; if (++view_m > 12) { view_m = 1; view_y++; } sel_d = 1; cal_req_month(); cal_req_day(); }
                else if (mx >= 134) {
                    if (editing) { editing = 0; cal_save_day(); }
                    else {
                        int i = 0; editing = 1;
                        while (ev_text[i] && i < 22) { ev_in[i] = ev_text[i]; i++; }
                        ev_in[i] = 0; ev_len = i;
                    }
                }
            } else if (tab == 0 && !editing && my >= 54 && my < 108) {
                int r = (my - 54) / 9;
                int c = (mx - 8) / 24;
                int fd = dow(view_y, view_m, 1);
                int nd = days_in_m(view_y, view_m);
                int d = r * 7 + c - fd + 1;
                if (c >= 0 && c < 7 && d >= 1 && d <= nd) {
                    sel_d = d;
                    cal_req_day();
                }
            } else if (tab == 2) {
                if (my >= 62 && my < 75) {
                    if (mx < 64) { tmr_ring = 0; if (tmr_sec > 0) tmr_run = (unsigned char)!tmr_run; }
                    else if (mx < 122) { tmr_run = 0; tmr_ring = 0; tmr_sec = 25 * 60; }
                    else { input.buf[0] = 1; host_io(MBOX_BL6_PREF, 1, 15, 1); }
                } else if (my >= 80 && my < 92) {
                    tmr_ring = 0;
                    if (mx < 64) { tmr_run = 0; tmr_sec = 25 * 60; }
                    else if (mx < 122) { tmr_run = 0; tmr_sec = 5 * 60; }
                    else { tmr_sec += 60; if (tmr_sec > 99 * 60) tmr_sec = 99 * 60; }
                }
            }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
