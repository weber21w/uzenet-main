/*
 * UNOS UzeWave Sound Recorder & Waveform Editor — SOUND.UAP, kind=5
 * [Edit]  Visual waveform + A..B selection + Trim/Cut/Rev/Fade/Norm/Echo/4bit/Pitch/Undo
 * [Rec]   Built-in Synth/Drum/SFX Recorder + 6-digit Web Mic Bridge (uzenet.us/mic/)
 * [Files] Save/Load H:/SOUNDS/*.WAV + Export Uzebox PROGMEM C header to H:/UZEBOX/
 */
#include "unos_app.h"

static unsigned char wave80[80];
static unsigned char rx[96];
static short rx_len, rx_want;
static unsigned char rx_st, rx_lo;

static unsigned char tab, playing, wf_idx, dur_ds, sel_a, sel_b, ph_col, opened, pdiv;
static char st_s[28], mic_c[8], fl_s[56];
static int gmx, gmy, gfull;

static void snd_send(const char *s) {
    int i = 0;
    while (s[i]) {
        int ch = 0;
        while (s[i + ch] && ch < 28) { input.buf[ch] = (unsigned char)s[i + ch]; ch++; }
        host_io(MBOX_NET_SEND, 0, 0, ch);
        i += ch;
    }
}

static void scat(char *d, const char *s) {
    int i = 0, j = 0;
    while (d[i]) i++;
    while (s[j]) d[i++] = s[j++];
    d[i] = 0;
}

static void send_2i(const char *op, int a, int b) {
    char cmd[28], nb[8];
    cmd[0] = 0; scat(cmd, op);
    scat(cmd, " "); fmt_int(nb, a); scat(cmd, nb);
    if (b >= 0) { scat(cmd, " "); fmt_int(nb, b); scat(cmd, nb); }
    scat(cmd, "\n"); snd_send(cmd);
}

static int h(int x, int y, int w, int ht) { return gmx >= x && gmx < x + w && gmy >= y && gmy < y + ht; }

static void set_audio(int on) {
    input.buf[0] = (unsigned char)on;
    host_io(MBOX_BL6_PREF, 1, 16, 1);
}

static void handle_pkt(void) {
    int i, n;
    unsigned char op = rx[0];
    if (op == 1 && rx_len >= 12) {
        playing = rx[1] & 1;
        wf_idx = (rx[1] >> 1) & 3;
        dur_ds = rx[2];
        sel_a = rx[3];
        sel_b = rx[4];
        ph_col = rx[5];
        for (i = 0; i < 6; i++) mic_c[i] = (char)rx[6 + i];
        mic_c[6] = 0;
        n = rx_len - 12;
        if (n > 26) n = 26;
        for (i = 0; i < n; i++) st_s[i] = (char)rx[12 + i];
        st_s[n] = 0;
    } else if (op == 2 && rx_len >= 81) {
        for (i = 0; i < 80; i++) wave80[i] = rx[1 + i];
    } else if (op == 3) {
        n = rx_len - 1;
        if (n > 54) n = 54;
        for (i = 0; i < n; i++) fl_s[i] = (char)rx[1 + i];
        fl_s[n] = 0;
    }
}

static void poll_net(void) {
    int tries = 0, got, i;
    while (tries++ < 8) {
        got = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (got <= 0) break;
        for (i = 0; i < got; i++) {
            unsigned char b = input.buf[i];
            if (rx_st == 0) { if (b == 0xAA) rx_st = 1; }
            else if (rx_st == 1) { rx_lo = b; rx_st = 2; }
            else if (rx_st == 2) {
                rx_want = (short)((int)rx_lo | ((int)b << 8));
                rx_len = 0; rx_st = (rx_want > 0 && rx_want <= 94) ? 3 : 0;
            } else {
                rx[rx_len++] = b;
                if (rx_len >= rx_want) { rx_st = 0; handle_pkt(); }
            }
        }
    }
}

static int get_file(int idx, char *out) {
    int i = 0, cur = 0, p = 0;
    while (fl_s[i]) {
        if (fl_s[i] == '|') { if (cur == idx) break; cur++; i++; continue; }
        if (cur == idx && p < 16) out[p++] = fl_s[i];
        i++;
    }
    out[p] = 0; return p > 0;
}

static void draw_wave(int vx, int vy, int cw, int wh) {
    int i, sa = sel_a, sb = sel_b, mid = vy + (wh >> 1);
    if (sa > sb) { int t = sa; sa = sb; sb = t; }
    dw_rect(vx, vy, 80 * cw, wh, 0);
    if (sa > 0 || sb < 79) dw_rect(vx + sa * cw, vy, (sb - sa + 1) * cw, wh, 2);
    dw_rect(vx, mid, 80 * cw, 1, 2);
    for (i = 0; i < 80; i++) {
        int lo = (wave80[i] >> 4) & 15, hi = wave80[i] & 15;
        int y0 = vy + ((15 - hi) * (wh - 2)) / 15 + 1;
        int y1 = vy + ((15 - lo) * (wh - 2)) / 15 + 1;
        int hh = y1 - y0 + 1;
        int col = (i >= sa && i <= sb) ? 1 : 3;
        if (hh < 1) hh = 1;
        dw_rect(vx + i * cw, y0, (cw > 1) ? (cw - 1) : 1, hh, col);
    }
    if (ph_col < 80) dw_rect(vx + ph_col * cw, vy, 2, wh, 3);
}

static void render(void) {
    int i, cw = gfull ? 280 : 178, ch = gfull ? 180 : 108;
    int vx = gfull ? 24 : 12, vcw = gfull ? 3 : 2, vh = gfull ? 84 : 38;
    int by = gfull ? 122 : 74;
    g_wx = input.win_x; g_wy = input.win_y; dl_pos = 0;
    fb_clip(g_wx + 4, g_wy + 16, cw, ch);
    dw_rect(4, 16, cw, ch, 1);

    /* Top transport + tabs */
    dw_btn(6,   17, 32, 12, playing ? "Stop" : "Play", playing);
    dw_btn(40,  17, 30, 12, "Edit",  tab == 0);
    dw_btn(72,  17, 28, 12, "Rec",   tab == 1);
    dw_btn(102, 17, 34, 12, "Files", tab == 2);
    dw_btn(138, 17, 34, 12, "Undo",  0);

    if (tab < 2) draw_wave(vx, 32, vcw, vh);

    if (tab == 0) {
        const char *fx1[5];
        const char *fx2[5];
        fx1[0] = "Trim"; fx1[1] = "Cut"; fx1[2] = "Rev"; fx1[3] = "Fade"; fx1[4] = "Norm";
        fx2[0] = "Echo"; fx2[1] = "4bit"; fx2[2] = "Up"; fx2[3] = "Dn"; fx2[4] = "Clr";
        for (i = 0; i < 5; i++) {
            dw_btn(8 + i * 34, by,      32, 12, fx1[i], 0);
            dw_btn(8 + i * 34, by + 14, 32, 12, fx2[i], 0);
        }
    } else if (tab == 1) {
        const char *sf[6];
        const char *wn[4];
        const char *nt[6];
        sf[0] = "Kck"; sf[1] = "Snr"; sf[2] = "Hat"; sf[3] = "Lsr"; sf[4] = "Coi"; sf[5] = "Jmp";
        wn[0] = "Sqr"; wn[1] = "Saw"; wn[2] = "Tri"; wn[3] = "Nz";
        nt[0] = "C"; nt[1] = "D"; nt[2] = "E"; nt[3] = "G"; nt[4] = "A"; nt[5] = "C+";
        for (i = 0; i < 6; i++) dw_btn(6 + i * 29, by, 27, 12, sf[i], 0);
        dw_btn(6, by + 14, 28, 12, wn[wf_idx & 3], 1);
        for (i = 0; i < 6; i++) dw_btn(36 + i * 24, by + 14, 22, 12, nt[i], 0);
        if (gfull) {
            dw_text(8, by + 31, "Web Mic: uzenet.us/mic/  Code:", 0);
            dw_text(192, by + 31, mic_c, 3);
        } else {
            dw_text(8, 102, "Mic:uzenet.us/mic/ #", 0);
            dw_text(130, 102, mic_c, 3);
        }
    } else {
        char fn[18];
        dw_btn(8,   34, 58, 13, "Save WAV", 1);
        dw_btn(70,  34, 58, 13, "Export .H", 0);
        dw_btn(132, 34, 44, 13, "Sync", 0);
        dw_text(8, 51, "H:/SOUNDS/ (click to load):", 3);
        for (i = 0; i < 4; i++) if (get_file(i, fn)) dw_btn(8, 62 + i * 11, 168, 10, fn, 0);
    }

    {
        char db[16], nb[8];
        int sy = gfull ? 182 : 112;
        dw_text(8, sy, st_s, 3);
        db[0] = 0; fmt_int(nb, dur_ds / 10); scat(db, nb);
        scat(db, "."); fmt_int(nb, dur_ds % 10); scat(db, nb); scat(db, "s");
        dw_text(gfull ? 244 : 152, sy, db, 0);
    }
    dl_flush();
}

static void on_click(int mb) {
    int i, vx = gfull ? 24 : 12, vcw = gfull ? 3 : 2, vh = gfull ? 84 : 38;
    int by = gfull ? 122 : 74;

    if (tab < 2 && h(vx, 32, 80 * vcw, vh)) {
        int col = (gmx - vx) / vcw;
        if (col < 0) col = 0;
        if (col > 79) col = 79;
        if (mb & 2) sel_b = (unsigned char)col;
        else sel_a = (unsigned char)col;
        send_2i("SEL", sel_a, sel_b);
        return;
    }
    if (!(mb & 1)) return;
    if (h(6, 17, 32, 12)) {
        if (playing) { snd_send("STOP\n"); set_audio(0); }
        else { set_audio(1); snd_send("PLAY\n"); }
        return;
    }
    if (h(40,  17, 30, 12)) { tab = 0; return; }
    if (h(72,  17, 28, 12)) { tab = 1; return; }
    if (h(102, 17, 34, 12)) { tab = 2; snd_send("SYNC\n"); return; }
    if (h(138, 17, 34, 12)) { snd_send("UNDO\n"); return; }

    if (tab == 0) {
        const char *c1[5];
        const char *c2[5];
        c1[0] = "FX TRIM\n"; c1[1] = "FX CUT\n"; c1[2] = "FX REV\n"; c1[3] = "FX FADE\n"; c1[4] = "FX NORM\n";
        c2[0] = "FX ECHO\n"; c2[1] = "FX CRUSH\n"; c2[2] = "FX UP\n"; c2[3] = "FX DN\n"; c2[4] = "FX CLEAR\n";
        for (i = 0; i < 5; i++) {
            if (h(8 + i * 34, by, 32, 12)) { snd_send(c1[i]); return; }
            if (h(8 + i * 34, by + 14, 32, 12)) { snd_send(c2[i]); return; }
        }
    } else if (tab == 1) {
        const char *sc[6];
        int midi[6];
        sc[0] = "SFX kick\n"; sc[1] = "SFX snare\n"; sc[2] = "SFX hat\n";
        sc[3] = "SFX laser\n"; sc[4] = "SFX coin\n"; sc[5] = "SFX jump\n";
        midi[0] = 60; midi[1] = 62; midi[2] = 64; midi[3] = 67; midi[4] = 69; midi[5] = 72;
        for (i = 0; i < 6; i++) if (h(6 + i * 29, by, 27, 12)) { snd_send(sc[i]); return; }
        if (h(6, by + 14, 28, 12)) { snd_send("WF\n"); return; }
        for (i = 0; i < 6; i++) if (h(36 + i * 24, by + 14, 22, 12)) { send_2i("NOTE", midi[i], -1); return; }
    } else {
        if (h(8, 34, 58, 13)) { snd_send("SAVE\n"); return; }
        if (h(70, 34, 58, 13)) { snd_send("EXPC\n"); return; }
        if (h(132, 34, 44, 13)) { snd_send("SYNC\n"); return; }
        for (i = 0; i < 4; i++) {
            char fn[18], cmd[26];
            if (h(8, 62 + i * 11, 168, 10) && get_file(i, fn)) {
                cmd[0] = 0; scat(cmd, "LOAD "); scat(cmd, fn); scat(cmd, "\n");
                snd_send(cmd); tab = 0; return;
            }
        }
    }
}

int main(void) {
    int i;
    sel_b = 79; ph_col = 255;
    for (i = 0; i < 80; i++) wave80[i] = 0x88;
    st_s[0] = 'C'; st_s[1] = 'o'; st_s[2] = 'n'; st_s[3] = 'n'; st_s[4] = '.'; st_s[5] = 0;
    input.buf[0] = 's'; input.buf[1] = 'o'; input.buf[2] = 'u'; input.buf[3] = 'n'; input.buf[4] = 'd';
    host_io(MBOX_NET_OPEN, 0, 0, 5);

    for (;;) {
        unsigned char fl = input.flags, k = input.key;
        gmx = (int)input.ctl[0]; gmy = (int)input.ctl[1];
        gfull = (input.win_x == 0 && input.win_y == 0);
        poll_net();
        if (!opened && g_io_aux) { opened = 1; snd_send("SYNC\n"); }
        if ((fl & 8) && ++pdiv >= (playing ? 3 : 12)) {
            pdiv = 0; snd_send("POLL\n");
        }
        if (k) {
            const char *km = "zsxdcvgbhnjm";
            if (k == ' ') {
                if (playing) { snd_send("STOP\n"); set_audio(0); }
                else { set_audio(1); snd_send("PLAY\n"); }
            } else {
                for (i = 0; i < 12; i++) {
                    if (k == (unsigned char)km[i] || k == (unsigned char)(km[i] - 32)) {
                        send_2i("NOTE", 60 + i, -1); break;
                    }
                }
            }
        }
        if (fl & 4) on_click((int)input.ctl[2]);
        render();
        input.status = APP_ST_DIRTY | APP_ST_WANT_TICK;
        __yield();
    }
    return 0;
}
