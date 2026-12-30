/*
 * UNOS Coprocessor Zip/Unzip v2 (ZIP.UAP, kind=5, compiled w/ vmcc)
 * - 160 MHz ESP8266 Coprocessor PKZIP + IEEE CRC-32 + RFC-1951 DEFLATE/Store
 * - [Vw] Archive Contents Inspector (lists files, method, sizes inside .ZIP)
 * - [H:] 1-click jump to File Manager H:/ Cloud Zip/Unzip!
 */
#include "unos_app.h"

#define MAX_F 12
#define SRC_MAX 320
#define DST_MAX 472

static char fn[MAX_F * 13];
static unsigned char fmrk[MAX_F], src[SRC_MAX], dst[DST_MAX];
static unsigned short fsz[MAX_F];
static char st[25];
static unsigned char cnt, sel, scr, view_m;
static unsigned short bb_buf, bb_cnt, bit_pos;
static short bb_cap, bb_ovf;
static unsigned short f_off[4], f_comp[4], f_orig[4];
static unsigned char f_meth[4], f_idx[4];
static unsigned int f_crc[4];

static const unsigned short z_db[18] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385 };
static const unsigned char  z_de[18] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7 };
static const unsigned char  z_lb[28] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227 };
static const unsigned char  z_le[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };

static char *nm(int i) { return fn + i * 13; }
static int scpy(char *d, const char *s, int cap) { int i = 0; while (s[i] && i < cap) { d[i] = s[i]; i++; } d[i] = 0; return i; }
static void scat(char *d, const char *s) { int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < 23) d[i++] = s[j++]; d[i] = 0; }
static void scati(char *d, int v) { char nb[10]; fmt_int(nb, v); scat(d, nb); }
static void wr16(unsigned char *p, unsigned int v) { p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); }
static void wr32(unsigned char *p, unsigned int v) { wr16(p, v); wr16(p + 2, v >> 16); }
static int rd16(const unsigned char *p) { return (int)p[0] | ((int)p[1] << 8); }

static void notify(const char *msg) {
    input.buf[0] = 5; host_io(MBOX_BL6_PREF, 1, 15, 1);
    host_io(MBOX_BL6_PREF, 1, 22, scpy((char *)input.buf, msg, 19));
}

static unsigned int crc32_buf(const unsigned char *b, int n) {
    unsigned int c = 0xFFFFFFFFu;
    int i, k;
    for (i = 0; i < n; i++) {
        c ^= (unsigned int)b[i];
        for (k = 0; k < 8; k++) c = (c & 1u) ? ((c >> 1) ^ 0xEDB88320u) : (c >> 1);
    }
    return c ^ 0xFFFFFFFFu;
}

static int rev_bits(int v, int n) { int r = 0; while (n--) { r = (r << 1) | (v & 1); v >>= 1; } return r; }

static void put_bits(unsigned char *out, int *op, int val, int nb) {
    bb_buf |= (unsigned short)((val & ((1 << nb) - 1)) << bb_cnt);
    bb_cnt += (unsigned short)nb;
    while (bb_cnt >= 8) {
        if (*op < bb_cap) out[(*op)++] = (unsigned char)bb_buf; else bb_ovf = 1;
        bb_buf >>= 8; bb_cnt -= 8;
    }
}

static void emit_lit(unsigned char *out, int *op, int s) {
    int b = (s < 144) ? 8 : (s < 256 ? 9 : 7);
    put_bits(out, op, rev_bits((s < 144) ? (48 + s) : (s < 256 ? (256 + s) : (s - 256)), b), b);
}

static int deflate_fixed(const unsigned char *in, int n, unsigned char *out, int cap) {
    int op = 0, i = 0, j, k;
    bb_buf = 0; bb_cnt = 0; bb_cap = (short)cap; bb_ovf = 0;
    put_bits(out, &op, 3, 3);
    while (i < n && !bb_ovf) {
        int bl = 0, bd = 0, lim = (i > 120) ? (i - 120) : 0;
        for (j = i - 1; j >= lim; j--) {
            if (in[j] == in[i]) {
                int ml = 1;
                while (ml < 10 && i + ml < n && in[j + ml] == in[i + ml]) ml++;
                if (ml >= 3 && ml > bl) { bl = ml; bd = i - j; if (bl == 10) break; }
            }
        }
        if (bl >= 3) {
            int dc = 0;
            emit_lit(out, &op, 254 + bl);
            for (k = 13; k >= 0; k--) if (bd >= (int)z_db[k]) { dc = k; break; }
            put_bits(out, &op, rev_bits(dc, 5), 5);
            if (z_de[dc]) put_bits(out, &op, bd - (int)z_db[dc], (int)z_de[dc]);
            i += bl;
        } else emit_lit(out, &op, (int)in[i++]);
    }
    emit_lit(out, &op, 256);
    if (bb_cnt) put_bits(out, &op, 0, 8 - bb_cnt);
    return bb_ovf ? -1 : op;
}

static int get_bits(const unsigned char *in, int len, int nb) {
    int v = 0, i;
    for (i = 0; i < nb; i++, bit_pos++)
        if ((bit_pos >> 3) < len && (in[bit_pos >> 3] & (1 << (bit_pos & 7)))) v |= (1 << i);
    return v;
}

static int inflate_buf(const unsigned char *in, int len, unsigned char *out, int cap) {
    int op = 0, bfinal = 0;
    bit_pos = 0;
    while (!bfinal && (bit_pos >> 3) < len) {
        int bt;
        bfinal = get_bits(in, len, 1); bt = get_bits(in, len, 2);
        if (!bt) {
            int l, i;
            if (bit_pos & 7) bit_pos += (8 - (bit_pos & 7));
            l = get_bits(in, len, 16); get_bits(in, len, 16);
            for (i = 0; i < l && op < cap; i++) out[op++] = (unsigned char)get_bits(in, len, 8);
        } else if (bt == 1) {
            for (;;) {
                int c = 0, sym = -1, b;
                for (b = 1; b <= 9; b++) {
                    c = (c << 1) | get_bits(in, len, 1);
                    if (b == 7 && c <= 23) { sym = 256 + c; break; }
                    if (b == 8 && c >= 0x30 && c <= 0xC7) { sym = (c <= 0xBF) ? (c - 0x30) : (280 + c - 0xC0); break; }
                    if (b == 9 && c >= 0x190 && c <= 0x1FF) { sym = 144 + c - 0x190; break; }
                }
                if (sym < 0 || sym == 256) break;
                if (sym < 256) { if (op < cap) out[op++] = (unsigned char)sym; }
                else {
                    int li = sym - 257, ml, dc, dist, k;
                    if (li < 0 || li > 28) break;
                    ml = ((li == 28) ? 258 : (int)z_lb[li]) + (z_le[li] ? get_bits(in, len, (int)z_le[li]) : 0);
                    dc = rev_bits(get_bits(in, len, 5), 5);
                    if (dc > 17) break;
                    dist = (int)z_db[dc] + (z_de[dc] ? get_bits(in, len, (int)z_de[dc]) : 0);
                    for (k = 0; k < ml && op < cap; k++) out[op] = (op >= dist) ? out[op - dist] : 0, op++;
                }
            }
        } else return -1;
    }
    return op;
}

static int file_io_u(int wr, const char *name, unsigned char *buf, int n) {
    int off, k;
    if (!wr) {
        int r = host_io(MBOX_FILE_READ, 0, 0, scpy((char *)input.buf, name, 12));
        if (r < n) n = r;
    }
    for (off = 0; off < n; off += 48) {
        int c = (n - off > 48) ? 48 : (n - off);
        if (wr) {
            for (k = 0; k < c; k++) input.buf[k] = buf[off + k];
            host_io(MBOX_FILE_WRITE, c, off, c);
        } else {
            host_io(MBOX_FILE_READ, c, off, 0);
            for (k = 0; k < c; k++) buf[off + k] = input.buf[k];
        }
    }
    if (wr) host_io(MBOX_FILE_WRITE, 0, n, scpy((char *)input.buf, name, 12));
    return n;
}

static void scan_u(void) {
    int i; cnt = 0; sel = 0; scr = 0; view_m = 0;
    for (i = 0; i < 48 && cnt < MAX_F; i++) {
        host_io(MBOX_SD_LIST, 5, 256 + i * 32, 0);
        if (!input.buf[0] || !input.buf[13]) continue;
        scpy(nm(cnt), (const char *)input.buf, 12);
        fsz[cnt] = (unsigned short)rd16(input.buf + 18); fmrk[cnt] = 0; cnt++;
    }
}

static int pk_walk(int extract) {
    int n = file_io_u(0, nm(sel), dst, DST_MAX), p = 0, ext = 0;
    if (!extract) { cnt = 0; sel = 0; scr = 0; }
    while (p + 30 <= n && rd16(dst + p) == 0x4B50 && rd16(dst + p + 2) == 0x0403) {
        int meth = rd16(dst + p + 8), csz = rd16(dst + p + 18), osz = rd16(dst + p + 22);
        int nl = rd16(dst + p + 26), dp = p + 30 + nl + rd16(dst + p + 28), k;
        char onm[13];
        for (k = 0; k < nl && k < 12; k++) onm[k] = (char)dst[p + 30 + k];
        onm[k] = 0;
        if (dp + csz > n) break;
        if (!extract) {
            if (cnt < MAX_F) { scpy(nm(cnt), onm, 12); fsz[cnt] = (unsigned short)osz; fmrk[cnt] = (unsigned char)(meth == 8); cnt++; }
        } else {
            int ul = -1;
            if (!meth) { ul = (csz > SRC_MAX) ? SRC_MAX : csz; for (k = 0; k < ul; k++) src[k] = dst[dp + k]; }
            else if (meth == 8) ul = inflate_buf(dst + dp, csz, src, SRC_MAX);
            if (ul >= 0 && onm[0]) { file_io_u(1, onm, src, ul); ext++; }
        }
        p = dp + csz;
    }
    return extract ? ext : cnt;
}

static void pk_hdr(unsigned char *p, unsigned int sig, int len, int m, unsigned int crc, int csz, int osz, int nl, int off) {
    int i, d = (len == 46) ? 2 : 0;
    for (i = 0; i < len; i++) p[i] = 0;
    wr32(p, sig);
    if (len == 22) { wr16(p + 8, m); wr16(p + 10, m); wr32(p + 12, csz); wr32(p + 16, off); return; }
    wr16(p + 4, 20); if (d) { wr16(p + 6, 20); wr32(p + 42, off); }
    wr16(p + 8 + d, m); wr32(p + 14 + d, crc); wr32(p + 18 + d, csz); wr32(p + 22 + d, osz); wr16(p + 26 + d, nl);
}

static void do_zip(void) {
    int i, any = 0, outp = 0, nf = 0, cd_off, k;
    char zn[13];
    if (view_m) { scan_u(); return; }
    for (i = 0; i < cnt; i++) if (fmrk[i]) any++;
    if (!any && cnt) fmrk[sel] = 1;
    for (i = 0; i < cnt && nf < 4; i++) {
        int sl, cl, nl = 0, meth, avail;
        unsigned int crc;
        if (!fmrk[i]) continue;
        while (nm(i)[nl]) nl++;
        avail = DST_MAX - outp - 30 - nl - ((nf + 1) * 58 + 22);
        if (avail <= 0) break;
        sl = file_io_u(0, nm(i), src, SRC_MAX);
        crc = crc32_buf(src, sl);
        cl = deflate_fixed(src, sl, dst + outp + 30 + nl, avail);
        if (cl >= 0 && cl < sl) meth = 8;
        else { if (sl > avail) break; meth = 0; cl = sl; for (k = 0; k < sl; k++) dst[outp + 30 + nl + k] = src[k]; }
        f_off[nf] = (unsigned short)outp; f_comp[nf] = (unsigned short)cl; f_orig[nf] = (unsigned short)sl;
        f_meth[nf] = (unsigned char)meth; f_crc[nf] = crc; f_idx[nf] = (unsigned char)i;
        pk_hdr(dst + outp, 0x04034B50u, 30, meth, crc, cl, sl, nl, 0);
        for (k = 0; k < nl; k++) dst[outp + 30 + k] = (unsigned char)nm(i)[k];
        outp += 30 + nl + cl; nf++;
    }
    if (!nf) { scpy(st, "Nothing to zip", 23); return; }
    cd_off = outp;
    for (i = 0; i < nf; i++) {
        const char *fnm = nm(f_idx[i]); int nl = 0; while (fnm[nl]) nl++;
        pk_hdr(dst + outp, 0x02014B50u, 46, f_meth[i], f_crc[i], f_comp[i], f_orig[i], nl, f_off[i]);
        outp += 46;
        for (k = 0; k < nl; k++) dst[outp++] = (unsigned char)fnm[k];
    }
    pk_hdr(dst + outp, 0x06054B50u, 22, nf, 0, outp - cd_off, 0, 0, cd_off); outp += 22;
    if (nf == 1) { const char *s = nm(f_idx[0]); for (k = 0; s[k] && s[k] != '.' && k < 8; k++) zn[k] = s[k]; scpy(zn + k, ".ZIP", 5); }
    else scpy(zn, "PACK.ZIP", 9);
    file_io_u(1, zn, dst, outp); scan_u();
    st[0] = 0; scat(st, zn); scat(st, " "); scati(st, outp); scat(st, "B"); notify(st);
}

void main(void) {
    scpy(st, "160MHz PKZIP + Inspector", 24);
    scan_u();
    for (;;) {
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], r;
        char szb[10];
        if (k) {
            if (k == UOS_KEY_UP && sel) sel--;
            else if (k == UOS_KEY_DOWN && sel + 1 < cnt) sel++;
            else if (k == ' ' && cnt && !view_m) fmrk[sel] ^= 1;
            else if (k == 13) do_zip();
            else if (k == 27 && view_m) scan_u();
        }
        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (my >= 17 && my < 29 && mx >= 6) {
                int bi = (mx - 6) / 35;
                if (bi == 0) do_zip();
                else if (bi == 1 && cnt) {
                    if (view_m) scan_u();
                    else { int e = pk_walk(1); scan_u(); st[0]=0; if (e) { scat(st,"Unzipped ");scati(st,e);notify(st); } else scat(st,"Not a .ZIP"); }
                } else if (bi == 2) {
                    if (view_m) scan_u();
                    else if (cnt) { if (pk_walk(0)) { view_m = 1; scpy(st, "ZIP Inspect (*=DEFL)", 23); } else { scan_u(); scpy(st, "Not a .ZIP", 23); } }
                } else if (bi == 3 && cnt && !view_m) fmrk[sel] ^= 1;
                else if (bi >= 4) host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "FILES", 6));
            } else if (my >= 32 && my < 96) {
                int vi = scr + (my - 34) / 10;
                if (vi >= 0 && vi < cnt) { if (vi == sel && !view_m) fmrk[sel] ^= 1; else sel = (unsigned char)vi; }
            }
        }
        if (scr > sel) scr = sel;
        if (sel >= scr + 6) scr = (unsigned char)(sel - 5);
        dw_begin();
        dw_rect(6, 17, 174, 13, 3);
        {
            static const char * const tb[5] = { "Zip", "Unzp", "View", "Mrk", "H:Fl" };
            int bi;
            for (bi = 0; bi < 5; bi++)
                dw_btn(6 + bi * 35, 17, 34, 12, (bi == 2 && view_m) ? "Bak" : tb[bi], bi == 0 || (bi == 2 && view_m));
        }
        dw_bevel(6, 32, 174, 66, 1, 0);
        for (r = 0; r < 6 && scr + r < cnt; r++) {
            int vi = scr + r, ry = 34 + r * 10, is_s = (vi == sel);
            if (is_s) dw_rect(8, ry - 1, 170, 10, 3);
            dw_text(10, ry, fmrk[vi] ? "*" : " ", is_s ? 1 : 3);
            dw_text(18, ry, nm(vi), is_s ? 1 : 0);
            fmt_int(szb, (int)fsz[vi]); dw_text(122, ry, szb, is_s ? 1 : 0);
        }
        dw_text(8, 102, st, 3);
        dw_text(8, 112, "U:/ ESP8266 PKZIP+DEFL", 0);
        dl_flush();
        input.status = APP_ST_DIRTY;
        __yield();
    }
}
