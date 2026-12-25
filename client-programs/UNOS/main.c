/*
 * UzenetOS (UNOS) — SymbOS-Class 14-App Coprocessor Workstation
 *
 * Display:  288x216 @ 5 clocks/pixel (2bpp, Enterprise-128 4+4 split palette)
 * Compute:  UzeNet ESP8266 Coprocessor over 1,789,772 bps UART
 *           (15,552 B packed-2bpp FB, CLIP, RECT, LINE, CIRCLE, SPRITE, ROTOZOOM,
 *            GLYPH_RUN, DIRTY_RLE, 4 MiB Flash Store, Z80 CPU, 16-bit Q16.16 VM, UMX1)
 * Storage:  Bootloader 5/6 SD/FAT + Subdirs + SPI RAM Bank 1 + ESP 4 MiB Flash
 * Input:    Simultaneous SNES Mouse + Uzebus PS/2 Keyboard + SNES Joypad
 * Apps:     Files, Edit, Paint, Mines, Calc, Control Panel, Command Prompt,
 *           Music/Radio, System Monitor, Snake, Image Viewer, Z80/.UAPP, Chat, Web/Gopher
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include <spiram.h>
#include "kernel/bootlib_min.h"
#include "videoModeUzeOS/videoModeUzeOS.h"
#include "uos_spi.h"
#include "uos_audio.h"
#include "gfx/uos_gfx.h"
#include "input/uos_input.h"
#include "input/uos_ps2.h"
#include "cursor.h"

#include "../../custom-firmware/include/uzenet_coproc.h"
#include "../../custom-firmware/client/un_coproc_avr.h"

/* UzeNet ROM identity marker for web emulator auto-detection & official catalog */
const uint8_t unos_v2_rom_id[20] PROGMEM __attribute__((used)) = {
    'U','Z','R','O','M','I','D','1',
    'U','N','O','S','0','0','0','2',
    6u, 0u, 0u, 0u
};

/* Telemetry symbols for live automated verification in cuzebox-ex */
volatile uint8_t  uos_coproc_ready;
volatile uint8_t  uos_coproc_err;
volatile uint16_t uos_coproc_frames;
volatile uint16_t uos_coproc_dirty_rows;
volatile uint8_t  uos_coproc_gui_accel;
volatile uint8_t  uos_coproc_active_win;
volatile uint8_t  uos_coproc_theme;
volatile int32_t  uos_coproc_calc_val;
volatile uint16_t uos_coproc_edit_len;
volatile uint8_t  uos_coproc_paint_cnt;
volatile uint8_t  uos_coproc_mine_open;
volatile uint8_t  uos_coproc_mine_flags;
volatile uint8_t  uos_coproc_input_src;
volatile uint8_t  uos_coproc_ps2_ok;
volatile uint8_t  uos_coproc_last_key;
volatile uint8_t  uos_coproc_key_cnt;
volatile uint8_t  uos_coproc_dlg_open;
volatile uint8_t  uos_coproc_uze_skip;
volatile uint8_t  uos_coproc_uze_status;
volatile uint8_t  uos_coproc_music_play;
volatile uint8_t  uos_coproc_music_trk;
volatile uint8_t  uos_coproc_cmd_lines;
volatile uint8_t  uos_coproc_radio_conn;
volatile uint8_t  uos_coproc_radio_mode;
volatile uint8_t  uos_coproc_radio_half;
volatile uint8_t  uos_coproc_radio_started;
volatile uint16_t uos_coproc_radio_pkts;
volatile uint8_t  uos_coproc_flash_ok;
volatile uint8_t  uos_coproc_clk_sync;
volatile uint16_t uos_coproc_z80_res;
volatile uint8_t  uos_coproc_chat_cnt;
volatile uint8_t  uos_coproc_web_cnt;
volatile uint8_t  uos_coproc_fast;      /* 1 = 1,789,772 bps (UBRR0=0, U2X0=0) */
volatile uint8_t  uos_coproc_fsync;     /* 1 = FRAME_SYNC (0x1E) + DEFER_RSP + PA7 TX gate */
volatile uint16_t uos_coproc_dor0;      /* hardware UART DOR0 counter (target: 0) */

#define UCP_RX_CAP        512u
#define UCP_TX_CAP         61u /* 3B 0xA6 short hdr + 61B = 64B: single ESP8266 un_worker budget=64 wake */
#define UCP_CHUNK_ROWS      3u /* <= 3*73+10 = 229B < 255B worst-case: 0% chance of 256B ring wrap! */

/* ESP8266 20 KiB Arena Slot Allocation (total 14,043 B <= 20,480 B!) */
#define SLOT_FONT5X7        0u  /*   475 B */
#define SLOT_ICONS16        1u  /*   192 B (6 x 16x16 1bpp desktop icons) */
#define SLOT_WALLPAPERS     2u  /*   320 B (5 x 8x8 8bpp wallpaper tiles) */
#define SLOT_IMAGE          4u  /* 5,376 B (96x56 8bpp Image Viewer / Custom Wallpaper) */
#define SLOT_CPU_MEM        5u  /* 6,144 B (Z80 RAM / VM Code) */
#define SLOT_VM_DATA        6u  /* 1,536 B (VM Data) */

static uint8_t rx_buf[UCP_RX_CAP];
#define tx_buf rx_buf
static uint8_t row_buf[UZEOS_FB_STRIDE];
static ucp_avr_rx_t ucp_rx;
static uint8_t ucp_seq;

/* Forward declarations for included workstation modules */
#define UMX_FLAG_UNREL      0x01u
static void uart_tx(uint8_t b) __attribute__((noinline));
static void uart_tx_buf(const void *p, uint16_t n) __attribute__((noinline));
static void coproc_tx_hdr(uint8_t op, uint8_t flags, uint16_t len) __attribute__((noinline));
static uint8_t ucp_next_flags = COPROC_FLAG_NO_CRC;
static void coproc_tx_frame(uint8_t op, const void *payload, uint16_t len) __attribute__((noinline));
static uint8_t coproc_send_and_ack(uint8_t op, const void *payload, uint16_t len) __attribute__((noinline));
static uint8_t coproc_recv_reply(uint8_t expect_op, uint16_t max_k) __attribute__((noinline));
static uint8_t coproc_ping_try(uint8_t tries, uint16_t tmo) __attribute__((noinline));
static void uart_drain_quiet(void) __attribute__((noinline));
static uint8_t ucp_last_rx_err = 0u; /* 1=timeout, 2=DOR0, 3=FE0, 4=RSP_ERROR */
static uint8_t clk_min = 15u, clk_sec = 0u, clk_tick = 0u;

static uint8_t coproc_upload_slot_ram(uint8_t slot, uint8_t btype, uint16_t off, const void *src, uint16_t n, uint16_t alloc_len) __attribute__((noinline));
static void sd_end_io(void) __attribute__((noinline));
static uint8_t ci_cmp_P(const char *s, PGM_P p, uint8_t pfx) __attribute__((noinline));
#define ci_eq_P(s, p)  ci_cmp_P((s), (p), 0u)
#define ci_pfx_P(s, p) ci_cmp_P((s), (p), 1u)
static uint8_t ci_eq_ram(const char *a, const char *b) __attribute__((noinline));
static uint8_t umx_started = 0u;
static uint8_t umx_connect_target(const char *arg) __attribute__((noinline));

#include "unos_storage.inc"
#include "coproc_apps.inc"
#include "unos_fs.inc"
#include "unos_net.inc"
#include "unos_uapp.inc"

/* =========================================================================
 * UNAS Asset Pack (Font5x7, 6 Icons, 24 Themes, Synth Songs in SPI RAM)
 * ========================================================================= */
#define NUM_ICONS16       6u
#define ICON_UZE          5u
#define NUM_PRESET_THEMES 24u
#define THEME_CUSTOM      24u
#define NUM_THEMES        25u

typedef struct {
    char    name[9];
    uint8_t ws[4];
    uint8_t tb[4];
} UnosTheme;

static uint8_t cur_theme = 0u;

void UosGfxGlyph(char c, uint8_t out[5]) {
    if (c < 32 || c > 126 || !assets_loaded) { memset(out, 0, 5u); return; }
    UosSpiRead(DOC_SPI_BANK, (uint16_t)(ASSET_SPI_ADDR + ASSET_OFF_FONT + (uint16_t)(c - 32) * 5u), out, 5u);
}

static void theme_load(uint8_t idx, UnosTheme *out) __attribute__((noinline));
static void theme_load(uint8_t idx, UnosTheme *out) {
    if (assets_loaded && idx < NUM_PRESET_THEMES) {
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(ASSET_SPI_ADDR + ASSET_OFF_THEMES + (uint16_t)idx * sizeof(*out)), out, sizeof(*out));
    } else {
        static const UnosTheme fb PROGMEM = { "Workbnch", { 0x00, 0xFF, 0xAD, 0xD1 }, { 0x00, 0xFF, 0x40, 0x2F } };
        memcpy_P(out, &fb, sizeof(*out));
    }
}

static void term80_sync_colors(void);
static void apply_theme(uint8_t idx) __attribute__((noinline));
static void apply_theme(uint8_t idx) {
    if (idx >= NUM_THEMES) idx = 0u;
    cur_theme = idx;
    uos_coproc_theme = idx;
    UnosTheme th;
    if (idx != THEME_CUSTOM) theme_load(idx, &th);
    for (uint8_t i = 0; i < 4u; i++) {
        uint8_t w = (idx == THEME_CUSTOM) ? custom_ws[i] : th.ws[i];
        uint8_t t = (idx == THEME_CUSTOM) ? custom_tb[i] : th.tb[i];
        UosVideoSetPaletteBank(0u, i, w);
        UosVideoSetPaletteBank(1u, i, t);
        if (idx != THEME_CUSTOM) { custom_ws[i] = w; custom_tb[i] = t; }
    }
    term80_sync_colors();
}

/* =========================================================================
 * Direct High-Speed UART (115200/9600 AT entry -> 1,789,772 bps Coprocessor)
 * ========================================================================= */
static void uart_set_baud(uint8_t u2x, uint16_t ubrr) __attribute__((noinline));
static void uart_set_baud(uint8_t u2x, uint16_t ubrr) {
    UCSR0B = 0;
    UCSR0A = (uint8_t)(u2x | _BV(TXC0));
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)ubrr;
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
}
static void uart_set_9600(void)   { uart_set_baud(_BV(U2X0), 372u); }
static void uart_set_fast(void)   { uart_set_baud(0u, 4u); } /* 357,955 bps fallback */
static void uart_tx(uint8_t b) {
    while (!(UCSR0A & _BV(UDRE0))) {}
    UDR0 = b;
}
static void uart_tx_buf(const void *p, uint16_t n) {
    const uint8_t *q = (const uint8_t *)p;
    while (n--) uart_tx(*q++);
}
static void coproc_tx_hdr(uint8_t op, uint8_t flags, uint16_t len) {
    if (len <= 255u && !(flags & (COPROC_FLAG_NO_ACK | COPROC_FLAG_DEFER_RSP))) {
        uint8_t sh[3] = { COPROC_SYNC_SHORT, op, (uint8_t)len };
        uart_tx_buf(sh, 3u);
    } else {
        uint8_t h[6] = { COPROC_SYNC_MAGIC, op, ++ucp_seq, flags, (uint8_t)len, (uint8_t)(len >> 8) };
        uart_tx_buf(h, 6u);
    }
}
static void spin_wait(uint16_t units) __attribute__((noinline));
static void spin_wait(uint16_t units) {
    while (units--) { for (volatile uint8_t i = 0; i < 200u; i++) {} }
}

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;
extern volatile uint8_t uzos_uart_rx_ring[256];
extern volatile uint8_t uzos_uart_rx_wr;
static uint8_t uart_rx_rd = 0u;

static uint8_t uart_rx_direct_safe(void) {
    /* Active video (sync_phase==3, sync_pulse 228..13) and VSync serration EQ
     * (sync_phase==1, 6x 910-clk pulses) drain UDR0 into uzos_uart_rx_ring[] with
     * zero HSync jitter. Guard only those windows plus 120 clks before entry! */
    if (sync_phase == 1u) return 0u;
    if (sync_phase == 0u && sync_pulse == 1u && TCNT1 >= 790u) return 0u;
    if (!uos_coproc_ready || sync_phase != 3u || sync_pulse <= 12u || sync_pulse > 229u) return 1u;
    return (uint8_t)(sync_pulse == 229u && TCNT1 < 1700u);
}

static uint8_t uart_rx_try(uint8_t *out, uint8_t *err) {
    if (uart_rx_direct_safe()) {
        uint8_t st = UCSR0A;
        if (st & _BV(RXC0)) {
            uint8_t b = UDR0;
            if (err && (st & (_BV(DOR0) | _BV(FE0)))) *err = (st & _BV(DOR0)) ? 2u : 3u;
            if (uart_rx_rd == uzos_uart_rx_wr) {
                *out = b;
                return 1u;
            }
            uzos_uart_rx_ring[uzos_uart_rx_wr++] = b;
        }
    }
    if (uart_rx_rd != uzos_uart_rx_wr) {
        *out = uzos_uart_rx_ring[uart_rx_rd++];
        return 1u;
    }
    return 0u;
}

static void uart_flush_rx(void) __attribute__((noinline));
static void uart_flush_rx(void) {
    uart_rx_rd = uzos_uart_rx_wr;
    if (uart_rx_direct_safe()) {
        while (UCSR0A & _BV(RXC0)) { volatile uint8_t d = UDR0; (void)d; }
    }
    uart_rx_rd = uzos_uart_rx_wr;
}
static void uart_drain_quiet(void) __attribute__((noinline));
static void uart_drain_quiet(void) {
    /* Wait until ESP8266 finishes any in-flight burst (~2.5 ms quiet) before retrying */
    uint16_t quiet = 0u;
    uint8_t d;
    while (quiet < 12000u) {
        if (uart_rx_try(&d, NULL)) quiet = 0u;
        else quiet++;
    }
}
static uint8_t fb_band_idx = 0u;
/* Compact 0xA6 short / 0xA5 NO_CRC frame receiver (max_k x 256 poll iterations) */
static uint8_t coproc_recv_reply(uint8_t expect_op, uint16_t max_k) {
    uint16_t pos = 0u, need = COPROC_HDR_SIZE;
    ucp_last_rx_err = 1u;
    while (max_k--) {
        uint8_t j = 0u;
        do {
            uint8_t b, rerr = 0u;
            if (uart_rx_try(&b, &rerr)) {
                if (rerr) {
                    if (rerr == 2u) uos_coproc_dor0++;
                    ucp_last_rx_err = rerr;
                    if (!uos_coproc_ready) uart_drain_quiet();
                    return 0u;
                }
                if (pos == 0u && b != COPROC_SYNC_MAGIC && b != COPROC_SYNC_SHORT) continue;
                if (pos < UCP_RX_CAP) rx_buf[pos] = b;
                pos++;
                if (rx_buf[0] == COPROC_SYNC_SHORT && pos == COPROC_SHORT_HDR_SIZE) {
                    ucp_rx.hdr.magic  = COPROC_SYNC_SHORT;
                    ucp_rx.hdr.opcode = rx_buf[1];
                    ucp_rx.hdr.seq    = 0u;
                    ucp_rx.hdr.flags  = COPROC_FLAG_NO_CRC;
                    ucp_rx.hdr.length = rx_buf[2];
                    pos  = COPROC_HDR_SIZE;
                    need = (uint16_t)(COPROC_HDR_SIZE + ucp_rx.hdr.length);
                } else if (rx_buf[0] == COPROC_SYNC_MAGIC && pos == COPROC_HDR_SIZE) {
                    memcpy(&ucp_rx.hdr, rx_buf, COPROC_HDR_SIZE);
                    uint8_t ftr = (ucp_rx.hdr.flags & COPROC_FLAG_NO_CRC) ? 0u : 1u;
                    if (COPROC_HDR_SIZE + ucp_rx.hdr.length + ftr > UCP_RX_CAP) { pos = 0u; need = COPROC_HDR_SIZE; continue; }
                    need = (uint16_t)(COPROC_HDR_SIZE + ucp_rx.hdr.length + ftr);
                }
                if (pos >= need) {
                    ucp_rx.buf = rx_buf;
                    if (ucp_rx.hdr.opcode == expect_op) { ucp_last_rx_err = 0u; return 1u; }
                    if (ucp_rx.hdr.opcode == COPROC_RSP_ERROR) { ucp_last_rx_err = 4u; return 0u; }
                    /* Discard stale/out-of-band reply and keep waiting for expect_op */
                    pos = 0u; need = COPROC_HDR_SIZE;
                }
            }
        } while (++j);
    }
    return 0;
}

static void coproc_tx_frame(uint8_t op, const void *payload, uint16_t len) {
    uint8_t fl = ucp_next_flags;
    ucp_next_flags = COPROC_FLAG_NO_CRC;
    if (uos_coproc_ready) {
        for (;;) {
            if (!uos_spi_video_request && !uos_spi_video_active) {
                if (!uos_audio_bank_ready && (!radio_mode || sync_phase != 3u)) {
                    UosAudioService();
                }
                /* At 1.79 Mbps (or live radio), gate TX start strictly to VBlank;
                 * PA7 open-drain HIGH pauses ESP8266 TX if a burst nears scanout. */
                if ((!(radio_mode && music_playing) && !uos_coproc_fast) ||
                    sync_phase != 3u || sync_pulse <= 12u ||
                    (uos_coproc_fast && sync_pulse >= 232u)) {
                    break;
                }
            } else if (!radio_mode) {
                UosAudioService();
            }
        }
    }
    uart_flush_rx();
    coproc_tx_hdr(op, fl, len);
    uart_tx_buf(payload, len);
}
static uint8_t coproc_send_and_ack(uint8_t op, const void *payload, uint16_t len) __attribute__((noinline));
static uint8_t coproc_send_and_ack(uint8_t op, const void *payload, uint16_t len) {
    coproc_tx_frame(op, payload, len);
    return coproc_recv_reply(COPROC_RSP_ACK, uos_coproc_ready ? 200u : 1600u);
}
static uint8_t coproc_ping_try(uint8_t tries, uint16_t tmo) {
    while (tries--) {
        coproc_tx_frame(COPROC_CMD_PING, NULL, 0u);
        if (coproc_recv_reply(COPROC_RSP_PONG, tmo)) {
            if (ucp_rx.hdr.length >= sizeof(coproc_rsp_pong_t)) {
                coproc_rsp_pong_t pg; memcpy(&pg, ucp_avr_rx_payload(&ucp_rx), sizeof(pg));
                coproc_arena_cap = pg.arena_cap;
                coproc_arena_used = pg.arena_used;
            }
            return 1u;
        }
    }
    return 0u;
}
static uint8_t coproc_switch_baud(uint32_t baud, uint8_t ubrr, uint16_t wait_u) __attribute__((noinline));
static uint8_t coproc_switch_baud(uint32_t baud, uint8_t ubrr, uint16_t wait_u) {
    coproc_cmd_set_baud_t sb = { baud, 0u, {0, 0, 0} };
    ucp_next_flags = (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_NO_ACK);
    coproc_tx_frame(COPROC_CMD_SET_BAUD, &sb, sizeof(sb));
    spin_wait(wait_u);
    uart_set_baud(0u, ubrr);
    uart_flush_rx();
    return coproc_ping_try(3u, 1400u);
}

/* =========================================================================
 * Multi-Stream UMX1 Bridge (Streams 1=Radio, 2=Chat+NTP, 3=Web+Image)
 * ========================================================================= */
#define UMX_TYPE_DATA       0x03u
#define UMX_TYPE_CLOSE      0x05u
#define UMX_TYPE_RST        0x06u
#define UMX_TYPE_HELLO_OK   0x81u
#define UMX_TYPE_OPEN_OK    0x82u
#define UMX_FLAG_UNREL      0x01u

static uint8_t coproc_uart_safe(void) {
    if (uos_spi_video_request || uos_spi_video_active) return 0u;
    if (sync_phase != 3u) return 1u;
    return (uint8_t)(sync_pulse <= 12u || sync_pulse >= 232u);
}

static void coproc_tx_2buf(uint8_t op, const void *h, uint8_t hlen, const void *d, uint16_t dlen) __attribute__((noinline));
static void coproc_tx_2buf(uint8_t op, const void *h, uint8_t hlen, const void *d, uint16_t dlen) {
    uart_flush_rx();
    coproc_tx_hdr(op, COPROC_FLAG_NO_CRC, (uint16_t)(hlen + dlen));
    uart_tx_buf(h, hlen);
    uart_tx_buf(d, dlen);
}

static uint8_t coproc_umx_io(uint8_t op, uint8_t sid, uint8_t arg0,
                             const void *data, uint16_t len,
                             coproc_rsp_umx_io_t *rsp_out,
                             const uint8_t **rx_data, uint16_t *rx_len) __attribute__((noinline));
static uint8_t coproc_umx_io(uint8_t op, uint8_t sid, uint8_t arg0,
                             const void *data, uint16_t len,
                             coproc_rsp_umx_io_t *rsp_out,
                             const uint8_t **rx_data, uint16_t *rx_len) {
    if (len > 250u) len = 250u;
    uint8_t h[4] = { op, sid, arg0, 0u };
    coproc_tx_2buf(COPROC_CMD_UMX_IO, h, sizeof(h), data, len);
    uint16_t tmo = (op == COPROC_UMX_OP_START) ? 2400u : 800u;
    if (!coproc_recv_reply(COPROC_RSP_UMX_IO, tmo) ||
        ucp_rx.hdr.length < sizeof(coproc_rsp_umx_io_t)) return 0u;
    const uint8_t *pl = ucp_avr_rx_payload(&ucp_rx);
    coproc_rsp_umx_io_t rsp;
    memcpy(&rsp, pl, sizeof(rsp));
    if (rsp_out) *rsp_out = rsp;
    if (rx_data) *rx_data = pl + sizeof(rsp);
    if (rx_len)  *rx_len  = (uint16_t)(ucp_rx.hdr.length - sizeof(rsp));
    return (uint8_t)(rsp.status == 0u);
}

static uint8_t mod_u8(uint8_t n, uint8_t d) __attribute__((noinline));
static uint8_t mod_u8(uint8_t n, uint8_t d) {
    while (n >= d) n = (uint8_t)(n - d);
    return n;
}

static uint8_t synth_voices_on = 0u;

static void coproc_apu_ensure(void) __attribute__((noinline));
static void coproc_apu_ensure(void) {
    if (apu_ready) return;
    coproc_cmd_apu_config_t cfg;
    memset(&cfg, 0, sizeof(cfg));
    cfg.num_voices = 3u;
    cfg.flags = COPROC_APU_FLAG_SOFT_CLIP;
    cfg.out_fmt = COPROC_APU_OUT_MONO_ADPCM2_FAST16;
    cfg.out_rate = COPROC_APU_DEFAULT_RATE;
    cfg.master_vol = 255u;
    if (coproc_send_and_ack(COPROC_CMD_APU_CONFIG, &cfg, sizeof(cfg))) apu_ready = 1u;
}

static void coproc_apu_radio_sync(uint8_t enable, uint8_t reset) __attribute__((noinline));
static void coproc_apu_radio_sync(uint8_t enable, uint8_t reset) {
    if (enable) coproc_apu_ensure();
    if (!apu_ready) return;
    coproc_apu_op_stream_cfg_t sc;
    memset(&sc, 0, sizeof(sc));
    sc.op = COPROC_APU_W_STREAM_CFG;
    sc.stream_id = RADIO_STREAM_ID;
    sc.flags = enable ? (uint8_t)(COPROC_APU_STREAM_ENABLE | COPROC_APU_STREAM_AUTO_FB |
                                  (reset ? COPROC_APU_STREAM_RESET : 0u))
                      : 0u;
    sc.vol = (music_vol == 1u) ? 80u : ((music_vol == 3u) ? 208u : 144u);
    sc.prebuf_bytes = radio_half_rate ? 512u : 1024u;
    (void)coproc_send_and_ack(COPROC_CMD_APU_WRITE, &sc, sizeof(sc));
    if (reset || !enable) { apu_dec_st = 0u; apu_dec_acc = 0x80u; }
}

/* 3-voice chiptune sequencer offloaded to ESP8266 APU hardware voices 0..2 (0 AVR synth CPU!) */
static void coproc_apu_synth_step(void) __attribute__((noinline));
static void coproc_apu_synth_step(void) {
    if (!music_playing || radio_mode) {
        if (synth_voices_on && apu_ready) {
            coproc_apu_op_gate_t g[3];
            for (uint8_t v = 0u; v < 3u; v++) {
                g[v].op = COPROC_APU_W_GATE; g[v].voice = v;
                g[v].gate_flags = COPROC_APU_GATE_OFF; g[v].reserved = 0u;
            }
            (void)coproc_send_and_ack(COPROC_CMD_APU_WRITE, g, sizeof(g));
            synth_voices_on = 0u;
        }
        return;
    }
    if (!assets_loaded) return;
    coproc_apu_ensure();
    if (!apu_ready) return;
    if (++music_tick < 9u && synth_voices_on) return;
    music_tick = 0u;
    if (synth_voices_on) music_step = (uint8_t)((music_step + 1u) & 15u);
    uint8_t st_idx = mod_u8(music_track, MUSIC_NUM_TRACKS);
    static const uint16_t toff[3] PROGMEM = { ASSET_OFF_LEAD, ASSET_OFF_ARP, ASSET_OFF_BASS };
    static const uint8_t  vsrc[3] PROGMEM = { COPROC_APU_SRC_PULSE, COPROC_APU_SRC_PULSE, COPROC_APU_SRC_TRI_SAW };
    static const uint8_t  vdty[3] PROGMEM = { 64u, 128u, 144u };
    coproc_apu_op_trigger_t tr[3];
    memset(tr, 0, sizeof(tr));
    for (uint8_t v = 0u; v < 3u; v++) {
        uint8_t note = 0u;
        uint16_t inc = 0u;
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(ASSET_SPI_ADDR + pgm_read_word(&toff[v]) + (uint16_t)st_idx * 16u + music_step), &note, 1u);
        if (note < 18u) UosSpiRead(DOC_SPI_BANK, (uint16_t)(ASSET_SPI_ADDR + ASSET_OFF_NOTES + (uint16_t)note * 2u), &inc, 2u);
        tr[v].op = COPROC_APU_W_TRIGGER;
        tr[v].voice = v;
        tr[v].src_mode = pgm_read_byte(&vsrc[v]);
        tr[v].duty_shape = pgm_read_byte(&vdty[v]);
        tr[v].vol = inc ? (uint8_t)((v == 0u ? 36u : (v == 1u ? 20u : 28u)) * music_vol) : 0u;
        tr[v].phase_inc = ((uint32_t)inc) << 17; /* 7.87 kHz 2x-decimated ADPCM2 -> exact pitch! */
        tr[v].gate_flags = inc ? COPROC_APU_GATE_ON : COPROC_APU_GATE_OFF;
    }
    (void)coproc_send_and_ack(COPROC_CMD_APU_WRITE, tr, sizeof(tr));
    synth_voices_on = 1u;
}

static uint8_t streaming = 0u;

/* Zero-latency streaming COPROC_SYNC_SHORT (0xA6) APU_RENDER at 894,886 bps:
 * Decodes each ADPCM2 byte (~104 AVR cycles) inside the 320-cycle inter-byte gap
 * straight into the inactive mix_buf bank -> 0 extra cycles after last byte!
 *  - 7.87 kHz: 131 samples (33 B payload, 40 B RX) -> finishes inside VBlank!
 *  - 15.73 kHz: 262 samples (66 B payload, 73 B RX) -> finishes BEFORE active video! */
static uint8_t coproc_apu_fetch_radio(volatile uint8_t *dst, uint16_t samples) {
    if (!apu_ready || (radio_mode ? (radio_stream_ok < 2u) : !synth_voices_on) || !coproc_uart_safe()) return 0u;
    uint8_t half = radio_mode ? radio_half_rate : 1u;
    uint16_t req_n = half ? (uint16_t)(samples >> 1) : samples;
    uint8_t enc_n = (uint8_t)((req_n + 3u) >> 2);
    uint8_t tail_k = (uint8_t)(req_n & 3u);
    if (!tail_k) tail_k = 4u;

    uint8_t req[7] = { COPROC_SYNC_SHORT, COPROC_CMD_APU_RENDER, 4u,
                       (uint8_t)req_n, (uint8_t)(req_n >> 8),
                       COPROC_APU_OUT_MONO_ADPCM2_FAST16, 0u };
    uart_tx_buf(req, 7u);

    uint8_t *dp = (uint8_t *)dst;
    uint8_t *dp_end = dp + samples;
    uint8_t st = apu_dec_st, acc = apu_dec_acc;
    uint8_t pk0 = 0u, pk1 = 0u, prev = acc;
    uint8_t pos = 0u, need = 3u, hdr_ok = 0u, st_on = 0u;
    uint8_t hdr_op = 0u, hdr_len = 0u;
    uint16_t spins = 60000u;
    while (spins--) {
        uint8_t b;
        if (uart_rx_try(&b, NULL)) {
            if (pos == 0u) {
                if (b != COPROC_SYNC_SHORT) continue;
            } else if (pos == 1u) {
                hdr_op = b;
            } else if (pos == 2u) {
                hdr_len = b;
                need = (uint8_t)(3u + hdr_len);
                hdr_ok = (uint8_t)(hdr_op == COPROC_RSP_APU_PCM &&
                                   hdr_len >= (uint8_t)(sizeof(coproc_rsp_apu_pcm_t) + enc_n));
            } else if (pos == 6u) {
                st_on = (uint8_t)((b & 0x80u) != 0u);
            } else if (pos >= 7u && hdr_ok) {
                uint8_t d_idx = (uint8_t)(pos - 7u);
                if (d_idx < enc_n) {
                    uint8_t k = (d_idx + 1u == enc_n) ? tail_k : 4u;
                    uint8_t raw = b;
                    do {
                        uint8_t code = (uint8_t)(raw & 3u);
                        raw >>= 2;
                        uint8_t mag = (uint8_t)(code & 1u);
                        uint8_t d = pgm_read_byte(&apu_f2_delta_pgm[(uint8_t)((st << 1) | mag)]);
                        uint8_t old = acc;
                        if (code & 2u) {
                            acc = (acc > d) ? (uint8_t)(acc - d) : 0u;
                        } else {
                            uint8_t lim = (uint8_t)(255u - d);
                            acc = (acc < lim) ? (uint8_t)(acc + d) : 255u;
                        }
                        st = mag ? (uint8_t)(st < 13u ? st + 2u : 15u) : (uint8_t)(st ? st - 1u : 0u);
                        if (half) *dp++ = (uint8_t)(((uint16_t)old + (uint16_t)acc) >> 1);
                        *dp++ = acc;
                    } while (--k);
                    if ((d_idx & 3u) == 0u) {
                        uint8_t am = (acc >= 128u) ? (uint8_t)(acc - 128u) : (uint8_t)(128u - acc);
                        uint8_t df = (acc > prev) ? (uint8_t)(acc - prev) : (uint8_t)(prev - acc);
                        if (am > pk0) pk0 = am;
                        if (df > pk1) pk1 = df;
                        prev = acc;
                    }
                }
            }
            pos++;
            if (pos >= need) break;
        }
    }
    if (!hdr_ok || pos < need) return 0u;

    while (dp < dp_end) *dp++ = acc;
    apu_dec_st = st;
    apu_dec_acc = acc;
    if (radio_mode && st_on != radio_started) {
        if (radio_started && !st_on) radio_underruns++;
        radio_started = st_on;
        uos_coproc_radio_started = st_on;
        radio_label_dirty = 1u;
    }
    if (st_on || !radio_mode) {
        if (radio_mode) { radio_pkts++; uos_coproc_radio_pkts = radio_pkts; }
        music_vu[0] = (uint8_t)(pk0 >> 2);
        music_vu[1] = (uint8_t)(pk1 >> 2);
        music_vu[2] = (uint8_t)((pk0 + pk1) >> 3);
    } else {
        music_vu[0] = music_vu[1] = music_vu[2] = 0u;
    }
    return 1u;
}

static void radio_send_preset(void) __attribute__((noinline));
static void radio_send_preset(void) {
    coproc_apu_radio_sync(1u, 1u);
    char cmd[18];
    strcpy_P(cmd, PSTR("ButtonPlay "));
    cmd[11] = (char)('1' + mod_u8(music_track, RADIO_NUM_STATIONS));
    cmd[12] = ' ';
    cmd[13] = radio_half_rate ? '2' : '1';
    cmd[14] = 0;
    coproc_rsp_umx_io_t rsp;
    (void)coproc_umx_io(COPROC_UMX_OP_SEND, RADIO_STREAM_ID, UMX_FLAG_UNREL,
                        cmd, 14u, &rsp, NULL, NULL);
}

static void radio_open_stream(void) __attribute__((noinline));
static void radio_open_stream(void) {
    radio_ring_reset();
    radio_stream_ok = 0u;
    radio_pkts = 0u;
    strcpy_P(radio_label, PSTR("UMX1..."));
    radio_label_dirty = 1u;
    coproc_apu_radio_sync(1u, 1u);
    if (!umx_started) (void)umx_connect_target(NULL);
    coproc_rsp_umx_io_t rsp;
    if (coproc_umx_io(COPROC_UMX_OP_POLL, 0u, 0u, NULL, 0u, &rsp, NULL, NULL)) {
        radio_connected = rsp.connected;
        if (radio_connected) net_open_stream(&radio_stream_ok, RADIO_STREAM_ID, UMX_SVC_AUDIO, PSTR("radio"), 5u);
    }
}

static void radio_close_stream(void) __attribute__((noinline));
static void radio_close_stream(void) {
    coproc_apu_radio_sync(0u, 0u);
    if (radio_stream_ok) {
        coproc_rsp_umx_io_t rsp;
        (void)coproc_umx_io(COPROC_UMX_OP_CLOSE, RADIO_STREAM_ID, 0u, NULL, 0u, &rsp, NULL, NULL);
        radio_stream_ok = 0u;
    }
    radio_ring_reset();
    uos_coproc_radio_started = 0u;
}

/* Unified Multi-Stream UMX1 Pump (Chat/NTP + Web/Gopher/Image + Radio metadata) */
static void coproc_umx_pump(uint8_t max_iter, uint8_t radio_live) {
    uint8_t *sp[4] = { &radio_stream_ok, &chat_stream_ok, &web_stream_ok, &tnet_stream_ok };
    for (uint8_t iter = 0; iter < max_iter; iter++) {
        if (!coproc_uart_safe()) break;
        coproc_rsp_umx_io_t rsp;
        const uint8_t *pdata = NULL;
        uint16_t plen = 0u;
        if (!coproc_umx_io(COPROC_UMX_OP_POLL, 0u, 0u, NULL, 0u, &rsp, &pdata, &plen)) break;
        if (rsp.connected != radio_connected) {
            radio_connected = rsp.connected;
            radio_label_dirty = 1u;
        }
        uint8_t sid = rsp.stream_id;
        if (rsp.ev_type == UMX_TYPE_DATA && plen > 0u) {
            if (sid == RADIO_STREAM_ID && radio_live) radio_on_packet(pdata, plen);
            else if (sid == CHAT_STREAM_ID) net_on_chat_packet(pdata, plen);
            else if (sid == WEB_STREAM_ID)  net_on_web_packet(pdata, plen);
            else if (sid == TELNET_STREAM_ID) tnet_on_packet(pdata, plen);
        } else if (sid >= 1u && sid <= 4u) {
            if (rsp.ev_type == UMX_TYPE_OPEN_OK) {
                *sp[sid - 1u] = 2u;
                if (sid == RADIO_STREAM_ID) { radio_send_preset(); radio_label_dirty = 1u; }
                else if (sid == CHAT_STREAM_ID) net_send_op_pkt(CHAT_STREAM_ID, 'T', NULL, 0u);
            } else if (rsp.ev_type == UMX_TYPE_CLOSE || rsp.ev_type == UMX_TYPE_RST) {
                *sp[sid - 1u] = 0u;
                if (sid == RADIO_STREAM_ID) radio_label_dirty = 1u;
                else if (sid == WEB_STREAM_ID) web_loading = 0u;
                else if (sid == TELNET_STREAM_ID) tnet_conn = 0u;
            }
        }
        if (radio_connected && coproc_uart_safe()) {
            if (radio_live && !radio_stream_ok) net_open_stream(&radio_stream_ok, RADIO_STREAM_ID, UMX_SVC_AUDIO, PSTR("radio"), 5u);
            else if (!chat_stream_ok) net_open_chat_stream();
            else if (chat_stream_ok == 2u && !web_stream_ok) net_ensure_web_stream();
            else if (web_stream_ok == 2u && !tnet_stream_ok) net_ensure_tnet_stream();
        }
        if (rsp.pending == 0u && rsp.ev_type == 0u) break;
    }
    uos_coproc_radio_conn    = radio_connected;
    uos_coproc_radio_mode    = radio_mode;
    uos_coproc_radio_half    = radio_half_rate;
    uos_coproc_radio_started = radio_started;
    uos_coproc_radio_pkts    = radio_pkts;
    uos_coproc_clk_sync      = clk_synced;
    uos_coproc_chat_cnt      = chat_line_cnt;
    uos_coproc_web_cnt       = web_line_cnt;
}

/* =========================================================================
 * Compact FB_DRAW Batch Builder + Dirty-Rect Scissor
 * ========================================================================= */
static uint16_t draw_pos;
typedef struct { uint8_t valid, y0, y1; int16_t x0, x1; } DirtyRect;
static DirtyRect dr0, dr1;
#define has_dirty  dr0.valid
#define has_dirty2 dr1.valid
static int16_t  cur_dx0, cur_dx1;
static uint8_t  cur_dy0, cur_dy1;

static void dr_union(DirtyRect *d, int16_t x, uint8_t y, uint16_t w, uint8_t h) __attribute__((noinline));
static void dr_union(DirtyRect *d, int16_t x, uint8_t y, uint16_t w, uint8_t h) {
    if (!w || !h) return;
    int16_t x0 = x < 0 ? 0 : x;
    int16_t x1 = (int16_t)(x + (int16_t)w);
    if (x1 > UZEOS_SCREEN_W) x1 = UZEOS_SCREEN_W;
    uint16_t y1w = (uint16_t)y + h;
    uint8_t y1 = (y1w > UZEOS_SCREEN_H) ? UZEOS_SCREEN_H : (uint8_t)y1w;
    if (x0 >= x1 || y >= y1) return;
    if (!d->valid) {
        d->x0 = x0; d->y0 = y; d->x1 = x1; d->y1 = y1; d->valid = 1u;
    } else {
        if (x0 < d->x0) d->x0 = x0;
        if (y  < d->y0) d->y0 = y;
        if (x1 > d->x1) d->x1 = x1;
        if (y1 > d->y1) d->y1 = y1;
    }
}
static void mark_dirty_rect(int16_t x, uint8_t y, uint16_t w, uint8_t h) __attribute__((noinline));
static void mark_dirty_rect(int16_t x, uint8_t y, uint16_t w, uint8_t h) { dr_union(&dr0, x, y, w, h); }
static void queue_dirty2(int16_t x, uint8_t y, uint16_t w, uint8_t h) __attribute__((noinline));
static void queue_dirty2(int16_t x, uint8_t y, uint16_t w, uint8_t h) { dr_union(dr0.valid ? &dr1 : &dr0, x, y, w, h); }
static void mark_dirty_all(void) __attribute__((noinline));
static void mark_dirty_all(void) { mark_dirty_rect(0, 0, UZEOS_SCREEN_W, UZEOS_SCREEN_H); }
static void mark_dirty_taskbar(void) __attribute__((noinline));
static void mark_dirty_taskbar(void) { queue_dirty2(0, UZEOS_TASKBAR_Y, UZEOS_SCREEN_W, UZEOS_TASKBAR_H); }

static void draw_begin(void) { draw_pos = 0; }
static void draw_flush(void) __attribute__((noinline));
static void draw_flush(void) {
    if (draw_pos == 0) return;
    for (uint8_t tr = 0u; tr < 2u; tr++) {
        if (coproc_send_and_ack(COPROC_CMD_FB_DRAW, tx_buf, draw_pos)) break;
    }
    draw_pos = 0;
}
static void draw_append(const void *data, uint16_t n) __attribute__((noinline));
static void draw_append(const void *data, uint16_t n) {
    if (draw_pos + n > UCP_TX_CAP) draw_flush();
    memcpy(tx_buf + draw_pos, data, n);
    draw_pos = (uint16_t)(draw_pos + n);
}

static uint8_t fb_band_h = UZEOS_SCREEN_H; /* 216 (15.5K), or 108/54/36 banded fallback for real ESP8266 DRAM */
static uint8_t fb_y_off = 0u;

static uint8_t cp_clip_intersect(int16_t x, uint8_t y, uint16_t w, uint8_t h) __attribute__((noinline));
static uint8_t cp_clip_intersect(int16_t x, uint8_t y, uint16_t w, uint8_t h) {
    int16_t x0 = x > cur_dx0 ? x : cur_dx0;
    uint8_t y0 = y > cur_dy0 ? y : cur_dy0;
    int16_t x1 = (int16_t)(x + (int16_t)w);
    uint16_t y1w = (uint16_t)y + h;
    uint8_t y1 = (y1w > cur_dy1) ? cur_dy1 : (uint8_t)y1w;
    if (x1 > cur_dx1) x1 = cur_dx1;
    if (x0 >= x1 || y0 >= y1) return 0;
    coproc_fb_op_clip_t op = {
        COPROC_FB_OP_CLIP, 0, x0, (int16_t)y0 - (int16_t)fb_y_off, (uint16_t)(x1 - x0), (uint8_t)(y1 - y0)
    };
    draw_append(&op, sizeof(op));
    return 1;
}
static void cp_rect(int16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t c) __attribute__((noinline));
static void cp_rect(int16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t c) {
    if (!w || !h || x >= cur_dx1 || y >= cur_dy1 ||
        x + (int16_t)w <= cur_dx0 || (uint16_t)y + h <= cur_dy0) return;
    coproc_fb_op_rect_t op = { COPROC_FB_OP_RECT, c, x, (int16_t)y - (int16_t)fb_y_off, w, h };
    draw_append(&op, sizeof(op));
}
static uint8_t div_u8(uint8_t n, uint8_t d) __attribute__((noinline));
static uint8_t div_u8(uint8_t n, uint8_t d) {
    uint8_t q = 0u;
    while (n >= d) { n = (uint8_t)(n - d); q++; }
    return q;
}
static uint8_t in_box(int16_t px, uint8_t py, int16_t x, uint8_t y, uint8_t w, uint8_t h) __attribute__((noinline));
static uint8_t in_box(int16_t px, uint8_t py, int16_t x, uint8_t y, uint8_t w, uint8_t h) {
    return (uint8_t)(px >= x && px < (int16_t)(x + (int16_t)w) &&
                     py >= y && py < (uint8_t)(y + h));
}

static void cp_wallpaper_tile(uint8_t wp_idx, int16_t x0, uint8_t y0, int16_t x1, uint8_t y1) __attribute__((noinline));
static void cp_wallpaper_tile(uint8_t wp_idx, int16_t x0, uint8_t y0, int16_t x1, uint8_t y1) {
    if (wp_idx == WP_CUSTOM_IMG) {
        static const coproc_fb_op_rotozoom_t rz_img PROGMEM = {
            COPROC_FB_OP_ROTOZOOM, SLOT_IMAGE, 0u, IMG_W, IMG_H, IMG_W,
            144, 100, UZEOS_SCREEN_W, UZEOS_TASKBAR_Y, 0u, 768u, 915u, 0u, 0u
        };
        coproc_fb_op_rotozoom_t rz;
        memcpy_P(&rz, &rz_img, sizeof(rz));
        rz.dst_cy = (int16_t)(rz.dst_cy - (int16_t)fb_y_off);
        draw_append(&rz, sizeof(rz));
        return;
    }
    if (wp_idx == 0u || wp_idx >= NUM_WALLPAPERS || !uos_coproc_gui_accel) {
        cp_rect(x0, y0, (uint16_t)(x1 - x0), (uint8_t)(y1 - y0), 3u);
        return;
    }
    static const uint8_t wp_stip[4][8] PROGMEM = {
        { 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55, 0xAA, 0x55 },
        { 0x88, 0x00, 0x00, 0x00, 0x88, 0x00, 0x00, 0x00 },
        { 0xFF, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80 },
        { 0x88, 0x11, 0x22, 0x44, 0x88, 0x11, 0x22, 0x44 }
    };
    coproc_fb_op_stipple_rect_t st = {
        COPROC_FB_OP_STIPPLE_RECT, COPROC_STIPPLE_WORLD_ALIGN,
        x0, (int16_t)y0 - (int16_t)fb_y_off, (uint16_t)(x1 - x0), (uint8_t)(y1 - y0),
        2u, 3u, { 0 }
    };
    for (uint8_t r = 0u; r < 8u; r++)
        st.pat[r] = pgm_read_byte(&wp_stip[wp_idx - 1u][(uint8_t)(r + fb_y_off) & 7u]);
    draw_append(&st, sizeof(st));
}
static void cp_text_ex(int16_t x, uint8_t y, const void *s, uint8_t is_pgm, uint8_t fg) __attribute__((noinline));
static void cp_text_ex(int16_t x, uint8_t y, const void *s, uint8_t is_pgm, uint8_t fg) {
    if (x >= cur_dx1 || y >= cur_dy1 || (uint8_t)(y + 7u) <= cur_dy0) return;
    uint8_t len = is_pgm ? (uint8_t)strlen_P((PGM_P)s) : (uint8_t)strlen((const char *)s);
    if (len == 0) return;
    if (len > 40u) len = 40u;
    if (x + (int16_t)((uint16_t)len * 6u) <= cur_dx0) return;
    if (draw_pos + sizeof(coproc_fb_op_glyph_run_t) + len > UCP_TX_CAP) draw_flush();
    coproc_fb_op_glyph_run_t op = {
        COPROC_FB_OP_GLYPH_RUN, SLOT_FONT5X7, fg, 0, 5, 7, 6, 32, 5,
        COPROC_GLYPH_FLAG_COLMAJ, x, (int16_t)y - (int16_t)fb_y_off, len
    };
    memcpy(tx_buf + draw_pos, &op, sizeof(op));
    draw_pos = (uint16_t)(draw_pos + sizeof(op));
    if (is_pgm) memcpy_P(tx_buf + draw_pos, (PGM_P)s, len);
    else        memcpy(tx_buf + draw_pos, s, len);
    draw_pos = (uint16_t)(draw_pos + len);
}
#define cp_text(x, y, s, fg)   cp_text_ex((x), (y), (s), 0u, (fg))
#define cp_text_P(x, y, s, fg) cp_text_ex((x), (y), (s), 1u, (fg))
static void cp_icon16(int16_t x, uint8_t y, uint8_t icon_id, uint8_t fg) {
    if (draw_pos + sizeof(coproc_fb_op_glyph_run_t) + 1u > UCP_TX_CAP) draw_flush();
    coproc_fb_op_glyph_run_t op = {
        COPROC_FB_OP_GLYPH_RUN, SLOT_ICONS16, fg, 0, 16, 16, 16, 0, 32,
        0, x, (int16_t)y - (int16_t)fb_y_off, 1
    };
    memcpy(tx_buf + draw_pos, &op, sizeof(op));
    draw_pos = (uint16_t)(draw_pos + sizeof(op));
    tx_buf[draw_pos++] = icon_id;
}
static void cp_bevel_ex(int16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t fill, uint8_t flags) __attribute__((noinline));
static void cp_bevel_ex(int16_t x, uint8_t y, uint16_t w, uint8_t h, uint8_t fill, uint8_t flags) {
    uint8_t raised = (uint8_t)(flags & 1u), sh = (uint8_t)(flags & 2u);
    if (uos_coproc_gui_accel) {
        coproc_fb_op_ui_box_t op = {
            COPROC_FB_OP_UI_BOX, (uint8_t)((raised ? 0u : COPROC_UIBOX_SUNKEN) | (sh ? COPROC_UIBOX_SHADOW : 0u)),
            x, (int16_t)y - (int16_t)fb_y_off, w, h, fill, 1u, 0u, 0u
        };
        draw_append(&op, sizeof(op));
        return;
    }
    uint8_t tl = raised ? 1u : 0u, br = raised ? 0u : 1u;
    cp_rect(x, y, w, h, fill);
    cp_rect(x, y, w, 1, tl);
    cp_rect(x, y, 1, h, tl);
    cp_rect(x, (uint8_t)(y + h - 1u), w, 1, br);
    cp_rect((int16_t)(x + (int16_t)w - 1), y, 1, h, br);
}
#define cp_bevel(x, y, w, h, f, r) cp_bevel_ex((x), (y), (w), (h), (f), (r))
#define cp_panel(x, y, w, h, f, s) cp_bevel_ex((x), (y), (w), (h), (f), (uint8_t)(1u | ((s) ? 2u : 0u)))
static void cp_btn_P(int16_t x, uint8_t y, uint8_t w, uint8_t h, PGM_P s, uint8_t act) __attribute__((noinline));
static void cp_btn_P(int16_t x, uint8_t y, uint8_t w, uint8_t h, PGM_P s, uint8_t act) {
    cp_bevel(x, y, w, h, act ? 3u : 2u, (uint8_t)!act);
    cp_text_P((int16_t)(x + 4), (uint8_t)(y + ((h - 7u) >> 1)), s, act ? 1u : 0u);
}
static int16_t dw_x;
static uint8_t dw_y;
static void dw_rect(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, uint8_t c) __attribute__((noinline));
static void dw_rect(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, uint8_t c) {
    cp_rect((int16_t)(dw_x + rx), (uint8_t)(dw_y + ry), w, h, c);
}
static void dw_bevel(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, uint8_t fill, uint8_t raised) __attribute__((noinline));
static void dw_bevel(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, uint8_t fill, uint8_t raised) {
    cp_bevel((int16_t)(dw_x + rx), (uint8_t)(dw_y + ry), w, h, fill, raised);
}
static void dw_text_ex(uint8_t rx, uint8_t ry, const void *s, uint8_t is_pgm, uint8_t fg) __attribute__((noinline));
static void dw_text_ex(uint8_t rx, uint8_t ry, const void *s, uint8_t is_pgm, uint8_t fg) {
    cp_text_ex((int16_t)(dw_x + rx), (uint8_t)(dw_y + ry), s, is_pgm, fg);
}
#define dw_text(rx, ry, s, fg)   dw_text_ex((rx), (ry), (s), 0u, (fg))
#define dw_text_P(rx, ry, s, fg) dw_text_ex((rx), (ry), (s), 1u, (fg))
static void dw_btn_P(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, PGM_P s, uint8_t act) __attribute__((noinline));
static void dw_btn_P(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, PGM_P s, uint8_t act) {
    cp_btn_P((int16_t)(dw_x + rx), (uint8_t)(dw_y + ry), w, h, s, act);
}

/* Data-driven PROGMEM button bars (draws & hit-tests any toolbar in 1 call!) */
typedef struct { uint8_t x, w; char lbl[7]; } UiBtn;

static void dw_btn_bar(uint8_t y, uint8_t h, const UiBtn *btns, uint8_t cnt, uint8_t act_mask) __attribute__((noinline));
static void dw_btn_bar(uint8_t y, uint8_t h, const UiBtn *btns, uint8_t cnt, uint8_t act_mask) {
    for (uint8_t i = 0; i < cnt; i++) {
        uint8_t bx = pgm_read_byte(&btns[i].x), bw = pgm_read_byte(&btns[i].w);
        dw_btn_P(bx, y, bw, h, btns[i].lbl, (uint8_t)((act_mask >> i) & 1u));
    }
}

static int8_t hit_btn_bar(uint8_t ux, const UiBtn *btns, uint8_t cnt) __attribute__((noinline));
static int8_t hit_btn_bar(uint8_t ux, const UiBtn *btns, uint8_t cnt) {
    for (uint8_t i = 0; i < cnt; i++) {
        uint8_t bx = pgm_read_byte(&btns[i].x), bw = pgm_read_byte(&btns[i].w);
        if (ux >= bx && ux < (uint8_t)(bx + bw)) return (int8_t)i;
    }
    return -1;
}

static const UiBtn btns_cmd_pgm[5] PROGMEM = {
    { 6, 28, "dir" }, { 36, 32, "help" }, { 70, 34, "save" },
    { 106, 30, "mem" }, { 138, 32, "Pst" }
};
static const UiBtn btns_uapp_pgm[3] PROGMEM = {
    { 6, 48, "Z80" }, { 56, 56, "Sokob" }, { 114, 56, "80Col" }
};
static const UiBtn btns_files_pgm[3] PROGMEM = {
    { 6, 34, "Open" }, { 42, 26, "SD:" }, { 70, 22, "U:" }
};
static const UiBtn btns_dlg_pgm[2]  PROGMEM = { { 38, 54, "OK" }, { 104, 60, "Cancel" } };

static void fmt_i32(char *dst, int32_t v);
static void dw_kv_P(uint8_t ry, PGM_P pfx, int32_t v, PGM_P sfx) __attribute__((noinline));
static void dw_kv_P(uint8_t ry, PGM_P pfx, int32_t v, PGM_P sfx) {
    char ln[28], n[10];
    strcpy_P(ln, pfx); fmt_i32(n, v); strcat(ln, n);
    if (sfx) strcat_P(ln, sfx);
    dw_text(7, ry, ln, 0);
}

static void draw_log_lines(uint8_t rx, uint8_t ry, uint16_t spi_base,
                           uint8_t scroll, uint8_t cnt, uint8_t vis,
                           uint8_t fg_norm, uint8_t fg_hi, char hi_ch) __attribute__((noinline));
static void draw_log_lines(uint8_t rx, uint8_t ry, uint16_t spi_base,
                           uint8_t scroll, uint8_t cnt, uint8_t vis,
                           uint8_t fg_norm, uint8_t fg_hi, char hi_ch) {
    for (uint8_t row = 0; row < vis; row++) {
        uint8_t idx = (uint8_t)(scroll + row);
        if (idx >= cnt) break;
        uint8_t ly = (uint8_t)(dw_y + ry + row * 9u);
        if ((uint8_t)(ly + 8u) <= cur_dy0 || ly >= cur_dy1) continue;
        char ln[32];
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(spi_base + (uint16_t)idx * 32u), ln, 32u);
        ln[31] = 0;
        cp_text((int16_t)(dw_x + rx), ly, ln, (hi_ch && ln[0] == hi_ch) ? fg_hi : fg_norm);
    }
}

static void cp_scrollbar(int16_t x, uint8_t y, uint8_t h, uint8_t scroll, uint8_t vis, uint8_t total) __attribute__((noinline));
static void cp_scrollbar(int16_t x, uint8_t y, uint8_t h, uint8_t scroll, uint8_t vis, uint8_t total) {
    cp_bevel(x, y, 10, h, 2, 0);
    cp_bevel(x + 1, (uint8_t)(y + 1u), 8, 9, 2, 1);
    cp_text_P(x + 3, (uint8_t)(y + 2u), PSTR("^"), 0);
    cp_bevel(x + 1, (uint8_t)(y + h - 10u), 8, 9, 2, 1);
    cp_text_P(x + 3, (uint8_t)(y + h - 9u), PSTR("v"), 0);
    uint8_t track = (h > 24u) ? (uint8_t)(h - 22u) : 8u;
    uint8_t th = (total > vis) ? (uint8_t)((uint16_t)(track * vis) / total) : track;
    if (th < 6u) th = 6u;
    uint8_t ty = (total > vis && track > th) ? (uint8_t)((uint16_t)((track - th) * scroll) / (uint8_t)(total - vis)) : 0u;
    cp_bevel(x + 1, (uint8_t)(y + 11u + ty), 8, th, 3, 1);
}

/* =========================================================================
 * Lean 5-Window SymbOS Microkernel + Unlimited UNPK Embedded VM Apps
 * ========================================================================= */
#define NUM_WINS    5u
#define WIN_OPEN   (1u << 0)
#define WIN_MIN    (1u << 1)
#define WIN_MAX    (1u << 2)
#define WIN_SNAP   (1u << 3)

#define APP_FILES   0u
#define APP_CTRL    1u
#define APP_CMD     2u
#define APP_MUSIC   3u
#define APP_UAPP    4u

#define START_X      2
#define START_Y    104
#define START_W     90
#define START_H     96
#define SUB_X       91
#define SUB_W       84
#define SUB_ITEM_H  11

typedef struct {
    int16_t  x;
    uint8_t  y;
    uint16_t w;
    uint8_t  h;
    int16_t  rx;
    uint8_t  ry, rw, rh;
    uint8_t  min_w, min_h;
    uint8_t  flags;
} WmWindow;

static const char win_titles_pgm[] PROGMEM =
    "Files\0Control Panel\0Command Prompt\0Music / Radio\0Apps / VM\0";
static const char win_tabs_pgm[NUM_WINS][6] PROGMEM = {
    "Files", "Ctrl", "Cmd", "Radio", "App"
};
static PGM_P pgm_nth(PGM_P p, uint8_t idx) __attribute__((noinline));
static PGM_P pgm_nth(PGM_P p, uint8_t idx) {
    while (idx--) { while (pgm_read_byte(p++)) {} }
    return p;
}

static WmWindow wins[NUM_WINS] = {
    {  42,   6, 154, 122,  42,   6, 154, 122, 140,  96, WIN_OPEN }, /* Files */
    {  54,  10, 184, 134,  54,  10, 184, 134, 180, 130, 0        }, /* Ctrl */
    {  88,  58, 190, 128,  88,  58, 190, 128, 178, 118, WIN_OPEN }, /* Cmd */
    { 114,  38, 156, 110, 114,  38, 156, 110, 152, 108, 0        }, /* Music */
    {  62,  24, 186, 128,  62,  24, 186, 128, 176, 120, 0        }  /* Apps/VM */
};
static uint8_t zorder[NUM_WINS] = {
    APP_CTRL, APP_MUSIC, APP_UAPP, APP_CMD, APP_FILES
};
static uint8_t start_open = 0u;
static uint8_t start_sub_shown = 0u;
static int8_t  start_sub = -1;
static int8_t  start_hover = -1;
static int8_t  sub_hover = -1;
static uint8_t uapp_gui_tick_ev = 0u;
static uint8_t osk_open = 0u;
static uint8_t osk_shift = 0u;

#define OSK_X 20
#define OSK_Y 148
#define OSK_W 248
#define OSK_H 52

/* Right-click context menu (0=closed, 1=Desktop, 2=Files), Auto-Saver & Firmware RTC/TZ */
#define CTX_W      68
#define CTX_ITEMS   5u
#define CTX_H      61
static uint8_t  ctx_open = 0u;
static int16_t  ctx_x = 0;
static uint8_t  ctx_y = 0u;
static int8_t   ctx_hover = -1;
static uint8_t  saver_opt = 2u;   /* 0=Off, 1=1m, 2=3m, 3=5m */
static uint8_t  saver_auto = 0u;
static uint16_t idle_sec = 0u;
static int8_t   clk_tz_hr = 127;  /* 127=Auto (firmware/host TZ), else -12..+14 hours */
static uint8_t  fw_clk_ok = 1u;   /* cleared if legacy firmware rejects COPROC_CMD_CLOCK */
static uint8_t  locale_flags = 0u; /* bit0=UK kbd, bit1=12h clk, bit2=Temp C, bit3=DD/MM */
static uint32_t clk_utc = 0ul;

static uint8_t fw_clock_sync(uint8_t flags) __attribute__((noinline));
static uint8_t fw_clock_sync(uint8_t flags) {
    if (!fw_clk_ok) return 0u;
    coproc_cmd_clock_t cc = { flags, 0u, (clk_tz_hr == 127) ? 0 : (int16_t)clk_tz_hr * 60 };
    coproc_tx_frame(COPROC_CMD_CLOCK, &cc, sizeof(cc));
    if (!coproc_recv_reply(COPROC_RSP_CLOCK, 320u)) {
        if (ucp_last_rx_err == 4u) fw_clk_ok = 0u;
        return 0u;
    }
    if (ucp_rx.hdr.length >= sizeof(coproc_rsp_clock_t)) {
        coproc_rsp_clock_t cr; memcpy(&cr, ucp_avr_rx_payload(&ucp_rx), sizeof(cr));
        if (cr.flags & COPROC_CLK_FLAG_SYNCED) {
            clk_hour = cr.hour; clk_min = cr.minute; clk_sec = cr.second;
            clk_utc = cr.unix_utc;
            clk_synced = 1u; uos_coproc_clk_sync = 1u;
            return 1u;
        }
    }
    return 0u;
}

#define DRAG_NONE   0u
#define DRAG_MOVE   1u
#define DRAG_RESIZE 2u
#define DRAG_APP    3u
static uint8_t  drag_mode = DRAG_NONE;
static int16_t  drag_ox, drag_rx;
static uint16_t drag_rw;
static uint8_t  drag_oy, drag_ry, drag_rh, drag_outlined = 0u;

static void xor_px(uint16_t x, uint8_t y) {
    uint16_t a = (uint16_t)((uint16_t)y * UZEOS_FB_STRIDE + (x >> 2));
    uint8_t b = 0u, m = (uint8_t)(3u << ((3u - (x & 3u)) * 2u));
    UosSpiRead(UZEOS_FB_BANK, a, &b, 1u);
    b ^= m;
    UosSpiWrite(UZEOS_FB_BANK, a, &b, 1u);
}

static void xor_outline_rect(int16_t x, uint8_t y, uint16_t w, uint8_t h) __attribute__((noinline));
static void xor_outline_rect(int16_t x, uint8_t y, uint16_t w, uint8_t h) {
    if (w < 2u || h < 2u || x < 0) return;
    uint16_t x0 = (uint16_t)x, x1 = (uint16_t)(x0 + w - 1u);
    uint8_t y1 = (uint8_t)(y + h - 1u);
    if (x1 >= UZEOS_SCREEN_W) x1 = UZEOS_SCREEN_W - 1u;
    if (y1 >= UZEOS_SCREEN_H) y1 = UZEOS_SCREEN_H - 1u;
    UosCursorHide();
    uint8_t b0 = (uint8_t)(x0 >> 2), bn = (uint8_t)((x1 >> 2) - b0 + 1u);
    uint8_t ys[2] = { y, y1 };
    for (uint8_t e = 0u; e < 2u; e++) {
        uint16_t a = (uint16_t)((uint16_t)ys[e] * UZEOS_FB_STRIDE + b0);
        UosSpiRead(UZEOS_FB_BANK, a, row_buf, bn);
        for (uint8_t i = 0u; i < bn; i++) row_buf[i] ^= 0x3Cu;
        UosSpiWrite(UZEOS_FB_BANK, a, row_buf, bn);
    }
    for (uint8_t yy = (uint8_t)(y + 1u); yy < y1; yy = (uint8_t)(yy + 2u)) {
        xor_px(x0, yy);
        xor_px(x1, yy);
    }
    UosCursorShow();
}
static void drag_xor(void) __attribute__((noinline));
static void drag_xor(void) { xor_outline_rect(drag_rx, drag_ry, drag_rw, drag_rh); }
static void drag_begin(uint8_t mode, const WmWindow *w) __attribute__((noinline));
static void drag_begin(uint8_t mode, const WmWindow *w) {
    drag_mode = mode; drag_rx = w->x; drag_ry = w->y; drag_rw = w->w; drag_rh = w->h; drag_outlined = 0u;
}
static void drag_update(int16_t nx, uint8_t ny, uint16_t nw, uint8_t nh) __attribute__((noinline));
static void drag_update(int16_t nx, uint8_t ny, uint16_t nw, uint8_t nh) {
    if (nx == drag_rx && ny == drag_ry && nw == drag_rw && nh == drag_rh) return;
    if (drag_outlined) drag_xor();
    drag_rx = nx; drag_ry = ny; drag_rw = nw; drag_rh = nh;
    drag_xor();
    drag_outlined = 1u;
}

static uint8_t  stream_y = 0u, stream_y_end = 0u;
static uint8_t  stream_bx0 = 0u, stream_bx1 = UZEOS_FB_STRIDE;
static uint8_t  stream_wait_frame = 0u;

/* Persistent Preferences struct in ESP Flash Sector 0 */
typedef struct {
    uint32_t magic;
    uint8_t  theme;
    uint8_t  wallpaper;
    uint8_t  uze_skip;
    uint8_t  uze_ret;
    uint8_t  c_ws[4];
    uint8_t  c_tb[4];
    int16_t  wx[NUM_WINS];
    int16_t  wy[NUM_WINS];
    uint8_t  wflags[NUM_WINS];
    int8_t   tz_hr;
    char     pins[60];
    uint8_t  locale;
} UnosPrefs;

static void desk_pin_get(uint8_t idx, char out[10]) __attribute__((noinline));
static void desk_pin_get(uint8_t idx, char out[10]) {
    UosSpiRead(DOC_SPI_BANK, (uint16_t)(DESK_PIN_SPI + (uint16_t)idx * 10u), out, 10u);
    out[9] = 0;
}

static void desk_pin_set(uint8_t idx, const char *nm) __attribute__((noinline));
static void desk_pin_set(uint8_t idx, const char *nm) {
    if (idx >= NUM_ICONS16) return;
    char b[10]; memset(b, 0, sizeof(b));
    strncpy(b, nm, 9u);
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(DESK_PIN_SPI + (uint16_t)idx * 10u), b, 10u);
}

static void desk_pin_reset(void) __attribute__((noinline));
static void desk_pin_reset(void) {
    static const char def_pins[6][6] PROGMEM = { "Files", "Edit", "Paint", "Store", "Live", "Games" };
    for (uint8_t i = 0u; i < NUM_ICONS16; i++) {
        char b[10]; memset(b, 0, sizeof(b));
        strcpy_P(b, def_pins[i]);
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(DESK_PIN_SPI + (uint16_t)i * 10u), b, 10u);
    }
}

static uint8_t prefs_save_flash(void) __attribute__((noinline));
static uint8_t prefs_save_flash(void) {
    UnosPrefs p;
    p.magic = FLASH_MAGIC_PREFS;
    p.theme = cur_theme;
    p.wallpaper = cur_wallpaper;
    p.uze_skip = uze_skip_warn;
    p.uze_ret = (uint8_t)((uze_return_en & 3u) | (uze_hide_pres ? 4u : 0u) |
                          (sfx_en ? 0u : 8u) | ((saver_opt & 3u) << 4) | 0xC0u);
    memcpy(p.c_ws, custom_ws, 4u);
    memcpy(p.c_tb, custom_tb, 4u);
    for (uint8_t i = 0; i < NUM_WINS; i++) {
        p.wx[i] = wins[i].x;
        p.wy[i] = wins[i].y;
        p.wflags[i] = wins[i].flags;
    }
    p.tz_hr = clk_tz_hr;
    UosSpiRead(DOC_SPI_BANK, DESK_PIN_SPI, p.pins, 60u);
    p.locale = (uint8_t)(locale_flags | 0x80u);
    return coproc_flash_write_ram(FLASH_OFF_PREFS, (const uint8_t *)&p, sizeof(p));
}

static uint8_t prefs_load_flash(void) __attribute__((noinline));
static uint8_t prefs_load_flash(void) {
    UnosPrefs p;
    if (!coproc_flash_read_ram(FLASH_OFF_PREFS, (uint8_t *)&p, sizeof(p))) return 0u;
    if (p.magic != FLASH_MAGIC_PREFS) return 0u;
    memcpy(custom_ws, p.c_ws, 4u);
    memcpy(custom_tb, p.c_tb, 4u);
    cur_wallpaper = (p.wallpaper < NUM_WALLPAPERS) ? p.wallpaper : 0u;
    uze_skip_warn = p.uze_skip ? 1u : 0u;
    uze_return_en = ((p.uze_ret & 3u) <= 2u) ? (uint8_t)(p.uze_ret & 3u) : 1u;
    uze_hide_pres = (p.uze_ret & 4u) ? 1u : 0u;
    if (p.uze_ret & 0x40u) {
        sfx_en = (p.uze_ret & 8u) ? 0u : 1u;
        saver_opt = (uint8_t)((p.uze_ret >> 4) & 3u);
        if (p.tz_hr == 127 || (p.tz_hr >= -12 && p.tz_hr <= 14)) clk_tz_hr = p.tz_hr;
    }
    if ((p.uze_ret & 0x80u) && p.pins[0] >= 0x20 && p.pins[0] <= 0x7E)
        UosSpiWrite(DOC_SPI_BANK, DESK_PIN_SPI, p.pins, 60u);
    if ((p.locale & 0x80u) && p.locale != 0xFFu) {
        locale_flags = (uint8_t)(p.locale & 0x0Fu);
        ps2_layout = (uint8_t)(locale_flags & 1u);
    }
    apply_theme(p.theme < NUM_THEMES ? p.theme : 0u);
    for (uint8_t i = 0; i < NUM_WINS; i++) {
        if (p.wx[i] >= 0 && p.wx[i] + (int16_t)wins[i].w <= UZEOS_SCREEN_W) wins[i].x = p.wx[i];
        if (p.wy[i] >= 0 && p.wy[i] + (int16_t)wins[i].h <= UZEOS_TASKBAR_Y) wins[i].y = (uint8_t)p.wy[i];
        wins[i].flags = (uint8_t)(p.wflags[i] & (WIN_OPEN | WIN_MIN));
    }
    return 1u;
}

static void save_all_to_flash(void) {
    (void)prefs_save_flash();
    (void)docs_save_flash();
    (void)canvas_flash_io(1u, FLASH_OFF_WALL, IMG_SPI_ADDR);
}

static void fmt_i32(char *dst, int32_t v) {
    char tmp[12];
    uint8_t n = 0;
    if (v < 0) { *dst++ = '-'; v = -v; }
    if (v == 0) { *dst++ = '0'; *dst = 0; return; }
    while (v > 0 && n < 11) { tmp[n++] = (char)('0' + (v % 10)); v /= 10; }
    while (n--) *dst++ = tmp[n];
    *dst = 0;
}

static void fmt_hex8(char *dst, uint8_t v) __attribute__((noinline));
static void fmt_hex8(char *dst, uint8_t v) {
    static const char hx[16] PROGMEM = "0123456789ABCDEF";
    dst[0] = (char)pgm_read_byte(&hx[v >> 4]);
    dst[1] = (char)pgm_read_byte(&hx[v & 15u]);
    dst[2] = 0;
}

static uint8_t top_visible_win(void) __attribute__((noinline));
static uint8_t top_visible_win(void) {
    for (int8_t i = (int8_t)(NUM_WINS - 1); i >= 0; i--) {
        uint8_t id = zorder[i];
        if ((wins[id].flags & WIN_OPEN) && !(wins[id].flags & WIN_MIN)) return id;
    }
    return 0xFFu;
}

static void mark_win_dirty(uint8_t id) __attribute__((noinline));
static void mark_win_dirty(uint8_t id) {
    mark_dirty_rect(wins[id].x, wins[id].y,
                    (uint16_t)(wins[id].w + 2u), (uint8_t)(wins[id].h + 2u));
}
static void mark_win_if_vis(uint8_t id) __attribute__((noinline));
static void mark_win_if_vis(uint8_t id) {
    if ((wins[id].flags & (WIN_OPEN | WIN_MIN)) == WIN_OPEN) mark_win_dirty(id);
}

static void mark_win_sub(uint8_t id, uint8_t dx, uint8_t dy, uint8_t dw, uint8_t dh) __attribute__((noinline));
static void mark_win_sub(uint8_t id, uint8_t dx, uint8_t dy, uint8_t dw, uint8_t dh) {
    const WmWindow *w = &wins[id];
    mark_dirty_rect((int16_t)(w->x + dx), (uint8_t)(w->y + dy), dw ? dw : (uint16_t)(w->w - dx * 2u), dh ? dh : (uint8_t)(w->h - dy - 6u));
}
#define mark_files_list_dirty()   mark_win_sub(APP_FILES, 5, 28, 0, 76)
#define mark_cmd_prompt_dirty()   mark_win_sub(APP_CMD,   5, 92, 0, 12)
#define mark_cmd_body_dirty()     mark_win_sub(APP_CMD,   5, 17, 0, 88)
#define mark_music_lcd_dirty()    mark_win_sub(APP_MUSIC, 7, 19, 0, 24)
#define mark_music_vu_dirty()     mark_win_sub(APP_MUSIC, 9, 44, 0, 15)
static void mark_start_menu_dirty(void) __attribute__((noinline));
static void mark_start_menu_dirty(void) {
    if (start_sub >= 0 || start_sub_shown) {
        mark_dirty_rect(START_X, 16u, (uint16_t)(START_W + SUB_W + 4), (uint8_t)(UZEOS_SCREEN_H - 16u));
        start_sub_shown = (uint8_t)(start_sub >= 0);
    } else {
        mark_dirty_rect(START_X, START_Y, (uint16_t)(START_W + 2), (uint8_t)(UZEOS_SCREEN_H - START_Y));
    }
}
static void mark_clock_dirty(void) __attribute__((noinline));
static void mark_clock_dirty(void) { mark_dirty_rect(244, UZEOS_TASKBAR_Y, 44u, UZEOS_TASKBAR_H); }
static void mark_ctx_dirty(void) __attribute__((noinline));
static void mark_ctx_dirty(void) { mark_dirty_rect(ctx_x, ctx_y, (uint16_t)(CTX_W + 2), (uint8_t)(CTX_H + 2)); }
static void close_ctx_menu(void) __attribute__((noinline));
static void close_ctx_menu(void) {
    if (!ctx_open) return;
    ctx_open = 0u; ctx_hover = -1;
    mark_ctx_dirty();
}
static void open_ctx_menu(uint8_t kind, int16_t x, uint8_t y) __attribute__((noinline));
static void open_ctx_menu(uint8_t kind, int16_t x, uint8_t y) {
    close_ctx_menu();
    if (x > UZEOS_SCREEN_W - CTX_W - 2) x = UZEOS_SCREEN_W - CTX_W - 2;
    if (y > UZEOS_TASKBAR_Y - CTX_H - 2u) y = UZEOS_TASKBAR_Y - CTX_H - 2u;
    ctx_x = (x < 0) ? 0 : x; ctx_y = y;
    ctx_open = kind; ctx_hover = -1;
    sfx_play(SFX_CLICK);
    mark_ctx_dirty();
}
static void close_start_menu(void) __attribute__((noinline));
static void close_start_menu(void) {
    if (!start_open) return;
    start_open = 0u; start_sub = -1; start_hover = -1; sub_hover = -1;
    mark_start_menu_dirty();
}
static void open_start_menu(int8_t hov) __attribute__((noinline));
static void open_start_menu(int8_t hov) {
    close_ctx_menu();
    start_open = 1u; start_sub = -1; start_hover = hov; sub_hover = -1;
    sfx_play(SFX_CLICK);
    mark_start_menu_dirty();
}
static void close_or_min_win(uint8_t id, uint8_t close) __attribute__((noinline));
static void close_or_min_win(uint8_t id, uint8_t close) {
    WmWindow *w = &wins[id];
    mark_win_dirty(id);
    if (close) w->flags &= (uint8_t)~(WIN_OPEN | WIN_MIN | WIN_MAX | WIN_SNAP);
    else       w->flags |= WIN_MIN;
    uint8_t nt = top_visible_win();
    if (nt != 0xFFu) mark_dirty_rect(wins[nt].x, wins[nt].y, (int16_t)wins[nt].w, 14);
    mark_dirty_taskbar();
    sfx_play(SFX_CLOSE);
}

static void raise_window(uint8_t id) __attribute__((noinline));
static void raise_window(uint8_t id) {
    uint8_t idx = 0;
    for (uint8_t i = 0; i < NUM_WINS; i++) {
        if (zorder[i] == id) { idx = i; break; }
    }
    for (uint8_t i = idx; i + 1u < NUM_WINS; i++) zorder[i] = zorder[i + 1u];
    zorder[NUM_WINS - 1u] = id;
    mark_win_dirty(id);
    mark_dirty_taskbar();
}

static void launch_unpk_app(PGM_P name_p) __attribute__((noinline));
static void open_or_focus_win(uint8_t id) __attribute__((noinline));
static void open_or_focus_win(uint8_t id) {
    if (id == APP_CTRL || id == APP_MUSIC) {
        launch_unpk_app(id == APP_CTRL ? PSTR("SETTINGS") : PSTR("MUSIC"));
        return;
    }
    if (id >= NUM_WINS) return;
    uint8_t was_vis = (uint8_t)((wins[id].flags & (WIN_OPEN | WIN_MIN)) == WIN_OPEN);
    wins[id].flags |= WIN_OPEN;
    wins[id].flags &= (uint8_t)~WIN_MIN;
    if (id == APP_UAPP && !uapp_loaded) uapp_init_z80_shell();
    raise_window(id);
    if (!was_vis) sfx_play(SFX_OPEN);
}

#include "unos_term80.inc"

static void osk_toggle(void) __attribute__((noinline));
static void osk_toggle(void) {
    osk_open ^= 1u;
    if (term80_active) {
        term80_y1 = osk_open ? 144u : TERM80_Y1;
        term80_mark_all();
    }
    mark_dirty_rect(OSK_X, OSK_Y, OSK_W, OSK_H);
    mark_dirty_taskbar();
}

static void uapp_activate(uint8_t r) __attribute__((noinline));
static void uapp_activate(uint8_t r) {
    if (r == 2u) {
        wins[APP_UAPP].flags &= (uint8_t)~WIN_MAX;
        wins[APP_UAPP].w = 186u; wins[APP_UAPP].h = 128u;
    }
    open_or_focus_win(APP_UAPP);
    if (r == 3u) {
        term80_enter_app(TERM80_Y0, TERM80_Y1, 0xFFu, 0xFFu, 1u);
        (void)uapp_step_vm_gui(0, 0, 0, 0, 0u);
    }
}

static void launch_app_by_name(const char *nm) __attribute__((noinline));
static void launch_unpk_app(PGM_P name_p) __attribute__((noinline));
static void launch_unpk_app(PGM_P name_p) {
    char nm[12];
    strcpy_P(nm, name_p);
    launch_app_by_name(nm);
}

static void cascade_windows(void);
static void cmd_do_fw(uint8_t do_flash);
static void cmd_do_view(const char *arg, uint8_t mode);

/* Windows 95-style cascading Start Menu (submenu tables live in UNAS SPI RAM = 0 B AVR flash!) */
static const char sub_titles_pgm[] PROGMEM =
    "Programs\0Internet\0Games\0System\0Cascade\0Save All\0";

static uint8_t sub_cnt_at(uint8_t cat) __attribute__((noinline));
static uint8_t sub_cnt_at(uint8_t cat) {
    uint8_t c = 0u;
    if (cat < 4u && assets_loaded)
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(ASSET_SPI_ADDR + ASSET_OFF_MCNT + cat), &c, 1u);
    return (c > 16u) ? 16u : c;
}

static uint8_t sub_base_idx(uint8_t cat) __attribute__((noinline));
static uint8_t sub_base_idx(uint8_t cat) {
    uint8_t b = 0u;
    for (uint8_t i = 0u; i < cat && i < 4u; i++) b = (uint8_t)(b + sub_cnt_at(i));
    return b;
}

static uint8_t sub_menu_y(uint8_t cat) __attribute__((noinline));
static uint8_t sub_menu_y(uint8_t cat) {
    uint8_t h = (uint8_t)(sub_cnt_at(cat) * SUB_ITEM_H + 6u);
    uint8_t y = (uint8_t)(START_Y + 4u + cat * 13u);
    if ((uint16_t)y + h > UZEOS_TASKBAR_Y) y = (uint8_t)(UZEOS_TASKBAR_Y - h);
    return (y < 16u) ? 16u : y;
}

static void launch_app_by_name(const char *nm) __attribute__((noinline));
static void launch_app_by_name(const char *nm) {
    if (ci_eq_P(nm, PSTR("files"))) { open_or_focus_win(APP_FILES); return; }
    uint8_t r = uapp_load_embedded(nm);
    if (r >= 2u) { uapp_activate(r); return; }
    /* Also allow launching user-installed .UAP apps directly from U:/ UNOSFS */
    char fn[13]; strncpy(fn, nm, 8u); fn[8] = 0; strcat_P(fn, PSTR(".UAP"));
    if (unfs_read_file_spi(fn, UNFS_DATA_SPI, UNFS_BLK_SZ)) {
        r = uapp_run_from_spi(UNFS_DATA_SPI, fn, NULL);
        if (r >= 2u) { uapp_activate(r); return; }
    }
    open_or_focus_win(APP_UAPP);
}

static void launch_sub_item(uint8_t cat, uint8_t idx) __attribute__((noinline));
static void launch_sub_item(uint8_t cat, uint8_t idx) {
    /* 1..5=native window (APP_*+1), 6=80-col, 7=fw check, else UNPK/U:/ app name */
    char act[10]; act[0] = 0;
    uint8_t fi = (uint8_t)(sub_base_idx(cat) + idx);
    if (assets_loaded && fi < 64u)
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(ASSET_SPI_ADDR + ASSET_OFF_MACTS + (uint16_t)fi * 10u), act, 10u);
    act[9] = 0;
    uint8_t c = (uint8_t)act[0];
    if (!c) return;
    if (c <= 5u) open_or_focus_win((uint8_t)(c - 1u));
    else if (c == 6u) { open_or_focus_win(APP_CMD); term80_enter(); }
    else if (c == 7u) { open_or_focus_win(APP_CMD); cmd_do_fw(0u); mark_cmd_body_dirty(); }
    else launch_app_by_name(act);
}

static void music_toggle_play(void) __attribute__((noinline));
static void music_step_track(uint8_t next) __attribute__((noinline));
static uint16_t uapp_hub_mbox(uint8_t cmd, uint8_t arg1, uint16_t foff, uint8_t *buf, uint16_t *aux, uint8_t *up) __attribute__((noinline));
static uint16_t uapp_hub_mbox(uint8_t cmd, uint8_t arg1, uint16_t foff, uint8_t *buf, uint16_t *aux, uint8_t *up) {
    if (cmd == 16u) {
        if (!arg1 && !foff && fs_drive_unfs) sd_load_root();
        *aux = fs_count;
        if (foff >= fs_count) return 0u;
        FsEntry e; fs_read_entry((uint8_t)foff, &e);
        if (!arg1) { memcpy(buf, &e, 18u); *up = 1u; return 18u; }
        return (e.cluster && sd_file_io(e.cluster, 0u, 0u, 0ul, NULL, UNFS_DATA_SPI, 412u)) ? 412u : 0u;
    }
    if (cmd == 17u) {
        if (foff >= 64u) return 0u;
        uint16_t ea = (uint16_t)(foff << 5);
        if (arg1 == 2u) {
            uint8_t c = (uint8_t)(64u - foff); if (c > 24u) c = 24u;
            for (uint8_t i = 0u; i < c; i++, ea += 32u) {
                buf[i << 1] = eeprom_read_byte((const uint8_t *)ea);
                buf[(i << 1) | 1u] = eeprom_read_byte((const uint8_t *)(ea + 1u));
            }
            *up = 1u; return (uint16_t)(c << 1);
        }
        if (arg1 && foff < 2u) return 0u;
        for (uint8_t i = 0u; i < 32u; i++, ea++) {
            if (arg1) eeprom_update_byte((uint8_t *)ea, buf[i]);
            else buf[i] = eeprom_read_byte((const uint8_t *)ea);
        }
        if (!arg1) *up = 1u;
        return 32u;
    }
    static uint8_t * const pv[8] PROGMEM = {
        &cur_theme, &cur_wallpaper, &uze_return_en, &uze_skip_warn,
        &uze_hide_pres, &sfx_en, &saver_opt, (uint8_t *)&clk_tz_hr
    };
    if (!arg1) {
        for (uint8_t i = 0u; i < 8u; i++) buf[i] = *(uint8_t *)pgm_read_word(&pv[i]);
        buf[8] = coproc_flash_ok; buf[9] = net_online_cnt;
        buf[10] = locale_flags; buf[11] = (uint8_t)wx_temp;
        buf[12] = mail_unread; buf[13] = (uint8_t)(music_playing | (radio_mode << 1));
        memcpy(buf + 14u, &clk_utc, 4u);
        buf[18] = ra_active; buf[19] = saver_auto;
        buf[20] = music_track; buf[21] = music_vol; buf[22] = radio_half_rate;
        buf[23] = (uint8_t)(radio_connected | (radio_started << 1));
        memcpy(buf + 24u, music_vu, 3u);
        memcpy(buf + 27u, radio_label, 18u);
        *up = 1u; return 45u;
    }
    uint8_t k = (uint8_t)foff, v = buf[0];
    if (k < 8u) {
        *(uint8_t *)pgm_read_word(&pv[k]) = v;
        if (k == 0u) { apply_theme(v); uze_bl6_sync |= 1u; }
        else if (k == 1u) mark_dirty_all();
        else if (k == 4u) uze_bl6_sync |= 2u;
        else if (k == 7u) { (void)fw_clock_sync(clk_tz_hr == 127 ? 0u : COPROC_CLK_FLAG_SET_TZ); mark_clock_dirty(); }
        return 1u;
    }
    switch (k) {
    case 8u:  save_all_to_flash(); break;
    case 9u:  unos_reboot_to_bl6(uze_return_en, NULL, 0u); break;
    case 10u: open_or_focus_win(APP_CMD); cmd_do_fw(0u); mark_cmd_body_dirty(); break;
    case 11u: net_unread = 0u; mark_dirty_taskbar(); break;
    case 12u: locale_flags = (uint8_t)(v & 0x0Fu); ps2_layout = (uint8_t)(v & 1u); mark_dirty_taskbar(); break;
    case 13u: wx_temp = (int8_t)v; mark_dirty_taskbar(); break;
    case 14u: capture_screenshot(); break;
    case 15u: sfx_play(SFX_OPEN); break;
    case 16u: radio_mode = 1u; if ((v != 0u) != music_playing) music_toggle_play(); break;
    case 17u: mail_unread = v; if (!v) net_unread = 0u; mark_dirty_taskbar(); break;
    case 18u: ra_set_mode(v); mark_dirty_taskbar(); break;
    case 19u: saver_auto = 1u; UosCursorHide(); mark_dirty_all(); break;
    case 20u:
        if (!v) music_toggle_play();
        else if (v <= 2u) music_step_track((uint8_t)(v - 1u));
        else if (v <= 4u) {
            uint8_t nv = (uint8_t)(music_vol + (v == 4u ? 1u : (uint8_t)-1));
            if (nv >= 1u && nv <= 3u) music_vol = nv;
            if (radio_mode && music_playing) coproc_apu_radio_sync(1u, 0u);
        } else if (v <= 6u) {
            radio_mode = (uint8_t)(v - 5u); uos_coproc_radio_mode = radio_mode;
            if (!radio_mode) radio_close_stream();
            else { radio_ring_reset(); if (music_playing) radio_open_stream(); }
        } else {
            radio_half_rate ^= 1u; uos_coproc_radio_half = radio_half_rate;
            if (radio_mode && radio_stream_ok == 2u) { radio_ring_reset(); radio_send_preset(); }
        }
        break;
    }
    return 1u;
}

/* mode: 0=toggle maximize, 1=snap left half, 2=snap right half, 3=force maximize */
static void set_win_snap(uint8_t id, uint8_t mode) __attribute__((noinline));
static void set_win_snap(uint8_t id, uint8_t mode) {
    if (!mode && id == APP_CMD) {
        if (term80_active == 1u) term80_exit(); else term80_enter();
        return;
    }
    WmWindow *w = &wins[id];
    mark_win_dirty(id);
    if (!mode && (w->flags & (WIN_MAX | WIN_SNAP))) {
        w->x = w->rx; w->y = w->ry; w->w = w->rw; w->h = w->rh;
        w->flags &= (uint8_t)~(WIN_MAX | WIN_SNAP);
    } else {
        if (!(w->flags & (WIN_MAX | WIN_SNAP))) {
            w->rx = w->x; w->ry = w->y; w->rw = w->w; w->rh = w->h;
        }
        uint8_t half = (uint8_t)(mode == 1u || mode == 2u);
        w->x = (mode == 2u) ? 144 : 0; w->y = 0;
        w->w = half ? 144u : UZEOS_SCREEN_W; w->h = UZEOS_TASKBAR_Y;
        w->flags = (uint8_t)((w->flags & (uint8_t)~(WIN_MAX | WIN_SNAP)) | (half ? WIN_SNAP : WIN_MAX));
    }
    sfx_play(SFX_OPEN);
    mark_win_dirty(id);
}
#define toggle_max_win(id) set_win_snap((id), 0u)

static void cascade_windows(void) __attribute__((noinline));
static void cascade_windows(void) {
    int16_t cx = 42; uint8_t cy = 6u;
    for (uint8_t i = 0; i < NUM_WINS; i++) {
        WmWindow *w = &wins[i];
        if (!(w->flags & WIN_OPEN)) continue;
        w->flags &= (uint8_t)~(WIN_MIN | WIN_MAX | WIN_SNAP);
        w->x = cx; w->y = cy; w->w = w->rw; w->h = w->rh;
        cx = (int16_t)(cx + 12); cy = (uint8_t)(cy + 10u);
        if (cx > 110) cx = 46;
        if (cy > 56u) cy = 10u;
    }
    start_open = 0;
    mark_dirty_all();
}

/* =========================================================================
 * Bootloader 5/6 Native .UZE Launcher (+ AT+UNRETURN="UNOS.UZE")
 * ========================================================================= */
#define DLG_X   44
#define DLG_Y   44
#define DLG_W  200
#define DLG_H  104

static uint8_t dlg_open = 0u;
static uint8_t dlg_fs_idx = 0u;
static uint8_t dlg_dont_remind = 0u;
static uint8_t dlg_err = 0u;

static void mark_dlg_dirty(void) { mark_dirty_rect(DLG_X, DLG_Y, DLG_W + 2, DLG_H + 2); }

static uint8_t has_ext_P(const char *name, PGM_P ext_p) __attribute__((noinline));

static uint8_t is_uze_ent(const FsEntry *e) __attribute__((noinline));
static uint8_t is_uze_ent(const FsEntry *e) {
    return (uint8_t)(e->type == FS_TYPE_UZE || has_ext_P(e->name, PSTR(".UZE")));
}

static void spi_rb(uint16_t addr, uint8_t n) __attribute__((noinline));
static void spi_rb(uint16_t addr, uint8_t n) {
    UosSpiWrite(1u, addr, row_buf, n);
}

static uint8_t unos_sys_ctl(uint8_t op, uint8_t flags, const void *data, uint8_t len) __attribute__((noinline));
static uint8_t unos_sys_ctl(uint8_t op, uint8_t flags, const void *data, uint8_t len) {
    uint8_t pkt[28];
    pkt[0] = op;
    pkt[1] = flags;
    if (len > 26u) len = 26u;
    if (len && data) memcpy(pkt + 2, data, len);
    coproc_tx_frame(COPROC_CMD_SYS_CTL, pkt, (uint16_t)(2u + len));
    if (!coproc_recv_reply(COPROC_RSP_SYS_CTL, 400u)) return 0u;
    const uint8_t *rp = ucp_avr_rx_payload(&ucp_rx);
    return (uint8_t)(ucp_rx.hdr.length >= 2u && rp[0] == op && rp[1] == COPROC_SYS_ST_OK);
}

/* Sync changed BL6 prefs/boot/return over binary COPROC_CMD_SYS_CTL, then exit
 * COPROC back to 9600 baud before resetting into Bootloader 6.
 * ret_mode: 0=clear, 1=1x RAM-only (0 flash writes), 2=sticky shell. */
static uint8_t unos_bl6_at_handoff(uint8_t ret_mode, const char *boot_target) __attribute__((noinline));
static uint8_t unos_bl6_at_handoff(uint8_t ret_mode, const char *boot_target) {
    if (uze_bl6_sync & 1u) {
        uint8_t rgb[3];
        rgb[0] = custom_ws[1]; rgb[1] = custom_ws[0]; rgb[2] = custom_ws[3];
        (void)unos_sys_ctl(COPROC_SYS_BL6_SET_THEME, 0u, rgb, 3u);
    }
    if (uze_bl6_sync & 2u) {
        (void)unos_sys_ctl(COPROC_SYS_BL6_SET_PRESENCE, (uint8_t)(1u - uze_hide_pres), NULL, 0u);
    }
    uze_bl6_sync = 0u;
    if (boot_target) {
        (void)unos_sys_ctl(COPROC_SYS_BL6_SET_BOOT, 0u, boot_target, (uint8_t)strlen(boot_target));
    }
    uint8_t ok;
    if (ret_mode) {
        static const char k_unos_uze[] PROGMEM = "UNOS.UZE";
        char nm[8];
        memcpy_P(nm, k_unos_uze, 8u);
        ok = unos_sys_ctl(COPROC_SYS_BL6_SET_RETURN, (uint8_t)(ret_mode == 2u ? 1u : 0u), nm, 8u);
    } else {
        ok = unos_sys_ctl(COPROC_SYS_BL6_SET_RETURN, 0u, NULL, 0u);
    }
    (void)coproc_send_and_ack(COPROC_CMD_EXIT, NULL, 0);
    uart_set_9600();
    spin_wait(200u);
    uart_flush_rx();
    return ok;
}

static void spi_fill1(uint16_t addr, uint8_t v, uint8_t n) __attribute__((noinline));
static void spi_fill1(uint16_t addr, uint8_t v, uint8_t n) {
    memset(row_buf, v, n);
    spi_rb(addr, n);
}

static void bl6_bar_str(uint8_t row, const char *s, uint8_t is_pgm) __attribute__((noinline));
static void bl6_bar_str(uint8_t row, const char *s, uint8_t is_pgm) {
    uint8_t len = 0u;
    while (len < 38u) {
        uint8_t c = is_pgm ? pgm_read_byte(s + len) : (uint8_t)s[len];
        if (!c) break;
        row_buf[len++] = (uint8_t)(c - 32u);
    }
    spi_rb((uint16_t)(0xF800u + (uint16_t)row * 38u + ((38u - len) >> 1)), len);
}

/* Publish UNOS-themed Bootloader 6 loading bar into SPI RAM Bank 1 ('B','S' @ 0x1F400..0x1FF04).
 * Reuses UNOS's UNAS 5x7 font in SPI RAM (0 extra PROGMEM font bytes!). */
static void unos_publish_bl6_bar(const char *target) __attribute__((noinline));
static void unos_publish_bl6_bar(const char *target) {
    memset(row_buf, 0, 64u);
    for (uint16_t a = 0xF400u; a < 0xFE00u; a += 64u) spi_rb(a, 64u);
    if (assets_loaded) {
        uint16_t sa = (uint16_t)(ASSET_SPI_ADDR + ASSET_OFF_FONT);
        for (uint8_t g = 0u; g < 95u; g++, sa += 5u) {
            UosSpiRead(1u, sa, row_buf + 1, 5u);
            uint16_t da = (uint16_t)(0xF400u + g);
            for (uint8_t r = 1u; r < 128u; r <<= 1, da += 128u) {
                uint8_t b = 0u, *p = row_buf + 1;
                for (uint8_t m = 0x80u; m != 0x04u; m >>= 1) if (*p++ & r) b |= m;
                row_buf[0] = b;
                spi_rb(da, 1u);
            }
        }
    }
    static const uint8_t bar_gl[8] PROGMEM = { 0xFCu, 0xFCu, 0xFCu, 0xFCu, 0xA8u, 0xFCu, 0x00u, 0xE0u };
    for (uint8_t r = 1u; r <= 6u; r++) {
        memcpy_P(row_buf, bar_gl + ((r == 1u || r == 6u) ? 0u : 4u), 4u);
        spi_rb((uint16_t)(0xF400u + (uint16_t)r * 128u + 111u), 4u);
    }
    memset(row_buf, 0, 40u);
    row_buf[0] = custom_ws[1]; row_buf[1] = custom_tb[1]; row_buf[2] = custom_ws[3];
    row_buf[16] = custom_ws[0]; row_buf[17] = custom_tb[2]; row_buf[18] = custom_ws[0];
    row_buf[32] = 200u; row_buf[33] = 1u; row_buf[34] = 200u; row_buf[39] = 200u;
    spi_rb(0xFC50u, 40u);
    spi_fill1((uint16_t)(0xFB90u + 16u), 0x11u, 8u);
    spi_fill1((uint16_t)(0xFB90u + 104u), 0x20u, 8u);
    bl6_bar_str(2u, PSTR("UNOS -> BL6"), 1u);
    bl6_bar_str(10u, target, 0u);
    bl6_bar_str(16u, uze_return_en ? PSTR("RESET -> UNOS") : PSTR("BL6"), 1u);
    static const uint8_t hdr5[5] PROGMEM = { 'B', 'S', 13u, 3u, 32u };
    memcpy_P(row_buf, hdr5, 5u);
    spi_rb(0xFF00u, 5u);
}

static void unos_reboot_to_bl6(uint8_t ret_mode, const char *boot_target, uint8_t ee16_val) __attribute__((noinline));
static void unos_reboot_to_bl6(uint8_t ret_mode, const char *boot_target, uint8_t ee16_val) {
    (void)unos_bl6_at_handoff(ret_mode, boot_target);
    eeprom_update_byte((uint8_t *)0x16u, ee16_val);
    SetRenderingParameters(FIRST_RENDER_LINE, 0);
    cli();
    TIMSK0 = 0u; TIMSK1 = 0u; TIMSK2 = 0u;
    UCSR0B = 0u;
    SPCR = 0u;
    __asm__ volatile("jmp 0xF000");
    for (;;) {}
}

static void launch_uze_entry(uint8_t idx) {
    if (idx >= fs_count) return;
    FsEntry ent;
    fs_read_entry(idx, &ent);
    if (ent.target & 0x80u) {
        /* .UZE stored inside U:/ (UNOSFS container): hand off via RAM-only AT+UNBOOT */
        char *tgt = (char *)row_buf;
        strcpy_P(tgt, PSTR("@U:/"));
        strncat(tgt, ent.name, 12u);
        uos_coproc_uze_status = 1u;
        unos_reboot_to_bl6(uze_return_en, tgt, uze_return_en ? 2u : 0u);
        return;
    }
    uint32_t clus = ent.cluster;
    if (clus != 0ul && MBFS_HasLoader()) {
        uos_coproc_uze_status = 1u;
        uint8_t ok = unos_bl6_at_handoff(uze_return_en, NULL);
        if (uze_return_en && ok) eeprom_update_byte((uint8_t *)0x16u, 2u);
        SetRenderingParameters(FIRST_RENDER_LINE, 0);
        cli();
        unos_publish_bl6_bar(ent.name);
        UCSR0B = 0;
        DDRA |= _BV(PA4); PORTA |= _BV(PA4);
        mb_sdc_t sd;
        if (sd_mount_bl5(&sd) == 0u) {
            MBFS_Select_Cluster(&sd, clus);
            MBBootld_Request(&sd);
        }
        MBSD_Release();
        sei();
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    }
    uos_coproc_uze_status = 2u;
    dlg_err = 1u;
    if (!dlg_open) { dlg_open = 1u; dlg_fs_idx = idx; dlg_dont_remind = uze_skip_warn; }
    uos_coproc_dlg_open = 1u;
    mark_dlg_dirty();
}

static void request_launch_uze(uint8_t idx) {
    if (idx >= fs_count) return;
    FsEntry ent;
    fs_read_entry(idx, &ent);
    if (!is_uze_ent(&ent)) return;
    uos_coproc_uze_status = 0u;
    dlg_err = 0u;
    if (uze_skip_warn) { launch_uze_entry(idx); return; }
    start_open = 0;
    dlg_open = 1u; dlg_fs_idx = idx; dlg_dont_remind = 0u;
    uos_coproc_dlg_open = 1u;
    mark_dlg_dirty();
}

static void close_uze_dialog(void) {
    if (!dlg_open) return;
    dlg_open = 0u; dlg_err = 0u; uos_coproc_dlg_open = 0u;
    mark_dlg_dirty();
}

static void confirm_uze_dialog(void) {
    uint8_t idx = dlg_fs_idx;
    if (dlg_dont_remind) { uze_skip_warn = 1u; uos_coproc_uze_skip = 1u; prefs_save_flash(); }
    dlg_open = 0u; dlg_err = 0u; uos_coproc_dlg_open = 0u;
    mark_dlg_dirty();
    launch_uze_entry(idx);
}

static void draw_uze_dialog(void) {
    if (!dlg_open || DLG_X >= cur_dx1 || DLG_Y >= cur_dy1 ||
        DLG_X + DLG_W + 2 <= cur_dx0 || DLG_Y + DLG_H + 2 <= cur_dy0 ||
        !cp_clip_intersect(0, 0, UZEOS_SCREEN_W, UZEOS_TASKBAR_Y)) return;
    dw_x = DLG_X; dw_y = DLG_Y;
    cp_panel(DLG_X, DLG_Y, DLG_W, DLG_H, 2, 1);
    dw_rect(2, 2, DLG_W - 4, 11, 3);
    dw_text_P(6, 4, PSTR("Launch .UZE"), 1);
    dw_btn_P(DLG_W - 11, 3, 9, 9, PSTR("X"), 0);
    dw_bevel(3, 15, DLG_W - 6, DLG_H - 18, 1, 0);
    if (!cp_clip_intersect(DLG_X + 4, DLG_Y + 16, DLG_W - 8, DLG_H - 20)) return;
    dw_bevel(10, 21, 20, 20, 2, 1);
    cp_icon16(DLG_X + 12, DLG_Y + 23, ICON_UZE, 0);
    if (dlg_fs_idx < fs_count) {
        FsEntry ent; fs_read_entry(dlg_fs_idx, &ent);
        dw_text(36, 22, ent.name, 3);
    }
    dw_text_P(36, 33, PSTR("Rewrites AVR flash"), 0);
    dw_text_P(36, 44, dlg_err ? PSTR("No SD/BL5!") :
              (uze_return_en ? PSTR("BL6->UNOS") : PSTR("and reboots.")), dlg_err ? 3u : 0u);
    dw_rect(10, 60, 11, 11, 0);
    dw_rect(11, 61, 9, 9, 1);
    if (dlg_dont_remind) dw_text_P(13, 62, PSTR("X"), 3);
    dw_text_P(26, 62, PSTR("Skip warning"), 0);
    dw_btn_bar(78, 16, btns_dlg_pgm, 2u, 1u);
}

static char edit_unfs_name[13]; /* non-empty when editing a U:/ UNOSFS file */

static uint8_t has_ext_P(const char *name, PGM_P ext_p) __attribute__((noinline));
static uint8_t has_ext_P(const char *name, PGM_P ext_p) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return ci_cmp_P(dot, ext_p, 0u);
}

static void launch_unpk_with_file(PGM_P app_p, const char *fname) __attribute__((noinline));
static void launch_unpk_with_file(PGM_P app_p, const char *fname) {
    char nm[12]; strcpy_P(nm, app_p);
    uint8_t r = uapp_load_embedded(nm);
    if (r >= 2u) {
        char fn[14]; memset(fn, 0, sizeof(fn)); strncpy(fn, fname, 12u);
        uapp_vm_write_in16(fn, 14u);
        uapp_activate(r);
    }
}

static void edit_open_entry(const FsEntry *e) __attribute__((noinline));
static void edit_open_entry(const FsEntry *e) {
    if (!e) {
        strcpy_P(edit_unfs_name, PSTR("NEW.TXT"));
        doc_load_slot(2u, edit_unfs_name);
    } else if (e->target & 0x80u) {
        uint16_t n = unfs_read_file_spi(e->name, doc_slot_addr(2u), EDIT_BUF_MAX);
        uint8_t z = 0u;
        UosSpiWrite(DOC_SPI_BANK, (uint16_t)(doc_slot_addr(2u) + n), &z, 1u);
        strncpy(edit_unfs_name, e->name, 12u); edit_unfs_name[12] = 0;
        doc_load_slot(2u, e->name);
    } else {
        edit_unfs_name[0] = 0;
        if (e->cluster != 0ul) sd_load_txt_file(e->cluster, e->name);
        else doc_load_slot(e->target, e->name);
    }
    launch_unpk_app(PSTR("EDIT"));
}

static void open_fs_entry(uint8_t idx) {
    if (idx >= fs_count) return;
    FsEntry e;
    fs_read_entry(idx, &e);
    uint8_t is_unfs = (uint8_t)((e.target & 0x80u) != 0u);
    if (!is_unfs && e.type == FS_TYPE_DIR) {
        if (e.name[0] == '.' && e.name[1] == '.') sd_load_root();
        else { char np[18]; strcpy_P(np, PSTR("SD:/")); strncat(np, e.name, 12); sd_load_dir(e.cluster, np); }
        mark_win_dirty(APP_FILES);
    } else if (is_uze_ent(&e)) {
        request_launch_uze(idx);
    } else if (e.type == FS_TYPE_UAPP || (is_unfs && has_ext_P(e.name, PSTR(".UAP")))) {
        uint8_t r = 0u;
        if (is_unfs) {
            if (unfs_read_file_spi(e.name, UNFS_DATA_SPI, UNFS_BLK_SZ)) {
                int32_t res = 0;
                r = uapp_run_from_spi(UNFS_DATA_SPI, e.name, &res);
                if (r == 1u) { char msg[18]; strcpy_P(msg, PSTR("Res=")); fmt_i32(msg + 4, res); z80_push_line(msg); }
            }
        } else {
            r = (e.cluster != 0ul) ? uapp_load_sd_file(e.cluster, e.name) : uapp_load_embedded(e.name);
            if (!r) uapp_init_z80_shell();
        }
        uapp_activate(r);
    } else if (e.type == FS_TYPE_BMP || has_ext_P(e.name, PSTR(".BMP"))) {
        launch_unpk_app(PSTR("IMG"));
    } else if (is_unfs && (has_ext_P(e.name, PSTR(".BIN")) || has_ext_P(e.name, PSTR(".HEX")))) {
        open_or_focus_win(APP_CMD); cmd_do_view(e.name, 1u); mark_cmd_body_dirty();
    } else {
        static const char assoc_pgm[] PROGMEM = ".CSV\0SHEET\0.SHT\0SHEET\0.SAV\0SAVES\0.IMG\0PAINT\0";
        PGM_P ap = assoc_pgm;
        for (uint8_t ai = 0u; ai < 4u; ai++) {
            PGM_P app = ap + strlen_P(ap) + 1u;
            if (has_ext_P(e.name, ap)) {
                if (is_unfs) launch_unpk_with_file(app, e.name); else launch_unpk_app(app);
                return;
            }
            ap = app + strlen_P(app) + 1u;
        }
        if (is_unfs || e.type == FS_TYPE_TXT) edit_open_entry(&e);
        else open_or_focus_win(e.target);
    }
}

static void edit_save_active(void) __attribute__((noinline));
static void edit_save_active(void) {
    if (edit_unfs_name[0] && edit_doc_slot == 2u) {
        (void)unfs_write_file_spi(edit_unfs_name, FS_TYPE_TXT, doc_slot_addr(2u), edit_len);
        if (fs_drive_unfs) { unfs_list_to_files(); mark_win_dirty(APP_FILES); }
    } else {
        (void)docs_save_flash();
    }
}

/* =========================================================================
 * Case-insensitive string helpers & Command Prompt / Z80 Shell
 * ========================================================================= */
static uint8_t ci_cmp_P(const char *s, PGM_P p, uint8_t pfx) {
    for (;;) {
        char b = (char)pgm_read_byte(p++);
        if (pfx && b == 0) return 1u;
        char a = *s++;
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (a != b) return 0u;
        if (a == 0) return 1u;
    }
}
static uint8_t ci_eq_ram(const char *a, const char *b) {
    for (;;) {
        char ca = *a++, cb = *b++;
        if (ca >= 'A' && ca <= 'Z') ca = (char)(ca + 32);
        if (cb >= 'A' && cb <= 'Z') cb = (char)(cb + 32);
        if (ca != cb) return 0u;
        if (ca == 0) return 1u;
    }
}

static uint16_t parse_u16(const char **pp) {
    const char *p = *pp;
    while (*p == ' ') p++;
    uint16_t v = 0u;
    while (*p >= '0' && *p <= '9') { v = (uint16_t)(v * 10u + (uint16_t)(*p - '0')); p++; }
    *pp = p;
    return v;
}

static void z80_execute_cmd(const char *line) __attribute__((noinline));
static void z80_execute_cmd(const char *line) {
    while (*line == ' ') line++;
    if (!*line) return;
    if (ci_eq_P(line, PSTR("cls"))) { uapp_line_cnt = 0u; uapp_scroll = 0u; }
    else {
        uint8_t r = uapp_load_embedded(line);
        if (r >= 2u) { uapp_activate(r); return; }
        z80_push_line_P(PSTR("Try: apps"));
    }
    mark_win_dirty(APP_UAPP);
}

static void parse_two_args(const char *p, char *s1, char *s2, PGM_P def2) __attribute__((noinline));
static void parse_two_args(const char *p, char *s1, char *s2, PGM_P def2) {
    uint8_t i = 0, j = 0;
    while (*p == ' ') p++;
    while (*p && *p != ' ' && i < 12u) s1[i++] = *p++; s1[i] = 0;
    while (*p == ' ') p++;
    while (*p && *p != ' ' && j < 12u) s2[j++] = *p++; s2[j] = 0;
    if (!j && def2) strcpy_P(s2, def2);
}

static void cmd_kv_P(PGM_P pfx, int32_t v, PGM_P sfx) __attribute__((noinline));
static void cmd_kv_P(PGM_P pfx, int32_t v, PGM_P sfx) {
    char msg[32], n[12];
    strcpy_P(msg, pfx); fmt_i32(n, v); strcat(msg, n);
    if (sfx) strcat_P(msg, sfx);
    cmd_push_line(msg);
}

static void cmd_echo_line(const char *line) __attribute__((noinline));
static void cmd_echo_line(const char *line) {
    char echo[CMD_LINE_STRIDE];
    strcpy_P(echo, PSTR("> "));
    strncat(echo, line, CMD_LINE_STRIDE - 3u);
    cmd_push_line(echo);
}

static const char s_ok_P[]   PROGMEM = "OK.";
static const char s_err_P[]  PROGMEM = "Err";
static const char s_nf_P[]   PROGMEM = "Not found.";
static const char s_stop_P[] PROGMEM = "Stopped.";

static void unfs_refresh_if_open(void) __attribute__((noinline));
static void unfs_refresh_if_open(void) {
    if (fs_drive_unfs == 1u) { unfs_list_to_files(); mark_win_dirty(APP_FILES); }
}

static void cmd_do_vcc(const char *args) __attribute__((noinline));
static void cmd_do_vcc(const char *args) {
    char s1[13], s2[13];
    parse_two_args(args, s1, s2, PSTR("OUT.UAP"));
    uint16_t slen = unfs_read_file_spi(s1, UNFS_DATA_SPI, 1024u);
    if (slen) { cmd_push_line_P(PSTR("VCC...")); net_vcc_compile(s2, slen); }
    else cmd_push_line_P(s_nf_P);
}

static uint8_t cmd_do_run(const char *arg) __attribute__((noinline));
static uint8_t cmd_do_run(const char *arg) {
    if (unfs_read_file_spi(arg, UNFS_DATA_SPI, UNFS_BLK_SZ)) {
        int32_t res = 0;
        uint8_t r = uapp_run_from_spi(UNFS_DATA_SPI, arg, &res);
        if (r >= 2u) { uapp_activate(r); return 1u; }
        if (r == 1u) { cmd_kv_P(PSTR("Res="), res, NULL); return 1u; }
    }
    for (uint8_t i = 0; i < fs_count; i++) {
        FsEntry e; fs_read_entry(i, &e);
        if (ci_eq_ram(arg, e.name)) { open_fs_entry(i); return 1u; }
    }
    uint8_t er = uapp_load_embedded(arg);
    if (er >= 2u) { uapp_activate(er); return 1u; }
    if (er == 1u) { cmd_kv_P(PSTR("Res="), uos_coproc_z80_res, NULL); return 1u; }
    return 0u;
}

static void cmd_do_view(const char *arg, uint8_t mode) __attribute__((noinline));
static void cmd_do_view(const char *arg, uint8_t mode) {
    if (!*arg) { cmd_push_line_P(s_nf_P); return; }
    if (uapp_load_embedded("HEXVIEW") >= 2u) {
        char fn[14]; memset(fn, 0, sizeof(fn)); strncpy(fn, arg, 12u);
        uapp_vm_write_in16(fn, 14u);
        uapp_gui_mx = mode; uapp_gui_mbtn = 0u;
        (void)uapp_step_vm_gui(0, 0, 0, 0, 0u);
        uapp_mode = UAPP_MODE_Z80_SHELL;
    } else {
        cmd_push_line_P(s_nf_P);
    }
}

static void cmd_do_write(const char *args) __attribute__((noinline));
static void cmd_do_write(const char *args) {
    char fn[13]; uint8_t i = 0u;
    while (*args == ' ') args++;
    while (*args && *args != ' ' && i < 12u) fn[i++] = *args++;
    fn[i] = 0;
    while (*args == ' ') args++;
    uint16_t len = (uint16_t)strlen(args);
    UosSpiWrite(DOC_SPI_BANK, UNFS_DATA_SPI, args, len);
    if (fn[0] && unfs_write_file_spi(fn, FS_TYPE_TXT, UNFS_DATA_SPI, len)) {
        cmd_kv_P(PSTR("Wrote "), len, PSTR("B"));
        unfs_refresh_if_open();
    } else cmd_push_line_P(s_err_P);
}

static void cmd_do_cpmv(const char *args, uint8_t is_mv) __attribute__((noinline));
static void cmd_do_cpmv(const char *args, uint8_t is_mv) {
    char s1[13], s2[13];
    parse_two_args(args, s1, s2, NULL);
    UnfsEntry e;
    if (s1[0] && s2[0] && unfs_find(s1, &e) >= 0 &&
        unfs_write_file_spi(s2, e.type, UNFS_DATA_SPI, unfs_read_file_spi(s1, UNFS_DATA_SPI, UNFS_BLK_SZ))) {
        if (is_mv) (void)unfs_delete(s1);
        cmd_push_line_P(s_ok_P);
        unfs_refresh_if_open();
    } else cmd_push_line_P(s_err_P);
}


/* Table-driven CLI word lookup: returns 0-based index in NUL-separated PROGMEM list, or -1.
 * Sets *arg_out to the first char after the command word (skipping spaces). */
static int8_t ci_lookup_cmd_P(const char *line, PGM_P list, const char **arg_out) __attribute__((noinline));
static int8_t ci_lookup_cmd_P(const char *line, PGM_P list, const char **arg_out) {
    int8_t idx = 0;
    while (pgm_read_byte(list)) {
        const char *s = line;
        PGM_P p = list;
        for (;;) {
            char b = (char)pgm_read_byte(p++);
            if (!b) {
                if (*s == 0 || *s == ' ') {
                    while (*s == ' ') s++;
                    if (arg_out) *arg_out = s;
                    return idx;
                }
                break;
            }
            char a = *s++;
            if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
            if (a != b) break;
        }
        while (pgm_read_byte(list++)) {}
        idx++;
    }
    return -1;
}

static uint8_t umx_connect_target(const char *arg) __attribute__((noinline));
static uint8_t umx_connect_target(const char *arg) {
    coproc_umx_start_t st;
    memset(&st, 0, sizeof(st));
    st.session_id = 1ul;
    st.port = 19991u;
    for (uint8_t i = 0; i < 32u; i++) st.key[i] = i;
    if (arg && *arg) {
        const char *p = arg;
        for (uint8_t i = 0; i < 4u; i++) {
            st.ip[i] = (uint8_t)parse_u16(&p);
            if (i < 3u && *p++ != '.') return 0u;
        }
        if (*p == ':') { p++; uint16_t pt = parse_u16(&p); if (pt) st.port = pt; }
    }
    radio_connected = radio_stream_ok = chat_stream_ok = web_stream_ok = tnet_stream_ok = web_loading = 0u;
    coproc_rsp_umx_io_t ursp;
    umx_started = coproc_umx_io(COPROC_UMX_OP_START, 0u, 0u, &st, sizeof(st), &ursp, NULL, NULL);
    return umx_started;
}

static void cp_win_btns(int16_t x0, uint8_t y0, uint8_t s, uint8_t step) __attribute__((noinline));
static void cp_win_btns(int16_t x0, uint8_t y0, uint8_t s, uint8_t step) {
    static const char wb[3][2] PROGMEM = { "-", "+", "x" };
    for (uint8_t i = 0u; i < 3u; i++) cp_btn_P((int16_t)(x0 + (int16_t)(i * step)), y0, s, s, wb[i], 0);
}

static uint8_t coproc_fw_ota(const coproc_cmd_fw_ota_t *oc,
                             const uint8_t *data, uint16_t dlen) __attribute__((noinline));
static uint8_t coproc_fw_ota(const coproc_cmd_fw_ota_t *oc,
                             const uint8_t *data, uint16_t dlen) {
    coproc_tx_2buf(COPROC_CMD_FW_OTA, oc, sizeof(*oc), data, dlen);
    return (coproc_recv_reply(COPROC_RSP_FW_OTA, 16000u) &&
            ucp_rx.hdr.length >= sizeof(coproc_rsp_fw_ota_t)) ? rx_buf[COPROC_HDR_SIZE] : 0xFFu;
}

static void fmt_hex32(char *d, const uint8_t *le4) __attribute__((noinline));
static void fmt_hex32(char *d, const uint8_t *le4) {
    for (int8_t i = 3; i >= 0; i--) { fmt_hex8(d, le4[i]); d += 2; }
}

static void music_toggle_play(void) __attribute__((noinline));
static void cmd_do_fw(uint8_t do_flash) __attribute__((noinline));
static void cmd_do_fw(uint8_t do_flash) {
    PGM_P msg = s_err_P;
    uart_flush_rx();
    coproc_tx_frame(COPROC_CMD_FW_INFO, NULL, 0u);
    if (!coproc_recv_reply(COPROC_RSP_FW_INFO, 1600u) ||
        ucp_rx.hdr.length < sizeof(coproc_rsp_fw_info_t)) goto out;
    uint32_t fi_bld;
    memcpy(&fi_bld, rx_buf + COPROC_HDR_SIZE, 4u);
    uint8_t ota_ok = rx_buf[COPROC_HDR_SIZE + offsetof(coproc_rsp_fw_info_t, ota_capable)];

    mb_sdc_t sd;
    if (!sd_open_at(&sd, untool_rom_clus, 7418u)) { msg = PSTR("No UN_TOOL"); goto out; }
    uint8_t bad = (uint8_t)(memcmp_P(rx_buf, PSTR("UZXTRA01"), 8u) != 0);
    uint32_t m[4];
    memcpy(m, &rx_buf[12], 16u); /* [0]=sd_bld [1]=off [2]=len [3]=crc */
    sd_end_io();
    const uint8_t *lb = (const uint8_t *)&m[2];
    if (bad || !m[0] || !m[2] || lb[2] >= 0x0Eu || lb[3] || ((uint16_t)m[1] & 511u)) goto out;

    char *row = (char *)rx_buf;
    strcpy_P(row, PSTR("FW:")); fmt_hex32(row + 3, (const uint8_t *)&fi_bld);
    row[11] = '/'; fmt_hex32(row + 12, (const uint8_t *)&m[0]);
    cmd_push_line(row);

    if (!ota_ok) { msg = PSTR("Use UN_TOOL"); goto out; }
    if (!do_flash) {
        msg = (fi_bld != m[0]) ? PSTR("Run fwupdate") : PSTR("FW current");
        goto out;
    }
    if (music_playing) music_toggle_play();
    if (!sd_open_at(&sd, untool_rom_clus, (uint16_t)((uint16_t)(m[1] >> 8) >> 1))) goto out;
    coproc_cmd_fw_ota_t oc = { COPROC_OTA_OP_BEGIN, 0u, m[0], m[2] };
    uint8_t st = coproc_fw_ota(&oc, NULL, 0u);
    if (st == COPROC_OTA_ST_OK && MBFS_Read_Sector(&sd) != 0u) st = 0xFEu;
    oc.op = COPROC_OTA_OP_WRITE; oc.arg0 = 0ul; oc.arg1 = 0ul;
    uint16_t half = 0u;
    while (st == COPROC_OTA_ST_OK && oc.arg0 < m[2]) {
        if (half == 512u) {
            if (MBFS_Next_Sector(&sd) != 0u || MBFS_Read_Sector(&sd) != 0u) { st = 0xFEu; break; }
            half = 0u;
        }
        uint32_t rem = m[2] - oc.arg0;
        uint16_t n = (rem > 256ul) ? 256u : (uint16_t)rem;
        st = coproc_fw_ota(&oc, rx_buf + half, n);
        oc.arg0 += n; half += 256u;
    }
    oc.op = (st == COPROC_OTA_ST_OK) ? COPROC_OTA_OP_FINISH : COPROC_OTA_OP_ABORT;
    oc.arg0 = m[3];
    uint8_t st2 = coproc_fw_ota(&oc, NULL, 0u);
    if (st == COPROC_OTA_ST_OK) st = st2;
    sd_end_io();
    if (st == COPROC_OTA_ST_OK) { msg = PSTR("FW Updated!"); goto out; }
    cmd_kv_P(PSTR("OTA Err "), (int32_t)st, NULL);
    return;
out:
    cmd_push_line_P(msg);
}

static const char cmds_pgm[] PROGMEM =
    "login\0logout\0whoami\0quota\0get\0rhelp\0cd\0"
    "s:\0h:\0sd:\0u:\0put\0sokoban\0help\0?\0cls\0"
    "fs\0df\0sysinfo\0ps\0pkg\0mem\0save\0clip\0wall\0"
    "radio\0play\0rate\0stop\0theme\0connect\0term80\0exit\0mode\0"
    "pwd\0rm\0write\0cp\0mv\0stat\0hex\0head\0vcc\0dir\0ls\0cat\0run\0apps\0"
    "fw\0fwupdate\0bl6\0boot\0presence\0pin\0";

static void cmd_execute(const char *line) __attribute__((noinline));
static void cmd_execute(const char *line) {
    /* 0..6: always-remote NetFS; 7..33,48..53: global commands; 34..47: local FS commands */
    cmd_echo_line(line);

    while (*line == ' ') line++;
    if (*line == 0) { if (term80_active == 1u) term80_format_prompt(); else mark_cmd_body_dirty(); return; }

    const char *arg = line;
    int8_t cid = ci_lookup_cmd_P(line, cmds_pgm, &arg);
    PGM_P msg = NULL;

    if (cid >= 0 && cid <= 8) {
        if (cid == 0 || cid == 8) fs_drive_unfs = 3u;
        else if (cid == 1 || cid == 7) fs_drive_unfs = 2u;
        net_shell_cmd(line);
        goto end_cmd;
    }
    if (cid < 0 || (cid >= 34 && cid <= 47 && fs_drive_unfs >= 2u)) {
        if (cid < 0) {
            uint8_t er = uapp_load_embedded(line);
            if (er >= 2u) { uapp_activate(er); goto end_cmd; }
        }
        if (fs_drive_unfs >= 2u) { net_shell_cmd(line); goto end_cmd; }
        for (uint8_t i = 0; i < NUM_WINS; i++) {
            if (ci_eq_P(line, win_tabs_pgm[i])) { open_or_focus_win(i); goto end_cmd; }
        }
        msg = PSTR("Bad cmd");
        goto end_cmd;
    }

    switch (cid) {
    case 9: case 10:
        if (cid == 10) { fs_drive_unfs = 1u; unfs_list_to_files(); } else sd_load_root();
        cmd_push_line(fs_cur_path);
        if (wins[APP_FILES].flags & WIN_OPEN) mark_win_dirty(APP_FILES);
        break;
    case 11: {
        char s1[13], s2[13]; parse_two_args(arg, s1, s2, NULL);
        if (!s2[0]) strcpy(s2, s1);
        uint16_t slen = unfs_read_file_spi(s1, UNFS_DATA_SPI, UNFS_BLK_SZ);
        if (slen) { msg = PSTR("Put H:/..."); net_put_file(s2, slen); }
        else msg = s_nf_P;
        break;
    }
    case 12: break;
    case 13: case 14: {
        static const char h_pgm[] PROGMEM =
            "sd: u: s: h: ls cat rm\0"
            "login get put wall pkg\0"
            "term80 apps fw bl6\0";
        for (PGM_P p = h_pgm; pgm_read_byte(p); p += strlen_P(p) + 1u) cmd_push_line_P(p);
        break;
    }
    case 15: cmd_clear_log(); break;
    case 16: case 17:
        if (ci_pfx_P(arg, PSTR("resize "))) {
            const char *p = arg + 7;
            if (unfs_resize_kb(parse_u16(&p))) cmd_kv_P(PSTR("U:"), (int32_t)unfs_total_blks * 4L, PSTR("KB"));
            else msg = s_err_P;
        } else if (ci_eq_P(arg, PSTR("format"))) {
            unfs_format(unfs_total_blks); unfs_seed_default_files(); unfs_refresh_if_open();
            msg = s_ok_P;
        } else {
            cmd_kv_P(unfs_mounted == 2u ? PSTR("U:IMG ") : PSTR("U:ROM "), (int32_t)unfs_total_blks * 4L, PSTR("KB"));
            cmd_kv_P(PSTR("Used: "), (int32_t)unfs_used_blks * 4L, PSTR("KB"));
        }
        break;
    case 18:
        cmd_kv_P(PSTR("UNOS2.2 Ar:"), (int32_t)coproc_arena_used, uos_coproc_fast ? PSTR("B 1.79M") : PSTR("B 358k"));
        cmd_kv_P(PSTR("Frm:"), (int32_t)uos_coproc_frames, uos_coproc_fsync ? PSTR(" FSYNC") : (uos_coproc_gui_accel ? PSTR(" ACCEL") : NULL));
        break;
    case 19: {
        char row[30]; row[0] = 0;
        for (uint8_t i = 0; i < NUM_WINS; i++) {
            if (wins[i].flags & WIN_OPEN) {
                if (row[0]) strcat_P(row, PSTR(" "));
                strncat_P(row, win_tabs_pgm[i], 5u);
                if (strlen(row) > 22u) { cmd_push_line(row); row[0] = 0; }
            }
        }
        if (row[0]) cmd_push_line(row);
        break;
    }
    case 20:
        if (!*arg || ci_eq_P(arg, PSTR("list"))) { msg = PSTR("Repo..."); net_pkg_list(); }
        else { msg = PSTR("Get..."); net_pkg_install(ci_pfx_P(arg, PSTR("install ")) ? arg + 8 : arg); }
        break;
    case 21:
        cmd_kv_P(PSTR("AVR Free: "), avr_free_ram(), PSTR("B"));
        msg = coproc_flash_ok ? PSTR("SPI:128K SD:ROM") : PSTR("SPI:128K SD:NO");
        break;
    case 22: save_all_to_flash(); msg = coproc_flash_ok ? s_ok_P : s_err_P; break;
    case 23: { char c[28]; if (clip_get_buf(c, sizeof(c))) cmd_push_line(c); else msg = PSTR("(Empty)"); break; }
    case 24:
        if (*arg >= '0' && *arg < (char)('0' + NUM_WALLPAPERS)) cur_wallpaper = (uint8_t)(*arg - '0');
        else if (ci_eq_P(arg, PSTR("off"))) cur_wallpaper = 0u;
        else if (*arg) { cur_wallpaper = WP_CUSTOM_IMG; if (!ci_eq_P(arg, PSTR("img"))) { net_img_fetch(arg); break; } }
        else break;
        mark_dirty_all();
        break;
    case 25: case 26: case 28: {
        uint8_t is_rad = (uint8_t)(cid == 25);
        if (cid == 28 || (is_rad && ci_eq_P(arg, PSTR("stop")))) {
            music_playing = 0u; if (radio_mode) radio_close_stream();
        } else {
            if (*arg >= '1' && *arg <= '7') { music_track = (uint8_t)(*arg - '1'); uos_coproc_music_trk = music_track; }
            if (!is_rad && radio_mode) radio_close_stream();
            radio_mode = is_rad; uos_coproc_radio_mode = is_rad; music_playing = 1u;
            if (is_rad) radio_open_stream();
        }
        uos_coproc_music_play = music_playing;
        msg = music_playing ? (is_rad ? PSTR("Radio ON") : PSTR("Synth ON")) : s_stop_P;
        break;
    }
    case 27:
        radio_half_rate = (uint8_t)(*arg == '2'); uos_coproc_radio_half = radio_half_rate;
        if (radio_mode && radio_stream_ok == 2u) radio_send_preset();
        msg = radio_half_rate ? PSTR("7.8kHz") : PSTR("15.7kHz");
        break;
    case 29: { const char *p = arg; uint16_t ti = parse_u16(&p); if (ti < NUM_THEMES) apply_theme((uint8_t)ti); break; }
    case 30: msg = umx_connect_target(arg) ? s_ok_P : s_err_P; break;
    case 31: case 32: case 33:
        if (cid == 31 || (cid == 33 && *arg == '8')) term80_enter(); else term80_exit();
        break;
    case 34: msg = (fs_drive_unfs == 1u) ? PSTR("U:/") : PSTR("SD:/"); break;
    case 35: if (unfs_delete(arg)) { unfs_refresh_if_open(); msg = s_ok_P; } else msg = s_nf_P; break;
    case 36: cmd_do_write(arg); break;
    case 37: case 38: cmd_do_cpmv(arg, (uint8_t)(cid == 38)); break;
    case 39: { UnfsEntry e; if (unfs_find(arg, &e) >= 0) cmd_kv_P(PSTR("Size: "), (int32_t)e.size, PSTR("B")); else msg = s_nf_P; break; }
    case 40: case 41: case 45: cmd_do_view(arg, cid == 40 ? 2u : (cid == 41 ? 1u : 0u)); break;
    case 42: cmd_do_vcc(arg); break;
    case 43: case 44:
        for (uint8_t i = 0; i < fs_count && i < 10u; i++) {
            FsEntry e; fs_read_entry(i, &e);
            char row[CMD_LINE_STRIDE];
            row[0] = (e.type == FS_TYPE_DIR) ? '/' : ((e.type == FS_TYPE_UZE) ? '*' : ' ');
            row[1] = 0; strncat(row, e.name, 14);
            cmd_push_line(row);
        }
        break;
    case 46: if (!cmd_do_run(arg)) msg = s_nf_P; break;
    case 47: if (!uapp_load_embedded(NULL)) msg = s_nf_P; break;
    case 48: case 49: cmd_do_fw((uint8_t)(cid == 49 || *arg == 'u' || *arg == 'U')); break;
    case 50: case 51:
        if (cid == 51 && !*arg) msg = s_err_P;
        else unos_reboot_to_bl6(cid == 50 ? 0u : uze_return_en,
                                cid == 50 ? NULL : arg,
                                (cid == 51 && uze_return_en) ? 2u : 0u);
        break;
    case 52:
        if (*arg) {
            uze_hide_pres = (uint8_t)(*arg == '0' || arg[1] == 'f' || arg[1] == 'F');
            uze_bl6_sync |= 2u;
        }
        msg = uze_hide_pres ? PSTR("Pres:OFF") : PSTR("Pres:ON");
        break;
    case 53:
        if (ci_eq_P(arg, PSTR("reset"))) {
            desk_pin_reset(); mark_dirty_rect(0, 0, 40, UZEOS_TASKBAR_Y); msg = s_ok_P;
        } else {
            char s1[13], s2[13]; parse_two_args(arg, s1, s2, NULL);
            if (s1[0] >= '1' && s1[0] <= '6' && s2[0]) {
                desk_pin_set((uint8_t)(s1[0] - '1'), s2);
                mark_dirty_rect(0, 0, 40, UZEOS_TASKBAR_Y);
                msg = s_ok_P;
            } else msg = PSTR("pin 1-6 app|reset");
        }
        break;
    }
end_cmd:
    if (msg) cmd_push_line_P(msg);
    uos_coproc_cmd_lines = cmd_line_cnt;
    if (term80_active == 1u) {
        term80_format_prompt();
        mark_dirty_rect(0, 0, UZEOS_SCREEN_W, TERM80_Y0);
    } else if (!term80_active) {
        mark_cmd_body_dirty();
    }
}

/* =========================================================================
 * App Renderers (Executed on ESP8266 Coprocessor via FB_DRAW)
 * ========================================================================= */
static void draw_window(uint8_t id, uint8_t is_top) {
    const WmWindow *w = &wins[id];
    if (!(w->flags & WIN_OPEN) || (w->flags & WIN_MIN)) return;
    int16_t x = w->x; uint8_t y = w->y, wh = w->h;
    uint16_t ww = w->w;
    dw_x = x; dw_y = y;

    if (x >= cur_dx1 || y >= cur_dy1 ||
        x + (int16_t)ww + 2 <= cur_dx0 || (uint16_t)y + wh + 2u <= cur_dy0) return;

    uint8_t client_only = (uint8_t)(
        cur_dx0 >= x + 4 && cur_dy0 >= (uint8_t)(y + 16u) &&
        cur_dx1 <= x + (int16_t)ww - 4 && cur_dy1 <= (uint8_t)(y + wh - 4u));

    if (!client_only) {
        if (!cp_clip_intersect(0, 0, UZEOS_SCREEN_W, UZEOS_TASKBAR_Y)) return;
        cp_panel(x, y, ww, wh, 2, (uint8_t)!(w->flags & (WIN_MAX | WIN_SNAP)));
        cp_rect((int16_t)(x + 2), (uint8_t)(y + 2u), (uint16_t)(ww - 4), 11, is_top ? 3u : 0u);
        const char *rt = (id == APP_FILES) ? fs_cur_path :
                         (id == APP_UAPP && uapp_mode == UAPP_MODE_VM_GUI) ? uapp_gui_title : NULL;
        if (rt) dw_text(5, 4, rt, 1);
        else dw_text_P(5, 4, pgm_nth(win_titles_pgm, id), 1);

        cp_win_btns((int16_t)(x + (int16_t)ww - 33), (uint8_t)(y + 3u), 9, 10);
        cp_bevel((int16_t)(x + 3), (uint8_t)(y + 15u), (uint16_t)(ww - 6), (uint8_t)(wh - 18u), 1, 0);
    }

    if (!cp_clip_intersect((int16_t)(x + 4), (uint8_t)(y + 16u), (uint16_t)(ww - 8), (uint8_t)(wh - 20u))) return;
    if (client_only) {
        cp_rect(cur_dx0, cur_dy0, (uint16_t)(cur_dx1 - cur_dx0), (uint8_t)(cur_dy1 - cur_dy0), 1);
    }

    char dbuf[26];
    if (id == APP_FILES) {
        dw_text_P(6, 18, PSTR("NAME         SIZE"), 0);
        cp_rect((int16_t)(x + 5), (uint8_t)(y + 27u), (uint16_t)(ww - 22u), 1, 2);
        for (uint8_t row = 0; row < 6u; row++) {
            uint8_t idx = (uint8_t)(files_scroll + row);
            if (idx >= fs_count) break;
            uint8_t ry = (uint8_t)(30u + row * 12u);
            if (y + ry + 10 <= cur_dy0 || y + ry - 1 >= cur_dy1) continue;
            FsEntry e; fs_read_entry(idx, &e);
            uint8_t sel = (uint8_t)(idx == files_sel), fg = sel ? 1u : 0u, hi = sel ? 1u : 3u;
            if (sel) cp_rect((int16_t)(x + 5), (uint8_t)(y + ry - 1u), (uint16_t)(ww - 22u), 10, 3);
            if (e.type == FS_TYPE_UZE) {
                dw_rect(7, ry, 7, 5, hi);
                dw_rect(8, (uint8_t)(ry + 5u), 5, 2, hi);
                dw_text(16, ry, e.name, fg);
            } else {
                if (e.type == FS_TYPE_DIR) dw_text_P(7, ry, PSTR("/"), hi);
                dw_text(e.type == FS_TYPE_DIR ? 13u : 7u, ry, e.name, fg);
            }
            if (e.type == FS_TYPE_DIR) dw_text_P(98, ry, PSTR("<DIR>"), hi);
            else { fmt_i32(dbuf, e.size); dw_text(98, ry, dbuf, fg); }
        }
        cp_scrollbar((int16_t)(x + (int16_t)ww - 15), (uint8_t)(y + 28u), 74, files_scroll, 6u, fs_count);
        uint8_t fy = (uint8_t)(wh - 19u);
        dw_btn_bar(fy, 13, btns_files_pgm, 3u, fs_drive_unfs == 1u ? 4u : 2u);
        fmt_i32(dbuf, (int32_t)unfs_total_blks * 4L); strcat_P(dbuf, PSTR("K"));
        dw_text(96, (uint8_t)(fy + 3u), dbuf, 0);
    } else if (id == APP_CMD) {
        if (cur_dy0 < (uint8_t)(y + 106u)) {
            uint8_t f0 = (cur_dy0 > (uint8_t)(y + 16u)) ? cur_dy0 : (uint8_t)(y + 16u);
            uint8_t f1 = (cur_dy1 < (uint8_t)(y + 106u)) ? cur_dy1 : (uint8_t)(y + 106u);
            if (f0 < f1) cp_rect((int16_t)(x + 4), f0, (uint16_t)(ww - 19u), (uint8_t)(f1 - f0), 0);
            draw_log_lines(7, 18, CMD_SPI_ADDR, cmd_scroll, cmd_line_cnt, 8u, 1u, 3u, '>');
            if ((uint8_t)(y + 102u) > cur_dy0 && (uint8_t)(y + 92u) < cur_dy1) {
                dw_text_P(7, 93, PSTR("UNOS>"), 3);
                if (cmd_in_len) dw_text(39, 93, cmd_in, 1);
                dw_rect((uint8_t)(39u + cmd_in_len * 6u), 100, 5, 1, 1);
            }
            cp_scrollbar((int16_t)(x + (int16_t)ww - 15), (uint8_t)(y + 17u), 88, cmd_scroll, 8u, cmd_line_cnt);
        }
        if (cur_dy1 > (uint8_t)(y + 106u)) dw_btn_bar(108, 13, btns_cmd_pgm, 5u, 0u);
    } else if (id == APP_UAPP) {
        if (uapp_mode == UAPP_MODE_VM_GUI) {
            draw_flush();
            uint8_t k = uapp_gui_key, p = uapp_gui_pad, tk = uapp_gui_tick_ev;
            uapp_gui_key = 0u; uapp_gui_pad = 0u; uapp_gui_tick_ev = 0u;
            uint8_t ro = tk ? 2u : (uint8_t)((k == 0u && p == 0u && uapp_gui_mbtn == 0u) ? 1u : 0u);
            (void)uapp_step_vm_gui(x, (int16_t)(y - fb_y_off), k, p, ro);
            return;
        }
        dw_btn_bar(18, 12, btns_uapp_pgm, 3u, 1u);
        cp_rect((int16_t)(x + 6), (uint8_t)(y + 32u), (uint16_t)(ww - 12u), 76, 0);
        draw_log_lines(8, 34, Z80_SPI_ADDR, uapp_scroll, uapp_line_cnt, 7u, 1u, 3u, 'Z');
        dw_text_P(8, 98, PSTR("Z80>"), 3);
        if (uapp_in_len) dw_text(34, 98, uapp_in, 1);
        dw_rect((uint8_t)(34u + uapp_in_len * 6u), 105, 5, 1, 1);
        dw_kv_P(112, PSTR("PC:"), uapp_last_pc, NULL);
    }
}

static void draw_menu_list(int16_t x, uint8_t y, uint8_t w, uint8_t cnt, uint8_t base, PGM_P lbls, int8_t hov) __attribute__((noinline));
static void draw_menu_list(int16_t x, uint8_t y, uint8_t w, uint8_t cnt, uint8_t base, PGM_P lbls, int8_t hov) {
    cp_panel(x, y, w, (uint8_t)(cnt * SUB_ITEM_H + 6u), 2, 1);
    for (uint8_t j = 0u; j < cnt; j++) {
        uint8_t iy = (uint8_t)(y + 3u + j * SUB_ITEM_H);
        uint8_t hi = (uint8_t)((int8_t)j == hov);
        if (hi) cp_rect((int16_t)(x + 3), iy, (uint16_t)(w - 6u), SUB_ITEM_H, 3);
        if (lbls) {
            cp_text_P((int16_t)(x + 6), (uint8_t)(iy + 2u), pgm_nth(lbls, (uint8_t)(base + j)), hi ? 1u : 0u);
        } else {
            char b[12]; b[0] = 0;
            uint8_t fi = (uint8_t)(base + j);
            if (assets_loaded && fi < 64u)
                UosSpiRead(DOC_SPI_BANK, (uint16_t)(ASSET_SPI_ADDR + ASSET_OFF_MITEMS + (uint16_t)fi * 12u), b, 12u);
            b[11] = 0;
            cp_text((int16_t)(x + 6), (uint8_t)(iy + 2u), b, hi ? 1u : 0u);
        }
    }
}

static uint8_t osk_key_at(uint8_t idx) __attribute__((noinline));
static uint8_t osk_key_at(uint8_t idx) {
    static const char osk_lo[48] PROGMEM =
        "1234567890-\x08" "qwertyuiop/:" "asdfghjkl.?\x0D" "\x01zxcvbnm   \x1B";
    static const char osk_hi[11] PROGMEM = "!@#$%^&*()_";
    uint8_t ch = pgm_read_byte(&osk_lo[idx]);
    if (osk_shift) {
        if (idx < 11u) ch = pgm_read_byte(&osk_hi[idx]);
        else if (ch >= 'a' && ch <= 'z') ch = (uint8_t)(ch - 32u);
    }
    return ch;
}

static void draw_osk_panel(void) __attribute__((noinline));
static void draw_osk_panel(void) {
    cp_panel(OSK_X, OSK_Y, OSK_W, OSK_H, 2, 1);
    for (uint8_t r = 0u; r < 4u; r++) {
        for (uint8_t c = 0u; c < 12u; c++) {
            uint8_t ch = osk_key_at((uint8_t)(r * 12u + c));
            int16_t kx = (int16_t)(OSK_X + 4 + (int16_t)c * 20);
            uint8_t ky = (uint8_t)(OSK_Y + 3u + r * 12u);
            uint8_t act = (uint8_t)(ch == 0x01u && osk_shift);
            cp_bevel(kx, ky, 19, 11, act ? 3u : 2u, (uint8_t)!act);
            char s[3] = { (char)ch, 0, 0 };
            if (ch == 0x08u) { s[0] = '<'; s[1] = '-'; }
            else if (ch == 0x0Du) { s[0] = 'E'; s[1] = 'N'; }
            else if (ch == 0x01u) { s[0] = 'S'; s[1] = 'H'; }
            else if (ch == 0x1Bu) { s[0] = 'X'; }
            else if (ch == ' ') { s[0] = '_'; }
            cp_text((int16_t)(kx + 4), (uint8_t)(ky + 2u), s, act ? 1u : 0u);
        }
    }
}

static uint8_t taskbar_tab_w(void) __attribute__((noinline));
static uint8_t taskbar_tab_w(void) {
    uint8_t c = 0u;
    for (uint8_t i = 0u; i < NUM_WINS; i++) if (wins[i].flags & WIN_OPEN) c++;
    return (c <= 4u) ? 33u : 26u;
}

static void composite_dirty_on_coproc(void) {
    if (!has_dirty) return;
    /* Flush any modified custom wallpaper into ESP Arena BEFORE compositing */
    if (cur_wallpaper == WP_CUSTOM_IMG) img_flush_to_esp();

    fb_y_off = (fb_band_h < UZEOS_SCREEN_H) ? (uint8_t)(div_u8(dr0.y0, fb_band_h) * fb_band_h) : 0u;
    /* Byte-align horizontal dirty span (4-px boundary) for safe sub-row SPI writes! */
    cur_dx0 = (int16_t)(dr0.x0 & ~3);
    cur_dx1 = (int16_t)((dr0.x1 + 3) & ~3);
    if (cur_dx1 > UZEOS_SCREEN_W) cur_dx1 = UZEOS_SCREEN_W;
    cur_dy0 = dr0.y0;
    cur_dy1 = dr0.y1;
    uint16_t band_end = (uint16_t)fb_y_off + fb_band_h;
    if (cur_dy1 > band_end) {
        cur_dy1 = (uint8_t)band_end;
        dr0.y0 = (uint8_t)band_end;
        has_dirty = 1u;
    } else {
        has_dirty = 0u;
    }
    /* Arm streaming BEFORE draw_flush so streaming||has_dirty never blips to 0 mid-composite */
    stream_y = cur_dy0;
    stream_y_end = cur_dy1;
    stream_bx0 = (uint8_t)((uint16_t)cur_dx0 >> 2);
    stream_bx1 = (uint8_t)((uint16_t)cur_dx1 >> 2);
    streaming = 1u;

    draw_begin();
    if (fb_band_h < UZEOS_SCREEN_H && (cur_dx0 > 0 || cur_dx1 < UZEOS_SCREEN_W)) {
        /* Clear unused horizontal margins to solid color 3 -> compresses to 2B RLE! */
        coproc_fb_op_clear_t clr = { COPROC_FB_OP_CLEAR, 3u };
        draw_append(&clr, sizeof(clr));
    }

    if (saver_auto && uapp_mode == UAPP_MODE_VM_GUI) {
        draw_flush();
        uint8_t tk = uapp_gui_tick_ev; uapp_gui_tick_ev = 0u;
        (void)uapp_step_vm_gui(0, (int16_t)(0 - fb_y_off), 0u, 0u, tk ? 2u : 1u);
    } else if (cur_dy0 < UZEOS_TASKBAR_Y) {
        if (term80_active == 1u || (term80_active == 2u && term80_y0 == TERM80_Y0)) {
            /* Bitmapped full-width GUI window border + titlebar + [-][+][X] over 80-col rows */
            if (cur_dy0 < (int16_t)TERM80_Y0 && cp_clip_intersect(0, 0, UZEOS_SCREEN_W, TERM80_Y0)) {
                cp_bevel(0, 0, UZEOS_SCREEN_W, TERM80_Y0, 2, 1);
                cp_rect(2, 2, (uint16_t)(UZEOS_SCREEN_W - 4u), 12, 3);
                if (term80_active == 2u) {
                    cp_text(6, 4, uapp_gui_title, 1);
                    cp_text_P(136, 4, PSTR("[80-Col]"), 2);
                } else {
                    static const char drvs_pgm[4][7] PROGMEM = { "[SD:/]", "[U:/]", "[S:/]", "[H:/]" };
                    cp_text_P(6, 4, PSTR("UNOS 80-Col"), 1);
                    cp_text_P(136, 4, drvs_pgm[fs_drive_unfs < 4u ? fs_drive_unfs : 0u], 2);
                }
                cp_win_btns(250, 3, 10, 12);
            }
            if (cur_dy1 <= UZEOS_TASKBAR_Y && !osk_open) cur_dy1 = TERM80_Y0;
            if (osk_open && cur_dy1 > OSK_Y && cp_clip_intersect(OSK_X, OSK_Y, OSK_W, OSK_H)) draw_osk_panel();
        } else {
        uint8_t top_id = top_visible_win();
        uint8_t dlg_occludes = (uint8_t)(
            dlg_open && !osk_open && cur_dy1 <= UZEOS_TASKBAR_Y &&
            cur_dx0 >= DLG_X && cur_dy0 >= DLG_Y &&
            cur_dx1 <= DLG_X + DLG_W && cur_dy1 <= DLG_Y + DLG_H);
        uint8_t top_occludes = 0;
        if (!dlg_open && !start_open && !ctx_open && !osk_open && top_id != 0xFFu && cur_dy1 <= UZEOS_TASKBAR_Y) {
            const WmWindow *tw = &wins[top_id];
            if (cur_dx0 >= tw->x && cur_dy0 >= tw->y &&
                cur_dx1 <= tw->x + (int16_t)tw->w && cur_dy1 <= (uint8_t)(tw->y + tw->h)) {
                top_occludes = 1;
            }
        }

        if (dlg_occludes) {
            draw_uze_dialog();
        } else if (top_occludes) {
            draw_window(top_id, 1u);
        } else {
            if (cp_clip_intersect(0, 0, UZEOS_SCREEN_W, UZEOS_TASKBAR_Y)) {
                uint8_t wy1 = (cur_dy1 < UZEOS_TASKBAR_Y) ? cur_dy1 : UZEOS_TASKBAR_Y;
                cp_wallpaper_tile(cur_wallpaper, cur_dx0, cur_dy0, cur_dx1, wy1);

                if (cur_dx0 < 40) {
                    for (uint8_t i = 0; i < NUM_ICONS16; i++) {
                        uint8_t iy = (uint8_t)(6u + i * 32u);
                        if ((uint8_t)(iy + 30u) <= cur_dy0 || iy >= cur_dy1) continue;
                        char plbl[10]; desk_pin_get(i, plbl); plbl[5] = 0;
                        cp_bevel(9, iy, 20, 20, 2, 1);
                        cp_icon16(11, (uint8_t)(iy + 2u), i, 0);
                        cp_text(5, (uint8_t)(iy + 21u), plbl, 1);
                    }
                }
            }

            for (uint8_t i = 0; i < NUM_WINS; i++) {
                draw_window(zorder[i], (uint8_t)(zorder[i] == top_id));
            }
            if (dlg_open) draw_uze_dialog();
        }

        /* Windows 95-Style Cascading Start Menu + Active Submenu Flyout */
        if (start_open && cp_clip_intersect(START_X, 16u, (uint16_t)(START_W + SUB_W + 2), (uint8_t)(UZEOS_TASKBAR_Y - 16u))) {
            /* Main Start Menu frame + shadow */
            cp_panel(START_X, START_Y, START_W, START_H, 2, 1);
            /* Classic vertical left accent strip ("UNOS") */
            cp_rect(START_X + 2, START_Y + 2, 12, START_H - 4, 3);
            static const char vtxt[4][2] PROGMEM = { "U", "N", "O", "S" };
            for (uint8_t v = 0u; v < 4u; v++) cp_text_P(START_X + 5, (uint8_t)(START_Y + 14u + v * 16u), vtxt[v], 1);
            /* 4 submenu categories + divider + 2 direct actions */
            for (uint8_t i = 0u; i < 6u; i++) {
                uint8_t ry = (uint8_t)(START_Y + 4u + (i < 4u ? i * 13u : (uint8_t)(60u + (i - 4u) * 13u)));
                uint8_t hi = (uint8_t)((int8_t)i == start_hover || (i < 4u && (int8_t)i == start_sub));
                if (hi) cp_rect(START_X + 15, ry, START_W - 18, 12, 3);
                cp_text_P(START_X + 18, (uint8_t)(ry + 2u), pgm_nth(sub_titles_pgm, i), hi ? 1u : 0u);
                if (i < 4u) cp_text_P(START_X + START_W - 10, (uint8_t)(ry + 2u), PSTR(">"), hi ? 1u : 0u);
            }
            cp_rect(START_X + 16, START_Y + 58, START_W - 20, 1, 0);
            cp_rect(START_X + 16, START_Y + 59, START_W - 20, 1, 1);

            /* Cascading Submenu Flyout */
            if (start_sub >= 0 && start_sub < 4) {
                uint8_t cat = (uint8_t)start_sub;
                draw_menu_list(SUB_X, sub_menu_y(cat), SUB_W, sub_cnt_at(cat),
                               sub_base_idx(cat), NULL, sub_hover);
            }
        }
        /* Right-Click Context Menu (Desktop or Files) */
        if (ctx_open && cp_clip_intersect(ctx_x, ctx_y, (uint16_t)(CTX_W + 2), (uint8_t)(CTX_H + 2))) {
            static const char ctx_lbls[] PROGMEM =
                "Refresh\0New File\0Cascade\0Scr Svr\0Control\0"
                "Open\0Edit\0Hex View\0Delete\0Pin Desk\0";
            draw_menu_list(ctx_x, ctx_y, CTX_W, CTX_ITEMS,
                           (ctx_open == 2u) ? CTX_ITEMS : 0u, ctx_lbls, ctx_hover);
        }
        /* On-Screen Virtual Keyboard Overlay */
        if (osk_open && cp_clip_intersect(OSK_X, OSK_Y, OSK_W, OSK_H)) draw_osk_panel();
        }
    }

    /* Enterprise-128 4+4 Taskbar */
    if (!saver_auto && cur_dy1 > UZEOS_TASKBAR_Y &&
        cp_clip_intersect(0, UZEOS_TASKBAR_Y, UZEOS_SCREEN_W, UZEOS_TASKBAR_H)) {
        uint8_t top_id = top_visible_win();
        uint8_t tab_w = taskbar_tab_w();

        cp_rect(0, UZEOS_TASKBAR_Y, UZEOS_SCREEN_W, UZEOS_TASKBAR_H, 2);
        cp_rect(0, UZEOS_TASKBAR_Y, UZEOS_SCREEN_W, 1, 1);
        cp_bevel(2, (int16_t)(UZEOS_TASKBAR_Y + 2), 38, 12, 3, (uint8_t)!start_open);
        cp_text_P(6, (int16_t)(UZEOS_TASKBAR_Y + 5), PSTR("UNOS"), 0);

        int16_t bx = 43;
        for (uint8_t i = 0; i < NUM_WINS && bx + (int16_t)tab_w <= 176; i++) {
            if (!(wins[i].flags & WIN_OPEN)) continue;
            uint8_t is_active = (uint8_t)(i == top_id);
            cp_bevel(bx, (int16_t)(UZEOS_TASKBAR_Y + 2), (uint16_t)(tab_w - 2u), 12,
                     is_active ? 3u : 2u, (uint8_t)!is_active);
            cp_text_P((int16_t)(bx + 3), (int16_t)(UZEOS_TASKBAR_Y + 5),
                      win_tabs_pgm[i], is_active ? 0u : 1u);
            bx = (int16_t)(bx + (int16_t)tab_w);
        }

        /* Weather pill [177..199]: shows live temp (e.g. 72F / 22C) or WX */
        char wx[6];
        if (wx_temp == -128) { wx[0] = 'W'; wx[1] = 'X'; wx[2] = 0; }
        else {
            fmt_i32(wx, (int32_t)wx_temp);
            uint8_t wl = (uint8_t)strlen(wx);
            if (wl < 4u) { wx[wl++] = (locale_flags & 4u) ? 'C' : 'F'; wx[wl] = 0; }
        }
        cp_bevel(177, (int16_t)(UZEOS_TASKBAR_Y + 2), 23, 12, 0, 0);
        cp_text(179, (int16_t)(UZEOS_TASKBAR_Y + 5), wx, 3);

        /* On-Screen Keyboard toggle pill [KB] */
        cp_bevel(201, (int16_t)(UZEOS_TASKBAR_Y + 2), 19, 12, osk_open ? 3u : 2u, (uint8_t)!osk_open);
        cp_text_P(204, (int16_t)(UZEOS_TASKBAR_Y + 5), PSTR("KB"), osk_open ? 0u : 1u);

        /* Live online / mail unread / Remote Assist badge pill */
        char lv[4];
        if (ra_active) { lv[0] = 'R'; lv[1] = (ra_active > 1u) ? 'C' : 'V'; }
        else {
            uint8_t cnt = mail_unread ? mail_unread : net_online_cnt;
            lv[0] = mail_unread ? 'M' : (net_unread ? '!' : 'L');
            lv[1] = (cnt > 9u) ? '+' : (char)('0' + cnt);
        }
        lv[2] = 0;
        uint8_t hi = (uint8_t)(ra_active || net_unread || mail_unread);
        cp_bevel(222, (int16_t)(UZEOS_TASKBAR_Y + 2), 20, 12, hi ? 3u : 0u, hi);
        cp_text(226, (int16_t)(UZEOS_TASKBAR_Y + 5), lv, hi ? 0u : 3u);

        char clk[7];
        uint8_t hr = clk_hour;
        if (locale_flags & 2u) { if (hr >= 12u) hr -= 12u; if (!hr) hr = 12u; }
        uint8_t cv[2] = { hr, clk_min };
        for (uint8_t i = 0u; i < 2u; i++) {
            uint8_t v = cv[i], d = 0u;
            while (v >= 10u) { v -= 10u; d++; }
            clk[i * 3u] = (char)('0' + d);
            clk[i * 3u + 1u] = (char)('0' + v);
        }
        clk[2] = ':';
        clk[5] = (locale_flags & 2u) ? ((clk_hour >= 12u) ? 'p' : 'a') : 0;
        clk[6] = 0;
        cp_bevel(244, (int16_t)(UZEOS_TASKBAR_Y + 2), 42, 12, 0, 0);
        cp_text((locale_flags & 2u) ? 246 : 249, (int16_t)(UZEOS_TASKBAR_Y + 5), clk, 3);
    }

    draw_flush();

    uos_coproc_active_win = top_visible_win();
    uos_coproc_edit_len   = edit_len;
    /* Update stream_y_end in case term80 clamped cur_dy1 */
    stream_y_end = cur_dy1;
}

static uint8_t  stream_force_rle = 0u;
static uint8_t  stream_fails = 0u;
static uint8_t  fb_desynced = 0u;
static uint8_t  vm_defer_inflight = 0u;

/* Compact row decoder for RLE, DIRTY_RLE, and SPAN_RLE (uses stream_bx0/stream_bx1) */
static void decode_fb_rows(const uint8_t *src, uint16_t slen, uint16_t scr_y0,
                           uint8_t lines, uint8_t pmode, uint8_t row_w) __attribute__((noinline));
static void decode_fb_rows(const uint8_t *src, uint16_t slen, uint16_t scr_y0,
                           uint8_t lines, uint8_t pmode, uint8_t row_w) {
    uint8_t is_span = (uint8_t)(pmode == COPROC_FB_PACK_SPAN_RLE);
    uint8_t has_mask = (uint8_t)(is_span || pmode == COPROC_FB_PACK_DIRTY_RLE);
    if (lines > 8u || !slen || (has_mask && !src[0])) return;
    uint8_t dmask = has_mask ? src[0] : 0xFFu;
    uint16_t pos = has_mask;
    uint8_t bx0 = is_span ? 0u : stream_bx0;
    uint8_t bn  = is_span ? UZEOS_FB_STRIDE : (uint8_t)(stream_bx1 - stream_bx0);
    int16_t cx = UosCursorX(), cy = UosCursorY();
    uint8_t hit_cur = (uint8_t)(cx + 8 > (int16_t)(bx0 << 2) && cx < (int16_t)((bx0 + bn) << 2) &&
                                cy + 10 > (int16_t)scr_y0 && cy < (int16_t)(scr_y0 + lines));
    if (hit_cur) UosCursorHide();
    for (uint8_t i = 0u; i < lines; i++) {
        if (!(dmask & (uint8_t)(1u << i))) continue;
        uint16_t y = (uint16_t)(scr_y0 + i);
        uint8_t sx0 = 0u, dst_w = row_w, wr_off = (row_w != bn) ? bx0 : 0u, wr_n = bn;
        if (is_span) {
            if (pos + 2u > slen) break;
            sx0 = src[pos++]; dst_w = src[pos++];
            if (dst_w > UZEOS_FB_STRIDE) dst_w = UZEOS_FB_STRIDE;
            wr_n = dst_w; wr_off = 0u;
        }
        pos = (uint16_t)(pos + ucp_avr_decode_rle_line(src + pos, (uint16_t)(slen - pos), row_buf, dst_w, 0u));
        if (y < UZEOS_SCREEN_H && wr_n) {
            UosSpiWrite(UZEOS_FB_BANK, (uint16_t)(y * UZEOS_FB_STRIDE + bx0 + sx0), row_buf + wr_off, wr_n);
            UosAudioService();
            uos_coproc_dirty_rows++;
        }
    }
    if (hit_cur) UosCursorShow();
}

static uint8_t  fsync_next_strip = 0u;

/* Tier 3: Single-packet VBlank FRAME_SYNC collector (returns 0=fail, 1=done, 2=more_dirty) */
static uint8_t coproc_frame_sync_pull(uint8_t start_strip, uint8_t inc_async) __attribute__((noinline));
static uint8_t coproc_frame_sync_pull(uint8_t start_strip, uint8_t inc_async) {
    coproc_cmd_frame_sync_t req = {
        0u, 0u, 4u, COPROC_FB_PACK_SPAN_RLE, start_strip,
        (uint16_t)(UCP_RX_CAP - 16u),
        (uint8_t)(COPROC_FSYNC_AUTO_DIRTY | (inc_async ? COPROC_FSYNC_INCLUDE_ASYNC : 0u)),
        0u, {0}
    };
    coproc_tx_frame(COPROC_CMD_FRAME_SYNC, &req, sizeof(req));
    if (!coproc_recv_reply(COPROC_RSP_FRAME_SYNC, uos_coproc_ready ? 350u : 800u)) return 0u;
    const uint8_t *pl = ucp_avr_rx_payload(&ucp_rx);
    uint16_t plen = ucp_rx.hdr.length;
    if (plen < sizeof(coproc_rsp_frame_sync_t)) return 0u;
    const coproc_rsp_frame_sync_t *rh = (const coproc_rsp_frame_sync_t *)pl;
    uint16_t off = (uint16_t)sizeof(*rh);
    if (inc_async && rh->async_ready && rh->async_op == COPROC_RSP_VM_RESULT &&
        rh->async_bytes >= (uint16_t)(sizeof(coproc_rsp_vm_result_t) + 8u) && off + rh->async_bytes <= plen) {
        const coproc_rsp_vm_result_t *vr = (const coproc_rsp_vm_result_t *)(pl + off);
        uapp_last_pc = vr->pc; uapp_vm_st = vr->status;
        uint8_t st = pl[off + sizeof(*vr) + 7u];
        if (vr->status == COPROC_VM_STATUS_NO_FUEL || (st & 0x80u)) {
            uapp_gui_tick_ev = 1u;
            if (saver_auto) mark_dirty_all(); else mark_win_sub(APP_UAPP, 4, 16, 0, 0);
        } else {
            uapp_gui_want_tick = (uint8_t)((st & 0x02u) != 0u);
        }
    }
    off = (uint16_t)(off + rh->async_bytes + rh->audio_bytes);
    for (uint8_t si = 0u; si < rh->strips_sent && off + sizeof(coproc_fb_batch_strip_t) <= plen; si++) {
        const coproc_fb_batch_strip_t *sh = (const coproc_fb_batch_strip_t *)(pl + off);
        off = (uint16_t)(off + sizeof(*sh));
        if (off + sh->data_len > plen) break;
        decode_fb_rows(pl + off, sh->data_len, (uint16_t)sh->strip_idx * rh->strip_lines,
                       sh->line_count, rh->pack_mode, UZEOS_FB_STRIDE);
        off = (uint16_t)(off + sh->data_len);
    }
    fsync_next_strip = rh->next_strip;
    return (rh->flags & COPROC_FSYNC_RSP_MORE_DIRTY) ? 2u : 1u;
}

static uint8_t stream_next_chunk(void) {
    if (stream_y >= stream_y_end) {
        streaming = 0; stream_force_rle = 0u; stream_fails = 0u;
        uos_coproc_frames++;
        return 0;
    }
    uint8_t bx0 = stream_bx0, bn = (uint8_t)(stream_bx1 - stream_bx0);
    uint8_t use_rect = (uint8_t)(uos_coproc_gui_accel && bn > 0u && bn < UZEOS_FB_STRIDE);

    /* Tier 3 Fast Path: drain multiple SPAN_RLE dirty strips per 1.79 Mbps FRAME_SYNC burst */
    if (uos_coproc_fsync && fb_band_h == UZEOS_SCREEN_H && !stream_force_rle && !fb_desynced) {
        uint8_t fsr = coproc_frame_sync_pull((uint8_t)(stream_y >> 2), 0u);
        if (fsr) {
            stream_fails = 0u;
            if (fsr == 1u) { stream_y = stream_y_end; streaming = 0; uos_coproc_frames++; }
            else stream_y = (uint16_t)fsync_next_strip << 2;
            return 1u;
        }
        stream_force_rle = 1u;
    }

    uint16_t rem = (uint16_t)(stream_y_end - stream_y);
    uint8_t max_rows = stream_force_rle ? 1u : (uos_coproc_fast ? 6u : UCP_CHUNK_ROWS);
    uint16_t want = (rem > max_rows) ? max_rows : rem;
    uint8_t pmode = (stream_force_rle || fb_desynced || fb_band_h < UZEOS_SCREEN_H)
                  ? COPROC_FB_PACK_RLE
                  : (uos_coproc_fsync && !use_rect ? COPROC_FB_PACK_SPAN_RLE : COPROC_FB_PACK_DIRTY_RLE);
    if (use_rect) {
        coproc_cmd_fb_read_rect_t rr = { bx0, (uint16_t)(stream_y - fb_y_off), bn, want, pmode, 0u };
        coproc_tx_frame(COPROC_CMD_FB_READ_RECT, &rr, sizeof(rr));
    } else {
        coproc_cmd_fb_read_lines_t rl = { (uint16_t)(stream_y - fb_y_off), want, pmode, 0u };
        coproc_tx_frame(COPROC_CMD_FB_READ_LINES, &rl, sizeof(rl));
    }
    if (!coproc_recv_reply(COPROC_RSP_FB_LINES, uos_coproc_ready ? 300u : 2400u)) {
        if (!uos_coproc_ready) { uos_coproc_err = 5; streaming = 0; return 0; }
        stream_force_rle = 1u;
        if (++stream_fails == 4u || stream_fails == 8u) uart_drain_quiet();
        if (stream_fails >= 12u) { streaming = 0u; stream_force_rle = 0u; stream_fails = 0u; }
        return 0u;
    }
    stream_fails = 0u;
    const uint8_t *pl = ucp_avr_rx_payload(&ucp_rx);
    uint16_t plen = ucp_rx.hdr.length;
    if (plen < sizeof(coproc_rsp_fb_lines_t)) { streaming = 0; return 0; }
    const coproc_rsp_fb_lines_t *rh = (const coproc_rsp_fb_lines_t *)pl;
    uint8_t lines = (uint8_t)rh->line_count;
    uint8_t row_w = (rh->raw_stride && rh->raw_stride <= UZEOS_FB_STRIDE) ? (uint8_t)rh->raw_stride : UZEOS_FB_STRIDE;
    decode_fb_rows(pl + sizeof(*rh), (uint16_t)(plen - sizeof(*rh)),
                   (uint16_t)(rh->start_line + fb_y_off), lines, rh->pack_mode, row_w);
    stream_y = (uint16_t)(stream_y + (lines ? lines : want));
    if (stream_y >= stream_y_end) { streaming = 0; stream_force_rle = 0u; stream_fails = 0u; uos_coproc_frames++; }
    return 1;
}

static void cycle_open_window(void) {
    uint8_t id = top_visible_win();
    if (id == 0xFFu) id = 0u;
    for (uint8_t step = 0u; step < NUM_WINS; step++) {
        if (++id >= NUM_WINS) id = 0u;
        if (wins[id].flags & WIN_OPEN) { open_or_focus_win(id); return; }
    }
}

/* =========================================================================
 * Keyboard Event Routing (with Ctrl+C/V Clipboard & All 14 Apps)
 * ========================================================================= */
static uint8_t key_edit_line(uint8_t key, char *buf, uint8_t *len, uint8_t cap) __attribute__((noinline));
static uint8_t key_edit_line(uint8_t key, char *buf, uint8_t *len, uint8_t cap) {
    if (key == UOS_KEY_BKSP || key == UOS_KEY_DEL) {
        if (*len > 0u) { buf[--(*len)] = 0; return 1u; }
    } else if (key == UOS_KEY_ENTER) {
        return 2u;
    } else if (key >= 0x20u && key <= 0x7Eu && (uint8_t)(*len + 1u) < cap) {
        buf[(*len)++] = (char)key; buf[*len] = 0; return 1u;
    }
    return 0u;
}

static void cmd_paste_clip(void) __attribute__((noinline));
static void cmd_paste_clip(void) {
    char b[20]; uint8_t n = clip_get_buf(b, sizeof(b));
    for (uint8_t i = 0; i < n && cmd_in_len + 1u < CMD_IN_MAX; i++)
        if (b[i] >= 0x20 && b[i] <= 0x7E) cmd_in[cmd_in_len++] = b[i];
    cmd_in[cmd_in_len] = 0;
    if (term80_active == 1u) term80_format_prompt(); else mark_cmd_prompt_dirty();
}

static void cmd_hist_push(const char *s) __attribute__((noinline));
static void cmd_hist_push(const char *s) {
    cmd_hist_pos = 0xFFu;
    const char *p = s;
    while (*p == ' ') p++;
    if (!*p) return;
    if (cmd_hist_cnt) {
        char *prev = (char *)(rx_buf + 128u);
        uint8_t last = (uint8_t)((cmd_hist_head - 1u) & (CMD_HIST_MAX - 1u));
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(CMD_HIST_SPI + ((uint16_t)last << 6)), prev, CMD_IN_MAX);
        prev[CMD_IN_MAX - 1u] = 0;
        if (strcmp(prev, s) == 0) return;
    }
    UosSpiWrite(DOC_SPI_BANK, (uint16_t)(CMD_HIST_SPI + ((uint16_t)cmd_hist_head << 6)), s, CMD_IN_MAX);
    cmd_hist_head = (uint8_t)((cmd_hist_head + 1u) & (CMD_HIST_MAX - 1u));
    if (cmd_hist_cnt < CMD_HIST_MAX) cmd_hist_cnt++;
}

static void cmd_hist_step(uint8_t down) __attribute__((noinline));
static void cmd_hist_step(uint8_t down) {
    if (!cmd_hist_cnt) return;
    if (!down) {
        if (cmd_hist_pos == 0xFFu) cmd_hist_pos = 0u;
        else if ((uint8_t)(cmd_hist_pos + 1u) < cmd_hist_cnt) cmd_hist_pos++;
        else return;
    } else {
        if (cmd_hist_pos == 0xFFu) return;
        if (cmd_hist_pos == 0u) {
            cmd_hist_pos = 0xFFu;
            cmd_in_len = 0u; cmd_in[0] = 0;
            goto refresh;
        }
        cmd_hist_pos--;
    }
    {
        uint8_t slot = (uint8_t)((cmd_hist_head - 1u - cmd_hist_pos) & (CMD_HIST_MAX - 1u));
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(CMD_HIST_SPI + ((uint16_t)slot << 6)), cmd_in, CMD_IN_MAX);
        cmd_in[CMD_IN_MAX - 1u] = 0;
        cmd_in_len = (uint8_t)strlen(cmd_in);
    }
refresh:
    if (term80_active) term80_format_prompt(); else mark_cmd_prompt_dirty();
}

static uint8_t ci_pfx_ram(const char *cand, const char *pfx, uint8_t n) __attribute__((noinline));
static uint8_t ci_pfx_ram(const char *cand, const char *pfx, uint8_t n) {
    while (n--) {
        uint8_t a = (uint8_t)*cand++, b = (uint8_t)*pfx++;
        if (a >= 'A' && a <= 'Z') a = (uint8_t)(a + 32u);
        if (b >= 'A' && b <= 'Z') b = (uint8_t)(b + 32u);
        if (a != b) return 0u;
    }
    return 1u;
}

static void cmd_tab_complete(void) __attribute__((noinline));
static void cmd_tab_complete(void) {
    uint8_t ts = cmd_in_len;
    while (ts > 0u && cmd_in[ts - 1u] != ' ') ts--;
    uint8_t plen = (uint8_t)(cmd_in_len - ts);
    if (!plen) return;
    char hit[15]; hit[0] = 0;
    if (ts == 0u) {
        PGM_P p = cmds_pgm;
        while (pgm_read_byte(p)) {
            strncpy_P(hit, p, 14u); hit[14] = 0;
            if (ci_pfx_ram(hit, cmd_in, plen)) break;
            hit[0] = 0;
            while (pgm_read_byte(p++)) {}
        }
    }
    if (!hit[0]) {
        for (uint8_t j = 0u; j < fs_count; j++) {
            FsEntry e; fs_read_entry(j, &e);
            if (ci_pfx_ram(e.name, cmd_in + ts, plen)) { strncpy(hit, e.name, 14u); hit[14] = 0; break; }
        }
    }
    if (!hit[0]) return;
    uint8_t hl = (uint8_t)strlen(hit);
    if ((uint8_t)(ts + hl) >= CMD_IN_MAX) hl = (uint8_t)(CMD_IN_MAX - 1u - ts);
    memcpy(cmd_in + ts, hit, hl);
    cmd_in_len = (uint8_t)(ts + hl);
    cmd_in[cmd_in_len] = 0;
    if (term80_active) term80_format_prompt(); else mark_cmd_prompt_dirty();
}

static void handle_key(uint8_t key, uint8_t mods) __attribute__((noinline));
static void cmd_submit_input(void) __attribute__((noinline));
static void cmd_submit_input(void) {
    char rb[CMD_IN_MAX]; memcpy(rb, cmd_in, CMD_IN_MAX);
    cmd_in_len = 0; cmd_in[0] = 0;
    cmd_hist_push(rb);
    cmd_execute(rb);
}

static void music_toggle_play(void) {
    music_playing ^= 1u; uos_coproc_music_play = music_playing;
    if (radio_mode) { if (music_playing) radio_open_stream(); else radio_close_stream(); }
}

static void music_step_track(uint8_t next) {
    uint8_t max_t = radio_mode ? RADIO_NUM_STATIONS : MUSIC_NUM_TRACKS;
    if (next) { if (++music_track >= max_t) music_track = 0u; }
    else      { music_track = music_track ? (uint8_t)(music_track - 1u) : (uint8_t)(max_t - 1u); }
    music_step = 0; music_tick = 0; uos_coproc_music_trk = music_track;
    if (radio_mode && radio_stream_ok == 2u) radio_send_preset();
}

static void handle_key(uint8_t key, uint8_t mods) {
    if (key == 0u) return;
    uos_coproc_last_key = key;
    uos_coproc_key_cnt++;

    if (dlg_open) {
        if (key == UOS_KEY_ESC) { close_uze_dialog(); return; }
        if (key == UOS_KEY_ENTER) { confirm_uze_dialog(); return; }
        if (key == ' ') { dlg_dont_remind ^= 1u; mark_dlg_dirty(); }
        return;
    }

    if (term80_active == 2u) {
        if (key == UOS_KEY_ESC) { term80_exit(); uapp_mode = UAPP_MODE_Z80_SHELL; mark_win_dirty(APP_UAPP); return; }
        uint8_t lk2 = (key >= 'A' && key <= 'Z') ? (uint8_t)(key + 32u) : key;
        if ((mods & UOS_MOD_CTRL) && lk2 >= 'a' && lk2 <= 'z') key = (uint8_t)(lk2 - 'a' + 1u);
        (void)uapp_step_vm_gui(UosCursorX(), UosCursorY(), key, 0u, 0u);
        return;
    }
    if (term80_active == 1u && key == UOS_KEY_ESC) { term80_exit(); return; }

    if (key == UOS_KEY_ESC) {
        if (ctx_open) close_ctx_menu();
        else if (start_open) close_start_menu();
        else open_start_menu(0);
        return;
    }
    if (start_open) {
        if (key == UOS_KEY_UP || key == UOS_KEY_DOWN) {
            uint8_t dn = (uint8_t)(key == UOS_KEY_DOWN);
            if (start_sub >= 0 && sub_hover >= 0) {
                int8_t cnt = (int8_t)sub_cnt_at((uint8_t)start_sub);
                sub_hover = dn ? ((sub_hover + 1 >= cnt) ? 0 : (int8_t)(sub_hover + 1))
                               : ((sub_hover <= 0) ? (int8_t)(cnt - 1) : (int8_t)(sub_hover - 1));
            } else {
                int8_t cur = (start_hover < 0) ? 0 : start_hover;
                start_hover = dn ? ((cur >= 5) ? 0 : (int8_t)(cur + 1)) : ((cur <= 0) ? 5 : (int8_t)(cur - 1));
                start_sub = (start_hover < 4) ? start_hover : -1;
                sub_hover = -1;
            }
            mark_start_menu_dirty();
        } else if (key == UOS_KEY_RIGHT && start_hover >= 0 && start_hover < 4) {
            start_sub = start_hover; sub_hover = 0; mark_start_menu_dirty();
        } else if (key == UOS_KEY_LEFT && start_sub >= 0) {
            sub_hover = -1; start_sub = -1; mark_start_menu_dirty();
        } else if (key == UOS_KEY_ENTER) {
            if (start_sub >= 0 && sub_hover >= 0) {
                uint8_t c = (uint8_t)start_sub, s = (uint8_t)sub_hover;
                close_start_menu(); launch_sub_item(c, s);
            } else if (start_hover >= 0 && start_hover < 4) {
                start_sub = start_hover; sub_hover = 0; mark_start_menu_dirty();
            } else if (start_hover == 4) { close_start_menu(); cascade_windows(); }
            else if (start_hover == 5) { close_start_menu(); save_all_to_flash(); }
        }
        return;
    }
    if (key == UOS_KEY_PRTSC) { capture_screenshot(); return; }
    if (ra_active && key == UOS_KEY_ESC && (mods & UOS_MOD_SHIFT)) {
        ra_set_mode(0u); mark_dirty_taskbar(); return;
    }
    if (((mods & UOS_MOD_CTRL) && key == ' ') ||
        ((mods & UOS_MOD_WIN) && (key == 'r' || key == 'R'))) {
        start_open = 0; launch_unpk_app(PSTR("LAUNCH"));
        return;
    }
    if (key >= UOS_KEY_F1 && key <= UOS_KEY_F5) {
        start_open = 0; open_or_focus_win((uint8_t)(key - UOS_KEY_F1));
        return;
    }
    if (key == UOS_KEY_F6 || ((mods & (UOS_MOD_CTRL | UOS_MOD_ALT)) && key == UOS_KEY_TAB)) {
        if (term80_active == 1u) term80_exit();
        start_open = 0; cycle_open_window();
        return;
    }

    uint8_t top = top_visible_win();
    if (top == 0xFFu) return;
    uint8_t lk = (key >= 'A' && key <= 'Z') ? (uint8_t)(key + 32u) : key;

    if (top == APP_FILES) {
        if (key == UOS_KEY_UP && files_sel > 0u) {
            files_sel--;
            if (files_sel < files_scroll) files_scroll = files_sel;
            mark_files_list_dirty();
        } else if (key == UOS_KEY_DOWN && files_sel + 1u < fs_count) {
            files_sel++;
            if (files_sel >= files_scroll + 6u) files_scroll = (uint8_t)(files_sel - 5u);
            mark_files_list_dirty();
        } else if (key == UOS_KEY_ENTER) {
            open_fs_entry(files_sel);
        }
    } else if (top == APP_CMD || term80_active == 1u) {
        if ((mods & UOS_MOD_CTRL) && lk == 'c') {
            clip_set_buf(cmd_in, cmd_in_len);
        } else if ((mods & UOS_MOD_CTRL) && lk == 'v') {
            cmd_paste_clip();
        } else if (key == UOS_KEY_TAB) {
            cmd_tab_complete();
        } else if (key == UOS_KEY_UP || key == UOS_KEY_DOWN) {
            uint8_t dn = (uint8_t)(key == UOS_KEY_DOWN);
            if (!term80_active && (mods & UOS_MOD_SHIFT)) {
                if (!dn && cmd_scroll > 0u) { cmd_scroll--; mark_cmd_body_dirty(); }
                else if (dn && (uint8_t)(cmd_scroll + 8u) < cmd_line_cnt) { cmd_scroll++; mark_cmd_body_dirty(); }
            } else {
                cmd_hist_step(dn);
            }
        } else {
            uint8_t r = key_edit_line(key, cmd_in, &cmd_in_len, CMD_IN_MAX);
            if (r == 2u) cmd_submit_input();
            else if (r == 1u) { if (term80_active) term80_format_prompt(); else mark_cmd_prompt_dirty(); }
        }
    } else if (top == APP_UAPP && uapp_mode == UAPP_MODE_VM_GUI) {
        uint8_t vk = key;
        if ((mods & UOS_MOD_CTRL) && lk >= 'a' && lk <= 'z') vk = (uint8_t)(lk - 'a' + 1u);
        uapp_gui_key = vk; mark_win_sub(APP_UAPP, 4, 16, 0, 0);
    } else if (top == APP_UAPP && uapp_mode == UAPP_MODE_Z80_SHELL) {
        uint8_t r = key_edit_line(key, uapp_in, &uapp_in_len, sizeof(uapp_in));
        if (r == 2u) { char rb[22]; memcpy(rb, uapp_in, sizeof(rb)); uapp_in_len = 0; uapp_in[0] = 0; z80_execute_cmd(rb); }
        else if (r == 1u) mark_win_dirty(APP_UAPP);
    }
}

static uint8_t hit_scrollbar(int16_t px, int16_t wx1, uint8_t uy, uint8_t y0, uint8_t y1,
                             uint8_t vis, uint8_t cnt, uint8_t *scroll) __attribute__((noinline));
static uint8_t hit_scrollbar(int16_t px, int16_t wx1, uint8_t uy, uint8_t y0, uint8_t y1,
                             uint8_t vis, uint8_t cnt, uint8_t *scroll) {
    if (px < wx1 - 16 || uy < y0 || uy >= y1) return 0u;
    if (uy < (uint8_t)((uint16_t)(y0 + y1) >> 1)) { if (*scroll > 0u) (*scroll)--; }
    else if ((uint8_t)(*scroll + vis) < cnt) (*scroll)++;
    return 1u;
}

/* =========================================================================
 * Pointer & App Event Routing
 * ========================================================================= */
static void ctx_exec_item(uint8_t kind, uint8_t idx) __attribute__((noinline));
static void ctx_exec_item(uint8_t kind, uint8_t idx) {
    sfx_play(SFX_CLICK);
    if (kind == 1u && idx == 1u) { edit_open_entry(NULL); return; }
    if (kind == 1u) { /* Desktop: Refresh, New File, Cascade, Scr Svr, Control */
        if (idx == 0u) mark_dirty_all();
        else if (idx == 2u) cascade_windows();
        else if (idx == 3u) launch_unpk_app(PSTR("SAVER"));
        else if (idx == 4u) open_or_focus_win(APP_CTRL);
    } else if (kind == 2u) { /* Files: Open, Edit, Hex View, Delete, Pin Desk */
        if (idx == 0u) open_fs_entry(files_sel);
        else if (files_sel < fs_count) {
            FsEntry e; fs_read_entry(files_sel, &e);
            if (idx == 1u) edit_open_entry(&e);
            else if (idx == 2u) { open_or_focus_win(APP_CMD); cmd_do_view(e.name, 1u); mark_cmd_body_dirty(); }
            else if (idx == 3u) {
                if ((e.target & 0x80u) && unfs_delete(e.name)) unfs_refresh_if_open();
                else sfx_play(SFX_ERR);
            } else if (idx == 4u) {
                char nm[10]; uint8_t k = 0u;
                while (e.name[k] && e.name[k] != '.' && k < 9u) { nm[k] = e.name[k]; k++; }
                nm[k] = 0;
                if (nm[0]) { desk_pin_set(5u, nm); mark_dirty_rect(0, 0, 40, UZEOS_TASKBAR_Y); }
            }
        }
    }
}

static int8_t ctx_hit_item(int16_t px, uint8_t py) __attribute__((noinline));
static int8_t ctx_hit_item(int16_t px, uint8_t py) {
    return in_box(px, py, (int16_t)(ctx_x + 3), (uint8_t)(ctx_y + 3u), CTX_W - 6, CTX_ITEMS * 11u)
         ? (int8_t)div_u8((uint8_t)(py - (ctx_y + 3u)), 11u) : -1;
}

static int8_t sub_hit_item(int16_t px, uint8_t py) __attribute__((noinline));
static int8_t sub_hit_item(int16_t px, uint8_t py) {
    if (start_sub < 0 || start_sub >= 4) return -1;
    uint8_t cat = (uint8_t)start_sub, cnt = sub_cnt_at(cat);
    uint8_t sy = (uint8_t)(sub_menu_y(cat) + 3u);
    return in_box(px, py, SUB_X, sy, SUB_W, (uint8_t)(cnt * SUB_ITEM_H))
         ? (int8_t)div_u8((uint8_t)(py - sy), SUB_ITEM_H) : -1;
}

static void handle_pointer(const UosPointerInput *p) __attribute__((noinline));
static void handle_pointer(const UosPointerInput *p) {
    int16_t px = UosCursorX();
    uint8_t py = (uint8_t)UosCursorY();
    uint8_t pressed_a = (uint8_t)(p->pressed & UOS_POINTER_PRIMARY);
    uint8_t pressed_b = (uint8_t)(p->pressed & UOS_POINTER_SECONDARY);
    uint8_t held_a    = (uint8_t)(p->buttons & UOS_POINTER_PRIMARY);

    if (p->source != UOS_INPUT_NONE) uos_coproc_input_src = p->source;
    if (p->dx || p->dy || p->pressed || p->raw_pressed || p->key) {
        idle_sec = 0u;
        if (saver_auto) {
            saver_auto = 0u;
            close_or_min_win(APP_UAPP, 1u);
            mark_dirty_all();
            UosCursorShow();
            return;
        }
    }
    if (p->key != 0u) handle_key(p->key, UosPs2Modifiers());

    if (p->raw_pressed & BTN_START) {
        if (start_open) close_start_menu();
        else open_start_menu(-1);
        return;
    }
    if (p->raw_pressed & BTN_SELECT) {
        start_open = 0; cycle_open_window();
        return;
    }

    /* Active Drag: Window Move, Resize, or Continuous Freehand Paint! */
    if (drag_mode != DRAG_NONE) {
        uint8_t id = top_visible_win();
        if (!held_a || id == 0xFFu) {
            if (drag_outlined) {
                drag_xor();
                drag_outlined = 0u;
                if (!held_a && id != 0xFFu && (drag_mode == DRAG_MOVE || drag_mode == DRAG_RESIZE)) {
                    WmWindow *w = &wins[id];
                    /* Edge Snapping on drag release: Left/Right=Half-Screen, Top=Maximize */
                    if (drag_mode == DRAG_MOVE && !dlg_open && !start_open && !term80_active) {
                        uint8_t sm = (drag_rx <= 2) ? 1u :
                                     (drag_rx + (int16_t)drag_rw >= UZEOS_SCREEN_W - 2) ? 2u :
                                     (drag_ry <= 2u && !(w->flags & WIN_MAX)) ? 3u : 0u;
                        if (sm) { set_win_snap(id, sm); drag_mode = DRAG_NONE; return; }
                    }
                    if (drag_rx != w->x || drag_ry != w->y || drag_rw != w->w || drag_rh != w->h) {
                        if (drag_mode == DRAG_MOVE) w->flags &= (uint8_t)~WIN_SNAP;
                        if (streaming) {
                            mark_dirty_rect((int16_t)(stream_bx0 << 2), stream_y,
                                            (uint16_t)((stream_bx1 - stream_bx0) << 2),
                                            (uint8_t)(stream_y_end - stream_y));
                            streaming = 0u;
                        }
                        mark_win_dirty(id);
                        w->x = drag_rx; w->y = drag_ry; w->w = drag_rw; w->h = drag_rh;
                        mark_win_dirty(id);
                    }
                }
            }
            drag_mode = DRAG_NONE;
            return;
        }
        WmWindow *w = &wins[id];
        if (drag_mode == DRAG_APP && id == APP_UAPP && uapp_mode == UAPP_MODE_VM_GUI &&
            uapp_gui_kind == UAPP_KIND_VM_APP) {
            int16_t rx = (int16_t)(px - w->x), ry = (int16_t)py - (int16_t)w->y;
            if (rx >= 4 && rx < (int16_t)w->w - 4 && ry >= 16 && ry < (int16_t)w->h - 4 &&
                ((uint8_t)rx != uapp_gui_mx || (uint8_t)ry != uapp_gui_my)) {
                uapp_gui_mx = (uint8_t)rx; uapp_gui_my = (uint8_t)ry; uapp_gui_mbtn = 4u;
                mark_win_sub(APP_UAPP, 4, 16, 0, 0);
            }
        } else if (drag_mode == DRAG_MOVE) {
            uint16_t mw = (w->flags & WIN_SNAP) ? (uint16_t)w->rw : w->w;
            uint8_t  mh = (w->flags & WIN_SNAP) ? w->rh : w->h;
            int16_t nx = (int16_t)(px - drag_ox), ny = (int16_t)py - (int16_t)drag_oy;
            if (nx < 0) nx = 0; if (ny < 0) ny = 0;
            if (nx + (int16_t)mw > UZEOS_SCREEN_W) nx = (int16_t)(UZEOS_SCREEN_W - (int16_t)mw);
            if (ny + (int16_t)mh > UZEOS_TASKBAR_Y) ny = (int16_t)(UZEOS_TASKBAR_Y - mh);
            drag_update(nx, (uint8_t)ny, mw, mh);
        } else if (drag_mode == DRAG_RESIZE) {
            int16_t nw = (int16_t)(px - w->x + 3), nh = (int16_t)py - (int16_t)w->y + 3;
            if (nw < (int16_t)w->min_w) nw = (int16_t)w->min_w;
            if (nh < (int16_t)w->min_h) nh = (int16_t)w->min_h;
            if (w->x + nw > UZEOS_SCREEN_W) nw = (int16_t)(UZEOS_SCREEN_W - w->x);
            if (w->y + nh > UZEOS_TASKBAR_Y) nh = (int16_t)(UZEOS_TASKBAR_Y - w->y);
            drag_update(w->x, w->y, (uint16_t)nw, (uint8_t)nh);
        }
        return;
    }

    if (term80_active == 2u) {
        uint8_t dp = (uint8_t)((p->raw_pressed >> 4) & 0x0Fu);
        if (dp) { (void)uapp_step_vm_gui(px, py, 0u, dp, 0u); return; }
    }

    /* Hover tracking for Windows-style cascading Start Menu & submenus */
    if (start_open && !pressed_a && !pressed_b) {
        int8_t nh = start_hover, ns = start_sub, nsh = sub_hover;
        if (in_box(px, py, START_X + 15, START_Y + 4, START_W - 17, START_H - 8)) {
            uint8_t ry = (uint8_t)(py - (START_Y + 4u));
            if (ry < 52u) { nh = (int8_t)div_u8(ry, 13u); ns = nh; nsh = -1; }
            else if (ry >= 60u && ry < 86u) { nh = (int8_t)(4u + div_u8((uint8_t)(ry - 60u), 13u)); ns = -1; nsh = -1; }
        } else if (start_sub >= 0) {
            nsh = sub_hit_item(px, py);
        }
        if (nh != start_hover || ns != start_sub || nsh != sub_hover) {
            start_hover = nh; start_sub = ns; sub_hover = nsh;
            mark_start_menu_dirty();
        }
    }
    if (ctx_open && !pressed_a && !pressed_b) {
        int8_t ch = ctx_hit_item(px, py);
        if (ch != ctx_hover) { ctx_hover = ch; mark_ctx_dirty(); }
    }

    if (!pressed_a && !pressed_b) return;

    /* 0a. Right-Click Context Menu click/dismiss */
    if (ctx_open) {
        if (pressed_a && in_box(px, py, ctx_x, ctx_y, CTX_W, CTX_H)) {
            uint8_t k = ctx_open;
            int8_t it = ctx_hit_item(px, py);
            close_ctx_menu();
            if (it >= 0) ctx_exec_item(k, (uint8_t)it);
            return;
        }
        close_ctx_menu();
        if (pressed_a) return;
    }

    /* 0. Modal .UZE Dialog */
    if (dlg_open) {
        if (pressed_a) {
            if (in_box(px, py, DLG_X + DLG_W - 12, DLG_Y + 2, 12, 12)) close_uze_dialog();
            else if (in_box(px, py, DLG_X + 10, DLG_Y + 58, 140, 16)) { dlg_dont_remind ^= 1u; mark_dlg_dirty(); }
            else if (in_box(px, py, DLG_X + 38, DLG_Y + 78, 54, 16)) confirm_uze_dialog();
            else if (in_box(px, py, DLG_X + 104, DLG_Y + 78, 60, 16)) close_uze_dialog();
        }
        return;
    }

    /* 0a2. On-Screen Virtual Keyboard click intercept (works in ALL apps & term80!) */
    if (osk_open && pressed_a && in_box(px, py, OSK_X, OSK_Y, OSK_W, OSK_H)) {
        uint8_t col = (px >= OSK_X + 4) ? div_u8((uint8_t)(px - (OSK_X + 4)), 20u) : 0u;
        uint8_t row = (py >= OSK_Y + 3u) ? div_u8((uint8_t)(py - (OSK_Y + 3u)), 12u) : 0u;
        if (col < 12u && row < 4u) {
            uint8_t ch = osk_key_at((uint8_t)(row * 12u + col));
            sfx_play(SFX_CLICK);
            if (ch == 0x01u) { osk_shift ^= 1u; mark_dirty_rect(OSK_X, OSK_Y, OSK_W, OSK_H); }
            else if (ch == 0x1Bu) { osk_toggle(); }
            else { handle_key(ch, osk_shift ? UOS_MOD_SHIFT : 0u); }
        }
        return;
    }

    /* 0b. Split-Screen 80-Column Titlebar & Body Clicks (CMD or UAPP) */
    if (term80_active && (pressed_a || pressed_b)) {
        uint8_t is_app = (uint8_t)(term80_active == 2u);
        if (pressed_a && py < TERM80_Y0 && (!is_app || term80_y0 == TERM80_Y0)) {
            if (px >= 250) {
                uint8_t wid = is_app ? APP_UAPP : APP_CMD;
                term80_exit();
                if (is_app && px >= 262) uapp_mode = UAPP_MODE_Z80_SHELL;
                if (px >= 274) wins[wid].flags &= (uint8_t)~WIN_OPEN;
                else if (px < 262) wins[wid].flags |= WIN_MIN;
                mark_dirty_all();
            }
            return;
        }
        if (py >= term80_y0 && py < term80_y1) {
            if (is_app) (void)uapp_step_vm_gui(px, py, 0u, pressed_b ? 32u : 16u, 0u);
            else if (pressed_a && cmd_in_len > 0u) cmd_submit_input();
            return;
        }
        if (pressed_a && py >= UZEOS_TASKBAR_Y) term80_exit();
    }

    /* 1. Taskbar */
    if (pressed_a && py >= UZEOS_TASKBAR_Y) {
        if (px < 41) {
            if (start_open) close_start_menu();
            else open_start_menu(-1);
            return;
        }
        if (start_open) close_start_menu();
        if (px >= 177 && px < 200) { launch_unpk_app(PSTR("WEATHER")); return; }
        if (px >= 201 && px < 221) { osk_toggle(); return; }
        if (px >= 222 && px < 243) {
            net_unread = 0u; mark_dirty_taskbar();
            launch_unpk_app(ra_active ? PSTR("VNC") : (mail_unread ? PSTR("UZEMAIL") : PSTR("LIVE")));
            return;
        }
        if (px >= 244) { launch_unpk_app(PSTR("CLOCK")); return; }
        uint8_t tab_w = taskbar_tab_w();
        int16_t bx = 43;
        for (uint8_t i = 0; i < NUM_WINS && bx + (int16_t)tab_w <= 176; i++) {
            if (!(wins[i].flags & WIN_OPEN)) continue;
            if (px >= bx && px < bx + (int16_t)tab_w) {
                if (i == top_visible_win()) { mark_win_dirty(i); wins[i].flags |= WIN_MIN; mark_dirty_taskbar(); }
                else open_or_focus_win(i);
                return;
            }
            bx = (int16_t)(bx + (int16_t)tab_w);
        }
        return;
    }

    /* 2. Cascading Start Menu & Active Submenu Flyout */
    if (pressed_a && start_open) {
        int8_t sel = sub_hit_item(px, py);
        if (sel >= 0) {
            uint8_t cat = (uint8_t)start_sub;
            close_start_menu();
            launch_sub_item(cat, (uint8_t)sel);
            return;
        }
        if (in_box(px, py, START_X, START_Y, START_W, START_H)) {
            int8_t ry = (int8_t)(py - (START_Y + 4u));
            if (ry >= 0 && ry < 52) {
                start_sub = (int8_t)div_u8((uint8_t)ry, 13u); start_hover = start_sub; sub_hover = -1;
                mark_start_menu_dirty();
            } else if (ry >= 60 && ry < 73) {
                close_start_menu(); cascade_windows();
            } else if (ry >= 73 && ry < 86) {
                close_start_menu(); save_all_to_flash();
            }
            return;
        }
        close_start_menu();
    } else if (start_open) {
        close_start_menu();
    }

    /* 3. Windows hit-test (top -> bottom) */
    for (int8_t zi = (int8_t)(NUM_WINS - 1); zi >= 0; zi--) {
        uint8_t id = zorder[zi];
        WmWindow *w = &wins[id];
        int16_t wx1 = (int16_t)(w->x + (int16_t)w->w);
        if (!(w->flags & WIN_OPEN) || (w->flags & WIN_MIN)) continue;
        if (px < w->x || px >= wx1 || py < w->y || py >= (uint8_t)(w->y + w->h)) continue;

        if (id != top_visible_win()) raise_window(id);

        uint8_t ux = (uint8_t)(px - w->x), uy = (uint8_t)(py - w->y);
        uint8_t wh8 = w->h;

        if (pressed_a && uy < 14u) {
            if (px >= wx1 - 13) close_or_min_win(id, 1u);
            else if (px >= wx1 - 23) toggle_max_win(id);
            else if (px >= wx1 - 33) close_or_min_win(id, 0u);
            else if (!(w->flags & WIN_MAX)) {
                drag_ox = (int16_t)(px - w->x); drag_oy = uy;
                drag_begin(DRAG_MOVE, w);
            }
            return;
        }
        if (pressed_a && !(w->flags & WIN_MAX) &&
            px >= wx1 - 10 && uy >= (uint8_t)(wh8 - 10u)) {
            drag_begin(DRAG_RESIZE, w);
            return;
        }

        if (id == APP_FILES) {
            if (uy >= 29u && uy < 101u && (pressed_b || !hit_scrollbar(px, wx1, uy, 28u, 102u, 6u, fs_count, &files_scroll))) {
                uint8_t idx = (uint8_t)(files_scroll + div_u8((uint8_t)(uy - 29u), 12u));
                if (idx < fs_count) {
                    if (pressed_a && idx == files_sel) open_fs_entry(idx);
                    else if (idx != files_sel) { files_sel = idx; mark_files_list_dirty(); }
                }
                if (pressed_b) open_ctx_menu(2u, px, py);
            } else if (pressed_b) {
                open_ctx_menu(2u, px, py);
            } else if (pressed_a) {
                if (uy >= 28u && uy < 102u && px >= wx1 - 16) {
                    mark_files_list_dirty();
                } else if (uy >= (uint8_t)(wh8 - 20u)) {
                    int8_t b = hit_btn_bar(ux, btns_files_pgm, 3u);
                    if (b == 0) open_fs_entry(files_sel);
                    else if (b == 1 || b == 2) {
                        if (b == 1) sd_load_root(); else { fs_drive_unfs = 1u; unfs_list_to_files(); }
                        mark_win_dirty(APP_FILES);
                    }
                }
            }
        } else if (id == APP_CMD && pressed_a) {
            if (hit_scrollbar(px, wx1, uy, 17u, 105u, 8u, cmd_line_cnt, &cmd_scroll)) {
                mark_cmd_body_dirty();
            } else if (uy >= 92u && uy < 105u && cmd_in_len > 0u) {
                cmd_submit_input();
            } else if (uy >= 107u && uy < 122u) {
                int8_t b = hit_btn_bar(ux, btns_cmd_pgm, 5u);
                if (b >= 0 && b < 4) {
                    char qcmd[8]; strncpy_P(qcmd, btns_cmd_pgm[b].lbl, 7u); qcmd[7] = 0;
                    cmd_execute(qcmd);
                } else if (b == 4) {
                    cmd_paste_clip();
                }
            }
        } else if (id == APP_UAPP && uapp_mode == UAPP_MODE_VM_GUI && (pressed_a || pressed_b)) {
            if (uapp_gui_kind == UAPP_KIND_VM_APP) {
                uapp_gui_mx = ux; uapp_gui_my = uy;
                uapp_gui_mbtn = (uint8_t)((pressed_a ? 1u : 0u) | (pressed_b ? 2u : 0u));
                if (pressed_a) drag_mode = DRAG_APP;
            } else if (pressed_b) { uapp_gui_pad = 16u; }
            else if (uy < 29u) { uapp_gui_pad = (ux < 93u) ? 32u : 64u; }
            else {
                int16_t dx = (int16_t)ux - 93, dy = (int16_t)uy - 69;
                int16_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy;
                uapp_gui_pad = (ax > ay) ? ((dx < 0) ? 4u : 8u) : ((dy < 0) ? 1u : 2u);
            }
            mark_win_sub(APP_UAPP, 4, 16, 0, 0);
        } else if (id == APP_UAPP && pressed_a && uy >= 17u && uy < 31u) {
            int8_t b = hit_btn_bar(ux, btns_uapp_pgm, 3u);
            if (b == 0) { uapp_init_z80_shell(); mark_win_dirty(APP_UAPP); }
            else if (b == 1) { launch_unpk_app(PSTR("SOKOBAN")); }
            else if (b == 2) { open_or_focus_win(APP_CMD); term80_enter(); }
        }
        return;
    }

    /* 4. Desktop right-click context menu & 16x16 icon clicks */
    if (pressed_b && py < UZEOS_TASKBAR_Y) {
        open_ctx_menu(1u, px, py);
    } else if (pressed_a && px >= 4 && px < 38 && py >= 6u && py < 198u) {
        uint8_t dy = (uint8_t)(py - 6u), i = (uint8_t)(dy >> 5);
        if ((dy & 31u) < 30u && i < NUM_ICONS16) {
            char pnm[10]; desk_pin_get(i, pnm);
            if (ci_eq_P(pnm, PSTR("live"))) { net_unread = 0u; mark_dirty_taskbar(); }
            launch_app_by_name(pnm);
        }
    }
}

/* =========================================================================
 * Asset Upload (Font + Icons) & Coprocessor Boot
 * ========================================================================= */
static uint8_t upload_assets(void) __attribute__((noinline));
static uint8_t upload_assets(void) {
    /* Slot 0: 5x7 font (475 B) & Slot 1: 6 x 16x16 desktop icons (192 B) streamed from UNAS in SPI RAM */
    if (assets_loaded) {
        uapp_upload_spi_slot(SLOT_FONT5X7, COPROC_BUF_RAW, (uint16_t)(ASSET_SPI_ADDR + ASSET_OFF_FONT), 475u, 475u);
        uapp_upload_spi_slot(SLOT_ICONS16, COPROC_BUF_RAW, (uint16_t)(ASSET_SPI_ADDR + ASSET_OFF_ICONS), 192u, 192u);
    }
    return 1;
}

static void flush_spin_10(void) __attribute__((noinline));
static void flush_spin_10(void) { uart_flush_rx(); spin_wait(10u); }

/* Pure binary UzeNet PA7 entry (zero AT commands, matching Barbarian/Megatris):
 * Open-drain PA7 high >=120 ms -> pulse low ~50 ms -> ESP low/high ACK ->
 * assert PA7 low (READY) -> consume 0x7E-framed UN_ENTERED (0x80,'U','N'). */
static uint8_t pa7_enter_once(void) {
    DDRA &= (uint8_t)~_BV(PA7); PORTA &= (uint8_t)~_BV(PA7);
    uint16_t hi = 0u, g = 600u;
    while (hi < 140u) {
        if (!g--) return 0u;
        flush_spin_10();
        if (PINA & _BV(PA7)) hi++; else hi = 0u;
    }
    DDRA |= _BV(PA7);
    spin_wait(560u); /* ~50 ms UM_PULSE (33..90 ms) */
    DDRA &= (uint8_t)~_BV(PA7);
    for (g = 1700u; (PINA & _BV(PA7)) && g--; ) flush_spin_10();
    if (PINA & _BV(PA7)) return 0u;
    for (g = 600u; !(PINA & _BV(PA7)) && g--; ) flush_spin_10();
    if (!(PINA & _BV(PA7))) return 0u;
    spin_wait(40u);
    uart_flush_rx();
    DDRA |= _BV(PA7); /* READY */
    uint8_t st = 0u;
    /* Wait up to ~2.0 s for 0x7E-framed UN_ENTERED (matching un_minimal.c 2000 ms timeout) */
    for (uint8_t outer = 0u; outer < 8u; outer++) {
        for (uint16_t sp = 60000u; sp--; ) {
            for (uint8_t j = 0; j < 20u; j++) {
                if (UCSR0A & _BV(RXC0)) {
                    uint8_t b = UDR0;
                    if (b == 0x7Eu) { if (st == 4u) return 1u; st = 1u; }
                    else if (st == 1u && b == 0x80u) st = 2u;
                    else if (st == 2u && b == 'U')   st = 3u;
                    else if (st == 3u && b == 'N')   st = 4u;
                }
            }
        }
    }
    DDRA &= (uint8_t)~_BV(PA7);
    return 0u;
}

static uint8_t init_coprocessor(void) __attribute__((noinline));
static uint8_t init_coprocessor(void) {
    /* Open-drain only on PA7 (GPIO0) & PD3 (ESP RST); never drive 5V high */
    DDRA &= (uint8_t)~_BV(PA7); PORTA &= (uint8_t)~_BV(PA7);
    DDRD &= (uint8_t)~_BV(PD3); PORTD &= (uint8_t)~_BV(PD3);

    uart_set_9600();

    uint8_t pa7_ok = 0u;
    for (uint8_t attempt = 0; attempt < 6u && !pa7_ok; attempt++) {
        if (attempt == 2u || attempt == 4u) {
            /* Recovery open-drain PD3 reset if ESP was stuck at 894k from a prior session */
            DDRD |= _BV(PD3);
            spin_wait(400u);
            DDRD &= (uint8_t)~_BV(PD3);
            spin_wait(32000u); /* ~2.45 s for ESP-AT + WiFi boot */
        }
        pa7_ok = pa7_enter_once();
    }
    if (!pa7_ok) { uos_coproc_err = 1; return 0; }

    /* Step 1: Clear any stale warm-reset ucp_ctx/fb_pixels, then probe 0xA5 mux @ 9600 bps */
    coproc_tx_hdr(COPROC_CMD_EXIT, (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_NO_ACK), 0u);
    spin_wait(120u);
    uart_flush_rx();
    if (!coproc_ping_try(2u, 3600u)) { uos_coproc_err = 2; return 0; }

    /* Step 2: Switch to 357,955 bps, then probe FRAME_SYNC -> 1,789,772 bps (5x UART!) */
    if (!coproc_switch_baud(357955ul, 4u, 560u)) { uos_coproc_err = 3; return 0; }

    if (coproc_frame_sync_pull(0u, 0u)) {
        uos_coproc_fsync = 1u;
        if (coproc_switch_baud(1789772ul, 0u, 40u)) uos_coproc_fast = 1u;
        else { uart_set_fast(); uart_flush_rx(); }
    }

    if (!upload_assets()) { uos_coproc_err = 4; return 0; }

    /* Defer UMX1 start until a network app/radio opens so boot keeps max ESP8266 heap
     * and avoids un_worker stack pressure on older ESP8266 firmware.
     * Try full 288x216 FB (+ KEEP_PREV for pixel-exact SPAN_RLE / DIRTY_XOR); step down if tight! */
    static const uint8_t try_h[6] PROGMEM = { 216u, 108u, 54u, 36u, 18u, 12u };
    uint8_t fb_ok = 0u;
    for (uint8_t hi = 0u; hi < 6u && !fb_ok; hi++) {
        uint8_t bh = pgm_read_byte(&try_h[hi]);
        coproc_cmd_fb_config_t fc = {
            UZEOS_SCREEN_W, bh, COPROC_FMT_2BPP, 3,
            (uint8_t)(COPROC_FB_FLAG_PACKED_2BPP | (bh == UZEOS_SCREEN_H ? COPROC_FB_FLAG_KEEP_PREV : 0u)),
            0, {0}, {0}, {0}
        };
        if (coproc_send_and_ack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc))) {
            coproc_cmd_fb_read_lines_t rtest = { 0u, 1u, COPROC_FB_PACK_DIRTY_RLE, 0u };
            coproc_tx_frame(COPROC_CMD_FB_READ_LINES, &rtest, sizeof(rtest));
            if (coproc_recv_reply(COPROC_RSP_FB_LINES, 2400u)) {
                fb_band_h = bh; fb_band_idx = (uint8_t)(hi + 1u); fb_ok = 1u;
            }
        }
    }
    if (!fb_ok) { uos_coproc_err = (ucp_rx.hdr.opcode == COPROC_RSP_ERROR) ? 7u : 6u; return 0; }
    /* Runtime probe for GUI acceleration ops (UI_BOX / STIPPLE_RECT / FB_READ_RECT):
     * 0x0 UI_BOX returns ACK on new firmware and ERR_BAD_OPCODE on legacy firmware. */
    coproc_fb_op_ui_box_t uprobe = { COPROC_FB_OP_UI_BOX, 0u, 0, 0, 0u, 0u, 0u, 0u, 0u, 0u };
    uos_coproc_gui_accel = coproc_send_and_ack(COPROC_CMD_FB_DRAW, &uprobe, sizeof(uprobe));
    return 1;
}

static void show_coproc_err_halt(void) __attribute__((noreturn, noinline));
static void show_coproc_err_halt(void) {
    static const uint8_t cfg[3][3] PROGMEM = { { 16u, 12u, 0x55u }, { 32u, 8u, 0xAAu }, { 42u, 8u, 0x55u } };
    uint8_t counts[3] = { uos_coproc_err, ucp_last_rx_err, fb_band_idx };
    for (uint8_t r = 0u; r < 3u; r++) {
        uint8_t y0 = pgm_read_byte(&cfg[r][0]), h = pgm_read_byte(&cfg[r][1]), col = pgm_read_byte(&cfg[r][2]);
        memset(row_buf, 0xFF, sizeof(row_buf));
        for (uint8_t b = 0u; b < counts[r] && b < 10u; b++) memset(row_buf + 4u + b * 6u, col, 3u);
        for (uint16_t a = (uint16_t)y0 * UZEOS_FB_STRIDE;
             a < (uint16_t)(y0 + h) * UZEOS_FB_STRIDE; a += UZEOS_FB_STRIDE) {
            UosSpiWrite(UZEOS_FB_BANK, a, row_buf, UZEOS_FB_STRIDE);
        }
    }
    spi_restore_fast();
    UosAudioInit();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    for (;;) { UosAudioWaitFrame(); UosAudioService(); }
}

static void unos_boot_init(void) __attribute__((noinline));
static void unos_boot_init(void) {
    uint8_t banks;
    DDRC = 0xff; PORTC = 0;
    uzos_hires_r27_hi = 0xFFu;
    uzos_hires_r27_lo = 0xFFu;
    SetRenderingParameters(FIRST_RENDER_LINE, 0);

    /* Put SD card into SPI idle state and deselect PD6 before SPI RAM init
     * (per kernel/spiram.s, an uninitialized SD card can interfere with SPI RAM) */
    spi_restore_fast();
    if (MBFS_HasLoader()) {
        mb_sdc_t sd;
        (void)sd_mount_bl5(&sd);
    }
    /* Init SPI RAM FIRST so SD catalog, docs, Paint, Mines, Chat, Web live in Bank 1 */
    banks = SpiRamInitGetSize();
    /* Force 23LC1024 Sequential Mode (WRMR 0x01, 0x40) for raster scanout */
    PORTA &= (uint8_t)~_BV(PA4);
    (void)spi_xfer(0x01u);
    (void)spi_xfer(0x40u);
    PORTA |= _BV(PA4);
    UosSpiInit();
    while (banks < 2u) { PORTD ^= _BV(PD4); spin_wait(10000u); }

    for (uint16_t a = 0; a < (uint16_t)(UZEOS_SCREEN_H * UZEOS_FB_STRIDE); a += UZEOS_FB_STRIDE) {
        UosSpiWrite(UZEOS_FB_BANK, a, row_buf, UZEOS_FB_STRIDE);
    }
    sd_probe_and_release();
    sd_save_probe();
    uos_coproc_flash_ok = coproc_flash_ok;
    apps_init_spiram();
    desk_pin_reset();
    cmd_clear_log();

    if (!init_coprocessor()) show_coproc_err_halt();

    /* Restore persisted Theme, Wallpaper, Window Positions, Docs & mount UNOSFS */
    if (coproc_flash_ok) {
        (void)prefs_load_flash();
        if (docs_load_flash()) doc_load_slot(0u, "WELCOME.TXT");
        if (canvas_flash_io(0u, FLASH_OFF_WALL, IMG_SPI_ADDR)) img_dirty = 1u;
    }
    (void)fw_clock_sync(clk_tz_hr == 127 ? 0u : COPROC_CLK_FLAG_SET_TZ);
    unfs_mount();
    if (coproc_arena_cap >= 14000ul && img_dirty) img_flush_to_esp();

    UosInputInit();
    uos_coproc_ps2_ok = UosPs2Present();
    uos_coproc_uze_skip = uze_skip_warn;
    UosCursorInit(150, 52);

    uos_coproc_err = 0u;
    mark_dirty_all();
    while (has_dirty && !uos_coproc_err) {
        composite_dirty_on_coproc();
        streaming = 1;
        while (streaming) (void)stream_next_chunk();
    }
    if (uos_coproc_err) show_coproc_err_halt();

    UosCursorShow();
    spi_restore_fast();
    UosAudioInit();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    uos_coproc_ready = 1;
}

int main(void) {
    UosPointerInput pointer;
    if (pgm_read_byte(&unos_v2_rom_id[0]) == 0u) return 0;
    unos_boot_init();

    uint8_t last_fc = uos_audio_frame_counter;
    for (;;) {
        if (uos_audio_frame_counter == last_fc) UosAudioWaitFrame();
        last_fc = uos_audio_frame_counter;
        if (radio_mode && music_playing && sync_phase == 3u) {
            /* Prevent phase-slip limit cycle: always start APU_RENDER at fresh VBlank (sync_phase=0) */
            while (sync_phase == 3u) {}
        }
        uint8_t cur_fc = uos_audio_frame_counter;
        UosAudioService();
        if (vm_defer_inflight) {
            vm_defer_inflight = 0u;
            uint8_t fsr = coproc_frame_sync_pull(0u, 1u);
            if (fsr == 2u) {
                streaming = 1u; stream_y = (uint16_t)fsync_next_strip << 2;
                stream_y_end = UZEOS_SCREEN_H; stream_bx0 = 0u; stream_bx1 = UZEOS_FB_STRIDE;
            } else if (fsr == 1u) {
                uos_coproc_frames++;
            }
        }

        UosInputPoll(&pointer);
        if (ra_active == 2u && (ra_inj_ev & 1u)) {
            ra_inj_ev &= (uint8_t)~1u;
            int16_t rx = (int16_t)((uint16_t)ra_inj_xl | ((uint16_t)(ra_inj_btn & 0x80u) << 1));
            uint8_t rb = (uint8_t)(ra_inj_btn & 3u);
            pointer.dx = (int16_t)(rx - UosCursorX());
            pointer.dy = (int16_t)((int16_t)ra_inj_y - UosCursorY());
            pointer.buttons = rb;
            pointer.pressed = (uint8_t)(rb & (uint8_t)~ra_inj_prev);
            ra_inj_prev = rb;
        }
        UosCursorService(&pointer);
        handle_pointer(&pointer);
        if (ra_active == 2u && (ra_inj_ev & 2u)) {
            ra_inj_ev &= (uint8_t)~2u;
            handle_key(ra_inj_key, ra_inj_mod);
        }
        UosAudioService();
        uint8_t radio_live = (uint8_t)(radio_mode && music_playing);
        if (!uos_spi_video_request) {
            coproc_apu_synth_step();
            if (term80_active == 2u) {
                if (!has_dirty && !streaming && tnet_rx_avail() < 160u) coproc_umx_pump(2u, 0u);
            } else if (umx_started && (web_loading || ra_active || (radio_live && radio_stream_ok < 2u) ||
                       (tnet_conn && !has_dirty && !streaming && tnet_rx_avail() < 160u) ||
                       (!radio_live && (clk_tick & 7u) == 0u))) {
                coproc_umx_pump((web_loading || tnet_conn || ra_active) ? 4u : 2u, radio_live);
            }
            if (ra_active && !has_dirty && !streaming && !(clk_tick & 1u)) {
                fb_send_rows((uint8_t)('a' + ra_active - 1u), ra_y, 4u);
                ra_y = (uint8_t)(ra_y + 4u);
                if (ra_y >= UZEOS_SCREEN_H) ra_y = 0u;
            }
            if (radio_label_dirty) radio_label_dirty = 0u;
            if (net_tb_dirty) { net_tb_dirty = 0u; mark_dirty_taskbar(); }
            if (web_img_dirty) {
                web_img_dirty = 0u;
                if (cur_wallpaper == WP_CUSTOM_IMG) mark_dirty_all();
                else if (uapp_mode == UAPP_MODE_VM_GUI) mark_win_if_vis(APP_UAPP);
            }
            if (net_autorun_pending) {
                net_autorun_pending = 0u;
                if (term80_active) term80_exit();
                uint8_t r = uapp_run_from_spi(UNFS_DATA_SPI, net_rx_fname, NULL);
                if (r >= 2u) uapp_activate(r);
            }
            if (net_cmd_dirty && (!web_loading || (clk_tick & 7u) == 0u)) {
                net_cmd_dirty = 0u;
                uos_coproc_cmd_lines = cmd_line_cnt;
                if (term80_active == 1u) term80_format_prompt();
                else if (!term80_active && (wins[APP_CMD].flags & WIN_OPEN) && !(wins[APP_CMD].flags & WIN_MIN)) mark_cmd_body_dirty();
                if (fs_drive_unfs == 1u && (wins[APP_FILES].flags & WIN_OPEN)) { unfs_list_to_files(); mark_win_dirty(APP_FILES); }
            }
            if (term80_active == 2u && (tnet_rx_avail() || (cur_fc & 7u) == 0u) && !has_dirty && !streaming) {
                (void)uapp_step_vm_gui(0, 0, 0, 0, 0u);
            }
            if (term80_active && !uos_spi_video_request) {
                term80_service(4u);
            }
        }

        if (!has_dirty && !streaming && !dlg_open && !start_open) {
            static uint8_t uapp_tick = 0u;
            uint8_t top = top_visible_win();
            uint8_t cadence = radio_live ? 10u : (uos_coproc_fsync ? 2u : 4u);
            if (top == APP_UAPP && uapp_mode == UAPP_MODE_VM_GUI &&
                ((uapp_gui_want_tick && ++uapp_tick >= cadence) || (tnet_conn && tnet_rx_avail()))) {
                uapp_tick = 0u;
                if (uos_coproc_fsync && fb_band_h == UZEOS_SCREEN_H && !radio_live && !tnet_conn && !uapp_gui_reset) {
                    (void)uapp_step_vm_gui(saver_auto ? 0 : wins[APP_UAPP].x,
                                           saver_auto ? 0 : (int16_t)wins[APP_UAPP].y, 0u, 0u, 3u);
                    vm_defer_inflight = 1u;
                } else {
                    uapp_gui_tick_ev = 1u;
                    if (saver_auto) mark_dirty_all();
                    else mark_win_sub(APP_UAPP, 4, 16, 0, 0);
                }
            }
        }

        if (++clk_tick >= 60u) {
            clk_tick = 0;
            if (++clk_sec >= 60u) {
                clk_sec = 0;
                if (++clk_min >= 60u) { clk_min = 0; if (++clk_hour >= 24u) clk_hour = 0; }
                if (!has_dirty && !streaming && !uos_spi_video_request && fw_clk_ok) (void)fw_clock_sync(0u);
                mark_clock_dirty();
            } else if (!clk_synced && fw_clk_ok && (clk_sec == 15u || clk_sec == 30u || clk_sec == 45u) &&
                       !has_dirty && !streaming && !uos_spi_video_request) {
                if (fw_clock_sync(0u)) mark_clock_dirty();
            }
            if (saver_opt && !saver_auto && !dlg_open && !term80_active && drag_mode == DRAG_NONE) {
                static const uint16_t svr_secs[4] PROGMEM = { 0u, 60u, 180u, 300u };
                if (++idle_sec >= pgm_read_word(&svr_secs[saver_opt])) {
                    close_start_menu(); close_ctx_menu();
                    launch_unpk_app(PSTR("SAVER"));
                    saver_auto = 1u; UosCursorHide(); mark_dirty_all();
                }
            }
        }
        if (!drag_outlined && !has_dirty && !streaming && has_dirty2) {
            dr0 = dr1; dr1.valid = 0u;
        }
        if (!drag_outlined && has_dirty && !streaming && !stream_wait_frame && !uos_spi_video_request) {
            composite_dirty_on_coproc();
            streaming = 1;
        }
        if (streaming && !drag_outlined) {
            uint8_t max_burst = radio_live ? 2u : (uos_coproc_fast ? 10u : 6u);
            for (uint8_t burst = 0; burst < max_burst && streaming && !uos_spi_video_request; burst++) {
                if (radio_live) {
                    /* Run 2-row RLE chunk (~5.3 lines @ 894k) in Top Border >=241, or Bottom Border <=12 */
                    if (sync_phase == 3u && sync_pulse > 12u && sync_pulse < 241u) {
                        if (burst > 0u) break;
                        while (uos_audio_frame_counter == cur_fc &&
                               (uos_spi_video_active || sync_phase != 3u || sync_pulse > 12u)) {}
                        if (uos_audio_frame_counter != cur_fc) break;
                    }
                } else if (burst > 0u && uos_audio_frame_counter != cur_fc) {
                    break;
                }
                if (!stream_next_chunk()) break;
                if (!radio_live) UosAudioService();
            }
        } else if (radio_live && radio_stream_ok == 2u && !has_dirty && !streaming &&
                   (clk_tick & 31u) == 0u && sync_phase == 3u && sync_pulse >= 244u &&
                   !uos_spi_video_request) {
            coproc_umx_pump(1u, 1u);
        }
    }
}
