/* UNOS Embedded CLI File Viewer (HEXVIEW.UAP, kind=5, compiled w/ vmcc)
 * Reads active CLI target filename from MBOX_DOC(0) / U:/ via MBOX_FILE_READ
 * and pushes formatted hex dump or text preview to Command Prompt via MBOX_CLI_PUSH! */
#include "unos_app.h"

static const char hx[16] = "0123456789ABCDEF";

static void push_str(const char *s, int n) {
    int i;
    if (n > 30) n = 30;
    for (i = 0; i < n; i++) input.buf[i] = (unsigned char)s[i];
    input.buf[n] = 0;
    host_io(MBOX_CLI_PUSH, 0, 0, n);
}

int main(void) {
    int flen, mode, off, i;
    /* ctl[0] on entry = mode (0=cat/head, 2=hex); buf has filename from host */
    mode = (int)input.ctl[0];
    /* Stage file from U:/ into host UNFS_DATA_SPI (MBOX_FILE_READ n=0) */
    flen = host_io(MBOX_FILE_READ, 0, 0, 12);
    if (flen <= 0) {
        push_str("Not found", 9);
        __halt();
    }
    if (mode == 2) {
        /* Hex dump (first 48 bytes, 6 bytes per row) */
        int lim = (flen > 48) ? 48 : flen;
        for (off = 0; off < lim; off += 6) {
            char row[28];
            int p = 0, ch = (lim - off > 6) ? 6 : (lim - off);
            host_io(MBOX_FILE_READ, ch, off, 0);
            row[p++] = hx[(off >> 4) & 15];
            row[p++] = hx[off & 15];
            row[p++] = ':';
            for (i = 0; i < ch; i++) {
                unsigned char b = input.buf[i];
                row[p++] = ' ';
                row[p++] = hx[(b >> 4) & 15];
                row[p++] = hx[b & 15];
            }
            push_str(row, p);
        }
    } else {
        /* Text preview (up to 6 lines x 26 chars) */
        int lim = (flen > 192) ? 192 : flen;
        char row[28];
        int p = 0, lines = 0;
        for (off = 0; off < lim && lines < 6; off += 32) {
            int ch = (lim - off > 32) ? 32 : (lim - off);
            host_io(MBOX_FILE_READ, ch, off, 0);
            for (i = 0; i < ch && lines < 6; i++) {
                unsigned char c = input.buf[i];
                if (c == '\n' || p >= 26) {
                    push_str(row, p); p = 0; lines++;
                    if (c == '\n') continue;
                }
                if (c >= 32 && c <= 126) row[p++] = (char)c;
            }
        }
        if (p > 0 && lines < 6) push_str(row, p);
    }
    __halt();
    return 0;
}
