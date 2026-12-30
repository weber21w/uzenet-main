/*
 * UzeNetIRC — Full RFC 1459 / 2812 IRC Engine, Command Processor & Controller/KB UX
 * All literal strings kept in PROGMEM (PSTR / snprintf_P / irc_stricmp_P) to
 * preserve ATmega644 4 KiB SRAM.
 */
#include <avr/pgmspace.h>
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <uzebox.h>
#include "irc_config.h"
#include "irc_spiram.h"
#include "irc_net.h"
#include "irc_ui.h"
#include "irc_proto.h"

/* Built-in 7 Server Bookmarks (PROGMEM) */
const irc_bookmark_t g_default_servers[IRC_MAX_BOOKMARKS] PROGMEM = {
    { "UzeNet IRC",  "uzenet.us",       6667u, "#uzebox" },
    { "Libera.Chat", "irc.libera.chat", 6667u, "#uzebox" },
    { "OFTC",        "irc.oftc.net",    6667u, "#uzebox" },
    { "EFnet",       "irc.efnet.org",   6667u, "#uzebox" },
    { "Rizon",       "irc.rizon.net",   6667u, "#uzebox" },
    { "Localhost",   "127.0.0.1",       6667u, "#uzebox" },
    { "Custom Host", "uzenet.us",       6667u, "#uzebox" }
};

#define IRC_RX_LINE_MAX 160u
static char     rx_line[IRC_RX_LINE_MAX + 1u];
static uint8_t  rx_len = 0u;

static uint16_t ping_sec_cnt = 0u;
static uint8_t  ping_waiting = 0u;
static uint16_t ping_frames  = 0u;
static uint8_t  frame_div    = 0u;
static uint8_t  nick_try_cnt = 0u;
static uint8_t  names_clearing[IRC_MAX_WINDOWS];

static char     tab_pfx[16];
static uint8_t  tab_pfx_len  = 0u;
static uint8_t  tab_word_pos = 0u;
static uint8_t  tab_match_i  = 0u;

static uint16_t parse_u16(const char **pp) {
    uint16_t v = 0u;
    const char *p = *pp;
    while (*p >= '0' && *p <= '9') { v = (uint16_t)(v * 10u + (uint8_t)(*p - '0')); p++; }
    *pp = p;
    return v;
}

static void send_irc_line(const char *line) __attribute__((noinline));
static void send_irc_line(const char *line) {
    IrcNetSendStr(line);
    IrcNetSendStr_P(PSTR("\r\n"));
}

static void send_irc_line_P(PGM_P line_p) __attribute__((noinline));
static void send_irc_line_P(PGM_P line_p) {
    IrcNetSendStr_P(line_p);
    IrcNetSendStr_P(PSTR("\r\n"));
}

static void send_irc_2(PGM_P cmd_p, const char *arg) __attribute__((noinline));
static void send_irc_2(PGM_P cmd_p, const char *arg) {
    IrcNetSendStr_P(cmd_p);
    IrcNetSendStr(arg);
    IrcNetSendStr_P(PSTR("\r\n"));
}

static void send_irc_3(PGM_P cmd_p, const char *a, PGM_P mid_p, const char *b) __attribute__((noinline));
static void send_irc_3(PGM_P cmd_p, const char *a, PGM_P mid_p, const char *b) {
    IrcNetSendStr_P(cmd_p);
    IrcNetSendStr(a);
    IrcNetSendStr_P(mid_p);
    IrcNetSendStr(b);
    IrcNetSendStr_P(PSTR("\r\n"));
}

static void sanitize_irc_text(const char *in, char *out, uint8_t cap) {
    uint8_t o = 0u;
    while (*in && o < (uint8_t)(cap - 1u)) {
        uint8_t c = (uint8_t)*in++;
        if (c == 0x03u) {
            if (isdigit((uint8_t)*in)) { in++; if (isdigit((uint8_t)*in)) in++; }
            if (*in == ',' && isdigit((uint8_t)in[1])) {
                in += 2;
                if (isdigit((uint8_t)*in)) in++;
            }
        } else if (c == 0x02u || c == 0x0Fu || c == 0x16u || c == 0x1Du || c == 0x1Fu) {
            continue;
        } else if (c >= 0x20u && c <= 0x7Eu) {
            out[o++] = (char)c;
        } else if (c >= 0xC0u) {
            while (((uint8_t)*in & 0xC0u) == 0x80u) in++;
            out[o++] = '?';
        }
    }
    out[o] = 0;
}

static void win_set_topic(uint8_t w, const char *raw_topic, char *out_clean, uint8_t out_cap) __attribute__((noinline));
static void win_set_topic(uint8_t w, const char *raw_topic, char *out_clean, uint8_t out_cap) {
    irc_win_meta_t m;
    IrcWinGetMeta(w, &m);
    sanitize_irc_text(raw_topic, m.topic, sizeof(m.topic));
    IrcWinSetMeta(w, &m);
    if (out_clean && out_cap) {
        strncpy(out_clean, m.topic, (size_t)(out_cap - 1u));
        out_clean[out_cap - 1u] = 0;
    }
}

static void win_set_modes(uint8_t w, const char *modes) __attribute__((noinline));
static void win_set_modes(uint8_t w, const char *modes) {
    irc_win_meta_t m;
    IrcWinGetMeta(w, &m);
    strncpy(m.modes, modes, sizeof(m.modes) - 1u);
    m.modes[sizeof(m.modes) - 1u] = 0;
    IrcWinSetMeta(w, &m);
}

static void win_get_name(uint8_t w, char *out, uint8_t cap) __attribute__((noinline));
static void win_get_name(uint8_t w, char *out, uint8_t cap) {
    irc_win_meta_t m;
    IrcWinGetMeta(w, &m);
    strncpy(out, m.name, (size_t)(cap - 1u));
    out[cap - 1u] = 0;
}

static void win_get_topic(uint8_t w, char *out, uint8_t cap) __attribute__((noinline));
static void win_get_topic(uint8_t w, char *out, uint8_t cap) {
    irc_win_meta_t m;
    IrcWinGetMeta(w, &m);
    strncpy(out, m.topic, (size_t)(cap - 1u));
    out[cap - 1u] = 0;
}

/* Streaming mIRC sanitizer + word-wrap directly into an 82 B line buffer (no 180 B stack temp!) */
static uint8_t next_clean_char(const char **pp) {
    const char *p = *pp;
    while (*p) {
        uint8_t c = (uint8_t)*p++;
        if (c == 0x03u) {
            if (*p >= '0' && *p <= '9') { p++; if (*p >= '0' && *p <= '9') p++; }
            if (*p == ',') { p++; if (*p >= '0' && *p <= '9') { p++; if (*p >= '0' && *p <= '9') p++; } }
            continue;
        }
        if (c == 0x02u || c == 0x0Fu || c == 0x16u || c == 0x1Du || c == 0x1Fu || c < 32u) continue;
        *pp = p;
        return (c < 127u) ? c : '?';
    }
    *pp = p;
    return 0u;
}

void IrcProtoPrint(uint8_t win, uint8_t style, const char *text) {
    if (win >= IRC_MAX_WINDOWS || g_wins[win].type == WTYPE_UNUSED) win = 0u;
    uint8_t max_w = (g_cfg.show_nickbar && g_wins[win].type == WTYPE_CHAN)
                    ? (uint8_t)(IRC_CHAT_W_SPLIT - 1u) : IRC_CHAT_W_FULL;

    char line[82];
    uint8_t ts_len = 0u;
    if (g_cfg.timestamps) {
        line[0] = '[';
        line[1] = (char)('0' + (g_clk_hour / 10u));
        line[2] = (char)('0' + (g_clk_hour % 10u));
        line[3] = ':';
        line[4] = (char)('0' + (g_clk_min / 10u));
        line[5] = (char)('0' + (g_clk_min % 10u));
        line[6] = ']';
        line[7] = ' ';
        ts_len = 8u;
    }

    const char *p = text;
    uint8_t first = 1u;
    do {
        uint8_t pos = first ? ts_len : (g_cfg.timestamps ? 8u : 2u);
        if (!first) memset(line, ' ', pos);
        uint8_t room = (max_w > pos) ? (uint8_t)(max_w - pos) : 1u;
        uint8_t take = 0u;
        const char *last_sp_src = NULL;
        uint8_t last_sp_len = 0u;
        const char *q = p;
        while (take < room) {
            const char *prev_q = q;
            uint8_t ch = next_clean_char(&q);
            if (!ch) break;
            if (ch == ' ') { last_sp_src = q; last_sp_len = take; }
            line[pos + take] = (char)ch;
            take++;
            (void)prev_q;
        }
        /* Check if more text follows and backtrack to last space if mid-word */
        const char *peek = q;
        if (next_clean_char(&peek) && last_sp_src && last_sp_len > (uint8_t)(room >> 1)) {
            take = last_sp_len;
            p = last_sp_src;
        } else {
            p = q;
        }
        IrcWinAppendRaw(win, style, first ? 0u : 1u, line, (uint8_t)(pos + take));
        while (*p == ' ') p++;
        first = 0u;
    } while (*p);
}

void IrcProtoPrint_P(uint8_t win, uint8_t style, const char *text_pgm) {
    char buf[84];
    strncpy_P(buf, text_pgm, sizeof(buf) - 1u);
    buf[sizeof(buf) - 1u] = 0;
    IrcProtoPrint(win, style, buf);
}

void IrcProtoLoadDefaults(void) {
    memset(&g_cfg, 0, sizeof(g_cfg));
    g_cfg.magic        = IRC_CFG_MAGIC;
    g_cfg.version      = 1u;
    g_cfg.theme        = 0u;
    g_cfg.timestamps   = 1u;
    g_cfg.sound_on     = 1u;
    g_cfg.show_nickbar = 1u;
    g_cfg.auto_connect = 0u;
    g_cfg.sel_server   = 0u;
    g_cfg.hub_port     = 19991u;
    strcpy_P(g_cfg.nick, PSTR("UzeUser"));
    strcpy_P(g_cfg.alt_nick, PSTR("UzeUser_"));
    strcpy_P(g_cfg.realname, PSTR("Uzebox UzeNetIRC"));
    strcpy_P(g_cfg.auto_chan, PSTR("#uzebox"));
    strcpy_P(g_cfg.cur_host, PSTR("uzenet.us"));
    g_cfg.cur_port = 6667u;
}

void IrcProtoInit(void) {
    rx_len = 0u;
    ping_sec_cnt = 0u;
    ping_waiting = 0u;
    g_lag_ms = 0u;
    g_input_len = g_input_cur = 0u;
    g_input[0] = 0;
    g_ignore_count = 0u;
    g_hl_count = 0u;
    memset(names_clearing, 0, sizeof(names_clearing));
}

void IrcProtoConnectHost(const char *host, uint16_t port, const char *auto_chan) {
    if (host != g_cfg.cur_host) {
        strncpy(g_cfg.cur_host, host, sizeof(g_cfg.cur_host) - 1u);
        g_cfg.cur_host[sizeof(g_cfg.cur_host) - 1u] = 0;
    }
    g_cfg.cur_port = port ? port : 6667u;
    if (auto_chan && auto_chan[0] && auto_chan != g_cfg.auto_chan) {
        strncpy(g_cfg.auto_chan, auto_chan, sizeof(g_cfg.auto_chan) - 1u);
        g_cfg.auto_chan[sizeof(g_cfg.auto_chan) - 1u] = 0;
    }
    if (!g_coproc_ok) {
        IrcProtoPrint_P(0u, LSTYLE_ERROR, PSTR("* No UzeNet coprocessor detected."));
        IrcUiSfx(SFX_BEEP_ERR);
        return;
    }
    {
        char msg[58];
        snprintf_P(msg, sizeof(msg), PSTR("* Dialing %s:%u via UMX1..."),
                   g_cfg.cur_host, (unsigned)g_cfg.cur_port);
        IrcProtoPrint(0u, LSTYLE_SERVER, msg);
    }
    rx_len = 0u;
    nick_try_cnt = 0u;
    ping_waiting = 0u;
    g_conn_state = g_hub_ok ? CONN_TCP_DIAL : CONN_HUB_WAIT;
    IrcNetTcpOpen(g_cfg.cur_host, g_cfg.cur_port);
    g_ui_dirty |= DIRTY_TABS | DIRTY_STATUS;
}

void IrcProtoConnectBookmark(uint8_t idx) {
    if (idx >= IRC_MAX_BOOKMARKS) return;
    g_cfg.sel_server = idx;
    if (idx == 6u) { IrcProtoConnectHost(g_cfg.cur_host, g_cfg.cur_port, g_cfg.auto_chan); return; }
    strncpy_P(g_cfg.cur_host, g_default_servers[idx].host, sizeof(g_cfg.cur_host) - 1u);
    g_cfg.cur_host[sizeof(g_cfg.cur_host) - 1u] = 0;
    strncpy_P(g_cfg.auto_chan, g_default_servers[idx].auto_chan, sizeof(g_cfg.auto_chan) - 1u);
    g_cfg.auto_chan[sizeof(g_cfg.auto_chan) - 1u] = 0;
    uint16_t port = pgm_read_word(&g_default_servers[idx].port);
    IrcProtoConnectHost(g_cfg.cur_host, port, g_cfg.auto_chan);
}

void IrcProtoDisconnect(const char *reason) {
    if (g_conn_state == CONN_ONLINE || g_conn_state == CONN_REGISTER) {
        if (reason && reason[0]) send_irc_2(PSTR("QUIT :"), reason);
        else send_irc_line_P(PSTR("QUIT :UzeNetIRC"));
    }
    IrcNetTcpClose();
    g_conn_state = CONN_OFFLINE;
    ping_waiting = 0u;
    g_lag_ms = 0u;
    IrcProtoPrint_P(0u, LSTYLE_SERVER, PSTR("* Disconnected from IRC."));
    g_ui_dirty |= DIRTY_TABS | DIRTY_STATUS;
}

void IrcProtoOnTcpConnected(void) {
    g_conn_state = CONN_REGISTER;
    IrcProtoPrint_P(0u, LSTYLE_TOPIC, PSTR("* TCP connected! Registering NICK/USER..."));
    send_irc_2(PSTR("NICK "), g_cfg.nick);
    char uline[80];
    snprintf_P(uline, sizeof(uline), PSTR("USER %s 0 * :%s"), g_cfg.nick, g_cfg.realname);
    send_irc_line(uline);
    g_ui_dirty |= DIRTY_TABS | DIRTY_STATUS;
}

void IrcProtoOnTcpClosed(void) {
    if (g_conn_state == CONN_OFFLINE) return;
    g_conn_state = CONN_OFFLINE;
    ping_waiting = 0u;
    g_lag_ms = 0u;
    IrcProtoPrint_P(0u, LSTYLE_ERROR, PSTR("* Connection closed by remote host."));
    IrcUiSfx(SFX_BEEP_ERR);
    g_ui_dirty |= DIRTY_TABS | DIRTY_STATUS;
}

static void handle_irc_line(char *line) {
    if (!line[0]) return;
    if (irc_strnicmp_P(line, PSTR("PING "), 5u) == 0) {
        send_irc_2(PSTR("PONG "), line + 5);
        return;
    }

    char *p = line;
    char src_nick[18];
    src_nick[0] = 0;
    if (*p == ':') {
        p++;
        const char *pfx = p;
        while (*p && *p != ' ') p++;
        uint8_t ni = 0u;
        while (pfx < p && *pfx != '!' && *pfx != '@' && ni < (uint8_t)(sizeof(src_nick) - 1u))
            src_nick[ni++] = *pfx++;
        src_nick[ni] = 0;
        while (*p == ' ') p++;
    }

    char cmd[12];
    {
        uint8_t i = 0u;
        while (*p && *p != ' ' && i < (uint8_t)(sizeof(cmd) - 1u)) cmd[i++] = *p++;
        cmd[i] = 0;
        while (*p == ' ') p++;
    }

    char *params[7];
    uint8_t npar = 0u;
    while (*p && npar < 7u) {
        if (*p == ':') { params[npar++] = p + 1; break; }
        params[npar++] = p;
        while (*p && *p != ' ') p++;
        if (*p == ' ') { *p++ = 0; while (*p == ' ') p++; }
    }

    /* Single shared formatting buffer across ALL branches (prevents AVR stack bloat!) */
    char fbuf[128];

    if (isdigit((uint8_t)cmd[0]) && isdigit((uint8_t)cmd[1]) && isdigit((uint8_t)cmd[2]) && !cmd[3]) {
        uint16_t num = (uint16_t)((cmd[0] - '0') * 100 + (cmd[1] - '0') * 10 + (cmd[2] - '0'));
        const char *trail = (npar > 0u) ? params[npar - 1u] : "";

        if (num == 1u) {
            g_conn_state = CONN_ONLINE;
            if (npar >= 1u && params[0][0]) strncpy(g_cfg.nick, params[0], sizeof(g_cfg.nick) - 1u);
            IrcProtoPrint(0u, LSTYLE_TOPIC, trail);
            IrcUiSfx(SFX_BEEP_CONN);
            if (g_cfg.auto_chan[0]) send_irc_2(PSTR("JOIN "), g_cfg.auto_chan);
            g_ui_dirty |= DIRTY_TABS | DIRTY_STATUS;
            return;
        }
        if (num == 433u) {
            if (nick_try_cnt == 0u && g_cfg.alt_nick[0] && irc_stricmp(g_cfg.nick, g_cfg.alt_nick) != 0) {
                strncpy(g_cfg.nick, g_cfg.alt_nick, sizeof(g_cfg.nick) - 1u);
            } else {
                uint8_t l = (uint8_t)strlen(g_cfg.nick);
                if (l < 14u) { g_cfg.nick[l] = '_'; g_cfg.nick[l + 1u] = 0; }
                else g_cfg.nick[l - 1u] = (char)('0' + (nick_try_cnt % 10u));
            }
            nick_try_cnt++;
            send_irc_2(PSTR("NICK "), g_cfg.nick);
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* Nick in use, trying %s..."), g_cfg.nick);
            IrcProtoPrint(0u, LSTYLE_NOTICE, fbuf);
            g_ui_dirty |= DIRTY_STATUS;
            return;
        }
        if (num == 332u && npar >= 3u) {
            int8_t w = IrcWinFind(params[1]);
            if (w > 0) {
                win_set_topic((uint8_t)w, params[2], NULL, 0u);
                snprintf_P(fbuf, sizeof(fbuf), PSTR("* Topic for %s: %s"), params[1], params[2]);
                IrcProtoPrint((uint8_t)w, LSTYLE_TOPIC, fbuf);
                if ((uint8_t)w == g_cur_win) g_ui_dirty |= DIRTY_TOP;
            }
            return;
        }
        if (num == 331u && npar >= 2u) {
            int8_t w = IrcWinFind(params[1]);
            IrcProtoPrint_P((w >= 0) ? (uint8_t)w : 0u, LSTYLE_SERVER, PSTR("* No topic is set."));
            return;
        }
        if (num == 353u && npar >= 4u) {
            int8_t w = IrcWinFind(params[2]);
            if (w > 0) {
                if (!names_clearing[w]) { IrcNickClear((uint8_t)w); names_clearing[w] = 1u; }
                char *np = params[3];
                while (*np) {
                    while (*np == ' ') np++;
                    if (!*np) break;
                    char pfx = ' ';
                    if (*np == '~' || *np == '&' || *np == '@' || *np == '%' || *np == '+') pfx = *np++;
                    uint8_t ni = 0u;
                    while (*np && *np != ' ' && ni < 15u) fbuf[ni++] = *np++;
                    fbuf[ni] = 0;
                    if (ni) IrcNickAdd((uint8_t)w, pfx, fbuf);
                }
            }
            return;
        }
        if (num == 366u && npar >= 2u) {
            int8_t w = IrcWinFind(params[1]);
            if (w > 0) {
                names_clearing[w] = 0u;
                snprintf_P(fbuf, sizeof(fbuf), PSTR("* Users in %s: %u"), params[1], (unsigned)g_wins[w].nick_count);
                IrcProtoPrint((uint8_t)w, LSTYLE_SERVER, fbuf);
            }
            return;
        }
        if (num == 321u) { IrcListClear(); IrcProtoPrint_P(0u, LSTYLE_SERVER, PSTR("* Fetching /LIST...")); return; }
        if (num == 322u && npar >= 4u) {
            sanitize_irc_text(params[3], fbuf, 40u);
            IrcListAdd(params[1], (uint16_t)atoi(params[2]), fbuf);
            if (g_overlay == OVL_CHANLIST) g_ui_dirty |= DIRTY_CHAT;
            return;
        }
        if (num == 323u) {
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* /LIST done: %u channels cached (F4/Sel)."), (unsigned)g_list_count);
            IrcProtoPrint(0u, LSTYLE_TOPIC, fbuf);
            if (g_overlay == OVL_CHANLIST) g_ui_dirty |= DIRTY_CHAT;
            return;
        }
        if (num == 311u && npar >= 6u) {
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* [WHOIS %s] %s@%s (%s)"), params[1], params[2], params[3], params[5]);
            IrcProtoPrint(g_cur_win, LSTYLE_TOPIC, fbuf);
            return;
        }
        if (num == 319u && npar >= 3u) {
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* [WHOIS %s] Chans: %s"), params[1], params[2]);
            IrcProtoPrint(g_cur_win, LSTYLE_SERVER, fbuf);
            return;
        }
        if (num == 312u && npar >= 4u) {
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* [WHOIS %s] Srv: %s (%s)"), params[1], params[2], params[3]);
            IrcProtoPrint(g_cur_win, LSTYLE_SERVER, fbuf);
            return;
        }
        if (num == 318u) return;
        if (num == 324u && npar >= 3u) {
            int8_t w = IrcWinFind(params[1]);
            if (w > 0) {
                win_set_modes((uint8_t)w, params[2]);
                if ((uint8_t)w == g_cur_win) g_ui_dirty |= DIRTY_STATUS;
            }
            return;
        }
        if (num >= 400u) {
            snprintf_P(fbuf, sizeof(fbuf), PSTR("! [%u] %s %s"), (unsigned)num,
                       (npar >= 2u && params[1] != trail) ? params[1] : "", trail);
            IrcProtoPrint(g_cur_win, LSTYLE_ERROR, fbuf);
            IrcUiSfx(SFX_BEEP_ERR);
            return;
        }
        if (trail[0]) IrcProtoPrint(0u, LSTYLE_SERVER, trail);
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("PONG")) == 0) {
        if (ping_waiting) { ping_waiting = 0u; g_lag_ms = (uint16_t)(ping_frames * 17u); g_ui_dirty |= DIRTY_STATUS; }
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("PRIVMSG")) == 0 && npar >= 2u) {
        if (IrcIgnoreCheck(src_nick)) return;
        const char *target = params[0];
        char *msg          = params[1];
        uint8_t is_pm = (target[0] != '#' && target[0] != '&');
        int8_t w = is_pm ? IrcWinOpen(src_nick, WTYPE_QUERY) : IrcWinOpen(target, WTYPE_CHAN);
        if (w < 0) w = 0;

        if (msg[0] == 0x01u) {
            msg++;
            uint8_t cl = (uint8_t)strlen(msg);
            if (cl && msg[cl - 1u] == 0x01u) msg[cl - 1u] = 0;

            if (irc_strnicmp_P(msg, PSTR("ACTION "), 7u) == 0) {
                snprintf_P(fbuf, sizeof(fbuf), PSTR("* %s %s"), src_nick, msg + 7);
                uint8_t hl = IrcHlCheck(msg + 7);
                IrcProtoPrint((uint8_t)w, hl ? LSTYLE_HIGHLIGHT : LSTYLE_ACTION, fbuf);
                if (hl) IrcUiSfx(SFX_BEEP_MENTION);
            } else if (irc_strnicmp_P(msg, PSTR("VERSION"), 7u) == 0) {
                strcpy_P(fbuf, PSTR("\001VERSION UzeNetIRC " IRC_APP_VERSION " (Uzebox Mode80+128K+Coproc)\001"));
                send_irc_3(PSTR("NOTICE "), src_nick, PSTR(" :"), fbuf);
            } else if (irc_strnicmp_P(msg, PSTR("PING"), 4u) == 0) {
                snprintf_P(fbuf, sizeof(fbuf), PSTR("\001%s\001"), msg);
                send_irc_3(PSTR("NOTICE "), src_nick, PSTR(" :"), fbuf);
            } else if (irc_strnicmp_P(msg, PSTR("TIME"), 4u) == 0) {
                snprintf_P(fbuf, sizeof(fbuf), PSTR("\001TIME %02u:%02u:%02u UTC\001"),
                           (unsigned)g_clk_hour, (unsigned)g_clk_min, (unsigned)g_clk_sec);
                send_irc_3(PSTR("NOTICE "), src_nick, PSTR(" :"), fbuf);
            }
            return;
        }

        uint8_t hl = (!is_pm && IrcHlCheck(msg));
        uint8_t style = is_pm ? LSTYLE_PM : (hl ? LSTYLE_HIGHLIGHT : LSTYLE_NORMAL);
        snprintf_P(fbuf, sizeof(fbuf), PSTR("<%s> %s"), src_nick, msg);
        IrcProtoPrint((uint8_t)w, style, fbuf);
        if (hl) IrcUiSfx(SFX_BEEP_MENTION);
        else if (is_pm) IrcUiSfx(SFX_BEEP_PM);
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("NOTICE")) == 0 && npar >= 2u) {
        if (src_nick[0] && IrcIgnoreCheck(src_nick)) return;
        int8_t w = (params[0][0] == '#') ? IrcWinFind(params[0]) : (int8_t)g_cur_win;
        if (w < 0) w = 0;
        snprintf_P(fbuf, sizeof(fbuf), PSTR("-%s- %s"), src_nick[0] ? src_nick : "*", params[1]);
        IrcProtoPrint((uint8_t)w, LSTYLE_NOTICE, fbuf);
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("JOIN")) == 0 && npar >= 1u) {
        int8_t w = IrcWinOpen(params[0], WTYPE_CHAN);
        if (w > 0) {
            IrcNickAdd((uint8_t)w, ' ', src_nick);
            snprintf_P(fbuf, sizeof(fbuf), PSTR("--> %s joined %s"), src_nick, params[0]);
            IrcProtoPrint((uint8_t)w, LSTYLE_JOINPART, fbuf);
            if (irc_stricmp(src_nick, g_cfg.nick) == 0) {
                IrcProtoSwitchWin((uint8_t)w);
                send_irc_2(PSTR("MODE "), params[0]);
            }
        }
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("PART")) == 0 && npar >= 1u) {
        int8_t w = IrcWinFind(params[0]);
        if (w > 0) {
            if (irc_stricmp(src_nick, g_cfg.nick) == 0) {
                IrcWinClose((uint8_t)w);
            } else {
                IrcNickRemove((uint8_t)w, src_nick);
                snprintf_P(fbuf, sizeof(fbuf), PSTR("<-- %s left %s (%s)"), src_nick, params[0],
                           (npar >= 2u) ? params[1] : "");
                IrcProtoPrint((uint8_t)w, LSTYLE_JOINPART, fbuf);
            }
        }
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("QUIT")) == 0) {
        snprintf_P(fbuf, sizeof(fbuf), PSTR("<-- %s quit (%s)"), src_nick, (npar >= 1u) ? params[0] : "");
        for (uint8_t w = 1u; w < IRC_MAX_WINDOWS; w++) {
            if (g_wins[w].type != WTYPE_CHAN) continue;
            uint8_t prev = g_wins[w].nick_count;
            IrcNickRemove(w, src_nick);
            if (g_wins[w].nick_count < prev) IrcProtoPrint(w, LSTYLE_JOINPART, fbuf);
        }
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("NICK")) == 0 && npar >= 1u) {
        snprintf_P(fbuf, sizeof(fbuf), PSTR("* %s is now %s"), src_nick, params[0]);
        if (irc_stricmp(src_nick, g_cfg.nick) == 0) {
            strncpy(g_cfg.nick, params[0], sizeof(g_cfg.nick) - 1u);
            g_ui_dirty |= DIRTY_STATUS;
        }
        IrcNickRenameAll(src_nick, params[0]);
        IrcProtoPrint(g_cur_win, LSTYLE_JOINPART, fbuf);
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("TOPIC")) == 0 && npar >= 2u) {
        int8_t w = IrcWinFind(params[0]);
        if (w > 0) {
            win_set_topic((uint8_t)w, params[1], NULL, 0u);
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* %s set topic: %s"), src_nick, params[1]);
            IrcProtoPrint((uint8_t)w, LSTYLE_TOPIC, fbuf);
            if ((uint8_t)w == g_cur_win) g_ui_dirty |= DIRTY_TOP;
        }
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("KICK")) == 0 && npar >= 2u) {
        int8_t w = IrcWinFind(params[0]);
        if (w > 0) {
            snprintf_P(fbuf, sizeof(fbuf), PSTR("! %s kicked %s (%s)"), src_nick, params[1],
                       (npar >= 3u) ? params[2] : "");
            IrcProtoPrint((uint8_t)w, LSTYLE_ERROR, fbuf);
            IrcNickRemove((uint8_t)w, params[1]);
            if (irc_stricmp(params[1], g_cfg.nick) == 0) IrcUiSfx(SFX_BEEP_ERR);
        }
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("MODE")) == 0 && npar >= 2u) {
        int8_t w = IrcWinFind(params[0]);
        if (w > 0) {
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* %s mode %s %s"), src_nick, params[1],
                       (npar >= 3u) ? params[2] : "");
            IrcProtoPrint((uint8_t)w, LSTYLE_JOINPART, fbuf);
            uint8_t add = 1u, ai = 2u;
            for (const char *mp = params[1]; *mp; mp++) {
                if (*mp == '+') add = 1u;
                else if (*mp == '-') add = 0u;
                else if ((*mp == 'o' || *mp == 'v' || *mp == 'h') && ai < npar) {
                    char pfx = (*mp == 'o') ? '@' : ((*mp == 'h') ? '%' : '+');
                    IrcNickSetPrefix((uint8_t)w, params[ai++], pfx, add);
                }
            }
        }
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("INVITE")) == 0 && npar >= 2u) {
        snprintf_P(fbuf, sizeof(fbuf), PSTR("* %s invited you to %s"), src_nick, params[1]);
        IrcProtoPrint(g_cur_win, LSTYLE_HIGHLIGHT, fbuf);
        IrcUiSfx(SFX_BEEP_MENTION);
        return;
    }

    if (irc_stricmp_P(cmd, PSTR("ERROR")) == 0 && npar >= 1u) {
        IrcProtoPrint(0u, LSTYLE_ERROR, params[0]);
        IrcUiSfx(SFX_BEEP_ERR);
    }
}

void IrcProtoTick(void) {
    uint8_t budget = 128u;
    while (budget-- && IrcRxAvail() > 0u) {
        char c = (char)IrcRxPopByte();
        if (c == '\r') continue;
        if (c == '\n') {
            rx_line[rx_len] = 0;
            handle_irc_line(rx_line);
            rx_len = 0u;
        } else if (rx_len < IRC_RX_LINE_MAX) {
            rx_line[rx_len++] = c;
        }
    }

    if (ping_waiting) ping_frames++;

    if (++frame_div >= 60u) {
        frame_div = 0u;
        if (++g_clk_sec >= 60u) {
            g_clk_sec = 0u;
            if (++g_clk_min >= 60u) {
                g_clk_min = 0u;
                if (++g_clk_hour >= 24u) g_clk_hour = 0u;
            }
            g_ui_dirty |= DIRTY_TOP;
            if (g_hub_ok && !g_clk_synced) IrcNetRequestTime();
        }
        if (g_conn_state == CONN_ONLINE && ++ping_sec_cnt >= 30u) {
            ping_sec_cnt = 0u;
            ping_waiting = 1u;
            ping_frames  = 0u;
            send_irc_line_P(PSTR("PING :uzenetirc"));
        }
    }
}

void IrcProtoSwitchWin(uint8_t win) {
    if (win >= IRC_MAX_WINDOWS || g_wins[win].type == WTYPE_UNUSED) return;
    g_cur_win = win;
    g_wins[win].unread = 0u;
    g_nick_focus = 0u;
    g_nick_sel = 0u;
    g_ui_dirty |= DIRTY_TOP | DIRTY_TABS | DIRTY_CHAT | DIRTY_STATUS | DIRTY_HINT;
}

void IrcProtoStepWin(int8_t delta) {
    uint8_t w = g_cur_win;
    for (uint8_t k = 0u; k < IRC_MAX_WINDOWS; k++) {
        w = (uint8_t)((w + IRC_MAX_WINDOWS + delta) % IRC_MAX_WINDOWS);
        if (g_wins[w].type != WTYPE_UNUSED) { IrcProtoSwitchWin(w); return; }
    }
}

static void reset_tab(void) { tab_pfx_len = 0u; tab_match_i = 0u; }

void IrcProtoInputChar(char c) {
    if ((uint8_t)c < 32u || (uint8_t)c > 126u || g_input_len >= IRC_INPUT_MAX) return;
    reset_tab();
    memmove(&g_input[g_input_cur + 1u], &g_input[g_input_cur], (size_t)(g_input_len - g_input_cur + 1u));
    g_input[g_input_cur++] = c;
    g_input_len++;
    g_ui_dirty |= DIRTY_INPUT;
}

void IrcProtoInputBksp(void) {
    if (g_input_cur == 0u) return;
    reset_tab();
    memmove(&g_input[g_input_cur - 1u], &g_input[g_input_cur], (size_t)(g_input_len - g_input_cur + 1u));
    g_input_cur--;
    g_input_len--;
    g_ui_dirty |= DIRTY_INPUT;
}

void IrcProtoInputDel(void) {
    if (g_input_cur >= g_input_len) return;
    reset_tab();
    memmove(&g_input[g_input_cur], &g_input[g_input_cur + 1u], (size_t)(g_input_len - g_input_cur));
    g_input_len--;
    g_ui_dirty |= DIRTY_INPUT;
}

void IrcProtoTabComplete(void) {
    if (g_input_cur == 0u) return;
    if (tab_pfx_len == 0u) {
        uint8_t s = g_input_cur;
        while (s > 0u && g_input[s - 1u] != ' ') s--;
        uint8_t l = (uint8_t)(g_input_cur - s);
        if (l == 0u || l >= sizeof(tab_pfx)) return;
        memcpy(tab_pfx, g_input + s, l);
        tab_pfx[l] = 0;
        tab_pfx_len = l;
        tab_word_pos = s;
        tab_match_i = 0u;
    }

    char match[20];
    uint8_t found = 0u;
    if (tab_pfx[0] == '/' && tab_word_pos == 0u) {
        static const char cmds[][10] PROGMEM = {
            "/connect", "/server", "/nick", "/join", "/part", "/msg",
            "/query", "/notice", "/me", "/topic", "/names", "/whois",
            "/mode", "/kick", "/invite", "/away", "/list", "/ignore",
            "/clear", "/close", "/theme", "/hub", "/save", "/quit", "/help"
        };
        uint8_t seen = 0u;
        for (uint8_t i = 0u; i < (uint8_t)(sizeof(cmds) / sizeof(cmds[0])); i++) {
            if (irc_strnicmp_P(tab_pfx, cmds[i], tab_pfx_len) == 0) {
                if (seen == tab_match_i) { strcpy_P(match, cmds[i]); found = 1u; break; }
                seen++;
            }
        }
        if (!found && tab_match_i > 0u) { tab_match_i = 0u; IrcProtoTabComplete(); return; }
    } else if (g_wins[g_cur_win].type == WTYPE_CHAN) {
        found = IrcNickComplete(g_cur_win, tab_pfx, tab_pfx_len, tab_match_i, match);
        if (!found && tab_match_i > 0u) {
            tab_match_i = 0u;
            found = IrcNickComplete(g_cur_win, tab_pfx, tab_pfx_len, 0u, match);
        }
    }

    if (found) {
        tab_match_i++;
        uint8_t mlen = (uint8_t)strlen(match);
        char rep[24];
        strcpy(rep, match);
        if (tab_word_pos == 0u && tab_pfx[0] != '/') { rep[mlen++] = ':'; rep[mlen++] = ' '; }
        else { rep[mlen++] = ' '; }
        rep[mlen] = 0;

        uint8_t tail_len = (uint8_t)(g_input_len - g_input_cur);
        if ((uint16_t)tab_word_pos + mlen + tail_len <= IRC_INPUT_MAX) {
            memmove(g_input + tab_word_pos + mlen, g_input + g_input_cur, (size_t)(tail_len + 1u));
            memcpy(g_input + tab_word_pos, rep, mlen);
            g_input_cur = (uint8_t)(tab_word_pos + mlen);
            g_input_len = (uint8_t)(g_input_cur + tail_len);
            g_ui_dirty |= DIRTY_INPUT;
        }
    }
}

static const char *skip_sp(const char *s) { while (*s == ' ') s++; return s; }

static uint8_t next_tok(const char **pp, char *dst, uint8_t cap) __attribute__((noinline));
static uint8_t next_tok(const char **pp, char *dst, uint8_t cap) {
    const char *p = skip_sp(*pp);
    uint8_t i = 0u;
    while (*p && *p != ' ' && i < (uint8_t)(cap - 1u)) dst[i++] = *p++;
    dst[i] = 0;
    *pp = skip_sp(p);
    return i;
}

static void exec_quick_cmd(uint8_t idx) __attribute__((noinline));
static void exec_quick_cmd(uint8_t idx) {
    g_overlay = OVL_NONE;
    switch (idx) {
        case 0u: g_overlay = OVL_SERVERS; g_ovl_sel = g_cfg.sel_server; break;
        case 1u: strcpy_P(g_input, PSTR("/join #uzebox")); g_input_len = 13u; IrcProtoSubmitInput(); break;
        case 2u:
            g_overlay = OVL_CHANLIST; g_ovl_sel = 0u; g_ovl_scroll = 0u;
            if (g_conn_state == CONN_ONLINE) send_irc_line_P(PSTR("LIST"));
            break;
        case 3u:
            if (g_wins[g_cur_win].type == WTYPE_CHAN && g_conn_state == CONN_ONLINE) {
                char nm[24]; win_get_name(g_cur_win, nm, sizeof(nm));
                send_irc_2(PSTR("NAMES "), nm);
            }
            break;
        case 4u: g_cfg.show_nickbar ^= 1u; g_nick_focus = 0u; break;
        case 5u: g_cfg.theme = (uint8_t)((g_cfg.theme + 1u) % IRC_NUM_THEMES); break;
        case 6u: g_cfg.timestamps ^= 1u; break;
        case 7u: g_cfg.sound_on ^= 1u; break;
        case 8u:
            if (IrcNetFlashSaveCfg(&g_cfg)) IrcProtoPrint_P(g_cur_win, LSTYLE_TOPIC, PSTR("* Saved config to ESP 4MiB Flash!"));
            else IrcProtoPrint_P(g_cur_win, LSTYLE_ERROR, PSTR("* Flash save unavailable."));
            break;
        case 9u: IrcProtoDisconnect(NULL); break;
        default: break;
    }
    g_ui_dirty |= DIRTY_ALL;
}

static void submit_input_body(const char *line) __attribute__((noinline));
static void submit_input_body(const char *line) {
    char cur_name[24];
    win_get_name(g_cur_win, cur_name, sizeof(cur_name));
    char fbuf[128];
    char arg1[36];

    if (line[0] != '/') {
        if (g_wins[g_cur_win].type == WTYPE_STATUS) {
            IrcProtoPrint_P(0u, LSTYLE_ERROR, PSTR("* Cannot chat in Status. Use /join #uzebox or press F2."));
            return;
        }
        snprintf_P(fbuf, sizeof(fbuf), PSTR("<%s> %s"), g_cfg.nick, line);
        IrcProtoPrint(g_cur_win, LSTYLE_SELF, fbuf);
        if (g_conn_state == CONN_ONLINE) {
            send_irc_3(PSTR("PRIVMSG "), cur_name, PSTR(" :"), line);
        }
        return;
    }

    const char *p = line + 1;
    char cmd[14];
    next_tok(&p, cmd, sizeof(cmd));

    if (irc_stricmp_P(cmd, PSTR("connect")) == 0 || irc_stricmp_P(cmd, PSTR("server")) == 0) {
        if (!next_tok(&p, arg1, sizeof(arg1))) {
            IrcProtoConnectHost(g_cfg.cur_host, g_cfg.cur_port, g_cfg.auto_chan);
            return;
        }
        char *colon = strchr(arg1, ':');
        uint16_t port = 6667u;
        if (colon) { *colon++ = 0; port = (uint16_t)atoi(colon); }
        IrcProtoConnectHost(arg1, port, g_cfg.auto_chan);
    } else if (irc_stricmp_P(cmd, PSTR("disconnect")) == 0 || irc_stricmp_P(cmd, PSTR("quit")) == 0) {
        IrcProtoDisconnect(*p ? p : NULL);
    } else if (irc_stricmp_P(cmd, PSTR("nick")) == 0) {
        if (next_tok(&p, arg1, 16u)) {
            if (g_conn_state == CONN_ONLINE || g_conn_state == CONN_REGISTER) {
                send_irc_2(PSTR("NICK "), arg1);
            } else {
                IrcNickRenameAll(g_cfg.nick, arg1);
                strcpy(g_cfg.nick, arg1);
                snprintf_P(fbuf, sizeof(fbuf), PSTR("* Nick set to %s"), arg1);
                IrcProtoPrint(g_cur_win, LSTYLE_TOPIC, fbuf);
                g_ui_dirty |= DIRTY_STATUS;
            }
        }
    } else if (irc_stricmp_P(cmd, PSTR("join")) == 0 || irc_stricmp_P(cmd, PSTR("j")) == 0) {
        if (next_tok(&p, arg1, 24u)) {
            if (arg1[0] != '#' && arg1[0] != '&') { memmove(arg1 + 1, arg1, 22u); arg1[0] = '#'; arg1[23] = 0; }
            if (g_conn_state == CONN_ONLINE) send_irc_2(PSTR("JOIN "), arg1);
            else IrcProtoPrint_P(g_cur_win, LSTYLE_ERROR, PSTR("* Not connected. Press F2 or /connect host:6667."));
        }
    } else if (irc_stricmp_P(cmd, PSTR("part")) == 0 || irc_stricmp_P(cmd, PSTR("leave")) == 0) {
        if (p[0] == '#') next_tok(&p, arg1, 24u);
        else strcpy(arg1, cur_name);
        if (arg1[0] == '#') {
            if (g_conn_state == CONN_ONLINE) {
                if (*p) send_irc_3(PSTR("PART "), arg1, PSTR(" :"), p);
                else send_irc_2(PSTR("PART "), arg1);
            }
            int8_t w = IrcWinFind(arg1);
            if (w > 0) IrcWinClose((uint8_t)w);
        }
    } else if (irc_stricmp_P(cmd, PSTR("msg")) == 0 || irc_stricmp_P(cmd, PSTR("query")) == 0) {
        if (next_tok(&p, arg1, 24u)) {
            int8_t w = IrcWinOpen(arg1, (arg1[0] == '#') ? WTYPE_CHAN : WTYPE_QUERY);
            if (w > 0) IrcProtoSwitchWin((uint8_t)w);
            if (*p && w >= 0) {
                snprintf_P(fbuf, sizeof(fbuf), PSTR("<%s> %s"), g_cfg.nick, p);
                IrcProtoPrint((uint8_t)w, LSTYLE_SELF, fbuf);
                if (g_conn_state == CONN_ONLINE) send_irc_3(PSTR("PRIVMSG "), arg1, PSTR(" :"), p);
            }
        }
    } else if (irc_stricmp_P(cmd, PSTR("notice")) == 0) {
        if (next_tok(&p, arg1, 24u) && *p) {
            if (g_conn_state == CONN_ONLINE) send_irc_3(PSTR("NOTICE "), arg1, PSTR(" :"), p);
            snprintf_P(fbuf, sizeof(fbuf), PSTR("-> -%s- %s"), arg1, p);
            IrcProtoPrint(g_cur_win, LSTYLE_NOTICE, fbuf);
        }
    } else if (irc_stricmp_P(cmd, PSTR("me")) == 0 && *p) {
        if (g_wins[g_cur_win].type != WTYPE_STATUS) {
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* %s %s"), g_cfg.nick, p);
            IrcProtoPrint(g_cur_win, LSTYLE_ACTION, fbuf);
            if (g_conn_state == CONN_ONLINE) {
                snprintf_P(fbuf, sizeof(fbuf), PSTR("\001ACTION %s\001"), p);
                send_irc_3(PSTR("PRIVMSG "), cur_name, PSTR(" :"), fbuf);
            }
        }
    } else if (irc_stricmp_P(cmd, PSTR("topic")) == 0) {
        if (g_wins[g_cur_win].type == WTYPE_CHAN) {
            if (*p) {
                if (g_conn_state == CONN_ONLINE) send_irc_3(PSTR("TOPIC "), cur_name, PSTR(" :"), p);
                else { win_set_topic(g_cur_win, p, NULL, 0u); g_ui_dirty |= DIRTY_TOP; }
            } else {
                win_get_topic(g_cur_win, fbuf, 72u);
                if (fbuf[0]) IrcProtoPrint(g_cur_win, LSTYLE_TOPIC, fbuf);
                else IrcProtoPrint_P(g_cur_win, LSTYLE_SERVER, PSTR("(no topic)"));
            }
        }
    } else if (irc_stricmp_P(cmd, PSTR("names")) == 0) {
        if (!next_tok(&p, arg1, 24u)) strcpy(arg1, cur_name);
        if (g_conn_state == CONN_ONLINE && arg1[0] == '#') send_irc_2(PSTR("NAMES "), arg1);
    } else if (irc_stricmp_P(cmd, PSTR("whois")) == 0) {
        if (next_tok(&p, arg1, 20u)) {
            if (g_conn_state == CONN_ONLINE) send_irc_2(PSTR("WHOIS "), arg1);
        }
    } else if (irc_stricmp_P(cmd, PSTR("who")) == 0) {
        if (g_conn_state == CONN_ONLINE) send_irc_2(PSTR("WHO "), *p ? p : cur_name);
    } else if (irc_stricmp_P(cmd, PSTR("mode")) == 0 && *p) {
        if (g_conn_state == CONN_ONLINE) send_irc_2(PSTR("MODE "), p);
    } else if (irc_stricmp_P(cmd, PSTR("kick")) == 0) {
        if (g_conn_state == CONN_ONLINE && g_wins[g_cur_win].type == WTYPE_CHAN && next_tok(&p, arg1, 20u)) {
            snprintf_P(fbuf, sizeof(fbuf), PSTR("KICK %s %s :%s"), cur_name, arg1, *p ? p : "Kicked");
            send_irc_line(fbuf);
        }
    } else if (irc_stricmp_P(cmd, PSTR("invite")) == 0) {
        if (g_conn_state == CONN_ONLINE && next_tok(&p, arg1, 20u)) {
            char ch[24];
            if (!next_tok(&p, ch, sizeof(ch))) strcpy(ch, cur_name);
            snprintf_P(fbuf, sizeof(fbuf), PSTR("INVITE %s %s"), arg1, ch);
            send_irc_line(fbuf);
        }
    } else if (irc_stricmp_P(cmd, PSTR("away")) == 0) {
        if (g_conn_state == CONN_ONLINE) {
            if (*p) send_irc_2(PSTR("AWAY :"), p);
            else send_irc_line_P(PSTR("AWAY"));
        }
    } else if (irc_stricmp_P(cmd, PSTR("list")) == 0) {
        if (g_conn_state == CONN_ONLINE) {
            if (*p) send_irc_2(PSTR("LIST "), p);
            else send_irc_line_P(PSTR("LIST"));
        }
        g_overlay = OVL_CHANLIST; g_ovl_sel = 0u; g_ovl_scroll = 0u;
        g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT;
    } else if (irc_stricmp_P(cmd, PSTR("ignore")) == 0) {
        if (next_tok(&p, arg1, 16u)) {
            IrcIgnoreAdd(arg1);
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* Ignoring %s"), arg1);
            IrcProtoPrint(g_cur_win, LSTYLE_NOTICE, fbuf);
        } else {
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* Ignored: %u"), (unsigned)g_ignore_count);
            IrcProtoPrint(g_cur_win, LSTYLE_SERVER, fbuf);
        }
    } else if (irc_stricmp_P(cmd, PSTR("unignore")) == 0) {
        if (next_tok(&p, arg1, 16u)) {
            IrcIgnoreRemove(arg1);
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* Unignored %s"), arg1);
            IrcProtoPrint(g_cur_win, LSTYLE_NOTICE, fbuf);
        }
    } else if (irc_stricmp_P(cmd, PSTR("hl")) == 0) {
        if (next_tok(&p, arg1, 16u)) {
            IrcHlAdd(arg1);
            snprintf_P(fbuf, sizeof(fbuf), PSTR("* Highlight: %s"), arg1);
            IrcProtoPrint(g_cur_win, LSTYLE_TOPIC, fbuf);
        }
    } else if (irc_stricmp_P(cmd, PSTR("clear")) == 0) {
        IrcWinClearLines(g_cur_win);
    } else if (irc_stricmp_P(cmd, PSTR("close")) == 0) {
        if (g_wins[g_cur_win].type == WTYPE_CHAN && g_conn_state == CONN_ONLINE)
            send_irc_2(PSTR("PART "), cur_name);
        IrcWinClose(g_cur_win);
    } else if (irc_stricmp_P(cmd, PSTR("win")) == 0) {
        int n = atoi(p);
        if (n >= 1 && n <= (int)IRC_MAX_WINDOWS) IrcProtoSwitchWin((uint8_t)(n - 1));
    } else if (irc_stricmp_P(cmd, PSTR("nicks")) == 0) {
        g_cfg.show_nickbar ^= 1u; g_nick_focus = 0u; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT;
    } else if (irc_stricmp_P(cmd, PSTR("ts")) == 0) {
        g_cfg.timestamps ^= 1u;
        IrcProtoPrint_P(g_cur_win, LSTYLE_SERVER, g_cfg.timestamps ? PSTR("* Timestamps ON") : PSTR("* Timestamps OFF"));
    } else if (irc_stricmp_P(cmd, PSTR("sound")) == 0) {
        g_cfg.sound_on ^= 1u;
        IrcProtoPrint_P(g_cur_win, LSTYLE_SERVER, g_cfg.sound_on ? PSTR("* Sound ON") : PSTR("* Sound OFF"));
    } else if (irc_stricmp_P(cmd, PSTR("theme")) == 0) {
        g_cfg.theme = (*p) ? (uint8_t)(atoi(p) % IRC_NUM_THEMES) : (uint8_t)((g_cfg.theme + 1u) % IRC_NUM_THEMES);
        g_ui_dirty |= DIRTY_ALL;
    } else if (irc_stricmp_P(cmd, PSTR("hub")) == 0) {
        if (next_tok(&p, arg1, 32u)) {
            const char *q = arg1;
            uint8_t ip[4];
            uint8_t ok = 1u;
            for (uint8_t i = 0u; i < 4u; i++) {
                ip[i] = (uint8_t)parse_u16(&q);
                if (i < 3u && *q++ != '.') { ok = 0u; break; }
            }
            if (ok) {
                uint16_t pt = 19991u;
                if (*q == ':') { q++; uint16_t v = parse_u16(&q); if (v) pt = v; }
                memcpy(g_cfg.hub_ip, ip, 4u);
                g_cfg.hub_port = pt;
                IrcNetStartHub(g_cfg.hub_ip, g_cfg.hub_port);
                snprintf_P(fbuf, sizeof(fbuf), PSTR("* UMX1 Hub: %u.%u.%u.%u:%u"),
                           ip[0], ip[1], ip[2], ip[3], (unsigned)pt);
                IrcProtoPrint(0u, LSTYLE_TOPIC, fbuf);
            }
        }
    } else if (irc_stricmp_P(cmd, PSTR("save")) == 0) {
        if (IrcNetFlashSaveCfg(&g_cfg)) IrcProtoPrint_P(g_cur_win, LSTYLE_TOPIC, PSTR("* Config saved to ESP 4MiB Flash."));
        else IrcProtoPrint_P(g_cur_win, LSTYLE_ERROR, PSTR("* Flash save unavailable."));
    } else if (irc_stricmp_P(cmd, PSTR("raw")) == 0 || irc_stricmp_P(cmd, PSTR("quote")) == 0) {
        if (*p) send_irc_line(p);
    } else if (irc_stricmp_P(cmd, PSTR("help")) == 0) {
        g_overlay = OVL_HELP; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT;
    } else {
        IrcProtoPrint_P(g_cur_win, LSTYLE_ERROR, PSTR("* Unknown cmd. Type /help or press F1."));
    }
}

void IrcProtoSubmitInput(void) {
    reset_tab();
    if (g_input_len == 0u) return;
    g_input[g_input_len] = 0;
    IrcHistPush(g_input);
    g_wins[g_cur_win].scroll_back = 0u;
    submit_input_body(g_input);
    g_input_len = g_input_cur = 0u;
    g_input[0] = 0;
    g_ui_dirty |= DIRTY_INPUT | DIRTY_CHAT | DIRTY_STATUS;
}

static void chanlist_confirm(void) __attribute__((noinline));
static void chanlist_confirm(void) {
    irc_list_rec_t r; IrcListGet(g_ovl_sel, &r);
    g_overlay = OVL_NONE;
    if (r.chan[0]) {
        snprintf_P(g_input, sizeof(g_input), PSTR("/join %s"), r.chan);
        g_input_len = (uint8_t)strlen(g_input);
        IrcProtoSubmitInput();
    }
    g_ui_dirty |= DIRTY_ALL;
}

static void nickact_confirm(void) __attribute__((noinline));
static void nickact_confirm(void) {
    char pfx, nbuf[16]; IrcNickGet(g_cur_win, g_nick_sel, &pfx, nbuf);
    g_overlay = OVL_NONE;
    if (nbuf[0]) {
        if (g_ovl_sel == 0u) { int8_t w = IrcWinOpen(nbuf, WTYPE_QUERY); if (w > 0) IrcProtoSwitchWin((uint8_t)w); }
        else if (g_ovl_sel == 1u) { snprintf_P(g_input, sizeof(g_input), PSTR("/whois %s"), nbuf); g_input_len = (uint8_t)strlen(g_input); IrcProtoSubmitInput(); }
        else if (g_ovl_sel == 2u) { if (g_conn_state == CONN_ONLINE) { char c[12]; strcpy_P(c, PSTR("\001PING 1\001")); send_irc_3(PSTR("PRIVMSG "), nbuf, PSTR(" :"), c); } }
        else if (g_ovl_sel == 3u) { if (IrcIgnoreCheck(nbuf)) IrcIgnoreRemove(nbuf); else IrcIgnoreAdd(nbuf); }
    }
    g_ui_dirty |= DIRTY_ALL;
}

void IrcProtoHandleInput(const irc_input_ev_t *ev) {
    uint8_t  k   = ev->key;
    uint8_t  mod = ev->mods;
    uint16_t pe  = ev->pad_edge;

    if (k == KEY_NONE && pe == 0u) return;

    if ((mod & KEY_MOD_ALT) && k >= '1' && k <= '8') { IrcProtoSwitchWin((uint8_t)(k - '1')); return; }
    if (pe & BTN_SL) { IrcProtoStepWin(-1); return; }
    if (pe & BTN_SR) { IrcProtoStepWin(+1); return; }

    if (k == KEY_F1) { g_overlay = (g_overlay == OVL_HELP) ? OVL_NONE : OVL_HELP; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
    if (k == KEY_F2) { g_overlay = (g_overlay == OVL_SERVERS) ? OVL_NONE : OVL_SERVERS; g_ovl_sel = g_cfg.sel_server; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
    if (k == KEY_F3) { g_cfg.show_nickbar ^= 1u; g_nick_focus = 0u; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
    if (k == KEY_F4) { g_overlay = (g_overlay == OVL_CHANLIST) ? OVL_NONE : OVL_CHANLIST; g_ovl_sel = 0u; g_ovl_scroll = 0u; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
    if (k == KEY_F5) { g_cfg.theme = (uint8_t)((g_cfg.theme + 1u) % IRC_NUM_THEMES); g_ui_dirty |= DIRTY_ALL; return; }
    if (k == KEY_F6) { g_overlay = (g_overlay == OVL_OSK) ? OVL_NONE : OVL_OSK; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
    if (k == KEY_F7) { g_overlay = (g_overlay == OVL_COMMANDS) ? OVL_NONE : OVL_COMMANDS; g_ovl_sel = 0u; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
    if (k == KEY_F8) {
        if (g_conn_state == CONN_OFFLINE) IrcProtoConnectBookmark(g_cfg.sel_server);
        else IrcProtoDisconnect(NULL);
        return;
    }

    if (g_overlay != OVL_NONE) {
        if (k == KEY_ESC || (pe & BTN_B)) { g_overlay = OVL_NONE; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
        if (g_overlay == OVL_OSK) {
            if (pe & BTN_UP)    { g_osk_row = (g_osk_row == 0u) ? 4u : (uint8_t)(g_osk_row - 1u); if (g_osk_col >= IrcOskRowLen(g_osk_row)) g_osk_col = (uint8_t)(IrcOskRowLen(g_osk_row) - 1u); g_ui_dirty |= DIRTY_CHAT; }
            if (pe & BTN_DOWN)  { g_osk_row = (g_osk_row >= 4u) ? 0u : (uint8_t)(g_osk_row + 1u); if (g_osk_col >= IrcOskRowLen(g_osk_row)) g_osk_col = (uint8_t)(IrcOskRowLen(g_osk_row) - 1u); g_ui_dirty |= DIRTY_CHAT; }
            if (pe & BTN_LEFT)  { uint8_t n = IrcOskRowLen(g_osk_row); g_osk_col = (g_osk_col == 0u) ? (uint8_t)(n - 1u) : (uint8_t)(g_osk_col - 1u); g_ui_dirty |= DIRTY_CHAT; }
            if (pe & BTN_RIGHT) { uint8_t n = IrcOskRowLen(g_osk_row); g_osk_col = (uint8_t)((g_osk_col + 1u) % n); g_ui_dirty |= DIRTY_CHAT; }
            if (pe & BTN_A)     { IrcOskActivateCell(g_osk_row, g_osk_col); }
            if (pe & BTN_Y)     { IrcProtoInputBksp(); }
            if (pe & BTN_X)     { IrcProtoInputChar(' '); }
            if (pe & BTN_START) { g_overlay = OVL_NONE; IrcProtoSubmitInput(); g_ui_dirty |= DIRTY_ALL; }
            if (k == KEY_ENTER) { g_overlay = OVL_NONE; IrcProtoSubmitInput(); g_ui_dirty |= DIRTY_ALL; }
            else if (k >= 32u && k <= 126u) { IrcProtoInputChar((char)k); }
            else if (k == KEY_BKSP) { IrcProtoInputBksp(); }
            return;
        }
        if (g_overlay == OVL_SERVERS) {
            if (k == KEY_UP || (pe & BTN_UP))     { g_ovl_sel = (g_ovl_sel == 0u) ? (IRC_MAX_BOOKMARKS - 1u) : (uint8_t)(g_ovl_sel - 1u); g_ui_dirty |= DIRTY_CHAT; }
            if (k == KEY_DOWN || (pe & BTN_DOWN)) { g_ovl_sel = (uint8_t)((g_ovl_sel + 1u) % IRC_MAX_BOOKMARKS); g_ui_dirty |= DIRTY_CHAT; }
            if (k == KEY_ENTER || (pe & BTN_A))   { g_overlay = OVL_NONE; IrcProtoConnectBookmark(g_ovl_sel); g_ui_dirty |= DIRTY_ALL; }
            return;
        }
        if (g_overlay == OVL_CHANLIST) {
            if (k == 'r' || k == 'R' || (pe & BTN_Y)) { if (g_conn_state == CONN_ONLINE) send_irc_line_P(PSTR("LIST")); return; }
            if (g_list_count > 0u) {
                if (k == KEY_UP || (pe & BTN_UP)) {
                    if (g_ovl_sel > 0u) g_ovl_sel--;
                    if (g_ovl_sel < g_ovl_scroll) g_ovl_scroll = g_ovl_sel;
                    g_ui_dirty |= DIRTY_CHAT;
                }
                if (k == KEY_DOWN || (pe & BTN_DOWN)) {
                    if ((uint16_t)(g_ovl_sel + 1u) < g_list_count) g_ovl_sel++;
                    if (g_ovl_sel >= (uint8_t)(g_ovl_scroll + 17u)) g_ovl_scroll = (uint8_t)(g_ovl_sel - 16u);
                    g_ui_dirty |= DIRTY_CHAT;
                }
                if (k == KEY_ENTER || (pe & BTN_A)) { chanlist_confirm(); }
            }
            return;
        }
        if (g_overlay == OVL_COMMANDS) {
            if (k == KEY_UP || (pe & BTN_UP))     { g_ovl_sel = (g_ovl_sel == 0u) ? 9u : (uint8_t)(g_ovl_sel - 1u); g_ui_dirty |= DIRTY_CHAT; }
            if (k == KEY_DOWN || (pe & BTN_DOWN)) { g_ovl_sel = (uint8_t)((g_ovl_sel + 1u) % 10u); g_ui_dirty |= DIRTY_CHAT; }
            if (k == KEY_ENTER || (pe & BTN_A))   { exec_quick_cmd(g_ovl_sel); }
            return;
        }
        if (g_overlay == OVL_NICKACT) {
            if (k == KEY_UP || (pe & BTN_UP))     { g_ovl_sel = (g_ovl_sel == 0u) ? 3u : (uint8_t)(g_ovl_sel - 1u); g_ui_dirty |= DIRTY_CHAT; }
            if (k == KEY_DOWN || (pe & BTN_DOWN)) { g_ovl_sel = (uint8_t)((g_ovl_sel + 1u) % 4u); g_ui_dirty |= DIRTY_CHAT; }
            if (k == KEY_ENTER || (pe & BTN_A))   { nickact_confirm(); }
            return;
        }
        return;
    }

    if (g_nick_focus) {
        uint8_t nc = g_wins[g_cur_win].nick_count;
        if (k == KEY_ESC || (pe & (BTN_B | BTN_X))) { g_nick_focus = 0u; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
        if ((k == KEY_UP || (pe & BTN_UP)) && g_nick_sel > 0u) {
            g_nick_sel--;
            if (g_nick_sel < g_wins[g_cur_win].nick_scroll) g_wins[g_cur_win].nick_scroll = g_nick_sel;
            g_ui_dirty |= DIRTY_CHAT;
        } else if ((k == KEY_DOWN || (pe & BTN_DOWN)) && g_nick_sel + 1u < nc) {
            g_nick_sel++;
            if (g_nick_sel >= (uint8_t)(g_wins[g_cur_win].nick_scroll + 21u)) g_wins[g_cur_win].nick_scroll = (uint8_t)(g_nick_sel - 20u);
            g_ui_dirty |= DIRTY_CHAT;
        } else if ((k == KEY_ENTER || (pe & BTN_A)) && nc > 0u) {
            g_overlay = OVL_NICKACT; g_ovl_sel = 0u; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT;
        }
        return;
    }

    if (pe & BTN_A)      { g_overlay = OVL_OSK; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
    if (pe & BTN_START)  { g_overlay = OVL_SERVERS; g_ovl_sel = g_cfg.sel_server; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
    if (pe & BTN_Y)      { g_overlay = OVL_COMMANDS; g_ovl_sel = 0u; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
    if (pe & BTN_SELECT) { g_overlay = OVL_CHANLIST; g_ovl_sel = 0u; g_ovl_scroll = 0u; g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT; return; }
    if (pe & BTN_X) {
        if (g_wins[g_cur_win].type == WTYPE_CHAN) {
            g_cfg.show_nickbar = 1u; g_nick_focus = 1u; g_nick_sel = 0u;
            g_ui_dirty |= DIRTY_CHAT | DIRTY_HINT;
        }
        return;
    }
    if (pe & BTN_B) {
        if (g_wins[g_cur_win].scroll_back > 0u) { g_wins[g_cur_win].scroll_back = 0u; g_ui_dirty |= DIRTY_CHAT | DIRTY_STATUS; }
        return;
    }
    if (pe & BTN_UP) {
        uint8_t max_sb = (g_wins[g_cur_win].count > IRC_CHAT_ROWS) ? (uint8_t)(g_wins[g_cur_win].count - IRC_CHAT_ROWS) : 0u;
        if (g_wins[g_cur_win].scroll_back < max_sb) { g_wins[g_cur_win].scroll_back++; g_ui_dirty |= DIRTY_CHAT | DIRTY_STATUS; }
        return;
    }
    if (pe & BTN_DOWN) {
        if (g_wins[g_cur_win].scroll_back > 0u) { g_wins[g_cur_win].scroll_back--; g_ui_dirty |= DIRTY_CHAT | DIRTY_STATUS; }
        return;
    }

    if (mod & KEY_MOD_CTRL) {
        if (k == 'a' || k == 'A') { g_input_cur = 0u; g_ui_dirty |= DIRTY_INPUT; return; }
        if (k == 'e' || k == 'E') { g_input_cur = g_input_len; g_ui_dirty |= DIRTY_INPUT; return; }
        if (k == 'u' || k == 'U') { g_input_len = g_input_cur = 0u; g_input[0] = 0; g_ui_dirty |= DIRTY_INPUT; return; }
        if (k == 'k' || k == 'K') { g_input_len = g_input_cur; g_input[g_input_len] = 0; g_ui_dirty |= DIRTY_INPUT; return; }
        if (k == 'n' || k == 'N') { IrcProtoStepWin(+1); return; }
        if (k == 'p' || k == 'P') { IrcProtoStepWin(-1); return; }
        if (k == 'l' || k == 'L') { g_ui_dirty |= DIRTY_ALL; return; }
        return;
    }

    if (k == KEY_ENTER) { IrcProtoSubmitInput(); }
    else if (k == KEY_BKSP) { IrcProtoInputBksp(); }
    else if (k == KEY_DEL)  { IrcProtoInputDel(); }
    else if (k == KEY_TAB)  { IrcProtoTabComplete(); }
    else if (k == KEY_LEFT) { if (g_input_cur > 0u) { g_input_cur--; g_ui_dirty |= DIRTY_INPUT; } }
    else if (k == KEY_RIGHT){ if (g_input_cur < g_input_len) { g_input_cur++; g_ui_dirty |= DIRTY_INPUT; } }
    else if (k == KEY_HOME) { g_input_cur = 0u; g_ui_dirty |= DIRTY_INPUT; }
    else if (k == KEY_END)  { g_input_cur = g_input_len; g_ui_dirty |= DIRTY_INPUT; }
    else if (k == KEY_PGUP) {
        uint8_t max_sb = (g_wins[g_cur_win].count > IRC_CHAT_ROWS) ? (uint8_t)(g_wins[g_cur_win].count - IRC_CHAT_ROWS) : 0u;
        uint8_t nxt = (uint8_t)(g_wins[g_cur_win].scroll_back + 10u);
        g_wins[g_cur_win].scroll_back = (nxt > max_sb) ? max_sb : nxt;
        g_ui_dirty |= DIRTY_CHAT | DIRTY_STATUS;
    } else if (k == KEY_PGDN) {
        g_wins[g_cur_win].scroll_back = (g_wins[g_cur_win].scroll_back > 10u) ? (uint8_t)(g_wins[g_cur_win].scroll_back - 10u) : 0u;
        g_ui_dirty |= DIRTY_CHAT | DIRTY_STATUS;
    } else if (k == KEY_UP) {
        if (g_hist_count > 0u && (uint8_t)(g_hist_pos + 1) < g_hist_count) {
            g_hist_pos++;
            g_input_len = IrcHistGet((uint8_t)g_hist_pos, g_input, sizeof(g_input));
            g_input_cur = g_input_len;
            g_ui_dirty |= DIRTY_INPUT;
        }
    } else if (k == KEY_DOWN) {
        if (g_hist_pos > 0) {
            g_hist_pos--;
            g_input_len = IrcHistGet((uint8_t)g_hist_pos, g_input, sizeof(g_input));
            g_input_cur = g_input_len;
        } else {
            g_hist_pos = -1;
            g_input_len = g_input_cur = 0u;
            g_input[0] = 0;
        }
        g_ui_dirty |= DIRTY_INPUT;
    } else if (k >= 32u && k <= 126u) {
        IrcProtoInputChar((char)k);
    }
}
