/*
 * UNOS Roaming Cloud Profile & Lock Screen (PROFILE.UAP, kind=5, vmcc)
 * - [Sync Up]: Saves Theme, Wallpaper, SFX, Saver, Locale, TZ, Lock PIN,
 *   and all 6 Desktop Pins to H:/PROFILE.JSON via "profile" backend!
 * - [Restore]: Restores your exact desktop on any Uzebox or web emulator!
 * - [Lock]: PIN-protected Lock Screen (keyboard or on-screen 0-9 keypad)!
 */
#include "unos_app.h"

static unsigned char rx[96];
static char pin_saved[5], pin_in[5], st[25], uname[15];
static short rxl, rxw;
static unsigned char rxs, rlo, inf, nopen, locked, set_pin_m, pin_len;

static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }
static void scat(char *d, const char *s) { int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < 42) d[i++] = s[j++]; d[i] = 0; }
static void scati(char *d, int v) { char nb[8]; fmt_int(nb, v); scat(d, nb); }

static void pr_send(const char *s) {
    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "profile", 8)); nopen = 1; }
    rxs = 1; rxl = 0; inf = 1;
    host_io(MBOX_NET_SEND, 0, 0, scpy((char *)input.buf, s, 44));
}

static void sync_up(void) {
    int thm, wal, sfx, svr, loc, tz, i;
    char cmd[46], pcmd[46];
    host_io(MBOX_BL6_PREF, 0, 0, 0);
    thm = input.buf[0]; wal = input.buf[1]; sfx = input.buf[5];
    svr = input.buf[6]; tz = (int)(signed char)input.buf[7]; loc = input.buf[10];
    if (!nopen) { host_io(MBOX_NET_OPEN, 0, 0, scpy((char *)input.buf, "profile", 8)); nopen = 1; }
    /* Push 6 desktop pins: P <p0>|<p1>|<p2>|<p3>|<p4>|<p5>\n */
    host_io(MBOX_BL6_PREF, 2, 0, 0);
    pcmd[0] = 'P'; pcmd[1] = ' '; pcmd[2] = 0;
    for (i = 0; i < 6; i++) {
        char pn[9]; int k;
        for (k = 0; k < 8 && input.buf[i * 8 + k]; k++) pn[k] = (char)input.buf[i * 8 + k];
        pn[k] = 0;
        if (i) scat(pcmd, "|");
        scat(pcmd, pn);
    }
    scat(pcmd, "\n");
    host_io(MBOX_NET_SEND, 0, 0, scpy((char *)input.buf, pcmd, 44));
    /* Push prefs + PIN: S thm wal sfx svr loc tz pin\n */
    cmd[0] = 'S'; cmd[1] = ' '; cmd[2] = 0;
    scati(cmd, thm); scat(cmd, " "); scati(cmd, wal); scat(cmd, " ");
    scati(cmd, sfx); scat(cmd, " "); scati(cmd, svr); scat(cmd, " ");
    scati(cmd, loc); scat(cmd, " "); scati(cmd, tz);  scat(cmd, " ");
    scat(cmd, pin_saved); scat(cmd, "\n");
    scpy(st, "Uploading H:/PROFILE...", 24);
    pr_send(cmd);
}

static void apply_restored(void) {
    int i, k;
    /* rx: [0]=1, [1]=thm, [2]=wal, [3]=sfx, [4]=svr, [5]=loc, [6]=tz, [7..10]=pin, [11..24]=user, [25..72]=6x8B pins */
    input.buf[0] = rx[1]; host_io(MBOX_BL6_PREF, 1, 0, 1);  /* Theme */
    input.buf[0] = rx[2]; host_io(MBOX_BL6_PREF, 1, 1, 1);  /* Wallpaper */
    input.buf[0] = rx[3]; host_io(MBOX_BL6_PREF, 1, 5, 1);  /* SFX */
    input.buf[0] = rx[4]; host_io(MBOX_BL6_PREF, 1, 6, 1);  /* Saver */
    input.buf[0] = rx[5]; host_io(MBOX_BL6_PREF, 1, 12, 1); /* Locale */
    input.buf[0] = rx[6]; host_io(MBOX_BL6_PREF, 1, 7, 1);  /* TZ */
    for (k = 0; k < 4; k++) if (rx[7 + k] >= '0' && rx[7 + k] <= '9') pin_saved[k] = (char)rx[7 + k];
    pin_saved[4] = 0;
    scpy(uname, (const char *)(rx + 11), 14);
    if (rxl >= 73) {
        for (i = 0; i < 6; i++) {
            input.buf[0] = (unsigned char)i;
            for (k = 0; k < 8; k++) input.buf[1 + k] = rx[25 + i * 8 + k];
            input.buf[9] = 0;
            if (input.buf[1]) host_io(MBOX_BL6_PREF, 1, 23, 10);
        }
    }
    input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 15, 1);
    scpy(st, "Profile Restored!", 24);
    host_io(MBOX_BL6_PREF, 1, 22, scpy((char *)input.buf, "Cloud Profile Loaded!", 20));
}

static void poll_net(void) {
    int t, i;
    if (!inf) return;
    for (t = 0; t < 12; t++) {
        int n = host_io(MBOX_NET_RECV, 48, 0, 0); if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (rxs == 1) rxs = (b == 0xFE) ? 2 : 1;
            else if (rxs == 2) rxs = (b == 0xCA) ? 3 : 1;
            else if (rxs == 3) { rlo = b; rxs = 4; }
            else if (rxs == 4) { rxw = (short)((int)rlo | ((int)b << 8)); if (rxw > 94) rxw = 94; rxl = 0; rxs = 5; }
            else if (rxs == 5) {
                rx[rxl++] = b;
                if (rxl >= rxw) {
                    rxs = 0; inf = 0;
                    if (rx[0] == 1 && rxl >= 25) apply_restored();
                    else if (rx[0] == 2 && rxl >= 22) {
                        scpy(st, (const char *)(rx + 2), 20);
                        input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 15, 1);
                        host_io(MBOX_BL6_PREF, 1, 22, scpy((char *)input.buf, st, 19));
                    }
                    return;
                }
            }
        }
    }
}

static void pin_digit(char d) {
    if (pin_len >= 4) return;
    pin_in[pin_len++] = d; pin_in[pin_len] = 0;
    if (pin_len == 4) {
        if (set_pin_m) {
            scpy(pin_saved, pin_in, 4); set_pin_m = 0; pin_len = 0;
            scpy(st, "Lock PIN updated!", 24);
        } else {
            int ok = 1, i;
            for (i = 0; i < 4; i++) if (pin_in[i] != pin_saved[i]) ok = 0;
            pin_len = 0; pin_in[0] = 0;
            if (ok) { locked = 0; scpy(st, "Unlocked!", 24); input.buf[0] = 2; host_io(MBOX_BL6_PREF, 1, 15, 1); }
            else    { scpy(st, "Wrong PIN (try 1234)", 24); input.buf[0] = 4; host_io(MBOX_BL6_PREF, 1, 15, 1); }
        }
    }
}

void main(void) {
    scpy(pin_saved, "1234", 4);
    scpy(uname, "Guest", 14);
    scpy(st, "Sync Profile or Lock", 24);

    for (;;) {
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1];
        poll_net();

        if (k) {
            if (locked || set_pin_m) {
                if (k >= '0' && k <= '9') pin_digit((char)k);
                else if ((k == 8 || k == 127) && pin_len) pin_in[--pin_len] = 0;
                else if (k == 27 && set_pin_m) { set_pin_m = 0; pin_len = 0; }
            }
        }

        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (locked || set_pin_m) {
                if (my >= 64 && my < 106 && mx >= 26 && mx < 166) {
                    int r = (my - 64) / 20, c = (mx - 26) / 28;
                    if (r >= 0 && r < 2 && c >= 0 && c < 5) pin_digit((char)('0' + (r * 5 + c)));
                }
            } else if (my >= 17 && my < 30) {
                if (mx < 54) sync_up();
                else if (mx < 104) { scpy(st, "Loading H:/PROFILE...", 24); pr_send("G\n"); }
                else if (mx < 142) { set_pin_m = 1; pin_len = 0; pin_in[0] = 0; }
                else { locked = 1; pin_len = 0; pin_in[0] = 0; scpy(st, "UNOS Locked - Enter PIN", 24); }
            } else if (my >= 104 && my < 118) {
                if (mx < 90) host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "NETMENU", 8));
                else host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "SETTINGS", 9));
            }
        }

        dw_begin();
        if (locked || set_pin_m) {
            int i; char stars[6];
            dw_rect(4, 16, 178, 108, 3);
            dw_bevel(16, 22, 154, 94, 1, 1);
            dw_text(34, 28, set_pin_m ? "Set New 4-Digit PIN" : "UNOS LOCK SCREEN", 3);
            dw_bevel(52, 42, 82, 14, 1, 0);
            for (i = 0; i < pin_len; i++) stars[i] = '*'; stars[pin_len] = 0;
            dw_text(78, 46, pin_len ? stars : "----", 0);
            for (i = 0; i < 10; i++) {
                char d[2]; d[0] = (char)('0' + i); d[1] = 0;
                dw_btn(26 + (i % 5) * 28, 64 + (i / 5) * 20, 24, 16, d, 0);
            }
            dw_text(22, 106, st, 0);
        } else {
            dw_rect(6, 17, 174, 13, 3);
            dw_btn(6,   17, 46, 12, "SyncUp", 1);
            dw_btn(54,  17, 48, 12, "Restor", 0);
            dw_btn(104, 17, 36, 12, "PIN",    0);
            dw_btn(142, 17, 38, 12, "Lock",   0);

            dw_bevel(6, 34, 174, 64, 1, 0);
            dw_text(12, 40, "Roaming Cloud Profile", 3);
            dw_text(12, 52, "Syncs Theme, Wall, SFX,", 0);
            dw_text(12, 62, "Locale, TZ, PIN & 6 Pins", 0);
            dw_text(12, 74, "to H:/PROFILE.JSON!", 0);
            dw_text(12, 86, st, 3);

            dw_btn(6,  104, 84, 13, "Net Login", 0);
            dw_btn(94, 104, 86, 13, "Settings",  0);
        }
        dl_flush();
        input.status = (unsigned char)(APP_ST_DIRTY | (inf ? APP_ST_WANT_TICK : 0));
        __yield();
    }
}
