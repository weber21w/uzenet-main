/* UNOS Synth & UzeNet Radio Player (MUSIC.UAP, kind=5)
 * Controls the kernel background 3-voice APU synth & live UzeNet Radio stream
 * via MBOX_BL6_PREF (read buf[13,20..44], write key=20). */
#include "unos_app.h"

static const char *tname(int idx) {
    if (idx == 0) return "Uze Anthem";
    if (idx == 1) return "Cyber Pulse";
    return "Night Drive";
}

static void act(int v) {
    input.buf[0] = (unsigned char)v;
    host_io(MBOX_BL6_PREF, 1, 20, 1);
}

int main(void) {
    for (;;) {
        unsigned char fl = input.flags;
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];

        if (k == ' ' || k == UOS_KEY_ENTER) act(0);
        else if (k == UOS_KEY_LEFT) act(1);
        else if (k == UOS_KEY_RIGHT) act(2);
        else if (k == '-' || k == '_') act(3);
        else if (k == '+' || k == '=') act(4);

        if ((fl & 4) && (mb & 1)) {
            if (my >= 64 && my < 82) {
                if (mx < 30) act(1);
                else if (mx < 78) act(0);
                else if (mx < 103) act(2);
                else if (mx < 134) act(3);
                else act(4);
            } else if (my >= 86 && my < 104) {
                if (mx < 62) act(5);
                else if (mx < 122) act(6);
                else act(7);
            }
        }

        host_io(MBOX_BL6_PREF, 0, 0, 0);
        int playing = (input.buf[13] & 1) != 0;
        int rmode   = (input.buf[13] & 2) != 0;
        int track   = (int)input.buf[20];
        int vol     = (int)input.buf[21];
        int hrate   = (int)input.buf[22];
        int rstat   = (int)input.buf[23];
        int vu0 = (int)input.buf[24], vu1 = (int)input.buf[25], vu2 = (int)input.buf[26];
        char rlbl[20];
        int i;
        for (i = 0; i < 18; i++) rlbl[i] = (char)input.buf[27 + i];
        rlbl[18] = 0;

        dw_begin();
        dw_bevel(7, 19, 172, 42, 0, 0);
        dw_text(12, 22, rmode ? (rlbl[0] ? rlbl : "UzeNet Radio") : tname(track % 3), 1);

        char st[16];
        if (rmode && playing) {
            if (!(rstat & 1)) { st[0]='C';st[1]='O';st[2]='N';st[3]='N';st[4]='.';st[5]='.';st[6]=0; }
            else if (!(rstat & 2)) { st[0]='B';st[1]='U';st[2]='F';st[3]='.';st[4]='.';st[5]=0; }
            else {
                const char *p = hrate ? "7.8k V:" : "15k  V:";
                for (i = 0; p[i]; i++) st[i] = p[i];
                st[i++] = (char)('0' + vol); st[i] = 0;
            }
        } else {
            const char *p = playing ? "PLAY V:" : "STOP V:";
            for (i = 0; p[i]; i++) st[i] = p[i];
            st[i++] = (char)('0' + vol); st[i] = 0;
        }
        dw_text(12, 33, st, playing ? 3 : 2);

        int vus[3]; vus[0] = vu0; vus[1] = vu1; vus[2] = vu2;
        for (i = 0; i < 3; i++) {
            int bw = vus[i] * 6;
            if (bw > 158) bw = 158;
            dw_rect(12, 45 + i * 5, 158, 3, 2);
            if (bw > 0) dw_rect(12, 45 + i * 5, bw, 3, i == 0 ? 1 : 3);
        }

        dw_btn(7,   66, 22, 16, "|<", 0);
        dw_btn(31,  66, 46, 16, playing ? "Stop" : "Play", playing);
        dw_btn(79,  66, 22, 16, ">|", 0);
        dw_btn(105, 66, 30, 16, "V-", 0);
        dw_btn(137, 66, 30, 16, "V+", 0);

        dw_btn(7,   86, 54, 16, "Synth", !rmode);
        dw_btn(63,  86, 56, 16, "Radio", rmode);
        dw_btn(121, 86, 46, 16, hrate ? "7.8k" : "15k", hrate);
        dw_text(7, 108, "Plays in background (APU)", 3);
        dl_flush();

        input.status = (unsigned char)(APP_ST_DIRTY | (playing ? APP_ST_WANT_TICK : 0));
        __yield();
    }
    return 0;
}
