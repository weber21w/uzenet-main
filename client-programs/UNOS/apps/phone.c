/* UNOS UzeNet Phone SIP/VoIP Dialer (PHONE.UAP, kind=5, compiled w/ vmcc)
 * Bridges registered UzeNet users to the live VoIP.ms / BYO SIP trunk with
 * clickable DTMF keypad, live call state, Stream 1 APU speaker audio & call log. */
#include "unos_app.h"

static unsigned char tab;       /* 0=Keypad, 1=Log/Info */
static unsigned char in_call;   /* 0=idle, 1=dialing/ringing/active */
static unsigned char spk_on;
static char num[18];
static int num_len;
static char state_str[26];
static char trunk_str[26];
static char quota_str[26];
static char logs[5][28];
static char rx_line[64];
static int rx_pos;

static const char *KP_LABELS = "123456789*0#";

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void ph_open(void) {
    const char *s = "phone";
    int i;
    for (i = 0; i < 5; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 5);
}

static void ph_send(const char *s) {
    int n = 0, i;
    while (s[n] && n < 28) n++;
    for (i = 0; i < n; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_SEND, 0, 0, n);
}

static void set_spk(int on) {
    spk_on = (unsigned char)(on ? 1 : 0);
    input.buf[0] = spk_on;
    host_io(MBOX_BL6_PREF, 1, 16, 1);
}

static void press_digit(char d) {
    if (in_call) {
        char cmd[6];
        cmd[0] = 'T'; cmd[1] = ' '; cmd[2] = d; cmd[3] = '\n'; cmd[4] = 0;
        ph_send(cmd);
        host_io(MBOX_BL6_PREF, 1, 15, 0);
    } else if (num_len < 16) {
        num[num_len++] = d;
        num[num_len] = 0;
    }
}

static void do_call(void) {
    char cmd[24];
    int p = 0, i = 0;
    if (in_call) {
        ph_send("H\n");
        set_spk(0);
        return;
    }
    if (num_len < 3) {
        scpy(state_str, "Enter number (ex 1800...)", 25);
        return;
    }
    cmd[p++] = 'D'; cmd[p++] = ' ';
    while (num[i] && p < 21) cmd[p++] = num[i++];
    cmd[p++] = '\n'; cmd[p] = 0;
    ph_send(cmd);
    set_spk(1);
}

static void parse_line(void) {
    rx_line[rx_pos] = 0;
    if (rx_pos < 2) return;
    if (rx_line[0] == 'S') {
        /* S<0|1><status text> */
        in_call = (unsigned char)(rx_line[1] == '1');
        scpy(state_str, rx_line + 2, 25);
        if (!in_call && spk_on) set_spk(0);
    } else if (rx_line[0] == 'I') {
        scpy(trunk_str, rx_line + 1, 25);
    } else if (rx_line[0] == 'Q') {
        scpy(quota_str, rx_line + 1, 25);
    } else if (rx_line[0] == 'L' && rx_line[1] >= '0' && rx_line[1] <= '4') {
        scpy(logs[rx_line[1] - '0'], rx_line + 2, 27);
    }
}

static void poll_net(void) {
    int t, i, n;
    for (t = 0; t < 8; t++) {
        n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (b == '\n') { parse_line(); rx_pos = 0; }
            else if (b != '\r' && rx_pos < 62) rx_line[rx_pos++] = (char)b;
        }
    }
}

static void render(void) {
    int r, c, i;
    char lbl[2];
    dw_begin();

    dw_btn(6,   17, 56, 12, "Keypad", tab == 0);
    dw_btn(64,  17, 62, 12, "Log/Info", tab == 1);
    dw_btn(128, 17, 52, 12, spk_on ? "Spk:ON" : "Spk", spk_on);

    if (tab == 0) {
        /* Phone LCD display */
        dw_bevel(6, 32, 174, 22, 0, 0);
        dw_text(10, 34, num_len ? num : "Dial 1+Area+Number", 1);
        dw_text(10, 44, state_str[0] ? state_str : "Connecting Phone GW...", 3);

        /* 4x3 DTMF Keypad (left side x=6..102) */
        lbl[1] = 0;
        for (r = 0; r < 4; r++) {
            for (c = 0; c < 3; c++) {
                lbl[0] = KP_LABELS[r * 3 + c];
                dw_btn(6 + c * 32, 57 + r * 16, 29, 14, lbl, 0);
            }
        }
        /* Right action column (x=106..180) */
        dw_btn(106, 57, 74, 18, in_call ? "Hangup" : "Call", in_call ? 1 : 0);
        dw_btn(106, 78, 35, 14, "Del", 0);
        dw_btn(145, 78, 35, 14, "Clr", 0);
        dw_text(106, 97, trunk_str[0] ? trunk_str : "VoIP.ms SIP", 3);
        dw_text(106, 108, quota_str[0] ? quota_str : "Registered", 0);
    } else {
        dw_text(8, 32, trunk_str[0] ? trunk_str : "Trunk: Loading...", 0);
        dw_text(8, 42, quota_str[0] ? quota_str : "Quota: --", 3);
        dw_text(8, 53, "Recent Calls:", 0);
        for (i = 0; i < 5; i++) {
            int y = 63 + i * 11;
            dw_rect(6, y, 174, 10, (i & 1) ? 2 : 1);
            dw_text(9, y + 1, logs[i][0] ? logs[i] : "(none)", 0);
        }
    }
    dl_flush();
}

int main(void) {
    tab = 0; in_call = 0; spk_on = 0; num_len = 0; num[0] = 0; rx_pos = 0;
    state_str[0] = 0; trunk_str[0] = 0; quota_str[0] = 0;
    ph_open();
    ph_send("I\n");

    for (;;) {
        unsigned char fl = input.flags;
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        poll_net();
        if (k) {
            if ((k >= '0' && k <= '9') || k == '*' || k == '#') {
                press_digit((char)k);
            } else if (k == UOS_KEY_BKSP && !in_call && num_len > 0) {
                num[--num_len] = 0;
            } else if (k == UOS_KEY_ENTER) {
                do_call();
            } else if (k == UOS_KEY_ESC && in_call) {
                ph_send("H\n");
                set_spk(0);
            }
        }
        if ((fl & 4) && (mb & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 63) tab = 0;
                else if (mx < 127) { tab = 1; ph_send("I\n"); }
                else set_spk(!spk_on);
            } else if (tab == 0) {
                if (mx >= 6 && mx < 102 && my >= 57 && my < 121) {
                    int c = (mx - 6) / 32;
                    int r = (my - 57) / 16;
                    if (c >= 0 && c < 3 && r >= 0 && r < 4) press_digit(KP_LABELS[r * 3 + c]);
                } else if (mx >= 106 && my >= 57 && my < 75) {
                    do_call();
                } else if (mx >= 106 && my >= 78 && my < 92) {
                    if (mx < 143) { if (!in_call && num_len > 0) num[--num_len] = 0; }
                    else { if (!in_call) { num_len = 0; num[0] = 0; } }
                }
            }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
