/*
 * UzeNetIRC — Mode 80 (80x28 CP437 + 28-row RGB332 Display List) UI & Audio
 */
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdio.h>
#include <string.h>
#include <uzebox.h>
#include "irc_config.h"
#include "irc_spiram.h"
#include "irc_ui.h"
#include "irc_proto.h"

/* CP437 box-drawing glyphs in m80_cp437.s */
#define CP_HLINE   0xC4u /* ─ */
#define CP_VLINE   0xB3u /* │ */
#define CP_TL      0xDAu /* ┌ */
#define CP_TR      0xBFu /* ┐ */
#define CP_BL      0xC0u /* └ */
#define CP_BR      0xD9u /* ┘ */
#define CP_BLOCK   0xDBu /* █ */
#define CP_BULLET  0x07u /* • */
#define CP_ARROW_R 0x10u /* ► */

/* RGB332 helper: R(3) G(3) B(2) in Uzebox BBGGGRRR format */
#define UZE_RGB(r,g,b) ((uint8_t)((((b)&3u)<<6) | (((g)&7u)<<3) | ((r)&7u)))

/* 28-entry Display List (140 B SRAM): every text row has its own BG + FG! */
static m80_dlist_tdef dlist[IRC_ROWS];

/* OSK & Nick sidebar state */
uint8_t g_osk_row   = 1u;
uint8_t g_osk_col   = 0u;
uint8_t g_osk_shift = 0u;
uint8_t g_nick_focus = 0u;
uint8_t g_nick_sel   = 0u;

/* Minimal stub replacing unused MIDI music player (saves ~2.2 KB Flash + ~180 B SRAM) */
void ProcessMusic(void) {}

/* Simple non-blocking chime state using Uzebox inline mixer channel 0 */
static uint8_t sfx_timer = 0u;
static uint8_t sfx_stage = 0u;
static uint8_t sfx_kind  = 0u;

/* 4 crisp RGB332 themes */
static const char th_name0[] PROGMEM = "irssi";
static const char th_name1[] PROGMEM = "Amber";
static const char th_name2[] PROGMEM = "Cyan";
static const char th_name3[] PROGMEM = "Matrix";

static const irc_theme_t themes[IRC_NUM_THEMES] PROGMEM = {
    /* 0: irssi Classic (deep navy chrome, crisp black chat) */
    {
        th_name0,
        UZE_RGB(0,1,2), UZE_RGB(7,7,3),  /* top bar: navy / bright white */
        UZE_RGB(1,1,1), UZE_RGB(7,7,1),  /* tab bar: slate / warm yellow */
        UZE_RGB(0,0,0),                  /* chat bg: pure black */
        UZE_RGB(0,1,2), UZE_RGB(6,7,3),  /* status bar: navy / ice */
        UZE_RGB(0,0,1), UZE_RGB(7,7,3),  /* input bar: midnight / white */
        UZE_RGB(1,1,1), UZE_RGB(5,6,2),  /* hint bar: dark gray / soft cyan */
        UZE_RGB(0,1,1), UZE_RGB(7,7,3),  /* overlay: dark teal / white */
        UZE_RGB(1,4,3), UZE_RGB(7,7,3),  /* selected row: bright blue / white */
        {
            UZE_RGB(6,6,2), /* NORMAL */
            UZE_RGB(3,7,3), /* SELF (cyan) */
            UZE_RGB(7,3,3), /* ACTION (magenta) */
            UZE_RGB(7,7,0), /* HIGHLIGHT (bright yellow) */
            UZE_RGB(2,5,1), /* JOINPART (muted green) */
            UZE_RGB(4,7,3), /* TOPIC (light cyan) */
            UZE_RGB(5,5,2), /* SERVER (silver) */
            UZE_RGB(7,5,0), /* NOTICE (orange) */
            UZE_RGB(7,2,0), /* ERROR (red) */
            UZE_RGB(3,7,1)  /* PM (bright green) */
        },
        UZE_RGB(3,0,0)      /* hl_bg: dark crimson */
    },
    /* 1: Amber CRT */
    {
        th_name1,
        UZE_RGB(4,2,0), UZE_RGB(7,7,2),
        UZE_RGB(2,1,0), UZE_RGB(7,6,1),
        UZE_RGB(0,0,0),
        UZE_RGB(4,2,0), UZE_RGB(7,7,1),
        UZE_RGB(1,0,0), UZE_RGB(7,6,1),
        UZE_RGB(2,1,0), UZE_RGB(6,4,0),
        UZE_RGB(2,1,0), UZE_RGB(7,6,1),
        UZE_RGB(6,3,0), UZE_RGB(0,0,0),
        {
            UZE_RGB(7,5,0), UZE_RGB(7,7,2), UZE_RGB(7,6,1), UZE_RGB(7,7,3),
            UZE_RGB(5,3,0), UZE_RGB(7,7,1), UZE_RGB(6,4,0), UZE_RGB(7,6,0),
            UZE_RGB(7,2,0), UZE_RGB(7,7,1)
        },
        UZE_RGB(4,1,0)
    },
    /* 2: Midnight Cyan */
    {
        th_name2,
        UZE_RGB(0,2,2), UZE_RGB(7,7,3),
        UZE_RGB(0,1,2), UZE_RGB(4,7,3),
        UZE_RGB(0,0,1),
        UZE_RGB(0,2,2), UZE_RGB(7,7,3),
        UZE_RGB(0,1,1), UZE_RGB(7,7,3),
        UZE_RGB(0,1,2), UZE_RGB(4,6,3),
        UZE_RGB(0,1,2), UZE_RGB(7,7,3),
        UZE_RGB(0,5,3), UZE_RGB(0,0,0),
        {
            UZE_RGB(6,7,3), UZE_RGB(7,7,1), UZE_RGB(7,4,3), UZE_RGB(7,7,0),
            UZE_RGB(2,5,2), UZE_RGB(3,7,3), UZE_RGB(4,5,3), UZE_RGB(7,5,1),
            UZE_RGB(7,2,1), UZE_RGB(4,7,1)
        },
        UZE_RGB(3,0,2)
    },
    /* 3: Matrix Green */
    {
        th_name3,
        UZE_RGB(0,2,0), UZE_RGB(4,7,1),
        UZE_RGB(0,1,0), UZE_RGB(3,6,1),
        UZE_RGB(0,0,0),
        UZE_RGB(0,2,0), UZE_RGB(5,7,2),
        UZE_RGB(0,1,0), UZE_RGB(5,7,2),
        UZE_RGB(0,1,0), UZE_RGB(2,5,0),
        UZE_RGB(0,1,0), UZE_RGB(4,7,1),
        UZE_RGB(1,5,0), UZE_RGB(0,0,0),
        {
            UZE_RGB(2,6,0), UZE_RGB(5,7,2), UZE_RGB(3,7,2), UZE_RGB(7,7,1),
            UZE_RGB(1,4,0), UZE_RGB(4,7,1), UZE_RGB(2,5,1), UZE_RGB(6,7,0),
            UZE_RGB(7,2,0), UZE_RGB(4,7,3)
        },
        UZE_RGB(0,3,0)
    }
};

void IrcUiGetTheme(uint8_t idx, irc_theme_t *out) {
    memcpy_P(out, &themes[idx % IRC_NUM_THEMES], sizeof(*out));
}

/* Direct VRAM row helpers (noinline to keep IrcUiRender compact in Flash) */
static void vram_fill_row(uint8_t row, uint8_t ch) __attribute__((noinline));
static void vram_fill_row(uint8_t row, uint8_t ch) {
    memset(&vram[(uint16_t)row * IRC_COLS], ch, IRC_COLS);
}

static void vram_put_str(uint8_t row, uint8_t x, const char *s, uint8_t max_w) __attribute__((noinline));
static void vram_put_str(uint8_t row, uint8_t x, const char *s, uint8_t max_w) {
    uint8_t *dst = &vram[(uint16_t)row * IRC_COLS + x];
    uint8_t avail = (x < IRC_COLS) ? (uint8_t)(IRC_COLS - x) : 0u;
    if (max_w < avail) avail = max_w;
    while (avail && *s) {
        uint8_t c = (uint8_t)*s++;
        *dst++ = (c >= 32u) ? c : ' ';
        avail--;
    }
}

static void vram_put_str_P(uint8_t row, uint8_t x, PGM_P s, uint8_t max_w) __attribute__((noinline));
static void vram_put_str_P(uint8_t row, uint8_t x, PGM_P s, uint8_t max_w) {
    uint8_t *dst = &vram[(uint16_t)row * IRC_COLS + x];
    uint8_t avail = (x < IRC_COLS) ? (uint8_t)(IRC_COLS - x) : 0u;
    if (max_w < avail) avail = max_w;
    while (avail) {
        uint8_t c = pgm_read_byte(s++);
        if (!c) break;
        *dst++ = (c >= 32u) ? c : ' ';
        avail--;
    }
}

static void set_row_colors(uint8_t row, uint8_t bg, uint8_t fg) __attribute__((noinline));
static void set_row_colors(uint8_t row, uint8_t bg, uint8_t fg) {
    dlist[row].bgc = bg;
    dlist[row].fgc = fg;
}

static void draw_box_row(uint8_t vr, uint8_t bg, uint8_t fg) __attribute__((noinline));
static void draw_box_row(uint8_t vr, uint8_t bg, uint8_t fg) {
    vram_fill_row(vr, ' ');
    vram[(uint16_t)vr * IRC_COLS]       = CP_VLINE;
    vram[(uint16_t)vr * IRC_COLS + 79u] = CP_VLINE;
    set_row_colors(vr, bg, fg);
}

void IrcUiInit(void) {
    irc_theme_t th;
    IrcUiGetTheme(g_cfg.theme, &th);
    for (uint8_t r = 0u; r < IRC_ROWS; r++) {
        dlist[r].vramrow = r;
        dlist[r].tilerow = 0u;
        dlist[r].bgc     = th.chat_bg;
        dlist[r].fgc     = th.style_fg[LSTYLE_NORMAL];
        dlist[r].next    = (r < (IRC_ROWS - 1u)) ? (uint8_t)((r + 1u) * 8u) : 0xFFu;
    }
    ClearVram();
    for (uint16_t i = 0u; i < (uint16_t)(IRC_COLS * IRC_ROWS); i++) vram[i] = ' ';
    m80_dlist = dlist;

    /* Prepare simple waveform on channel 0 for subtle UI chimes */
    SetMixerWave(0u, 0u);
    SetMixerVolume(0u, 0u);
    g_ui_dirty = DIRTY_ALL;
}

void IrcUiBootBanner_P(const char *status_pgm) {
    irc_theme_t th;
    IrcUiGetTheme(0u, &th);
    for (uint8_t r = 0u; r < IRC_ROWS; r++) {
        vram_fill_row(r, ' ');
        set_row_colors(r, th.chat_bg, th.style_fg[LSTYLE_NORMAL]);
    }
    set_row_colors(0u, th.top_bg, th.top_fg);
    vram_put_str_P(0u, 1u, PSTR("UzeNetIRC v" IRC_APP_VERSION " - 80-Col Code Tiles + 128K SPI RAM + UzeNet Coprocessor"), 78u);
    set_row_colors(10u, th.chat_bg, th.style_fg[LSTYLE_TOPIC]);
    vram_put_str_P(10u, 18u, PSTR("=== UzeNetIRC v" IRC_APP_VERSION " Initializing ==="), 48u);
    set_row_colors(12u, th.chat_bg, th.style_fg[LSTYLE_SELF]);
    vram_put_str_P(12u, 10u, status_pgm, 64u);
    set_row_colors(27u, th.hint_bg, th.hint_fg);
    vram_put_str_P(27u, 1u, PSTR("Mode 80 (80x28 CP437) | 23LC1024 128K SPI RAM | ESP8266 PA7 + UMX1 Hub"), 78u);
}

/* =========================================================================
 * Audio Chimes (non-blocking inline mixer channel 0)
 * ========================================================================= */
void IrcUiSfx(uint8_t sfx_id) {
    if (!g_cfg.sound_on) return;
    sfx_kind  = sfx_id;
    sfx_stage = 0u;
    sfx_timer = 1u;
}

void IrcUiTickAudio(void) {
    if (!sfx_timer) return;
    if (--sfx_timer > 0u) return;

    if (sfx_kind == SFX_BEEP_MENTION) {
        if (sfx_stage == 0u)      { SetMixerNote(0u, 76u); SetMixerVolume(0u, 110u); sfx_timer = 5u; sfx_stage = 1u; }
        else if (sfx_stage == 1u) { SetMixerNote(0u, 83u); SetMixerVolume(0u, 110u); sfx_timer = 7u; sfx_stage = 2u; }
        else                      { SetMixerVolume(0u, 0u); sfx_kind = 0u; }
    } else if (sfx_kind == SFX_BEEP_PM) {
        if (sfx_stage == 0u)      { SetMixerNote(0u, 72u); SetMixerVolume(0u, 90u); sfx_timer = 4u; sfx_stage = 1u; }
        else if (sfx_stage == 1u) { SetMixerNote(0u, 79u); SetMixerVolume(0u, 90u); sfx_timer = 6u; sfx_stage = 2u; }
        else                      { SetMixerVolume(0u, 0u); sfx_kind = 0u; }
    } else if (sfx_kind == SFX_BEEP_CONN) {
        if (sfx_stage == 0u)      { SetMixerNote(0u, 60u); SetMixerVolume(0u, 80u); sfx_timer = 4u; sfx_stage = 1u; }
        else if (sfx_stage == 1u) { SetMixerNote(0u, 67u); SetMixerVolume(0u, 80u); sfx_timer = 4u; sfx_stage = 2u; }
        else if (sfx_stage == 2u) { SetMixerNote(0u, 72u); SetMixerVolume(0u, 80u); sfx_timer = 6u; sfx_stage = 3u; }
        else                      { SetMixerVolume(0u, 0u); sfx_kind = 0u; }
    } else if (sfx_kind == SFX_BEEP_ERR) {
        if (sfx_stage == 0u)      { SetMixerNote(0u, 45u); SetMixerVolume(0u, 100u); sfx_timer = 8u; sfx_stage = 1u; }
        else                      { SetMixerVolume(0u, 0u); sfx_kind = 0u; }
    } else {
        if (sfx_stage == 0u)      { SetMixerNote(0u, 88u); SetMixerVolume(0u, 45u); sfx_timer = 2u; sfx_stage = 1u; }
        else                      { SetMixerVolume(0u, 0u); sfx_kind = 0u; }
    }
}

/* =========================================================================
 * On-Screen Keyboard (OSK) for SNES Controller (5 rows x 13 cells)
 * ========================================================================= */
static const char osk_lo[4][14] PROGMEM = {
    "1234567890-=/",
    "qwertyuiop[]#",
    "asdfghjkl;':@",
    "zxcvbnm,.?!_*"
};
static const char osk_hi[4][14] PROGMEM = {
    "!@#$%^&*()_+/",
    "QWERTYUIOP{}~",
    "ASDFGHJKL:\"<>",
    "ZXCVBNM;?|\\`-"
};

#define OSK_MACRO_CNT 8u
static const char osk_macros[OSK_MACRO_CNT][8] PROGMEM = {
    "SHF", "SPC", "DEL", "TAB", "SND", "/join ", "/nick ", "/me "
};

uint8_t IrcOskRowLen(uint8_t row) {
    return (row < 4u) ? 13u : OSK_MACRO_CNT;
}

void IrcOskActivateCell(uint8_t row, uint8_t col) {
    if (row < 4u) {
        if (col >= 13u) col = 12u;
        char ch = (char)pgm_read_byte(g_osk_shift ? &osk_hi[row][col] : &osk_lo[row][col]);
        IrcProtoInputChar(ch);
        IrcUiSfx(SFX_BEEP_CLICK);
        return;
    }
    switch (col) {
        case 0u: g_osk_shift ^= 1u; g_ui_dirty |= DIRTY_CHAT; break;
        case 1u: IrcProtoInputChar(' '); break;
        case 2u: IrcProtoInputBksp(); break;
        case 3u: IrcProtoTabComplete(); break;
        case 4u: g_overlay = OVL_NONE; IrcProtoSubmitInput(); g_ui_dirty |= DIRTY_ALL; break;
        case 5u:
        case 6u:
        case 7u: {
            char tmp[8];
            strcpy_P(tmp, osk_macros[col]);
            for (uint8_t i = 0u; tmp[i]; i++) IrcProtoInputChar(tmp[i]);
            break;
        }
        default: break;
    }
}

/* =========================================================================
 * Overlay Renderers (drawn cleanly over chat viewport rows 2..24)
 * ========================================================================= */
static void draw_box_border(uint8_t r0, uint8_t r1, const char *title_pgm) __attribute__((noinline));
static void draw_box_border(uint8_t r0, uint8_t r1, const char *title_pgm) {
    vram_fill_row(r0, CP_HLINE);
    vram[(uint16_t)r0 * IRC_COLS + 0u]  = CP_TL;
    vram[(uint16_t)r0 * IRC_COLS + 79u] = CP_TR;
    vram_put_str_P(r0, 3u, title_pgm, 70u);

    vram_fill_row(r1, CP_HLINE);
    vram[(uint16_t)r1 * IRC_COLS + 0u]  = CP_BL;
    vram[(uint16_t)r1 * IRC_COLS + 79u] = CP_BR;
}

static void render_osk_overlay(const irc_theme_t *th) __attribute__((noinline));
static void render_osk_overlay(const irc_theme_t *th) {
    set_row_colors(17u, th->top_bg, th->top_fg);
    draw_box_border(17u, 24u, PSTR(" On-Screen Keyboard [A:Type B:Close L/R:Win St:Send] "));
    set_row_colors(24u, th->ovl_bg, th->ovl_fg);

    for (uint8_t kr = 0u; kr < 4u; kr++) {
        uint8_t vr = (uint8_t)(18u + kr);
        draw_box_row(vr, (g_osk_row == kr) ? th->tab_bg : th->ovl_bg,
                         (g_osk_row == kr) ? th->tab_fg : th->ovl_fg);
        for (uint8_t kc = 0u; kc < 13u; kc++) {
            uint8_t x = (uint8_t)(2u + kc * 6u);
            char ch = (char)pgm_read_byte(g_osk_shift ? &osk_hi[kr][kc] : &osk_lo[kr][kc]);
            if (g_osk_row == kr && g_osk_col == kc) {
                vram[(uint16_t)vr * IRC_COLS + x]      = '[';
                vram[(uint16_t)vr * IRC_COLS + x + 1u] = (uint8_t)ch;
                vram[(uint16_t)vr * IRC_COLS + x + 2u] = ']';
            } else {
                vram[(uint16_t)vr * IRC_COLS + x + 1u] = (uint8_t)ch;
            }
        }
    }

    draw_box_row(22u, (g_osk_row == 4u) ? th->tab_bg : th->ovl_bg,
                      (g_osk_row == 4u) ? th->tab_fg : th->ovl_fg);
    uint8_t x = 2u;
    for (uint8_t mc = 0u; mc < OSK_MACRO_CNT; mc++) {
        char lbl[10];
        strcpy_P(lbl, osk_macros[mc]);
        uint8_t l = (uint8_t)strlen(lbl);
        if (g_osk_row == 4u && g_osk_col == mc) {
            vram[22u * IRC_COLS + x] = '[';
            vram_put_str(22u, (uint8_t)(x + 1u), lbl, l);
            vram[22u * IRC_COLS + x + 1u + l] = ']';
        } else {
            vram_put_str(22u, (uint8_t)(x + 1u), lbl, l);
        }
        x = (uint8_t)(x + l + 3u);
    }

    draw_box_row(23u, th->ovl_bg, th->style_fg[LSTYLE_TOPIC]);
    vram_put_str_P(23u, 2u, g_osk_shift
        ? PSTR("UPPER | Y:Bksp  X:Space  Start:Send  B/Esc:Close")
        : PSTR("lower | Y:Bksp  X:Space  Start:Send  B/Esc:Close"), 76u);
}

static void render_servers_overlay(const irc_theme_t *th) __attribute__((noinline));
static void render_servers_overlay(const irc_theme_t *th) {
    set_row_colors(4u, th->top_bg, th->top_fg);
    draw_box_border(4u, 19u, PSTR(" Server Bookmarks [Up/Dn:Sel  A/Enter:Connect  B/Esc:Close] "));
    set_row_colors(19u, th->ovl_bg, th->ovl_fg);

    draw_box_row(5u, th->ovl_bg, th->style_fg[LSTYLE_TOPIC]);
    vram_put_str_P(5u, 3u, PSTR("#  NAME            HOST                     PORT   CHAN"), 74u);

    for (uint8_t i = 0u; i < IRC_MAX_BOOKMARKS; i++) {
        uint8_t vr = (uint8_t)(6u + i);
        uint8_t sel = (g_ovl_sel == i);
        draw_box_row(vr, sel ? th->sel_bg : th->ovl_bg, sel ? th->sel_fg : th->ovl_fg);

        irc_bookmark_t bm;
        memcpy_P(&bm, &g_default_servers[i], sizeof(bm));
        if (i == 6u && g_cfg.cur_host[0]) {
            strncpy(bm.host, g_cfg.cur_host, sizeof(bm.host) - 1u);
            bm.port = g_cfg.cur_port;
            strncpy(bm.auto_chan, g_cfg.auto_chan, sizeof(bm.auto_chan) - 1u);
        }
        char line[76];
        snprintf_P(line, sizeof(line), PSTR("%c %u %-15s %-24s %-6u %s"),
                   sel ? '>' : ' ', (unsigned)(i + 1u), bm.label, bm.host,
                   (unsigned)bm.port, bm.auto_chan);
        vram_put_str(vr, 2u, line, 76u);
    }

    for (uint8_t vr = (uint8_t)(6u + IRC_MAX_BOOKMARKS); vr < 19u; vr++) draw_box_row(vr, th->ovl_bg, th->style_fg[LSTYLE_SERVER]);
    char info[76];
    snprintf_P(info, sizeof(info), PSTR("Nick: %-14s Hub:%u.%u.%u.%u:%u Coproc:%c Flash:%c"),
               g_cfg.nick, g_cfg.hub_ip[0], g_cfg.hub_ip[1], g_cfg.hub_ip[2], g_cfg.hub_ip[3],
               (unsigned)g_cfg.hub_port, g_coproc_ok ? 'Y' : 'N', g_flash_ok ? 'Y' : 'N');
    vram_put_str(15u, 3u, info, 74u);
    vram_put_str_P(17u, 3u, PSTR("Cmds: /connect host:port  /hub ip:port  /nick name  /save"), 74u);
}

static void render_chanlist_overlay(const irc_theme_t *th) __attribute__((noinline));
static void render_chanlist_overlay(const irc_theme_t *th) {
    set_row_colors(3u, th->top_bg, th->top_fg);
    draw_box_border(3u, 22u, PSTR(" /LIST Browser (128K SPI RAM) [A/Enter:Join  R/Y:Refresh] "));
    set_row_colors(22u, th->ovl_bg, th->ovl_fg);

    draw_box_row(4u, th->ovl_bg, th->style_fg[LSTYLE_TOPIC]);
    char hdr[76];
    snprintf_P(hdr, sizeof(hdr), PSTR("CHANNEL                  USERS  TOPIC  (%u/%u)"),
               (unsigned)g_list_count, (unsigned)IRC_MAX_LIST_CHANS);
    vram_put_str(4u, 3u, hdr, 74u);

    for (uint8_t i = 0u; i < 17u; i++) {
        uint8_t vr = (uint8_t)(5u + i);
        uint16_t idx = (uint16_t)g_ovl_scroll + i;
        if (g_list_count == 0u) {
            draw_box_row(vr, th->ovl_bg, th->style_fg[LSTYLE_SERVER]);
            if (i == 2u) vram_put_str_P(vr, 4u, PSTR("No channels cached. Connect & type /list (or press R/Y)."), 72u);
        } else if (idx < g_list_count) {
            uint8_t sel = (idx == g_ovl_sel);
            draw_box_row(vr, sel ? th->sel_bg : th->ovl_bg, sel ? th->sel_fg : th->ovl_fg);
            irc_list_rec_t r;
            IrcListGet(idx, &r);
            char line[76];
            snprintf_P(line, sizeof(line), PSTR("%c %-23s %5u  %.40s"),
                       sel ? '>' : ' ', r.chan, (unsigned)r.users, r.topic);
            vram_put_str(vr, 2u, line, 76u);
        } else {
            draw_box_row(vr, th->ovl_bg, th->ovl_fg);
        }
    }
}

static const char cmd_palette[] PROGMEM =
    "1. Server Bookmarks / Connect (F2)\0"
    "2. Join #uzebox\0"
    "3. Channel /LIST Browser (F4)\0"
    "4. Refresh /NAMES\0"
    "5. Toggle Nick Sidebar (F3)\0"
    "6. Cycle Color Theme (F5)\0"
    "7. Toggle Timestamps (/ts)\0"
    "8. Toggle Audio Chimes (/sound)\0"
    "9. Save Config to ESP Flash (/save)\0"
    "10. Disconnect (/quit)\0";

static PGM_P nth_zstr_P(PGM_P p, uint8_t idx) __attribute__((noinline));
static PGM_P nth_zstr_P(PGM_P p, uint8_t idx) {
    while (idx--) { while (pgm_read_byte(p++)) {} }
    return p;
}

static void render_commands_overlay(const irc_theme_t *th) __attribute__((noinline));
static void render_commands_overlay(const irc_theme_t *th) {
    set_row_colors(5u, th->top_bg, th->top_fg);
    draw_box_border(5u, 17u, PSTR(" Quick Commands [Up/Dn:Move  A/Enter:Run  B/Esc:Close] "));
    set_row_colors(17u, th->ovl_bg, th->ovl_fg);

    for (uint8_t i = 0u; i < 10u; i++) {
        uint8_t vr = (uint8_t)(6u + i);
        uint8_t sel = (g_ovl_sel == i);
        draw_box_row(vr, sel ? th->sel_bg : th->ovl_bg, sel ? th->sel_fg : th->ovl_fg);
        vram[(uint16_t)vr * IRC_COLS + 3u] = sel ? CP_ARROW_R : ' ';
        vram_put_str_P(vr, 5u, nth_zstr_P(cmd_palette, i), 70u);
    }
    draw_box_row(16u, th->ovl_bg, th->style_fg[LSTYLE_TOPIC]);
    char tname[10];
    strcpy_P(tname, th->name);
    char st[76];
    snprintf_P(st, sizeof(st), PSTR("Theme:%-6s  TS:%u  Sound:%u  Nickbar:%u"),
               tname, (unsigned)g_cfg.timestamps, (unsigned)g_cfg.sound_on, (unsigned)g_cfg.show_nickbar);
    vram_put_str(16u, 3u, st, 74u);
}

static const char help_lines[] PROGMEM =
    "KEYBOARD: Enter=Send | Tab=Complete | Up/Dn=History | PgUp/Dn=Scroll\0"
    "  Alt+1..8=Window | Ctrl+A/E/U/K/N/P | F1:Help F2:Srv F3:Nicks F4:List\0"
    "  F5:Theme  F6:OSK  F7:Cmds  F8:Connect/Disconnect\0"
    "CONTROLLER: A=OSK | B=Close/Live | X=Nickbar | Y=Cmds | L/R=Window\0"
    "  Start=Servers | Select=/list | D-Pad=Scroll / Navigate\0"
    "CMDS: /connect [h:p] /nick /join /part /msg /query /notice /me /topic\0"
    "  /names /whois /who /mode /kick /invite /away /list /ignore /unignore\0"
    "  /hl /clear /close /win /theme /ts /sound /hub /save /raw /quit\0"
    "HW: Mode 80 (80x28 CP437) | 128K SPI RAM (1024 lines, 7x64 nicks)\0"
    "  UzeNet Coprocessor: PA7 @ 894k bps, UMX1 TCP + NTP, 4MiB Flash\0";

static void render_help_overlay(const irc_theme_t *th) __attribute__((noinline));
static void render_help_overlay(const irc_theme_t *th) {
    set_row_colors(6u, th->top_bg, th->top_fg);
    draw_box_border(6u, 17u, PSTR(" UzeNetIRC v" IRC_APP_VERSION " Help [Press B or Esc to close] "));
    set_row_colors(17u, th->ovl_bg, th->ovl_fg);
    for (uint8_t i = 0u; i < 10u; i++) {
        uint8_t vr = (uint8_t)(7u + i);
        draw_box_row(vr, th->ovl_bg, (i == 0u || i == 3u || i == 5u || i == 8u) ? th->style_fg[LSTYLE_TOPIC] : th->ovl_fg);
        vram_put_str_P(vr, 2u, nth_zstr_P(help_lines, i), 76u);
    }
}

static const char nick_acts[] PROGMEM =
    "1. Open Private Message (/query)\0"
    "2. WHOIS User (/whois)\0"
    "3. CTCP PING User\0"
    "4. Toggle Ignore User\0";

static void render_nickact_overlay(const irc_theme_t *th) __attribute__((noinline));
static void render_nickact_overlay(const irc_theme_t *th) {
    char pfx, nbuf[16];
    IrcNickGet(g_cur_win, g_nick_sel, &pfx, nbuf);
    set_row_colors(8u, th->top_bg, th->top_fg);
    draw_box_border(8u, 14u, PSTR(" User Action [A/Enter:Run  B/Esc:Close] "));
    set_row_colors(14u, th->ovl_bg, th->ovl_fg);
    draw_box_row(9u, th->ovl_bg, th->style_fg[LSTYLE_TOPIC]);
    char hdr[48];
    snprintf_P(hdr, sizeof(hdr), PSTR("Selected User: %c%s"), pfx, nbuf);
    vram_put_str(9u, 3u, hdr, 74u);

    for (uint8_t i = 0u; i < 4u; i++) {
        uint8_t vr = (uint8_t)(10u + i);
        uint8_t sel = (g_ovl_sel == i);
        draw_box_row(vr, sel ? th->sel_bg : th->ovl_bg, sel ? th->sel_fg : th->ovl_fg);
        vram[(uint16_t)vr * IRC_COLS + 3u] = sel ? CP_ARROW_R : ' ';
        vram_put_str_P(vr, 5u, nth_zstr_P(nick_acts, i), 70u);
    }
}

/* =========================================================================
 * Main 80x28 Screen Renderer (incremental by dirty bits)
 * ========================================================================= */
static void render_top_row(const irc_theme_t *th) __attribute__((noinline));
static void render_top_row(const irc_theme_t *th) {
    irc_win_meta_t meta;
    IrcWinGetMeta(g_cur_win, &meta);
    vram_fill_row(0u, ' ');
    set_row_colors(0u, th->top_bg, th->top_fg);
    char bar[81];
    snprintf_P(bar, sizeof(bar), PSTR(" UzeNetIRC %c %-12.12s %c %-42.42s %c [%02u:%02u]"),
               (char)CP_VLINE, meta.name,
               (char)CP_VLINE, meta.topic,
               (char)CP_VLINE, (unsigned)g_clk_hour, (unsigned)g_clk_min);
    vram_put_str(0u, 0u, bar, 80u);
}

static void render_status_row(const irc_theme_t *th) __attribute__((noinline));
static void render_status_row(const irc_theme_t *th) {
    vram_fill_row(IRC_STATUS_ROW, ' ');
    set_row_colors(IRC_STATUS_ROW, th->status_bg, th->status_fg);
    irc_win_meta_t meta;
    IrcWinGetMeta(g_cur_win, &meta);
    char scr[10];
    if (g_wins[g_cur_win].scroll_back == 0u) strcpy_P(scr, PSTR("LIVE"));
    else snprintf_P(scr, sizeof(scr), PSTR("-%u"), (unsigned)g_wins[g_cur_win].scroll_back);
    char sbar[81];
    snprintf_P(sbar, sizeof(sbar),
               PSTR(" [%-.12s] [%-.12s%S%-.6s] U:%-2u %c Lag:%3ums %c Scr:%-4s %c %cP %c %c"),
               g_cfg.nick, meta.name,
               meta.modes[0] ? PSTR(" ") : PSTR(""), meta.modes,
               (unsigned)g_wins[g_cur_win].nick_count,
               (char)CP_VLINE, (unsigned)g_lag_ms,
               (char)CP_VLINE, scr,
               (char)CP_VLINE, g_coproc_ok ? 'C' : 'L',
               (char)CP_VLINE, g_ps2_ok ? 'K' : 'P');
    vram_put_str(IRC_STATUS_ROW, 0u, sbar, 80u);
}

static void render_chat_rows(const irc_theme_t *th) __attribute__((noinline));
static void render_chat_rows(const irc_theme_t *th) {
    uint8_t show_nb = (g_cfg.show_nickbar && g_wins[g_cur_win].type == WTYPE_CHAN && g_overlay == OVL_NONE);
    uint8_t chat_w  = show_nb ? IRC_CHAT_W_SPLIT : IRC_CHAT_W_FULL;
    uint8_t total   = g_wins[g_cur_win].count;
    uint8_t sb      = g_wins[g_cur_win].scroll_back;
    uint8_t max_sb  = (total > IRC_CHAT_ROWS) ? (uint8_t)(total - IRC_CHAT_ROWS) : 0u;
    if (sb > max_sb) { sb = max_sb; g_wins[g_cur_win].scroll_back = sb; }
    uint8_t vis_end   = (uint8_t)(total - sb);
    uint8_t vis_start = (vis_end > IRC_CHAT_ROWS) ? (uint8_t)(vis_end - IRC_CHAT_ROWS) : 0u;

    irc_line_rec_t rec;
    for (uint8_t i = 0u; i < IRC_CHAT_ROWS; i++) {
        uint8_t vr = (uint8_t)(IRC_CHAT_Y0 + i);
        vram_fill_row(vr, ' ');
        uint8_t lidx = (uint8_t)(vis_start + i);
        if (lidx < vis_end) {
            IrcWinReadLine(g_cur_win, lidx, &rec);
            uint8_t st = (rec.style < 10u) ? rec.style : LSTYLE_NORMAL;
            uint8_t bg = (st == LSTYLE_HIGHLIGHT) ? th->hl_bg : th->chat_bg;
            set_row_colors(vr, bg, th->style_fg[st]);
            uint8_t clen = (rec.len > chat_w) ? chat_w : rec.len;
            for (uint8_t c = 0u; c < clen; c++) {
                uint8_t ch = (uint8_t)rec.text[c];
                vram[(uint16_t)vr * IRC_COLS + c] = (ch >= 32u) ? ch : ' ';
            }
        } else {
            set_row_colors(vr, th->chat_bg, th->style_fg[LSTYLE_NORMAL]);
        }

        if (show_nb) {
            vram[(uint16_t)vr * IRC_COLS + IRC_NICKBAR_X] = CP_VLINE;
            if (i == 0u) {
                char uh[17];
                snprintf_P(uh, sizeof(uh), PSTR(" Users (%u)%c"),
                           (unsigned)g_wins[g_cur_win].nick_count,
                           g_nick_focus ? '*' : ' ');
                vram_put_str(vr, (uint8_t)(IRC_NICKBAR_X + 1u), uh, IRC_NICKBAR_W);
            } else if (i == 1u) {
                for (uint8_t k = 0u; k < IRC_NICKBAR_W; k++)
                    vram[(uint16_t)vr * IRC_COLS + IRC_NICKBAR_X + 1u + k] = CP_HLINE;
            } else {
                uint8_t ni = (uint8_t)(g_wins[g_cur_win].nick_scroll + (i - 2u));
                if (ni < g_wins[g_cur_win].nick_count) {
                    char pfx, nbuf[16];
                    IrcNickGet(g_cur_win, ni, &pfx, nbuf);
                    char nb[17];
                    snprintf_P(nb, sizeof(nb), PSTR("%c%c%-13.13s"),
                               (g_nick_focus && ni == g_nick_sel) ? '>' : ' ',
                               pfx, nbuf);
                    vram_put_str(vr, (uint8_t)(IRC_NICKBAR_X + 1u), nb, IRC_NICKBAR_W);
                    if (g_nick_focus && ni == g_nick_sel)
                        set_row_colors(vr, th->sel_bg, th->sel_fg);
                }
            }
        }
    }
}

void IrcUiRender(void) {
    if (!g_ui_dirty) return;
    irc_theme_t th_buf;
    IrcUiGetTheme(g_cfg.theme, &th_buf);
    const irc_theme_t *th = &th_buf;

    /* Row 0: Title + Channel + Topic + [HH:MM] Clock */
    if (g_ui_dirty & DIRTY_TOP) render_top_row(th);

    /* Row 1: Window Tabs + Connection Badge */
    if (g_ui_dirty & DIRTY_TABS) {
        vram_fill_row(1u, ' ');
        set_row_colors(1u, th->tab_bg, th->tab_fg);
        uint8_t x = 1u;
        for (uint8_t w = 0u; w < IRC_MAX_WINDOWS; w++) {
            if (g_wins[w].type == WTYPE_UNUSED) continue;
            char tag[18];
            char mark = (w == g_cur_win) ? '*' :
                        (g_wins[w].unread == 3u) ? '!' :
                        (g_wins[w].unread == 2u) ? '+' :
                        (g_wins[w].unread == 1u) ? '.' : ' ';
            if (w == g_cur_win)
                snprintf_P(tag, sizeof(tag), PSTR("[%u:%-.8s]"), (unsigned)(w + 1u), g_wins[w].short_name);
            else
                snprintf_P(tag, sizeof(tag), PSTR(" %u:%-.7s%c"), (unsigned)(w + 1u), g_wins[w].short_name, mark);
            uint8_t l = (uint8_t)strlen(tag);
            if (x + l < 67u) {
                vram_put_str(1u, x, tag, l);
                x = (uint8_t)(x + l);
            }
        }
        PGM_P st_p = (g_conn_state == CONN_ONLINE)   ? PSTR("[ONLINE]")  :
                     (g_conn_state == CONN_REGISTER) ? PSTR("[REG...]")  :
                     (g_conn_state == CONN_TCP_DIAL) ? PSTR("[DIAL...]") :
                     (g_conn_state == CONN_HUB_WAIT) ? PSTR("[HUB...]")  : PSTR("[OFFLINE]");
        vram_put_str_P(1u, 70u, st_p, 10u);
    }

    /* Rows 2..24: Scrollable Chat Viewport (+ Optional Nick Sidebar + Overlays) */
    if (g_ui_dirty & DIRTY_CHAT) {
        render_chat_rows(th);

        /* Draw active overlay on top */
        if (g_overlay == OVL_OSK)      render_osk_overlay(th);
        else if (g_overlay == OVL_SERVERS)  render_servers_overlay(th);
        else if (g_overlay == OVL_CHANLIST) render_chanlist_overlay(th);
        else if (g_overlay == OVL_COMMANDS) render_commands_overlay(th);
        else if (g_overlay == OVL_HELP)     render_help_overlay(th);
        else if (g_overlay == OVL_NICKACT)  render_nickact_overlay(th);
    }

    /* Row 25: Status Bar */
    if (g_ui_dirty & DIRTY_STATUS) render_status_row(th);

    /* Row 26: Input Bar (with horizontal scroll + visible block cursor) */
    if (g_ui_dirty & DIRTY_INPUT) {
        vram_fill_row(IRC_INPUT_ROW, ' ');
        set_row_colors(IRC_INPUT_ROW, th->input_bg, th->input_fg);
        vram[IRC_INPUT_ROW * IRC_COLS + 0u] = '>';
        vram[IRC_INPUT_ROW * IRC_COLS + 1u] = ' ';
        uint8_t view_w = 77u;
        uint8_t start = 0u;
        if (g_input_cur >= view_w) start = (uint8_t)(g_input_cur - view_w + 1u);
        for (uint8_t i = 0u; i < view_w; i++) {
            uint8_t idx = (uint8_t)(start + i);
            uint8_t ch = (idx < g_input_len) ? (uint8_t)g_input[idx] : ' ';
            if (idx == g_input_cur) ch = (idx < g_input_len) ? ch : (uint8_t)'_';
            vram[IRC_INPUT_ROW * IRC_COLS + 2u + i] = (ch >= 32u) ? ch : ' ';
        }
        /* Highlight cursor cell cleanly */
        uint8_t cx = (uint8_t)(2u + (g_input_cur - start));
        if (cx < IRC_COLS && g_input_cur == g_input_len)
            vram[IRC_INPUT_ROW * IRC_COLS + cx] = CP_BLOCK;
    }

    /* Row 27: Context-sensitive Key / Controller Hint Bar */
    if (g_ui_dirty & DIRTY_HINT) {
        vram_fill_row(IRC_HINT_ROW, ' ');
        set_row_colors(IRC_HINT_ROW, th->hint_bg, th->hint_fg);
        if (g_overlay != OVL_NONE) {
            vram_put_str_P(IRC_HINT_ROW, 1u,
                PSTR("D-Pad/Arrows:Navigate   A/Enter:Confirm   B/Esc:Close   L/R:Switch Window"), 78u);
        } else if (g_nick_focus) {
            vram_put_str_P(IRC_HINT_ROW, 1u,
                PSTR("NICK LIST: Up/Dn:Select  A/Enter:Actions (PM/WHOIS)  X/B/Esc:Back to Chat"), 78u);
        } else {
            vram_put_str_P(IRC_HINT_ROW, 1u,
                PSTR("F1:Help F2:Srv F3:Nicks F4:List F5:Thm F6:OSK | Pad:A=OSK X=Nks Y=Cmd St=Srv"), 78u);
        }
    }

    g_ui_dirty = 0u;
}
