/* UNOS Embedded Text Editor (EDIT.UAP, kind=5, compiled w/ vmcc)
 * Full PS/2 keyboard + clickable on-screen mini-keyboard + Clipboard + U:/ & SD save! */
#include "unos_app.h"

#define DOC_MAX 384
static char doc[DOC_MAX];
static int doc_len, scroll;
static char fname[14];
static const char kb0[14] = "ABCDEFGHIJKLM";
static const char kb1[14] = "NOPQRSTUVWXYZ";
static const char kb2[14] = "0123456789 .!";

static void load_doc(void) {
    int n, off, i;
    n = host_io(MBOX_DOC, 0, 0, 14);
    for (i = 0; i < 13 && input.buf[i]; i++) fname[i] = (char)input.buf[i];
    fname[i] = 0;
    doc_len = (int)g_io_aux;
    if (doc_len < 0) doc_len = 0;
    if (doc_len >= DOC_MAX) doc_len = DOC_MAX - 1;
    for (off = 0; off < doc_len; off += 48) {
        int ch = (doc_len - off > 48) ? 48 : (doc_len - off);
        host_io(MBOX_DOC, 1, off, ch);
        for (i = 0; i < ch; i++) doc[off + i] = (char)input.buf[i];
    }
    doc[doc_len] = 0;
    scroll = 0;
}

static void save_doc(void) {
    int off, i;
    for (off = 0; off < doc_len; off += 48) {
        int ch = (doc_len - off > 48) ? 48 : (doc_len - off);
        for (i = 0; i < ch; i++) input.buf[i] = (unsigned char)doc[off + i];
        host_io(MBOX_DOC, 2, off, ch);
    }
    host_io(MBOX_DOC, 3, doc_len, 0);
}

static void append_ch(char c) {
    if (doc_len + 1 < DOC_MAX) { doc[doc_len++] = c; doc[doc_len] = 0; }
}

static void render(void) {
    char line[28], ks[2];
    int pos = 0, lno = 0, drawn = 0, r, c;
    dw_begin();
    dw_text(7, 17, fname, 3);
    dw_rect(6, 26, 174, 1, 2);
    while (pos < doc_len && drawn < 4) {
        int n = 0;
        while (pos < doc_len && n < 26) {
            char ch = doc[pos++];
            if (ch == '\n') break;
            line[n++] = ch;
        }
        line[n] = 0;
        if (lno >= scroll) {
            dw_text(7, 29 + drawn * 9, line, 0);
            drawn++;
        }
        lno++;
    }
    dw_rect(6, 67, 174, 1, 2);
    ks[1] = 0;
    for (r = 0; r < 3; r++) {
        const char *rp = (r == 0) ? kb0 : (r == 1 ? kb1 : kb2);
        for (c = 0; c < 13; c++) {
            int kx = 7 + c * 13, ky = 70 + r * 12;
            dw_bevel(kx, ky, 12, 11, 2, 1);
            ks[0] = rp[c];
            dw_text(kx + 3, ky + 2, ks, 0);
        }
    }
    dw_btn(7,   108, 28, 12, "SPC", 0);
    dw_btn(37,  108, 26, 12, "ENT", 0);
    dw_btn(65,  108, 22, 12, "BS",  0);
    dw_btn(89,  108, 26, 12, "Cpy", 0);
    dw_btn(117, 108, 26, 12, "Pst", 0);
    dw_btn(145, 108, 34, 12, "Save", 1);
    dl_flush();
}

int main(void) {
    load_doc();
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if ((fl & 4) && (mb & 1)) {
            if (my >= 70 && my < 106 && mx >= 7) {
                int r = (my - 70) / 12, c = (mx - 7) / 13;
                if (r < 3 && c < 13) {
                    const char *rp = (r == 0) ? kb0 : (r == 1 ? kb1 : kb2);
                    append_ch(rp[c]);
                }
            } else if (my >= 108 && my < 120) {
                int i, n;
                if (mx < 36) append_ch(' ');
                else if (mx < 64) append_ch('\n');
                else if (mx < 88) { if (doc_len > 0) doc[--doc_len] = 0; }
                else if (mx < 116) {
                    n = (doc_len > 48) ? 48 : doc_len;
                    for (i = 0; i < n; i++) input.buf[i] = (unsigned char)doc[i];
                    host_io(MBOX_CLIP, 1, 0, n);
                } else if (mx < 144) {
                    n = host_io(MBOX_CLIP, 0, 0, 48);
                    for (i = 0; i < n; i++) append_ch((char)input.buf[i]);
                } else {
                    save_doc();
                }
            }
        } else if (k) {
            int i, n;
            if (k == 0x03) { /* Ctrl+C */
                n = (doc_len > 48) ? 48 : doc_len;
                for (i = 0; i < n; i++) input.buf[i] = (unsigned char)doc[i];
                host_io(MBOX_CLIP, 1, 0, n);
            } else if (k == 0x16) { /* Ctrl+V */
                n = host_io(MBOX_CLIP, 0, 0, 48);
                for (i = 0; i < n; i++) append_ch((char)input.buf[i]);
            } else if (k == UOS_KEY_UP && scroll > 0) scroll--;
            else if (k == UOS_KEY_DOWN) scroll++;
            else if (k == UOS_KEY_BKSP || k == UOS_KEY_DEL) { if (doc_len > 0) doc[--doc_len] = 0; }
            else if (k == UOS_KEY_ENTER) append_ch('\n');
            else if (k >= 32 && k <= 126) append_ch((char)k);
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
