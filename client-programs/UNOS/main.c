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
    2u, 0u, 0u, 0u
};

/* Telemetry symbols for live automated verification in cuzebox-ex */
volatile uint8_t  uos_coproc_ready;
volatile uint8_t  uos_coproc_err;
volatile uint16_t uos_coproc_frames;
volatile uint16_t uos_coproc_dirty_rows;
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

#define UCP_RX_CAP        512u
#define UCP_TX_CAP        300u
#define UCP_CHUNK_ROWS      4u

/* ESP8266 20 KiB Arena Slot Allocation (total 16,539 B <= 20,480 B!) */
#define SLOT_FONT5X7        0u  /*   475 B */
#define SLOT_ICONS16        1u  /*   192 B (6 x 16x16 1bpp desktop icons) */
#define SLOT_WALLPAPERS     2u  /*   320 B (5 x 8x8 8bpp wallpaper tiles) */
#define SLOT_PAINT          3u  /* 5,376 B (96x56 8bpp live Paint canvas) */
#define SLOT_IMAGE          4u  /* 5,376 B (96x56 8bpp Image Viewer / Mandelbrot) */
#define SLOT_CPU_MEM        5u  /* 1,024 B (Z80 RAM / VM Code) */
#define SLOT_VM_DATA        6u  /*   256 B (VM Data) */

static uint8_t rx_buf[UCP_RX_CAP];
#define tx_buf rx_buf
static uint8_t row_buf[UZEOS_FB_STRIDE];
static ucp_avr_rx_t ucp_rx;
static uint8_t ucp_seq;

/* Forward declarations for included workstation modules */
#define UMX_FLAG_UNREL      0x01u
static void uart_put(void *user, uint8_t b);
static void coproc_tx_frame(uint8_t op, const void *payload, uint16_t len);
static uint8_t coproc_send_and_ack(uint8_t op, const void *payload, uint16_t len);
static uint8_t coproc_recv_reply(uint8_t expect_op, uint32_t max_spins);
static void img_generate_preset(uint8_t idx);
static void snake_reset(uint8_t seed);
static void net_init_defaults(void);
static uint8_t clk_min = 15u, clk_sec = 0u, clk_tick = 0u;

static uint8_t ci_eq_P(const char *s, PGM_P p) __attribute__((noinline));
static uint8_t ci_eq_ram(const char *a, const char *b) __attribute__((noinline));

#include "unos_storage.inc"
#include "unos_paint.inc"
#include "coproc_apps.inc"
#include "unos_extras.inc"
#include "unos_uapp.inc"
#include "unos_fs.inc"
#include "unos_net.inc"

/* =========================================================================
 * 6 Crisp 16x16 1bpp SymbOS Desktop Icons (PROGMEM -> ESP Arena Slot 1)
 * ========================================================================= */
#define NUM_ICONS16 6u
#define ICON_UZE    5u

static const uint8_t icons16_pgm[NUM_ICONS16][32] PROGMEM = {
    { 0x00,0x00, 0x3E,0x00, 0x41,0x00, 0x7F,0xFC, 0x40,0x02, 0x40,0x02, 0x5F,0xFA, 0x40,0x02,
      0x40,0x02, 0x40,0x02, 0x40,0x02, 0x40,0x02, 0x7F,0xFE, 0x00,0x00, 0x00,0x00, 0x00,0x00 },
    { 0x00,0x00, 0x3F,0xE0, 0x20,0x30, 0x20,0x28, 0x2F,0xFC, 0x20,0x04, 0x2F,0xE4, 0x20,0x04,
      0x2F,0xC4, 0x20,0x04, 0x2F,0x84, 0x20,0x04, 0x20,0x04, 0x3F,0xFC, 0x00,0x00, 0x00,0x00 },
    { 0x00,0x00, 0x0F,0xE0, 0x30,0x18, 0x46,0x64, 0x46,0x64, 0x80,0x02, 0x8C,0x32, 0x8C,0x02,
      0x80,0x06, 0x40,0x1C, 0x43,0xE0, 0x3C,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00 },
    { 0x01,0x80, 0x01,0x80, 0x21,0x84, 0x17,0xE8, 0x0F,0xF0, 0x1F,0xF8, 0x7E,0x7E, 0x7E,0x7E,
      0x1F,0xF8, 0x0F,0xF0, 0x17,0xE8, 0x21,0x84, 0x01,0x80, 0x01,0x80, 0x00,0x00, 0x00,0x00 },
    { 0x1F,0xF8, 0x20,0x04, 0x2F,0xF4, 0x28,0x14, 0x2F,0xF4, 0x20,0x04, 0x2D,0xB4, 0x2D,0xB4,
      0x20,0x04, 0x2D,0xB4, 0x2D,0xB4, 0x20,0x04, 0x2D,0xB4, 0x20,0x04, 0x1F,0xF8, 0x00,0x00 },
    { 0x00,0x00, 0x3F,0xFC, 0x40,0x02, 0x5F,0xFA, 0x50,0x0A, 0x54,0x2A, 0x54,0x2A, 0x54,0x2A,
      0x53,0xCA, 0x5F,0xFA, 0x40,0x02, 0x7F,0xFE, 0x2A,0xAC, 0x2A,0xAC, 0x3F,0xFC, 0x00,0x00 }
};

/* =========================================================================
 * Enterprise 128 4+4 Split-Palette Themes (8 Presets + #9 Custom RGB332)
 * ========================================================================= */
#define NUM_PRESET_THEMES 8u
#define THEME_CUSTOM      8u
#define NUM_THEMES        9u

typedef struct {
    char    name[13];
    uint8_t ws[4];
    uint8_t tb[4];
} UnosTheme;

static const UnosTheme themes_pgm[NUM_PRESET_THEMES] PROGMEM = {
    { "EP128 SymbOS", { 0x00, 0xFF, 0xB6, 0x98 }, { 0x00, 0xFF, 0xC8, 0x3F } },
    { "SymbOS Amber", { 0x00, 0x7F, 0x2F, 0x15 }, { 0x00, 0x7F, 0x14, 0x37 } },
    { "Amber CRT",    { 0x00, 0x37, 0x1E, 0x0B }, { 0x00, 0x3F, 0x0B, 0x27 } },
    { "Win95",        { 0x00, 0xFF, 0xAD, 0x90 }, { 0x00, 0xFF, 0xAD, 0xC0 } },
    { "Workbench 2",  { 0x00, 0xFF, 0xAD, 0xD1 }, { 0x00, 0xFF, 0x40, 0x2F } },
    { "Solar Warm",   { 0x00, 0xBF, 0xB6, 0x52 }, { 0x00, 0xBF, 0x49, 0x2F } },
    { "Forest Mint",  { 0x00, 0xFF, 0xBA, 0x18 }, { 0x00, 0xFF, 0x10, 0x3E } },
    { "Cyber Night",  { 0x00, 0xF8, 0x89, 0x40 }, { 0x00, 0xFF, 0x04, 0x3F } }
};
static uint8_t cur_theme = 0u;

static void apply_theme(uint8_t idx) {
    if (idx >= NUM_THEMES) idx = 0u;
    cur_theme = idx;
    uos_coproc_theme = idx;
    for (uint8_t i = 0; i < 4u; i++) {
        uint8_t w = (idx == THEME_CUSTOM) ? custom_ws[i] : pgm_read_byte(&themes_pgm[idx].ws[i]);
        uint8_t t = (idx == THEME_CUSTOM) ? custom_tb[i] : pgm_read_byte(&themes_pgm[idx].tb[i]);
        UosVideoSetPaletteBank(0u, i, w);
        UosVideoSetPaletteBank(1u, i, t);
        if (idx != THEME_CUSTOM) { custom_ws[i] = w; custom_tb[i] = t; }
    }
}

/* =========================================================================
 * Direct High-Speed UART (115200/9600 AT entry -> 1,789,772 bps Coprocessor)
 * ========================================================================= */
static void uart_set_115200(void) {
    UCSR0A = _BV(U2X0); UBRR0H = 0; UBRR0L = 30;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}
static void uart_set_9600(void) {
    UCSR0A = 0; UBRR0H = 0; UBRR0L = 185;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}
static void uart_set_1790k(void) {
    UCSR0A = 0; UBRR0H = 0; UBRR0L = 0;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}
static void uart_put(void *user, uint8_t b) {
    (void)user;
    while (!(UCSR0A & _BV(UDRE0))) {
        if (uos_coproc_ready && (!radio_mode || UosSpiCanStart())) UosAudioService();
    }
    UDR0 = b;
}
static void uart_puts_P(PGM_P s) {
    for (;;) {
        uint8_t c = pgm_read_byte(s++);
        if (!c) break;
        uart_put(NULL, c);
    }
}
static void spin_wait(uint16_t units) __attribute__((noinline));
static void spin_wait(uint16_t units) {
    while (units--) { for (volatile uint8_t i = 0; i < 200u; i++) {} }
}

static void uart_flush_rx(void) { while (UCSR0A & _BV(RXC0)) { volatile uint8_t d = UDR0; (void)d; } }
static uint8_t uart_wait_sub_P(PGM_P needle, uint32_t spins) {
    uint8_t nlen = (uint8_t)strlen_P(needle), m = 0;
    uint8_t first = pgm_read_byte(needle);
    while (spins--) {
        if (UCSR0A & _BV(RXC0)) {
            uint8_t b = UDR0;
            if (b == pgm_read_byte(needle + m)) { if (++m == nlen) return 1; }
            else m = (b == first) ? 1u : 0u;
        }
    }
    return 0;
}
/* Compact NO_CRC frame receiver (saves ~550 B flash vs full CRC8+short parser) */
static uint8_t coproc_recv_reply(uint8_t expect_op, uint32_t max_spins) {
    uint16_t pos = 0u, need = COPROC_HDR_SIZE;
    while (max_spins--) {
        if (UCSR0A & _BV(RXC0)) {
            uint8_t b = UDR0;
            if (pos == 0u && b != COPROC_SYNC_MAGIC) continue;
            if (pos < UCP_RX_CAP) rx_buf[pos] = b;
            pos++;
            if (pos == COPROC_HDR_SIZE) {
                memcpy(&ucp_rx.hdr, rx_buf, COPROC_HDR_SIZE);
                uint8_t ftr = (ucp_rx.hdr.flags & COPROC_FLAG_NO_CRC) ? 0u : 1u;
                if (COPROC_HDR_SIZE + ucp_rx.hdr.length + ftr > UCP_RX_CAP) { pos = 0u; need = COPROC_HDR_SIZE; continue; }
                need = (uint16_t)(COPROC_HDR_SIZE + ucp_rx.hdr.length + ftr);
            }
            if (pos >= need) {
                ucp_rx.buf = rx_buf;
                return (uint8_t)(ucp_rx.hdr.opcode == expect_op);
            }
        } else if (uos_coproc_ready && (!radio_mode || UosSpiCanStart())) {
            UosAudioService();
        }
    }
    return 0;
}
extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

static void coproc_tx_frame(uint8_t op, const void *payload, uint16_t len) __attribute__((noinline));
static void coproc_tx_frame(uint8_t op, const void *payload, uint16_t len) {
    if (uos_coproc_ready) {
        while (uos_spi_video_request || uos_spi_video_active ||
               (sync_phase == 3u && sync_pulse < 236u)) {
            if (!radio_mode || UosSpiCanStart()) UosAudioService();
        }
    }
    uart_put(NULL, COPROC_SYNC_MAGIC);
    uart_put(NULL, op);
    uart_put(NULL, ++ucp_seq);
    uart_put(NULL, COPROC_FLAG_NO_CRC);
    uart_put(NULL, (uint8_t)(len & 0xFFu));
    uart_put(NULL, (uint8_t)(len >> 8));
    const uint8_t *p = (const uint8_t *)payload;
    while (len--) uart_put(NULL, *p++);
}
static uint8_t coproc_send_and_ack(uint8_t op, const void *payload, uint16_t len) {
    coproc_tx_frame(op, payload, len);
    return coproc_recv_reply(COPROC_RSP_ACK, 400000ul);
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
    uint8_t sp = sync_pulse;
    return (uint8_t)(sp >= 236u || (sp <= 12u && sp >= 8u));
}

static inline uint8_t uart_rx_wait(uint8_t *out) {
    uint16_t spins = 3200u;
    while (spins--) {
        if (UCSR0A & _BV(RXC0)) { *out = UDR0; return 1u; }
    }
    return 0u;
}

static uint8_t coproc_umx_io(uint8_t op, uint8_t sid, uint8_t arg0,
                             const void *data, uint16_t len,
                             coproc_rsp_umx_io_t *rsp_out,
                             const uint8_t **rx_data, uint16_t *rx_len) {
    if (len > 250u) len = 250u;
    uint8_t tlen = (uint8_t)(sizeof(coproc_cmd_umx_io_t) + len);
    while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = COPROC_SYNC_SHORT;
    while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = COPROC_CMD_UMX_IO;
    while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = tlen;
    while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = op;
    while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = sid;
    while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = arg0;
    while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = 0u;
    const uint8_t *dp = (const uint8_t *)data;
    for (uint8_t i = 0u; i < (uint8_t)len; i++) {
        while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = dp[i];
    }
    uint8_t b = 0u, op_rx = 0u, plen = 0u;
    for (uint8_t sync = 0u; sync < 16u; sync++) {
        if (!uart_rx_wait(&b)) return 0u;
        if (b == COPROC_SYNC_SHORT) break;
    }
    if (b != COPROC_SYNC_SHORT) return 0u;
    if (!uart_rx_wait(&op_rx) || !uart_rx_wait(&plen)) return 0u;
    for (uint8_t i = 0u; i < plen; i++) {
        if (!uart_rx_wait(&rx_buf[i])) return 0u;
    }
    if (op_rx != COPROC_RSP_UMX_IO || plen < sizeof(coproc_rsp_umx_io_t)) return 0u;
    coproc_rsp_umx_io_t rsp;
    memcpy(&rsp, rx_buf, sizeof(rsp));
    if (rsp_out) *rsp_out = rsp;
    if (rx_data) *rx_data = rx_buf + sizeof(rsp);
    if (rx_len)  *rx_len  = (uint16_t)(plen - sizeof(rsp));
    return (uint8_t)(rsp.status == 0u);
}

static void radio_send_preset(void) {
    char cmd[18];
    strcpy_P(cmd, PSTR("ButtonPlay "));
    cmd[11] = (char)('1' + (music_track % RADIO_NUM_STATIONS));
    cmd[12] = ' ';
    cmd[13] = radio_half_rate ? '2' : '1';
    cmd[14] = 0;
    coproc_rsp_umx_io_t rsp;
    (void)coproc_umx_io(COPROC_UMX_OP_SEND, RADIO_STREAM_ID, UMX_FLAG_UNREL,
                        cmd, 14u, &rsp, NULL, NULL);
}

static void radio_open_stream(void) {
    radio_ring_reset();
    radio_stream_ok = 0u;
    radio_pkts = 0u;
    strcpy_P(radio_label, PSTR("Connecting UMX1..."));
    radio_label_dirty = 1u;
    coproc_rsp_umx_io_t rsp;
    if (coproc_umx_io(COPROC_UMX_OP_POLL, 0u, 0u, NULL, 0u, &rsp, NULL, NULL)) {
        radio_connected = rsp.connected;
        if (radio_connected) {
            char tgt[6];
            strcpy_P(tgt, PSTR("radio"));
            if (coproc_umx_io(COPROC_UMX_OP_OPEN, RADIO_STREAM_ID, UMX_SVC_AUDIO,
                              tgt, 5u, &rsp, NULL, NULL)) {
                radio_stream_ok = 1u;
            }
        }
    }
    uos_coproc_radio_conn    = radio_connected;
    uos_coproc_radio_mode    = radio_mode;
    uos_coproc_radio_half    = radio_half_rate;
    uos_coproc_radio_started = radio_started;
    uos_coproc_radio_pkts    = radio_pkts;
}

static void radio_close_stream(void) {
    if (radio_stream_ok) {
        coproc_rsp_umx_io_t rsp;
        (void)coproc_umx_io(COPROC_UMX_OP_CLOSE, RADIO_STREAM_ID, 0u, NULL, 0u, &rsp, NULL, NULL);
        radio_stream_ok = 0u;
    }
    radio_ring_reset();
    uos_coproc_radio_started = 0u;
}

/* Unified Multi-Stream UMX1 Pump (Radio + Chat/NTP + Web/Gopher/Image) */
static void coproc_umx_pump(uint8_t max_iter, uint8_t radio_live) {
    if (radio_live && max_iter > 1u && radio_stream_ok == 2u && coproc_uart_safe() && ++radio_fb_tick >= 12u) {
        radio_fb_tick = 0u;
        uint8_t fb[3] = { 'B', (uint8_t)(radio_fill & 0xFFu), (uint8_t)(radio_fill >> 8) };
        coproc_rsp_umx_io_t frsp;
        (void)coproc_umx_io(COPROC_UMX_OP_SEND, RADIO_STREAM_ID, UMX_FLAG_UNREL,
                            fb, sizeof(fb), &frsp, NULL, NULL);
    }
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
        if (rsp.ev_type == UMX_TYPE_DATA && plen > 0u) {
            if (rsp.stream_id == RADIO_STREAM_ID && radio_live) {
                radio_on_packet(pdata, plen);
            } else if (rsp.stream_id == CHAT_STREAM_ID) {
                net_on_chat_packet(pdata, plen);
            } else if (rsp.stream_id == WEB_STREAM_ID) {
                net_on_web_packet(pdata, plen);
            }
        } else if (rsp.ev_type == UMX_TYPE_OPEN_OK) {
            if (rsp.stream_id == RADIO_STREAM_ID) {
                radio_stream_ok = 2u;
                radio_send_preset();
                radio_label_dirty = 1u;
            } else if (rsp.stream_id == CHAT_STREAM_ID) {
                chat_stream_ok = 2u;
                uint8_t req = 'T';
                coproc_rsp_umx_io_t trsp;
                (void)coproc_umx_io(COPROC_UMX_OP_SEND, CHAT_STREAM_ID, UMX_FLAG_UNREL,
                                    &req, 1u, &trsp, NULL, NULL);
            } else if (rsp.stream_id == WEB_STREAM_ID) {
                web_stream_ok = 2u;
            }
        } else if (rsp.ev_type == UMX_TYPE_CLOSE || rsp.ev_type == UMX_TYPE_RST) {
            if (rsp.stream_id == RADIO_STREAM_ID) { radio_stream_ok = 0u; radio_label_dirty = 1u; }
            else if (rsp.stream_id == CHAT_STREAM_ID) { chat_stream_ok = 0u; }
            else if (rsp.stream_id == WEB_STREAM_ID)  { web_stream_ok = 0u; web_loading = 0u; }
        }
        if (radio_connected && radio_live && radio_stream_ok == 0u && coproc_uart_safe()) {
            coproc_rsp_umx_io_t orsp;
            char tgt[6]; strcpy_P(tgt, PSTR("radio"));
            if (coproc_umx_io(COPROC_UMX_OP_OPEN, RADIO_STREAM_ID, UMX_SVC_AUDIO,
                              tgt, 5u, &orsp, NULL, NULL)) radio_stream_ok = 1u;
        } else if (radio_connected && chat_stream_ok == 0u && coproc_uart_safe()) {
            net_open_chat_stream();
        } else if (radio_connected && chat_stream_ok == 2u && web_stream_ok == 0u && coproc_uart_safe()) {
            net_ensure_web_stream();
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
static int16_t  dirty_x0, dirty_y0, dirty_x1, dirty_y1;
static int16_t  cur_dx0, cur_dy0, cur_dx1, cur_dy1;
static uint8_t  has_dirty;

static void mark_dirty_rect(int16_t x, int16_t y, int16_t w, int16_t h) {
    int16_t x0 = x < 0 ? 0 : x;
    int16_t y0 = y < 0 ? 0 : y;
    int16_t x1 = (int16_t)(x + w);
    int16_t y1 = (int16_t)(y + h);
    if (x1 > UZEOS_SCREEN_W) x1 = UZEOS_SCREEN_W;
    if (y1 > UZEOS_SCREEN_H) y1 = UZEOS_SCREEN_H;
    if (x0 >= x1 || y0 >= y1) return;
    if (!has_dirty) {
        dirty_x0 = x0; dirty_y0 = y0; dirty_x1 = x1; dirty_y1 = y1;
        has_dirty = 1;
    } else {
        if (x0 < dirty_x0) dirty_x0 = x0;
        if (y0 < dirty_y0) dirty_y0 = y0;
        if (x1 > dirty_x1) dirty_x1 = x1;
        if (y1 > dirty_y1) dirty_y1 = y1;
    }
}
static void mark_dirty_all(void) { mark_dirty_rect(0, 0, UZEOS_SCREEN_W, UZEOS_SCREEN_H); }
static void mark_dirty_taskbar(void) { mark_dirty_rect(0, UZEOS_TASKBAR_Y, UZEOS_SCREEN_W, UZEOS_TASKBAR_H); }

static void draw_begin(void) { draw_pos = 0; }
static void draw_flush(void) {
    if (draw_pos == 0) return;
    (void)coproc_send_and_ack(COPROC_CMD_FB_DRAW, tx_buf, draw_pos);
    draw_pos = 0;
}
static void draw_append(const void *data, uint16_t n) {
    if (draw_pos + n > UCP_TX_CAP) draw_flush();
    memcpy(tx_buf + draw_pos, data, n);
    draw_pos = (uint16_t)(draw_pos + n);
}

static uint8_t cp_clip_intersect(int16_t x, int16_t y, uint16_t w, uint16_t h) {
    int16_t x0 = x > cur_dx0 ? x : cur_dx0;
    int16_t y0 = y > cur_dy0 ? y : cur_dy0;
    int16_t x1 = (int16_t)(x + (int16_t)w);
    int16_t y1 = (int16_t)(y + (int16_t)h);
    if (x1 > cur_dx1) x1 = cur_dx1;
    if (y1 > cur_dy1) y1 = cur_dy1;
    if (x0 >= x1 || y0 >= y1) return 0;
    coproc_fb_op_clip_t op = {
        COPROC_FB_OP_CLIP, 0, x0, y0, (uint16_t)(x1 - x0), (uint16_t)(y1 - y0)
    };
    draw_append(&op, sizeof(op));
    return 1;
}
static void cp_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t c) __attribute__((noinline));
static void cp_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t c) {
    coproc_fb_op_rect_t op = { COPROC_FB_OP_RECT, c, x, y, w, h };
    draw_append(&op, sizeof(op));
}
static void cp_circle(int16_t cx, int16_t cy, uint8_t r, uint8_t c, uint8_t outline) __attribute__((noinline));
static void cp_circle(int16_t cx, int16_t cy, uint8_t r, uint8_t c, uint8_t outline) {
    coproc_fb_op_circle_t op = { COPROC_FB_OP_CIRCLE, c, outline, r, cx, cy };
    draw_append(&op, sizeof(op));
}
static void cp_sprite(uint8_t slot, int16_t dx, int16_t dy, uint16_t w, uint16_t h) __attribute__((noinline));
static void cp_sprite(uint8_t slot, int16_t dx, int16_t dy, uint16_t w, uint16_t h) {
    coproc_fb_op_sprite_t sp = { COPROC_FB_OP_SPRITE, slot, 0u, 0u, dx, dy, w, h, 0u, w };
    draw_append(&sp, sizeof(sp));
}
static void cp_wallpaper_tile(uint8_t wp_idx, int16_t x0, int16_t y0, int16_t x1, int16_t y1) {
    if (wp_idx == 0u || wp_idx >= NUM_WALLPAPERS) {
        cp_rect(x0, y0, (uint16_t)(x1 - x0), (uint16_t)(y1 - y0), 3u);
        return;
    }
    /* Align tile box to 8px boundaries so wrapped 8x8 pattern stays pixel-locked across dirty rects */
    int16_t ax0 = (int16_t)(x0 & ~7);
    int16_t ay0 = (int16_t)(y0 & ~7);
    int16_t ax1 = (int16_t)((x1 + 7) & ~7);
    int16_t ay1 = (int16_t)((y1 + 7) & ~7);
    uint16_t aw = (uint16_t)(ax1 - ax0);
    uint16_t ah = (uint16_t)(ay1 - ay0);
    coproc_fb_op_rotozoom_t rz = {
        COPROC_FB_OP_ROTOZOOM, SLOT_WALLPAPERS,
        (uint16_t)((uint16_t)wp_idx * 64u), 8u, 8u, 8u,
        (int16_t)(ax0 + (int16_t)(aw >> 1)), (int16_t)(ay0 + (int16_t)(ah >> 1)),
        aw, ah, 0u, 256u, 256u, COPROC_ROTO_FLAG_WRAP, 0u
    };
    draw_append(&rz, sizeof(rz));
}
static void cp_text_ex(int16_t x, int16_t y, const void *s, uint8_t is_pgm, uint8_t fg) __attribute__((noinline));
static void cp_text_ex(int16_t x, int16_t y, const void *s, uint8_t is_pgm, uint8_t fg) {
    uint8_t len = is_pgm ? (uint8_t)strlen_P((PGM_P)s) : (uint8_t)strlen((const char *)s);
    if (len == 0) return;
    if (len > 48u) len = 48u;
    if (draw_pos + sizeof(coproc_fb_op_glyph_run_t) + len > UCP_TX_CAP) draw_flush();
    coproc_fb_op_glyph_run_t op = {
        COPROC_FB_OP_GLYPH_RUN, SLOT_FONT5X7, fg, 0, 5, 7, 6, 32, 5,
        COPROC_GLYPH_FLAG_COLMAJ, x, y, len
    };
    memcpy(tx_buf + draw_pos, &op, sizeof(op));
    draw_pos = (uint16_t)(draw_pos + sizeof(op));
    if (is_pgm) memcpy_P(tx_buf + draw_pos, (PGM_P)s, len);
    else        memcpy(tx_buf + draw_pos, s, len);
    draw_pos = (uint16_t)(draw_pos + len);
}
#define cp_text(x, y, s, fg)   cp_text_ex((x), (y), (s), 0u, (fg))
#define cp_text_P(x, y, s, fg) cp_text_ex((x), (y), (s), 1u, (fg))
static void cp_icon16(int16_t x, int16_t y, uint8_t icon_id, uint8_t fg) {
    if (draw_pos + sizeof(coproc_fb_op_glyph_run_t) + 1u > UCP_TX_CAP) draw_flush();
    coproc_fb_op_glyph_run_t op = {
        COPROC_FB_OP_GLYPH_RUN, SLOT_ICONS16, fg, 0, 16, 16, 16, 0, 32,
        0, x, y, 1
    };
    memcpy(tx_buf + draw_pos, &op, sizeof(op));
    draw_pos = (uint16_t)(draw_pos + sizeof(op));
    tx_buf[draw_pos++] = icon_id;
}
static void cp_bevel(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t fill, uint8_t raised) __attribute__((noinline));
static void cp_bevel(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t fill, uint8_t raised) {
    uint8_t tl = raised ? 1u : 0u;
    uint8_t br = raised ? 0u : 1u;
    cp_rect(x, y, w, h, fill);
    cp_rect(x, y, w, 1, tl);
    cp_rect(x, y, 1, h, tl);
    cp_rect(x, (int16_t)(y + (int16_t)h - 1), w, 1, br);
    cp_rect((int16_t)(x + (int16_t)w - 1), y, 1, h, br);
}
static void cp_btn_P(int16_t x, int16_t y, uint8_t w, uint8_t h, PGM_P s, uint8_t act) __attribute__((noinline));
static void cp_btn_P(int16_t x, int16_t y, uint8_t w, uint8_t h, PGM_P s, uint8_t act) {
    cp_bevel(x, y, w, h, act ? 3u : 2u, (uint8_t)!act);
    cp_text_P((int16_t)(x + 4), (int16_t)(y + ((h - 7u) >> 1)), s, act ? 1u : 0u);
}
static int16_t dw_x, dw_y;
static void dw_rect(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, uint8_t c) __attribute__((noinline));
static void dw_rect(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, uint8_t c) {
    cp_rect((int16_t)(dw_x + rx), (int16_t)(dw_y + ry), w, h, c);
}
static void dw_bevel(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, uint8_t fill, uint8_t raised) __attribute__((noinline));
static void dw_bevel(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, uint8_t fill, uint8_t raised) {
    cp_bevel((int16_t)(dw_x + rx), (int16_t)(dw_y + ry), w, h, fill, raised);
}
static void dw_text_ex(uint8_t rx, uint8_t ry, const void *s, uint8_t is_pgm, uint8_t fg) __attribute__((noinline));
static void dw_text_ex(uint8_t rx, uint8_t ry, const void *s, uint8_t is_pgm, uint8_t fg) {
    cp_text_ex((int16_t)(dw_x + rx), (int16_t)(dw_y + ry), s, is_pgm, fg);
}
#define dw_text(rx, ry, s, fg)   dw_text_ex((rx), (ry), (s), 0u, (fg))
#define dw_text_P(rx, ry, s, fg) dw_text_ex((rx), (ry), (s), 1u, (fg))
static void dw_btn_P(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, PGM_P s, uint8_t act) __attribute__((noinline));
static void dw_btn_P(uint8_t rx, uint8_t ry, uint8_t w, uint8_t h, PGM_P s, uint8_t act) {
    cp_btn_P((int16_t)(dw_x + rx), (int16_t)(dw_y + ry), w, h, s, act);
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

static const UiBtn btns_edit_pgm[6] PROGMEM = {
    { 6, 26, "SPC" }, { 34, 24, "ENT" }, { 60, 20, "BS" },
    { 82, 24, "Cpy" }, { 108, 24, "Pst" }, { 134, 34, "Save" }
};
static const UiBtn btns_cmd_pgm[5] PROGMEM = {
    { 6, 28, "dir" }, { 36, 32, "help" }, { 70, 34, "save" },
    { 106, 30, "mem" }, { 138, 32, "Pst" }
};
static const UiBtn btns_snake_pgm[4] PROGMEM = {
    { 12, 24, "<" }, { 39, 24, "^" }, { 66, 24, "v" }, { 93, 24, ">" }
};
static const UiBtn btns_img_pgm[4] PROGMEM = {
    { 6, 30, "Sat" }, { 38, 30, "Sun" }, { 70, 30, "Pnt" }, { 102, 30, "Net" }
};
static const UiBtn btns_uapp_pgm[4] PROGMEM = {
    { 6, 36, "Z80" }, { 44, 46, "Bounce" }, { 92, 46, "Mandel" }, { 140, 38, "Fib20" }
};
static const UiBtn btns_web_pgm[5] PROGMEM = {
    { 6, 36, "Home" }, { 44, 36, "News" }, { 82, 28, "Wx" },
    { 112, 38, "Goph" }, { 152, 36, "Load" }
};
static const UiBtn btns_files_pgm[3] PROGMEM = {
    { 6, 34, "Open" }, { 42, 26, "SD:" }, { 70, 22, "U:" }
};
static const UiBtn btns_rgb_pgm[4] PROGMEM = {
    { 62, 22, "R+" }, { 86, 22, "G+" }, { 110, 22, "B+" }, { 134, 42, "Apply" }
};
static const UiBtn btns_wall_pgm[5] PROGMEM = {
    { 38, 26, "Sol" }, { 66, 26, "Chk" }, { 94, 26, "Dot" }, { 122, 26, "Grd" }, { 150, 26, "Dia" }
};
static const UiBtn btns_mus1_pgm[5] PROGMEM = {
    { 7, 22, "|<" }, { 31, 46, "Play" }, { 79, 22, ">|" }, { 105, 20, "-" }, { 127, 20, "+" }
};
static const UiBtn btns_paint_pgm[6] PROGMEM = {
    { 52, 15, "Pn" }, { 68, 15, "Bx" }, { 84, 15, "Ci" },
    { 100, 15, "Fl" }, { 116, 15, "Un" }, { 132, 15, "Sv" }
};
static const UiBtn btns_mus2_pgm[3] PROGMEM = {
    { 7, 44, "Synth" }, { 53, 46, "Radio" }, { 103, 44, "7.8k" }
};

static void fmt_i32(char *dst, int32_t v);
static void dw_kv_P(uint8_t ry, PGM_P pfx, int32_t v, PGM_P sfx) __attribute__((noinline));
static void dw_kv_P(uint8_t ry, PGM_P pfx, int32_t v, PGM_P sfx) {
    char ln[28], n[10];
    strcpy_P(ln, pfx); fmt_i32(n, v); strcat(ln, n);
    if (sfx) strcat_P(ln, sfx);
    dw_text(7, ry, ln, 0);
}

static void draw_log_lines(int16_t x, int16_t y, uint16_t spi_base,
                           uint8_t scroll, uint8_t cnt, uint8_t vis,
                           uint8_t fg_norm, uint8_t fg_hi, char hi_ch) __attribute__((noinline));
static void draw_log_lines(int16_t x, int16_t y, uint16_t spi_base,
                           uint8_t scroll, uint8_t cnt, uint8_t vis,
                           uint8_t fg_norm, uint8_t fg_hi, char hi_ch) {
    for (uint8_t row = 0; row < vis; row++) {
        uint8_t idx = (uint8_t)(scroll + row);
        if (idx >= cnt) break;
        int16_t ly = (int16_t)(y + row * 9);
        if (ly + 8 <= cur_dy0 || ly >= cur_dy1) continue;
        char ln[32];
        UosSpiRead(DOC_SPI_BANK, (uint16_t)(spi_base + (uint16_t)idx * 32u), ln, 32u);
        ln[31] = 0;
        cp_text(x, ly, ln, (hi_ch && ln[0] == hi_ch) ? fg_hi : fg_norm);
    }
}

static void cp_scrollbar(int16_t x, int16_t y, uint16_t h, uint8_t scroll, uint8_t vis, uint8_t total) __attribute__((noinline));
static void cp_scrollbar(int16_t x, int16_t y, uint16_t h, uint8_t scroll, uint8_t vis, uint8_t total) {
    cp_bevel(x, y, 10, h, 2, 0);
    cp_bevel(x + 1, y + 1, 8, 9, 2, 1);
    cp_text_P(x + 3, y + 2, PSTR("^"), 0);
    cp_bevel(x + 1, (int16_t)(y + (int16_t)h - 10), 8, 9, 2, 1);
    cp_text_P(x + 3, (int16_t)(y + (int16_t)h - 9), PSTR("v"), 0);
    uint16_t track = (h > 24u) ? (uint16_t)(h - 22u) : 8u;
    uint16_t th = (total > vis) ? (uint16_t)((uint32_t)track * vis / total) : track;
    if (th < 6u) th = 6u;
    uint16_t ty = 0u;
    if (total > vis && track > th) {
        ty = (uint16_t)((uint32_t)(track - th) * scroll / (uint16_t)(total - vis));
    }
    cp_bevel(x + 1, (int16_t)(y + 11 + (int16_t)ty), 8, th, 3, 1);
}

/* =========================================================================
 * 14-App SymbOS Window Manager
 * ========================================================================= */
#define NUM_WINS   14u
#define WIN_OPEN   (1u << 0)
#define WIN_MIN    (1u << 1)
#define WIN_MAX    (1u << 2)

#define APP_FILES   0u
#define APP_EDIT    1u
#define APP_PAINT   2u
#define APP_MINES   3u
#define APP_CALC    4u
#define APP_CTRL    5u
#define APP_CMD     6u
#define APP_MUSIC   7u
#define APP_MON     8u
#define APP_SNAKE   9u
#define APP_IMG    10u
#define APP_UAPP   11u
#define APP_CHAT   12u
#define APP_WEB    13u

#define START_Y    88
#define START_W   164

typedef struct {
    int16_t  x, y;
    uint16_t w, h;
    int16_t  rx;
    uint8_t  ry, rw, rh;
    uint8_t  min_w, min_h;
    uint8_t  flags;
} WmWindow;

static const char wt0[]  PROGMEM = "Files";
static const char wt1[]  PROGMEM = "Edit";
static const char wt2[]  PROGMEM = "UNOS Paint";
static const char wt3[]  PROGMEM = "Minesweeper";
static const char wt4[]  PROGMEM = "Calculator";
static const char wt5[]  PROGMEM = "Control Panel";
static const char wt6[]  PROGMEM = "Command Prompt";
static const char wt7[]  PROGMEM = "Music / Radio";
static const char wt8[]  PROGMEM = "System Monitor";
static const char wt9[]  PROGMEM = "Snake";
static const char wt10[] PROGMEM = "Image Viewer";
static const char wt11[] PROGMEM = "Z80 / .UAPP";
static const char wt12[] PROGMEM = "UzeNet Chat";
static const char wt13[] PROGMEM = "Retro Web/Goph";
static const char *const win_titles_pgm[NUM_WINS] PROGMEM = {
    wt0, wt1, wt2, wt3, wt4, wt5, wt6, wt7, wt8, wt9, wt10, wt11, wt12, wt13
};

static const char wb0[]  PROGMEM = "Files";
static const char wb1[]  PROGMEM = "Edit";
static const char wb2[]  PROGMEM = "Paint";
static const char wb3[]  PROGMEM = "Mines";
static const char wb4[]  PROGMEM = "Calc";
static const char wb5[]  PROGMEM = "Ctrl";
static const char wb6[]  PROGMEM = "Cmd";
static const char wb7[]  PROGMEM = "Radio";
static const char wb8[]  PROGMEM = "Mon";
static const char wb9[]  PROGMEM = "Snake";
static const char wb10[] PROGMEM = "Img";
static const char wb11[] PROGMEM = "Z80";
static const char wb12[] PROGMEM = "Chat";
static const char wb13[] PROGMEM = "Web";
static const char *const win_tabs_pgm[NUM_WINS] PROGMEM = {
    wb0, wb1, wb2, wb3, wb4, wb5, wb6, wb7, wb8, wb9, wb10, wb11, wb12, wb13
};

static WmWindow wins[NUM_WINS] = {
    {  42,   6, 154, 122,  42,   6, 154, 122, 140,  96, WIN_OPEN }, /* Files */
    {  68,  48, 178, 144,  68,  48, 178, 144, 168, 134, WIN_OPEN }, /* Edit */
    {  58,  24, 156, 114,  58,  24, 156, 114, 150, 110, 0        }, /* Paint */
    { 150,   8, 134, 120, 150,   8, 134, 120, 128, 118, WIN_OPEN }, /* Mines */
    {  48,  72, 116, 118,  48,  72, 116, 118, 112, 112, 0        }, /* Calc */
    {  54,  14, 184, 148,  54,  14, 184, 148, 180, 144, 0        }, /* Ctrl */
    {  46,  20, 190, 128,  46,  20, 190, 128, 178, 118, 0        }, /* Cmd */
    { 114,  38, 156, 110, 114,  38, 156, 110, 152, 108, 0        }, /* Music */
    {  72,  26, 172, 124,  72,  26, 172, 124, 166, 118, 0        }, /* Mon */
    {  84,  28, 132, 122,  84,  28, 132, 122, 126, 118, 0        }, /* Snake */
    {  82,  26, 140, 112,  82,  26, 140, 112, 132, 106, 0        }, /* Img */
    {  52,  18, 186, 128,  52,  18, 186, 128, 176, 120, 0        }, /* Z80/.UAPP */
    {  48,  16, 192, 132,  48,  16, 192, 132, 180, 122, 0        }, /* Chat */
    {  44,  14, 196, 136,  44,  14, 196, 136, 184, 124, 0        }  /* Web */
};
static uint8_t zorder[NUM_WINS] = {
    APP_PAINT, APP_CALC, APP_CTRL, APP_CMD, APP_MUSIC, APP_MON,
    APP_SNAKE, APP_IMG, APP_UAPP, APP_CHAT, APP_WEB, APP_FILES, APP_MINES, APP_EDIT
};
static uint8_t start_open = 0u;

#define DRAG_NONE   0u
#define DRAG_MOVE   1u
#define DRAG_RESIZE 2u
#define DRAG_PAINT  3u
static uint8_t drag_mode = DRAG_NONE;
static int16_t drag_ox, drag_oy;

static uint16_t stream_y = 0, stream_y_end = 0;
static uint8_t  streaming = 0;
static uint8_t  stream_wait_frame = 0;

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
} UnosPrefs;

static uint8_t prefs_save_flash(void) {
    UnosPrefs p;
    p.magic = FLASH_MAGIC_PREFS;
    p.theme = cur_theme;
    p.wallpaper = cur_wallpaper;
    p.uze_skip = uze_skip_warn;
    p.uze_ret = uze_return_en;
    memcpy(p.c_ws, custom_ws, 4u);
    memcpy(p.c_tb, custom_tb, 4u);
    for (uint8_t i = 0; i < NUM_WINS; i++) {
        p.wx[i] = wins[i].x;
        p.wy[i] = wins[i].y;
        p.wflags[i] = wins[i].flags;
    }
    return coproc_flash_write_ram(FLASH_OFF_PREFS, (const uint8_t *)&p, sizeof(p));
}

static uint8_t prefs_load_flash(void) {
    UnosPrefs p;
    if (!coproc_flash_read_ram(FLASH_OFF_PREFS, (uint8_t *)&p, sizeof(p))) return 0u;
    if (p.magic != FLASH_MAGIC_PREFS) return 0u;
    memcpy(custom_ws, p.c_ws, 4u);
    memcpy(custom_tb, p.c_tb, 4u);
    cur_wallpaper = (p.wallpaper < NUM_WALLPAPERS) ? p.wallpaper : 1u;
    uze_skip_warn = p.uze_skip ? 1u : 0u;
    uze_return_en = p.uze_ret ? 1u : 0u;
    apply_theme(p.theme < NUM_THEMES ? p.theme : 0u);
    for (uint8_t i = 0; i < NUM_WINS; i++) {
        if (p.wx[i] >= 0 && p.wx[i] + (int16_t)wins[i].w <= UZEOS_SCREEN_W) wins[i].x = p.wx[i];
        if (p.wy[i] >= 0 && p.wy[i] + (int16_t)wins[i].h <= UZEOS_TASKBAR_Y) wins[i].y = p.wy[i];
        wins[i].flags = (uint8_t)(p.wflags[i] & (WIN_OPEN | WIN_MIN));
    }
    return 1u;
}

static void save_all_to_flash(void) {
    (void)prefs_save_flash();
    (void)docs_save_flash();
    (void)paint_save_flash();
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

static void fmt_hex16(char *dst, uint16_t v) {
    static const char hx[16] PROGMEM = "0123456789ABCDEF";
    dst[0] = (char)pgm_read_byte(&hx[(v >> 12) & 0xFu]);
    dst[1] = (char)pgm_read_byte(&hx[(v >> 8) & 0xFu]);
    dst[2] = (char)pgm_read_byte(&hx[(v >> 4) & 0xFu]);
    dst[3] = (char)pgm_read_byte(&hx[v & 0xFu]);
    dst[4] = 0;
}

static uint8_t top_visible_win(void) {
    for (int8_t i = (int8_t)(NUM_WINS - 1); i >= 0; i--) {
        uint8_t id = zorder[i];
        if ((wins[id].flags & WIN_OPEN) && !(wins[id].flags & WIN_MIN)) return id;
    }
    return 0xFFu;
}

static void mark_win_dirty(uint8_t id) {
    mark_dirty_rect(wins[id].x, wins[id].y,
                    (int16_t)(wins[id].w + 2u), (int16_t)(wins[id].h + 2u));
}

static void mark_win_sub(uint8_t id, uint8_t dx, uint8_t dy, uint8_t dw, uint8_t dh) __attribute__((noinline));
static void mark_win_sub(uint8_t id, uint8_t dx, uint8_t dy, uint8_t dw, uint8_t dh) {
    const WmWindow *w = &wins[id];
    mark_dirty_rect((int16_t)(w->x + dx), (int16_t)(w->y + dy), dw ? dw : (int16_t)(w->w - dx * 2u), dh ? dh : (int16_t)(w->h - dy - 6u));
}
#define mark_edit_text_dirty()    mark_win_sub(APP_EDIT,  5, 17, 0, (uint8_t)(wins[APP_EDIT].h - 74u))
#define mark_calc_lcd_dirty()     mark_win_sub(APP_CALC,  7, 19, 0, 14)
#define mark_paint_toolbar_dirty() mark_win_sub(APP_PAINT, 5, 17, 0, 16)
#define mark_paint_canvas_dirty() mark_win_sub(APP_PAINT, 6, 34, 0, 0)
#define mark_files_list_dirty()   mark_win_sub(APP_FILES, 5, 28, 0, 76)
#define mark_mines_client_dirty() mark_win_sub(APP_MINES, 5, 17, 0, 0)
#define mark_cmd_prompt_dirty()   mark_win_sub(APP_CMD,   5, 92, 0, 12)
#define mark_cmd_body_dirty()     mark_win_sub(APP_CMD,   5, 17, 0, 88)
#define mark_music_lcd_dirty()    mark_win_sub(APP_MUSIC, 7, 19, 0, 24)
#define mark_music_vu_dirty()     mark_win_sub(APP_MUSIC, 9, 44, 0, 15)
static void mark_start_menu_dirty(void) {
    mark_dirty_rect(2, START_Y, START_W + 2, (int16_t)(UZEOS_TASKBAR_Y - START_Y));
}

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

static void open_or_focus_win(uint8_t id) {
    if (id >= NUM_WINS) return;
    wins[id].flags |= WIN_OPEN;
    wins[id].flags &= (uint8_t)~WIN_MIN;
    if (id == APP_UAPP && !uapp_loaded) uapp_init_z80_shell();
    if (id == APP_CHAT && radio_connected && !chat_stream_ok) net_open_chat_stream();
    raise_window(id);
}

static void toggle_max_win(uint8_t id) {
    WmWindow *w = &wins[id];
    mark_win_dirty(id);
    if (w->flags & WIN_MAX) {
        w->x = w->rx; w->y = w->ry; w->w = w->rw; w->h = w->rh;
        w->flags &= (uint8_t)~WIN_MAX;
    } else {
        w->rx = w->x; w->ry = w->y; w->rw = w->w; w->rh = w->h;
        w->x = 0; w->y = 0; w->w = UZEOS_SCREEN_W; w->h = UZEOS_TASKBAR_Y;
        w->flags |= WIN_MAX;
    }
    mark_win_dirty(id);
}

static void cascade_windows(void) {
    int16_t cx = 42, cy = 6;
    for (uint8_t i = 0; i < NUM_WINS; i++) {
        WmWindow *w = &wins[i];
        if (!(w->flags & WIN_OPEN)) continue;
        w->flags &= (uint8_t)~(WIN_MIN | WIN_MAX);
        w->x = cx; w->y = cy; w->w = w->rw; w->h = w->rh;
        cx = (int16_t)(cx + 12); cy = (int16_t)(cy + 10);
        if (cx > 110) cx = 46;
        if (cy > 56) cy = 10;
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

static void launch_uze_entry(uint8_t idx) {
    if (idx >= fs_count) return;
    FsEntry ent;
    fs_read_entry(idx, &ent);
    if (ent.type != FS_TYPE_UZE) return;
    uint32_t clus = ent.cluster;
    if (clus != 0ul && MBFS_HasLoader()) {
        uos_coproc_uze_status = 1u;
        (void)coproc_send_and_ack(COPROC_CMD_EXIT, NULL, 0);
        if (uze_return_en) {
            /* Restore AT baud and arm Bootloader 6 AT+UNRETURN="UNOS.UZE" + EEPROM[0x16]=2 */
            if (uart_at_is_9600) uart_set_9600();
            else uart_set_115200();
            spin_wait(200u);
            uart_flush_rx();
            uart_puts_P(PSTR("AT+UNRETURN=\"UNOS.UZE\"\r\n"));
            if (uart_wait_sub_P(PSTR("OK\r\n"), 200000ul)) {
                eeprom_update_byte((uint8_t *)0x16u, 2u);
            }
        }
        SetRenderingParameters(FIRST_RENDER_LINE, 0);
        cli();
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
    if (ent.type != FS_TYPE_UZE) return;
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
    if (dlg_dont_remind) { uze_prefs_save(1u); uos_coproc_uze_skip = 1u; }
    dlg_open = 0u; dlg_err = 0u; uos_coproc_dlg_open = 0u;
    mark_dlg_dirty();
    launch_uze_entry(idx);
}

static void draw_uze_dialog(void) {
    if (!dlg_open) return;
    if (DLG_X >= cur_dx1 || DLG_Y >= cur_dy1 ||
        DLG_X + DLG_W + 2 <= cur_dx0 || DLG_Y + DLG_H + 2 <= cur_dy0) return;
    if (!cp_clip_intersect(0, 0, UZEOS_SCREEN_W, UZEOS_TASKBAR_Y)) return;
    dw_x = DLG_X; dw_y = DLG_Y;
    dw_rect(2, DLG_H, DLG_W, 1, 0);
    dw_rect(DLG_W, 2, 1, DLG_H, 0);
    dw_bevel(0, 0, DLG_W, DLG_H, 2, 1);
    dw_rect(2, 2, DLG_W - 4, 11, 3);
    dw_text_P(6, 4, PSTR("Launch .UZE ROM"), 1);
    dw_btn_P(DLG_W - 11, 3, 9, 9, PSTR("X"), 0);
    dw_bevel(3, 15, DLG_W - 6, DLG_H - 18, 1, 0);
    if (!cp_clip_intersect(DLG_X + 4, DLG_Y + 16, DLG_W - 8, DLG_H - 20)) return;
    dw_bevel(10, 21, 20, 20, 2, 1);
    cp_icon16(DLG_X + 12, DLG_Y + 23, ICON_UZE, 0);
    if (dlg_fs_idx < fs_count) {
        FsEntry ent; fs_read_entry(dlg_fs_idx, &ent);
        dw_text(36, 22, ent.name, 3);
    }
    dw_text_P(36, 33, PSTR("This will rewrite flash"), 0);
    dw_text_P(36, 44, dlg_err ? PSTR("No SD/BL5 ROM found!") :
              (uze_return_en ? PSTR("BL6 Return->UNOS armed") : PSTR("and reboot the Uzebox.")), dlg_err ? 3u : 0u);
    dw_rect(10, 60, 11, 11, 0);
    dw_rect(11, 61, 9, 9, 1);
    if (dlg_dont_remind) dw_text_P(13, 62, PSTR("X"), 3);
    dw_text_P(26, 62, PSTR("Dont remind again"), 0);
    dw_btn_P(38,  78, 54, 16, PSTR("OK"), 1);
    dw_btn_P(104, 78, 60, 16, PSTR("Cancel"), 0);
}

static char edit_unfs_name[13]; /* non-empty when editing a U:/ UNOSFS file */

static void open_fs_entry(uint8_t idx) {
    if (idx >= fs_count) return;
    FsEntry e;
    fs_read_entry(idx, &e);
    if (e.target & 0x80u) {
        /* Entry lives inside UNOSFS container (U:/) */
        if (e.type == FS_TYPE_UAPP) {
            if (unfs_read_file_spi(e.name, UNFS_DATA_SPI, UNFS_BLK_SZ)) {
                int32_t res = 0;
                if (uapp_run_from_spi(UNFS_DATA_SPI, e.name, &res)) {
                    char msg[28], n[12];
                    strcpy_P(msg, PSTR("Result=")); fmt_i32(n, res); strcat(msg, n);
                    z80_push_line(msg);
                }
            }
            open_or_focus_win(APP_UAPP);
        } else {
            uint16_t n = unfs_read_file_spi(e.name, doc_slot_addr(2u), EDIT_BUF_MAX);
            uint8_t z = 0u;
            UosSpiWrite(DOC_SPI_BANK, (uint16_t)(doc_slot_addr(2u) + n), &z, 1u);
            strncpy(edit_unfs_name, e.name, 12u); edit_unfs_name[12] = 0;
            doc_load_slot(2u, e.name);
            open_or_focus_win(APP_EDIT);
        }
        return;
    }
    if (e.type == FS_TYPE_DIR) {
        if (e.name[0] == '.' && e.name[1] == '.') {
            sd_load_dir(0ul, "SD:/");
        } else {
            char np[18]; strcpy_P(np, PSTR("SD:/")); strncat(np, e.name, 12);
            sd_load_dir(e.cluster, np);
        }
        mark_win_dirty(APP_FILES);
    } else if (e.type == FS_TYPE_UZE) {
        request_launch_uze(idx);
    } else if (e.type == FS_TYPE_TXT) {
        edit_unfs_name[0] = 0;
        if (e.cluster != 0ul) sd_load_txt_file(e.cluster, e.name);
        else doc_load_slot(e.target, e.name);
        open_or_focus_win(APP_EDIT);
    } else if (e.type == FS_TYPE_BMP) {
        (void)img_load_sd_bmp(e.cluster, e.name);
        open_or_focus_win(APP_IMG);
    } else if (e.type == FS_TYPE_UAPP) {
        if (e.cluster != 0ul) (void)uapp_load_sd_file(e.cluster, e.name);
        else if (e.target == 1u) uapp_start_vm_bounce();
        else if (e.target == 2u) uapp_start_vm_mandel();
        else uapp_init_z80_shell();
        open_or_focus_win(APP_UAPP);
    } else {
        open_or_focus_win(e.target);
    }
}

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
static uint8_t ci_eq_P(const char *s, PGM_P p) {
    for (;;) {
        char a = *s++, b = (char)pgm_read_byte(p++);
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (a != b) return 0u;
        if (a == 0) return 1u;
    }
}
static uint8_t ci_pfx_P(const char *s, PGM_P p) {
    for (;;) {
        char b = (char)pgm_read_byte(p++);
        if (b == 0) return 1u;
        char a = *s++;
        if (a >= 'A' && a <= 'Z') a = (char)(a + 32);
        if (b >= 'A' && b <= 'Z') b = (char)(b + 32);
        if (a != b) return 0u;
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

static void z80_execute_cmd(const char *line) {
    char echo[Z80_LINE_STRIDE];
    strcpy_P(echo, PSTR("Z80> ")); strncat(echo, line, Z80_LINE_STRIDE - 6u);
    z80_push_line(echo);
    while (*line == ' ') line++;
    if (!*line) return;

    uint8_t is_fib = ci_pfx_P(line, PSTR("fib "));
    if (is_fib || ci_pfx_P(line, PSTR("mul "))) {
        const char *p = line + 4;
        uint16_t a = parse_u16(&p), b = is_fib ? 0u : parse_u16(&p);
        if (is_fib && a > 24u) a = 24u;
        uint8_t args[8] = { (uint8_t)a, 0, (uint8_t)a, (uint8_t)(a >> 8), (uint8_t)b, (uint8_t)(b >> 8), 0, 0 };
        uint8_t out[4] = { 0 };
        if (z80_run_routine(is_fib ? 0x0000u : 0x0020u, args, 8u, is_fib ? 0x0102u : 0x0106u, out, 2u)) {
            uint16_t res = (uint16_t)out[0] | ((uint16_t)out[1] << 8);
            uos_coproc_z80_res = res;
            char msg[30], num[10];
            strcpy_P(msg, is_fib ? PSTR("Fib=") : PSTR("Mul="));
            fmt_i32(num, res); strcat(msg, num);
            strcat_P(msg, PSTR(" cyc=")); fmt_i32(num, (int32_t)uapp_last_cyc); strcat(msg, num);
            z80_push_line(msg);
        }
    } else if (ci_eq_P(line, PSTR("bounce"))) { uapp_start_vm_bounce(); }
    else if (ci_eq_P(line, PSTR("mandel")))   { uapp_start_vm_mandel(); }
    else if (ci_eq_P(line, PSTR("cls")))      { uapp_line_cnt = 0u; uapp_scroll = 0u; }
    else { z80_push_line_P(PSTR("fib N|mul A B|bounce|mandel")); }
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

static void cmd_do_vmasm(const char *args) __attribute__((noinline));
static void cmd_do_vmasm(const char *args) {
    char s1[13], s2[13];
    parse_two_args(args, s1, s2, PSTR("OUT.UAP"));
    uint16_t sz = vmasm_assemble_unfs(s1, s2);
    if (sz) {
        cmd_kv_P(PSTR("ASM OK "), sz, PSTR("B"));
        if (fs_drive_unfs) { unfs_list_to_files(); mark_win_dirty(APP_FILES); }
    } else cmd_push_line_P(PSTR("vmasm err"));
}

static void cmd_do_vcc(const char *args) __attribute__((noinline));
static void cmd_do_vcc(const char *args) {
    char s1[13], s2[13];
    parse_two_args(args, s1, s2, PSTR("OUT.UAP"));
    uint16_t slen = unfs_read_file_spi(s1, UNFS_DATA_SPI, 1024u);
    if (slen) { cmd_push_line_P(PSTR("VCC compiling...")); net_vcc_compile(s2, slen); }
    else cmd_push_line_P(PSTR("Not in U:/"));
}

static void cmd_do_run(const char *arg) __attribute__((noinline));
static void cmd_do_run(const char *arg) {
    if (unfs_read_file_spi(arg, UNFS_DATA_SPI, UNFS_BLK_SZ)) {
        int32_t res = 0;
        if (uapp_run_from_spi(UNFS_DATA_SPI, arg, &res)) {
            cmd_kv_P(PSTR("VM Res="), res, NULL);
            return;
        }
    }
    for (uint8_t i = 0; i < fs_count; i++) {
        FsEntry e; fs_read_entry(i, &e);
        if (ci_eq_ram(arg, e.name)) { open_fs_entry(i); return; }
    }
    cmd_push_line_P(PSTR("Not found."));
}

static void cmd_do_cat(const char *arg) __attribute__((noinline));
static void cmd_do_cat(const char *arg) {
    if (unfs_read_file_spi(arg, UNFS_DATA_SPI, 31u)) {
        char buf[32]; UosSpiRead(DOC_SPI_BANK, UNFS_DATA_SPI, buf, 31u); buf[31] = 0;
        cmd_push_line(buf); return;
    }
    for (uint8_t i = 0; i < fs_count; i++) {
        FsEntry e; fs_read_entry(i, &e);
        if (e.type == FS_TYPE_TXT && ci_eq_ram(arg, e.name)) {
            char buf[32]; UosSpiRead(DOC_SPI_BANK, doc_slot_addr(e.target), buf, 31u); buf[31] = 0;
            cmd_push_line(buf); return;
        }
    }
    cmd_push_line_P(PSTR("Not found."));
}

static void cmd_execute(const char *line) __attribute__((noinline));
static void cmd_execute(const char *line) {
    cmd_echo_line(line);

    while (*line == ' ') line++;
    if (*line == 0) { mark_cmd_body_dirty(); return; }

    if (ci_eq_P(line, PSTR("help")) || ci_eq_P(line, PSTR("?"))) {
        cmd_push_line_P(PSTR("dir cat run rm fs pkg"));
        cmd_push_line_P(PSTR("vmasm vcc play radio"));
        cmd_push_line_P(PSTR("theme wall save clip"));
        cmd_push_line_P(PSTR("z80 chat web mon snake"));
    } else if (ci_eq_P(line, PSTR("cls")) || ci_eq_P(line, PSTR("clear"))) {
        cmd_clear_log();
    } else if (ci_eq_P(line, PSTR("u:")) || ci_eq_P(line, PSTR("sd:"))) {
        fs_drive_unfs = (uint8_t)(line[0] == 'u' || line[0] == 'U');
        if (fs_drive_unfs) unfs_list_to_files(); else sd_load_dir(0ul, "SD:/");
        cmd_push_line(fs_cur_path);
        if (wins[APP_FILES].flags & WIN_OPEN) mark_win_dirty(APP_FILES);
    } else if (ci_eq_P(line, PSTR("fs")) || ci_pfx_P(line, PSTR("fs "))) {
        if (ci_pfx_P(line, PSTR("fs resize "))) {
            const char *p = line + 10;
            if (unfs_resize_kb(parse_u16(&p))) cmd_kv_P(PSTR("UNOSFS: "), (int32_t)unfs_total_blks * 4L, PSTR("KB"));
            else cmd_push_line_P(PSTR("Resize err"));
        } else if (ci_eq_P(line, PSTR("fs format"))) {
            unfs_format(unfs_total_blks); unfs_seed_default_files();
            if (fs_drive_unfs) unfs_list_to_files();
            cmd_push_line_P(PSTR("UNOSFS formatted."));
        } else {
            cmd_kv_P(unfs_mounted == 2u ? PSTR("U:SD ") : PSTR("U:FL "), (int32_t)unfs_total_blks * 4L, PSTR("KB"));
            cmd_kv_P(PSTR("Used KB: "), (int32_t)unfs_used_blks * 4L, NULL);
        }
    } else if (ci_pfx_P(line, PSTR("rm "))) {
        if (unfs_delete(line + 3)) {
            if (fs_drive_unfs) { unfs_list_to_files(); mark_win_dirty(APP_FILES); }
            cmd_push_line_P(PSTR("Deleted."));
        } else cmd_push_line_P(PSTR("Not found."));
    } else if (ci_eq_P(line, PSTR("pkg")) || ci_eq_P(line, PSTR("pkg list"))) {
        cmd_push_line_P(PSTR("Fetching repo..."));
        net_pkg_list();
    } else if (ci_pfx_P(line, PSTR("pkg install ")) || ci_pfx_P(line, PSTR("pkg get "))) {
        const char *pn = (line[4] == 'i' || line[4] == 'I') ? (line + 12) : (line + 8);
        cmd_push_line_P(PSTR("Downloading..."));
        net_pkg_install(pn);
    } else if (ci_pfx_P(line, PSTR("vmasm "))) {
        cmd_do_vmasm(line + 6);
    } else if (ci_pfx_P(line, PSTR("vcc "))) {
        cmd_do_vcc(line + 4);
    } else if (ci_eq_P(line, PSTR("dir")) || ci_eq_P(line, PSTR("ls"))) {
        for (uint8_t i = 0; i < fs_count && i < 10u; i++) {
            FsEntry e; fs_read_entry(i, &e);
            char row[CMD_LINE_STRIDE];
            strcpy_P(row, e.type == FS_TYPE_DIR ? PSTR("/") : (e.type == FS_TYPE_UZE ? PSTR("*") : PSTR(" ")));
            strncat(row, e.name, 14);
            cmd_push_line(row);
        }
    } else if (ci_eq_P(line, PSTR("mem"))) {
        cmd_kv_P(PSTR("AVR Free: "), avr_free_ram(), PSTR("B"));
        cmd_push_line_P(coproc_flash_ok ? PSTR("SPI:128K FL:4MB") : PSTR("SPI:128K FL:NO"));
    } else if (ci_eq_P(line, PSTR("save"))) {
        save_all_to_flash();
        cmd_push_line_P(coproc_flash_ok ? PSTR("Saved to Flash!") : PSTR("No Flash."));
    } else if (ci_eq_P(line, PSTR("clip"))) {
        char c[28];
        if (clip_get_buf(c, sizeof(c))) cmd_push_line(c);
        else cmd_push_line_P(PSTR("(Empty)"));
    } else if (ci_pfx_P(line, PSTR("wall "))) {
        if (line[5] >= '0' && line[5] < (char)('0' + NUM_WALLPAPERS)) { cur_wallpaper = (uint8_t)(line[5] - '0'); mark_dirty_all(); }
    } else if (ci_eq_P(line, PSTR("radio")) || ci_pfx_P(line, PSTR("radio ")) ||
               ci_eq_P(line, PSTR("play"))  || ci_pfx_P(line, PSTR("play "))) {
        uint8_t is_rad = (uint8_t)(line[0] == 'r' || line[0] == 'R');
        if (is_rad && ci_eq_P(line, PSTR("radio stop"))) {
            music_playing = 0u; radio_close_stream();
        } else {
            uint8_t off = is_rad ? 5u : 4u;
            if (line[off] == ' ' && line[off + 1u] >= '1' && line[off + 1u] <= '7') {
                music_track = (uint8_t)(line[off + 1u] - '1');
                uos_coproc_music_trk = music_track;
            }
            if (!is_rad && radio_mode) radio_close_stream();
            radio_mode = is_rad; uos_coproc_radio_mode = is_rad;
            music_playing = 1u;
            if (is_rad) radio_open_stream();
        }
        uos_coproc_music_play = music_playing;
        cmd_push_line_P(music_playing ? (is_rad ? PSTR("Radio ON") : PSTR("Synth ON")) : PSTR("Stopped."));
        if (wins[APP_MUSIC].flags & WIN_OPEN) mark_win_dirty(APP_MUSIC);
    } else if (ci_pfx_P(line, PSTR("rate "))) {
        radio_half_rate = (uint8_t)(line[5] == '2'); uos_coproc_radio_half = radio_half_rate;
        if (radio_mode && radio_stream_ok == 2u) radio_send_preset();
        cmd_push_line_P(radio_half_rate ? PSTR("7.8kHz") : PSTR("15.7kHz"));
    } else if (ci_eq_P(line, PSTR("stop"))) {
        music_playing = 0u; uos_coproc_music_play = 0u;
        if (radio_mode) radio_close_stream();
        cmd_push_line_P(PSTR("Stopped."));
    } else if (ci_pfx_P(line, PSTR("theme "))) {
        if (line[6] >= '0' && line[6] < (char)('0' + NUM_THEMES)) { apply_theme((uint8_t)(line[6] - '0')); mark_win_dirty(APP_CTRL); }
    } else if (ci_pfx_P(line, PSTR("cat "))) {
        cmd_do_cat(line + 4);
    } else if (ci_pfx_P(line, PSTR("run "))) {
        cmd_do_run(line + 4);
    } else {
        /* Try matching any app tab name ("z80", "chat", "web", "mon", "snake", "img", etc.) */
        uint8_t opened = 0u;
        for (uint8_t i = 0; i < NUM_WINS; i++) {
            if (ci_eq_P(line, (PGM_P)pgm_read_word(&win_tabs_pgm[i]))) { open_or_focus_win(i); opened = 1u; break; }
        }
        if (!opened) cmd_push_line_P(PSTR("Unknown cmd (help)"));
    }
    uos_coproc_cmd_lines = cmd_line_cnt;
    mark_cmd_body_dirty();
}

/* =========================================================================
 * App Renderers (Executed on ESP8266 Coprocessor via FB_DRAW)
 * ========================================================================= */
static void draw_window(uint8_t id, uint8_t is_top) {
    const WmWindow *w = &wins[id];
    if (!(w->flags & WIN_OPEN) || (w->flags & WIN_MIN)) return;
    int16_t x = w->x, y = w->y;
    uint16_t ww = w->w, wh = w->h;
    dw_x = x; dw_y = y;

    if (x >= cur_dx1 || y >= cur_dy1 ||
        x + (int16_t)ww + 2 <= cur_dx0 || y + (int16_t)wh + 2 <= cur_dy0) return;

    uint8_t client_only = (uint8_t)(
        cur_dx0 >= x + 4 && cur_dy0 >= y + 16 &&
        cur_dx1 <= x + (int16_t)ww - 4 && cur_dy1 <= y + (int16_t)wh - 4);

    if (!client_only) {
        if (!cp_clip_intersect(0, 0, UZEOS_SCREEN_W, UZEOS_TASKBAR_Y)) return;
        if (!(w->flags & WIN_MAX)) {
            cp_rect((int16_t)(x + 2), (int16_t)(y + (int16_t)wh), ww, 1, 0);
            cp_rect((int16_t)(x + (int16_t)ww), (int16_t)(y + 2), 1, wh, 0);
        }
        cp_bevel(x, y, ww, wh, 2, 1);
        cp_rect((int16_t)(x + 2), (int16_t)(y + 2), (uint16_t)(ww - 4), 11, is_top ? 3u : 0u);
        if (id == APP_EDIT) cp_text((int16_t)(x + 5), (int16_t)(y + 4), edit_title, 1);
        else if (id == APP_FILES) cp_text((int16_t)(x + 5), (int16_t)(y + 4), fs_cur_path, 1);
        else if (id == APP_WEB) cp_text((int16_t)(x + 5), (int16_t)(y + 4), web_title, 1);
        else cp_text_P((int16_t)(x + 5), (int16_t)(y + 4), (PGM_P)pgm_read_word(&win_titles_pgm[id]), 1);

        cp_btn_P((int16_t)(x + (int16_t)ww - 31), (int16_t)(y + 3), 9, 9, PSTR("-"), 0);
        cp_btn_P((int16_t)(x + (int16_t)ww - 21), (int16_t)(y + 3), 9, 9, PSTR("+"), 0);
        cp_btn_P((int16_t)(x + (int16_t)ww - 11), (int16_t)(y + 3), 9, 9, PSTR("x"), 0);
        cp_bevel((int16_t)(x + 3), (int16_t)(y + 15), (uint16_t)(ww - 6), (uint16_t)(wh - 18), 1, 0);
    }

    if (!cp_clip_intersect((int16_t)(x + 4), (int16_t)(y + 16), (uint16_t)(ww - 8), (uint16_t)(wh - 20))) return;
    if (client_only) {
        cp_rect(cur_dx0, cur_dy0, (uint16_t)(cur_dx1 - cur_dx0), (uint16_t)(cur_dy1 - cur_dy0), 1);
    }

    if (id == APP_FILES) {
        char szbuf[8];
        dw_text_P(6, 18, PSTR("NAME         SIZE"), 0);
        cp_rect((int16_t)(x + 5), (int16_t)(y + 27), (uint16_t)(ww - 22), 1, 2);
        for (uint8_t row = 0; row < 6u; row++) {
            uint8_t idx = (uint8_t)(files_scroll + row);
            if (idx >= fs_count) break;
            uint8_t ry = (uint8_t)(30u + row * 12u);
            if (y + ry + 10 <= cur_dy0 || y + ry - 1 >= cur_dy1) continue;
            FsEntry e; fs_read_entry(idx, &e);
            uint8_t sel = (uint8_t)(idx == files_sel);
            if (sel) cp_rect((int16_t)(x + 5), (int16_t)(y + ry - 1), (uint16_t)(ww - 22), 10, 3);
            if (e.type == FS_TYPE_UZE) {
                uint8_t bc = sel ? 1u : 3u;
                dw_rect(7, ry, 7, 5, bc);
                dw_rect(8, (uint8_t)(ry + 5), 1, 2, bc);
                dw_rect(10, (uint8_t)(ry + 5), 1, 2, bc);
                dw_rect(12, (uint8_t)(ry + 5), 1, 2, bc);
                dw_text(16, ry, e.name, sel ? 1u : 0u);
            } else if (e.type == FS_TYPE_DIR) {
                dw_text_P(7, ry, PSTR("/"), sel ? 1u : 3u);
                dw_text(13, ry, e.name, sel ? 1u : 0u);
            } else {
                dw_text(7, ry, e.name, sel ? 1u : 0u);
            }
            if (e.type == FS_TYPE_DIR) dw_text_P(98, ry, PSTR("<DIR>"), sel ? 1u : 3u);
            else { fmt_i32(szbuf, e.size); dw_text(98, ry, szbuf, sel ? 1u : 0u); }
        }
        cp_scrollbar((int16_t)(x + (int16_t)ww - 15), (int16_t)(y + 28), 74, files_scroll, 6u, fs_count);
        uint8_t fy = (uint8_t)(wh - 19u);
        dw_btn_bar(fy, 13, btns_files_pgm, 3u, fs_drive_unfs ? 4u : 2u);
        fmt_i32(szbuf, (int32_t)unfs_total_blks * 4L); strcat_P(szbuf, PSTR("K"));
        dw_text(96, (uint8_t)(fy + 3u), szbuf, 0);
    } else if (id == APP_EDIT) {
        uint16_t base = doc_slot_addr(edit_doc_slot), pos = 0u;
        uint8_t lno = 0u, drawn = 0u;
        char line[26];
        while (pos < edit_len && drawn < 6u) {
            uint8_t n = 0u;
            while (pos < edit_len && n < 24u) {
                uint8_t c = 0u; UosSpiRead(DOC_SPI_BANK, (uint16_t)(base + pos), &c, 1u); pos++;
                if (c == '\n') break;
                line[n++] = (char)c;
            }
            line[n] = 0;
            if (lno >= edit_scroll) {
                uint8_t ly = (uint8_t)(19u + drawn * 10u);
                if (y + ly + 9 > cur_dy0 && y + ly < cur_dy1) dw_text(7, ly, line, 0);
                drawn++;
            }
            lno++;
        }
        cp_scrollbar((int16_t)(x + (int16_t)ww - 15), (int16_t)(y + 17), 66, edit_scroll, 6u, edit_count_lines());
        uint8_t ky0 = (uint8_t)(wh - 54u);
        if (cur_dy1 > y + ky0 - 2) {
            cp_rect((int16_t)(x + 5), (int16_t)(y + ky0 - 2), (uint16_t)(ww - 10), 1, 2);
            static PGM_P const krows[3] = { kb_row0_pgm, kb_row1_pgm, kb_row2_pgm };
            char ks[2]; ks[1] = 0;
            for (uint8_t r = 0; r < 3u; r++) {
                uint8_t ky = (uint8_t)(ky0 + r * 12u);
                if (y + ky + 11 <= cur_dy0 || y + ky >= cur_dy1) continue;
                for (uint8_t c = 0; c < 13u; c++) {
                    uint8_t kx = (uint8_t)(6u + c * 12u);
                    dw_bevel(kx, ky, 11, 11, 2, 1);
                    ks[0] = (char)pgm_read_byte(krows[r] + c);
                    dw_text((uint8_t)(kx + 3u), (uint8_t)(ky + 2u), ks, 0);
                }
            }
            uint8_t by = (uint8_t)(ky0 + 36u);
            if (y + by + 12 > cur_dy0 && y + by < cur_dy1) dw_btn_bar(by, 12, btns_edit_pgm, 6u, 32u);
        }
    } else if (id == APP_PAINT) {
        if (cur_dy0 < y + 34) {
            for (uint8_t c = 0; c < 4u; c++) dw_bevel((uint8_t)(6u + c * 11u), 18, 10, 12, c, (uint8_t)(paint_color != c));
            dw_btn_bar(18, 12, btns_paint_pgm, 6u, (uint8_t)(1u << paint_tool));
        }
        if (cur_dy1 > y + 33) {
            dw_bevel(27, 34, PAINT_W + 2u, PAINT_H + 2u, 1, 0);
            cp_sprite(SLOT_PAINT, (int16_t)(x + 28), (int16_t)(y + 35), PAINT_W, PAINT_H);
            dw_btn_P(6, 35, 20, 14, PSTR("Clr"), 0);
        }
    } else if (id == APP_MINES) {
        char buf[8];
        if (cur_dy0 < y + 32) {
            dw_bevel(7, 18, 32, 13, 0, 0);
            fmt_i32(buf, (int32_t)(MINE_TOTAL - mine_flags)); dw_text(17, 21, buf, 1);
            dw_btn_P(52, 18, 28, 13, mine_state == 1u ? PSTR("B)") : (mine_state == 2u ? PSTR("X(") : PSTR(":)")), 0);
        }
        char chs[2]; chs[1] = 0;
        for (uint8_t r = 0; r < MINE_H; r++) {
            uint8_t gy = (uint8_t)(35u + r * 13u);
            if (y + gy + 12 <= cur_dy0 || y + gy >= cur_dy1) continue;
            for (uint8_t c = 0; c < MINE_W; c++) {
                uint8_t cell = mine_rd((uint8_t)(r * MINE_W + c)), gx = (uint8_t)(11u + c * 14u);
                if (cell & MC_OPEN) {
                    dw_bevel(gx, gy, 13, 12, 1, 0);
                    if (cell & MC_MINE) cp_circle((int16_t)(x + gx + 6), (int16_t)(y + gy + 6), 3, 0, 0);
                    else if ((cell & 0x0Fu) > 0u) { chs[0] = (char)('0' + (cell & 0x0Fu)); dw_text((uint8_t)(gx + 4), (uint8_t)(gy + 3), chs, ((cell & 0x0Fu) == 1u) ? 3u : 0u); }
                } else {
                    dw_bevel(gx, gy, 13, 12, 2, 1);
                    if (cell & MC_FLAG) { chs[0] = 'F'; dw_text((uint8_t)(gx + 4), (uint8_t)(gy + 3), chs, 3u); }
                }
            }
        }
    } else if (id == APP_CALC) {
        char buf[16], ks[2]; ks[1] = 0;
        if (cur_dy0 < y + 34) {
            cp_bevel((int16_t)(x + 7), (int16_t)(y + 19), (uint16_t)(ww - 14), 14, 0, 0);
            fmt_i32(buf, calc_cur); dw_text(12, 23, buf, 1);
        }
        if (cur_dy1 > y + 36) {
            for (uint8_t r = 0; r < 4u; r++) {
                for (uint8_t c = 0; c < 4u; c++) {
                    uint8_t bx = (uint8_t)(7u + c * 25u), by = (uint8_t)(37u + r * 15u);
                    dw_bevel(bx, by, 23, 13, 2, 1);
                    ks[0] = (char)pgm_read_byte(&calc_kmap_pgm[r * 4u + c]);
                    dw_text((uint8_t)(bx + 9), (uint8_t)(by + 3), ks, 0);
                }
            }
            dw_btn_P(7, 98, 48, 12, PSTR("Copy"), 0);
            dw_btn_P(58, 98, 48, 12, PSTR("Paste"), 0);
        }
    } else if (id == APP_CTRL) {
        for (uint8_t i = 0; i < NUM_PRESET_THEMES; i++) {
            dw_btn_P((uint8_t)(6u + (i & 1u) * 86u), (uint8_t)(18u + (i >> 1) * 13u), 84, 12, themes_pgm[i].name, (uint8_t)(i == cur_theme));
        }
        dw_text_P(6, 72, PSTR("Custom 4+4:"), 0);
        for (uint8_t i = 0; i < 8u; i++) {
            uint8_t sx = (uint8_t)(74u + i * 13u);
            dw_bevel(sx, 71, 12, 10, (ctrl_pal_sel == i) ? 3u : 2u, (uint8_t)(ctrl_pal_sel != i));
            char d[2] = { (i < 4u) ? (char)('0' + i) : (char)('A' + i - 4u), 0 };
            dw_text((uint8_t)(sx + 3u), 73, d, (ctrl_pal_sel == i) ? 1u : 0u);
        }
        uint8_t pv = (ctrl_pal_sel < 4u) ? custom_ws[ctrl_pal_sel] : custom_tb[ctrl_pal_sel - 4u];
        char rgb[10]; strcpy_P(rgb, PSTR("R0 G0 B0"));
        rgb[1] = (char)('0' + (pv & 7u)); rgb[4] = (char)('0' + ((pv >> 3) & 7u)); rgb[7] = (char)('0' + ((pv >> 6) & 3u));
        dw_text(6, 87, rgb, 0);
        dw_btn_bar(85, 12, btns_rgb_pgm, 4u, (cur_theme == THEME_CUSTOM) ? 8u : 0u);
        dw_text_P(6, 103, PSTR("Wall:"), 0);
        dw_btn_bar(100, 12, btns_wall_pgm, 5u, (uint8_t)(1u << cur_wallpaper));
        dw_btn_P(6,  115, 84, 12, uze_return_en ? PSTR("BL6 Ret:ON") : PSTR("BL6 Ret:OFF"), 0);
        dw_btn_P(93, 115, 83, 12, uze_skip_warn ? PSTR("Warn:OFF") : PSTR("Warn:ON"), 0);
        dw_btn_P(6,  130, 170, 12, coproc_flash_ok ? PSTR("Save Settings/Docs/Paint") : PSTR("ESP Flash Unavailable"), 1);
    } else if (id == APP_CMD) {
        if (cur_dy0 < y + 106) {
            int16_t f0 = (cur_dy0 > y + 16) ? cur_dy0 : (int16_t)(y + 16);
            int16_t f1 = (cur_dy1 < y + 106) ? cur_dy1 : (int16_t)(y + 106);
            if (f0 < f1) cp_rect((int16_t)(x + 4), f0, (uint16_t)(ww - 19u), (uint16_t)(f1 - f0), 0);
            draw_log_lines((int16_t)(x + 7), (int16_t)(y + 18), CMD_SPI_ADDR, cmd_scroll, cmd_line_cnt, 8u, 1u, 3u, '>');
            if (y + 102 > cur_dy0 && y + 92 < cur_dy1) {
                dw_text_P(7, 93, PSTR("UNOS>"), 3);
                if (cmd_in_len) dw_text(39, 93, cmd_in, 1);
                dw_rect((uint8_t)(39u + cmd_in_len * 6u), 100, 5, 1, 1);
            }
            cp_scrollbar((int16_t)(x + (int16_t)ww - 15), (int16_t)(y + 17), 88, cmd_scroll, 8u, cmd_line_cnt);
        }
        if (cur_dy1 > y + 106) dw_btn_bar(108, 13, btns_cmd_pgm, 5u, 0u);
    } else if (id == APP_MUSIC) {
        if (cur_dy0 < y + 62) {
            if (cur_dy0 < y + 44) {
                cp_bevel((int16_t)(x + 7), (int16_t)(y + 19), (uint16_t)(ww - 14u), 42, 0, 0);
                if (radio_mode) dw_text(12, 22, radio_label, 1);
                else dw_text_P(12, 22, (PGM_P)pgm_read_word(&music_names_pgm[music_track % MUSIC_NUM_TRACKS]), 1);
                char st[22];
                if (radio_mode) {
                    if (!music_playing) strcpy_P(st, PSTR("RADIO STOP  V:"));
                    else if (!radio_connected) strcpy_P(st, PSTR("UMX1 CONNECTING..."));
                    else if (!radio_started) strcpy_P(st, PSTR("BUFFERING ADPCM..."));
                    else { strcpy_P(st, radio_half_rate ? PSTR("LIVE 0b 7.8k V:") : PSTR("LIVE 0b 15k  V:")); st[5] = (char)('0' + (radio_bits & 7u)); }
                    if (!music_playing || radio_started) { uint8_t sl = (uint8_t)strlen(st); st[sl] = (char)('0' + music_vol); st[sl + 1u] = 0; }
                } else {
                    strcpy_P(st, music_playing ? PSTR("PLAYING  VOL:") : PSTR("STOPPED  VOL:"));
                    uint8_t sl = (uint8_t)strlen(st); st[sl] = (char)('0' + music_vol); st[sl + 1u] = 0;
                }
                dw_text(12, 33, st, music_playing ? 3u : 2u);
            } else {
                cp_rect((int16_t)(x + 9), (int16_t)(y + 44), (uint16_t)(ww - 18u), 15, 0);
            }
            for (uint8_t ch = 0; ch < 3u; ch++) {
                uint8_t vy = (uint8_t)(45u + ch * 5u);
                uint8_t bw = (uint8_t)(music_vu[ch] * 5u); if (bw > 120u) bw = 120u;
                dw_rect(12, vy, 120, 3, 2);
                if (bw) dw_rect(12, vy, bw, 3, (ch == 0u) ? 1u : 3u);
            }
        }
        if (cur_dy1 > y + 64) {
            dw_btn_bar(66, 16, btns_mus1_pgm, 5u, music_playing ? 2u : 0u);
            if (music_playing) dw_btn_P(31, 66, 46, 16, PSTR("Stop"), 1);
        }
        if (cur_dy1 > y + 84) {
            dw_btn_bar(86, 16, btns_mus2_pgm, 3u, (uint8_t)((radio_mode ? 2u : 1u) | (radio_half_rate ? 4u : 0u)));
            if (!radio_half_rate) dw_btn_P(103, 86, 44, 16, PSTR("15k"), 0);
        }
    } else if (id == APP_MON) {
        uint16_t fr = avr_free_ram();
        dw_kv_P(19, PSTR("AVR Free:"), fr, PSTR("B"));
        dw_rect(7, 29, 148, 6, 2);
        dw_rect(7, 29, (uint8_t)(((4096u - fr) * 148ul) / 4096ul), 6, 3);
        dw_kv_P(39, PSTR("Radio:"), radio_fill, PSTR("/16K"));
        dw_rect(7, 49, 148, 6, 2);
        dw_rect(7, 49, (uint8_t)(((uint32_t)radio_fill * 148ul) / RADIO_RING_SZ), 6, 3);
        dw_kv_P(59, PSTR("UNOSFS:"), (int32_t)unfs_total_blks * 4L, PSTR("K"));
        dw_kv_P(70, radio_connected ? PSTR("UMX1:ON UR:") : PSTR("UMX1:OFF UR:"), radio_underruns, NULL);
        dw_kv_P(81, PSTR("Frames:"), uos_coproc_frames, NULL);
        dw_btn_P(7,  104, 72, 13, PSTR("Refresh"),   0);
        dw_btn_P(84, 104, 76, 13, PSTR("Close All"), 0);
    } else if (id == APP_SNAKE) {
        char sc[22], n[6];
        strcpy_P(sc, PSTR("Sc:")); fmt_i32(n, snake_score); strcat(sc, n);
        strcat_P(sc, PSTR(" Hi:")); fmt_i32(n, snake_best); strcat(sc, n);
        dw_text(7, 19, sc, 0);
        dw_btn_P(92, 17, 32, 12, PSTR("New"), 0);
        dw_bevel(10, 31, SNAKE_W * 6u + 2u, SNAKE_H * 6u + 2u, 0, 0);
        dw_rect((uint8_t)(12u + snake_fx * 6u), (uint8_t)(33u + snake_fy * 6u), 4, 4, 3);
        for (uint8_t i = 0; i < snake_len; i++) {
            dw_rect((uint8_t)(11u + SNAKE_PX(i) * 6u), (uint8_t)(32u + SNAKE_PY(i) * 6u), 5, 5, (i == 0u) ? 1u : 2u);
        }
        if (!snake_alive) dw_text_P(36, 59, PSTR("GAME OVER"), 3);
        dw_btn_bar(102, 13, btns_snake_pgm, 4u, 0u);
    } else if (id == APP_IMG) {
        dw_text(7, 18, img_caption, 0);
        dw_bevel(19, 28, IMG_W + 2u, IMG_H + 2u, 0, 0);
        cp_sprite(SLOT_IMAGE, (int16_t)(x + 20), (int16_t)(y + 29), IMG_W, IMG_H);
        dw_btn_bar(90, 14, btns_img_pgm, 4u, 8u);
    } else if (id == APP_UAPP) {
        dw_btn_bar(18, 12, btns_uapp_pgm, 4u, (uint8_t)(1u << uapp_mode));
        if (uapp_mode == UAPP_MODE_Z80_SHELL) {
            cp_rect((int16_t)(x + 6), (int16_t)(y + 32), (uint16_t)(ww - 12u), 76, 0);
            draw_log_lines((int16_t)(x + 8), (int16_t)(y + 34), Z80_SPI_ADDR, uapp_scroll, uapp_line_cnt, 7u, 1u, 3u, 'Z');
            dw_text_P(8, 98, PSTR("Z80>"), 3);
            if (uapp_in_len) dw_text(34, 98, uapp_in, 1);
            dw_rect((uint8_t)(34u + uapp_in_len * 6u), 105, 5, 1, 1);
            char st[28], hx[6];
            strcpy_P(st, PSTR("PC:")); fmt_hex16(hx, uapp_last_pc); strcat(st, hx);
            strcat_P(st, PSTR(" CYC:")); fmt_i32(hx, (int32_t)uapp_last_cyc); strcat(st, hx);
            dw_text(8, 112, st, 0);
        } else if (uapp_mode == UAPP_MODE_VM_BOUNCE) {
            dw_bevel(20, 34, 144, 72, 0, 0);
            for (uint8_t i = 0; i < 4u; i++) {
                cp_circle((int16_t)(x + 20 + uapp_balls[i * 4u]), (int16_t)(y + 34 + uapp_balls[i * 4u + 1u]),
                          4u, (uint8_t)((i & 1u) ? 1u : 3u), 0u);
            }
            char st[24], n[8]; strcpy_P(st, PSTR("ESP VM Tick:")); fmt_i32(n, uapp_vm_tick); strcat(st, n);
            dw_text(8, 112, st, 0);
        } else {
            dw_bevel(41, 34, IMG_W + 2u, IMG_H + 2u, 0, 0);
            cp_sprite(SLOT_IMAGE, (int16_t)(x + 42), (int16_t)(y + 35), IMG_W, IMG_H);
            dw_text_P(8, 112, uapp_mandel_done ? PSTR("Q16.16 VM Mandelbrot OK") : PSTR("Computing on ESP VM..."), 0);
        }
    } else if (id == APP_CHAT) {
        char hdr[26], n[6];
        strcpy_P(hdr, radio_connected ? PSTR("UMX1 Online:") : PSTR("Offline (Local):"));
        fmt_i32(n, chat_users); strcat(hdr, n);
        dw_text(6, 18, hdr, 3);
        cp_rect((int16_t)(x + 6), (int16_t)(y + 28), (uint16_t)(ww - 22u), 74, 0);
        draw_log_lines((int16_t)(x + 8), (int16_t)(y + 30), CHAT_SPI_ADDR, chat_scroll, chat_line_cnt, 8u, 1u, 3u, '=');
        cp_scrollbar((int16_t)(x + (int16_t)ww - 15), (int16_t)(y + 28), 74, chat_scroll, 8u, chat_line_cnt);
        dw_bevel(6, 106, 126, 16, 1, 0);
        if (chat_in_len) dw_text(9, 110, chat_in, 0);
        else dw_text_P(9, 110, PSTR("Type msg + Enter"), 2);
        dw_btn_P(134, 106, 24, 16, PSTR("Hi"), 0);
        dw_btn_P(160, 106, 24, 16, PSTR("Go"), 1);
    } else if (id == APP_WEB) {
        dw_btn_bar(18, 12, btns_web_pgm, 5u, 16u);
        cp_bevel((int16_t)(x + 6), (int16_t)(y + 32), (uint16_t)(ww - 12u), 12, 1, 0);
        dw_text(9, 34, web_url, 3);
        cp_bevel((int16_t)(x + 6), (int16_t)(y + 46), (uint16_t)(ww - 22u), 82, 1, 0);
        draw_log_lines((int16_t)(x + 8), (int16_t)(y + 48), WEB_SPI_ADDR, web_scroll, web_line_cnt, 9u, 0u, 3u, '=');
        cp_scrollbar((int16_t)(x + (int16_t)ww - 15), (int16_t)(y + 46), 82, web_scroll, 9u, web_line_cnt);
    }
}

static void composite_dirty_on_coproc(void) {
    if (!has_dirty) return;
    /* Flush any modified Paint/Image pixels into ESP Arena BEFORE compositing */
    paint_flush_dirty_to_esp();
    img_flush_to_esp();

    cur_dx0 = dirty_x0; cur_dy0 = dirty_y0;
    cur_dx1 = dirty_x1; cur_dy1 = dirty_y1;
    has_dirty = 0;

    draw_begin();

    if (cur_dy0 < UZEOS_TASKBAR_Y) {
        uint8_t top_id = top_visible_win();
        uint8_t dlg_occludes = (uint8_t)(
            dlg_open && cur_dy1 <= UZEOS_TASKBAR_Y &&
            cur_dx0 >= DLG_X && cur_dy0 >= DLG_Y &&
            cur_dx1 <= DLG_X + DLG_W && cur_dy1 <= DLG_Y + DLG_H);
        uint8_t top_occludes = 0;
        if (!dlg_open && !start_open && top_id != 0xFFu && cur_dy1 <= UZEOS_TASKBAR_Y) {
            const WmWindow *tw = &wins[top_id];
            if (cur_dx0 >= tw->x && cur_dy0 >= tw->y &&
                cur_dx1 <= tw->x + (int16_t)tw->w && cur_dy1 <= tw->y + (int16_t)tw->h) {
                top_occludes = 1;
            }
        }

        if (dlg_occludes) {
            draw_uze_dialog();
        } else if (top_occludes) {
            draw_window(top_id, 1u);
        } else {
            if (cp_clip_intersect(0, 0, UZEOS_SCREEN_W, UZEOS_TASKBAR_Y)) {
                int16_t wy1 = (cur_dy1 < UZEOS_TASKBAR_Y) ? cur_dy1 : UZEOS_TASKBAR_Y;
                cp_wallpaper_tile(cur_wallpaper, cur_dx0, cur_dy0, cur_dx1, wy1);

                if (cur_dx0 < 40) {
                    static const char i0[] PROGMEM = "Files";
                    static const char i1[] PROGMEM = "Edit";
                    static const char i2[] PROGMEM = "Paint";
                    static const char i3[] PROGMEM = "Mines";
                    static const char i4[] PROGMEM = "Calc";
                    static const char i5[] PROGMEM = ".UZE";
                    static const char *const ilbl[NUM_ICONS16] PROGMEM = { i0, i1, i2, i3, i4, i5 };
                    for (uint8_t i = 0; i < NUM_ICONS16; i++) {
                        int16_t iy = (int16_t)(6 + i * 32);
                        if (iy + 30 <= cur_dy0 || iy >= cur_dy1) continue;
                        cp_bevel(9, iy, 20, 20, 2, 1);
                        cp_icon16(11, (int16_t)(iy + 2), i, 0);
                        cp_text_P(5, (int16_t)(iy + 21), (PGM_P)pgm_read_word(&ilbl[i]), 1);
                    }
                }
            }

            for (uint8_t i = 0; i < NUM_WINS; i++) {
                draw_window(zorder[i], (uint8_t)(zorder[i] == top_id));
            }
            if (dlg_open) draw_uze_dialog();
        }

        /* Compact 2-Column Start Menu (All 14 Apps + Cascade + Save Flash) */
        if (start_open && cp_clip_intersect(2, START_Y, START_W, (uint16_t)(UZEOS_TASKBAR_Y - START_Y))) {
            static const char m0[]  PROGMEM = "Files";
            static const char m1[]  PROGMEM = "Text Edit";
            static const char m2[]  PROGMEM = "Paint";
            static const char m3[]  PROGMEM = "Mines";
            static const char m4[]  PROGMEM = "Calc";
            static const char m5[]  PROGMEM = "Control";
            static const char m6[]  PROGMEM = "Cmd Shell";
            static const char m7[]  PROGMEM = "Radio/Mus";
            static const char m8[]  PROGMEM = "Sys Mon";
            static const char m9[]  PROGMEM = "Snake";
            static const char m10[] PROGMEM = "Img View";
            static const char m11[] PROGMEM = "Z80/.UAPP";
            static const char m12[] PROGMEM = "Uze Chat";
            static const char m13[] PROGMEM = "Web/Goph";
            static const char m14[] PROGMEM = "Cascade";
            static const char m15[] PROGMEM = "SaveAll";
            static const char *const mitems[16] PROGMEM = {
                m0, m1, m2, m3, m4, m5, m6, m7, m8, m9, m10, m11, m12, m13, m14, m15
            };
            cp_bevel(2, START_Y, START_W - 2, (uint16_t)(UZEOS_TASKBAR_Y - START_Y), 2, 1);
            cp_rect(4, START_Y + 2, START_W - 6, 12, 3);
            cp_text_P(8, START_Y + 5, PSTR("UNOS Workstation 2.0"), 1);
            cp_rect(82, START_Y + 15, 1, (uint16_t)(UZEOS_TASKBAR_Y - START_Y - 17), 0);
            for (uint8_t i = 0; i < 16u; i++) {
                int16_t mx = (i < 8u) ? 7 : 86;
                int16_t my = (int16_t)(START_Y + 17 + (i & 7u) * 11);
                cp_text_P(mx, my, (PGM_P)pgm_read_word(&mitems[i]), 0);
            }
        }
    }

    /* Enterprise-128 4+4 Taskbar */
    if (cur_dy1 > UZEOS_TASKBAR_Y &&
        cp_clip_intersect(0, UZEOS_TASKBAR_Y, UZEOS_SCREEN_W, UZEOS_TASKBAR_H)) {
        uint8_t top_id = top_visible_win();
        uint8_t open_cnt = 0;
        for (uint8_t i = 0; i < NUM_WINS; i++) if (wins[i].flags & WIN_OPEN) open_cnt++;
        uint16_t tab_w = (open_cnt <= 4u) ? 46u : (uint16_t)(196u / open_cnt);
        if (tab_w < 24u) tab_w = 24u;

        cp_rect(0, UZEOS_TASKBAR_Y, UZEOS_SCREEN_W, UZEOS_TASKBAR_H, 2);
        cp_rect(0, UZEOS_TASKBAR_Y, UZEOS_SCREEN_W, 1, 1);
        cp_bevel(2, (int16_t)(UZEOS_TASKBAR_Y + 2), 38, 12, 3, (uint8_t)!start_open);
        cp_text_P(6, (int16_t)(UZEOS_TASKBAR_Y + 5), PSTR("UNOS"), 0);

        int16_t bx = 43;
        for (uint8_t i = 0; i < NUM_WINS && bx + (int16_t)tab_w <= 243; i++) {
            if (!(wins[i].flags & WIN_OPEN)) continue;
            uint8_t is_active = (uint8_t)(i == top_id);
            cp_bevel(bx, (int16_t)(UZEOS_TASKBAR_Y + 2), (uint16_t)(tab_w - 2u), 12,
                     is_active ? 3u : 2u, (uint8_t)!is_active);
            cp_text_P((int16_t)(bx + 3), (int16_t)(UZEOS_TASKBAR_Y + 5),
                      (PGM_P)pgm_read_word(&win_tabs_pgm[i]), is_active ? 0u : 1u);
            bx = (int16_t)(bx + (int16_t)tab_w);
        }

        char clk[8];
        clk[0] = (char)('0' + (clk_hour / 10u));
        clk[1] = (char)('0' + (clk_hour % 10u));
        clk[2] = (clk_sec & 1u) ? ':' : ' ';
        clk[3] = (char)('0' + (clk_min / 10u));
        clk[4] = (char)('0' + (clk_min % 10u));
        clk[5] = 0;
        cp_bevel(244, (int16_t)(UZEOS_TASKBAR_Y + 2), 42, 12, 0, 0);
        cp_text(249, (int16_t)(UZEOS_TASKBAR_Y + 5), clk, 3);
    }

    draw_flush();

    uos_coproc_active_win = top_visible_win();
    uos_coproc_calc_val   = calc_cur;
    uos_coproc_edit_len   = edit_len;
    uos_coproc_paint_cnt  = paint_ops;
    uos_coproc_mine_open  = mine_opened;
    uos_coproc_mine_flags = mine_flags;

    stream_y = (uint16_t)cur_dy0;
    stream_y_end = (uint16_t)cur_dy1;
}

static uint8_t stream_next_chunk(void) {
    if (stream_y >= stream_y_end) { streaming = 0; uos_coproc_frames++; return 0; }
    uint16_t rem = (uint16_t)(stream_y_end - stream_y);
    uint16_t max_rows = (radio_mode && music_playing) ? 2u : UCP_CHUNK_ROWS;
    uint16_t want = (rem > max_rows) ? max_rows : rem;
    coproc_cmd_fb_read_lines_t rl = { stream_y, want, COPROC_FB_PACK_DIRTY_RLE, 0 };
    coproc_tx_frame(COPROC_CMD_FB_READ_LINES, &rl, sizeof(rl));
    if (!coproc_recv_reply(COPROC_RSP_FB_LINES, 300000ul)) {
        uos_coproc_err = 5; streaming = 0; return 0;
    }
    const uint8_t *pl = ucp_avr_rx_payload(&ucp_rx);
    uint16_t plen = ucp_rx.hdr.length;
    if (plen < sizeof(coproc_rsp_fb_lines_t)) { streaming = 0; return 0; }
    coproc_rsp_fb_lines_t rh; memcpy(&rh, pl, sizeof(rh));
    uint16_t lines = rh.line_count;
    uint16_t mask_bytes = (uint16_t)((lines + 7u) / 8u);
    const uint8_t *src = pl + sizeof(rh);
    uint16_t slen = (uint16_t)(plen - sizeof(rh));
    if (mask_bytes <= slen) {
        const uint8_t *dmask = src;
        uint16_t pos = mask_bytes;
        uint8_t had_dirty = 0;
        for (uint16_t i = 0; i < lines; i++) {
            if (dmask[i >> 3] & (uint8_t)(1u << (i & 7u))) { had_dirty = 1; break; }
        }
        if (had_dirty) {
            int16_t cy = UosCursorY();
            uint8_t hit_cur = (uint8_t)(cy + 10 > (int16_t)rh.start_line &&
                                        cy < (int16_t)(rh.start_line + lines));
            if (hit_cur) UosCursorHide();
            for (uint16_t i = 0; i < lines; i++) {
                if (!(dmask[i >> 3] & (uint8_t)(1u << (i & 7u)))) continue;
                uint16_t y = (uint16_t)(rh.start_line + i);
                pos = (uint16_t)(pos + ucp_avr_decode_rle_line(
                    src + pos, (uint16_t)(slen - pos), row_buf, UZEOS_FB_STRIDE, 0u));
                if (y < UZEOS_SCREEN_H) {
                    UosAudioService();
                    UosSpiWrite(UZEOS_FB_BANK, (uint16_t)(y * UZEOS_FB_STRIDE), row_buf, UZEOS_FB_STRIDE);
                    UosAudioService();
                    uos_coproc_dirty_rows++;
                }
            }
            if (hit_cur) UosCursorShow();
        }
    }
    stream_y = (uint16_t)(stream_y + (lines ? lines : want));
    if (stream_y >= stream_y_end) { streaming = 0; uos_coproc_frames++; }
    return 1;
}

static void cycle_open_window(void) {
    uint8_t top = top_visible_win();
    for (uint8_t step = 1u; step <= NUM_WINS; step++) {
        uint8_t id = (uint8_t)(((top == 0xFFu ? 0u : top) + step) % NUM_WINS);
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

static void handle_key(uint8_t key, uint8_t mods) __attribute__((noinline));
static void cmd_submit_input(void) __attribute__((noinline));
static void cmd_submit_input(void) {
    char rb[CMD_IN_MAX]; memcpy(rb, cmd_in, CMD_IN_MAX);
    cmd_in_len = 0; cmd_in[0] = 0; cmd_execute(rb);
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

    if (key == UOS_KEY_ESC) {
        start_open ^= 1u; mark_start_menu_dirty(); mark_dirty_taskbar();
        return;
    }
    if (key >= UOS_KEY_F1 && key <= UOS_KEY_F5) {
        start_open = 0; open_or_focus_win((uint8_t)(key - UOS_KEY_F1));
        return;
    }
    if (key == UOS_KEY_F6 || ((mods & (UOS_MOD_CTRL | UOS_MOD_ALT)) && key == UOS_KEY_TAB)) {
        start_open = 0; cycle_open_window();
        return;
    }

    uint8_t top = top_visible_win();
    if (top == 0xFFu) return;

    if (top == APP_EDIT) {
        if ((mods & UOS_MOD_CTRL) && (key == 's' || key == 'S')) {
            edit_save_active(); mark_edit_text_dirty();
        } else if ((mods & UOS_MOD_CTRL) && (key == 'c' || key == 'C')) {
            edit_copy_to_clip();
        } else if ((mods & UOS_MOD_CTRL) && (key == 'v' || key == 'V')) {
            edit_paste_from_clip(); mark_edit_text_dirty();
        } else if (key == UOS_KEY_UP && edit_scroll > 0u) {
            edit_scroll--; mark_edit_text_dirty();
        } else if (key == UOS_KEY_DOWN && edit_scroll + 6u < edit_count_lines()) {
            edit_scroll++; mark_edit_text_dirty();
        } else if (key == UOS_KEY_BKSP || key == UOS_KEY_DEL) {
            edit_backspace(); mark_edit_text_dirty();
        } else if (key == UOS_KEY_ENTER) {
            edit_append_char('\n'); mark_edit_text_dirty();
        } else if (key >= 0x20u && key <= 0x7Eu) {
            edit_append_char((char)key); mark_edit_text_dirty();
        }
    } else if (top == APP_CALC) {
        if ((mods & UOS_MOD_CTRL) && (key == 'c' || key == 'C')) {
            char b[16]; fmt_i32(b, calc_cur); clip_set_buf(b, (uint8_t)strlen(b)); return;
        } else if ((mods & UOS_MOD_CTRL) && (key == 'v' || key == 'V')) {
            char b[16]; uint8_t n = clip_get_buf(b, sizeof(b));
            for (uint8_t i = 0; i < n; i++) if (b[i] >= '0' && b[i] <= '9') calc_press(b[i]);
            mark_calc_lcd_dirty(); return;
        }
        if (key == UOS_KEY_ENTER) key = '=';
        else if (key == UOS_KEY_BKSP || key == 'c') key = 'C';
        if ((key >= '0' && key <= '9') || key == '+' || key == '-' ||
            key == '*' || key == '/' || key == '=' || key == 'C') {
            calc_press((char)key); mark_calc_lcd_dirty();
        }
    } else if (top == APP_FILES) {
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
    } else if (top == APP_CTRL) {
        if (key >= '1' && key <= '8') { apply_theme((uint8_t)(key - '1')); mark_win_dirty(APP_CTRL); }
    } else if (top == APP_MINES) {
        if (key == 'r' || key == 'R' || key == UOS_KEY_ENTER) {
            mines_reset((uint8_t)(uos_audio_frame_counter + 1u)); mark_mines_client_dirty();
        }
    } else if (top == APP_PAINT) {
        if (key >= '1' && key <= '4') { paint_color = (uint8_t)(key - '1'); mark_paint_toolbar_dirty(); }
        else if (key == 'z' || key == 'Z') { paint_swap_undo(); mark_paint_canvas_dirty(); }
        else if (key == 'x' || key == 'X') { paint_save_undo(); paint_clear_canvas(1u); mark_paint_canvas_dirty(); }
    } else if (top == APP_CMD) {
        if ((mods & UOS_MOD_CTRL) && (key == 'v' || key == 'V')) {
            char b[20]; uint8_t n = clip_get_buf(b, sizeof(b));
            for (uint8_t i = 0; i < n && cmd_in_len + 1u < CMD_IN_MAX; i++) {
                if (b[i] >= 0x20 && b[i] <= 0x7E) cmd_in[cmd_in_len++] = b[i];
            }
            cmd_in[cmd_in_len] = 0; mark_cmd_prompt_dirty();
        } else if (key == UOS_KEY_UP && cmd_scroll > 0u) { cmd_scroll--; mark_cmd_body_dirty(); }
        else if (key == UOS_KEY_DOWN && cmd_scroll + 8u < cmd_line_cnt) { cmd_scroll++; mark_cmd_body_dirty(); }
        else {
            uint8_t r = key_edit_line(key, cmd_in, &cmd_in_len, CMD_IN_MAX);
            if (r == 2u) cmd_submit_input();
            else if (r == 1u) mark_cmd_prompt_dirty();
        }
    } else if (top == APP_MUSIC) {
        uint8_t max_t = radio_mode ? RADIO_NUM_STATIONS : MUSIC_NUM_TRACKS;
        if (key == ' ' || key == UOS_KEY_ENTER) {
            music_playing ^= 1u; uos_coproc_music_play = music_playing;
            if (radio_mode) { if (music_playing) radio_open_stream(); else radio_close_stream(); }
            mark_win_dirty(APP_MUSIC);
        } else if (key == UOS_KEY_LEFT || key == UOS_KEY_RIGHT) {
            music_track = (uint8_t)((music_track + (key == UOS_KEY_LEFT ? max_t - 1u : 1u)) % max_t);
            uos_coproc_music_trk = music_track;
            if (radio_mode && radio_stream_ok == 2u) radio_send_preset();
            mark_music_lcd_dirty();
        }
    } else if (top == APP_SNAKE) {
        if ((key == UOS_KEY_UP || key == 'w' || key == 'W') && snake_dy != 1) { snake_dx = 0; snake_dy = -1; }
        else if ((key == UOS_KEY_DOWN || key == 's' || key == 'S') && snake_dy != -1) { snake_dx = 0; snake_dy = 1; }
        else if ((key == UOS_KEY_LEFT || key == 'a' || key == 'A') && snake_dx != 1) { snake_dx = -1; snake_dy = 0; }
        else if ((key == UOS_KEY_RIGHT || key == 'd' || key == 'D') && snake_dx != -1) { snake_dx = 1; snake_dy = 0; }
        else if (key == 'r' || key == 'R' || key == UOS_KEY_ENTER) { snake_reset(uos_audio_frame_counter); mark_win_dirty(APP_SNAKE); }
    } else if (top == APP_UAPP && uapp_mode == UAPP_MODE_Z80_SHELL) {
        uint8_t r = key_edit_line(key, uapp_in, &uapp_in_len, sizeof(uapp_in));
        if (r == 2u) { char rb[22]; memcpy(rb, uapp_in, sizeof(rb)); uapp_in_len = 0; uapp_in[0] = 0; z80_execute_cmd(rb); }
        else if (r == 1u) mark_win_dirty(APP_UAPP);
    } else if (top == APP_CHAT) {
        if (key == UOS_KEY_UP && chat_scroll > 0u) { chat_scroll--; mark_win_dirty(APP_CHAT); }
        else if (key == UOS_KEY_DOWN && chat_scroll + 8u < chat_line_cnt) { chat_scroll++; mark_win_dirty(APP_CHAT); }
        else {
            uint8_t r = key_edit_line(key, chat_in, &chat_in_len, sizeof(chat_in));
            if (r == 2u) { char msg[24]; memcpy(msg, chat_in, sizeof(msg)); chat_in_len = 0; chat_in[0] = 0; net_chat_send(msg); }
            if (r) mark_win_dirty(APP_CHAT);
        }
    } else if (top == APP_WEB) {
        if (key == UOS_KEY_UP && web_scroll > 0u) { web_scroll--; mark_win_dirty(APP_WEB); }
        else if (key == UOS_KEY_DOWN && web_scroll + 9u < web_line_cnt) { web_scroll++; mark_win_dirty(APP_WEB); }
        else {
            uint8_t r = key_edit_line(key, web_url, &web_url_len, sizeof(web_url));
            if (r == 2u) net_web_fetch(web_url);
            if (r) mark_win_dirty(APP_WEB);
        }
    }
}

/* =========================================================================
 * Pointer & App Event Routing
 * ========================================================================= */
static void handle_pointer(const UosPointerInput *p) __attribute__((noinline));
static void handle_pointer(const UosPointerInput *p) {
    int16_t px = UosCursorX(), py = UosCursorY();
    uint8_t pressed_a = (uint8_t)(p->pressed & UOS_POINTER_PRIMARY);
    uint8_t pressed_b = (uint8_t)(p->pressed & UOS_POINTER_SECONDARY);
    uint8_t held_a    = (uint8_t)(p->buttons & UOS_POINTER_PRIMARY);

    if (p->source != UOS_INPUT_NONE) uos_coproc_input_src = p->source;
    if (p->key != 0u) handle_key(p->key, UosPs2Modifiers());

    if (p->raw_pressed & BTN_START) {
        start_open ^= 1u; mark_start_menu_dirty(); mark_dirty_taskbar();
        return;
    }
    if (p->raw_pressed & BTN_SELECT) {
        start_open = 0; cycle_open_window();
        return;
    }

    /* Active Drag: Window Move, Resize, or Continuous Freehand Paint! */
    if (drag_mode != DRAG_NONE) {
        if (!held_a) { drag_mode = DRAG_NONE; return; }
        uint8_t id = top_visible_win();
        if (id == 0xFFu) { drag_mode = DRAG_NONE; return; }
        WmWindow *w = &wins[id];
        if (drag_mode == DRAG_PAINT && id == APP_PAINT) {
            int16_t lx = (int16_t)(px - (w->x + 28));
            int16_t ly = (int16_t)(py - (w->y + 35));
            if (lx >= 0 && lx < (int16_t)PAINT_W && ly >= 0 && ly < (int16_t)PAINT_H &&
                ((uint8_t)lx != paint_last_x || (uint8_t)ly != paint_last_y)) {
                paint_draw_line(paint_last_x, paint_last_y, lx, ly, paint_color);
                paint_last_x = (uint8_t)lx; paint_last_y = (uint8_t)ly;
                paint_ops++;
                mark_paint_canvas_dirty();
            }
            return;
        } else if (drag_mode == DRAG_MOVE) {
            int16_t nx = (int16_t)(px - drag_ox), ny = (int16_t)(py - drag_oy);
            if (nx < 0) nx = 0; if (ny < 0) ny = 0;
            if (nx + (int16_t)w->w > UZEOS_SCREEN_W) nx = (int16_t)(UZEOS_SCREEN_W - (int16_t)w->w);
            if (ny + (int16_t)w->h > UZEOS_TASKBAR_Y) ny = (int16_t)(UZEOS_TASKBAR_Y - (int16_t)w->h);
            if (nx != w->x || ny != w->y) {
                mark_win_dirty(id); w->x = nx; w->y = ny; mark_win_dirty(id);
            }
        } else if (drag_mode == DRAG_RESIZE) {
            int16_t nw = (int16_t)(px - w->x + 3), nh = (int16_t)(py - w->y + 3);
            if (nw < (int16_t)w->min_w) nw = (int16_t)w->min_w;
            if (nh < (int16_t)w->min_h) nh = (int16_t)w->min_h;
            if (w->x + nw > UZEOS_SCREEN_W) nw = (int16_t)(UZEOS_SCREEN_W - w->x);
            if (w->y + nh > UZEOS_TASKBAR_Y) nh = (int16_t)(UZEOS_TASKBAR_Y - w->y);
            if ((uint16_t)nw != w->w || (uint16_t)nh != w->h) {
                mark_win_dirty(id); w->w = (uint16_t)nw; w->h = (uint16_t)nh; mark_win_dirty(id);
            }
        }
        return;
    }

    if (!pressed_a && !pressed_b) return;

    /* 0. Modal .UZE Dialog */
    if (dlg_open) {
        if (pressed_a) {
            if (px >= DLG_X + DLG_W - 12 && px < DLG_X + DLG_W && py >= DLG_Y + 2 && py < DLG_Y + 14) close_uze_dialog();
            else if (px >= DLG_X + 10 && px < DLG_X + 150 && py >= DLG_Y + 58 && py < DLG_Y + 74) {
                dlg_dont_remind ^= 1u; mark_dlg_dirty();
            } else if (px >= DLG_X + 38 && px < DLG_X + 92 && py >= DLG_Y + 78 && py < DLG_Y + 94) confirm_uze_dialog();
            else if (px >= DLG_X + 104 && px < DLG_X + 164 && py >= DLG_Y + 78 && py < DLG_Y + 94) close_uze_dialog();
        }
        return;
    }

    /* 1. Taskbar */
    if (pressed_a && py >= UZEOS_TASKBAR_Y) {
        if (px < 41) { start_open ^= 1u; mark_start_menu_dirty(); mark_dirty_taskbar(); return; }
        uint8_t open_cnt = 0;
        for (uint8_t i = 0; i < NUM_WINS; i++) if (wins[i].flags & WIN_OPEN) open_cnt++;
        uint16_t tab_w = (open_cnt <= 4u) ? 46u : (uint16_t)(196u / open_cnt);
        if (tab_w < 24u) tab_w = 24u;
        int16_t bx = 43;
        for (uint8_t i = 0; i < NUM_WINS && bx + (int16_t)tab_w <= 243; i++) {
            if (!(wins[i].flags & WIN_OPEN)) continue;
            if (px >= bx && px < bx + (int16_t)tab_w) {
                if (start_open) { start_open = 0; mark_start_menu_dirty(); }
                if (i == top_visible_win()) { mark_win_dirty(i); wins[i].flags |= WIN_MIN; mark_dirty_taskbar(); }
                else open_or_focus_win(i);
                return;
            }
            bx = (int16_t)(bx + (int16_t)tab_w);
        }
        return;
    }

    /* 2. 2-Column Start Menu */
    if (pressed_a && start_open && px >= 2 && px < 2 + START_W && py >= START_Y && py < UZEOS_TASKBAR_Y) {
        start_open = 0; mark_start_menu_dirty(); mark_dirty_taskbar();
        if (py >= START_Y + 15) {
            uint8_t row = (uint8_t)((py - (START_Y + 15)) / 11);
            uint8_t col = (px >= 83) ? 1u : 0u;
            uint8_t item = (uint8_t)(col * 8u + row);
            if (row < 8u) {
                if (item < NUM_WINS) open_or_focus_win(item);
                else if (item == 14u) cascade_windows();
                else if (item == 15u) save_all_to_flash();
            }
        }
        return;
    }
    if (start_open) { start_open = 0; mark_start_menu_dirty(); mark_dirty_taskbar(); }

    /* 3. Windows hit-test (top -> bottom) */
    for (int8_t zi = (int8_t)(NUM_WINS - 1); zi >= 0; zi--) {
        uint8_t id = zorder[zi];
        WmWindow *w = &wins[id];
        if (!(w->flags & WIN_OPEN) || (w->flags & WIN_MIN)) continue;
        if (px < w->x || px >= w->x + (int16_t)w->w || py < w->y || py >= w->y + (int16_t)w->h) continue;

        if (id != top_visible_win()) raise_window(id);

        uint8_t ux = (uint8_t)(px - w->x), uy = (uint8_t)(py - w->y);
        uint8_t ww8 = (w->w > 255u) ? 255u : (uint8_t)w->w;
        uint8_t wh8 = (uint8_t)w->h;

        if (pressed_a && uy < 14u) {
            if (px >= w->x + (int16_t)w->w - 11) {
                mark_win_dirty(id); w->flags &= (uint8_t)~(WIN_OPEN | WIN_MIN | WIN_MAX); mark_dirty_taskbar();
            } else if (px >= w->x + (int16_t)w->w - 21) {
                toggle_max_win(id);
            } else if (px >= w->x + (int16_t)w->w - 31) {
                mark_win_dirty(id); w->flags |= WIN_MIN; mark_dirty_taskbar();
            } else if (!(w->flags & WIN_MAX)) {
                drag_mode = DRAG_MOVE; drag_ox = (int16_t)(px - w->x); drag_oy = (int16_t)(py - w->y);
            }
            return;
        }
        if (pressed_a && !(w->flags & WIN_MAX) &&
            px >= w->x + (int16_t)w->w - 10 && uy >= (uint8_t)(wh8 - 10u)) {
            drag_mode = DRAG_RESIZE; return;
        }

        if (id == APP_FILES && pressed_a) {
            if (ux >= (uint8_t)(ww8 - 16u) && uy >= 28u && uy < 102u) {
                if (uy < 64u) { if (files_scroll > 0u) files_scroll--; }
                else if (files_scroll + 6u < fs_count) files_scroll++;
                mark_files_list_dirty();
            } else if (uy >= (uint8_t)(wh8 - 20u)) {
                int8_t b = hit_btn_bar(ux, btns_files_pgm, 3u);
                if (b == 0) open_fs_entry(files_sel);
                else if (b == 1) { fs_drive_unfs = 0u; sd_load_dir(0ul, "SD:/"); mark_win_dirty(APP_FILES); }
                else if (b == 2) { fs_drive_unfs = 1u; unfs_list_to_files(); mark_win_dirty(APP_FILES); }
            } else if (uy >= 29u && uy < 101u) {
                uint8_t idx = (uint8_t)(files_scroll + (uint8_t)((uy - 29u) / 12u));
                if (idx < fs_count) {
                    if (idx == files_sel) open_fs_entry(idx);
                    else { files_sel = idx; mark_files_list_dirty(); }
                }
            }
        } else if (id == APP_EDIT && pressed_a) {
            uint8_t ky0 = (uint8_t)(wh8 - 54u);
            if (ux >= (uint8_t)(ww8 - 16u) && uy >= 17u && uy < 84u) {
                if (uy < 50u) { if (edit_scroll > 0u) edit_scroll--; }
                else if (edit_scroll + 6u < edit_count_lines()) edit_scroll++;
                mark_edit_text_dirty();
            } else if (uy >= ky0 && uy < (uint8_t)(ky0 + 36u) && ux >= 6u) {
                uint8_t r = (uint8_t)((uy - ky0) / 12u), c = (uint8_t)((ux - 6u) / 12u);
                if (r < 3u && c < 13u) {
                    PGM_P rp = (r == 0u) ? kb_row0_pgm : (r == 1u ? kb_row1_pgm : kb_row2_pgm);
                    edit_append_char((char)pgm_read_byte(rp + c));
                    mark_edit_text_dirty();
                }
            } else if (uy >= (uint8_t)(ky0 + 36u) && uy < (uint8_t)(ky0 + 49u)) {
                int8_t b = hit_btn_bar(ux, btns_edit_pgm, 6u);
                if (b == 0) edit_append_char(' ');
                else if (b == 1) edit_append_char('\n');
                else if (b == 2) edit_backspace();
                else if (b == 3) edit_copy_to_clip();
                else if (b == 4) edit_paste_from_clip();
                else if (b == 5) edit_save_active();
                if (b >= 0) mark_edit_text_dirty();
            }
        } else if (id == APP_PAINT && pressed_a) {
            if (uy >= 18u && uy < 30u) {
                if (ux >= 6u && ux < 50u) {
                    paint_color = (uint8_t)((ux - 6u) / 11u);
                    if (paint_color > 3u) paint_color = 3u;
                    mark_paint_toolbar_dirty();
                } else {
                    int8_t t = hit_btn_bar(ux, btns_paint_pgm, 6u);
                    if (t >= 0 && t < 4) { paint_tool = (uint8_t)t; mark_paint_toolbar_dirty(); }
                    else if (t == 4) { paint_swap_undo(); mark_paint_canvas_dirty(); }
                    else if (t == 5) { (void)paint_save_flash(); }
                }
            } else if (ux >= 6u && ux < 26u && uy >= 35u && uy < 50u) {
                paint_save_undo(); paint_clear_canvas(1u); mark_paint_canvas_dirty();
            } else if (ux >= 28u && ux < (uint8_t)(28u + PAINT_W) && uy >= 35u && uy < (uint8_t)(35u + PAINT_H)) {
                uint8_t lx = (uint8_t)(ux - 28u), ly = (uint8_t)(uy - 35u);
                if (paint_tool == PAINT_TOOL_PEN) {
                    paint_save_undo(); paint_put_px(lx, ly, paint_color);
                    paint_last_x = lx; paint_last_y = ly; paint_ops++; drag_mode = DRAG_PAINT;
                } else if (paint_tool == PAINT_TOOL_BOX) {
                    paint_save_undo();
                    paint_fill_rect((uint8_t)(lx > 7u ? lx - 7u : 0u), (uint8_t)(ly > 5u ? ly - 5u : 0u), 15u, 11u, paint_color);
                    paint_ops++;
                } else if (paint_tool == PAINT_TOOL_CIRC) {
                    paint_save_undo(); paint_fill_circle(lx, ly, 8u, paint_color); paint_ops++;
                } else {
                    paint_flood_fill(lx, ly, paint_color);
                }
                mark_paint_canvas_dirty();
            }
        } else if (id == APP_MINES) {
            if (pressed_a && uy >= 18u && uy < 31u && ux >= 52u && ux < 80u) {
                mines_reset((uint8_t)(uos_audio_frame_counter + 1u)); mark_mines_client_dirty();
            } else if (uy >= 35u && ux >= 11u) {
                uint8_t col = (uint8_t)((ux - 11u) / 14u), row = (uint8_t)((uy - 35u) / 13u);
                if (col < MINE_W && row < MINE_H) {
                    uint8_t idx = (uint8_t)(row * MINE_W + col);
                    if (pressed_b) mines_toggle_flag(idx); else mines_reveal(idx);
                    mark_mines_client_dirty();
                }
            }
        } else if (id == APP_CALC && pressed_a) {
            if (uy >= 37u && uy < 97u && ux >= 7u) {
                uint8_t col = (uint8_t)((ux - 7u) / 25u), row = (uint8_t)((uy - 37u) / 15u);
                if (col < 4u && row < 4u) {
                    calc_press((char)pgm_read_byte(&calc_kmap_pgm[row * 4u + col])); mark_calc_lcd_dirty();
                }
            } else if (uy >= 98u && uy < 112u) {
                if (ux < 56u) { char b[16]; fmt_i32(b, calc_cur); clip_set_buf(b, (uint8_t)strlen(b)); }
                else {
                    char b[16]; uint8_t n = clip_get_buf(b, sizeof(b));
                    for (uint8_t i = 0; i < n; i++) if (b[i] >= '0' && b[i] <= '9') calc_press(b[i]);
                    mark_calc_lcd_dirty();
                }
            }
        } else if (id == APP_CTRL && pressed_a) {
            if (uy >= 18u && uy < 70u && ux >= 6u && ux < 178u) {
                uint8_t ti = (uint8_t)(((uy - 18u) / 13u) * 2u + (ux >= 92u ? 1u : 0u));
                if (ti < NUM_PRESET_THEMES) { apply_theme(ti); mark_win_dirty(APP_CTRL); }
            } else if (uy >= 70u && uy < 83u && ux >= 74u) {
                uint8_t s = (uint8_t)((ux - 74u) / 13u);
                if (s < 8u) { ctrl_pal_sel = s; mark_win_dirty(APP_CTRL); }
            } else if (uy >= 84u && uy < 98u) {
                int8_t b = hit_btn_bar(ux, btns_rgb_pgm, 4u);
                if (b >= 0) {
                    uint8_t *slot = (ctrl_pal_sel < 4u) ? &custom_ws[ctrl_pal_sel] : &custom_tb[ctrl_pal_sel - 4u];
                    uint8_t r = (uint8_t)(*slot & 7u), g = (uint8_t)((*slot >> 3) & 7u), bl = (uint8_t)((*slot >> 6) & 3u);
                    if (b == 0) r = (uint8_t)((r + 1u) & 7u);
                    else if (b == 1) g = (uint8_t)((g + 1u) & 7u);
                    else if (b == 2) bl = (uint8_t)((bl + 1u) & 3u);
                    *slot = (uint8_t)((bl << 6) | (g << 3) | r);
                    apply_theme(THEME_CUSTOM); mark_win_dirty(APP_CTRL);
                }
            } else if (uy >= 100u && uy < 113u) {
                int8_t wp = hit_btn_bar(ux, btns_wall_pgm, NUM_WALLPAPERS);
                if (wp >= 0) { cur_wallpaper = (uint8_t)wp; mark_dirty_all(); }
            } else if (uy >= 115u && uy < 128u) {
                if (ux < 92u) uze_return_en ^= 1u;
                else { uze_prefs_save((uint8_t)!uze_skip_warn); uos_coproc_uze_skip = uze_skip_warn; }
                mark_win_dirty(APP_CTRL);
            } else if (uy >= 130u && uy < 144u) {
                save_all_to_flash(); mark_win_dirty(APP_CTRL);
            }
        } else if (id == APP_CMD && pressed_a) {
            if (ux >= (uint8_t)(ww8 - 16u) && uy >= 17u && uy < 105u) {
                if (uy < 60u) { if (cmd_scroll > 0u) cmd_scroll--; }
                else if (cmd_scroll + 8u < cmd_line_cnt) cmd_scroll++;
                mark_cmd_body_dirty();
            } else if (uy >= 92u && uy < 105u && cmd_in_len > 0u) {
                cmd_submit_input();
            } else if (uy >= 107u && uy < 122u) {
                int8_t b = hit_btn_bar(ux, btns_cmd_pgm, 5u);
                if (b >= 0 && b < 4) {
                    char qcmd[8]; strncpy_P(qcmd, btns_cmd_pgm[b].lbl, 7u); qcmd[7] = 0;
                    cmd_execute(qcmd);
                } else if (b == 4) {
                    char c[20]; uint8_t n = clip_get_buf(c, sizeof(c));
                    for (uint8_t i = 0; i < n && cmd_in_len + 1u < CMD_IN_MAX; i++)
                        if (c[i] >= 0x20 && c[i] <= 0x7E) cmd_in[cmd_in_len++] = c[i];
                    cmd_in[cmd_in_len] = 0; mark_cmd_prompt_dirty();
                }
            }
        } else if (id == APP_MUSIC && pressed_a) {
            uint8_t max_t = radio_mode ? RADIO_NUM_STATIONS : MUSIC_NUM_TRACKS;
            if (uy >= 66u && uy < 82u) {
                int8_t b = hit_btn_bar(ux, btns_mus1_pgm, 5u);
                if (b == 0 || b == 2) {
                    music_track = (uint8_t)((music_track + (b == 0 ? max_t - 1u : 1u)) % max_t);
                    music_step = 0; music_tick = 0; uos_coproc_music_trk = music_track;
                    if (radio_mode && radio_stream_ok == 2u) radio_send_preset();
                    mark_music_lcd_dirty();
                } else if (b == 1) {
                    music_playing ^= 1u; uos_coproc_music_play = music_playing;
                    if (radio_mode) { if (music_playing) radio_open_stream(); else radio_close_stream(); }
                    mark_dirty_rect((int16_t)(w->x + 5), (int16_t)(w->y + 18), (int16_t)(w->w - 10u), 66);
                } else if (b == 3 && music_vol > 1u) { music_vol--; mark_music_lcd_dirty(); }
                else if (b == 4 && music_vol < 3u)   { music_vol++; mark_music_lcd_dirty(); }
            } else if (uy >= 86u && uy < 102u) {
                int8_t b = hit_btn_bar(ux, btns_mus2_pgm, 3u);
                if (b == 0 && radio_mode) { radio_close_stream(); radio_mode = 0u; uos_coproc_radio_mode = 0u; mark_win_dirty(APP_MUSIC); }
                else if (b == 1 && !radio_mode) {
                    radio_mode = 1u; uos_coproc_radio_mode = 1u; radio_ring_reset();
                    if (music_playing) radio_open_stream(); else strcpy_P(radio_label, PSTR("Press Play for Radio"));
                    mark_win_dirty(APP_MUSIC);
                } else if (b == 2) {
                    radio_half_rate ^= 1u; uos_coproc_radio_half = radio_half_rate;
                    if (radio_mode) { radio_ring_reset(); if (radio_stream_ok == 2u) radio_send_preset(); }
                    mark_win_dirty(APP_MUSIC);
                }
            }
        } else if (id == APP_MON && pressed_a && uy >= 103u && uy < 118u) {
            if (ux < 82u) mark_win_dirty(APP_MON);
            else { for (uint8_t i = 0; i < NUM_WINS; i++) if (i != APP_MON) wins[i].flags &= (uint8_t)~WIN_OPEN; mark_dirty_all(); }
        } else if (id == APP_SNAKE && pressed_a) {
            if (uy >= 17u && uy < 30u && ux >= 90u) { snake_reset(uos_audio_frame_counter); mark_win_dirty(APP_SNAKE); }
            else if (uy >= 100u && uy < 116u) {
                int8_t b = hit_btn_bar(ux, btns_snake_pgm, 4u);
                if (b == 0 && snake_dx != 1) { snake_dx = -1; snake_dy = 0; }
                else if (b == 1 && snake_dy != 1) { snake_dx = 0; snake_dy = -1; }
                else if (b == 2 && snake_dy != -1) { snake_dx = 0; snake_dy = 1; }
                else if (b == 3 && snake_dx != -1) { snake_dx = 1; snake_dy = 0; }
            }
        } else if (id == APP_IMG && pressed_a && uy >= 89u && uy < 106u) {
            int8_t b = hit_btn_bar(ux, btns_img_pgm, 4u);
            if (b >= 0 && b < 3) { img_generate_preset((uint8_t)b); mark_win_dirty(APP_IMG); }
            else if (b == 3) { net_img_fetch("uzenet"); mark_win_dirty(APP_IMG); }
        } else if (id == APP_UAPP && pressed_a && uy >= 17u && uy < 31u) {
            int8_t b = hit_btn_bar(ux, btns_uapp_pgm, 4u);
            if (b == 0) { uapp_init_z80_shell(); mark_win_dirty(APP_UAPP); }
            else if (b == 1) { uapp_start_vm_bounce(); mark_win_dirty(APP_UAPP); }
            else if (b == 2) { uapp_start_vm_mandel(); mark_win_dirty(APP_UAPP); }
            else if (b == 3) { uapp_mode = UAPP_MODE_Z80_SHELL; char c[8]; strcpy_P(c, PSTR("fib 20")); z80_execute_cmd(c); }
        } else if (id == APP_CHAT && pressed_a) {
            if (ux >= (uint8_t)(ww8 - 16u) && uy >= 28u && uy < 102u) {
                if (uy < 64u) { if (chat_scroll > 0u) chat_scroll--; }
                else if (chat_scroll + 8u < chat_line_cnt) chat_scroll++;
                mark_win_dirty(APP_CHAT);
            } else if (uy >= 105u && uy < 123u) {
                if (ux >= 134u && ux < 158u) {
                    char hi[14]; strcpy_P(hi, PSTR("Hello UzeNet!")); net_chat_send(hi); mark_win_dirty(APP_CHAT);
                } else if (ux >= 160u && chat_in_len > 0u) {
                    char msg[24]; memcpy(msg, chat_in, sizeof(msg));
                    chat_in_len = 0; chat_in[0] = 0; net_chat_send(msg); mark_win_dirty(APP_CHAT);
                }
            }
        } else if (id == APP_WEB && pressed_a) {
            if (ux >= (uint8_t)(ww8 - 16u) && uy >= 46u && uy < 128u) {
                if (uy < 86u) { if (web_scroll > 0u) web_scroll--; }
                else if (web_scroll + 9u < web_line_cnt) web_scroll++;
                mark_win_dirty(APP_WEB);
            } else if (uy >= 17u && uy < 31u) {
                int8_t b = hit_btn_bar(ux, btns_web_pgm, 5u);
                if (b >= 0 && b < 4) { char u[8]; strncpy_P(u, btns_web_pgm[b].lbl, 7u); u[7] = 0; net_web_fetch(u); mark_win_dirty(APP_WEB); }
                else if (b == 4) { net_web_fetch(web_url); mark_win_dirty(APP_WEB); }
            }
        }
        return;
    }

    /* 4. Desktop 16x16 icon clicks */
    if (pressed_a && px >= 4 && px < 38) {
        for (uint8_t i = 0; i < NUM_ICONS16; i++) {
            int16_t iy = (int16_t)(6 + i * 32);
            if (py >= iy && py < iy + 30) {
                if (i == ICON_UZE) {
                    if (fs_first_uze != 0xFFu) request_launch_uze(fs_first_uze);
                    else open_or_focus_win(APP_FILES);
                } else {
                    open_or_focus_win(i);
                }
                return;
            }
        }
    }
}

/* =========================================================================
 * Asset Upload (Font + Icons + 5 Wallpapers) & Coprocessor Boot
 * ========================================================================= */
static uint8_t upload_assets(void) {
    /* Slot 0: 5x7 font */
    uint16_t total = 95u * 5u;
    for (uint16_t off = 0; off < total; ) {
        uint16_t n = (total - off > 230u) ? 230u : (uint16_t)(total - off);
        coproc_cmd_arena_load_t ah = { SLOT_FONT5X7, COPROC_BUF_RAW, off, total };
        memcpy(tx_buf, &ah, sizeof(ah));
        for (uint16_t i = 0; i < n; i++) {
            uint16_t idx = (uint16_t)(off + i);
            uint8_t g[5]; UosGfxGlyph((char)(32u + idx / 5u), g);
            tx_buf[sizeof(ah) + i] = g[idx % 5u];
        }
        if (!coproc_send_and_ack(COPROC_CMD_ARENA_LOAD, tx_buf, (uint16_t)(sizeof(ah) + n))) return 0;
        off = (uint16_t)(off + n);
    }
    /* Slot 1: 6 x 16x16 desktop icons */
    {
        uint16_t ibytes = (uint16_t)(NUM_ICONS16 * 32u);
        coproc_cmd_arena_load_t ah = { SLOT_ICONS16, COPROC_BUF_RAW, 0, ibytes };
        memcpy(tx_buf, &ah, sizeof(ah));
        for (uint16_t i = 0; i < ibytes; i++) tx_buf[sizeof(ah) + i] = pgm_read_byte(&((const uint8_t *)icons16_pgm)[i]);
        if (!coproc_send_and_ack(COPROC_CMD_ARENA_LOAD, tx_buf, (uint16_t)(sizeof(ah) + ibytes))) return 0;
    }
    /* Slot 2: 5 x 8x8 dithered wallpaper tiles (320 B -> 2 uploads) */
    for (uint8_t wp = 0; wp < NUM_WALLPAPERS; wp++) {
        coproc_cmd_arena_load_t ah = { SLOT_WALLPAPERS, COPROC_BUF_SPRITE_SHEET, (uint16_t)(wp * 64u), (uint16_t)(NUM_WALLPAPERS * 64u) };
        memcpy(tx_buf, &ah, sizeof(ah));
        uint8_t *dst = tx_buf + sizeof(ah);
        for (uint8_t y = 0; y < 8u; y++) {
            for (uint8_t x = 0; x < 8u; x++) {
                uint8_t c = 3u;
                if (wp == 1u && (((x + y) & 1u) == 0u)) c = 2u; /* Checker */
                else if (wp == 2u && ((x & 3u) == 0u && (y & 3u) == 0u)) c = 2u; /* Dots */
                else if (wp == 3u && (x == 0u || y == 0u)) c = 2u; /* Grid */
                else if (wp == 4u && (((x + y) & 3u) == 0u)) c = 2u; /* Diagonal */
                *dst++ = c;
            }
        }
        if (!coproc_send_and_ack(COPROC_CMD_ARENA_LOAD, tx_buf, (uint16_t)(sizeof(ah) + 64u))) return 0;
    }
    return 1;
}

static uint8_t init_coprocessor(void) __attribute__((noinline));
static uint8_t init_coprocessor(void) {
    DDRD |= _BV(PD3); PORTD &= (uint8_t)~_BV(PD3);
    spin_wait(200u);
    PORTD |= _BV(PD3);
    spin_wait(1500u);

    uart_at_is_9600 = 0u;
    uart_set_115200();
    uart_flush_rx();
    uart_puts_P(PSTR("AT\r\n"));
    if (!uart_wait_sub_P(PSTR("OK\r\n"), 400000ul)) {
        uart_at_is_9600 = 1u;
        uart_set_9600();
        uart_flush_rx();
        uart_puts_P(PSTR("AT\r\n"));
        if (!uart_wait_sub_P(PSTR("OK\r\n"), 800000ul)) { uos_coproc_err = 1; return 0; }
    }

    uart_flush_rx();
    uart_puts_P(PSTR("AT+UNMUX=1,00000001,000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f,127.0.0.1,19991\r\n"));
    (void)uart_wait_sub_P(PSTR("OK\r\n"), 400000ul);
    spin_wait(150u);
    uart_flush_rx();

    uart_puts_P(PSTR("AT+COPROC=1,1789772,20480\r\n"));
    if (!uart_wait_sub_P(PSTR("OK\r\n"), 800000ul)) { uos_coproc_err = 2; return 0; }
    spin_wait(150u);

    uart_set_1790k();
    uart_flush_rx();

    uint8_t pong_ok = 0u;
    for (uint8_t tries = 0; tries < 3u && !pong_ok; tries++) {
        coproc_tx_frame(COPROC_CMD_PING, NULL, 0u);
        pong_ok = coproc_recv_reply(COPROC_RSP_PONG, 400000ul);
    }
    if (!pong_ok) { uos_coproc_err = 3; return 0; }
    if (ucp_rx.hdr.length >= sizeof(coproc_rsp_pong_t)) {
        coproc_rsp_pong_t pg; memcpy(&pg, ucp_avr_rx_payload(&ucp_rx), sizeof(pg));
        coproc_arena_cap = pg.arena_cap;
        coproc_arena_used = pg.arena_used;
    }
    if (!upload_assets()) { uos_coproc_err = 4; return 0; }

    coproc_cmd_fb_config_t fc = {
        UZEOS_SCREEN_W, UZEOS_SCREEN_H, COPROC_FMT_2BPP, 3,
        COPROC_FB_FLAG_PACKED_2BPP, 0, {0}, {0}, {0}
    };
    if (!coproc_send_and_ack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc))) {
        uos_coproc_err = 6; return 0;
    }
    /* Probe ESP 4 MiB persistent flash store */
    coproc_flash_probe();
    uos_coproc_flash_ok = coproc_flash_ok;
    return 1;
}

static void unos_boot_init(void) __attribute__((noinline));
static void unos_boot_init(void) {
    uint8_t banks;
    DDRC = 0xff; PORTC = 0;
    SetRenderingParameters(FIRST_RENDER_LINE, 0);

    /* Init SPI RAM FIRST so SD catalog, docs, Paint, Mines, Chat, Web live in Bank 1 */
    banks = SpiRamInitGetSize();
    UosSpiInit();
    if (banks < 2u) { PORTC = 0xff; for (;;) {} }

    memset(row_buf, 0, sizeof(row_buf));
    for (uint16_t y = 0; y < UZEOS_SCREEN_H; y++) {
        UosSpiWrite(UZEOS_FB_BANK, (uint16_t)(y * UZEOS_FB_STRIDE), row_buf, UZEOS_FB_STRIDE);
    }
    sd_probe_and_release();
    apps_init_spiram();
    cmd_clear_log();
    mines_reset(1u);

    if (!init_coprocessor()) {
        /* Red striped error bar on screen if ESP8266 coprocessor missing */
        memset(row_buf, 0xFF, sizeof(row_buf));
        for (uint16_t y = 8; y < 24; y++) UosSpiWrite(UZEOS_FB_BANK, (uint16_t)(y * UZEOS_FB_STRIDE), row_buf, UZEOS_FB_STRIDE);
        UosAudioInit();
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        for (;;) { UosAudioWaitFrame(); UosAudioService(); }
    }

    /* Restore persisted Theme, Wallpaper, Window Positions, Docs, Paint & mount UNOSFS */
    if (coproc_flash_ok) {
        (void)prefs_load_flash();
        if (docs_load_flash()) doc_load_slot(0u, "WELCOME.TXT");
        (void)paint_load_flash();
    }
    unfs_mount();
    /* Refresh arena_used telemetry after uploading Paint + Image slots */
    paint_flush_dirty_to_esp();
    img_flush_to_esp();
    coproc_tx_frame(COPROC_CMD_PING, NULL, 0u);
    if (coproc_recv_reply(COPROC_RSP_PONG, 200000ul) && ucp_rx.hdr.length >= sizeof(coproc_rsp_pong_t)) {
        coproc_rsp_pong_t pg; memcpy(&pg, ucp_avr_rx_payload(&ucp_rx), sizeof(pg));
        coproc_arena_used = pg.arena_used;
    }

    UosInputInit();
    uos_coproc_ps2_ok = UosPs2Present();
    uos_coproc_uze_skip = uze_skip_warn;
    UosCursorInit(150, 52);

    mark_dirty_all();
    composite_dirty_on_coproc();
    streaming = 1;
    while (streaming) (void)stream_next_chunk();

    UosCursorShow();
    UosAudioInit();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    uos_coproc_ready = 1;
}

int main(void) {
    UosPointerInput pointer;
    if (pgm_read_byte(&unos_v2_rom_id[0]) == 0u) return 0;
    unos_boot_init();

    for (;;) {
        UosAudioWaitFrame();
        uint8_t cur_fc = uos_audio_frame_counter;
        UosAudioService();

        UosInputPoll(&pointer);
        UosCursorService(&pointer);
        handle_pointer(&pointer);
        UosAudioService();

        uint8_t radio_live = (uint8_t)(radio_mode && music_playing);
        if (!uos_spi_video_request) {
            if (radio_live) {
                uint8_t pump_n = (streaming || has_dirty) ? 2u : 4u;
                coproc_umx_pump(pump_n, 1u);
                UosAudioService();
            } else if (web_loading || (clk_tick & 7u) == 0u) {
                /* Background multi-stream UMX1 poll for NTP clock, Chat, Web, Net Images */
                coproc_umx_pump(web_loading ? 4u : 2u, 0u);
            }
            if (radio_label_dirty) {
                radio_label_dirty = 0u;
                if ((wins[APP_MUSIC].flags & WIN_OPEN) && !(wins[APP_MUSIC].flags & WIN_MIN)) mark_music_lcd_dirty();
            }
            if (chat_dirty) {
                chat_dirty = 0u;
                if ((wins[APP_CHAT].flags & WIN_OPEN) && !(wins[APP_CHAT].flags & WIN_MIN)) mark_win_dirty(APP_CHAT);
            }
            if (web_dirty && (!web_loading || (clk_tick & 7u) == 0u)) {
                web_dirty = 0u;
                if ((wins[APP_WEB].flags & WIN_OPEN) && !(wins[APP_WEB].flags & WIN_MIN)) mark_win_dirty(APP_WEB);
            }
            if (web_img_dirty) {
                web_img_dirty = 0u;
                if ((wins[APP_IMG].flags & WIN_OPEN) && !(wins[APP_IMG].flags & WIN_MIN)) mark_win_dirty(APP_IMG);
            }
            if (net_cmd_dirty && (!web_loading || (clk_tick & 7u) == 0u)) {
                net_cmd_dirty = 0u;
                uos_coproc_cmd_lines = cmd_line_cnt;
                if ((wins[APP_CMD].flags & WIN_OPEN) && !(wins[APP_CMD].flags & WIN_MIN)) mark_cmd_body_dirty();
                if (fs_drive_unfs && (wins[APP_FILES].flags & WIN_OPEN)) { unfs_list_to_files(); mark_win_dirty(APP_FILES); }
            }
        }

        /* Live app ticks (Snake, VM Bounce physics, VM Mandelbrot progressive render, System Monitor) */
        if (!has_dirty && !streaming && !dlg_open && !start_open) {
            uint8_t top = top_visible_win();
            if (top == APP_SNAKE && snake_alive && ++snake_tick >= 10u) {
                snake_tick = 0u;
                if (snake_step(cur_fc)) mark_win_dirty(APP_SNAKE);
            } else if (top == APP_UAPP && uapp_mode == UAPP_MODE_VM_BOUNCE && (clk_tick & 3u) == 0u) {
                if (uapp_step_vm_bounce()) mark_win_dirty(APP_UAPP);
            } else if (top == APP_UAPP && uapp_mode == UAPP_MODE_VM_MANDEL && !uapp_mandel_done) {
                if (uapp_step_vm_mandel()) mark_win_dirty(APP_UAPP);
            } else if (top == APP_MON && clk_tick == 30u) {
                mark_win_dirty(APP_MON);
            }
        }

        if (++clk_tick >= 60u) {
            clk_tick = 0;
            if (++clk_sec >= 60u) {
                clk_sec = 0;
                if (++clk_min >= 60u) { clk_min = 0; if (++clk_hour >= 24u) clk_hour = 0; }
            }
            if (!radio_live || clk_sec == 0u) {
                mark_dirty_rect(244, UZEOS_TASKBAR_Y, 44, UZEOS_TASKBAR_H);
            }
        }
        if (music_playing && !has_dirty && !streaming && !dlg_open && !start_open &&
            top_visible_win() == APP_MUSIC &&
            (!radio_mode ? ((clk_tick % 12u) == 6u) : (radio_started && radio_fill >= 1024u && clk_tick == 30u))) {
            mark_music_vu_dirty();
        }

        if (has_dirty && !streaming && !stream_wait_frame &&
            (!radio_live ? !uos_spi_video_request : coproc_uart_safe())) {
            composite_dirty_on_coproc();
            streaming = 1;
        }
        if (streaming) {
            uint8_t max_burst = radio_live ? ((!radio_half_rate && radio_fill < 1800u) ? 1u : 2u) : 4u;
            for (uint8_t burst = 0; burst < max_burst && streaming &&
                 (!radio_live ? !uos_spi_video_request : (sync_phase != 3u || sync_pulse >= 237u)); burst++) {
                (void)stream_next_chunk();
                if (!radio_live || UosSpiCanStart()) UosAudioService();
            }
        }

        if (radio_live && !uos_spi_video_request) {
            while (uos_audio_frame_counter == cur_fc) {
                if (sync_phase == 3u && sync_pulse <= 12u && sync_pulse >= 8u &&
                    !uos_spi_video_active && !uos_spi_video_request) {
                    coproc_umx_pump(1u, 1u);
                    break;
                }
            }
        }
    }
}
