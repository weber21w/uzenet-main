/*
 * main.c - Complete ATmega644 UzenetTube 160x88 HD console client.
 *
 * Cycle-exact 160x88 4x4 CCC engine @ 8.000 cycles/px with:
 *   - TCNT1L interrupt-jitter compensation (zero HSYNC / edge wobble!)
 *   - Simultaneous SPI RAM prefetch inside video_ccc.S (3,520 B FB in SPI RAM,
 *     only 320 B ping-pong row buffer in internal SRAM!)
 *   - 40x11 on-TV browser, QWERTY keyboard, live thumbnails, and 30fps video!
 *
 * Proper 240p NTSC Sync Timing (262 scanlines @ 1,820 cycles = 60.054 Hz):
 *   Lines   0..  8 : Equalizing + VSYNC serration pulses (zero-jitter)
 *   Lines   9.. 39 : Top letterbox (31 clean blank lines)
 *   Lines  40.. 42 : SPI RAM Row-0 prefetch (60 + 60 + 40 = 160 B -> ccc_row_buf[0])
 *   Lines  43..218 : 176 active 160x88 CCC scanlines (22 block-rows x 8 lines)
 *   Lines 220..221 : Compact 64-px x 2-line OSD SPI RAM gauge (1 px == 2 KiB)
 *   Lines 222..261 : Bottom letterbox (40 clean blank lines -> VBLANK!)
 */

#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include "uzenettube_config.h"
#include "spiram_ring.h"
#include "uart_burst.h"
#include "stream_decoder.h"
#include "snes_pad.h"
#include "ctrl_client.h"
#include "coproc_if.h"
#include "ui_menu.h"

/* Official UzeNet ROM release identity marker (20 bytes in Flash: UZROMID1 + UZTUBE01 + build_le32) */
typedef struct __attribute__((packed)) {
    char     magic[8];
    char     rom_id[8];
    uint32_t build;
} UzenetRomIdentityMarker;

static const UzenetRomIdentityMarker g_uzenet_rom_id PROGMEM __attribute__((used)) = {
    { 'U','Z','R','O','M','I','D','1' },
    { 'U','Z','T','U','B','E','0','1' },
    UZENETTUBE_BUILD_NUM
};

extern void sync_wait_jitter(uint8_t delta);
extern void ccc_render_scanline_even(const uint8_t *fg_bg, const uint8_t *pat, uint8_t *spi_dst);
extern void ccc_render_scanline_odd (const uint8_t *fg_bg, const uint8_t *pat, uint8_t *spi_dst);
extern void ccc_render_osd_bar(uint8_t fill_px, uint8_t fill_col, uint8_t track_col);

#define NTSC_CYCLES_PER_LINE  1820
#define PREFETCH_ROW0_START   17
#define PREFETCH_ROW0_LINES   5   /* 5 x 32 B = 160 B (lines 17..21, ~950 cyc/line << 1820!) */
#define ACTIVE_START_LINE     22
#define ACTIVE_END_LINE       (ACTIVE_START_LINE + 176) /* 198 */
#define OSD_START_LINE        198
#define OSD_END_LINE          200
#define TOTAL_LINES           262

/* Uzebox RGB332 (BBGGGRRR) OSD status colors */
#define COL_TRACK_BG          0x49
#define COL_BUF_HEALTHY       0x38
#define COL_BUF_BUFFERING     0x3F
#define COL_BUF_PAUSED        0xF8
#define COL_BUF_LOW_ERR       0x07

volatile uint16_t g_scanline = 0;
static volatile uint8_t  g_vblank_flag = 0;
static volatile uint8_t  g_video_spi_enable = 0;
static volatile uint8_t  g_osd_visible = 1;
static volatile uint8_t  g_osd_fill_px = 0;
static volatile uint8_t  g_osd_color   = COL_BUF_BUFFERING;
static volatile uint8_t  g_in_stream_mode = 0;
static uint8_t           g_jitter_base = 255;
static uint8_t           g_spi_trash[20];

static SpiRamRing     g_spiram_ring;
static UartBurstState g_burst;
static StreamPlayer   g_player;
static SnesPadState   g_pad;
static UiState        g_ui;
static uint8_t        g_pending_ctrl_cmd = 0;
static uint8_t        g_stream_kbps = 22;
static uint16_t       g_last_underruns = 0;
static uint8_t        g_pending_rate_kbps = 0;

static inline void delay_loops8(uint8_t loops) {
    /* 3 cycles/iteration */
    __asm__ __volatile__ (
        "1: dec %0\n\t"
        "brne 1b\n\t"
        : "+r" (loops)
    );
}

static inline void delay_loops16(uint16_t loops) {
    /* 4 cycles/iteration */
    __asm__ __volatile__ (
        "1: sbiw %0, 1\n\t"
        "brne 1b\n\t"
        : "+w" (loops)
    );
}

static void wait_vblank(void) {
    while (!g_vblank_flag) { }
    g_vblank_flag = 0;
}

/*
 * Timer1 Compare Match A ISR — fires every 1,820 cycles (exact NTSC 15,734.26 Hz).
 * Zero-jitter TCNT1L compensation eliminates all 0..3 cycle edge wobble!
 */
ISR(TIMER1_COMPA_vect) {
    /* 0. Eliminate 0..3 cycle AVR interrupt latency jitter BEFORE touching SYNC_PORT! */
    uint8_t tnow = TCNT1L;
    if (tnow < 128 && tnow < g_jitter_base) g_jitter_base = tnow;
    sync_wait_jitter((uint8_t)(tnow - g_jitter_base));

    uint16_t line = g_scanline;

    /* 1. Feed 15,734.26 Hz 8-bit unsigned audio PWM sample */
    if (g_in_stream_mode) {
        uint16_t rp = g_audio_rpos;
        AUDIO_PWM_REG = g_audio_ring[rp];
        g_audio_rpos = (rp + 1) & AUDIO_RING_MASK;
    } else {
        AUDIO_PWM_REG = 128;
    }

    /* 2. Spec-compliant 240p NTSC composite sync on PB0 */
    if (line < 3 || (line >= 6 && line < 9)) {
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops8(20);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
        delay_loops16(208);
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops8(20);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    } else if (line < 6) {
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops16(191);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
        delay_loops8(43);
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        delay_loops16(191);
        SYNC_PORT |= (1 << SYNC_PIN_BIT);
    } else {
        /* Standard HSYNC pulse (~4.71 us = 135 cycles).
         * On blank lines (zero impact on active video lines 17..199), catch 1 UART RX byte at
         * HSYNC midpoint so 3.58 Mbaud (80 cyc/byte, 160 cyc 2-byte FIFO) never hits DOR0! */
        SYNC_PORT &= ~(1 << SYNC_PIN_BIT);
        if (g_uart_isr_catch_en && (line >= OSD_END_LINE || line < PREFETCH_ROW0_START)) {
            delay_loops8(19);
            if (UCSR0A & (1 << RXC0)) {
                g_uart_isr_q[g_uart_isr_qh++ & 7u] = UDR0;
            }
            delay_loops8(19);
        } else {
            delay_loops8(42);
        }
        SYNC_PORT |= (1 << SYNC_PIN_BIT);

        if (g_video_spi_enable) {
            if (line >= PREFETCH_ROW0_START && line < ACTIVE_START_LINE) {
                /* Open continuous SPI RAM sequential read on line 38 and prefetch 32 B/line
                 * across lines 38..42 (5 x 32 = 160 B -> ccc_row_buf[0], ZERO overrun!).
                 * PA4 stays LOW through line 218, streaming all 22 rows seamlessly. */
                uint8_t chunk = (uint8_t)(line - PREFETCH_ROW0_START);
                if (chunk == 0) {
                    spiram_seq_read_begin(SPIRAM_FB_BASE);
                }
                uint8_t *dst = &ccc_row_buf[0][(uint8_t)(chunk << 5)];
                for (uint8_t i = 0; i < 32; i++) {
                    *dst++ = spiram_read_byte_fast();
                }
            } else if (line >= ACTIVE_START_LINE && line < ACTIVE_END_LINE) {
                /* Kick SPI byte 0 for next row NOW so it finishes well before Pixel 0 */
                SPDR = 0xFF;

                uint8_t rel     = (uint8_t)(line - ACTIVE_START_LINE);
                uint8_t by      = rel >> 3;         /* 0..21 */
                uint8_t subline = rel & 0x07;       /* 0..7 */
                uint8_t cur     = by & 1;
                uint8_t nxt     = cur ^ 1;
                uint8_t subrow  = subline >> 1;     /* 0..3 */

                const uint8_t *fg_bg = &ccc_row_buf[cur][0];
                const uint8_t *pat   = (subrow < 2) ? &ccc_row_buf[cur][2u * BLOCKS_X]
                                                    : &ccc_row_buf[cur][3u * BLOCKS_X];
                uint8_t *spi_dst = (by < (BLOCKS_Y - 1))
                                 ? &ccc_row_buf[nxt][(uint8_t)(subline * 20u)]
                                 : g_spi_trash;
                void (*render_fn)(const uint8_t *, const uint8_t *, uint8_t *) =
                    (subrow & 1) ? ccc_render_scanline_odd : ccc_render_scanline_even;

                /* Lock every active scanline to EXACT hardware TCNT1=392 (+0 cycles variation
                 * across all 176 lines, even/odd subrows, and row 21!) -> ZERO overruns + straight edges! */
                while (TCNT1 < 392u) { }
                sync_wait_jitter((uint8_t)(TCNT1L - (uint8_t)(392u & 0xFFu)));
                render_fn(fg_bg, pat, spi_dst);

                if (line == (ACTIVE_END_LINE - 1)) {
                    /* Finish continuous SPI RAM frame read on last active line */
                    spiram_seq_end();
                }
            } else if (g_in_stream_mode &&
                       (g_osd_visible || g_player.state != PLAYER_PLAYING) &&
                       line >= OSD_START_LINE && line < OSD_END_LINE) {
                while (TCNT1 < 456u) { }
                sync_wait_jitter((uint8_t)(TCNT1L - (uint8_t)(456u & 0xFFu)));
                ccc_render_osd_bar(g_osd_fill_px, g_osd_color, COL_TRACK_BG);
            }
        }
    }

    if (line == OSD_END_LINE) {
        g_vblank_flag = 1;
    }

    line++;
    if (line >= TOTAL_LINES) {
        line = 0;
    }
    g_scanline = line;
}

static void update_osd_bar(void) {
    uint32_t kb = g_spiram_ring.count >> 10;
    if (kb > 128) kb = 128;
    g_osd_fill_px = (uint8_t)(kb >> 1); /* 0..64 px (1 px == 2 KiB) */

    switch (g_player.state) {
        case PLAYER_PLAYING:
            g_osd_color = (kb < 24) ? COL_BUF_LOW_ERR : COL_BUF_HEALTHY;
            break;
        case PLAYER_PAUSED:
            g_osd_color = COL_BUF_PAUSED;
            break;
        case PLAYER_ERROR:
            g_osd_color = COL_BUF_LOW_ERR;
            break;
        default:
            g_osd_color = COL_BUF_BUFFERING;
            break;
    }
}

/* ==================== Control Mode Server Transactions ==================== */

static void do_search_request(void) {
    uint8_t tx[80];
    uint16_t n = ctrl_build_search(tx, UI_MAX_RESULTS, g_ui.query);
    ui_set_status_P(&g_ui, PSTR("SEARCHING YOUTUBE..."));
    wait_vblank();
    ui_redraw(&g_ui);

    coproc_send_raw(tx, n);

    uint8_t mtype = 0;
    uint16_t plen = 0;
    if (!coproc_recv_header(&mtype, &plen, 12000) || mtype != MSG_SEARCH_RES) {
        ui_set_status_P(&g_ui, PSTR("SEARCH TIMEOUT / OFFLINE"));
        return;
    }

    uint8_t count = 0;
    if (plen < 1 || !coproc_recv_payload(&count, 1, 1)) {
        ui_set_status_P(&g_ui, PSTR("BAD SEARCH RESPONSE"));
        return;
    }
    uint16_t rem = (uint16_t)(plen - 1);
    uint8_t stored = 0;
    while (rem >= 48) {
        uint8_t rec[48];
        if (!coproc_recv_payload(rec, 48, 48)) break;
        rem -= 48;
        if (stored < UI_MAX_RESULTS) {
            UzenetTubeSearchEntry tmp[1];
            uint8_t wrap[49];
            wrap[0] = 1;
            for (uint8_t k = 0; k < 48; k++) wrap[1 + k] = rec[k];
            if (ctrl_parse_search_res(wrap, 49, tmp, 1) == 1) {
                g_ui.results[stored++] = tmp[0];
            }
        }
    }
    if (rem > 0) coproc_recv_payload(0, rem, 0);

    g_ui.result_count = stored;
    g_ui.selected_idx = 0;
    if (stored > 0) {
        ui_set_status_P(&g_ui, PSTR("SEARCH COMPLETE - PRESS A TO PLAY"));
    } else {
        ui_set_status_P(&g_ui, PSTR("NO RESULTS FOUND"));
    }
}

static void do_thumb_request(void) {
    if (g_ui.selected_idx >= g_ui.result_count) return;
    ui_set_status_P(&g_ui, PSTR("LOADING 160X88 THUMBNAIL..."));
    wait_vblank();
    g_ui.screen = UI_SCREEN_RESULTS;
    ui_redraw(&g_ui);

    uint8_t tx[140];
    uint16_t n = ctrl_build_thumb(tx, g_ui.results[g_ui.selected_idx].video_id);
    coproc_send_raw(tx, n);

    uint16_t got = 0;
    uint8_t ok = 1;
    uint8_t spi_paused = 0;
    while (got < KEYFRAME_BYTES) {
        uint8_t mtype = 0;
        uint16_t plen = 0;
        if (!coproc_recv_header(&mtype, &plen, 8000) || mtype != MSG_THUMB_DATA) {
            if (plen > 0) coproc_recv_payload(0, plen, 0);
            ok = 0;
            break;
        }
        if (!spi_paused) {
            /* Keep menu visible while server fetches thumbnail; pause SPI prefetch only during write */
            wait_vblank();
            g_video_spi_enable = 0;
            spi_paused = 1;
        }
        if (!coproc_recv_thumb_direct(plen)) {
            ok = 0;
            break;
        }
        got += (plen >= 2) ? (uint16_t)(plen - 2) : 0;
    }

    if (ok) {
        g_ui.screen = UI_SCREEN_THUMB;
        g_ui.dirty = 1;
        ui_redraw(&g_ui);
    } else {
        g_ui.screen = UI_SCREEN_RESULTS;
        ui_set_status_P(&g_ui, PSTR("THUMB FAILED / TIMEOUT"));
        if (!spi_paused) wait_vblank();
        ui_redraw(&g_ui);
    }
    if (spi_paused) {
        wait_vblank();
        g_video_spi_enable = 1;
    }
}

static void start_video_stream(void) {
    if (g_ui.selected_idx >= g_ui.result_count) return;
    uint8_t tx[140];
    /* 3.58 Mbaud turbo: 22 KB/s (~14 KB/s video = 2.3x Build 2 detail with strong WAN headroom;
     * steps down live to 18 -> 14 -> 11 KB/s if repeated underruns occur).
     * 1.79 Mbaud fallback: 14 KB/s (steps down to 11 KB/s on underrun). */
    uint8_t target_kbps = coproc_is_turbo() ? 22u : 14u;
    uint16_t n = ctrl_build_play(tx, g_ui.results[g_ui.selected_idx].video_id, target_kbps, 166, 0);
    coproc_send_raw(tx, n);

    uint8_t mtype = 0;
    uint16_t plen = 0;
    uint8_t ack_buf[40];
    if (!coproc_recv_header(&mtype, &plen, 8000)) {
        ui_set_status_P(&g_ui, PSTR("PLAY START TIMEOUT"));
        g_ui.screen = UI_SCREEN_RESULTS;
        return;
    }
    if (mtype == MSG_ERR) {
        uint8_t got = (plen < sizeof(ack_buf) - 1u) ? (uint8_t)plen : (uint8_t)(sizeof(ack_buf) - 1u);
        (void)coproc_recv_payload(ack_buf, plen, sizeof(ack_buf) - 1u);
        if (got > 1) {
            uint8_t ml = (uint8_t)(got - 1u);
            if (ml > 32u) ml = 32u;
            for (uint8_t i = 0; i < ml; i++) g_ui.status_msg[i] = (char)ack_buf[1u + i];
            g_ui.status_msg[ml] = '\0';
            g_ui.dirty = 1;
        } else {
            ui_set_status_P(&g_ui, PSTR("SERVER PLAY ERROR"));
        }
        g_ui.screen = UI_SCREEN_RESULTS;
        return;
    }
    if (mtype != MSG_PLAY_ACK || !coproc_recv_payload(ack_buf, plen, sizeof(ack_buf))) {
        ui_set_status_P(&g_ui, PSTR("PLAY START FAILED"));
        g_ui.screen = UI_SCREEN_RESULTS;
        return;
    }

    wait_vblank();
    spiram_ring_reset(&g_spiram_ring);
    uart_burst_reset(&g_burst);
    stream_player_init(&g_player);
    ui_draw_buffering_screen(&g_ui);
    g_pending_ctrl_cmd = 0;
    g_stream_kbps = target_kbps;
    g_last_underruns = 0;
    g_pending_rate_kbps = 0;

    coproc_enter_stream_mode(UZENETTUBE_DEFAULT_UBRR);
    wait_vblank();
    g_in_stream_mode = 1;
}

static void exit_video_stream(void) {
    uart_burst_vblank_poll(&g_burst, &g_spiram_ring, CMD_STOP);
    g_in_stream_mode = 0;
    coproc_exit_stream_mode();
    g_ui.screen = UI_SCREEN_RESULTS;
    ui_set_status_P(&g_ui, coproc_is_turbo()
        ? PSTR("READY - 160X88 HD 3.58M")
        : PSTR("READY - 160X88 HD 1.79M"));
}

static void do_seek_stream(int16_t delta_sec) {
    /* Silence audio output immediately during seek transition */
    g_in_stream_mode = 0;

    uint8_t seek_f[5] = {
        MSG_SEEK, 2, 0,
        (uint8_t)((uint16_t)delta_sec & 0xFFu),
        (uint8_t)((uint16_t)delta_sec >> 8)
    };
    coproc_send_raw(seek_f, 5);

    /* Wait for MSG_PLAY_ACK barrier: while waiting, s0_next_byte() polls ucp_umx_poll_one(0,0)
     * which AUTOMATICALLY drains and discards all stale pre-seek Stream-1 packets from evq! */
    uint8_t mtype = 0;
    uint16_t plen = 0;
    uint8_t ack_buf[8];
    if (!coproc_recv_header(&mtype, &plen, 6000) || mtype != MSG_PLAY_ACK ||
        !coproc_recv_payload(ack_buf, plen, sizeof(ack_buf))) {
        if (plen > 0 && mtype != MSG_PLAY_ACK) coproc_recv_payload(0, plen, 0);
        exit_video_stream();
        ui_set_status_P(&g_ui, PSTR("SEEK TIMEOUT - TRY AGAIN"));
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
    g_pending_rate_kbps = 0;
    coproc_enter_stream_mode(UZENETTUBE_DEFAULT_UBRR);
    wait_vblank();
    g_in_stream_mode = 1;
}

static void handle_playback_controller(void) {
    uint8_t k = g_pad.key;
    uint8_t mb = g_pad.mouse_btn_pressed;

    if ((g_pad.pressed & BTN_Y) || k == 'O' || k == 'Y') {
        g_osd_visible = !g_osd_visible;
    }
    if ((g_pad.pressed & BTN_START) || (mb & MOUSE_BTN_LEFT) || k == ' ' || k == KEY_ENTER) {
        stream_player_toggle_pause(&g_player);
        g_pending_ctrl_cmd = (g_player.state == PLAYER_PAUSED) ? CMD_PAUSE : CMD_RESUME;
    }
    if ((g_pad.pressed & BTN_R) || k == KEY_RIGHT) {
        do_seek_stream(15);
        return;
    }
    if ((g_pad.pressed & BTN_L) || k == KEY_LEFT) {
        do_seek_stream(-15);
        return;
    }
    if ((g_pad.pressed & BTN_SELECT) || (mb & MOUSE_BTN_RIGHT) || k == KEY_ESC || k == 'Q' || k == KEY_TAB) {
        exit_video_stream();
    }
}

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
    ui_init(&g_ui);
    ui_redraw(&g_ui);

    /* Enable SPI RAM video prefetch & start NTSC video immediately (menu from frame 0!) */
    g_video_spi_enable = 1;
    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS10);
    OCR1A  = NTSC_CYCLES_PER_LINE - 1;
    TCNT1  = 0;
    TIMSK1 = (1 << OCIE1A);
    sei();

    coproc_init();
    ui_set_status_P(&g_ui, coproc_is_turbo()
        ? PSTR("READY - 160X88 HD 3.58M")
        : PSTR("READY - 160X88 HD 1.79M"));

    /* Seed pad state after boot so keys held at launch never fire on frame 1 */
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
            UiAction act = ui_handle_input(&g_ui, &g_pad);
            if (act == UI_ACTION_SEARCH) {
                do_search_request();
            } else if (act == UI_ACTION_FETCH_THUMB) {
                do_thumb_request();
            } else if (act == UI_ACTION_PLAY) {
                start_video_stream();
            }
            if (!g_in_stream_mode && g_ui.dirty) {
                wait_vblank();
                ui_redraw(&g_ui);
            }
        } else {
            handle_playback_controller();
            if (!g_in_stream_mode) continue;

            if (g_pending_rate_kbps != 0) {
                coproc_set_stream_rate(g_pending_rate_kbps);
                g_pending_rate_kbps = 0;
            }

            uint8_t cmd;
            if (g_pending_ctrl_cmd != 0) {
                cmd = g_pending_ctrl_cmd;
                g_pending_ctrl_cmd = 0;
            } else {
                cmd = stream_player_next_burst_cmd(&g_player);
            }

            if (g_player.state == PLAYER_PLAYING && g_player.field_in_tick == 0 &&
                !g_player.kf_half_pending && cmd != CMD_STOP) {
                /* Field 0: read 6B hdr + <=134B ADPCM from SPI RAM FIRST (3 scanlines!),
                 * pull 2 chunks (lines 205..257), then decode ADPCM purely in SRAM (0 SPI!)
                 * -> Field 0 NEVER stalls on line 14 and NEVER laps the audio ring! */
                uint8_t staged = stream_player_f0_prep_spi(&g_player, &g_spiram_ring);
                (void)uart_burst_vblank_poll(&g_burst, &g_spiram_ring, cmd);
                if (staged) stream_player_f0_decode_sram(&g_player);
            } else if (g_player.state == PLAYER_PLAYING && g_player.field_in_tick == 1 && cmd != CMD_STOP) {
                /* Field 1: decode audio + video FIRST so heavy deltas NEVER spill past line 14
                 * or delay Field 0, then opportunistically pull a chunk if sl <= 234! */
                stream_player_vblank_step(&g_player, &g_spiram_ring);
                (void)uart_burst_vblank_poll(&g_burst, &g_spiram_ring, cmd);
            } else {
                /* Prebuffer / Rebuffer / Keyframe-half-2 / Pause */
                uint16_t got = uart_burst_vblank_poll(&g_burst, &g_spiram_ring, cmd);
                if (g_player.state == PLAYER_PREBUFFER || g_player.state == PLAYER_REBUFFER) {
                    if (got > 0) {
                        g_player.stall_fields = 0;
                    } else if (g_player.stall_fields < 255) {
                        g_player.stall_fields++;
                    }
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

            if (g_player.state == PLAYER_EOS) {
                exit_video_stream();
            }
        }
    }
}
