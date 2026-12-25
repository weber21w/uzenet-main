/*
 * UNOS Text Editor (EDIT.UAP, kind=5, compiled w/ vmcc)
 * Full PS/2 keyboard + Click-and-Drag Text Selection + Highlight + Cut/Copy/Paste
 * + Caret Editing + On-Screen Mini-Keyboard + [+] Maximize (14x44) + U:/ & SD Save!
 */
#include "unos_app.h"

#define DOC_MAX 384
static char doc[DOC_MAX];
static int doc_len, scroll, cur, sel_a, sel_b;
static char fname[14];
static const char kb0[14] = "ABCDEFGHIJKLM";
static const char kb1[14] = "NOPQRSTUVWXYZ";
static const char kb2[14] = "0123456789 .!";

static int is_max(void) { return (input.win_x == 0 && input.win_y == 0); }

static void load_doc(void) {
    int off, i;
    host_io(MBOX_DOC, 0, 0, 14);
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
    cur = doc_len;
    sel_a = cur;
    sel_b = cur;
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

static int sel_lo(void) { return (sel_a < sel_b) ? sel_a : sel_b; }
static int sel_hi(void) { return (sel_a > sel_b) ? sel_a : sel_b; }

static void del_sel(void) {
    int lo = sel_lo(), hi = sel_hi(), i;
    if (lo == hi) return;
    for (i = hi; i <= doc_len; i++) doc[lo + i - hi] = doc[i];
    doc_len -= (hi - lo);
    cur = lo;
    sel_a = lo;
    sel_b = lo;
}

static void insert_ch(char c) {
    int i;
    del_sel();
    if (doc_len + 1 >= DOC_MAX) return;
    for (i = doc_len; i >= cur; i--) doc[i + 1] = doc[i];
    doc[cur++] = c;
    doc_len++;
    sel_a = cur;
    sel_b = cur;
}

static void do_bksp(void) {
    int i;
    if (sel_a != sel_b) { del_sel(); return; }
    if (cur <= 0) return;
    for (i = cur; i <= doc_len; i++) doc[i - 1] = doc[i];
    cur--;
    doc_len--;
    sel_a = cur;
    sel_b = cur;
}

static void do_copy(int cut) {
    int lo = sel_lo(), hi = sel_hi(), n, i;
    if (lo == hi) { lo = 0; hi = doc_len; }
    n = hi - lo;
    if (n > 48) n = 48;
    for (i = 0; i < n; i++) input.buf[i] = (unsigned char)doc[lo + i];
    host_io(MBOX_CLIP, 1, 0, n);
    if (cut && sel_a != sel_b) del_sel();
}

static void do_paste(void) {
    int n = host_io(MBOX_CLIP, 0, 0, 48), i;
    if (n <= 0) return;
    del_sel();
    for (i = 0; i < n; i++) insert_ch((char)input.buf[i]);
}

/* Map window-relative (mx, my) inside text area to exact doc[] character index */
static int pos_from_xy(int mx, int my, int cols) {
    int tr = (my - 29) / 9;
    int tc = (mx - 7 + 2) / 6;
    int target_lno, lno = 0, pos = 0;
    if (tr < 0) tr = 0;
    if (tc < 0) tc = 0;
    if (tc > cols) tc = cols;
    target_lno = scroll + tr;
    while (pos <= doc_len) {
        int line_start = pos, c = 0;
        while (pos < doc_len && c < cols && doc[pos] != '\n') { pos++; c++; }
        if (lno == target_lno) {
            return line_start + ((tc < c) ? tc : c);
        }
        if (pos < doc_len && doc[pos] == '\n') pos++;
        else if (pos >= doc_len) return doc_len;
        lno++;
    }
    return doc_len;
}

static void render(void) {
    int full = is_max();
    int bw = full ? 280 : 178, bh = full ? 180 : 108;
    int cols = full ? 44 : 26, max_rows = full ? 14 : 4;
    int by = full ? 164 : 108;
    int lo = sel_lo(), hi = sel_hi();
    int pos = 0, lno = 0, drawn = 0, r, c;
    char ks[2], sb[14];

    g_wx = input.win_x; g_wy = input.win_y; dl_pos = 0;
    fb_clip(full ? 4 : g_wx + 4, full ? 16 : g_wy + 16, bw, bh);
    dw_rect(4, 16, bw, bh, 1);
    dw_text(7, 17, fname, 3);
    if (lo < hi) {
        sb[0] = 'S'; sb[1] = ':'; fmt_int(sb + 2, hi - lo);
        dw_text(bw - 62, 17, sb, 3);
    }
    dw_text(bw - 24, 17, "^ v", 3);
    dw_rect(6, 26, bw - 4, 1, 2);

    while (drawn < max_rows) {
        int line_start = pos, n = 0;
        int end_nl = 0;
        while (pos < doc_len && n < cols) {
            if (doc[pos] == '\n') { end_nl = 1; pos++; break; }
            pos++; n++;
        }
        if (lno >= scroll) {
            int ry = 29 + drawn * 9;
            ks[1] = 0;
            for (c = 0; c < n; c++) {
                int idx = line_start + c;
                int cx = 7 + c * 6;
                int in_s = (idx >= lo && idx < hi);
                if (in_s) dw_rect(cx, ry - 1, 6, 9, 3);
                ks[0] = doc[idx];
                dw_text(cx, ry, ks, in_s ? 1 : 0);
                if (idx == cur) dw_rect(cx, ry - 1, 1, 9, in_s ? 1 : 3);
            }
            if (cur == line_start + n && (!end_nl || cur == line_start + n)) {
                /* Caret at end of this visual line */
                if (cur == doc_len || end_nl || n < cols) {
                    dw_rect(7 + n * 6, ry - 1, 1, 9, 3);
                }
            }
            drawn++;
        }
        lno++;
        if (pos >= doc_len && !end_nl) break;
    }

    if (!full) {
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
    } else {
        dw_rect(6, 159, bw - 4, 1, 2);
    }

    dw_btn(6,   by, 24, 12, "SP", 0);
    dw_btn(31,  by, 24, 12, "EN", 0);
    dw_btn(56,  by, 20, 12, "BS", 0);
    dw_btn(77,  by, 24, 12, "Cut", lo < hi);
    dw_btn(102, by, 24, 12, "Cpy", lo < hi);
    dw_btn(127, by, 24, 12, "Pst", 0);
    dw_btn(152, by, 28, 12, "Sav", 1);
    dl_flush();
}

int main(void) {
    load_doc();
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int full = is_max();
        int bw = full ? 280 : 178, cols = full ? 44 : 26;
        int txt_y1 = full ? 156 : 66, by = full ? 164 : 108;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];

        if (fl & 4) {
            if (my >= 27 && my < txt_y1 && mx >= 6) {
                int p = pos_from_xy(mx, my, cols);
                if (mb & 1) { cur = p; sel_a = p; sel_b = p; }
                else if (mb & 4) { sel_b = p; cur = p; }
            } else if (mb & 1) {
                if (my >= 16 && my < 27 && mx >= bw - 28) {
                    if (mx < bw - 14) { if (scroll > 0) scroll--; }
                    else scroll++;
                } else if (!full && my >= 70 && my < 106 && mx >= 7) {
                    int r = (my - 70) / 12, c = (mx - 7) / 13;
                    if (r < 3 && c < 13) {
                        const char *rp = (r == 0) ? kb0 : (r == 1 ? kb1 : kb2);
                        insert_ch(rp[c]);
                    }
                } else if (my >= by && my < by + 13) {
                    if (mx < 30) insert_ch(' ');
                    else if (mx < 55) insert_ch('\n');
                    else if (mx < 76) do_bksp();
                    else if (mx < 101) do_copy(1);
                    else if (mx < 126) do_copy(0);
                    else if (mx < 151) do_paste();
                    else save_doc();
                }
            }
        } else if (k) {
            if (k == 0x01) { sel_a = 0; sel_b = doc_len; cur = doc_len; }
            else if (k == 0x03) do_copy(0);
            else if (k == 0x10) {
                save_doc(); do_copy(0);
                input.buf[0]='P';input.buf[1]='R';input.buf[2]='I';input.buf[3]='N';input.buf[4]='T';input.buf[5]=0;
                host_io(MBOX_LAUNCH_UAP, 0, 0, 5);
            }
            else if (k == 0x18) do_copy(1);
            else if (k == 0x16) do_paste();
            else if (k == UOS_KEY_LEFT) { if (cur > 0) cur--; sel_a = cur; sel_b = cur; }
            else if (k == UOS_KEY_RIGHT) { if (cur < doc_len) cur++; sel_a = cur; sel_b = cur; }
            else if (k == UOS_KEY_UP && scroll > 0) scroll--;
            else if (k == UOS_KEY_DOWN) scroll++;
            else if (k == UOS_KEY_BKSP || k == UOS_KEY_DEL) do_bksp();
            else if (k == UOS_KEY_ENTER) insert_ch('\n');
            else if (k >= 32 && k <= 126) insert_ch((char)k);
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
