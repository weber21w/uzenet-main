/* UNOS UzeNetBrowser v2 (Chromium Visual + Reader Client) — WEB.UAP, kind=5
 * Connects through UNOS Hub Stream 4 ("web2") directly to uzenet-web2.service
 * (Playwright Chromium). Renders live 80x56 4-color (2bpp) pages (160x56 normal,
 * 240x112 when [+] Maximized!), real mouse clicks, scrolling, Back/Fwd, Reader
 * Mode toggle, form typing, and persistent H:/ bookmarks! */
#include "unos_app.h"

#define VW 80
#define VH 44
#define VSTRIDE 20
#define VBYTES (VSTRIDE * VH) /* 880 B */

static unsigned char fb[VBYTES];
static unsigned char fb_ok;
static unsigned char vmode;      /* 0=Visual Chromium, 1=Reader Mode */
static unsigned char edit_mode;  /* 0=Browse, 1=URL input, 2=Form text input */
static char title_str[26];
static char url_in[36];
static int url_len;
static unsigned char rx_st, rx_row, rx_bpos;
static char rx_line[64];
static int rx_lpos;

static int is_max(void) { return (input.win_x == 0 && input.win_y == 0); }

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void w2_open(void) {
    const char *s = "web2";
    int i;
    for (i = 0; i < 4; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 4);
}

static void w2_send(const char *s) {
    int n = 0, i = 0, k;
    while (s[n]) n++;
    while (i < n) {
        int ch = (n - i > 26) ? 26 : (n - i);
        for (k = 0; k < ch; k++) input.buf[k] = (unsigned char)s[i + k];
        host_io(MBOX_NET_SEND, 0, 0, ch);
        i += ch;
    }
}

static void send_click(int vx, int vy) {
    char cmd[18]; int p = 0;
    cmd[p++] = 'C'; cmd[p++] = ' ';
    fmt_int(cmd + p, vx); while (cmd[p]) p++;
    cmd[p++] = ' ';
    fmt_int(cmd + p, vy); while (cmd[p]) p++;
    cmd[p++] = '\n'; cmd[p] = 0;
    w2_send(cmd);
}

static void parse_line(void) {
    rx_line[rx_lpos] = 0;
    if (rx_lpos < 2) return;
    if (rx_line[0] == 'T') {
        vmode = (unsigned char)(rx_line[1] == '1');
        scpy(title_str, rx_line + 2, 25);
    } else if (rx_line[0] == 'F') {
        /* Form input focused in Chromium -> pop inline text box! */
        edit_mode = 2;
        scpy(url_in, rx_line + 1, 34);
        url_len = 0; while (url_in[url_len]) url_len++;
    }
}

static void poll_net(void) {
    int t, i, n;
    for (t = 0; t < 14; t++) {
        n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rx_st == 0) {
                if (b == 0xFE) rx_st = 1;
                else if (b == '\n') { parse_line(); rx_lpos = 0; }
                else if (b != '\r' && rx_lpos < 62) rx_line[rx_lpos++] = (char)b;
            } else if (rx_st == 1) {
                rx_st = (b == 0xCC) ? 2 : 0;
            } else if (rx_st == 2) {
                rx_row = b; rx_bpos = 0; rx_st = 3;
            } else if (rx_st == 3) {
                if (rx_row < VH && rx_bpos < VSTRIDE) {
                    fb[(int)rx_row * VSTRIDE + rx_bpos] = b;
                }
                if (++rx_bpos >= VSTRIDE) {
                    if (rx_row >= VH - 1) fb_ok = 1;
                    rx_st = 0;
                }
            }
        }
    }
}

static void draw_vp(int vx0, int vy0, int sx, int sy) {
    int y, bx, px;
    dw_bevel(vx0 - 1, vy0 - 1, VW * sx + 2, VH * sy + 2, 1, 0);
    if (!fb_ok) {
        dw_text(vx0 + 18, vy0 + 20, "Loading Chromium...", 3);
        return;
    }
    for (y = 0; y < VH; y++) {
        int roff = y * VSTRIDE;
        int run_s = 0, run_c = -1;
        for (bx = 0; bx < VSTRIDE; bx++) {
            unsigned char b = fb[roff + bx];
            for (px = 0; px < 4; px++) {
                int c = (b >> (6 - (px << 1))) & 3;
                int x = (bx << 2) + px;
                if (c != run_c) {
                    if (run_c >= 0 && run_c != 1) dw_rect(vx0 + run_s * sx, vy0 + y * sy, (x - run_s) * sx, sy, run_c);
                    run_s = x; run_c = c;
                }
            }
        }
        if (run_c >= 0 && run_c != 1) dw_rect(vx0 + run_s * sx, vy0 + y * sy, (VW - run_s) * sx, sy, run_c);
    }
}

static void render(void) {
    int mx = is_max(), i;
    char ibuf[26];
    g_wx = input.win_x; g_wy = input.win_y; dl_pos = 0;
    if (mx) {
        fb_clip(4, 16, 280, 180);
        dw_rect(4, 16, 280, 180, 1);
    } else {
        fb_clip(g_wx + 4, g_wy + 16, 178, 108);
        dw_rect(4, 16, 178, 108, 1);
    }

    /* Toolbar */
    dw_btn(6,   17, 16, 12, "<", 0);
    dw_btn(24,  17, 16, 12, "R", 0);
    dw_btn(42,  17, 30, 12, vmode ? "Txt" : "Vis", vmode);
    dw_btn(74,  17, 34, 12, "URL", edit_mode == 1);
    dw_btn(110, 17, 32, 12, "Typ", edit_mode == 2);
    dw_btn(144, 17, 16, 12, "U", 0);
    dw_btn(162, 17, 16, 12, "D", 0);
    if (mx) dw_text(184, 20, title_str[0] ? title_str : "Web2 Chromium", 3);

    if (edit_mode) {
        dw_bevel(6, 33, 174, 34, 2, 1);
        dw_text(10, 36, (edit_mode == 1) ? "Enter URL or Search:" : "Type into Web Form:", 0);
        dw_bevel(10, 48, 132, 13, 1, 0);
        int st = (url_len > 19) ? (url_len - 19) : 0;
        for (i = 0; st + i < url_len && i < 19; i++) ibuf[i] = url_in[st + i];
        ibuf[i] = '_'; ibuf[i + 1] = 0;
        dw_text(13, 51, ibuf, 0);
        dw_btn(145, 48, 31, 13, "Go", 1);
        dw_text(10, 74, "Ex: uzenet.us, wikipedia.org", 3);
        dw_text(10, 86, "Powered by UzeNetBrowser v2", 3);
        dl_flush();
        return;
    }

    if (mx) {
        draw_vp(24, 32, 3, 3); /* 240x132 maximized Chromium viewport! */
        dw_text(10, 170, title_str[0] ? title_str : "UzeNetBrowser v2 (Chromium)", 0);
        dw_text(10, 182, "Click page | U/D scroll | [Vis/Txt]", 3);
    } else {
        draw_vp(12, 34, 2, 1); /* 160x44 compact viewport */
        dw_text(8, 86, title_str[0] ? title_str : "UzeNetBrowser v2", 0);
        dw_text(8, 98, "Click page or [+] Maximize!", 3);
    }
    dl_flush();
}

static void submit_edit(void) {
    char cmd[44]; int p = 0, i = 0;
    if (url_len <= 0) { edit_mode = 0; return; }
    cmd[p++] = (edit_mode == 1) ? 'N' : 'T';
    cmd[p++] = ' ';
    while (url_in[i] && p < 41) cmd[p++] = url_in[i++];
    cmd[p++] = '\n'; cmd[p] = 0;
    edit_mode = 0;
    w2_send(cmd);
}

int main(void) {
    fb_ok = 0; vmode = 0; edit_mode = 0; url_len = 0; rx_st = 0; rx_lpos = 0;
    title_str[0] = 0; url_in[0] = 0;
    w2_open();
    w2_send("H\n");

    for (;;) {
        unsigned char fl = input.flags;
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        int big = is_max();
        poll_net();
        if (k) {
            if (edit_mode) {
                if (k == UOS_KEY_ESC) edit_mode = 0;
                else if (k == UOS_KEY_ENTER) submit_edit();
                else if (k == UOS_KEY_BKSP) { if (url_len > 0) url_in[--url_len] = 0; }
                else if (k >= 32 && k < 127 && url_len < 34) { url_in[url_len++] = (char)k; url_in[url_len] = 0; }
            } else {
                if (k == UOS_KEY_UP) w2_send("S -120\n");
                else if (k == UOS_KEY_DOWN) w2_send("S 120\n");
                else if (k == 'u' || k == 'U' || k == 'g' || k == 'G') { edit_mode = 1; url_len = 0; url_in[0] = 0; }
                else if (k == 'v' || k == 'V') w2_send("A 3\n");
                else if (k == 'r' || k == 'R') w2_send("A 2\n");
                else if (k == UOS_KEY_BKSP) w2_send("A 0\n");
            }
        }
        if ((fl & 4) && (mb & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 23) w2_send("A 0\n");
                else if (mx < 41) w2_send("A 2\n");
                else if (mx < 73) w2_send("A 3\n");
                else if (mx < 109) { edit_mode = (edit_mode == 1) ? 0 : 1; url_len = 0; url_in[0] = 0; }
                else if (mx < 143) { edit_mode = (edit_mode == 2) ? 0 : 2; url_len = 0; url_in[0] = 0; }
                else if (mx < 161) w2_send("S -120\n");
                else if (mx < 180) w2_send("S 120\n");
            } else if (edit_mode && my >= 48 && my < 61 && mx >= 143) {
                submit_edit();
            } else if (!edit_mode) {
                int vx0 = big ? 24 : 12, vy0 = big ? 32 : 34;
                int vw_px = big ? 240 : 160, vh_px = big ? 132 : 44;
                if (mx >= vx0 && mx < vx0 + vw_px && my >= vy0 && my < vy0 + vh_px) {
                    int bx = ((mx - vx0) * (vmode ? 224 : 192)) / vw_px;
                    int by = ((my - vy0) * 128) / vh_px;
                    send_click(bx, by);
                }
            }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
