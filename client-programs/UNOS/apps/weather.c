/* UNOS Graphical Live Weather, 5-Day Forecast & Precipitation Radar (WEATHER.UAP, kind=5)
 * Guests can enter any US ZIP (90210), UK postcode (SW1A 1AA), or city name!
 * Registered users automatically save their location & °F/°C preference.
 * Automatically pushes live temperature to the UNOS taskbar weather badge! */
#include "unos_app.h"

#define RW 64
#define RH 40
#define RSTRIDE 16
#define RBYTES (RSTRIDE * RH) /* 640 B */

static unsigned char radar[RBYTES];
static unsigned char radar_ok;
static unsigned char tab;       /* 0=Now, 1=5-Day, 2=Radar */
static unsigned char editing;   /* 1=typing ZIP/postcode/city */
static unsigned char unit_c;    /* 0=F, 1=C */
static unsigned char icon_id;   /* 0=Sun, 1=Partly, 2=Cloud, 3=Rain, 4=Snow, 5=Storm */
static char loc_name[26];
static char temp_str[10];
static char cond_str[22];
static char det1[28];
static char det2[28];
static char alert_str[28];
static char fday[5][28];
static char zip_in[18];
static int  zip_len;

static unsigned char rx_mode; /* 0=text line, 1=bin 0xCA, 2=bin row, 3=bin data */
static unsigned char rx_row, rx_bpos;
static char rx_line[64];
static int  rx_lpos;

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void wx_open(void) {
    const char *s = "weather";
    int i;
    for (i = 0; i < 7; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 7);
}

static void wx_send(const char *s) {
    int n = 0, i = 0, k;
    while (s[n]) n++;
    while (i < n) {
        int ch = (n - i > 26) ? 26 : (n - i);
        for (k = 0; k < ch; k++) input.buf[k] = (unsigned char)s[i + k];
        host_io(MBOX_NET_SEND, 0, 0, ch);
        i += ch;
    }
}

static void req_weather(const char *q) {
    char cmd[28];
    int p = 0, i = 0;
    if (q && q[0]) {
        cmd[p++] = 'Q'; cmd[p++] = ' '; cmd[p++] = unit_c ? 'C' : 'F'; cmd[p++] = ' ';
        while (q[i] && p < 25) cmd[p++] = q[i++];
    } else {
        cmd[p++] = 'G'; cmd[p++] = ' '; cmd[p++] = unit_c ? 'C' : 'F';
    }
    cmd[p++] = '\n'; cmd[p] = 0;
    radar_ok = 0;
    wx_send(cmd);
}

static void parse_line(void) {
    int i, v, neg;
    rx_line[rx_lpos] = 0;
    if (rx_lpos < 2) return;
    if (rx_line[0] == 'L') {
        scpy(loc_name, rx_line + 1, 25);
    } else if (rx_line[0] == 'N' && rx_lpos >= 6) {
        /* Format: N<icon> <int_temp> <temp_str>|<cond> */
        icon_id = (unsigned char)(rx_line[1] - '0');
        i = 3; neg = 0; v = 0;
        if (rx_line[i] == '-') { neg = 1; i++; }
        while (rx_line[i] >= '0' && rx_line[i] <= '9') { v = v * 10 + (rx_line[i] - '0'); i++; }
        if (neg) v = -v;
        if (v < -99) v = -99; if (v > 125) v = 125;
        /* Push live temp directly to UNOS taskbar weather badge! */
        input.buf[0] = (unsigned char)(v & 255);
        host_io(MBOX_BL6_PREF, 1, 13, 1);
        if (rx_line[i] == ' ') i++;
        int k = 0;
        while (rx_line[i] && rx_line[i] != '|' && k < 9) temp_str[k++] = rx_line[i++];
        temp_str[k] = 0;
        if (rx_line[i] == '|') i++;
        scpy(cond_str, rx_line + i, 21);
    } else if (rx_line[0] == 'D') {
        scpy(det1, rx_line + 1, 27);
    } else if (rx_line[0] == 'W') {
        scpy(det2, rx_line + 1, 27);
    } else if (rx_line[0] == 'A') {
        scpy(alert_str, rx_line + 1, 27);
    } else if (rx_line[0] == 'F' && rx_line[1] >= '0' && rx_line[1] <= '4') {
        scpy(fday[rx_line[1] - '0'], rx_line + 2, 27);
    }
}

static void poll_net(void) {
    int t, i, n;
    for (t = 0; t < 12; t++) {
        n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rx_mode == 0) {
                if (b == 0xFE) rx_mode = 1;
                else if (b == '\n') { parse_line(); rx_lpos = 0; }
                else if (b != '\r' && rx_lpos < 62) rx_line[rx_lpos++] = (char)b;
            } else if (rx_mode == 1) {
                rx_mode = (b == 0xCA) ? 2 : 0;
            } else if (rx_mode == 2) {
                rx_row = b; rx_bpos = 0; rx_mode = 3;
            } else if (rx_mode == 3) {
                if (rx_row < RH && rx_bpos < RSTRIDE) {
                    radar[(int)rx_row * RSTRIDE + rx_bpos] = b;
                }
                if (++rx_bpos >= RSTRIDE) {
                    if (rx_row >= RH - 1) radar_ok = 1;
                    rx_mode = 0;
                }
            }
        }
    }
}

static void draw_wx_icon(int x, int y, int id) {
    dw_bevel(x, y, 36, 30, 1, 0);
    if (id == 0) { /* Sun */
        dw_circle(x + 18, y + 15, 7, 3, 0);
        dw_line(x + 18, y + 3,  x + 18, y + 6,  3);
        dw_line(x + 18, y + 24, x + 18, y + 27, 3);
        dw_line(x + 6,  y + 15, x + 9,  y + 15, 3);
        dw_line(x + 27, y + 15, x + 30, y + 15, 3);
        dw_line(x + 9,  y + 7,  x + 12, y + 10, 3);
        dw_line(x + 24, y + 20, x + 27, y + 23, 3);
        dw_line(x + 27, y + 7,  x + 24, y + 10, 3);
        dw_line(x + 9,  y + 23, x + 12, y + 20, 3);
    } else if (id == 1) { /* Partly Cloudy */
        dw_circle(x + 13, y + 11, 5, 3, 0);
        dw_circle(x + 17, y + 17, 6, 2, 0);
        dw_circle(x + 24, y + 18, 5, 2, 0);
        dw_rect(x + 12, y + 18, 17, 6, 2);
    } else { /* Cloud + optional Rain/Snow/Storm */
        dw_circle(x + 13, y + 12, 6, 2, 0);
        dw_circle(x + 21, y + 11, 7, 2, 0);
        dw_rect(x + 8, y + 12, 20, 7, 2);
        if (id == 3) { /* Rain */
            dw_line(x + 11, y + 21, x + 9,  y + 26, 3);
            dw_line(x + 18, y + 21, x + 16, y + 26, 3);
            dw_line(x + 25, y + 21, x + 23, y + 26, 3);
        } else if (id == 4) { /* Snow */
            dw_rect(x + 10, y + 22, 2, 2, 0);
            dw_rect(x + 17, y + 24, 2, 2, 0);
            dw_rect(x + 24, y + 22, 2, 2, 0);
        } else if (id == 5) { /* Storm */
            dw_line(x + 18, y + 19, x + 14, y + 24, 0);
            dw_line(x + 14, y + 24, x + 20, y + 24, 0);
            dw_line(x + 20, y + 24, x + 16, y + 28, 0);
        }
    }
}

static void draw_radar_2bpp(int vx0, int vy0) {
    int y, bx, px;
    dw_bevel(vx0 - 1, vy0 - 1, RW * 2 + 2, RH + 2, 1, 0);
    for (y = 0; y < RH; y++) {
        int roff = y * RSTRIDE;
        int run_s = 0, run_c = -1;
        for (bx = 0; bx < RSTRIDE; bx++) {
            unsigned char b = radar[roff + bx];
            for (px = 0; px < 4; px++) {
                int c = (b >> (6 - (px << 1))) & 3;
                int x = (bx << 2) + px;
                if (c != run_c) {
                    if (run_c >= 0 && run_c != 1) dw_rect(vx0 + (run_s << 1), vy0 + y, (x - run_s) << 1, 1, run_c);
                    run_s = x; run_c = c;
                }
            }
        }
        if (run_c >= 0 && run_c != 1) dw_rect(vx0 + (run_s << 1), vy0 + y, (RW - run_s) << 1, 1, run_c);
    }
    /* City crosshair */
    dw_line(vx0 + RW - 5, vy0 + RH / 2, vx0 + RW + 5, vy0 + RH / 2, 0);
    dw_line(vx0 + RW, vy0 + RH / 2 - 4, vx0 + RW, vy0 + RH / 2 + 4, 0);
}

static void render(void) {
    int i;
    char zbuf[26];
    dw_begin();

    /* Top bar: Now / 5-Day / Radar / ZIP / Unit */
    dw_btn(6,   17, 36, 12, "Now",   tab == 0);
    dw_btn(44,  17, 42, 12, "5-Day", tab == 1);
    dw_btn(88,  17, 42, 12, "Radar", tab == 2);
    dw_btn(132, 17, 26, 12, "ZIP",   editing);
    dw_btn(160, 17, 20, 12, unit_c ? "C" : "F", 0);

    if (editing) {
        dw_bevel(6, 33, 174, 34, 2, 1);
        dw_text(10, 36, "Enter ZIP / UK Post / City:", 0);
        dw_bevel(10, 48, 134, 13, 1, 0);
        for (i = 0; i < zip_len && i < 16; i++) zbuf[i] = zip_in[i];
        zbuf[i] = '_'; zbuf[i + 1] = 0;
        dw_text(13, 51, zbuf, 0);
        dw_btn(147, 48, 29, 13, "Go", 1);
        dw_text(10, 74, "Ex: 90210, SW1A 1AA, Tokyo", 3);
        dw_text(10, 86, "Guests: session  Users: saved", 3);
        dl_flush();
        return;
    }

    if (tab == 0) {
        dw_text(8, 32, loc_name[0] ? loc_name : "Loading weather...", 0);
        draw_wx_icon(8, 43, (int)icon_id);
        dw_text(50, 45, temp_str[0] ? temp_str : "--", 3);
        dw_text(50, 57, cond_str[0] ? cond_str : "Fetching...", 0);
        dw_text(8,  77, det1, 0);
        dw_text(8,  88, det2, 3);
        if (alert_str[0]) {
            dw_rect(6, 100, 174, 12, 3);
            dw_text(9, 102, alert_str, 1);
        } else {
            dw_text(8, 103, "Click [ZIP] to change loc", 3);
        }
    } else if (tab == 1) {
        dw_text(8, 32, loc_name, 3);
        for (i = 0; i < 5; i++) {
            int y = 43 + i * 13;
            dw_rect(6, y, 174, 12, (i & 1) ? 2 : 1);
            dw_text(9, y + 2, fday[i][0] ? fday[i] : "...", 0);
        }
        dw_text(8, 110, "5-Day Forecast (Open-Meteo)", 3);
    } else {
        dw_text(8, 31, loc_name[0] ? loc_name : "Precipitation Radar", 0);
        if (radar_ok) {
            draw_radar_2bpp(29, 46);
            dw_text(8, 94, "Light:Gray  Mod:Acc  Hvy:Blk", 3);
        } else {
            dw_bevel(28, 45, RW * 2 + 2, RH + 2, 2, 0);
            dw_text(44, 62, "Loading Radar...", 0);
        }
        dw_text(8, 112, "Click Radar to refresh", 3);
    }
    dl_flush();
}

int main(void) {
    char clip[24];
    int cl;
    tab = 0; editing = 0; radar_ok = 0; rx_mode = 0; rx_lpos = 0; zip_len = 0; zip_in[0] = 0;
    loc_name[0] = 0; temp_str[0] = 0; cond_str[0] = 0; det1[0] = 0; det2[0] = 0; alert_str[0] = 0;
    host_io(MBOX_BL6_PREF, 0, 0, 0);
    unit_c = (unsigned char)((input.buf[10] & 4) != 0);

    wx_open();
    /* Check if Quick Launcher passed a ZIP/city via clipboard */
    cl = host_io(MBOX_CLIP, 0, 0, 20);
    if (cl > 0 && cl <= 18) {
        int i, ok = 1;
        for (i = 0; i < cl; i++) {
            clip[i] = (char)input.buf[i];
            if (clip[i] < 32 || clip[i] > 126) ok = 0;
        }
        clip[cl] = 0;
        /* Only auto-use clipboard if it looks like a short zip/city without http */
        if (ok && cl >= 3 && clip[0] != 'h' && clip[0] != '/') req_weather(clip);
        else req_weather(0);
    } else {
        req_weather(0);
    }

    for (;;) {
        unsigned char fl = input.flags;
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        poll_net();
        if (k) {
            if (editing) {
                if (k == UOS_KEY_ESC) editing = 0;
                else if (k == UOS_KEY_ENTER) {
                    editing = 0;
                    if (zip_len > 0) req_weather(zip_in);
                } else if (k == UOS_KEY_BKSP) {
                    if (zip_len > 0) zip_in[--zip_len] = 0;
                } else if (k >= 32 && k < 127 && zip_len < 16) {
                    zip_in[zip_len++] = (char)k; zip_in[zip_len] = 0;
                }
            } else {
                if (k == 'z' || k == 'Z') { editing = 1; zip_len = 0; zip_in[0] = 0; }
                else if (k == 'r' || k == 'R') { tab = 2; radar_ok = 0; wx_send("R\n"); }
                else if (k == '1') tab = 0;
                else if (k == '2') tab = 1;
                else if (k == '3') { tab = 2; if (!radar_ok) wx_send("R\n"); }
            }
        }
        if ((fl & 4) && (mb & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 43) { editing = 0; tab = 0; }
                else if (mx < 87) { editing = 0; tab = 1; }
                else if (mx < 131) { editing = 0; tab = 2; radar_ok = 0; wx_send("R\n"); }
                else if (mx < 159) { editing = (unsigned char)!editing; }
                else {
                    unsigned char loc;
                    unit_c = (unsigned char)!unit_c;
                    host_io(MBOX_BL6_PREF, 0, 0, 0);
                    loc = input.buf[10];
                    if (unit_c) loc |= 4; else loc &= (unsigned char)~4;
                    input.buf[0] = loc;
                    host_io(MBOX_BL6_PREF, 1, 12, 1);
                    req_weather(zip_in[0] ? zip_in : 0);
                }
            } else if (editing && my >= 48 && my < 61 && mx >= 147) {
                editing = 0;
                if (zip_len > 0) req_weather(zip_in);
            }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
