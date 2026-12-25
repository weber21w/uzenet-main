/*
 * UNOS 4-Channel Chiptune Tracker (TRACKER.UAP, kind=5, compiled w/ vmcc)
 * 16-step pattern sequencer (Lead, Arp, Bass + Accent/SFX lane) that writes
 * straight into Uzebox hardware APU pattern RAM (MBOX_BL6_PREF case 21) for
 * real-time chiptune playback & saves/loads SONG.UTM on U:/!
 */
#include "unos_app.h"

static unsigned char pat[4][16]; /* 0=Lead, 1=Arp, 2=Bass, 3=Accent/Chime */
static char st[26];
static unsigned char playing, cur_step, tick_d, scr_x;

static const char *n_lbl(int n) {
    static const char * const t[18] = {
        "--","C3","D3","E3","F3","G3","A3","B3","C4",
        "D4","E4","F4","G4","A4","B4","C5","D5","E5"
    };
    return (n >= 0 && n < 18) ? t[n] : "--";
}

static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }

static void load_demo(void) {
    static const unsigned char dl[16] = { 12,0,15,12, 16,0,15,12, 13,0,15,16, 17,15,12,0 };
    static const unsigned char da[16] = {  8,10,12,10, 8,10,12,10, 6,8,10,12, 7,9,11,14 };
    static const unsigned char db[16] = {  1,1,8,1, 4,4,11,4, 5,5,12,5, 2,2,9,5 };
    static const unsigned char dx[16] = {  1,0,0,0, 1,0,0,0, 1,0,0,0, 1,0,1,0 };
    int i;
    for (i = 0; i < 16; i++) { pat[0][i] = dl[i]; pat[1][i] = da[i]; pat[2][i] = db[i]; pat[3][i] = dx[i]; }
    scpy(st, "Loaded Chiptune Demo!", 24);
}

static void push_apu(void) {
    int v, i;
    for (v = 0; v < 3; v++) {
        input.buf[0] = (unsigned char)v;
        for (i = 0; i < 16; i++) input.buf[1 + i] = pat[v][i];
        host_io(MBOX_BL6_PREF, 1, 21, 17);
    }
}

static void toggle_play(void) {
    push_apu();
    /* Ensure local Synth mode (v=5) and toggle play (v=0) */
    input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 20, 1);
    input.buf[0] = 0; host_io(MBOX_BL6_PREF, 1, 20, 1);
    host_io(MBOX_BL6_PREF, 0, 0, 0);
    playing = (unsigned char)(input.buf[13] & 1);
    cur_step = 0; tick_d = 0;
    scpy(st, playing ? "Playing on Uzebox APU!" : "Stopped", 24);
}

static void save_utm(void) {
    int i;
    for (i = 0; i < 48; i++) input.buf[i] = pat[i >> 4][i & 15];
    host_io(MBOX_FILE_WRITE, 48, 0, 48);
    for (i = 0; i < 16; i++) input.buf[i] = pat[3][i];
    host_io(MBOX_FILE_WRITE, 16, 48, 16);
    host_io(MBOX_FILE_WRITE, 0, 64, scpy((char *)input.buf, "SONG.UTM", 12));
    scpy(st, "Saved U:/SONG.UTM (64B)", 24);
    input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 15, 1);
    host_io(MBOX_BL6_PREF, 1, 22, scpy((char *)input.buf, "Saved U:/SONG.UTM", 18));
}

static void load_utm(void) {
    int n = host_io(MBOX_FILE_READ, 0, 0, scpy((char *)input.buf, "SONG.UTM", 12)), i;
    if (n < 64) { scpy(st, "No SONG.UTM yet", 24); return; }
    host_io(MBOX_FILE_READ, 48, 0, 0);
    for (i = 0; i < 48; i++) pat[i >> 4][i & 15] = (unsigned char)(input.buf[i] % 18);
    host_io(MBOX_FILE_READ, 16, 48, 0);
    for (i = 0; i < 16; i++) pat[3][i] = (unsigned char)(input.buf[i] & 1);
    push_apu();
    scpy(st, "Loaded U:/SONG.UTM!", 24);
}

void main(void) {
    load_demo();
    push_apu();

    for (;;) {
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        int r, c;

        if ((input.flags & 8) && playing) {
            if (++tick_d >= 9) {
                tick_d = 0;
                cur_step = (unsigned char)((cur_step + 1) & 15);
                if (pat[3][cur_step]) {
                    input.buf[0] = 1; host_io(MBOX_BL6_PREF, 1, 15, 1); /* Perc click */
                }
            }
        }

        if (input.key == ' ') toggle_play();

        if ((input.flags & 4) && (mb & 3)) {
            if (my >= 17 && my < 29 && (mb & 1)) {
                if (mx < 38) toggle_play();
                else if (mx < 68) { scr_x ^= 8; }
                else if (mx < 104) { load_demo(); push_apu(); }
                else if (mx < 140) save_utm();
                else load_utm();
            } else if (my >= 42 && my < 94 && mx >= 26 && mx < 178) {
                int lane = (my - 42) / 13;
                int col = (mx - 26) / 19;
                if (lane >= 0 && lane < 4 && col >= 0 && col < 8) {
                    int s = scr_x + col;
                    if (lane == 3) pat[3][s] ^= 1;
                    else {
                        int v = (int)pat[lane][s] + ((mb & 2) ? 17 : 1);
                        pat[lane][s] = (unsigned char)(v % 18);
                    }
                    push_apu();
                }
            }
        }

        dw_begin();
        dw_rect(6, 17, 174, 13, 3);
        dw_btn(6,   17, 30, 12, playing ? "Stp" : "Ply", playing);
        dw_btn(38,  17, 28, 12, scr_x ? "9-16" : "1-8", 0);
        dw_btn(68,  17, 34, 12, "Demo", 0);
        dw_btn(104, 17, 34, 12, "Save", 0);
        dw_btn(140, 17, 38, 12, "Load", 0);

        /* Step header 1..8 or 9..16 */
        dw_text(8, 32, "CH", 3);
        for (c = 0; c < 8; c++) {
            int s = scr_x + c;
            char nb[4]; fmt_int(nb, s + 1);
            if (playing && cur_step == s) dw_rect(26 + c * 19, 31, 18, 9, 3);
            dw_text(29 + c * 19, 32, nb, (playing && cur_step == s) ? 1 : 0);
        }

        /* 4-Channel Grid: Lead, Arp, Bass, Drum */
        {
            static const char * const chn[4] = { "LD", "AR", "BS", "DR" };
            for (r = 0; r < 4; r++) {
                int ry = 42 + r * 13;
                dw_text(8, ry + 2, chn[r], 3);
                for (c = 0; c < 8; c++) {
                    int s = scr_x + c, rx = 26 + c * 19, v = (int)pat[r][s];
                    int hi = (playing && cur_step == s);
                    dw_bevel(rx, ry, 18, 12, hi ? 3 : (v ? 2 : 1), 0);
                    dw_text(rx + 2, ry + 2, (r == 3) ? (v ? "XX" : "--") : n_lbl(v), hi ? 1 : 0);
                }
            }
        }

        dw_text(8, 98, st, 3);
        dw_text(8, 109, "LClick=+Note  RClick=-Note", 0);
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | (playing ? APP_ST_WANT_TICK : 0));
        __yield();
    }
}
