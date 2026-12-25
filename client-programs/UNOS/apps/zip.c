/*
 * UNOS Coprocessor Zip/Unzip Utility (ZIP.UAP, kind=5, compiled w/ vmcc)
 * Runs real IEEE CRC-32 + RFC-1951 Fixed-Huffman LZ77 DEFLATE (method=8) &
 * Store (method=0) PKZIP (.ZIP) encoding & decoding directly on the 80 MHz
 * ESP8266 Coprocessor VM! Standard PKZIP archives readable by Linux/Win/Mac!
 */
#include "unos_app.h"

#define MAX_F 12
#define SRC_MAX 320
#define DST_MAX 480

static char fn[MAX_F * 13];
static unsigned char fmrk[MAX_F], src[SRC_MAX], dst[DST_MAX];
static unsigned short fsz[MAX_F];
static char st[26];
static unsigned char cnt, sel, scr;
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
static void scat(char *d, const char *s) { int i = 0, j = 0; while (d[i]) i++; while (s[j] && i < 24) d[i++] = s[j++]; d[i] = 0; }
static void scati(char *d, int v) { char nb[10]; fmt_int(nb, v); scat(d, nb); }

static void wr16(unsigned char *p, unsigned int v) { p[0] = (unsigned char)(v & 255); p[1] = (unsigned char)((v >> 8) & 255); }
static void wr32(unsigned char *p, unsigned int v) { wr16(p, v); wr16(p + 2, v >> 16); }
static int rd16(const unsigned char *p) { return (int)p[0] | ((int)p[1] << 8); }

/* Standard IEEE 802.3 CRC-32 (bitwise, 0 B lookup table, fast on 80 MHz ESP8266) */
static unsigned int crc32_buf(const unsigned char *b, int n) {
    unsigned int c = 0xFFFFFFFFu;
    int i, k;
    for (i = 0; i < n; i++) {
        c ^= (unsigned int)b[i];
        for (k = 0; k < 8; k++) c = (c & 1u) ? ((c >> 1) ^ 0xEDB88320u) : (c >> 1);
    }
    return c ^ 0xFFFFFFFFu;
}

static int rev_bits(int v, int n) {
    int r = 0, i;
    for (i = 0; i < n; i++) { r = (r << 1) | (v & 1); v >>= 1; }
    return r;
}

static void put_bits(unsigned char *out, int *op, int val, int nb) {
    bb_buf = (unsigned short)(bb_buf | ((val & ((1 << nb) - 1)) << bb_cnt));
    bb_cnt = (unsigned short)(bb_cnt + nb);
    while (bb_cnt >= 8) {
        if (*op < bb_cap) out[(*op)++] = (unsigned char)(bb_buf & 255);
        else bb_ovf = 1;
        bb_buf >>= 8; bb_cnt -= 8;
    }
}

static void emit_lit(unsigned char *out, int *op, int sym) {
    if (sym < 144) put_bits(out, op, rev_bits(0x30 + sym, 8), 8);
    else if (sym < 256) put_bits(out, op, rev_bits(0x190 + (sym - 144), 9), 9);
    else put_bits(out, op, rev_bits(sym - 256, 7), 7);
}

/* RFC-1951 Fixed-Huffman LZ77 DEFLATE encoder (lengths 3..10, distances 1..128) */
static int deflate_fixed(const unsigned char *in, int n, unsigned char *out, int cap) {
    int op = 0, i = 0, j, k;
    bb_buf = 0; bb_cnt = 0; bb_cap = (short)cap; bb_ovf = 0;
    put_bits(out, &op, 3, 3); /* BFINAL=1, BTYPE=01 (fixed Huffman) */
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
            emit_lit(out, &op, 254 + bl); /* 257..264 = len 3..10 */
            for (k = 13; k >= 0; k--) if (bd >= (int)z_db[k]) { dc = k; break; }
            put_bits(out, &op, rev_bits(dc, 5), 5);
            if (z_de[dc]) put_bits(out, &op, bd - (int)z_db[dc], (int)z_de[dc]);
            i += bl;
        } else {
            emit_lit(out, &op, (int)in[i++]);
        }
    }
    emit_lit(out, &op, 256); /* End of block */
    if (bb_cnt) put_bits(out, &op, 0, 8 - bb_cnt);
    return bb_ovf ? -1 : op;
}

static int get_bits(const unsigned char *in, int in_len, int nb) {
    int v = 0, i;
    for (i = 0; i < nb; i++) {
        int by = bit_pos >> 3, bi = bit_pos & 7;
        if (by < in_len && (in[by] & (1 << bi))) v |= (1 << i);
        bit_pos++;
    }
    return v;
}

/* RFC-1951 Fixed-Huffman + Uncompressed Inflate decoder */
static int inflate_buf(const unsigned char *in, int in_len, unsigned char *out, int cap) {
    int op = 0, bfinal = 0;
    bit_pos = 0;
    while (!bfinal && (bit_pos >> 3) < in_len) {
        int btype;
        bfinal = get_bits(in, in_len, 1);
        btype = get_bits(in, in_len, 2);
        if (btype == 0) {
            int len, i;
            if (bit_pos & 7) bit_pos += (8 - (bit_pos & 7));
            len = get_bits(in, in_len, 16);
            get_bits(in, in_len, 16);
            for (i = 0; i < len && op < cap; i++) out[op++] = (unsigned char)get_bits(in, in_len, 8);
        } else if (btype == 1) {
            for (;;) {
                int code = 0, sym = -1, b;
                for (b = 1; b <= 9; b++) {
                    code = (code << 1) | get_bits(in, in_len, 1);
                    if (b == 7 && code <= 23) { sym = 256 + code; break; }
                    if (b == 8 && code >= 0x30 && code <= 0xBF) { sym = code - 0x30; break; }
                    if (b == 8 && code >= 0xC0 && code <= 0xC7) { sym = 280 + (code - 0xC0); break; }
                    if (b == 9 && code >= 0x190 && code <= 0x1FF) { sym = 144 + (code - 0x190); break; }
                }
                if (sym < 0 || sym == 256) break;
                if (sym < 256) { if (op < cap) out[op++] = (unsigned char)sym; }
                else {
                    int li = sym - 257, mlen, dc, dist, k;
                    if (li < 0 || li > 28) break;
                    mlen = ((li == 28) ? 258 : (int)z_lb[li]) + (z_le[li] ? get_bits(in, in_len, (int)z_le[li]) : 0);
                    dc = rev_bits(get_bits(in, in_len, 5), 5);
                    if (dc > 17) break;
                    dist = (int)z_db[dc] + (z_de[dc] ? get_bits(in, in_len, (int)z_de[dc]) : 0);
                    for (k = 0; k < mlen && op < cap; k++) out[op] = (op >= dist) ? out[op - dist] : 0, op++;
                }
            }
        } else return -1;
    }
    return op;
}

static int read_u_file(const char *name, unsigned char *buf, int cap) {
    int n, off, k;
    n = host_io(MBOX_FILE_READ, 0, 0, scpy((char *)input.buf, name, 12));
    if (n > cap) n = cap;
    for (off = 0; off < n; off += 48) {
        int c = (n - off > 48) ? 48 : (n - off);
        host_io(MBOX_FILE_READ, c, off, 0);
        for (k = 0; k < c; k++) buf[off + k] = input.buf[k];
    }
    return n;
}

static void write_u_file(const char *name, const unsigned char *buf, int n) {
    int off, k;
    for (off = 0; off < n; off += 48) {
        int c = (n - off > 48) ? 48 : (n - off);
        for (k = 0; k < c; k++) input.buf[k] = buf[off + k];
        host_io(MBOX_FILE_WRITE, c, off, c);
    }
    host_io(MBOX_FILE_WRITE, 0, n, scpy((char *)input.buf, name, 12));
}

static void scan_u(void) {
    int i; cnt = 0; sel = 0; scr = 0;
    for (i = 0; i < 48 && cnt < MAX_F; i++) {
        host_io(MBOX_SD_LIST, 5, 256 + i * 32, 0);
        if (!input.buf[0] || !input.buf[13]) continue; /* skip empty & folders */
        scpy(nm(cnt), (const char *)input.buf, 12);
        fsz[cnt] = (unsigned short)rd16(input.buf + 18);
        fmrk[cnt] = 0; cnt++;
    }
}

static void do_zip(void) {
    int i, any = 0, outp = 0, n_files = 0, cd_off;
    char zname[13];

    for (i = 0; i < cnt; i++) if (fmrk[i]) any++;
    if (!any && cnt) fmrk[sel] = 1;

    for (i = 0; i < cnt && n_files < 4; i++) {
        int sl, cl, nl, meth, avail, k;
        unsigned int crc;
        if (!fmrk[i]) continue;
        nl = 0; while (nm(i)[nl]) nl++;
        avail = DST_MAX - outp - 30 - nl - ((n_files + 1) * 58 + 22);
        if (avail <= 0) break;
        sl = read_u_file(nm(i), src, SRC_MAX);
        crc = crc32_buf(src, sl);
        /* Compress directly into dst[outp + 30 + nl..] (zero stack temp buffer!) */
        cl = deflate_fixed(src, sl, dst + outp + 30 + nl, avail);
        if (cl >= 0 && cl < sl) {
            meth = 8;
        } else {
            if (sl > avail) break;
            meth = 0; cl = sl;
            for (k = 0; k < sl; k++) dst[outp + 30 + nl + k] = src[k];
        }
        f_off[n_files] = outp; f_comp[n_files] = cl; f_orig[n_files] = sl;
        f_meth[n_files] = meth; f_crc[n_files] = crc; f_idx[n_files] = i;
        /* PK\x03\x04 Local File Header */
        wr32(dst + outp, 0x04034B50u); wr16(dst + outp + 4, 20); wr16(dst + outp + 6, 0);
        wr16(dst + outp + 8, meth); wr32(dst + outp + 10, 0);
        wr32(dst + outp + 14, crc); wr32(dst + outp + 18, cl); wr32(dst + outp + 22, sl);
        wr16(dst + outp + 26, nl); wr16(dst + outp + 28, 0);
        for (k = 0; k < nl; k++) dst[outp + 30 + k] = (unsigned char)nm(i)[k];
        outp += 30 + nl + cl;
        n_files++;
    }
    if (!n_files) { scpy(st, "Nothing to zip", 24); return; }
    cd_off = outp;
    for (i = 0; i < n_files; i++) {
        const char *fnm = nm(f_idx[i]);
        int nl = 0, k; while (fnm[nl]) nl++;
        wr32(dst + outp, 0x02014B50u); wr16(dst + outp + 4, 20); wr16(dst + outp + 6, 20);
        wr16(dst + outp + 8, 0); wr16(dst + outp + 10, f_meth[i]); wr32(dst + outp + 12, 0);
        wr32(dst + outp + 16, f_crc[i]); wr32(dst + outp + 20, f_comp[i]); wr32(dst + outp + 24, f_orig[i]);
        wr16(dst + outp + 28, nl); wr16(dst + outp + 30, 0); wr16(dst + outp + 32, 0);
        wr16(dst + outp + 34, 0); wr16(dst + outp + 36, 0); wr32(dst + outp + 38, 0);
        wr32(dst + outp + 42, f_off[i]); outp += 46;
        for (k = 0; k < nl; k++) dst[outp++] = (unsigned char)fnm[k];
    }
    /* PK\x05\x06 EOCD */
    wr32(dst + outp, 0x06054B50u); wr16(dst + outp + 4, 0); wr16(dst + outp + 6, 0);
    wr16(dst + outp + 8, n_files); wr16(dst + outp + 10, n_files);
    wr32(dst + outp + 12, outp - cd_off); wr32(dst + outp + 16, cd_off); wr16(dst + outp + 20, 0);
    outp += 22;

    if (n_files == 1) {
        int k = 0; const char *s = nm(f_idx[0]);
        while (s[k] && s[k] != '.' && k < 8) { zname[k] = s[k]; k++; }
        scpy(zname + k, ".ZIP", 5);
    } else scpy(zname, "PACK.ZIP", 9);

    write_u_file(zname, dst, outp);
    scan_u();
    st[0] = 0; scat(st, zname); scat(st, " "); scati(st, outp); scat(st, "B OK");
}

static void do_unzip(void) {
    int n, p = 0, ext = 0;
    if (!cnt) return;
    n = read_u_file(nm(sel), dst, DST_MAX);
    while (p + 30 <= n && dst[p] == 'P' && dst[p + 1] == 'K' && dst[p + 2] == 3 && dst[p + 3] == 4) {
        int meth = rd16(dst + p + 8), csz = rd16(dst + p + 18), nl = rd16(dst + p + 26), xl = rd16(dst + p + 28);
        char onm[13]; int k, dp = p + 30 + nl + xl, ulen = 0;
        for (k = 0; k < nl && k < 12; k++) onm[k] = (char)dst[p + 30 + k];
        onm[k] = 0;
        if (dp + csz > n) break;
        if (meth == 0) {
            ulen = (csz > SRC_MAX) ? SRC_MAX : csz;
            for (k = 0; k < ulen; k++) src[k] = dst[dp + k];
        } else if (meth == 8) {
            ulen = inflate_buf(dst + dp, csz, src, SRC_MAX);
        }
        if (ulen >= 0 && onm[0]) { write_u_file(onm, src, ulen); ext++; }
        p = dp + csz;
    }
    scan_u();
    st[0] = 0;
    if (ext) { scat(st, "Unzipped "); scati(st, ext); scat(st, " file(s)!"); }
    else scat(st, "Not a valid .ZIP");
}

void main(void) {
    scpy(st, "80MHz ESP8266 PKZIP/DEFL", 25);
    scan_u();

    for (;;) {
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], r;
        char szb[10];

        if (k) {
            if (k == UOS_KEY_UP && sel) sel--;
            else if (k == UOS_KEY_DOWN && sel + 1 < cnt) sel++;
            else if (k == ' ' && cnt) fmrk[sel] ^= 1;
            else if (k == 13) do_zip();
        }
        if ((input.flags & 4) && (input.ctl[2] & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 42) do_zip();
                else if (mx < 88) do_unzip();
                else if (mx < 126 && cnt) fmrk[sel] ^= 1;
                else if (mx < 178) host_io(MBOX_LAUNCH_UAP, 0, 0, scpy((char *)input.buf, "FILES", 6));
            } else if (my >= 32 && my < 96) {
                int vi = scr + (my - 34) / 10;
                if (vi >= 0 && vi < cnt) { if (vi == sel) fmrk[sel] ^= 1; else sel = (unsigned char)vi; }
            }
        }

        if (scr > sel) scr = sel;
        if (sel >= scr + 6) scr = (unsigned char)(sel - 5);
        dw_begin();
        dw_rect(6, 17, 174, 13, 3);
        dw_btn(6,   17, 36, 12, "Zip",  1);
        dw_btn(44,  17, 44, 12, "Unzp", 0);
        dw_btn(90,  17, 36, 12, "Mrk*", 0);
        dw_btn(128, 17, 50, 12, "Files", 0);

        dw_bevel(6, 32, 174, 66, 1, 0);
        for (r = 0; r < 6 && scr + r < cnt; r++) {
            int vi = scr + r, ry = 34 + r * 10, is_s = (vi == sel);
            if (is_s) dw_rect(8, ry - 1, 170, 10, 3);
            dw_text(10, ry, fmrk[vi] ? "*" : " ", is_s ? 1 : 3);
            dw_text(18, ry, nm(vi), is_s ? 1 : 0);
            fmt_int(szb, (int)fsz[vi]); dw_text(122, ry, szb, is_s ? 1 : 0);
        }
        dw_text(8, 102, st, 3);
        dw_text(8, 112, "U:/ PKZIP+DEFLATE Coproc", 0);
        dl_flush();
        input.status = APP_ST_DIRTY;
        __yield();
    }
}
