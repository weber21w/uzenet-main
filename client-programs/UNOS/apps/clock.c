/* UNOS Calendar, World Clock & Alarm/Pomodoro Timer (CLOCK.UAP, kind=5)
 * Click the taskbar clock to open! Honors 12h/24h & DD/MM locale flags and
 * uses real ESP8266 NTP UTC epoch + APU alarm chime. */
#include "unos_app.h"

static unsigned char pref[18];
static int utc_base;
static int view_y, view_m; /* 1..12 */
static int cur_y, cur_m, cur_d;
static unsigned char tab;
static int tmr_sec;        /* countdown remaining seconds */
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

/* Civil date from Unix days since 1970-01-01 (Howard Hinnant algorithm) */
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

/* Day of week for (y, m, d): 0=Sun .. 6=Sat (Sakamoto) */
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
    fmt2(dst, hh);
    dst[2] = ':';
    fmt2(dst + 3, m);
    if (clk12) { dst[5] = (h >= 12) ? 'p' : 'a'; dst[6] = 0; }
    else dst[5] = 0;
}

static void sync_prefs(void) {
    int i, u, tz, loc_u;
    host_io(MBOX_BL6_PREF, 0, 0, 0);
    for (i = 0; i < 18; i++) pref[i] = input.buf[i];
    u = ((int)pref[14]) | ((int)pref[15] << 8) | ((int)pref[16] << 16) | ((int)pref[17] << 24);
    if (u > 1700000000) utc_base = u;
    else if (!utc_base) utc_base = 1798156800; /* 2026-12-25 fallback */
    tz = (signed char)pref[7];
    if (tz == 127) tz = -6;
    loc_u = utc_base + tz * 3600;
    days_to_ymd(loc_u / 86400, &cur_y, &cur_m, &cur_d);
    if (!view_y) { view_y = cur_y; view_m = cur_m; }
}

static void render(void) {
    int clk12 = (pref[10] & 2) != 0;
    int dmy   = (pref[10] & 8) != 0;
    char buf[26];
    int i;
    dw_begin();

    dw_btn(6,   17, 56, 12, "Calendar", tab == 0);
    dw_btn(65,  17, 56, 12, "World",    tab == 1);
    dw_btn(124, 17, 56, 12, "Timer",    tab == 2);

    if (tab == 0) {
        int fd, nd, r, c, d;
        dw_btn(6, 32, 16, 11, "<", 0);
        dw_btn(164, 32, 16, 11, ">", 0);
        buf[0] = kMon[view_m - 1][0]; buf[1] = kMon[view_m - 1][1]; buf[2] = kMon[view_m - 1][2];
        buf[3] = ' '; fmt_int(buf + 4, view_y);
        dw_text(64, 34, buf, 0);
        dw_text(10, 46, "Su Mo Tu We Th Fr Sa", 3);
        fd = dow(view_y, view_m, 1);
        nd = days_in_m(view_y, view_m);
        d = 1;
        for (r = 0; r < 6 && d <= nd; r++) {
            for (c = 0; c < 7 && d <= nd; c++) {
                int x, y;
                if (r == 0 && c < fd) continue;
                x = 10 + c * 24;
                y = 56 + r * 9;
                if (view_y == cur_y && view_m == cur_m && d == cur_d) {
                    dw_rect(x - 2, y - 1, 16, 9, 3);
                    fmt2(buf, d); buf[2] = 0;
                    dw_text(x, y, buf, 1);
                } else {
                    fmt2(buf, d); buf[2] = 0;
                    dw_text(x, y, buf, 0);
                }
                d++;
            }
        }
        /* Today footer in locale format */
        buf[0] = 'T'; buf[1] = 'o'; buf[2] = 'd'; buf[3] = 'a'; buf[4] = 'y'; buf[5] = ':'; buf[6] = ' ';
        if (dmy) { fmt2(buf + 7, cur_d); buf[9] = '/'; fmt2(buf + 10, cur_m); }
        else     { fmt2(buf + 7, cur_m); buf[9] = '/'; fmt2(buf + 10, cur_d); }
        buf[12] = '/'; fmt_int(buf + 13, cur_y);
        dw_text(10, 112, buf, 3);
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
    tmr_sec = 25 * 60; tmr_run = 0; tmr_ring = 0; tab = 0; tick_div = 0;
    sync_prefs();
    for (;;) {
        unsigned char fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (fl & 8) {
            if (++tick_div >= 10) {
                tick_div = 0;
                utc_base++;
                if (tmr_run && tmr_sec > 0) {
                    if (--tmr_sec == 0) {
                        tmr_run = 0; tmr_ring = 1;
                        input.buf[0] = 1; host_io(MBOX_BL6_PREF, 1, 15, 1);
                    }
                }
            }
        }
        if ((fl & 4) && (mb & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 64) tab = 0;
                else if (mx < 123) { tab = 1; sync_prefs(); }
                else tab = 2;
            } else if (tab == 0 && my >= 32 && my < 43) {
                if (mx < 30) { if (--view_m < 1) { view_m = 12; view_y--; } }
                else if (mx >= 156) { if (++view_m > 12) { view_m = 1; view_y++; } }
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
