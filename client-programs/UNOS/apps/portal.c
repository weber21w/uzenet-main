/*
 * UNOS 80-Column All-in-One TUI Portal (PORTAL.UAP, kind=4, compiled w/ vmcc)
 * Connects over UzeNet Stream 4 ("tui:portal") for Wikipedia, Live News &
 * Weather, UzeNet Leaderboards/Presence, Daily 5-Letter Wordle, and Trivia.
 */
#include "vmcc.h"

#define T80_ACTIVE  0x80
#define T80_OPEN    0x01
#define T80_CLOSE   0x02
#define T80_CLEAR   0x04
#define T80_MORE    0x08
#define T80_WRITE   0x10
#define T80_IO      0x03

#define IO_NET_OPEN   1
#define IO_NET_SEND   2
#define IO_NET_RECV   3
#define IO_NET_CLOSE  4
#define IO_LAUNCH_UZE 7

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

static unsigned char p_state, p_bg, p_row, p_len, p_pos;
static char row_buf[80];

static void net_io(int cmd, int n, int more) {
    input.y0 = (unsigned char)cmd;
    input.y1 = (unsigned char)n;
    input.text_len = (unsigned char)n;
    input.status = (unsigned char)(T80_ACTIVE | T80_IO | more);
    __yield();
}

static void emit_row_buf(int r, int len) {
    int i = 0;
    while (i < len && i < 80) { input.text[i] = row_buf[i]; i = i + 1; }
    input.row_idx = (unsigned char)r;
    input.text_len = (unsigned char)i;
    input.status = (unsigned char)(T80_ACTIVE | T80_WRITE | T80_MORE);
    __yield();
}

static void emit_cstr(int r, const char *s, int extra) {
    int i = 0;
    while (s[i] && i < 80) { input.text[i] = s[i]; i = i + 1; }
    input.row_idx = (unsigned char)r;
    input.text_len = (unsigned char)i;
    input.status = (unsigned char)(T80_ACTIVE | T80_WRITE | extra);
    __yield();
}

static void send_event2(unsigned char a, unsigned char b) {
    input.text[0] = (char)a; input.text[1] = (char)b;
    net_io(IO_NET_SEND, 2, 0);
}

static void send_event3(unsigned char a, unsigned char b, unsigned char c) {
    input.text[0] = (char)a; input.text[1] = (char)b; input.text[2] = (char)c;
    net_io(IO_NET_SEND, 3, 0);
}

static int process_rx(int n) {
    char rx[48];
    int i = 0;
    while (i < n && i < 48) { rx[i] = input.text[i]; i = i + 1; }
    i = 0;
    while (i < n && i < 48) {
        unsigned char c = (unsigned char)rx[i];
        i = i + 1;
        if (p_state == 0) {
            if (c == 1) {
                input.status = (unsigned char)(T80_ACTIVE | T80_CLEAR | T80_MORE);
                __yield();
            } else if (c == 2) p_state = 1;
            else if (c == 3) p_state = 3;
            else if (c == 4) p_state = 6;
            else if (c == 5) p_state = 8;
            else if (c == 6) {
                net_io(IO_NET_CLOSE, 0, T80_MORE);
                input.status = (unsigned char)(T80_ACTIVE | T80_CLOSE);
                __yield();
                return 1;
            }
        } else if (p_state == 1) { p_bg = c; p_state = 2; }
        else if (p_state == 2) {
            input.y0 = 16; input.y1 = 200; input.bg = p_bg; input.fg = c;
            input.status = (unsigned char)(T80_ACTIVE | T80_OPEN | T80_MORE);
            __yield();
            p_state = 0;
        } else if (p_state == 3) { p_row = c; p_state = 4; }
        else if (p_state == 4) {
            p_len = (c > 80) ? 80 : c; p_pos = 0;
            if (p_len == 0) { if (p_row < 23) emit_row_buf((int)p_row, 0); p_state = 0; }
            else p_state = 5;
        } else if (p_state == 5) {
            if (p_pos < 80) row_buf[p_pos] = (char)c;
            p_pos = (unsigned char)(p_pos + 1);
            if (p_pos >= p_len) { if (p_row < 23) emit_row_buf((int)p_row, (int)p_len); p_state = 0; }
        } else if (p_state == 6) { p_row = c; p_state = 7; }
        else if (p_state == 7) {
            input.cur_row = p_row; input.cur_col = c;
            input.status = (unsigned char)(T80_ACTIVE | T80_MORE);
            __yield();
            p_state = 0;
        } else if (p_state == 8) {
            p_len = (c > 28) ? 28 : c; p_pos = 0;
            p_state = (p_len == 0) ? 0 : 9;
        } else if (p_state == 9) {
            if (p_pos < 28) row_buf[p_pos] = (char)c;
            p_pos = (unsigned char)(p_pos + 1);
            if (p_pos >= p_len) {
                int j = 0;
                while (j < (int)p_len) { input.text[j] = row_buf[j]; j = j + 1; }
                input.text[j] = 0;
                net_io(IO_LAUNCH_UZE, (int)p_len, T80_MORE);
                p_state = 0;
            }
        }
    }
    return 0;
}

static void send_open(void) {
    const char *tgt = "tui:portal";
    int i = 0;
    while (tgt[i]) { input.text[i] = tgt[i]; i = i + 1; }
    net_io(IO_NET_OPEN, i, 0);
}

int main(void) {
    int connected = 0, retry_cnt = 0;
    p_state = 0;
    input.y0 = 16; input.y1 = 200;
    input.bg = 0x40; input.fg = 0xFF;
    input.cur_row = 255; input.cur_col = 0;
    emit_cstr(0, "  UNOS 80-Column TUI Portal  |  Connecting to UzeNet...", T80_OPEN | T80_CLEAR | T80_MORE);
    emit_cstr(2, "  Wikipedia + Live News/Weather + Leaderboards + Daily Wordle + Trivia!", T80_MORE);
    send_open();
    for (;;) {
        unsigned char k = input.key, p = input.pad;
        short mx = input.win_x, my = input.win_y;
        if (k != 0) { send_event2('K', k); continue; }
        if (p != 0) {
            if (p & 16) {
                int r = ((int)my - 16) / 8;
                int c = ((int)mx * 80) / 288;
                if (r < 0) r = 0; if (r > 22) r = 22;
                if (c < 0) c = 0; if (c > 79) c = 79;
                send_event3('M', (unsigned char)r, (unsigned char)c);
            } else {
                send_event2('P', p);
            }
            continue;
        }
        net_io(IO_NET_RECV, 48, T80_MORE);
        if ((input.win_y & 1) || input.win_x > 0) connected = 1;
        if (input.win_x > 0) {
            if (process_rx((int)input.win_x)) return 0;
        } else if (!connected) {
            retry_cnt = retry_cnt + 1;
            if (retry_cnt >= 16) { retry_cnt = 0; send_open(); continue; }
        }
        input.status = 0;
        __yield();
    }
    return 0;
}
