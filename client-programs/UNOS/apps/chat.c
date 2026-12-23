/* UNOS Embedded UzeNet Chat Lobby (CHAT.UAP, kind=5, compiled w/ vmcc)
 * Uses UMX1 Stream 2 via host mailbox MBOX_UMX_SEND / MBOX_UMX_RECV! */
#include "unos_app.h"

#define MAX_L 8
#define L_W   28
static char lines[MAX_L][L_W];
static int lcnt, users;
static char inbuf[22];
static int inlen;

static void push_line(const char *s, int n) {
    int i, j;
    if (lcnt < MAX_L) {
        j = lcnt++;
    } else {
        for (i = 1; i < MAX_L; i++)
            for (j = 0; j < L_W; j++) lines[i - 1][j] = lines[i][j];
        j = MAX_L - 1;
    }
    if (n >= L_W) n = L_W - 1;
    for (i = 0; i < n; i++) {
        unsigned char c = (unsigned char)s[i];
        lines[j][i] = (c >= 32 && c <= 126) ? (char)c : ' ';
    }
    lines[j][n] = 0;
}

static void send_msg(const char *s, int n) {
    int i;
    if (n <= 0) return;
    if (n > 28) n = 28;
    for (i = 0; i < n; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_UMX_SEND, 2, 'M', n);
}

static void pump_rx(void) {
    int tries;
    for (tries = 0; tries < 4; tries++) {
        int n = host_io(MBOX_UMX_RECV, 0, 0, 48);
        if (n <= 0) break;
        if (input.buf[0] == 'M' && n > 1) push_line((const char *)(input.buf + 1), n - 1);
        else if (input.buf[0] == 'T' && n >= 5) users = input.buf[4] ? (int)input.buf[4] : 1;
    }
}

static void render(void) {
    char hdr[24], num[8];
    int i, p = 0;
    dw_begin();
    { const char *s = "UzeNet Chat  Users:"; while (s[p]) { hdr[p] = s[p]; p++; } }
    fmt_int(num, users);
    i = 0; while (num[i]) hdr[p++] = num[i++]; hdr[p] = 0;
    dw_text(8, 18, hdr, 0);
    dw_rect(6, 28, 174, 74, 0);
    for (i = 0; i < lcnt; i++) dw_text(8, 30 + i * 9, lines[i], lines[i][0] == '=' ? 3 : 1);
    dw_bevel(6, 105, 118, 15, 1, 0);
    dw_text(9, 109, inlen ? inbuf : "Type + Enter", inlen ? 0 : 2);
    dw_btn(126, 105, 24, 15, "Hi", 0);
    dw_btn(152, 105, 26, 15, "Go", 1);
    dl_flush();
}

int main(void) {
    lcnt = 0; users = 1; inlen = 0; inbuf[0] = 0;
    push_line("== UzeNet Chat Lobby ==", 23);
    /* Request stream open / join */
    host_io(MBOX_UMX_SEND, 2, 'J', 0);
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        pump_rx();
        if ((fl & 4) && (mb & 1) && my >= 105 && my < 120) {
            if (mx >= 126 && mx < 150) send_msg("Hello UzeNet!", 13);
            else if (mx >= 152 && inlen > 0) { send_msg(inbuf, inlen); inlen = 0; inbuf[0] = 0; }
        } else if (k) {
            if (k == UOS_KEY_BKSP || k == UOS_KEY_DEL) { if (inlen > 0) inbuf[--inlen] = 0; }
            else if (k == UOS_KEY_ENTER) { if (inlen > 0) { send_msg(inbuf, inlen); inlen = 0; inbuf[0] = 0; } }
            else if (k >= 32 && k <= 126 && inlen < 20) { inbuf[inlen++] = (char)k; inbuf[inlen] = 0; }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
