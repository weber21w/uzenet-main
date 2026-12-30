/*
 * main.c - UzeNetBrowser v2 (UZWEB201, Build 1): Visual + Reader Hybrid Web Browser
 *          with Embedded 30fps YouTube/CCC Video Playback on ATmega644 + 128 KiB SPI RAM.
 *
 * Uses the cycle-exact Dual-Mode CCC NTSC engine (video_ccc.S, 1,344 active cycles exact):
 *   - Mode 0 (Visual Web):  192x144 (48x36 4x4 RGB332 blocks, 192x128 live Chromium viewport)
 *   - Mode 1 (Reader/Home): 224x144 (28x36 8x4 RGB332 blocks, 56x16 crisp colored DOM text)
 *   - Embedded Video:       Live 30fps CCC + 15,734 Hz 4-bit IMA-ADPCM via Stream 1!
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>

#include "uzenettube_config.h"
#include "spiram_ring.h"
#include "uart_burst.h"
#include "stream_decoder.h"
#include "snes_pad.h"
#include "coproc_if.h"
#include "browser_ui.h"

/* Official UzeNet ROM release identity marker (20 bytes in Flash: UZROMID1 + UZWEB201 + build_le32) */
typedef struct __attribute__((packed)) {
    char     magic[8];
    char     rom_id[8];
    uint32_t build;
} UzenetRomIdentityMarker;

static const UzenetRomIdentityMarker g_uzenet_rom_id PROGMEM __attribute__((used)) = {
    { 'U','Z','R','O','M','I','D','1' },
    { 'U','Z','W','E','B','2','0','1' },
    UZWEB2_BUILD_NUM
};

extern void sync_wait_jitter(uint8_t delta);
extern void ccc_render_osd_bar(uint8_t fill_px, uint8_t fill_col, uint8_t track_col);

#define NTSC_CYCLES_PER_LINE  1820
#define PREFETCH_ROW0_START   40
#define ACTIVE_START_LINE     46
#define OSD_START_LINE        190
#define OSD_END_LINE          192
#define TOTAL_LINES           262

#define COL_TRACK_BG          0x49
#define COL_BUF_HEALTHY       0x38
#define COL_BUF_BUFFERING     0x3F
#define COL_BUF_PAUSED        0xF8
#define COL_BUF_LOW_ERR       0x07

/* Shared with naked ASM TIMER1_COMPA_vect in video_ccc.S */
volatile uint16_t g_scanline = 0;
volatile uint8_t  g_video_spi_enable = 0;
volatile uint8_t  g_video_mode = 1;      /* Boot directly into Mode 1 56x18 Home Speed Dial! */
volatile uint8_t  g_in_stream_mode = 0;
uint8_t           g_jitter_base = 255;
uint8_t           g_spi_trash[48];

static volatile uint8_t  g_vblank_flag = 0;
static volatile uint8_t  g_osd_visible = 1;
static volatile uint8_t  g_osd_fill_px = 0;
static volatile uint8_t  g_osd_color   = COL_BUF_BUFFERING;

static SpiRamRing     g_spiram_ring;
static UartBurstState g_burst;
static StreamPlayer   g_player;
static SnesPadState   g_pad;
static BrowserUi      g_ui;
static uint8_t        g_pending_ctrl_cmd = 0;
static uint8_t        g_stream_kbps = 24;
static uint16_t       g_last_underruns = 0;
static uint8_t        g_pending_rate_kbps = 0;

static inline void delay_loops8(uint8_t loops) {
    __asm__ __volatile__ ("1: dec %0\n\tbrne 1b\n\t" : "+r" (loops));
}

static inline void delay_loops16(uint16_t loops) {
    __asm__ __volatile__ ("1: sbiw %0, 1\n\tbrne 1b\n\t" : "+w" (loops));
}

static void wait_vblank(void) {
    while (!g_vblank_flag) { }
    g_vblank_flag = 0;
}

static void __attribute__((noinline)) isr_vsync_line(uint16_t line) {
    if (line < 3 || (line >= 6 && line < 9)) {
        delay_loops8(7);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
        delay_loops16(209);
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops8(22);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    } else {
        delay_loops16(180);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
        delay_loops8(45);
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops16(193);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    }
}

static void __attribute__((noinline)) isr_prefetch_row0(uint8_t chunk) {
    if (chunk == 0) spiram_seq_read_begin(SPIRAM_FB_BASE);
    uint8_t *dst = &ccc_row_buf[0][(uint8_t)(chunk << 5)];
    uint8_t n = (g_video_mode && chunk == 5u) ? 8u : 32u;
    for (uint8_t i = 0; i < n; i++) *dst++ = spiram_read_byte_fast();
}

static void __attribute__((noinline)) isr_render_osd(void) {
    while (TCNT1 < 456u) { }
    sync_wait_jitter((uint8_t)(TCNT1L - (uint8_t)(456u & 0xFFu)));
    ccc_render_osd_bar(g_osd_fill_px, g_osd_color, COL_TRACK_BG);
}

static inline void feed_audio_pwm(void) {
    if (g_in_stream_mode) {
        uint16_t rp = g_audio_rpos;
        AUDIO_PWM_REG = g_audio_ring[rp];
        g_audio_rpos = (rp + 1u) & AUDIO_RING_MASK;
    } else {
        AUDIO_PWM_REG = 128;
    }
}

void isr_blank_line_c(void) {
    uint16_t line = g_scanline;
    if (line < 9u) {
        isr_vsync_line(line);
        feed_audio_pwm();
    } else {
        feed_audio_pwm();
        if (g_video_spi_enable) {
            if (line >= PREFETCH_ROW0_START && line < ACTIVE_START_LINE) {
                isr_prefetch_row0((uint8_t)(line - PREFETCH_ROW0_START));
            } else if (g_in_stream_mode &&
                       (g_osd_visible || g_player.state != PLAYER_PLAYING) &&
                       line >= OSD_START_LINE && line < OSD_END_LINE) {
                isr_render_osd();
            }
        }
    }
    if (line == OSD_END_LINE) g_vblank_flag = 1;
    line++;
    if (line >= TOTAL_LINES) line = 0;
    g_scanline = line;
}

static void update_osd_bar(void) {
    uint32_t kb = g_spiram_ring.count >> 10;
    if (kb > 128) kb = 128;
    g_osd_fill_px = (uint8_t)(kb >> 1);
    switch (g_player.state) {
        case PLAYER_PLAYING: g_osd_color = (kb < 24) ? COL_BUF_LOW_ERR : COL_BUF_HEALTHY; break;
        case PLAYER_PAUSED:  g_osd_color = COL_BUF_PAUSED; break;
        case PLAYER_ERROR:   g_osd_color = COL_BUF_LOW_ERR; break;
        default:             g_osd_color = COL_BUF_BUFFERING; break;
    }
}

/* ==================== Embedded Video Mode ==================== */

static void enter_video_playback(void) {
    wait_vblank();
    g_video_spi_enable = 0;
    g_video_mode = 0;
    g_ui.screen = SCR_VIDEO;
    spiram_ring_reset(&g_spiram_ring);
    uart_burst_reset(&g_burst);
    stream_player_init(&g_player);
    bui_draw_buffering(&g_ui);
    g_pending_ctrl_cmd = 0;
    g_stream_kbps = coproc_is_turbo() ? 24u : 14u;
    g_last_underruns = 0;
    g_pending_rate_kbps = 0;

    coproc_enter_stream_mode(UZENETTUBE_DEFAULT_UBRR);
    wait_vblank();
    g_video_spi_enable = 1;
    g_in_stream_mode = 1;
}

static void exit_video_playback(void) {
    uart_burst_vblank_poll(&g_burst, &g_spiram_ring, CMD_STOP);
    g_in_stream_mode = 0;
    wait_vblank();
    coproc_exit_stream_mode();
    g_ui.screen = g_ui.has_page ? SCR_PAGE : SCR_HOME;
    g_ui.fb_mode = (g_ui.screen == SCR_HOME) ? 1u : g_ui.view_mode;
    g_video_mode = g_ui.fb_mode;
    bui_set_status_P(&g_ui, PSTR("VIDEO STOPPED - READY"));
    g_ui.dirty = 1;
}

static void seek_video_playback(int16_t delta_sec) {
    g_in_stream_mode = 0;
    uint8_t f[6] = {
        BMSG_VIDEO_CMD, 3, 0,
        1u,
        (uint8_t)((uint16_t)delta_sec & 0xFFu),
        (uint8_t)((uint16_t)delta_sec >> 8)
    };
    coproc_send_raw(f, 6);

    uint8_t mtype = 0;
    uint16_t plen = 0;
    uint8_t ack[8];
    if (!coproc_recv_header(&mtype, &plen, 6000) || mtype != BMSG_VIDEO_START ||
        !coproc_recv_payload(ack, plen, sizeof(ack))) {
        if (plen > 0 && mtype != BMSG_VIDEO_START) (void)coproc_recv_payload(0, plen, 0);
        exit_video_playback();
        return;
    }
    wait_vblank();
    spiram_ring_reset(&g_spiram_ring);
    uart_burst_reset(&g_burst);
    g_player.state = PLAYER_PREBUFFER;
    g_player.field_in_tick = 0;
    g_player.kf_half_pending = 0;
    g_player.stall_fields = 0;
    g_pending_ctrl_cmd = 0;
    coproc_enter_stream_mode(UZENETTUBE_DEFAULT_UBRR);
    wait_vblank();
    g_in_stream_mode = 1;
}

/* ==================== Browser RPC Transactions ==================== */

static void parse_page_info(const uint8_t *buf, uint16_t len) {
    if (len < 7u) return;
    g_ui.view_mode  = buf[0] ? 1u : 0u;
    g_ui.fb_mode    = buf[1] ? 1u : 0u;
    g_ui.page_flags = buf[2];
    g_ui.scroll_pct = buf[3];
    g_ui.link_idx   = buf[4];
    g_ui.link_cnt   = buf[5];
    uint16_t pos = 6u;

    uint8_t tlen = buf[pos++];
    uint8_t tc = (tlen > UI_MAX_TITLE) ? UI_MAX_TITLE : tlen;
    if (pos + tlen <= len) {
        memcpy(g_ui.title, buf + pos, tc);
        g_ui.title[tc] = '\0';
        pos += tlen;
    }
    if (pos < len) {
        uint8_t ulen = buf[pos++];
        uint8_t uc = (ulen > UI_MAX_URL) ? UI_MAX_URL : ulen;
        if (pos + ulen <= len) {
            memcpy(g_ui.url, buf + pos, uc);
            g_ui.url[uc] = '\0';
            pos += ulen;
        }
    }
    if (pos < len) {
        uint8_t slen = buf[pos++];
        uint8_t sc = (slen > UI_MAX_STATUS) ? UI_MAX_STATUS : slen;
        if (pos + slen <= len) {
            memcpy(g_ui.status, buf + pos, sc);
            g_ui.status[sc] = '\0';
        }
    }
}

/* Receive response stream for any browser command:
 *   - BMSG_PAGE_INFO -> updates metadata
 *   - BMSG_FORM_PROMPT -> remembers form value to pop Form OSK after frame finishes
 *   - BMSG_FRAME_SLICE(s) -> streams directly into SPI RAM rows 2..33 until last_slice
 *   - BMSG_VIDEO_START -> enters embedded 30fps video playback immediately!
 *   - BMSG_ERR -> shows error in status bar
 */
static void recv_browser_response(uint16_t first_timeout_ms) {
    uint8_t spi_paused = 0;
    uint8_t form_prompt = 0;
    char    form_val[UI_MAX_URL + 1];
    form_val[0] = '\0';
    uint8_t new_fb_mode = g_ui.fb_mode;
    uint8_t got_frame = 0;
    uint16_t to = first_timeout_ms;

    for (uint8_t guard = 0; guard < 32u; guard++) {
        uint8_t mtype = 0;
        uint16_t plen = 0;
        if (!coproc_recv_header(&mtype, &plen, to)) {
            if (!got_frame) bui_set_status_P(&g_ui, PSTR("SERVER TIMEOUT - CHECK LINK"));
            break;
        }
        to = 3500;

        if (mtype == BMSG_PAGE_INFO) {
            uint8_t pi[160];
            uint16_t rd = (plen > sizeof(pi)) ? (uint16_t)sizeof(pi) : plen;
            if (!coproc_recv_payload(pi, plen, sizeof(pi))) break;
            parse_page_info(pi, rd);
            new_fb_mode = g_ui.fb_mode;
        } else if (mtype == BMSG_FORM_PROMPT) {
            uint8_t fv[UI_MAX_URL + 1];
            uint16_t cp = (plen > UI_MAX_URL) ? UI_MAX_URL : plen;
            if (!coproc_recv_payload(fv, plen, UI_MAX_URL)) break;
            memcpy(form_val, fv, cp);
            form_val[cp] = '\0';
            form_prompt = 1;
        } else if (mtype == BMSG_VIDEO_START) {
            uint8_t dummy[8];
            (void)coproc_recv_payload(dummy, plen, sizeof(dummy));
            enter_video_playback();
            return;
        } else if (mtype == BMSG_FRAME_SLICE) {
            if (!spi_paused) {
                bui_cursor_hide(&g_ui);
                wait_vblank();
                g_video_spi_enable = 0;
                spi_paused = 1;
            }
            uint8_t fm = 0, is_last = 0;
            if (!coproc_recv_vp_slice_direct(plen, &fm, &is_last)) break;
            new_fb_mode = fm;
            got_frame = 1;
            if (is_last) break;
        } else if (mtype == BMSG_ERR) {
            uint8_t eb[48];
            if (!coproc_recv_payload(eb, plen, sizeof(eb))) break;
            uint8_t ml = (plen > 1u) ? (uint8_t)((plen - 1u > UI_MAX_STATUS) ? UI_MAX_STATUS : (plen - 1u)) : 0u;
            if (ml > 0) {
                memcpy(g_ui.status, eb + 1, ml);
                g_ui.status[ml] = '\0';
            } else {
                bui_set_status_P(&g_ui, PSTR("PAGE LOAD ERROR"));
            }
            g_ui.chrome_dirty = 1;
            break;
        } else {
            if (plen > 0) (void)coproc_recv_payload(0, plen, 0);
        }
    }

    if (got_frame) {
        g_ui.has_page = 1;
        g_ui.screen   = SCR_PAGE;
        g_ui.fb_mode  = new_fb_mode;
        g_video_mode  = new_fb_mode;
        bui_draw_chrome(&g_ui);
        bui_cursor_show(&g_ui);
    }
    if (spi_paused) {
        wait_vblank();
        g_video_spi_enable = 1;
    }
    if (form_prompt) {
        bui_open_osk(&g_ui, 1u, form_val);
    }
}

static void dispatch_browser_action(BrowserAction act) {
    uint8_t tx[80];
    uint16_t n = 0;

    if (act == BACT_NAV) {
        bui_set_status_P(&g_ui, PSTR("LOADING PAGE..."));
        wait_vblank();
        bui_draw_chrome(&g_ui);
        uint8_t ulen = (uint8_t)strlen(g_ui.nav_url);
        if (ulen > UI_MAX_URL) ulen = UI_MAX_URL;
        uint16_t plen = (uint16_t)(1u + ulen);
        tx[0] = BMSG_NAV;
        tx[1] = (uint8_t)(plen & 0xFFu);
        tx[2] = (uint8_t)(plen >> 8);
        tx[3] = g_ui.view_mode;
        memcpy(tx + 4, g_ui.nav_url, ulen);
        n = (uint16_t)(3u + plen);
        coproc_send_raw(tx, n);
        recv_browser_response(18000);
    } else if (act == BACT_CLICK) {
        bui_set_status_P(&g_ui, PSTR("CLICKING..."));
        wait_vblank();
        bui_draw_chrome(&g_ui);
        tx[0] = BMSG_CLICK; tx[1] = 3; tx[2] = 0;
        tx[3] = g_ui.click_x; tx[4] = g_ui.click_y; tx[5] = g_ui.click_btn;
        coproc_send_raw(tx, 6);
        recv_browser_response(14000);
    } else if (act == BACT_SCROLL) {
        tx[0] = BMSG_SCROLL; tx[1] = 2; tx[2] = 0;
        tx[3] = (uint8_t)((uint16_t)g_ui.scroll_dy & 0xFFu);
        tx[4] = (uint8_t)((uint16_t)g_ui.scroll_dy >> 8);
        coproc_send_raw(tx, 5);
        recv_browser_response(8000);
    } else if (act == BACT_SERVER_ACT) {
        if (g_ui.server_act == ACT_TOGGLE_VR || g_ui.server_act == ACT_RELOAD ||
            g_ui.server_act == ACT_BACK || g_ui.server_act == ACT_FORWARD) {
            bui_set_status_P(&g_ui, PSTR("UPDATING VIEW..."));
            wait_vblank();
            bui_draw_chrome(&g_ui);
        }
        tx[0] = BMSG_ACTION; tx[1] = 1; tx[2] = 0;
        tx[3] = g_ui.server_act;
        coproc_send_raw(tx, 4);
        recv_browser_response(14000);
    } else if (act == BACT_TYPE_TEXT) {
        bui_set_status_P(&g_ui, PSTR("SUBMITTING FORM..."));
        wait_vblank();
        bui_draw_chrome(&g_ui);
        uint8_t tlen = g_ui.osk_len;
        if (tlen > UI_MAX_URL) tlen = UI_MAX_URL;
        uint16_t plen = (uint16_t)(1u + tlen);
        tx[0] = BMSG_TYPE_TEXT;
        tx[1] = (uint8_t)(plen & 0xFFu);
        tx[2] = (uint8_t)(plen >> 8);
        tx[3] = 1u; /* submit=true */
        memcpy(tx + 4, g_ui.osk_buf, tlen);
        coproc_send_raw(tx, (uint16_t)(3u + plen));
        recv_browser_response(14000);
    }
}

/* ==================== Hardware Init & Main Loop ==================== */

static void hardware_init(void) {
    /* Keep UZROMID1 release marker alive under -Wl,--gc-sections */
    volatile uint8_t id_keep = pgm_read_byte(&g_uzenet_rom_id.magic[0]);
    (void)id_keep;

    VIDEO_DDR  = 0xFF;
    VIDEO_PORT = 0x00;
    SYNC_DDR  |= (1 << SYNC_PIN_BIT);
    SYNC_PORT |= (1 << SYNC_PIN_BIT);

    AUDIO_DDR |= (1 << AUDIO_PIN_BIT);
    TCCR2A = (1 << COM2A1) | (1 << WGM21) | (1 << WGM20);
    TCCR2B = (1 << CS20);
    AUDIO_PWM_REG = 128;

    spiram_init();
    snes_pad_init();
    spiram_ring_reset(&g_spiram_ring);
    uart_burst_reset(&g_burst);
    stream_player_init(&g_player);
    bui_init(&g_ui);

    g_video_mode = 1;
    bui_draw_full(&g_ui);

    /* Start NTSC video immediately (Speed Dial live from frame 0!) */
    g_video_spi_enable = 1;
    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A  = NTSC_CYCLES_PER_LINE - 1;
    TCNT1  = 0;
    TIMSK1 = (1 << OCIE1A);
    sei();

    coproc_init();
    if (coproc_is_ready()) {
        /* Quick PING handshake to confirm web2 server is alive */
        uint8_t ping[3] = { BMSG_PING, 0, 0 };
        coproc_send_raw(ping, 3);
        uint8_t mt = 0; uint16_t pl = 0; uint8_t pb[4];
        if (coproc_recv_header(&mt, &pl, 3000) && mt == BMSG_PONG && coproc_recv_payload(pb, pl, 4)) {
            bui_set_status_P(&g_ui, coproc_is_turbo()
                ? PSTR("ONLINE 3.58M - CHROMIUM + READER + VIDEO")
                : PSTR("ONLINE 1.79M - CHROMIUM + READER + VIDEO"));
        } else {
            bui_set_status_P(&g_ui, PSTR("COPROC READY - SERVER STANDBY"));
        }
    } else {
        bui_set_status_P(&g_ui, PSTR("OFFLINE - CHECK UZENET COPROCESSOR"));
    }

    wait_vblank();
    bui_draw_chrome(&g_ui);

    snes_pad_poll(&g_pad);
    g_pad.pressed = 0;
    g_pad.released = 0;
}

int main(void) {
    hardware_init();

    for (;;) {
        wait_vblank();
        snes_pad_poll(&g_pad);

        if (!g_in_stream_mode) {
            BrowserAction act = bui_handle_input(&g_ui, &g_pad);
            if (act != BACT_NONE) {
                dispatch_browser_action(act);
            }
            if (!g_in_stream_mode) {
                if (g_ui.dirty) {
                    wait_vblank();
                    g_video_spi_enable = 0;
                    g_video_mode = (g_ui.screen == SCR_PAGE) ? g_ui.fb_mode : 1u;
                    bui_draw_full(&g_ui);
                    wait_vblank();
                    g_video_spi_enable = 1;
                } else if (g_ui.chrome_dirty) {
                    wait_vblank();
                    bui_draw_chrome(&g_ui);
                }
            }
        } else {
            uint8_t k = g_pad.key;
            uint8_t mb = g_pad.mouse_btn_pressed;
            if ((g_pad.pressed & BTN_Y) || k == 'o' || k == 'O') g_osd_visible = !g_osd_visible;
            if ((g_pad.pressed & BTN_START) || (mb & MOUSE_BTN_LEFT) || k == ' ' || k == KEY_ENTER) {
                stream_player_toggle_pause(&g_player);
                g_pending_ctrl_cmd = (g_player.state == PLAYER_PAUSED) ? CMD_PAUSE : CMD_RESUME;
            }
            if ((g_pad.pressed & BTN_R) || k == KEY_RIGHT) { seek_video_playback(15); continue; }
            if ((g_pad.pressed & BTN_L) || k == KEY_LEFT)  { seek_video_playback(-15); continue; }
            if ((g_pad.pressed & (BTN_SELECT | BTN_B)) || (mb & MOUSE_BTN_RIGHT) || k == KEY_ESC || k == 'q' || k == 'Q') {
                exit_video_playback();
                continue;
            }

            if (g_pending_rate_kbps != 0) {
                coproc_set_stream_rate(g_pending_rate_kbps);
                g_pending_rate_kbps = 0;
            }
            uint8_t cmd = g_pending_ctrl_cmd ? g_pending_ctrl_cmd : stream_player_next_burst_cmd(&g_player);
            g_pending_ctrl_cmd = 0;

            if (g_player.state == PLAYER_PLAYING && g_player.field_in_tick == 0 &&
                !g_player.kf_half_pending && cmd != CMD_STOP) {
                uint8_t staged = stream_player_f0_prep_spi(&g_player, &g_spiram_ring);
                (void)uart_burst_vblank_poll(&g_burst, &g_spiram_ring, cmd);
                if (staged) stream_player_f0_decode_sram(&g_player);
            } else if (g_player.state == PLAYER_PLAYING && g_player.field_in_tick == 1 && cmd != CMD_STOP) {
                stream_player_vblank_step(&g_player, &g_spiram_ring);
                (void)uart_burst_vblank_poll(&g_burst, &g_spiram_ring, cmd);
            } else {
                uint16_t got = uart_burst_vblank_poll(&g_burst, &g_spiram_ring, cmd);
                if (g_player.state == PLAYER_PREBUFFER || g_player.state == PLAYER_REBUFFER) {
                    if (got > 0) g_player.stall_fields = 0;
                    else if (g_player.stall_fields < 255) g_player.stall_fields++;
                }
                stream_player_vblank_step(&g_player, &g_spiram_ring);
            }
            if (g_player.underruns != g_last_underruns) {
                g_last_underruns = g_player.underruns;
                uint8_t next_kbps = g_stream_kbps;
                if (g_stream_kbps > 18u)      next_kbps = 18u;
                else if (g_stream_kbps > 14u) next_kbps = 14u;
                else if (g_stream_kbps > 11u) next_kbps = 11u;
                if (next_kbps != g_stream_kbps) {
                    g_stream_kbps = next_kbps;
                    g_pending_rate_kbps = next_kbps;
                }
            }
            update_osd_bar();
            if (g_player.state == PLAYER_EOS) exit_video_playback();
        }
    }
}
