/* UzeCalc Mini Spreadsheet (SHEET.UAP, kind=5, compiled w/ vmcc)
 * 6x10 cell grid (A1..F10), live formula engine (=A1+B2*C3, =SUM/AVG/MIN/MAX/CNT(A1:A5)),
 * mouse & keyboard editing, Copy/Paste clipboard, and U:/SHEET.CSV Save/Load! */
#include "unos_app.h"

#define SCOLS 6
#define SROWS 10
#define NCELLS (SCOLS * SROWS) /* 60 cells */
#define CLEN 14
#define VCOLS 5
#define VROWS 6

static char cells[NCELLS][CLEN]; /* 840 B */
static int  vals[NCELLS];        /* 240 B */
static unsigned char is_num[NCELLS]; /* 60 B */
static unsigned char cur_c, cur_r, top_c, top_r, status_id;

static int cidx(int c, int r) { return r * SCOLS + c; }

static void str_set(int idx, const char *s) {
    int i = 0;
    while (s[i] && i < CLEN - 1) { cells[idx][i] = s[i]; i++; }
    cells[idx][i] = 0;
}

static int parse_cell_ref(const char *s, int *pos, int *out_c, int *out_r) {
    int p = *pos, ch = (int)(unsigned char)s[p], r = 0, c;
    if (ch >= 'a' && ch <= 'z') ch -= 32;
    if (ch < 'A' || ch >= 'A' + SCOLS) return 0;
    c = ch - 'A';
    p++;
    if (s[p] < '0' || s[p] > '9') return 0;
    while (s[p] >= '0' && s[p] <= '9') { r = r * 10 + (s[p] - '0'); p++; }
    if (r < 1 || r > SROWS) return 0;
    *out_c = c; *out_r = r - 1; *pos = p;
    return 1;
}

static int eval_range(int fn, const char *s, int *pos) {
    int c0, r0, c1, r1, c, r, acc = 0, cnt = 0, first = 1;
    if (!parse_cell_ref(s, pos, &c0, &r0)) return 0;
    if (s[*pos] == ':') {
        (*pos)++;
        if (!parse_cell_ref(s, pos, &c1, &r1)) { c1 = c0; r1 = r0; }
    } else { c1 = c0; r1 = r0; }
    if (s[*pos] == ')') (*pos)++;
    if (c0 > c1) { int t = c0; c0 = c1; c1 = t; }
    if (r0 > r1) { int t = r0; r0 = r1; r1 = t; }
    for (r = r0; r <= r1; r++) {
        for (c = c0; c <= c1; c++) {
            int k = cidx(c, r);
            if (!is_num[k]) continue;
            int v = vals[k];
            if (fn == 0 || fn == 1) acc += v;
            else if (fn == 2) { if (first || v < acc) acc = v; }
            else if (fn == 3) { if (first || v > acc) acc = v; }
            first = 0; cnt++;
        }
    }
    if (fn == 4) return cnt;
    if (fn == 1) return cnt ? (acc / cnt) : 0;
    return first ? 0 : acc;
}

static int parse_atom(const char *s, int *pos) {
    int p = *pos, neg = 0, v = 0, c, r, ch0, ch1, ch2;
    while (s[p] == ' ') p++;
    if (s[p] == '-') { neg = 1; p++; }
    else if (s[p] == '+') p++;
    /* Check 3-letter range functions SUM/AVG/MIN/MAX/CNT */
    ch0 = s[p]; ch1 = s[p + 1]; ch2 = s[p + 2];
    if (ch0 >= 'a' && ch0 <= 'z') ch0 -= 32;
    if (ch1 >= 'a' && ch1 <= 'z') ch1 -= 32;
    if (ch2 >= 'a' && ch2 <= 'z') ch2 -= 32;
    if (s[p + 3] == '(') {
        int fn = -1;
        if (ch0 == 'S' && ch1 == 'U' && ch2 == 'M') fn = 0;
        else if (ch0 == 'A' && ch1 == 'V' && ch2 == 'G') fn = 1;
        else if (ch0 == 'M' && ch1 == 'I' && ch2 == 'N') fn = 2;
        else if (ch0 == 'M' && ch1 == 'A' && ch2 == 'X') fn = 3;
        else if (ch0 == 'C' && ch1 == 'N' && ch2 == 'T') fn = 4;
        if (fn >= 0) {
            p += 4;
            v = eval_range(fn, s, &p);
            *pos = p;
            return neg ? -v : v;
        }
    }
    if (parse_cell_ref(s, &p, &c, &r)) {
        v = vals[cidx(c, r)];
        *pos = p;
        return neg ? -v : v;
    }
    while (s[p] >= '0' && s[p] <= '9') { v = v * 10 + (s[p] - '0'); p++; }
    *pos = p;
    return neg ? -v : v;
}

static int eval_formula(const char *s) {
    int pos = 1, acc, term;
    acc = parse_atom(s, &pos);
    while (s[pos] == '*' || s[pos] == '/') {
        char op = s[pos++];
        int rhs = parse_atom(s, &pos);
        if (op == '*') acc = acc * rhs;
        else if (rhs != 0) acc = acc / rhs;
    }
    while (s[pos] == '+' || s[pos] == '-') {
        char op = s[pos++];
        term = parse_atom(s, &pos);
        while (s[pos] == '*' || s[pos] == '/') {
            char op2 = s[pos++];
            int rhs = parse_atom(s, &pos);
            if (op2 == '*') term = term * rhs;
            else if (rhs != 0) term = term / rhs;
        }
        if (op == '+') acc += term; else acc -= term;
    }
    return acc;
}

static void recalc(void) {
    int pass, i;
    /* Pass 1: plain numbers and text; Pass 2-3: resolve formulas & chained refs */
    for (pass = 0; pass < 3; pass++) {
        for (i = 0; i < NCELLS; i++) {
            const char *s = cells[i];
            if (!s[0]) { vals[i] = 0; is_num[i] = 0; continue; }
            if (s[0] == '=') {
                vals[i] = eval_formula(s);
                is_num[i] = 1;
            } else if (pass == 0) {
                int p = 0, neg = 0, v = 0, ok = 0;
                if (s[p] == '-') { neg = 1; p++; }
                while (s[p] >= '0' && s[p] <= '9') { v = v * 10 + (s[p] - '0'); p++; ok = 1; }
                if (ok && s[p] == 0) { vals[i] = neg ? -v : v; is_num[i] = 1; }
                else { vals[i] = 0; is_num[i] = 0; }
            }
        }
    }
}

static void load_demo(void) {
    int i;
    for (i = 0; i < NCELLS; i++) cells[i][0] = 0;
    str_set(cidx(0, 0), "ITEM");   str_set(cidx(1, 0), "QTY");
    str_set(cidx(2, 0), "COST");   str_set(cidx(3, 0), "TOTAL");
    str_set(cidx(0, 1), "UzeBx");  str_set(cidx(1, 1), "2");  str_set(cidx(2, 1), "45"); str_set(cidx(3, 1), "=B2*C2");
    str_set(cidx(0, 2), "ESP");    str_set(cidx(1, 2), "3");  str_set(cidx(2, 2), "12"); str_set(cidx(3, 2), "=B3*C3");
    str_set(cidx(0, 3), "SD");     str_set(cidx(1, 3), "4");  str_set(cidx(2, 3), "8");  str_set(cidx(3, 3), "=B4*C4");
    str_set(cidx(0, 4), "SUM");    str_set(cidx(1, 4), "=SUM(B2:B4)"); str_set(cidx(3, 4), "=SUM(D2:D4)");
    str_set(cidx(0, 5), "AVG");    str_set(cidx(3, 5), "=AVG(D2:D4)");
    recalc();
}

static void sheet_save(void) {
    int r, c, off = 0, bpos = 0, i;
    for (r = 0; r < SROWS; r++) {
        for (c = 0; c < SCOLS; c++) {
            const char *s = cells[cidx(c, r)];
            for (i = 0; s[i]; i++) {
                input.buf[bpos++] = (unsigned char)s[i];
                if (bpos == 48) { host_io(MBOX_FILE_WRITE, 48, off, 48); off += 48; bpos = 0; }
            }
            input.buf[bpos++] = (unsigned char)((c == SCOLS - 1) ? '\n' : ',');
            if (bpos == 48) { host_io(MBOX_FILE_WRITE, 48, off, 48); off += 48; bpos = 0; }
        }
    }
    if (bpos > 0) { host_io(MBOX_FILE_WRITE, bpos, off, bpos); off += bpos; }
    input.buf[0]='S'; input.buf[1]='H'; input.buf[2]='E'; input.buf[3]='E';
    input.buf[4]='T'; input.buf[5]='.'; input.buf[6]='C'; input.buf[7]='S';
    input.buf[8]='V'; input.buf[9]=0;
    host_io(MBOX_FILE_WRITE, 0, off, 9);
    status_id = 1;
}

static void sheet_load_named(const char *fn) {
    int total, off, chunk, i, r = 0, c = 0, p = 0, fnl = 0;
    while (fn[fnl] && fnl < 12) { input.buf[fnl] = (unsigned char)fn[fnl]; fnl++; }
    input.buf[fnl] = 0;
    total = host_io(MBOX_FILE_READ, 0, 0, fnl);
    if (total <= 0) return;
    for (i = 0; i < NCELLS; i++) cells[i][0] = 0;
    for (off = 0; off < total; off += 48) {
        chunk = total - off; if (chunk > 48) chunk = 48;
        host_io(MBOX_FILE_READ, chunk, off, chunk);
        for (i = 0; i < chunk && r < SROWS; i++) {
            char ch = (char)input.buf[i];
            if (ch == ',') { cells[cidx(c, r)][p] = 0; c++; p = 0; if (c >= SCOLS) c = SCOLS - 1; }
            else if (ch == '\n') { cells[cidx(c, r)][p] = 0; r++; c = 0; p = 0; }
            else if (ch >= 32 && p < CLEN - 1) cells[cidx(c, r)][p++] = ch;
        }
    }
    recalc();
    status_id = 2;
}

static void sheet_load(void) { sheet_load_named("SHEET.CSV"); }

static void ensure_vis(void) {
    if (cur_c < top_c) top_c = cur_c;
    if (cur_c >= top_c + VCOLS) top_c = (unsigned char)(cur_c - VCOLS + 1);
    if (cur_r < top_r) top_r = cur_r;
    if (cur_r >= top_r + VROWS) top_r = (unsigned char)(cur_r - VROWS + 1);
}

static void render(void) {
    int c, r, idx;
    char hdr[4], disp[16], bar[22];
    dw_begin();
    /* Top formula bar + Sv/Ld/Cl */
    dw_bevel(6, 18, 108, 11, 1, 0);
    bar[0] = (char)('A' + cur_c);
    if (cur_r + 1 >= 10) { bar[1] = '1'; bar[2] = '0'; bar[3] = ':'; idx = 4; }
    else { bar[1] = (char)('1' + cur_r); bar[2] = ':'; idx = 3; }
    {
        const char *src = cells[cidx(cur_c, cur_r)];
        int k = 0;
        while (src[k] && idx < 17) bar[idx++] = src[k++];
        bar[idx] = 0;
    }
    dw_text(8, 20, bar, 0);
    dw_btn(116, 18, 20, 11, "Sv", status_id == 1);
    dw_btn(137, 18, 20, 11, "Ld", status_id == 2);
    dw_btn(158, 18, 20, 11, "Cl", 0);

    /* Column headers (A..F), x=20..180, 32px per col */
    dw_bevel(6, 31, 14, 10, 2, 1);
    for (c = 0; c < VCOLS; c++) {
        int gx = 20 + c * 32;
        int col = top_c + c;
        dw_bevel(gx, 31, 32, 10, (col == cur_c) ? 3 : 2, 1);
        hdr[0] = (char)('A' + col); hdr[1] = 0;
        dw_text(gx + 13, 33, hdr, (col == cur_c) ? 1 : 0);
    }

    /* Rows */
    for (r = 0; r < VROWS; r++) {
        int gy = 41 + r * 12;
        int row = top_r + r;
        dw_bevel(6, gy, 14, 12, (row == cur_r) ? 3 : 2, 1);
        fmt_int(hdr, row + 1);
        dw_text(8, gy + 3, hdr, (row == cur_r) ? 1 : 0);
        for (c = 0; c < VCOLS; c++) {
            int gx = 20 + c * 32;
            int col = top_c + c;
            int sel = (col == cur_c && row == cur_r);
            int k = cidx(col, row);
            dw_rect(gx, gy, 32, 12, sel ? 3 : 1);
            dw_rect(gx, gy + 11, 32, 1, 2);
            dw_rect(gx + 31, gy, 1, 12, 2);
            if (is_num[k]) {
                fmt_int(disp, vals[k]);
                disp[5] = 0;
            } else {
                int j = 0;
                while (cells[k][j] && j < 5) { disp[j] = cells[k][j]; j++; }
                disp[j] = 0;
            }
            if (disp[0]) dw_text(gx + 2, gy + 3, disp, sel ? 1 : 0);
        }
    }
    /* Footer hint */
    dw_text(6, 115, "=SUM/AVG(A1:A5) Ent:Next", 0);
    dl_flush();
}

int main(void) {
    cur_c = 3; cur_r = 1; top_c = 0; top_r = 0; status_id = 0;
    load_demo();
    /* File association launch: if host pre-populated input.buf with a .CSV name, load it! */
    if (input.buf[0] >= 33 && input.buf[0] <= 126) {
        char fn[13]; int i = 0;
        while (input.buf[i] && i < 12) { fn[i] = (char)input.buf[i]; i++; }
        fn[i] = 0;
        sheet_load_named(fn);
    }
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        if ((fl & 4) && (mb & 1)) {
            status_id = 0;
            if (my >= 18 && my < 29) {
                if (mx >= 116 && mx < 136) sheet_save();
                else if (mx >= 137 && mx < 157) sheet_load();
                else if (mx >= 158 && mx < 178) {
                    int i; for (i = 0; i < NCELLS; i++) cells[i][0] = 0;
                    recalc();
                }
            } else if (mx >= 20 && mx < 180 && my >= 41 && my < 41 + VROWS * 12) {
                cur_c = (unsigned char)(top_c + (mx - 20) / 32);
                cur_r = (unsigned char)(top_r + (my - 41) / 12);
                ensure_vis();
            }
        }
        if (k) {
            int idx = cidx(cur_c, cur_r), len = 0, i, n;
            status_id = 0;
            while (cells[idx][len]) len++;
            if (k == 0x03) { /* Ctrl+C: copy cell text/formula to global clipboard */
                for (i = 0; i < len; i++) input.buf[i] = (unsigned char)cells[idx][i];
                host_io(MBOX_CLIP, 1, 0, len);
            } else if (k == 0x16) { /* Ctrl+V: paste global clipboard into cell */
                n = host_io(MBOX_CLIP, 0, 0, CLEN - 1);
                for (i = 0; i < n && i < CLEN - 1; i++) cells[idx][i] = (char)input.buf[i];
                cells[idx][i] = 0;
                recalc();
            } else if (k == UOS_KEY_LEFT) { if (cur_c > 0) cur_c--; }
            else if (k == UOS_KEY_RIGHT || k == 9) { if (cur_c < SCOLS - 1) cur_c++; }
            else if (k == UOS_KEY_UP) { if (cur_r > 0) cur_r--; }
            else if (k == UOS_KEY_DOWN || k == UOS_KEY_ENTER) { if (cur_r < SROWS - 1) cur_r++; }
            else if (k == UOS_KEY_BKSP) { if (len > 0) { cells[idx][len - 1] = 0; recalc(); } }
            else if (k == UOS_KEY_DEL) { cells[idx][0] = 0; recalc(); }
            else if (k >= 32 && k < 127 && len < CLEN - 1) {
                cells[idx][len] = (char)k; cells[idx][len + 1] = 0;
                recalc();
            }
            ensure_vis();
        }
        render();
        input.status = APP_ST_DIRTY;
        __yield();
    }
    return 0;
}
