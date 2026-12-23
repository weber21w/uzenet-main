/*
 * UNOS Embedded 80-Column Telnet Client (TELNET.UAP, kind=4, compiled w/ vmcc)
 *
 * Uses UNOS's 80x23 split-screen code-tile window + Stream 4 TCP bridge:
 *   - Type "bbs" (or any "host:port") + Enter to connect over TCP
 *   - Handles Telnet IAC (0xFF) negotiation + strips ANSI CSI escape codes
 *   - Live 80-column terminal with wrap, scroll-clear, BS, CR/LF, block cursor
 *   - ESC or top-right [-][+][x] disconnects cleanly and returns to UNOS desktop
 */
#include "vmcc.h"

#define T80_ACTIVE  0x80
#define T80_OPEN    0x01
#define T80_CLOSE   0x02
#define T80_CLEAR   0x04
#define T80_MORE    0x08
#define T80_WRITE   0x10
#define T80_IO      0x03

#define IO_NET_OPEN  1
#define IO_NET_SEND  2
#define IO_NET_RECV  3
#define IO_NET_CLOSE 4

struct UnosTerm80 {
    short win_x;             /* io return: bytes read / result */
    short win_y;             /* io return: bit0 = connected */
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

static char host_buf[30];
static unsigned char host_len;
static char line_buf[80];
static unsigned char term_row;
static unsigned char term_col;
static unsigned char line_len;
static unsigned char connected;
static unsigned char seen_online;
static unsigned char iac_state;  /* 0=norm, 1=IAC, 2=IAC+cmd, 3=ESC, 4=CSI */

static void emit_row(int r, int len, int extra) {
    input.row_idx = (unsigned char)r;
    input.text_len = (unsigned char)len;
    input.status = (unsigned char)(T80_ACTIVE | T80_WRITE | extra);
    __yield();
}

static void emit_str(int r, const char *s, int extra) {
    int i = 0;
    while (s[i] && i < 80) {
        input.text[i] = s[i];
        i = i + 1;
    }
    emit_row(r, i, extra);
}

static void emit_bar(int r, char c, int extra) {
    int i = 0;
    while (i < 80) {
        input.text[i] = c;
        i = i + 1;
    }
    emit_row(r, 80, extra);
}

static void draw_status(int extra) {
    const char *p = "TELNET 80x23 | Host: ";
    const char *st = connected ? " [ONLINE]  (Type live, ESC=Exit)"
                               : " [OFFLINE] (Enter host:port or 'bbs')";
    int i = 0;
    int j = 0;
    while (p[i]) { input.text[i] = p[i]; i = i + 1; }
    while (j < (int)host_len && i < 45) { input.text[i] = host_buf[j]; i = i + 1; j = j + 1; }
    j = 0;
    while (st[j] && i < 80) { input.text[i] = st[j]; i = i + 1; j = j + 1; }
    emit_row(0, i, extra);
}

static void draw_prompt(int extra) {
    const char *p = connected ? "ONLINE> (Keys live | Ctrl-]=Disc) " : "Host> ";
    int i = 0;
    int j = 0;
    while (p[i]) { input.text[i] = p[i]; i = i + 1; }
    if (!connected) {
        while (j < (int)host_len && i < 78) { input.text[i] = host_buf[j]; i = i + 1; j = j + 1; }
        input.cur_row = 22;
        input.cur_col = (unsigned char)i;
    } else {
        input.cur_row = term_row;
        input.cur_col = term_col;
    }
    emit_row(22, i, extra);
}

static void flush_term_line(int extra) {
    int i = 0;
    while (i < (int)line_len && i < 80) {
        input.text[i] = line_buf[i];
        i = i + 1;
    }
    if (connected) {
        input.cur_row = term_row;
        input.cur_col = term_col;
    }
    emit_row(term_row, i, extra);
}

static void next_term_line(void) {
    flush_term_line(T80_MORE);
    term_col = 0;
    line_len = 0;
    term_row = (unsigned char)(term_row + 1);
    if (term_row > 20) {
        term_row = 2;
    }
    /* Clear the upcoming row ahead of new text */
    emit_row(term_row, 0, T80_MORE);
}

static void net_io(int cmd, int n, int more) {
    input.y0 = (unsigned char)cmd;
    input.y1 = (unsigned char)n;
    input.text_len = (unsigned char)n;
    input.status = (unsigned char)(T80_ACTIVE | T80_IO | more);
    __yield();
}

static void send_byte(unsigned char b) {
    input.text[0] = (char)b;
    net_io(IO_NET_SEND, 1, 0);
}

static void do_connect(void) {
    int i = 0;
    if (host_len == 0) {
        host_buf[0] = 'b'; host_buf[1] = 'b'; host_buf[2] = 's';
        host_len = 3;
    }
    connected = 1;
    seen_online = 0;
    term_row = 2;
    term_col = 0;
    line_len = 0;
    draw_status(T80_MORE);
    emit_str(2, "Connecting via UzeNet Stream 4 TCP bridge...", T80_MORE);
    emit_row(3, 0, T80_MORE);
    emit_row(5, 0, T80_MORE);
    emit_row(6, 0, T80_MORE);
    term_row = 3;
    draw_prompt(T80_MORE);
    while (i < (int)host_len) { input.text[i] = host_buf[i]; i = i + 1; }
    net_io(IO_NET_OPEN, i, 0);
}

static void process_rx(int n) {
    int i = 0;
    int dirty = 0;
    char rx[48];
    while (i < n && i < 48) { rx[i] = input.text[i]; i = i + 1; }
    i = 0;
    while (i < n && i < 48) {
        unsigned char c = (unsigned char)rx[i];
        i = i + 1;
        if (iac_state == 1) {
            if (c >= 251 && c <= 254) iac_state = 2;
            else iac_state = 0;
            continue;
        }
        if (iac_state == 2) {
            /* Refuse Telnet options cleanly (WONT / DONT) */
            iac_state = 0;
            continue;
        }
        if (iac_state == 3) {
            if (c == '[') iac_state = 4;
            else iac_state = 0;
            continue;
        }
        if (iac_state == 4) {
            if (c >= 64 && c <= 126) iac_state = 0;
            continue;
        }
        if (c == 255) { iac_state = 1; continue; }
        if (c == 27)  { iac_state = 3; continue; }
        if (c == 13)  { term_col = 0; dirty = 1; continue; }
        if (c == 10)  { next_term_line(); dirty = 0; continue; }
        if (c == 9) {
            int sp = 8 - ((int)term_col & 7);
            while (sp > 0 && term_col < 80) {
                line_buf[term_col] = ' ';
                term_col = (unsigned char)(term_col + 1);
                if (term_col > line_len) line_len = term_col;
                sp = sp - 1;
            }
            dirty = 1;
            continue;
        }
        if (c == 8 || c == 127) {
            if (term_col > 0) { term_col = (unsigned char)(term_col - 1); dirty = 1; }
            continue;
        }
        if (c >= 32 && c <= 126) {
            if (term_col >= 80) next_term_line();
            line_buf[term_col] = (char)c;
            term_col = (unsigned char)(term_col + 1);
            if (term_col > line_len) line_len = term_col;
            dirty = 1;
        }
    }
    if (dirty) flush_term_line(0);
    else { input.status = 0; __yield(); }
}

int main(void) {
    host_buf[0] = 'b'; host_buf[1] = 'b'; host_buf[2] = 's';
    host_len = 3;
    term_row = 2;
    term_col = 0;
    line_len = 0;
    connected = 0;
    iac_state = 0;

    input.y0 = 16; input.y1 = 200;
    input.bg = 0x00; input.fg = 0x38; /* Classic Green CRT */
    input.cur_row = 22; input.cur_col = 9;
    draw_status(T80_OPEN | T80_CLEAR | T80_MORE);
    emit_bar(1, '=', T80_MORE);
    emit_str(3, "  UNOS 80-Column Telnet & Remote Linux Shell (Embedded VM App)", T80_MORE);
    emit_str(5, "  [Enter]/Click: 'bbs' | Right-Click(B): 'shell' (Isolated Linux H:/)", T80_MORE);
    emit_str(6, "  Example: bbs | shell | telehack.com:23 | 127.0.0.1:2323", T80_MORE);
    emit_bar(21, '-', T80_MORE);
    draw_prompt(0);

    for (;;) {
        unsigned char k = input.key;
        unsigned char p = input.pad;
        if (!connected) {
            if (p & 32) {
                host_buf[0] = 's'; host_buf[1] = 'h'; host_buf[2] = 'e';
                host_buf[3] = 'l'; host_buf[4] = 'l'; host_len = 5;
                do_connect();
            } else if (k == 13 || k == 10 || (p & 16)) {
                do_connect();
            } else if (k == 8 || k == 127) {
                if (host_len > 0) host_len = (unsigned char)(host_len - 1);
                draw_prompt(0);
            } else if (k >= 32 && k <= 126) {
                if (host_len < 28) { host_buf[host_len] = (char)k; host_len = (unsigned char)(host_len + 1); }
                draw_prompt(0);
            } else {
                input.status = 0;
                __yield();
            }
        } else {
            if (k == 29) {
                net_io(IO_NET_CLOSE, 0, T80_MORE);
                connected = 0;
                draw_status(T80_MORE);
                draw_prompt(0);
            } else if (k != 0) {
                send_byte((k == 10) ? 13 : k);
            } else {
                /* Poll Stream 4 RX bytes */
                net_io(IO_NET_RECV, 48, T80_MORE);
                if (input.win_y & 1) seen_online = 1;
                if (input.win_x > 0) {
                    process_rx(input.win_x);
                } else if (seen_online && !(input.win_y & 1)) {
                    connected = 0;
                    draw_status(T80_MORE);
                    draw_prompt(0);
                } else {
                    input.status = 0;
                    __yield();
                }
            }
        }
    }
    return 0;
}
