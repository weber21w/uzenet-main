/*
 * UNOS Embedded 80-Column XMODEM-CRC16 Transfer App (XMODEM.UAP, kind=4)
 *
 * Real 128-byte XMODEM-CRC16 (CCITT 0x1021) protocol over UzeNet Stream 4 <-> U:/:
 *   - Receive (R): sends 'C', verifies SOH/blk/~blk/CRC16, ACKs, saves to U:/<file>
 *   - Send    (S): loads U:/<file>, waits for 'C'/NAK, sends 128B SOH+CRC16 + EOT
 *   - Live 80-column Amber CRT status dashboard + block progress bar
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
#define IO_FILE_READ 5
#define IO_FILE_WR   6

#define SOH 0x01
#define EOT 0x04
#define ACK 0x06
#define NAK 0x15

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

static char fname[14];
static unsigned char flen;
static unsigned char state;     /* 0=idle, 1=rx_wait, 2=done, 3=tx_wait, 4=tx_ack */
static unsigned char pkt[133];  /* SOH(1) + blk(1) + ~blk(1) + data(128) + crc(2) */
static unsigned char pkt_pos;
static unsigned char blk_num;
static unsigned short total_bytes;
static unsigned short tx_size;
static unsigned char retries;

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
    while (n > 0) {
        n = n - 1;
        input.text[pos] = tmp[n];
        pos = pos + 1;
    }
    return pos;
}

static void draw_progress(const char *msg, int extra) {
    int i = 2;
    int j = 0;
    input.text[0] = ' '; input.text[1] = ' ';
    while (msg[j] && i < 42) { input.text[i] = msg[j]; i = i + 1; j = j + 1; }
    input.text[i] = ' '; i = i + 1;
    input.text[i] = '#'; i = i + 1;
    i = put_dec(i, (int)blk_num);
    input.text[i] = ' '; i = i + 1;
    i = put_dec(i, (int)total_bytes);
    input.text[i] = 'B'; i = i + 1;
    emit_row(10, i, T80_MORE);

    input.text[0] = ' '; input.text[1] = ' '; input.text[2] = '[';
    j = (int)(total_bytes >> 6);
    if (j > 50) j = 50;
    i = 0;
    while (i < 50) {
        input.text[3 + i] = (i < j) ? '#' : '.';
        i = i + 1;
    }
    input.text[53] = ']';
    emit_row(12, 54, extra);
}

static void draw_fname(int extra) {
    const char *p = "  File (U:/): ";
    int i = 0;
    int j = 0;
    while (p[i]) { input.text[i] = p[i]; i = i + 1; }
    while (j < (int)flen && i < 40) { input.text[i] = fname[j]; i = i + 1; j = j + 1; }
    input.cur_row = 7;
    input.cur_col = (unsigned char)i;
    emit_row(7, i, extra);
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

static unsigned short crc16_ccitt(const unsigned char *d, int len) {
    unsigned short crc = 0;
    int i = 0;
    while (i < len) {
        int bit = 0;
        crc = (unsigned short)(crc ^ ((unsigned short)d[i] << 8));
        while (bit < 8) {
            if (crc & 0x8000) crc = (unsigned short)((crc << 1) ^ 0x1021);
            else crc = (unsigned short)(crc << 1);
            bit = bit + 1;
        }
        i = i + 1;
    }
    return crc;
}

static void open_xmodem(const char *pfx) {
    int i = 0;
    int j = 0;
    while (pfx[i]) { input.text[i] = pfx[i]; i = i + 1; }
    while (j < (int)flen && i < 28) { input.text[i] = fname[j]; i = i + 1; j = j + 1; }
    io_call(IO_NET_OPEN, i, 0, T80_MORE);
}

static void start_rx(void) {
    state = 1;
    pkt_pos = 0;
    blk_num = 1;
    total_bytes = 0;
    retries = 0;
    draw_progress("RX CRC-16 ('C')", T80_MORE);
    open_xmodem("xmodem:rx:");
    net_send_byte('C', 0);
}

static void write_pkt_to_spi(void) {
    int off = 0;
    while (off < 128) {
        int ch = (128 - off > 44) ? 44 : (128 - off);
        int i = 0;
        while (i < ch) { input.text[i] = (char)pkt[3 + off + i]; i = i + 1; }
        io_call(IO_FILE_WR, ch, (int)total_bytes + off, T80_MORE);
        off = off + ch;
    }
    total_bytes = (unsigned short)(total_bytes + 128);
}

static void send_cur_blk(void) {
    int off = 0;
    int base = (int)(blk_num - 1) * 128;
    pkt[0] = SOH;
    pkt[1] = blk_num;
    pkt[2] = (unsigned char)(255 - blk_num);
    while (off < 128) {
        int ch = (128 - off > 44) ? 44 : (128 - off);
        int i = 0;
        io_call(IO_FILE_READ, ch, base + off, T80_MORE);
        while (i < ch) {
            pkt[3 + off + i] = (base + off + i < (int)tx_size) ? (unsigned char)input.text[i] : 0x1A;
            i = i + 1;
        }
        off = off + ch;
    }
    {
        unsigned short c = crc16_ccitt(pkt + 3, 128);
        pkt[131] = (unsigned char)(c >> 8);
        pkt[132] = (unsigned char)(c & 0xFF);
    }
    off = 0;
    while (off < 133) {
        int ch = (133 - off > 28) ? 28 : (133 - off);
        int i = 0;
        while (i < ch) { input.text[i] = (char)pkt[off + i]; i = i + 1; }
        io_call(IO_NET_SEND, ch, 0, T80_MORE);
        off = off + ch;
    }
}

static void start_tx(void) {
    int i = 0;
    while (i < (int)flen) { input.text[i] = fname[i]; i = i + 1; }
    input.text_len = flen;
    io_call(IO_FILE_READ, 0, 0, T80_MORE);
    tx_size = (unsigned short)input.win_x;
    if (tx_size == 0) { draw_progress("U:/ not found!", 0); return; }
    open_xmodem("xmodem:tx:");
    state = 3;
    blk_num = 1;
    total_bytes = 0;
    draw_progress("TX wait 'C'/NAK", 0);
}

static void handle_rx_bytes(int n) {
    char rb[48];
    int i = 0;
    while (i < n && i < 48) { rb[i] = input.text[i]; i = i + 1; }
    i = 0;
    while (i < n && i < 48) {
        unsigned char b = (unsigned char)rb[i];
        i = i + 1;
        if (state == 1) {
            if (pkt_pos == 0 && b == EOT) {
                int k = 0;
                net_send_byte(ACK, T80_MORE);
                /* Trim trailing 0x1A padding? Keep exact received length */
                while (k < (int)flen) { input.text[k] = fname[k]; k = k + 1; }
                input.text_len = flen;
                io_call(IO_FILE_WR, 0, (int)total_bytes, T80_MORE);
                io_call(IO_NET_CLOSE, 0, 0, T80_MORE);
                state = 2;
                draw_progress("XMODEM RX OK -> Saved U:/!", 0);
                return;
            }
            if (pkt_pos == 0 && b != SOH) continue;
            pkt[pkt_pos] = b;
            pkt_pos = (unsigned char)(pkt_pos + 1);
            if (pkt_pos >= 133) {
                unsigned short want = (unsigned short)(((unsigned short)pkt[131] << 8) | pkt[132]);
                unsigned short got = crc16_ccitt(pkt + 3, 128);
                pkt_pos = 0;
                if (pkt[1] == blk_num && pkt[2] == (unsigned char)(255 - blk_num) && want == got) {
                    write_pkt_to_spi();
                    blk_num = (unsigned char)(blk_num + 1);
                    net_send_byte(ACK, T80_MORE);
                    draw_progress("RX CRC16 OK", T80_MORE);
                } else {
                    retries = (unsigned char)(retries + 1);
                    net_send_byte(NAK, T80_MORE);
                    draw_progress("CRC err -> NAK", T80_MORE);
                }
            }
        } else if (state == 3) {
            if (b == 'C' || b == NAK) {
                send_cur_blk();
                state = 4;
                draw_progress("TX Block sent", T80_MORE);
            }
        } else if (state == 4) {
            if (b == ACK) {
                total_bytes = (unsigned short)(total_bytes + 128);
                if (total_bytes >= tx_size) {
                    net_send_byte(EOT, T80_MORE);
                    io_call(IO_NET_CLOSE, 0, 0, T80_MORE);
                    state = 2;
                    draw_progress("XMODEM TX COMPLETE!", 0);
                    return;
                }
                blk_num = (unsigned char)(blk_num + 1);
                send_cur_blk();
                draw_progress("TX Block ACK", T80_MORE);
            } else if (b == NAK) {
                send_cur_blk();
            }
        }
    }
    input.status = 0;
    __yield();
}

int main(void) {
    const char *def = "README.TXT";
    flen = 0;
    while (def[flen]) { fname[flen] = def[flen]; flen = (unsigned char)(flen + 1); }
    state = 0;
    total_bytes = 0;
    blk_num = 0;

    input.y0 = 16; input.y1 = 200;
    input.bg = 0x00; input.fg = 0x37; /* Classic Amber CRT */
    emit_bar(0, '=', T80_OPEN | T80_CLEAR | T80_MORE);
    emit_str(1, "  UNOS XMODEM-CRC16 (128B / CCITT 0x1021) - Embedded VM App", T80_MORE);
    emit_bar(2, '=', T80_MORE);
    emit_str(4, "  [R]/Click=Receive -> U:/  |  [S]/R-Click=Send U:/  |  [ESC]=Exit", T80_MORE);
    draw_fname(T80_MORE);
    draw_progress("Ready", 0);

    for (;;) {
        unsigned char k = input.key;
        unsigned char p = input.pad;
        if (state == 0 || state == 2) {
            if (k == 'r' || k == 'R' || (p & 16)) {
                start_rx();
            } else if (k == 's' || k == 'S' || (p & 32)) {
                start_tx();
            } else if (k == 8 || k == 127) {
                if (flen > 0) flen = (unsigned char)(flen - 1);
                draw_fname(0);
            } else if (k >= 33 && k <= 126) {
                if (flen < 12) { fname[flen] = (char)k; flen = (unsigned char)(flen + 1); }
                draw_fname(0);
            } else {
                input.status = 0;
                __yield();
            }
        } else {
            io_call(IO_NET_RECV, 48, 0, T80_MORE);
            if (input.win_x > 0) handle_rx_bytes(input.win_x);
            else { input.status = 0; __yield(); }
        }
    }
    return 0;
}
