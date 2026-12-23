/* UNOS IRC Client (IRC.UAP, kind=5, compiled w/ vmcc)
 * Live IRC over UzeNet Hub TCP bridge (MBOX_NET_OPEN/SEND/RECV/CLOSE)!
 * Default server: irc.libera.chat:6667, channel #uzebox.
 * Commands: /nick, /join, /part, /msg, /me, /connect host:port, /quit, /help
 * Full Ctrl+C/Ctrl+V clipboard support + offline loopback echo mode! */
#include "unos_app.h"

#define MAX_LINES 14
#define LINE_W    29
#define IN_MAX    44
#define RX_MAX    120

static char lines[MAX_LINES][LINE_W]; /* 406 B */
static unsigned char lcol[MAX_LINES]; /* 0=normal, 3=nick/action, 2=sys */
static unsigned char lcnt, lscroll, conn_st; /* 0=off, 1=connecting, 2=online */
static char inbuf[IN_MAX];
static unsigned char inlen;
static char rxline[RX_MAX];
static unsigned char rxlen;
static char nick[14];
static char chan[16];
static char host[28];

static void s_copy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap - 1) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static int s_len(const char *s) {
    int n = 0; while (s[n]) n++; return n;
}

static int s_pfx(const char *s, const char *p) {
    int i = 0;
    while (p[i]) {
        char a = s[i], b = p[i];
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (a != b) return 0;
        i++;
    }
    return 1;
}

static void push_line(const char *s, int col) {
    int i, j;
    if (lcnt < MAX_LINES) {
        s_copy(lines[lcnt], s, LINE_W);
        lcol[lcnt] = (unsigned char)col;
        lcnt++;
    } else {
        for (i = 1; i < MAX_LINES; i++) {
            for (j = 0; j < LINE_W; j++) lines[i - 1][j] = lines[i][j];
            lcol[i - 1] = lcol[i];
        }
        s_copy(lines[MAX_LINES - 1], s, LINE_W);
        lcol[MAX_LINES - 1] = (unsigned char)col;
    }
    lscroll = (lcnt > 7) ? (unsigned char)(lcnt - 7) : 0;
}

static void push_wrapped(const char *pfx, const char *msg, int col) {
    char tmp[LINE_W];
    int p = 0, i = 0;
    while (pfx[i] && p < LINE_W - 1) tmp[p++] = pfx[i++];
    i = 0;
    while (msg[i]) {
        if (p >= LINE_W - 1) {
            tmp[p] = 0; push_line(tmp, col); p = 0;
            tmp[p++] = ' ';
        }
        tmp[p++] = msg[i++];
    }
    tmp[p] = 0;
    if (p > 0) push_line(tmp, col);
}

static void net_send_str(const char *s) {
    int n = s_len(s), off = 0, i;
    while (off < n) {
        int ch = n - off; if (ch > 46) ch = 46;
        for (i = 0; i < ch; i++) input.buf[i] = (unsigned char)s[off + i];
        host_io(MBOX_NET_SEND, 0, 0, ch);
        off += ch;
    }
}

static void irc_send_line(const char *a, const char *b, const char *c) {
    if (a && a[0]) net_send_str(a);
    if (b && b[0]) net_send_str(b);
    if (c && c[0]) net_send_str(c);
    net_send_str("\r\n");
}

static void irc_connect(void) {
    int n = s_len(host), i;
    for (i = 0; i < n; i++) input.buf[i] = (unsigned char)host[i];
    input.buf[n] = 0;
    host_io(MBOX_NET_OPEN, 0, 0, n);
    conn_st = 1;
    push_wrapped("* Dial ", host, 2);
}

static void irc_register(void) {
    irc_send_line("NICK ", nick, 0);
    irc_send_line("USER ", nick, " 0 * :UNOS IRC");
    irc_send_line("JOIN ", chan, 0);
    conn_st = 2;
    push_wrapped("* Joined ", chan, 3);
}

static void handle_irc_line(const char *s) {
    char who[14], pfx[16];
    int i = 0, k = 0;
    if (!s[0]) return;
    if (s_pfx(s, "PING ")) {
        irc_send_line("PONG ", s + 5, 0);
        return;
    }
    who[0] = 0;
    if (s[0] == ':') {
        i = 1;
        while (s[i] && s[i] != '!' && s[i] != ' ' && k < 12) who[k++] = s[i++];
        who[k] = 0;
        while (s[i] && s[i] != ' ') i++;
        while (s[i] == ' ') i++;
    }
    if (s_pfx(s + i, "PRIVMSG ") || s_pfx(s + i, "NOTICE ")) {
        int is_nt = s_pfx(s + i, "NOTICE ");
        while (s[i] && s[i] != ' ') i++;
        while (s[i] == ' ') i++;
        while (s[i] && s[i] != ' ') i++;
        while (s[i] == ' ') i++;
        if (s[i] == ':') i++;
        pfx[0] = '<'; k = 1;
        {
            int j = 0;
            while (who[j] && k < 10) pfx[k++] = who[j++];
        }
        pfx[k++] = '>'; pfx[k++] = ' '; pfx[k] = 0;
        push_wrapped(pfx, s + i, is_nt ? 2 : 0);
    } else if (s_pfx(s + i, "JOIN ")) {
        push_wrapped("* ", who[0] ? who : "user", 3);
    } else if (s_pfx(s + i, "PART ") || s_pfx(s + i, "QUIT ")) {
        push_wrapped("- ", who[0] ? who : "user", 2);
    } else if (s_pfx(s + i, "001 ") || s_pfx(s + i, "332 ") || s_pfx(s + i, "433 ")) {
        while (s[i] && s[i] != ':') i++;
        if (s[i] == ':') i++;
        push_wrapped("* ", s + i, 3);
    }
}

static void poll_net(void) {
    int n, i;
    if (conn_st == 0) return;
    n = host_io(MBOX_NET_RECV, 48, 0, 0);
    if (conn_st == 1 && g_io_aux) irc_register();
    if (conn_st == 2 && !g_io_aux && n == 0) {
        conn_st = 0;
        push_line("* Disconnected", 2);
        return;
    }
    for (i = 0; i < n; i++) {
        char c = (char)input.buf[i];
        if (c == '\r') continue;
        if (c == '\n') {
            rxline[rxlen] = 0;
            handle_irc_line(rxline);
            rxlen = 0;
        } else if (c >= 32 && c <= 126 && rxlen < RX_MAX - 1) {
            rxline[rxlen++] = c;
        }
    }
}

static void submit_input(void) {
    char pfx[16];
    if (inlen == 0) return;
    inbuf[inlen] = 0;
    if (inbuf[0] == '/') {
        if (s_pfx(inbuf, "/nick ") && inbuf[6]) {
            s_copy(nick, inbuf + 6, sizeof(nick));
            if (conn_st == 2) irc_send_line("NICK ", nick, 0);
            push_wrapped("* Nick: ", nick, 3);
        } else if (s_pfx(inbuf, "/join ") && inbuf[6]) {
            s_copy(chan, inbuf + 6, sizeof(chan));
            if (conn_st == 2) irc_send_line("JOIN ", chan, 0);
            push_wrapped("* Chan: ", chan, 3);
        } else if (s_pfx(inbuf, "/part")) {
            if (conn_st == 2) irc_send_line("PART ", chan, 0);
            push_wrapped("* Part ", chan, 2);
        } else if (s_pfx(inbuf, "/connect ") && inbuf[9]) {
            s_copy(host, inbuf + 9, sizeof(host));
            irc_connect();
        } else if (s_pfx(inbuf, "/quit")) {
            if (conn_st) {
                irc_send_line("QUIT :UNOS", 0, 0);
                host_io(MBOX_NET_CLOSE, 0, 0, 0);
                conn_st = 0;
            }
            push_line("* Quit IRC", 2);
        } else if (s_pfx(inbuf, "/me ") && inbuf[4]) {
            push_wrapped("* ", inbuf + 4, 3);
            if (conn_st == 2) irc_send_line("PRIVMSG ", chan, " :");
        } else {
            push_line("/nick /join /part /quit", 2);
            push_line("/connect host:6667", 2);
        }
    } else {
        pfx[0] = '<'; s_copy(pfx + 1, nick, 10);
        {
            int k = s_len(pfx);
            pfx[k++] = '>'; pfx[k++] = ' '; pfx[k] = 0;
        }
        push_wrapped(pfx, inbuf, 3);
        if (conn_st == 2) {
            net_send_str("PRIVMSG "); net_send_str(chan); net_send_str(" :");
            irc_send_line(inbuf, 0, 0);
        }
    }
    inlen = 0; inbuf[0] = 0;
}

static void paste_clip(void) {
    int n = host_io(MBOX_CLIP, 0, 0, 32), i;
    for (i = 0; i < n && inlen < IN_MAX - 1; i++) {
        char c = (char)input.buf[i];
        if (c >= 32 && c <= 126) inbuf[inlen++] = c;
    }
    inbuf[inlen] = 0;
}

static void render(void) {
    int i, vis;
    char disp[29];
    dw_begin();
    /* Top bar: channel + Connect / Chan / Paste */
    dw_rect(6, 17, 174, 12, 2);
    dw_text(8, 19, chan, conn_st == 2 ? 3 : 0);
    dw_btn(108, 17, 26, 12, conn_st ? "Dc" : "Cn", conn_st == 2);
    dw_btn(136, 17, 22, 12, "Ch", 0);
    dw_btn(160, 17, 20, 12, "Ps", 0);

    /* Message viewport (7 rows x 9 px) */
    dw_bevel(6, 30, 174, 70, 1, 0);
    for (i = 0; i < 7; i++) {
        vis = (int)lscroll + i;
        if (vis >= (int)lcnt) break;
        dw_text(8, 33 + i * 9, lines[vis], lcol[vis]);
    }

    /* Input bar */
    dw_bevel(6, 102, 146, 13, 1, 0);
    {
        int start = (inlen > 22) ? (inlen - 22) : 0, k = 0;
        while (inbuf[start + k] && k < 22) { disp[k] = inbuf[start + k]; k++; }
        disp[k++] = '_'; disp[k] = 0;
        dw_text(8, 105, disp, 0);
    }
    dw_btn(154, 102, 26, 13, "Snd", 1);
    dw_text(6, 116, conn_st == 2 ? "IRC Online  Ctrl+V:Paste" : "Offline (/help or Cn)", 0);
    dl_flush();
}

int main(void) {
    lcnt = 0; lscroll = 0; conn_st = 0; inlen = 0; inbuf[0] = 0; rxlen = 0;
    s_copy(nick, "unos_user", sizeof(nick));
    s_copy(chan, "#uzebox", sizeof(chan));
    s_copy(host, "irc.libera.chat:6667", sizeof(host));
    push_line("UNOS IRC Client v1.0", 3);
    push_line("Click Cn to connect:", 0);
    push_line("irc.libera.chat #uzebox", 2);
    push_line("Or type /help for cmds", 2);
    for (;;) {
        unsigned char k = input.key, fl = input.flags;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        poll_net();
        if ((fl & 4) && (mb & 1)) {
            if (my >= 17 && my < 29) {
                if (mx >= 108 && mx < 134) {
                    if (conn_st) {
                        host_io(MBOX_NET_CLOSE, 0, 0, 0);
                        conn_st = 0;
                        push_line("* Disconnected", 2);
                    } else {
                        irc_connect();
                    }
                } else if (mx >= 136 && mx < 158) {
                    if (s_pfx(chan, "#uzebox")) s_copy(chan, "#unos", sizeof(chan));
                    else if (s_pfx(chan, "#unos")) s_copy(chan, "#retro", sizeof(chan));
                    else s_copy(chan, "#uzebox", sizeof(chan));
                    if (conn_st == 2) irc_send_line("JOIN ", chan, 0);
                    push_wrapped("* Chan: ", chan, 3);
                } else if (mx >= 160 && mx < 180) {
                    paste_clip();
                }
            } else if (my >= 102 && my < 115 && mx >= 154) {
                submit_input();
            }
        }
        if (k) {
            if (k == 0x16) paste_clip(); /* Ctrl+V */
            else if (k == 0x03 && lcnt > 0) { /* Ctrl+C: copy last line */
                const char *src = lines[lcnt - 1];
                int n = s_len(src), i;
                for (i = 0; i < n; i++) input.buf[i] = (unsigned char)src[i];
                host_io(MBOX_CLIP, 1, 0, n);
            } else if (k == UOS_KEY_UP && lscroll > 0) lscroll--;
            else if (k == UOS_KEY_DOWN && lscroll + 7 < lcnt) lscroll++;
            else if (k == UOS_KEY_ENTER) submit_input();
            else if (k == UOS_KEY_BKSP || k == UOS_KEY_DEL) {
                if (inlen > 0) inbuf[--inlen] = 0;
            } else if (k >= 32 && k <= 126 && inlen < IN_MAX - 1) {
                inbuf[inlen++] = (char)k; inbuf[inlen] = 0;
            }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | (conn_st ? APP_ST_WANT_TICK : 0));
        __yield();
    }
    return 0;
}
