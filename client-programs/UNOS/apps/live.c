/* UNOS UzeNet Live Social Hub & Leaderboards (LIVE.UAP, kind=5, vmcc)
 * Shows online UzeNet players, active rooms, and global high scores via
 * UMX1 Stream 3 (op='O'), with one-click Join Game (SD or BL6 RUCAT3)! */
#include "unos_app.h"

#define MAX_R 7
static char col0[MAX_R][14];
static char col1[MAX_R][10];
static char col2[MAX_R][10];
static char hdr[22];
static int rcnt, rsel, tab; /* 0=Online, 1=Scores */

static void req_tab(int t) {
    tab = t; rcnt = 0; rsel = 0;
    hdr[0] = 0;
    input.buf[0] = t ? 'H' : 'L';
    host_io(MBOX_UMX_SEND, 3, 'O', 1);
}

static void parse_f(const unsigned char *s, int n, int *p, char *d, int cap) {
    int k = 0;
    while (*p < n && s[*p] != '|') {
        if (k + 1 < cap) d[k++] = (char)s[*p];
        (*p)++;
    }
    if (*p < n && s[*p] == '|') (*p)++;
    d[k] = 0;
}

static void pump_rx(void) {
    int t, i;
    for (t = 0; t < 8; t++) {
        int n = host_io(MBOX_UMX_RECV, 1, 0, 48);
        if (n <= 0) break;
        if (input.buf[0] == 'S') {
            int ln = n - 1; if (ln > 21) ln = 21;
            for (i = 0; i < ln; i++) hdr[i] = (char)input.buf[1 + i];
            hdr[ln] = 0; rcnt = 0; rsel = 0;
        } else if (input.buf[0] == 'L' && n > 1 && rcnt < MAX_R) {
            int pos = 1;
            parse_f(input.buf, n, &pos, col0[rcnt], 14);
            parse_f(input.buf, n, &pos, col1[rcnt], 10);
            parse_f(input.buf, n, &pos, col2[rcnt], 10);
            rcnt++;
        }
    }
}

static void chain_app(const char *nm) {
    int i = 0;
    while (nm[i] && i < 10) { input.buf[i] = (unsigned char)nm[i]; i++; }
    input.buf[i] = 0;
    host_io(MBOX_LAUNCH_UAP, 0, 0, i);
}

static void join_selected(void) {
    int i = 0;
    if (tab != 0 || rsel < 0 || rsel >= rcnt) return;
    if (!col1[rsel][0]) { chain_app("CHAT"); return; }
    /* Hand off 8-char room_rom_id to BL6 AT+UNBOOT: boots SD or downloads! */
    while (col1[rsel][i] && i < 8) { input.buf[i] = (unsigned char)col1[rsel][i]; i++; }
    input.buf[i] = 0;
    host_io(MBOX_LAUNCH_UZE, 1, 0, i);
}

static void render(void) {
    int row;
    dw_begin();
    dw_btn(6,   18, 44, 12, "Online", tab == 0);
    dw_btn(52,  18, 44, 12, "Scores", tab == 1);
    dw_btn(98,  18, 34, 12, "Chat", 0);
    dw_btn(134, 18, 46, 12, "Refresh", 0);

    dw_text(8, 33, hdr[0] ? hdr : "Syncing UzeNet...", 3);
    dw_bevel(6, 43, 174, 62, 1, 0);
    for (row = 0; row < rcnt && row < 6; row++) {
        int ry = 45 + row * 10;
        int fg = (row == rsel) ? 1 : 0;
        if (row == rsel) dw_rect(8, ry, 170, 10, 3);
        dw_text(10, ry + 1, col0[row], fg);
        if (col1[row][0]) dw_text(88, ry + 1, col1[row], fg);
        if (col2[row][0]) dw_text(142, ry + 1, col2[row], row == rsel ? 1 : 3);
    }

    if (tab == 0) {
        dw_btn(6,   108, 60, 12, "Join Game", 1);
        dw_btn(68,  108, 54, 12, "FN Lobby", 0);
        dw_btn(124, 108, 56, 12, "ROM Store", 0);
    } else {
        dw_btn(6,   108, 84, 12, "Open ROM Store", 1);
        dw_btn(94,  108, 86, 12, "Game Library", 0);
    }
    dl_flush();
}

int main(void) {
    input.buf[0] = 0;
    host_io(MBOX_BL6_PREF, 1, 11, 1); /* Clear taskbar unread badge */
    req_tab(0);
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        pump_rx();
        if ((fl & 4) && (mb & 1)) {
            if (my >= 18 && my < 30) {
                if (mx < 51) req_tab(0);
                else if (mx < 97) req_tab(1);
                else if (mx < 133) chain_app("CHAT");
                else req_tab(tab);
            } else if (my >= 45 && my < 105) {
                int r = (my - 45) / 10;
                if (r >= 0 && r < rcnt) {
                    if (r == rsel && tab == 0) join_selected();
                    else rsel = r;
                }
            } else if (my >= 108 && my < 120) {
                if (tab == 0) {
                    if (mx < 67) join_selected();
                    else if (mx < 123) chain_app("FNLOBBY");
                    else chain_app("STORE");
                } else {
                    if (mx < 92) chain_app("STORE");
                    else chain_app("GAMES");
                }
            }
        } else if (k) {
            if (k == UOS_KEY_UP && rsel > 0) rsel--;
            else if (k == UOS_KEY_DOWN && rsel + 1 < rcnt) rsel++;
            else if (k == UOS_KEY_LEFT) req_tab(0);
            else if (k == UOS_KEY_RIGHT) req_tab(1);
            else if (k == UOS_KEY_ENTER) join_selected();
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
