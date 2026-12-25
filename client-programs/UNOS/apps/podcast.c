/* UNOS Podcast & Custom RSS Reader (PODCAST.UAP, kind=5, compiled w/ vmcc)
 * Browse curated podcasts/RSS or add custom URLs (saved to H:/.unos_rss.json).
 * Stream podcast MP3 episodes in the background over Stream 1 APU while reading! */
#include "unos_app.h"

#define MAX_FEEDS 6
#define MAX_ITEMS 6
static unsigned char tab;      /* 0=Feeds, 1=Episodes/Items, 2=Reader */
static unsigned char adding;   /* 1=typing custom RSS URL */
static unsigned char playing;  /* 1=APU podcast audio active */
static unsigned char has_audio;
static int nfeeds, f_sel;
static int nitems, i_sel;
static char feeds[MAX_FEEDS][26];
static char items[MAX_ITEMS][26];
static unsigned char item_aud[MAX_ITEMS];
static char r_title[26];
static char r_lines[6][28];
static char now_play[26];
static char url_in[36];
static int url_len;
static char rx_line[80];
static int rx_pos;

static void scpy(char *d, const char *s, int cap) {
    int i = 0;
    while (s[i] && i < cap) { d[i] = s[i]; i++; }
    d[i] = 0;
}

static void pod_open(void) {
    const char *s = "podcast";
    int i;
    for (i = 0; i < 7; i++) input.buf[i] = (unsigned char)s[i];
    host_io(MBOX_NET_OPEN, 0, 0, 7);
}

static void pod_send(const char *s) {
    int n = 0, i = 0, k;
    while (s[n]) n++;
    while (i < n) {
        int ch = (n - i > 26) ? 26 : (n - i);
        for (k = 0; k < ch; k++) input.buf[k] = (unsigned char)s[i + k];
        host_io(MBOX_NET_SEND, 0, 0, ch);
        i += ch;
    }
}

static void set_audio(int on) {
    playing = (unsigned char)(on ? 1 : 0);
    input.buf[0] = playing;
    host_io(MBOX_BL6_PREF, 1, 16, 1);
}

static void open_feed(int idx) {
    char cmd[12]; int l = 0;
    if (idx < 0 || idx >= nfeeds) return;
    f_sel = idx; i_sel = 0; nitems = 0; tab = 1;
    cmd[0] = 'O'; cmd[1] = ' '; fmt_int(cmd + 2, idx);
    while (cmd[l]) l++;
    cmd[l++] = '\n'; cmd[l] = 0;
    pod_send(cmd);
}

static void read_item(int idx) {
    char cmd[12]; int l = 0;
    if (idx < 0 || idx >= nitems) return;
    i_sel = idx; tab = 2; has_audio = item_aud[idx];
    scpy(r_title, "Loading item...", 25);
    r_lines[0][0] = 0;
    cmd[0] = 'R'; cmd[1] = ' '; fmt_int(cmd + 2, idx);
    while (cmd[l]) l++;
    cmd[l++] = '\n'; cmd[l] = 0;
    pod_send(cmd);
}

static void play_item(int idx) {
    char cmd[12]; int l = 0;
    if (idx < 0 || idx >= nitems) return;
    cmd[0] = 'P'; cmd[1] = ' '; fmt_int(cmd + 2, idx);
    while (cmd[l]) l++;
    cmd[l++] = '\n'; cmd[l] = 0;
    pod_send(cmd);
    set_audio(1);
}

static void parse_line(void) {
    rx_line[rx_pos] = 0;
    if (rx_pos < 2) return;
    if (rx_line[0] == 'F' && rx_line[1] >= '0' && rx_line[1] < '0' + MAX_FEEDS) {
        int idx = rx_line[1] - '0';
        scpy(feeds[idx], rx_line + 2, 25);
        if (idx + 1 > nfeeds) nfeeds = idx + 1;
    } else if (rx_line[0] == 'C' && rx_line[1] >= '0' && rx_line[1] <= '6') {
        nfeeds = rx_line[1] - '0';
        if (f_sel >= nfeeds && nfeeds > 0) f_sel = nfeeds - 1;
    } else if (rx_line[0] == 'E' && rx_line[1] >= '0' && rx_line[1] < '0' + MAX_ITEMS) {
        int idx = rx_line[1] - '0';
        item_aud[idx] = (unsigned char)(rx_line[2] == 'A');
        scpy(items[idx], rx_line + 3, 25);
        if (idx + 1 > nitems) nitems = idx + 1;
    } else if (rx_line[0] == 'T') {
        scpy(r_title, rx_line + 1, 25);
    } else if (rx_line[0] == 'B' && rx_line[1] >= '0' && rx_line[1] <= '5') {
        scpy(r_lines[rx_line[1] - '0'], rx_line + 2, 27);
    } else if (rx_line[0] == 'N') {
        scpy(now_play, rx_line + 1, 25);
    }
}

static void poll_net(void) {
    int t, i, n;
    for (t = 0; t < 10; t++) {
        n = host_io(MBOX_NET_RECV, 48, 0, 0);
        if (n <= 0) break;
        for (i = 0; i < n; i++) {
            unsigned char b = input.buf[i];
            if (b == '\n') { parse_line(); rx_pos = 0; }
            else if (b != '\r' && rx_pos < 78) rx_line[rx_pos++] = (char)b;
        }
    }
}

static void render(void) {
    int i;
    char ubuf[26];
    dw_begin();

    dw_btn(6,   17, 44, 12, "Feeds", tab == 0 && !adding);
    dw_btn(52,  17, 48, 12, "Items", tab == 1 && !adding);
    dw_btn(102, 17, 36, 12, "+RSS",  adding);
    dw_btn(140, 17, 40, 12, playing ? "Stop" : "Play", playing);

    if (adding) {
        dw_bevel(6, 33, 174, 38, 2, 1);
        dw_text(10, 36, "Add RSS / Podcast URL:", 0);
        dw_bevel(10, 48, 132, 13, 1, 0);
        int st = (url_len > 19) ? (url_len - 19) : 0;
        for (i = 0; st + i < url_len && i < 19; i++) ubuf[i] = url_in[st + i];
        ubuf[i] = '_'; ubuf[i + 1] = 0;
        dw_text(13, 51, ubuf, 0);
        dw_btn(145, 48, 31, 13, "Add", 1);
        dw_text(10, 76, "Ex: hnrss.org/frontpage", 3);
        dw_text(10, 88, "Users save to H:/.unos_rss", 3);
        dl_flush();
        return;
    }

    if (tab == 0) {
        for (i = 0; i < nfeeds && i < MAX_FEEDS; i++) {
            int y = 32 + i * 12;
            int hi = (i == f_sel);
            dw_rect(6, y, 174, 11, hi ? 3 : ((i & 1) ? 2 : 1));
            dw_text(9, y + 2, feeds[i], hi ? 1 : 0);
        }
        if (!nfeeds) dw_text(10, 48, "Loading feeds...", 3);
        dw_btn(6, 108, 56, 12, "Open", 1);
        dw_btn(65, 108, 40, 12, "Del", 0);
        dw_text(109, 110, now_play[0] ? now_play : "RSS/Audio", 3);
    } else if (tab == 1) {
        for (i = 0; i < nitems && i < MAX_ITEMS; i++) {
            int y = 32 + i * 12;
            int hi = (i == i_sel);
            dw_rect(6, y, 174, 11, hi ? 3 : ((i & 1) ? 2 : 1));
            dw_text(9, y + 2, items[i], hi ? 1 : 0);
        }
        if (!nitems) dw_text(10, 48, "Fetching feed XML...", 3);
        dw_btn(6,   108, 50, 12, "Read", 1);
        dw_btn(59,  108, 62, 12, "Listen", (i_sel < nitems && item_aud[i_sel]));
        dw_btn(124, 108, 56, 12, "Feeds", 0);
    } else {
        dw_text(8, 32, r_title, 3);
        for (i = 0; i < 6; i++) {
            dw_text(8, 43 + i * 10, r_lines[i], 0);
        }
        dw_btn(6,  108, 52, 12, "Back", 0);
        if (has_audio) dw_btn(62, 108, 72, 12, playing ? "Stop Aud" : "Play Pod", playing);
        else dw_text(64, 110, "Text RSS article", 3);
    }
    dl_flush();
}

int main(void) {
    tab = 0; adding = 0; playing = 0; has_audio = 0;
    nfeeds = 0; f_sel = 0; nitems = 0; i_sel = 0; url_len = 0; rx_pos = 0;
    url_in[0] = 0; now_play[0] = 0; r_title[0] = 0;
    pod_open();
    pod_send("L\n");

    for (;;) {
        unsigned char fl = input.flags;
        unsigned char k = input.key;
        int mx = (int)input.ctl[0], my = (int)input.ctl[1], mb = (int)input.ctl[2];
        poll_net();
        if (k) {
            if (adding) {
                if (k == UOS_KEY_ESC) adding = 0;
                else if (k == UOS_KEY_ENTER) {
                    adding = 0;
                    if (url_len > 3) {
                        char cmd[44]; int p = 0, i = 0;
                        cmd[p++] = 'A'; cmd[p++] = ' ';
                        while (url_in[i] && p < 41) cmd[p++] = url_in[i++];
                        cmd[p++] = '\n'; cmd[p] = 0;
                        pod_send(cmd);
                        url_len = 0; url_in[0] = 0;
                    }
                } else if (k == UOS_KEY_BKSP) {
                    if (url_len > 0) url_in[--url_len] = 0;
                } else if (k >= 33 && k < 127 && url_len < 34) {
                    url_in[url_len++] = (char)k; url_in[url_len] = 0;
                }
            } else {
                if (tab == 0) {
                    if (k == UOS_KEY_UP && f_sel > 0) f_sel--;
                    else if (k == UOS_KEY_DOWN && f_sel + 1 < nfeeds) f_sel++;
                    else if (k == UOS_KEY_ENTER) open_feed(f_sel);
                } else if (tab == 1) {
                    if (k == UOS_KEY_UP && i_sel > 0) i_sel--;
                    else if (k == UOS_KEY_DOWN && i_sel + 1 < nitems) i_sel++;
                    else if (k == UOS_KEY_ENTER) read_item(i_sel);
                    else if (k == 'p' || k == 'P') play_item(i_sel);
                    else if (k == UOS_KEY_ESC) tab = 0;
                } else if (tab == 2) {
                    if (k == UOS_KEY_ESC) tab = 1;
                    else if ((k == 'p' || k == 'P') && has_audio) play_item(i_sel);
                }
            }
        }
        if ((fl & 4) && (mb & 1)) {
            if (my >= 17 && my < 29) {
                if (mx < 51) { adding = 0; tab = 0; }
                else if (mx < 101) { adding = 0; if (!nitems) open_feed(f_sel); else tab = 1; }
                else if (mx < 139) { adding = (unsigned char)!adding; }
                else { if (playing) set_audio(0); else if (nitems) play_item(i_sel); }
            } else if (adding && my >= 48 && my < 61 && mx >= 143) {
                adding = 0;
                if (url_len > 3) {
                    char cmd[44]; int p = 0, i = 0;
                    cmd[p++] = 'A'; cmd[p++] = ' ';
                    while (url_in[i] && p < 41) cmd[p++] = url_in[i++];
                    cmd[p++] = '\n'; cmd[p] = 0;
                    pod_send(cmd);
                    url_len = 0; url_in[0] = 0;
                }
            } else if (!adding && tab == 0) {
                if (my >= 32 && my < 32 + nfeeds * 12) {
                    int row = (my - 32) / 12;
                    if (row == f_sel) open_feed(row); else f_sel = row;
                } else if (my >= 108 && my < 120) {
                    if (mx < 63) open_feed(f_sel);
                    else if (mx < 107) {
                        char cmd[10]; int l = 0;
                        cmd[0] = 'X'; cmd[1] = ' '; fmt_int(cmd + 2, f_sel);
                        while (cmd[l]) l++; cmd[l++] = '\n'; cmd[l] = 0;
                        pod_send(cmd);
                    }
                }
            } else if (!adding && tab == 1) {
                if (my >= 32 && my < 32 + nitems * 12) {
                    int row = (my - 32) / 12;
                    if (row == i_sel) read_item(row); else i_sel = row;
                } else if (my >= 108 && my < 120) {
                    if (mx < 57) read_item(i_sel);
                    else if (mx < 122) play_item(i_sel);
                    else tab = 0;
                }
            } else if (!adding && tab == 2 && my >= 108 && my < 120) {
                if (mx < 60) tab = 1;
                else if (has_audio) { if (playing) set_audio(0); else play_item(i_sel); }
            }
        }
        render();
        input.status = (unsigned char)(APP_ST_DIRTY | APP_ST_WANT_TICK);
        __yield();
    }
    return 0;
}
