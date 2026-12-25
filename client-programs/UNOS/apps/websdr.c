/* UNOS WebSDR / Live NOAA, Scanner & Shortwave Receiver (WEBSDR.UAP, kind=5)
 * Streams live public radio feeds over Stream 1 APU with real-time FFT spectrum
 * waterfall, S-Meter, frequency readout, and 8 verified live RF/utility presets! */
#include "unos_app.h"

#define WFW 32
#define WFH 18
static unsigned char wf[WFH][WFW]; /* scrolling 2bpp waterfall history (576 B) */
static unsigned char cur_smet;     /* 0..15 S-meter level */
static unsigned char playing, scanning, scan_cnt;
static int cur_idx, n_presets;
static char freq_str[18];
static char mode_str[8];
static char name_str[26];
static char presets[8][24];
static unsigned char rx_mode, rx_bpos;
static char rx_line[64];
static int rx_lpos;

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void sdr_open(void) {
    const char *s = "websdr";
    int i;
    for (i = 0; i < 6; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 6);
}

static void sdr_send(const char *s) {
    int n = 0, i;
    while (s[n] && n < 28) n++;
    for (i = 0; i < n; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_SEND, 0, 0, n);
}

static void set_audio(int on) {
    playing = (unsigned char)(on ? 1 : 0);
    input.buf[0] = playing;
    host_io(MBOX_BL6_PREF, 1, 16, 1);
}

static void tune_idx(int idx) {
    char cmd[12];
    int l = 0;
    if (n_presets <= 0) return;
    if (idx < 0) idx = n_presets - 1;
    if (idx >= n_presets) idx = 0;
    cur_idx = idx;
    cmd[0] = 'T'; cmd[1] = ' '; fmt_int(cmd + 2, idx);
    while (cmd[l]) l++;
    cmd[l++] = '\n'; cmd[l] = 0;
    sdr_send(cmd);
    set_audio(1);
}

static void push_wf_row(const unsigned char *bins32, unsigned char sm) {
    int r, c;
    cur_smet = sm;
    for (r = WFH - 1; r > 0; r--) {
        for (c = 0; c < WFW; c++) wf[r][c] = wf[r - 1][c];
    }
    for (c = 0; c < WFW; c++) wf[0][c] = (unsigned char)(bins32[c] & 3);
}

static void parse_line(void) {
    rx_line[rx_lpos] = 0;
    if (rx_lpos < 2) return;
    if (rx_line[0] == 'P' && rx_line[1] >= '0' && rx_line[1] <= '7') {
        int idx = rx_line[1] - '0';
        scpy(presets[idx], rx_line + 2, 23);
        if (idx + 1 > n_presets) n_presets = idx + 1;
    } else if (rx_line[0] == 'F') {
        /* F<freq>|<mode>|<name> */
        int i = 1, k = 0;
        while (rx_line[i] && rx_line[i] != '|' && k < 17) freq_str[k++] = rx_line[i++];
        freq_str[k] = 0;
        if (rx_line[i] == '|') i++;
        k = 0;
        while (rx_line[i] && rx_line[i] != '|' && k < 7) mode_str[k++] = rx_line[i++];
        mode_str[k] = 0;
        if (rx_line[i] == '|') i++;
        scpy(name_str, rx_line + i, 25);
    }
}

static void poll_net(void) {
    static unsigned char sbuf[33];
    int t, i, n;
    for (t = 0; t < 10; t++) {
        n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rx_mode == 0) {
                if (b == 0xFE) rx_mode = 1;
                else if (b == '\n') { parse_line(); rx_lpos = 0; }
                else if (b != '\r' && rx_lpos < 62) rx_line[rx_lpos++] = (char)b;
            } else if (rx_mode == 1) {
                rx_mode = (b == 0xCB) ? 2 : 0;
                rx_bpos = 0;
            } else if (rx_mode == 2) {
                sbuf[rx_bpos++] = b;
                if (rx_bpos >= 33) {
                    push_wf_row(sbuf + 1, sbuf[0]);
                    rx_mode = 0;
                }
            }
        }
    }
}

static void render(void) {
    int r, c, i;
    dw_begin();

    /* VFO LCD Bezel */
    dw_bevel(6, 17, 174, 24, 0, 0);
    dw_text(10, 19, freq_str[0] ? freq_str : "162.550 MHz", 3);
    dw_text(142, 19, mode_str[0] ? mode_str : "NFM", 1);
    dw_text(10, 30, name_str[0] ? name_str : "Loading WebSDR...", 1);

    /* S-Meter bar */
    dw_text(8, 44, "S1..5..9+20", 3);
    dw_bevel(80, 44, 100, 7, 1, 0);
    if (cur_smet > 0) {
        int sw = ((int)cur_smet * 96) / 15;
        if (sw > 96) sw = 96;
        dw_rect(82, 46, sw, 3, (cur_smet > 11) ? 0 : 3);
    }

    /* Live 2bpp Waterfall (32 bins x 5px wide = 160px, 18 rows x 2px = 36px) */
    dw_bevel(8, 53, 164, 38, 0, 0);
    for (r = 0; r < WFH; r++) {
        int y = 54 + r * 2;
        for (c = 0; c < WFW; c++) {
            int col = wf[r][c];
            if (col != 0) dw_rect(10 + c * 5, y, 5, 2, col);
        }
    }

    /* Controls */
    dw_btn(6,   94, 28, 12, "<<", 0);
    dw_btn(36,  94, 42, 12, playing ? "Mute" : "Tune", playing);
    dw_btn(80,  94, 28, 12, ">>", 0);
    dw_btn(110, 94, 38, 12, scanning ? "Stop" : "Scan", scanning);
    dw_btn(150, 94, 30, 12, "FFT", 0);

    /* Current & next preset strip */
    if (n_presets > 0) {
        dw_text(8, 111, presets[cur_idx], 0);
    } else {
        dw_text(8, 111, "Use << / >> or Up/Dn", 3);
    }
    dl_flush();
}

int main(void) {
    int tick_div = 0;
    cur_idx = 0; n_presets = 0; cur_smet = 0; playing = 0; scanning = 0; scan_cnt = 0;
    rx_mode = 0; rx_lpos = 0;
    freq_str[0] = 0; mode_str[0] = 0; name_str[0] = 0;
    sdr_open();
    sdr_send("L\n");

    for (;;) {
        unsigned char fl = input.flags;
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (fl & 8) {
            if (++tick_div >= 8) {
                tick_div = 0;
                if (playing) sdr_send("W\n");
                if (scanning && ++scan_cnt >= 16) {
                    scan_cnt = 0;
                    tune_idx(cur_idx + 1);
                }
            }
        }
        poll_net();
        if (k == UOS_KEY_LEFT || k == UOS_KEY_UP) tune_idx(cur_idx - 1);
        else if (k == UOS_KEY_RIGHT || k == UOS_KEY_DOWN) tune_idx(cur_idx + 1);
        else if (k == ' ' || k == UOS_KEY_ENTER) {
            if (playing) set_audio(0); else tune_idx(cur_idx);
        } else if (k == 's' || k == 'S') {
            scanning = (unsigned char)!scanning;
            scan_cnt = 0;
        }
        if ((fl & 4) && (mb & 1)) {
            if (my >= 94 && my < 106) {
                if (mx < 35) tune_idx(cur_idx - 1);
                else if (mx < 79) { if (playing) set_audio(0); else tune_idx(cur_idx); }
                else if (mx < 109) tune_idx(cur_idx + 1);
                else if (mx < 149) { scanning = (unsigned char)!scanning; scan_cnt = 0; }
                else sdr_send("W\n");
            }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
