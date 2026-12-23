/* UNOS Embedded Calculator (CALC.UAP, kind=5, compiled w/ vmcc) */
#include "unos_app.h"

static int acc, cur;
static char op;
static unsigned char is_new;
static const char kmap[16] = "789/456*123-C0=+";

static void calc_press(char k) {
    if (k == 'C') { acc = 0; cur = 0; op = 0; is_new = 1; return; }
    if (k >= '0' && k <= '9') {
        if (is_new) { cur = (int)(k - '0'); is_new = 0; }
        else if (cur < 9999999 && cur > -9999999) cur = cur * 10 + (int)(k - '0');
        return;
    }
    if (op && !is_new) {
        if (op == '+') cur = acc + cur;
        else if (op == '-') cur = acc - cur;
        else if (op == '*') cur = acc * cur;
        else if (op == '/' && cur != 0) cur = acc / cur;
    }
    acc = cur;
    op = (k == '=') ? 0 : k;
    is_new = 1;
}

static void do_clip(int paste) {
    char b[16];
    int i, n;
    if (!paste) {
        fmt_int(b, cur);
        n = 0; while (b[n]) { input.buf[n] = (unsigned char)b[n]; n++; }
        host_io(MBOX_CLIP, 1, 0, n);
    } else {
        n = host_io(MBOX_CLIP, 0, 0, 15);
        for (i = 0; i < n; i++) {
            char c = (char)input.buf[i];
            if (c >= '0' && c <= '9') calc_press(c);
        }
    }
}

static void render(void) {
    char b[16], ks[2];
    int r, c;
    dw_begin();
    dw_bevel(12, 20, 162, 16, 0, 0);
    fmt_int(b, cur);
    dw_text(18, 25, b, 1);
    ks[1] = 0;
    for (r = 0; r < 4; r++) {
        for (c = 0; c < 4; c++) {
            int bx = 12 + c * 41, by = 40 + r * 16;
            dw_bevel(bx, by, 39, 14, 2, 1);
            ks[0] = kmap[r * 4 + c];
            dw_text(bx + 17, by + 4, ks, 0);
        }
    }
    dw_btn(12, 106, 79, 14, "Copy", 0);
    dw_btn(95, 106, 79, 14, "Paste", 0);
    dl_flush();
}

int main(void) {
    acc = 0; cur = 0; op = 0; is_new = 1;
    for (;;) {
        unsigned char k = input.key;
        unsigned char fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if ((fl & 4) && (mb & 1)) {
            if (my >= 40 && my < 104 && mx >= 12 && mx < 176) {
                int col = (mx - 12) / 41, row = (my - 40) / 16;
                if (col < 4 && row < 4) calc_press(kmap[row * 4 + col]);
            } else if (my >= 106 && my < 120) {
                do_clip(mx >= 93);
            }
        } else if (k) {
            if (k == 0x03) do_clip(0);
            else if (k == 0x16) do_clip(1);
            else {
                if (k == UOS_KEY_ENTER) k = '=';
                else if (k == UOS_KEY_BKSP || k == 'c') k = 'C';
                if ((k >= '0' && k <= '9') || k == '+' || k == '-' ||
                    k == '*' || k == '/' || k == '=' || k == 'C') calc_press((char)k);
            }
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
