/*
 * UzeNetIRC — 128 KiB SPI RAM Manager Implementation
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include <spiram.h>
#include "irc_spiram.h"

/* Ring indices in AVR SRAM (8 bytes total!) */
static uint16_t rx_rd, rx_wr;
static uint16_t tx_rd, tx_wr;

static char ascii_lower(char c) {
    return (c >= 'A' && c <= 'Z') ? (char)(c + 32) : c;
}

int8_t irc_stricmp(const char *a, const char *b) {
    while (*a && *b) {
        char ca = ascii_lower(*a++);
        char cb = ascii_lower(*b++);
        if (ca != cb) return (ca < cb) ? -1 : 1;
    }
    if (*a) return 1;
    if (*b) return -1;
    return 0;
}

int8_t irc_stricmp_P(const char *a, const char *b_pgm) {
    for (;;) {
        char ca = ascii_lower(*a++);
        char cb = ascii_lower((char)pgm_read_byte(b_pgm++));
        if (ca != cb) return (ca < cb) ? -1 : 1;
        if (ca == 0) return 0;
    }
}

int8_t irc_strnicmp(const char *a, const char *b, uint8_t n) {
    while (n--) {
        char ca = ascii_lower(*a++);
        char cb = ascii_lower(*b++);
        if (ca != cb) return (ca < cb) ? -1 : 1;
        if (ca == 0) return 0;
    }
    return 0;
}

int8_t irc_strnicmp_P(const char *a, const char *b_pgm, uint8_t n) {
    while (n--) {
        char ca = ascii_lower(*a++);
        char cb = ascii_lower((char)pgm_read_byte(b_pgm++));
        if (ca != cb) return (ca < cb) ? -1 : 1;
        if (ca == 0) return 0;
    }
    return 0;
}

const char *irc_stristr(const char *hay, const char *needle) {
    if (!needle[0]) return hay;
    uint8_t nlen = (uint8_t)strlen(needle);
    for (const char *p = hay; *p; p++) {
        if (irc_strnicmp(p, needle, nlen) == 0) return p;
    }
    return NULL;
}

uint8_t irc_stristr_P(const char *hay, const char *needle_pgm) {
    uint8_t nlen = (uint8_t)strlen_P(needle_pgm);
    if (!nlen) return 1u;
    for (const char *p = hay; *p; p++) {
        if (irc_strnicmp_P(p, needle_pgm, nlen) == 0) return 1u;
    }
    return 0u;
}

static uint8_t spi_xfer_raw(uint8_t b) {
    SPDR = b;
    while (!(SPSR & _BV(SPIF))) {}
    return SPDR;
}

uint8_t IrcSpiInit(void) {
    /* Put SD card into SPI idle state and deselect PD6 before SPI RAM init
     * so an uninitialized SD card does not contend on MISO (per kernel/spiram.s). */
    DDRB  |= _BV(PB5) | _BV(PB7) | _BV(PB4);
    DDRB  &= (uint8_t)~_BV(PB6);
    PORTB |= _BV(PB6);
    DDRD  |= _BV(PD6);
    PORTD |= _BV(PD6); /* SD CS high */
    DDRA  |= _BV(PA4);
    PORTA |= _BV(PA4); /* SPI RAM CS high */

    SPCR = _BV(SPE) | _BV(MSTR) | _BV(SPR1) | _BV(SPR0);
    SPSR = 0u;
    for (uint8_t i = 0u; i < 10u; i++) (void)spi_xfer_raw(0xFFu);

    /* Switch SPI to max 14.3 MHz (fosc/2) */
    SPCR = _BV(SPE) | _BV(MSTR);
    SPSR = _BV(SPI2X);

    uint8_t banks = SpiRamInitGetSize();
    if (banks >= 2u) {
        /* Ensure 23LC1024 Sequential Mode (WRMR 0x01, 0x40) */
        PORTA &= (uint8_t)~_BV(PA4);
        (void)spi_xfer_raw(0x01u);
        (void)spi_xfer_raw(0x40u);
        PORTA |= _BV(PA4);
    }
    g_spiram_banks = banks;
    rx_rd = rx_wr = 0u;
    tx_rd = tx_wr = 0u;
    return banks;
}

static void spi_rw(uint8_t is_wr, uint32_t addr, void *buf, uint16_t len) __attribute__((noinline));
static void spi_rw(uint8_t is_wr, uint32_t addr, void *buf, uint16_t len) {
    uint8_t *p = (uint8_t *)buf;
    while (len) {
        uint8_t bank = (uint8_t)(addr >> 16);
        uint16_t off = (uint16_t)(addr & 0xFFFFu);
        uint32_t rem_bank = 65536UL - (uint32_t)off;
        uint16_t chunk = ((uint32_t)len > rem_bank) ? (uint16_t)rem_bank : len;
        if (is_wr) SpiRamWriteFrom(bank, off, p, chunk);
        else       SpiRamReadInto(bank, off, p, chunk);
        addr += chunk;
        p += chunk;
        len = (uint16_t)(len - chunk);
    }
}

void IrcSpiRead(uint32_t addr, void *dst, uint16_t len) {
    spi_rw(0u, addr, dst, len);
}

void IrcSpiWrite(uint32_t addr, const void *src, uint16_t len) {
    spi_rw(1u, addr, (void *)src, len);
}

void IrcSpiZero(uint32_t addr, uint16_t len) {
    uint8_t z[32];
    memset(z, 0, sizeof(z));
    while (len) {
        uint16_t c = (len > sizeof(z)) ? (uint16_t)sizeof(z) : len;
        IrcSpiWrite(addr, z, c);
        addr += c;
        len = (uint16_t)(len - c);
    }
}

/* =========================================================================
 * Multi-Window Scrollback & Metadata (8 windows x 128 lines = 1,024 lines)
 * ========================================================================= */
void IrcWinGetMeta(uint8_t win, irc_win_meta_t *meta) {
    if (win >= IRC_MAX_WINDOWS) { memset(meta, 0, sizeof(*meta)); return; }
    IrcSpiRead(SPI_ADDR_WIN_META + (uint32_t)win * SPI_WIN_META_SZ, meta, sizeof(*meta));
}

void IrcWinSetMeta(uint8_t win, const irc_win_meta_t *meta) {
    if (win >= IRC_MAX_WINDOWS) return;
    IrcSpiWrite(SPI_ADDR_WIN_META + (uint32_t)win * SPI_WIN_META_SZ, meta, sizeof(*meta));
    strncpy(g_wins[win].short_name, meta->name, 10u);
    g_wins[win].short_name[10] = 0;
}

void IrcWinResetAll(void) {
    memset(g_wins, 0, sizeof(g_wins));
    IrcSpiZero(SPI_ADDR_WIN_META, (uint16_t)(IRC_MAX_WINDOWS * SPI_WIN_META_SZ));

    /* Window 0 is always the permanent Status window */
    irc_win_meta_t m;
    memset(&m, 0, sizeof(m));
    strcpy_P(m.name, PSTR("Status"));
    strcpy_P(m.topic, PSTR("UzeNetIRC v" IRC_APP_VERSION " - Mode 80 + 128K SPI RAM + Coproc"));
    m.type = WTYPE_STATUS;
    g_wins[0].type = WTYPE_STATUS;
    IrcWinSetMeta(0u, &m);
    g_cur_win = 0u;
    g_list_count = 0u;
    g_hist_count = 0u;
    g_hist_head  = 0u;
    g_hist_pos   = -1;
}

int8_t IrcWinFind(const char *name) {
    irc_win_meta_t m;
    for (uint8_t i = 0u; i < IRC_MAX_WINDOWS; i++) {
        if (g_wins[i].type == WTYPE_UNUSED) continue;
        IrcWinGetMeta(i, &m);
        if (irc_stricmp(m.name, name) == 0) return (int8_t)i;
    }
    return -1;
}

int8_t IrcWinOpen(const char *name, uint8_t type) {
    int8_t ex = IrcWinFind(name);
    if (ex >= 0) return ex;
    for (uint8_t i = 1u; i < IRC_MAX_WINDOWS; i++) {
        if (g_wins[i].type == WTYPE_UNUSED) {
            memset(&g_wins[i], 0, sizeof(g_wins[i]));
            g_wins[i].type = type;
            irc_win_meta_t m;
            memset(&m, 0, sizeof(m));
            strncpy(m.name, name, sizeof(m.name) - 1u);
            m.type = type;
            IrcWinSetMeta(i, &m);
            IrcNickClear(i);
            g_ui_dirty |= DIRTY_TABS;
            return (int8_t)i;
        }
    }
    return -1;
}

void IrcWinClose(uint8_t win) {
    if (win == 0u || win >= IRC_MAX_WINDOWS) return;
    memset(&g_wins[win], 0, sizeof(g_wins[win]));
    IrcSpiZero(SPI_ADDR_WIN_META + (uint32_t)win * SPI_WIN_META_SZ, SPI_WIN_META_SZ);
    if (g_cur_win == win) {
        g_cur_win = 0u;
        for (int8_t i = (int8_t)win - 1; i >= 0; i--) {
            if (g_wins[i].type != WTYPE_UNUSED) { g_cur_win = (uint8_t)i; break; }
        }
    }
    g_ui_dirty |= DIRTY_ALL;
}

void IrcWinClearLines(uint8_t win) {
    if (win >= IRC_MAX_WINDOWS) return;
    g_wins[win].head = 0u;
    g_wins[win].count = 0u;
    g_wins[win].scroll_back = 0u;
    if (win == g_cur_win) g_ui_dirty |= DIRTY_CHAT | DIRTY_STATUS;
}

void IrcWinAppendRaw(uint8_t win, uint8_t style, uint8_t flags, const char *text, uint8_t len) {
    if (win >= IRC_MAX_WINDOWS) win = 0u;
    if (len > IRC_COLS) len = IRC_COLS;

    irc_line_rec_t rec;
    rec.style = style;
    rec.flags = flags;
    rec.len   = len;
    rec.rsv   = 0u;
    memset(rec.text, ' ', IRC_COLS);
    if (len) memcpy(rec.text, text, len);

    uint8_t slot = g_wins[win].head;
    uint32_t addr = SPI_ADDR_WIN_LINES
                  + (uint32_t)win * IRC_WIN_LINES_BYTES
                  + (uint32_t)slot * IRC_LINE_REC_SZ;
    IrcSpiWrite(addr, &rec, sizeof(rec));

    g_wins[win].head = (uint8_t)((slot + 1u) & (IRC_SCROLL_LINES - 1u));
    if (g_wins[win].count < IRC_SCROLL_LINES) {
        g_wins[win].count++;
    } else if (g_wins[win].scroll_back > 0u) {
        /* Keep user's scrollback view pinned if scrolled up */
        if (g_wins[win].scroll_back < (uint8_t)(IRC_SCROLL_LINES - IRC_CHAT_ROWS))
            g_wins[win].scroll_back++;
    } else if (g_wins[win].scroll_back > 0u) {
        g_wins[win].scroll_back++;
    }

    if (win == g_cur_win) {
        g_ui_dirty |= DIRTY_CHAT | DIRTY_STATUS;
    } else {
        uint8_t lvl = 1u;
        if (style == LSTYLE_HIGHLIGHT || style == LSTYLE_PM) lvl = 3u;
        else if (style == LSTYLE_NORMAL || style == LSTYLE_ACTION || style == LSTYLE_NOTICE) lvl = 2u;
        if (lvl > g_wins[win].unread) {
            g_wins[win].unread = lvl;
            g_ui_dirty |= DIRTY_TABS;
        }
    }
}

void IrcWinReadLine(uint8_t win, uint8_t logical_idx, irc_line_rec_t *out) {
    if (win >= IRC_MAX_WINDOWS || logical_idx >= g_wins[win].count) {
        memset(out, 0, sizeof(*out));
        memset(out->text, ' ', IRC_COLS);
        return;
    }
    uint8_t oldest = (g_wins[win].count < IRC_SCROLL_LINES) ? 0u : g_wins[win].head;
    uint8_t slot = (uint8_t)((oldest + logical_idx) & (IRC_SCROLL_LINES - 1u));
    uint32_t addr = SPI_ADDR_WIN_LINES
                  + (uint32_t)win * IRC_WIN_LINES_BYTES
                  + (uint32_t)slot * IRC_LINE_REC_SZ;
    IrcSpiRead(addr, out, sizeof(*out));
}

/* =========================================================================
 * Per-Channel Nick Lists (Windows 1..7 -> 7 x 64 x 16 B = 7 KiB SPI RAM)
 * Sorted with ops (~ & @ % +) first, then alphabetical.
 * ========================================================================= */
static uint32_t nick_base_addr(uint8_t win) {
    return SPI_ADDR_NICKS + (uint32_t)(win - 1u) * SPI_CHAN_NICKS_SZ;
}

static uint8_t prefix_rank(char p) {
    switch (p) {
        case '~': return 0u;
        case '&': return 1u;
        case '@': return 2u;
        case '%': return 3u;
        case '+': return 4u;
        default:  return 5u;
    }
}

void IrcNickClear(uint8_t win) {
    if (win == 0u || win >= IRC_MAX_WINDOWS) return;
    g_wins[win].nick_count = 0u;
    g_wins[win].nick_scroll = 0u;
    if (win == g_cur_win && g_cfg.show_nickbar) g_ui_dirty |= DIRTY_CHAT | DIRTY_STATUS;
}

void IrcNickGet(uint8_t win, uint8_t idx, char *prefix_out, char *nick_out) {
    if (win == 0u || win >= IRC_MAX_WINDOWS || idx >= g_wins[win].nick_count) {
        if (prefix_out) *prefix_out = ' ';
        if (nick_out) nick_out[0] = 0;
        return;
    }
    char rec[IRC_NICK_REC_SZ];
    IrcSpiRead(nick_base_addr(win) + (uint32_t)idx * IRC_NICK_REC_SZ, rec, IRC_NICK_REC_SZ);
    if (prefix_out) *prefix_out = rec[0] ? rec[0] : ' ';
    if (nick_out) { memcpy(nick_out, rec + 1, 15u); nick_out[15] = 0; }
}

void IrcNickRemove(uint8_t win, const char *nick) {
    if (win == 0u || win >= IRC_MAX_WINDOWS || !nick[0]) return;
    uint8_t cnt = g_wins[win].nick_count;
    char rec[IRC_NICK_REC_SZ];
    uint32_t base = nick_base_addr(win);
    for (uint8_t i = 0u; i < cnt; i++) {
        IrcSpiRead(base + (uint32_t)i * IRC_NICK_REC_SZ, rec, IRC_NICK_REC_SZ);
        if (irc_stricmp(rec + 1, nick) == 0) {
            for (uint8_t j = (uint8_t)(i + 1u); j < cnt; j++) {
                IrcSpiRead(base + (uint32_t)j * IRC_NICK_REC_SZ, rec, IRC_NICK_REC_SZ);
                IrcSpiWrite(base + (uint32_t)(j - 1u) * IRC_NICK_REC_SZ, rec, IRC_NICK_REC_SZ);
            }
            g_wins[win].nick_count = (uint8_t)(cnt - 1u);
            if (g_wins[win].nick_scroll > 0u && g_wins[win].nick_scroll >= g_wins[win].nick_count)
                g_wins[win].nick_scroll = 0u;
            if (win == g_cur_win) g_ui_dirty |= DIRTY_CHAT | DIRTY_STATUS;
            return;
        }
    }
}

void IrcNickAdd(uint8_t win, char prefix, const char *nick) {
    if (win == 0u || win >= IRC_MAX_WINDOWS || !nick[0]) return;
    /* Remove existing duplicate first so mode updates re-sort cleanly */
    IrcNickRemove(win, nick);
    uint8_t cnt = g_wins[win].nick_count;
    if (cnt >= IRC_MAX_NICKS_CHAN) return;

    char new_rec[IRC_NICK_REC_SZ];
    memset(new_rec, 0, sizeof(new_rec));
    new_rec[0] = (prefix == '~' || prefix == '&' || prefix == '@' || prefix == '%' || prefix == '+') ? prefix : ' ';
    strncpy(new_rec + 1, nick, 14u);

    uint8_t new_rank = prefix_rank(new_rec[0]);
    uint32_t base = nick_base_addr(win);
    char cur[IRC_NICK_REC_SZ];
    uint8_t ins = cnt;

    for (uint8_t i = 0u; i < cnt; i++) {
        IrcSpiRead(base + (uint32_t)i * IRC_NICK_REC_SZ, cur, IRC_NICK_REC_SZ);
        uint8_t r = prefix_rank(cur[0]);
        if (new_rank < r || (new_rank == r && irc_stricmp(new_rec + 1, cur + 1) < 0)) {
            ins = i;
            break;
        }
    }
    for (int8_t j = (int8_t)cnt - 1; j >= (int8_t)ins; j--) {
        IrcSpiRead(base + (uint32_t)j * IRC_NICK_REC_SZ, cur, IRC_NICK_REC_SZ);
        IrcSpiWrite(base + (uint32_t)(j + 1u) * IRC_NICK_REC_SZ, cur, IRC_NICK_REC_SZ);
    }
    IrcSpiWrite(base + (uint32_t)ins * IRC_NICK_REC_SZ, new_rec, IRC_NICK_REC_SZ);
    g_wins[win].nick_count = (uint8_t)(cnt + 1u);
    if (win == g_cur_win) g_ui_dirty |= DIRTY_CHAT | DIRTY_STATUS;
}

void IrcNickRenameAll(const char *old_nick, const char *new_nick) {
    char pfx, nbuf[16];
    for (uint8_t w = 1u; w < IRC_MAX_WINDOWS; w++) {
        if (g_wins[w].type != WTYPE_CHAN) continue;
        uint8_t cnt = g_wins[w].nick_count;
        for (uint8_t i = 0u; i < cnt; i++) {
            IrcNickGet(w, i, &pfx, nbuf);
            if (irc_stricmp(nbuf, old_nick) == 0) {
                IrcNickRemove(w, old_nick);
                IrcNickAdd(w, pfx, new_nick);
                break;
            }
        }
    }
}

void IrcNickSetPrefix(uint8_t win, const char *nick, char prefix, uint8_t add) {
    if (win == 0u || win >= IRC_MAX_WINDOWS) return;
    char cur_pfx, nbuf[16];
    for (uint8_t i = 0u; i < g_wins[win].nick_count; i++) {
        IrcNickGet(win, i, &cur_pfx, nbuf);
        if (irc_stricmp(nbuf, nick) == 0) {
            char next_pfx = add ? prefix : ((cur_pfx == prefix) ? ' ' : cur_pfx);
            IrcNickAdd(win, next_pfx, nick);
            return;
        }
    }
}

uint8_t IrcNickComplete(uint8_t win, const char *pfx, uint8_t pfx_len,
                        uint8_t match_idx, char *out_nick) {
    if (win == 0u || win >= IRC_MAX_WINDOWS || pfx_len == 0u) return 0u;
    uint8_t seen = 0u;
    char p, nbuf[16];
    for (uint8_t i = 0u; i < g_wins[win].nick_count; i++) {
        IrcNickGet(win, i, &p, nbuf);
        if (irc_strnicmp(nbuf, pfx, pfx_len) == 0) {
            if (seen == match_idx) {
                strcpy(out_nick, nbuf);
                return 1u;
            }
            seen++;
        }
    }
    return 0u;
}

/* =========================================================================
 * Input History (32 x 160 B = 5,120 B in SPI RAM)
 * ========================================================================= */
void IrcHistPush(const char *line) {
    if (!line[0]) return;
    char buf[IRC_INPUT_MAX];
    memset(buf, 0, sizeof(buf));
    strncpy(buf, line, IRC_INPUT_MAX - 1u);
    IrcSpiWrite(SPI_ADDR_HISTORY + (uint32_t)g_hist_head * IRC_INPUT_MAX, buf, IRC_INPUT_MAX);
    g_hist_head = (uint8_t)((g_hist_head + 1u) & (IRC_MAX_HIST - 1u));
    if (g_hist_count < IRC_MAX_HIST) g_hist_count++;
    g_hist_pos = -1;
}

uint8_t IrcHistGet(uint8_t rev_idx, char *dst, uint8_t cap) {
    if (rev_idx >= g_hist_count) return 0u;
    uint8_t slot = (uint8_t)((g_hist_head + IRC_MAX_HIST - 1u - rev_idx) & (IRC_MAX_HIST - 1u));
    char buf[IRC_INPUT_MAX];
    IrcSpiRead(SPI_ADDR_HISTORY + (uint32_t)slot * IRC_INPUT_MAX, buf, IRC_INPUT_MAX);
    buf[IRC_INPUT_MAX - 1u] = 0;
    strncpy(dst, buf, (size_t)(cap - 1u));
    dst[cap - 1u] = 0;
    return (uint8_t)strlen(dst);
}

/* =========================================================================
 * /list Channel Browser Cache (128 x 64 B = 8,192 B)
 * ========================================================================= */
void IrcListClear(void) {
    g_list_count = 0u;
}

void IrcListAdd(const char *chan, uint16_t users, const char *topic) {
    if (g_list_count >= IRC_MAX_LIST_CHANS) return;
    irc_list_rec_t r;
    memset(&r, 0, sizeof(r));
    strncpy(r.chan, chan, sizeof(r.chan) - 1u);
    r.users = users;
    strncpy(r.topic, topic, sizeof(r.topic) - 1u);
    IrcSpiWrite(SPI_ADDR_CHAN_LIST + (uint32_t)g_list_count * IRC_LIST_REC_SZ, &r, sizeof(r));
    g_list_count++;
}

void IrcListGet(uint16_t idx, irc_list_rec_t *out) {
    if (idx >= g_list_count) { memset(out, 0, sizeof(*out)); return; }
    IrcSpiRead(SPI_ADDR_CHAN_LIST + (uint32_t)idx * IRC_LIST_REC_SZ, out, sizeof(*out));
}

/* =========================================================================
 * Ignore & Highlight Lists
 * ========================================================================= */
void IrcIgnoreGet(uint8_t idx, char *out) {
    if (idx >= g_ignore_count) { out[0] = 0; return; }
    IrcSpiRead(SPI_ADDR_IGNORES + (uint32_t)idx * 16u, out, 16u);
    out[15] = 0;
}

uint8_t IrcIgnoreCheck(const char *nick) {
    char buf[16];
    for (uint8_t i = 0u; i < g_ignore_count; i++) {
        IrcIgnoreGet(i, buf);
        if (irc_stricmp(buf, nick) == 0) return 1u;
    }
    return 0u;
}

uint8_t IrcIgnoreAdd(const char *nick) {
    if (IrcIgnoreCheck(nick)) return 1u;
    if (g_ignore_count >= IRC_MAX_IGNORES) return 0u;
    char buf[16];
    memset(buf, 0, sizeof(buf));
    strncpy(buf, nick, 15u);
    IrcSpiWrite(SPI_ADDR_IGNORES + (uint32_t)g_ignore_count * 16u, buf, 16u);
    g_ignore_count++;
    return 1u;
}

uint8_t IrcIgnoreRemove(const char *nick) {
    char buf[16];
    for (uint8_t i = 0u; i < g_ignore_count; i++) {
        IrcIgnoreGet(i, buf);
        if (irc_stricmp(buf, nick) == 0) {
            for (uint8_t j = (uint8_t)(i + 1u); j < g_ignore_count; j++) {
                IrcIgnoreGet(j, buf);
                IrcSpiWrite(SPI_ADDR_IGNORES + (uint32_t)(j - 1u) * 16u, buf, 16u);
            }
            g_ignore_count--;
            return 1u;
        }
    }
    return 0u;
}

void IrcHlGet(uint8_t idx, char *out) {
    if (idx >= g_hl_count) { out[0] = 0; return; }
    IrcSpiRead(SPI_ADDR_HIGHLIGHTS + (uint32_t)idx * 16u, out, 16u);
    out[15] = 0;
}

uint8_t IrcHlAdd(const char *word) {
    if (!word[0] || g_hl_count >= IRC_MAX_HIGHLIGHTS) return 0u;
    char buf[16];
    for (uint8_t i = 0u; i < g_hl_count; i++) {
        IrcHlGet(i, buf);
        if (irc_stricmp(buf, word) == 0) return 1u;
    }
    memset(buf, 0, sizeof(buf));
    strncpy(buf, word, 15u);
    IrcSpiWrite(SPI_ADDR_HIGHLIGHTS + (uint32_t)g_hl_count * 16u, buf, 16u);
    g_hl_count++;
    return 1u;
}

uint8_t IrcHlCheck(const char *text) {
    if (g_cfg.nick[0] && irc_stristr(text, g_cfg.nick)) return 1u;
    char buf[16];
    for (uint8_t i = 0u; i < g_hl_count; i++) {
        IrcHlGet(i, buf);
        if (buf[0] && irc_stristr(text, buf)) return 1u;
    }
    return 0u;
}

/* =========================================================================
 * Raw TCP RX (4 KiB) & TX (2 KiB) Ring Buffers in SPI RAM
 * ========================================================================= */
void IrcRingReset(void) {
    rx_rd = rx_wr = 0u;
    tx_rd = tx_wr = 0u;
}

uint16_t IrcRxAvail(void) { return (uint16_t)(rx_wr - rx_rd); }
uint16_t IrcRxFree(void)  { return (uint16_t)(SPI_RX_RING_SZ - 1u - IrcRxAvail()); }

void IrcRxPush(const uint8_t *data, uint16_t len) {
    uint16_t sp = IrcRxFree();
    if (len > sp) len = sp;
    while (len) {
        uint16_t idx = (uint16_t)(rx_wr & SPI_RX_RING_MASK);
        uint16_t to_end = (uint16_t)(SPI_RX_RING_SZ - idx);
        uint16_t c = (len > to_end) ? to_end : len;
        IrcSpiWrite(SPI_ADDR_RX_RING + idx, data, c);
        rx_wr = (uint16_t)(rx_wr + c);
        data += c;
        len = (uint16_t)(len - c);
    }
}

uint8_t IrcRxPopByte(void) {
    if (rx_rd == rx_wr) return 0u;
    uint16_t idx = (uint16_t)(rx_rd & SPI_RX_RING_MASK);
    uint8_t b = 0u;
    IrcSpiRead(SPI_ADDR_RX_RING + idx, &b, 1u);
    rx_rd++;
    return b;
}

uint16_t IrcTxAvail(void) { return (uint16_t)(tx_wr - tx_rd); }
uint16_t IrcTxFree(void)  { return (uint16_t)(SPI_TX_RING_SZ - 1u - IrcTxAvail()); }

void IrcTxPush(const uint8_t *data, uint16_t len) {
    uint16_t sp = IrcTxFree();
    if (len > sp) len = sp;
    while (len) {
        uint16_t idx = (uint16_t)(tx_wr & SPI_TX_RING_MASK);
        uint16_t to_end = (uint16_t)(SPI_TX_RING_SZ - idx);
        uint16_t c = (len > to_end) ? to_end : len;
        IrcSpiWrite(SPI_ADDR_TX_RING + idx, data, c);
        tx_wr = (uint16_t)(tx_wr + c);
        data += c;
        len = (uint16_t)(len - c);
    }
}

uint16_t IrcTxPop(uint8_t *dst, uint16_t max_len) {
    uint16_t av = IrcTxAvail();
    if (av > max_len) av = max_len;
    uint16_t got = av;
    while (av) {
        uint16_t idx = (uint16_t)(tx_rd & SPI_TX_RING_MASK);
        uint16_t to_end = (uint16_t)(SPI_TX_RING_SZ - idx);
        uint16_t c = (av > to_end) ? to_end : av;
        IrcSpiRead(SPI_ADDR_TX_RING + idx, dst, c);
        tx_rd = (uint16_t)(tx_rd + c);
        dst += c;
        av = (uint16_t)(av - c);
    }
    return got;
}
