/* UNOS Embedded Retro Web / Gopher Browser (WEB.UAP, kind=5, compiled w/ vmcc)
 * Uses UMX1 Stream 3 via host mailbox MBOX_UMX_SEND / MBOX_UMX_RECV! */
#include "unos_app.h"

#define MAX_L 16
#define L_W   28
static char lines[MAX_L][L_W];
static int lcnt, scroll;
static char url[22];
static int ulen;

static void fetch(const char *u) {
    int i = 0;
    while (u[i] && i < 20) { url[i] = u[i]; input.buf[i] = (unsigned char)u[i]; i++; }
    url[i] = 0; ulen = i;
    lcnt = 0; scroll = 0;
    host_io(MBOX_UMX_SEND, 3, 'G', i);
}

static void pump_rx(void) {
    int tries, i;
    for (tries = 0; tries < 6; tries++) {
        int n = host_io(MBOX_UMX_RECV, 1, 0, 48);
        if (n <= 0) break;
        if (input.buf[0] == 'S') {
            lcnt = 0; scroll = 0;
        } else if (input.buf[0] == 'L' && n > 1 && lcnt < MAX_L) {
            int ln = n - 1;
            if (ln >= L_W) ln = L_W - 1;
            for (i = 0; i < ln; i++) {
                unsigned char c = input.buf[1 + i];
                lines[lcnt][i] = (c >= 32 && c <= 126) ? (char)c : ' ';
            }
            lines[lcnt][ln] = 0;
            lcnt++;
        }
    }
}

static void render(void) {
    int row;
    dw_begin();
    dw_btn(6,   18, 34, 12, "Home", 0);
    dw_btn(42,  18, 34, 12, "News", 0);
    dw_btn(78,  18, 26, 12, "Wx",   0);
    dw_btn(106, 18, 36, 12, "Goph", 0);
    dw_btn(144, 18, 36, 12, "Load", 1);
    dw_bevel(6, 32, 174, 12, 1, 0);
    dw_text(9, 34, url, 3);
    dw_bevel(6, 46, 174, 74, 1, 0);
    for (row = 0; row < 8; row++) {
        int idx = scroll + row;
        if (idx >= lcnt) break;
        dw_text(9, 48 + row * 9, lines[idx], lines[idx][0] == '=' ? 3 : 0);
    }
    dl_flush();
}

int main(void) {
    fetch("home");
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        pump_rx();
        if ((fl & 4) && (mb & 1) && my >= 18 && my < 30) {
            if (mx < 41) fetch("home");
            else if (mx < 77) fetch("news");
            else if (mx < 105) fetch("wx");
            else if (mx < 143) fetch("gopher");
            else fetch(url);
        } else if (k) {
            if (k == UOS_KEY_UP && scroll > 0) scroll--;
            else if (k == UOS_KEY_DOWN && scroll + 8 < lcnt) scroll++;
            else if (k == UOS_KEY_BKSP || k == UOS_KEY_DEL) { if (ulen > 0) url[--ulen] = 0; }
            else if (k == UOS_KEY_ENTER) fetch(url);
            else if (k >= 32 && k <= 126 && ulen < 20) { url[ulen++] = (char)k; url[ulen] = 0; }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
