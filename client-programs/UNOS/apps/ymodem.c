/*
 * UNOS Embedded 80-Column YMODEM Batch & ZMODEM Auto-RX App (YMODEM.UAP, kind=4)
 *
 * - YMODEM Batch: Block 0 filename + exact byte size, 128B CRC-16/CCITT blocks,
 *   'C' handshake, EOT + empty Block 0 end-of-batch -> saves to U:/
 * - ZMODEM Auto-RX: Real ZPAD/ZDLE/ZHEX framing (ZRQINIT/ZRINIT/ZFILE/ZRPOS/
 *   ZDATA/ZEOF/ZFIN + ZDLE escaping + CRC-16/CCITT incl. ZCRCG/ZCRCE/ZCRCW) -> U:/
 */
#include "vmcc.h"

#define T80_ACTIVE  0x80
#define T80_OPEN    0x01
#define T80_CLEAR   0x04
#define T80_MORE    0x08
#define T80_WRITE   0x10
#define T80_IO      0x03

#define IO_NET_OPEN  1
#define IO_NET_SEND  2
#define IO_NET_RECV  3
#define IO_NET_CLOSE 4
#define IO_FILE_WR   6

#define SOH  0x01
#define EOT  0x04
#define ACK  0x06
#define NAK  0x15
#define ZDLE 0x18

struct UnosTerm80 {
    short win_x;
    short win_y;
    unsigned char key;
    unsigned char pad;
    unsigned char flags;
    unsigned char status;
    unsigned char y0;
    unsigned char y1;
    unsigned char bg;
    unsigned char fg;
    unsigned char cur_row;
    unsigned char cur_col;
    unsigned char row_idx;
    unsigned char text_len;
    char text[80];
};

struct UnosTerm80 input;

static char batch_name[14];
static unsigned char batch_nlen;
static unsigned char state;  /* 0=idle, 1=wait_hdr, 2=rx_data, 3=wait_end, 4=done */
static unsigned char proto;  /* 0=YMODEM, 1=ZMODEM */
static unsigned char pkt[133];
static unsigned char pkt_pos;
static unsigned char blk_num;
static unsigned short file_size;
static unsigned short rx_bytes;

/* ZMODEM parser state */
static unsigned char zst;    /* 0=scan, 1=zdle, 2=hex, 4=sub, 5=sub_zdle, 6=crc0, 7=crc1 */
static unsigned char zcnt;
static unsigned char zhdr[7];
static unsigned char ztype;
static unsigned char zend;
static unsigned char zesc;
static unsigned short zcrc_got;

static void emit_row(int r, int len, int extra) {
    input.row_idx = (unsigned char)r;
    input.text_len = (unsigned char)len;
    input.status = (unsigned char)(T80_ACTIVE | T80_WRITE | extra);
    __yield();
}

static void emit_str(int r, const char *s, int extra) {
    int i = 0;
    while (s[i] && i < 80) { input.text[i] = s[i]; i = i + 1; }
    emit_row(r, i, extra);
}

static void emit_bar(int r, char c, int extra) {
    int i = 0;
    while (i < 80) { input.text[i] = c; i = i + 1; }
    emit_row(r, 80, extra);
}

static int put_dec(int pos, int val) {
    char tmp[8];
    int n = 0;
    if (val == 0) { input.text[pos] = '0'; return pos + 1; }
    while (val > 0 && n < 7) {
        tmp[n] = (char)('0' + (val % 10));
        val = val / 10;
        n = n + 1;
    }
    while (n > 0) { n = n - 1; input.text[pos] = tmp[n]; pos = pos + 1; }
    return pos;
}

static void draw_status(const char *msg, int extra) {
    const char *p = proto ? "  ZMODEM File: " : "  YMODEM File: ";
    int i = 0;
    int j = 0;
    while (p[i]) { input.text[i] = p[i]; i = i + 1; }
    while (j < (int)batch_nlen && i < 32) { input.text[i] = batch_name[j]; i = i + 1; j = j + 1; }
    input.text[i] = ' '; i = i + 1; input.text[i] = '('; i = i + 1;
    i = put_dec(i, (int)rx_bytes);
    input.text[i] = '/'; i = i + 1;
    i = put_dec(i, (int)file_size);
    input.text[i] = 'B'; i = i + 1; input.text[i] = ')'; i = i + 1;
    emit_row(8, i, T80_MORE);

    i = 0; j = 0;
    input.text[0] = ' '; input.text[1] = ' ';
    while (msg[j] && i < 60) { input.text[i + 2] = msg[j]; i = i + 1; j = j + 1; }
    emit_row(10, i + 2, T80_MORE);

    input.text[0] = ' '; input.text[1] = ' '; input.text[2] = '[';
    j = (file_size > 0) ? (int)(((int)rx_bytes * 50) / (int)file_size) : 0;
    if (j > 50) j = 50;
    i = 0;
    while (i < 50) { input.text[3 + i] = (i < j) ? '#' : '.'; i = i + 1; }
    input.text[53] = ']';
    emit_row(12, 54, extra);
}

static void io_call(int cmd, int n, int foff, int more) {
    input.y0 = (unsigned char)cmd;
    input.y1 = (unsigned char)n;
    input.bg = (unsigned char)(foff & 0xFF);
    input.fg = (unsigned char)((foff >> 8) & 0xFF);
    if (n > 0) input.text_len = (unsigned char)n;
    input.status = (unsigned char)(T80_ACTIVE | T80_IO | more);
    __yield();
}

static void net_send_byte(unsigned char b, int more) {
    input.text[0] = (char)b;
    io_call(IO_NET_SEND, 1, 0, more);
}

static unsigned short crc16_upd(unsigned short crc, unsigned char b) {
    int bit = 0;
    crc = (unsigned short)(crc ^ ((unsigned short)b << 8));
    while (bit < 8) {
        if (crc & 0x8000) crc = (unsigned short)((crc << 1) ^ 0x1021);
        else crc = (unsigned short)(crc << 1);
        bit = bit + 1;
    }
    return crc;
}

static unsigned short crc16_buf(const unsigned char *d, int len) {
    unsigned short crc = 0;
    int i = 0;
    while (i < len) { crc = crc16_upd(crc, d[i]); i = i + 1; }
    return crc;
}

static void write_buf_to_spi(int src_off, int take) {
    int off = 0;
    if (file_size > 0 && (int)rx_bytes + take > (int)file_size) {
        take = (int)file_size - (int)rx_bytes;
    }
    if (take <= 0) return;
    while (off < take) {
        int ch = (take - off > 44) ? 44 : (take - off);
        int i = 0;
        while (i < ch) { input.text[i] = (char)pkt[src_off + off + i]; i = i + 1; }
        io_call(IO_FILE_WR, ch, (int)rx_bytes + off, T80_MORE);
        off = off + ch;
    }
    rx_bytes = (unsigned short)(rx_bytes + take);
}

static void parse_meta(int src_off) {
    int k = 0;
    int sz = 0;
    batch_nlen = 0;
    while (pkt[src_off + k] != 0 && batch_nlen < 12) {
        batch_name[batch_nlen] = (char)pkt[src_off + k];
        batch_nlen = (unsigned char)(batch_nlen + 1);
        k = k + 1;
    }
    while (pkt[src_off + k] != 0 && k < 64) k = k + 1;
    k = k + 1;
    while (pkt[src_off + k] >= '0' && pkt[src_off + k] <= '9') {
        sz = sz * 10 + (int)(pkt[src_off + k] - '0');
        k = k + 1;
    }
    file_size = (unsigned short)sz;
    rx_bytes = 0;
}

static void commit_file(void) {
    int k = 0;
    while (k < (int)batch_nlen) { input.text[k] = batch_name[k]; k = k + 1; }
    input.text_len = batch_nlen;
    io_call(IO_FILE_WR, 0, (int)rx_bytes, T80_MORE);
}

/* ---- ZMODEM ZHEX Header Transmitter & Hex Nibble Helper ---- */
static char hex_ch(int v) {
    v = v & 15;
    return (v < 10) ? (char)('0' + v) : (char)('a' + (v - 10));
}

static int hex_val(unsigned char c) {
    if (c >= '0' && c <= '9') return (int)(c - '0');
    if (c >= 'a' && c <= 'f') return (int)(c - 'a' + 10);
    if (c >= 'A' && c <= 'F') return (int)(c - 'A' + 10);
    return -1;
}

static void send_zhex(int type, int pos, int more) {
    unsigned char h[7];
    unsigned short crc;
    int i = 0;
    h[0] = (unsigned char)type;
    h[1] = (unsigned char)(pos & 0xFF);
    h[2] = (unsigned char)((pos >> 8) & 0xFF);
    h[3] = 0;
    h[4] = (type == 1) ? 0x03 : 0; /* ZRINIT: CANFDX | CANOVIO (16-bit CRC) */
    crc = crc16_buf(h, 5);
    h[5] = (unsigned char)((crc >> 8) & 0xFF);
    h[6] = (unsigned char)(crc & 0xFF);
    input.text[0] = '*'; input.text[1] = '*'; input.text[2] = (char)ZDLE; input.text[3] = 'B';
    while (i < 7) {
        input.text[4 + i * 2] = hex_ch((int)(h[i] >> 4));
        input.text[5 + i * 2] = hex_ch((int)(h[i] & 15));
        i = i + 1;
    }
    input.text[18] = 13; input.text[19] = 10;
    io_call(IO_NET_SEND, 20, 0, more);
}

static void start_session(int is_zmodem) {
    const char *p = is_zmodem ? "zmodem:rx" : "ymodem:rx";
    int i = 0;
    proto = (unsigned char)is_zmodem;
    state = 1;
    pkt_pos = 0;
    blk_num = 1;
    rx_bytes = 0;
    file_size = 0;
    zst = 0;
    zesc = 0;
    draw_status(is_zmodem ? "ZMODEM ZRINIT -> waiting ZFILE..." : "Sent 'C' - waiting Block 0...", T80_MORE);
    while (p[i]) { input.text[i] = p[i]; i = i + 1; }
    io_call(IO_NET_OPEN, i, 0, T80_MORE);
    if (is_zmodem) send_zhex(1, 0, 0);
    else net_send_byte('C', 0);
}

static void handle_zmodem_hdr(void) {
    unsigned short want = (unsigned short)(((unsigned short)zhdr[5] << 8) | zhdr[6]);
    unsigned short got = crc16_buf(zhdr, 5);
    if (want != got) return;
    ztype = zhdr[0];
    if (ztype == 0) {
        send_zhex(1, 0, T80_MORE); /* ZRQINIT -> ZRINIT */
    } else if (ztype == 4 || ztype == 10) {
        zst = 3; pkt_pos = 0; zesc = 0; /* ZFILE/ZDATA -> skip ZHEX CRLF then subpacket */
    } else if (ztype == 11) {
        commit_file(); /* ZEOF */
        state = 3;
        send_zhex(1, 0, T80_MORE);
        draw_status("ZEOF saved U:/ -> ZRINIT...", T80_MORE);
    } else if (ztype == 8) {
        send_zhex(8, 0, T80_MORE); /* ZFIN -> ZFIN + OO */
        input.text[0] = 'O'; input.text[1] = 'O';
        io_call(IO_NET_SEND, 2, 0, T80_MORE);
        io_call(IO_NET_CLOSE, 0, 0, T80_MORE);
        state = 4;
        draw_status("ZMODEM COMPLETE (Saved U:/)!", 0);
    }
}

static void handle_zmodem_sub(void) {
    unsigned short calc = crc16_upd(crc16_buf(pkt, (int)pkt_pos), zend);
    if (calc != zcrc_got) {
        zst = 0;
        send_zhex(9, (int)rx_bytes, T80_MORE); /* ZRPOS retry */
        draw_status("ZMODEM CRC16 retry...", T80_MORE);
        return;
    }
    if (ztype == 4) {
        parse_meta(0);
        state = 2;
        zst = 0;
        send_zhex(9, 0, T80_MORE); /* ZRPOS(0) */
        draw_status("ZFILE OK -> ZDATA...", T80_MORE);
    } else {
        write_buf_to_spi(0, (int)pkt_pos);
        if (zend == 'i') { zst = 4; pkt_pos = 0; }      /* ZCRCG: stream next */
        else if (zend == 'j') { send_zhex(3, (int)rx_bytes, T80_MORE); zst = 4; pkt_pos = 0; }
        else if (zend == 'k') { send_zhex(3, (int)rx_bytes, T80_MORE); zst = 0; }
        else { zst = 0; }                                /* ZCRCE: end of frame */
        draw_status("ZDATA CRC16 OK", T80_MORE);
    }
}

static void handle_zmodem_bytes(int n) {
    char rb[32];
    int i = 0;
    while (i < n && i < 32) { rb[i] = input.text[i]; i = i + 1; }
    i = 0;
    while (i < n && i < 32) {
        unsigned char b = (unsigned char)rb[i];
        i = i + 1;
        if (zst == 0) {
            if (b == ZDLE) zst = 1;
        } else if (zst == 1) {
            if (b == 'B') { zst = 2; zcnt = 0; }
            else if (b != ZDLE) zst = 0;
        } else if (zst == 2) {
            int hv = hex_val(b);
            if (hv < 0) { zst = 0; continue; }
            if ((zcnt & 1) == 0) zhdr[zcnt >> 1] = (unsigned char)(hv << 4);
            else zhdr[zcnt >> 1] = (unsigned char)(zhdr[zcnt >> 1] | hv);
            zcnt = (unsigned char)(zcnt + 1);
            if (zcnt >= 14) {
                zst = 0;
                handle_zmodem_hdr();
                if (state == 4) return;
            }
        } else if (zst == 3) {
            if (b == 13 || b == 10 || b == 17) continue;
            if (b == ZDLE) { zst = 5; continue; }
            pkt[0] = b; pkt_pos = 1; zst = 4;
        } else if (zst == 4) {
            if (b == ZDLE) { zst = 5; continue; }
            if (pkt_pos < 130) { pkt[pkt_pos] = b; pkt_pos = (unsigned char)(pkt_pos + 1); }
        } else if (zst == 5) {
            if (b == 'h' || b == 'i' || b == 'j' || b == 'k') {
                zend = b; zst = 6; zesc = 0;
            } else {
                if (pkt_pos < 130) { pkt[pkt_pos] = (unsigned char)(b ^ 0x40); pkt_pos = (unsigned char)(pkt_pos + 1); }
                zst = 4;
            }
        } else if (zst == 6 || zst == 7) {
            if (!zesc && b == ZDLE) { zesc = 1; continue; }
            if (zesc) { b = (unsigned char)(b ^ 0x40); zesc = 0; }
            if (zst == 6) { zcrc_got = (unsigned short)((unsigned short)b << 8); zst = 7; }
            else {
                zcrc_got = (unsigned short)(zcrc_got | b);
                handle_zmodem_sub();
            }
        }
    }
    input.status = 0;
    __yield();
}

static void handle_ymodem_bytes(int n) {
    char rb[32];
    int i = 0;
    while (i < n && i < 32) { rb[i] = input.text[i]; i = i + 1; }
    i = 0;
    while (i < n && i < 32) {
        unsigned char b = (unsigned char)rb[i];
        i = i + 1;
        if (state == 2 && pkt_pos == 0 && b == EOT) {
            net_send_byte(ACK, T80_MORE);
            commit_file();
            state = 3;
            net_send_byte('C', T80_MORE);
            draw_status("Saved U:/ - next batch file...", 0);
            return;
        }
        if (pkt_pos == 0 && b != SOH) continue;
        pkt[pkt_pos] = b;
        pkt_pos = (unsigned char)(pkt_pos + 1);
        if (pkt_pos >= 133) {
            unsigned short want = (unsigned short)(((unsigned short)pkt[131] << 8) | pkt[132]);
            unsigned short got = crc16_buf(pkt + 3, 128);
            pkt_pos = 0;
            if (want != got) {
                net_send_byte(NAK, T80_MORE);
                draw_status("CRC16 mismatch -> NAK", T80_MORE);
                continue;
            }
            if ((state == 1 || state == 3) && pkt[1] == 0) {
                if (pkt[3] == 0) {
                    net_send_byte(ACK, T80_MORE);
                    io_call(IO_NET_CLOSE, 0, 0, T80_MORE);
                    state = 4;
                    draw_status("YMODEM BATCH COMPLETE (Saved U:/)!", 0);
                    return;
                }
                parse_meta(3);
                blk_num = 1;
                state = 2;
                net_send_byte(ACK, T80_MORE);
                net_send_byte('C', T80_MORE);
                draw_status("Block 0 OK -> receiving...", T80_MORE);
            } else if (state == 2 && pkt[1] == blk_num) {
                write_buf_to_spi(3, 128);
                blk_num = (unsigned char)(blk_num + 1);
                net_send_byte(ACK, T80_MORE);
                draw_status("Block CRC16 OK", T80_MORE);
            } else {
                net_send_byte(NAK, T80_MORE);
            }
        }
    }
    input.status = 0;
    __yield();
}

int main(void) {
    batch_nlen = 0;
    state = 0;
    proto = 0;
    file_size = 0;
    rx_bytes = 0;

    input.y0 = 16; input.y1 = 200;
    input.bg = 0x80; input.fg = 0xFF; /* Classic DOS Blue/White */
    input.cur_row = 0xFF; input.cur_col = 0xFF;
    emit_bar(0, '=', T80_OPEN | T80_CLEAR | T80_MORE);
    emit_str(1, "  UNOS YMODEM Batch & ZMODEM Auto-RX (CRC-16) - Embedded VM", T80_MORE);
    emit_bar(2, '=', T80_MORE);
    emit_str(4, "  [Y] / [Enter] / Left-Click  -> YMODEM Batch RX to U:/", T80_MORE);
    emit_str(5, "  [Z] / Right-Click (B)       -> ZMODEM Auto-RX  to U:/", T80_MORE);
    draw_status("Ready (Y=YMODEM, Z=ZMODEM)", 0);

    for (;;) {
        unsigned char k = input.key;
        unsigned char p = input.pad;
        if (state == 0 || state == 4) {
            if (k == 'z' || k == 'Z' || (p & 32)) {
                start_session(1);
            } else if (k == 'y' || k == 'Y' || k == 'r' || k == 'R' || k == 13 || k == 10 || (p & 16)) {
                start_session(0);
            } else {
                input.status = 0;
                __yield();
            }
        } else {
            io_call(IO_NET_RECV, 32, 0, T80_MORE);
            if (input.win_x > 0) {
                if (proto) handle_zmodem_bytes(input.win_x);
                else handle_ymodem_bytes(input.win_x);
            } else {
                input.status = 0;
                __yield();
            }
        }
    }
    return 0;
}
