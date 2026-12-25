/* UNOS Chiptune / MOD Background Jukebox (JUKEBOX.UAP, kind=5)
 * Streams live server-synthesized chiptune / tracker MODs over Stream 1 APU
 * so music keeps playing in the background while you use other UNOS apps! */
#include "unos_app.h"

static char tracks[10][22];
static int ntracks, cur_trk, playing, shuf, opened, eq_tick;
static char now_line[26];
static unsigned char rx[64];
static int rx_len;

static void jb_open(void) {
    const char *s = "jukebox";
    int i;
    for (i = 0; i < 7; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 7);
    opened = 1;
}

static void jb_send(const char *s) {
    int n = 0, i;
    while (s[n] && n < 28) n++;
    for (i = 0; i < n; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_SEND, 0, 0, n);
}

static void set_audio(int on) {
    playing = on;
    input.buf[0] = (unsigned char)(on ? 1 : 0);
    host_io(MBOX_BL6_PREF, 1, 16, 1);
}

static void play_idx(int idx) {
    char cmd[12];
    if (ntracks <= 0) return;
    if (idx < 0) idx = ntracks - 1;
    if (idx >= ntracks) idx = 0;
    cur_trk = idx;
    cmd[0] = 'P'; cmd[1] = ' '; fmt_int(cmd + 2, idx);
    int l = 0; while (cmd[l]) l++;
    cmd[l++] = '\n'; cmd[l] = 0;
    jb_send(cmd);
    set_audio(1);
}

static void poll_net(void) {
    int t, i, n;
    for (t = 0; t < 8; t++) {
        n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (b == '\n') {
                rx[rx_len] = 0;
                if (rx_len >= 3 && rx[0] == 'T' && rx[1] >= '0' && rx[1] <= '9') {
                    int idx = rx[1] - '0';
                    int k = 0;
                    while (rx[2 + k] && k < 21) { tracks[idx][k] = (char)rx[2 + k]; k++; }
                    tracks[idx][k] = 0;
                    if (idx + 1 > ntracks) ntracks = idx + 1;
                } else if (rx_len >= 2 && rx[0] == 'N') {
                    int k = 0;
                    while (rx[1 + k] && k < 25) { now_line[k] = (char)rx[1 + k]; k++; }
                    now_line[k] = 0;
                }
                rx_len = 0;
            } else if (b != '\r' && rx_len < 62) {
                rx[rx_len++] = b;
            }
        }
    }
}

static void render(void) {
    int i;
    dw_begin();

    /* LCD header + animated EQ bars */
    dw_bevel(6, 17, 174, 24, 0, 0);
    dw_text(10, 20, now_line[0] ? now_line : "UzeNet MOD/Chiptune Box", 3);
    for (i = 0; i < 8; i++) {
        int h = playing ? (2 + (((eq_tick * (i + 3) + i * 7) ^ (cur_trk * 5)) & 7)) : 1;
        dw_rect(10 + i * 20, 39 - h, 16, h, 3);
    }

    /* Controls */
    dw_btn(6,   44, 32, 12, "<<", 0);
    dw_btn(41,  44, 48, 12, playing ? "Stop" : "Play", playing);
    dw_btn(92,  44, 32, 12, ">>", 0);
    dw_btn(127, 44, 53, 12, shuf ? "Shuf:ON" : "Shuf", shuf);

    /* Track list (5 visible) */
    int base = (cur_trk >= 5) ? (cur_trk - 4) : 0;
    for (i = 0; i < 5 && base + i < ntracks; i++) {
        int idx = base + i;
        int y = 59 + i * 11;
        int hi = (idx == cur_trk);
        dw_rect(6, y, 174, 10, hi ? 3 : ((i & 1) ? 2 : 1));
        dw_text(9, y + 1, tracks[idx], hi ? 1 : 0);
    }
    if (!ntracks) dw_text(10, 72, "Loading chiptune list...", 3);

    dw_text(6, 114, "Plays in background (APU)", 3);
    dl_flush();
}

int main(void) {
    ntracks = 0; cur_trk = 0; playing = 0; shuf = 0; opened = 0; rx_len = 0; eq_tick = 0;
    now_line[0] = 0;
    host_io(MBOX_BL6_PREF, 0, 0, 0);
    playing = (input.buf[13] & 1) != 0;
    jb_open();
    jb_send("L\n");
    for (;;) {
        unsigned char fl = input.flags;
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if (fl & 8) eq_tick++;
        poll_net();
        if (k == ' ' || k == UOS_KEY_ENTER) {
            if (playing) set_audio(0); else play_idx(cur_trk);
        } else if (k == UOS_KEY_UP) play_idx(cur_trk - 1);
        else if (k == UOS_KEY_DOWN) play_idx(cur_trk + 1);
        if ((fl & 4) && (mb & 1)) {
            if (my >= 44 && my < 56) {
                if (mx < 40) play_idx(cur_trk - 1);
                else if (mx < 91) { if (playing) set_audio(0); else play_idx(cur_trk); }
                else if (mx < 126) play_idx(shuf ? ((cur_trk + 3) % (ntracks ? ntracks : 1)) : (cur_trk + 1));
                else shuf = !shuf;
            } else if (my >= 59 && my < 114) {
                int base = (cur_trk >= 5) ? (cur_trk - 4) : 0;
                int row = (my - 59) / 11;
                if (row >= 0 && base + row < ntracks) play_idx(base + row);
            }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
