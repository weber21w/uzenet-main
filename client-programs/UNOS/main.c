/*
 * UNOS v2 — SymbOS-Class 6-App Workstation (Phase 4)
 *
 * Display:  288x216 @ 5 clocks/pixel (2bpp, Enterprise-128 4+4 split palette)
 * Compute:  UzeNet ESP8266 Coprocessor over 1,789,772 bps UART
 *           (15,552 B packed-2bpp FB, CLIP, RECT, LINE, CIRCLE, GLYPH_RUN, DIRTY_RLE)
 * Storage:  Bootloader 5 SD/FAT root catalog + SPI RAM Bank 1 docs & Paint strokes
 * Input:    Auto-detected SNES Mouse (Port 1/2) + SNES Joypad fallback
 * Apps:     Files, Text Editor (click-to-type), Paint, Minesweeper, Calculator, Control Panel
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
    1u, 0u, 0u, 0u
};

/* Telemetry symbols for live automated verification in cuzebox-ex */
volatile uint8_t  uos_coproc_ready;
volatile uint8_t  uos_coproc_err;
volatile uint16_t uos_coproc_frames;
volatile uint16_t uos_coproc_dirty_rows;
volatile uint8_t  uos_coproc_active_win;
volatile uint8_t  uos_coproc_theme;
volatile int32_t  uos_coproc_calc_val;
volatile uint8_t  uos_coproc_edit_len;
volatile uint8_t  uos_coproc_paint_cnt;
volatile uint8_t  uos_coproc_mine_open;
volatile uint8_t  uos_coproc_mine_flags;
volatile uint8_t  uos_coproc_input_src;
volatile uint8_t  uos_coproc_ps2_ok;
volatile uint8_t  uos_coproc_last_key;
volatile uint8_t  uos_coproc_key_cnt;
volatile uint8_t  uos_coproc_dlg_open;
volatile uint8_t  uos_coproc_uze_skip;
volatile uint8_t  uos_coproc_uze_status; /* 0=idle, 1=launching BL5, 2=no SD/BL5 */
volatile uint8_t  uos_coproc_music_play;
volatile uint8_t  uos_coproc_music_trk;
volatile uint8_t  uos_coproc_cmd_lines;
volatile uint8_t  uos_coproc_radio_conn;
volatile uint8_t  uos_coproc_radio_mode;
volatile uint8_t  uos_coproc_radio_half;
volatile uint8_t  uos_coproc_radio_started;
volatile uint16_t uos_coproc_radio_pkts;

#define UCP_RX_CAP       512u
#define UCP_TX_CAP       300u
#define UCP_CHUNK_ROWS     4u
#define SLOT_FONT5X7       0u
#define SLOT_ICONS16       1u

/* Single shared 512 B wire/SD staging buffer (saves 300 B AVR SRAM). */
static uint8_t rx_buf[UCP_RX_CAP];
#define tx_buf rx_buf
static uint8_t row_buf[UZEOS_FB_STRIDE];
static ucp_avr_rx_t ucp_rx;
static uint8_t ucp_seq;

#include "coproc_apps.inc"

/* =========================================================================
 * 6 Crisp 16x16 1bpp SymbOS Desktop Icons (PROGMEM -> ESP Arena Slot 1)
 * ========================================================================= */
#define NUM_ICONS16 6u
#define ICON_UZE    5u

static const uint8_t icons16_pgm[NUM_ICONS16][32] PROGMEM = {
    /* 0: Folder (Files) */
    {
        0x00,0x00, 0x3E,0x00, 0x41,0x00, 0x7F,0xFC,
        0x40,0x02, 0x40,0x02, 0x5F,0xFA, 0x40,0x02,
        0x40,0x02, 0x40,0x02, 0x40,0x02, 0x40,0x02,
        0x7F,0xFE, 0x00,0x00, 0x00,0x00, 0x00,0x00
    },
    /* 1: Document (Text Editor) */
    {
        0x00,0x00, 0x3F,0xE0, 0x20,0x30, 0x20,0x28,
        0x2F,0xFC, 0x20,0x04, 0x2F,0xE4, 0x20,0x04,
        0x2F,0xC4, 0x20,0x04, 0x2F,0x84, 0x20,0x04,
        0x20,0x04, 0x3F,0xFC, 0x00,0x00, 0x00,0x00
    },
    /* 2: Brush & Palette (Paint) */
    {
        0x00,0x00, 0x0F,0xE0, 0x30,0x18, 0x46,0x64,
        0x46,0x64, 0x80,0x02, 0x8C,0x32, 0x8C,0x02,
        0x80,0x06, 0x40,0x1C, 0x43,0xE0, 0x3C,0x00,
        0x00,0x00, 0x00,0x00, 0x00,0x00, 0x00,0x00
    },
    /* 3: Mine (Minesweeper) */
    {
        0x01,0x80, 0x01,0x80, 0x21,0x84, 0x17,0xE8,
        0x0F,0xF0, 0x1F,0xF8, 0x7E,0x7E, 0x7E,0x7E,
        0x1F,0xF8, 0x0F,0xF0, 0x17,0xE8, 0x21,0x84,
        0x01,0x80, 0x01,0x80, 0x00,0x00, 0x00,0x00
    },
    /* 4: Calculator */
    {
        0x1F,0xF8, 0x20,0x04, 0x2F,0xF4, 0x28,0x14,
        0x2F,0xF4, 0x20,0x04, 0x2D,0xB4, 0x2D,0xB4,
        0x20,0x04, 0x2D,0xB4, 0x2D,0xB4, 0x20,0x04,
        0x2D,0xB4, 0x20,0x04, 0x1F,0xF8, 0x00,0x00
    },
    /* 5: Native .UZE ROM Cartridge */
    {
        0x00,0x00, 0x3F,0xFC, 0x40,0x02, 0x5F,0xFA,
        0x50,0x0A, 0x54,0x2A, 0x54,0x2A, 0x54,0x2A,
        0x53,0xCA, 0x5F,0xFA, 0x40,0x02, 0x7F,0xFE,
        0x2A,0xAC, 0x2A,0xAC, 0x3F,0xFC, 0x00,0x00
    }
};

/* =========================================================================
 * Enterprise 128 4+4 Split-Palette Themes (BBGGGRRR, stored in PROGMEM)
 * ========================================================================= */
#define NUM_THEMES 8u

typedef struct {
    char    name[13];
    uint8_t ws[4];
    uint8_t tb[4];
} UnosTheme;

static const UnosTheme themes_pgm[NUM_THEMES] PROGMEM = {
    { "EP128 SymbOS", { 0x00, 0xFF, 0xB6, 0x98 }, { 0x00, 0xFF, 0xC8, 0x3F } },
    { "SymbOS Amber", { 0x00, 0x7F, 0x2F, 0x15 }, { 0x00, 0x7F, 0x14, 0x37 } },
    { "Amber CRT",    { 0x00, 0x37, 0x1E, 0x0B }, { 0x00, 0x3F, 0x0B, 0x27 } },
    { "Win95",        { 0x00, 0xFF, 0xAD, 0x90 }, { 0x00, 0xFF, 0xAD, 0xC0 } },
    { "Workbench 2",  { 0x00, 0xFF, 0xAD, 0xD1 }, { 0x00, 0xFF, 0x40, 0x2F } },
    { "Solar Warm",   { 0x00, 0xBF, 0xB6, 0x52 }, { 0x00, 0xBF, 0x49, 0x2F } },
    { "Forest Mint",  { 0x00, 0xFF, 0xBA, 0x18 }, { 0x00, 0xFF, 0x10, 0x3E } },
    { "Cyber Night",  { 0x00, 0xF8, 0x89, 0x40 }, { 0x00, 0xFF, 0x04, 0x3F } }
};
static uint8_t cur_theme = 0;

static void apply_theme(uint8_t idx) {
    if (idx >= NUM_THEMES) idx = 0;
    cur_theme = idx;
    uos_coproc_theme = idx;
    for (uint8_t i = 0; i < 4u; i++) {
        UosVideoSetPaletteBank(0u, i, pgm_read_byte(&themes_pgm[idx].ws[i]));
        UosVideoSetPaletteBank(1u, i, pgm_read_byte(&themes_pgm[idx].tb[i]));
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
static uint8_t coproc_recv_reply(uint8_t expect_op, uint32_t max_spins) {
    ucp_avr_rx_init(&ucp_rx, rx_buf, sizeof(rx_buf));
    while (max_spins--) {
        if (UCSR0A & _BV(RXC0)) {
            uint8_t b = UDR0;
            if (ucp_avr_rx_feed(&ucp_rx, b)) return (uint8_t)(ucp_rx.hdr.opcode == expect_op);
        } else if (uos_coproc_ready && (!radio_mode || UosSpiCanStart())) {
            UosAudioService();
        }
    }
    return 0;
}
static uint8_t coproc_send_and_ack(uint8_t op, const void *payload, uint16_t len) {
    ucp_avr_tx_frame(op, ++ucp_seq, COPROC_FLAG_NO_CRC, payload, len, uart_put, NULL);
    return coproc_recv_reply(COPROC_RSP_ACK, 400000ul);
}

/* =========================================================================
 * UMX1 UDP Tunnel Bridge (COPROC_CMD_UMX_IO 0x60) for Live UzeNet Radio
 * ========================================================================= */
#define UMX_TYPE_DATA       0x03u
#define UMX_TYPE_CLOSE      0x05u
#define UMX_TYPE_RST        0x06u
#define UMX_TYPE_HELLO_OK   0x81u
#define UMX_TYPE_OPEN_OK    0x82u
#define UMX_SVC_AUDIO       0x05u
#define UMX_FLAG_UNREL      0x01u
#define RADIO_STREAM_ID     1u

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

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
    /* Tight 3-byte short-frame TX [0xA6, 0x60, tlen, hdr(4), data...] */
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
    /* Tight 3-byte short-frame RX [0xA6, 0xE0, plen_u8, payload...] */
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
    cmd[11] = (char)('1' + music_track);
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

static void coproc_radio_pump(uint8_t max_iter) {
    if (!radio_mode || !music_playing) return;
    /* Closed-loop buffer-fill feedback every ~12 frames (~200 ms) so server locks
     * exact sample rate to Uzebox VSYNC with zero drift and zero underruns. */
    if (max_iter > 1u && radio_stream_ok == 2u && coproc_uart_safe() && ++radio_fb_tick >= 12u) {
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
        if (rsp.ev_type == UMX_TYPE_DATA && rsp.stream_id == RADIO_STREAM_ID && plen > 0u) {
            radio_on_packet(pdata, plen);
        } else if (rsp.ev_type == UMX_TYPE_OPEN_OK && rsp.stream_id == RADIO_STREAM_ID) {
            radio_stream_ok = 2u;
            radio_send_preset();
            radio_label_dirty = 1u;
        } else if ((rsp.ev_type == UMX_TYPE_CLOSE || rsp.ev_type == UMX_TYPE_RST) &&
                   rsp.stream_id == RADIO_STREAM_ID) {
            radio_stream_ok = 0u;
            radio_label_dirty = 1u;
        }
        if (radio_connected && radio_stream_ok == 0u && coproc_uart_safe()) {
            coproc_rsp_umx_io_t orsp;
            char tgt[6];
            strcpy_P(tgt, PSTR("radio"));
            if (coproc_umx_io(COPROC_UMX_OP_OPEN, RADIO_STREAM_ID, UMX_SVC_AUDIO,
                              tgt, 5u, &orsp, NULL, NULL)) {
                radio_stream_ok = 1u;
            }
        }
        if (rsp.pending == 0u && rsp.ev_type == 0u) break;
    }
    uos_coproc_radio_conn    = radio_connected;
    uos_coproc_radio_mode    = radio_mode;
    uos_coproc_radio_half    = radio_half_rate;
    uos_coproc_radio_started = radio_started;
    uos_coproc_radio_pkts    = radio_pkts;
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
static void cp_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t c) {
    coproc_fb_op_rect_t op = { COPROC_FB_OP_RECT, c, x, y, w, h };
    draw_append(&op, sizeof(op));
}
static void cp_line(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t c) {
    coproc_fb_op_line_t op = { COPROC_FB_OP_LINE, c, x0, y0, x1, y1 };
    draw_append(&op, sizeof(op));
}
static void cp_circle(int16_t cx, int16_t cy, uint8_t r, uint8_t c, uint8_t outline) {
    coproc_fb_op_circle_t op = { COPROC_FB_OP_CIRCLE, c, outline, r, cx, cy };
    draw_append(&op, sizeof(op));
}
static void cp_text(int16_t x, int16_t y, const char *s, uint8_t fg) {
    uint8_t len = (uint8_t)strlen(s);
    if (len == 0) return;
    if (len > 48u) len = 48u;
    if (draw_pos + sizeof(coproc_fb_op_glyph_run_t) + len > UCP_TX_CAP) draw_flush();
    coproc_fb_op_glyph_run_t op = {
        COPROC_FB_OP_GLYPH_RUN, SLOT_FONT5X7, fg, 0, 5, 7, 6, 32, 5,
        COPROC_GLYPH_FLAG_COLMAJ, x, y, len
    };
    memcpy(tx_buf + draw_pos, &op, sizeof(op));
    draw_pos = (uint16_t)(draw_pos + sizeof(op));
    memcpy(tx_buf + draw_pos, s, len);
    draw_pos = (uint16_t)(draw_pos + len);
}
static void cp_text_P(int16_t x, int16_t y, PGM_P s, uint8_t fg) {
    uint8_t len = (uint8_t)strlen_P(s);
    if (len == 0) return;
    if (len > 48u) len = 48u;
    if (draw_pos + sizeof(coproc_fb_op_glyph_run_t) + len > UCP_TX_CAP) draw_flush();
    coproc_fb_op_glyph_run_t op = {
        COPROC_FB_OP_GLYPH_RUN, SLOT_FONT5X7, fg, 0, 5, 7, 6, 32, 5,
        COPROC_GLYPH_FLAG_COLMAJ, x, y, len
    };
    memcpy(tx_buf + draw_pos, &op, sizeof(op));
    draw_pos = (uint16_t)(draw_pos + sizeof(op));
    memcpy_P(tx_buf + draw_pos, s, len);
    draw_pos = (uint16_t)(draw_pos + len);
}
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
static void cp_bevel(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t fill, uint8_t raised) {
    uint8_t tl = raised ? 1u : 0u;
    uint8_t br = raised ? 0u : 1u;
    cp_rect(x, y, w, h, fill);
    cp_rect(x, y, w, 1, tl);
    cp_rect(x, y, 1, h, tl);
    cp_rect(x, (int16_t)(y + (int16_t)h - 1), w, 1, br);
    cp_rect((int16_t)(x + (int16_t)w - 1), y, 1, h, br);
}

/* =========================================================================
 * 6-App SymbOS Window Manager
 * ========================================================================= */
#define NUM_WINS   8u
#define WIN_OPEN   (1u << 0)
#define WIN_MIN    (1u << 1)
#define WIN_MAX    (1u << 2)

#define APP_FILES  0u
#define APP_EDIT   1u
#define APP_PAINT  2u
#define APP_MINES  3u
#define APP_CALC   4u
#define APP_CTRL   5u
#define APP_CMD    6u
#define APP_MUSIC  7u

#define START_Y    82

typedef struct {
    int16_t  x, y;
    uint16_t w, h;
    int16_t  rx, ry;
    uint16_t rw, rh;
    uint16_t min_w, min_h;
    uint8_t  flags;
} WmWindow;

static const char wt0[] PROGMEM = "SD:/ - Files";
static const char wt1[] PROGMEM = "Edit";
static const char wt2[] PROGMEM = "UNOS Paint";
static const char wt3[] PROGMEM = "Minesweeper";
static const char wt4[] PROGMEM = "Calculator";
static const char wt5[] PROGMEM = "Control Panel";
static const char wt6[] PROGMEM = "Command Prompt";
static const char wt7[] PROGMEM = "Music Player";
static const char *const win_titles_pgm[NUM_WINS] PROGMEM = {
    wt0, wt1, wt2, wt3, wt4, wt5, wt6, wt7
};
static const char wb0[] PROGMEM = "Files";
static const char wb1[] PROGMEM = "Edit";
static const char wb2[] PROGMEM = "Paint";
static const char wb3[] PROGMEM = "Mines";
static const char wb4[] PROGMEM = "Calc";
static const char wb5[] PROGMEM = "Ctrl";
static const char wb6[] PROGMEM = "Cmd";
static const char wb7[] PROGMEM = "Music";
static const char *const win_tabs_pgm[NUM_WINS] PROGMEM = {
    wb0, wb1, wb2, wb3, wb4, wb5, wb6, wb7
};

static WmWindow wins[NUM_WINS] = {
    {  42,   6, 144, 122,  42,   6, 144, 122, 126,  86, WIN_OPEN },
    {  68,  52, 170, 142,  68,  52, 170, 142, 156, 128, WIN_OPEN },
    {  58,  24, 156, 122,  58,  24, 156, 122, 140, 106, 0        },
    { 150,   8, 134, 120, 150,   8, 134, 120, 128, 118, WIN_OPEN },
    {  48,  78, 108, 106,  48,  78, 108, 106, 104,  96, 0        },
    {  74,  28, 174, 120,  74,  28, 174, 120, 166, 114, 0        },
    {  52,  22, 178, 126,  52,  22, 178, 126, 160, 110, 0        },
    { 114,  38, 156, 110, 114,  38, 156, 110, 152, 108, 0        }
};
static uint8_t zorder[NUM_WINS] = { APP_PAINT, APP_CALC, APP_CTRL, APP_CMD, APP_MUSIC, APP_FILES, APP_MINES, APP_EDIT };
static uint8_t start_open = 0;

#define DRAG_NONE   0u
#define DRAG_MOVE   1u
#define DRAG_RESIZE 2u
static uint8_t drag_mode = DRAG_NONE;
static int16_t drag_ox, drag_oy;

static uint16_t stream_y = 0, stream_y_end = 0;
static uint8_t  streaming = 0;
static uint8_t  stream_wait_frame = 0;
static uint8_t  clk_min = 15, clk_sec = 0, clk_tick = 0;

static void fmt_i32(char *dst, int32_t v) {
    char tmp[12];
    uint8_t n = 0;
    if (v < 0) { *dst++ = '-'; v = -v; }
    if (v == 0) { *dst++ = '0'; *dst = 0; return; }
    while (v > 0 && n < 11) { tmp[n++] = (char)('0' + (v % 10)); v /= 10; }
    while (n--) *dst++ = tmp[n];
    *dst = 0;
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

static uint8_t edit_cursor_line(void) {
    uint8_t pos = 0, lno = 0;
    while (pos < edit_len && lno < 6u) {
        uint8_t n = 0;
        while (pos < edit_len && n < 24u && edit_buf[pos] != '\n') { pos++; n++; }
        if (pos < edit_len && edit_buf[pos] == '\n') { pos++; lno++; }
        else if (n >= 24u && pos < edit_len) { lno++; }
        else break;
    }
    return (lno < 6u) ? lno : 5u;
}

static void mark_edit_text_dirty(uint8_t all_lines) {
    const WmWindow *w = &wins[APP_EDIT];
    if (all_lines) {
        mark_dirty_rect((int16_t)(w->x + 5), (int16_t)(w->y + 17),
                        (int16_t)(w->w - 10u), (int16_t)(w->h - 74u));
    } else {
        uint8_t lno = edit_cursor_line();
        mark_dirty_rect((int16_t)(w->x + 5), (int16_t)(w->y + 18 + lno * 10),
                        (int16_t)(w->w - 10u), 12);
    }
}

static void mark_calc_lcd_dirty(void) {
    const WmWindow *w = &wins[APP_CALC];
    mark_dirty_rect((int16_t)(w->x + 7), (int16_t)(w->y + 19),
                    (int16_t)(w->w - 14u), 14);
}

static void mark_paint_toolbar_dirty(void) {
    const WmWindow *w = &wins[APP_PAINT];
    mark_dirty_rect((int16_t)(w->x + 5), (int16_t)(w->y + 17),
                    (int16_t)(w->w - 10u), 14);
}

static void mark_paint_canvas_dirty(void) {
    const WmWindow *w = &wins[APP_PAINT];
    mark_dirty_rect((int16_t)(w->x + 6), (int16_t)(w->y + 33),
                    (int16_t)(w->w - 12u), (int16_t)(w->h - 39u));
}

static void mark_files_list_dirty(void) {
    const WmWindow *w = &wins[APP_FILES];
    mark_dirty_rect((int16_t)(w->x + 5), (int16_t)(w->y + 28),
                    (int16_t)(w->w - 10u), 74);
}

static void mark_mines_client_dirty(void) {
    const WmWindow *w = &wins[APP_MINES];
    mark_dirty_rect((int16_t)(w->x + 5), (int16_t)(w->y + 17),
                    (int16_t)(w->w - 10u), (int16_t)(w->h - 22u));
}

static void mark_cmd_prompt_dirty(void) {
    const WmWindow *w = &wins[APP_CMD];
    mark_dirty_rect((int16_t)(w->x + 5), (int16_t)(w->y + 91),
                    (int16_t)(w->w - 10u), 12);
}

static void mark_cmd_body_dirty(void) {
    const WmWindow *w = &wins[APP_CMD];
    mark_dirty_rect((int16_t)(w->x + 5), (int16_t)(w->y + 17),
                    (int16_t)(w->w - 10u), 88);
}

static void mark_music_lcd_dirty(void) {
    const WmWindow *w = &wins[APP_MUSIC];
    mark_dirty_rect((int16_t)(w->x + 7), (int16_t)(w->y + 19),
                    (int16_t)(w->w - 14u), 24);
}

static void mark_music_vu_dirty(void) {
    const WmWindow *w = &wins[APP_MUSIC];
    mark_dirty_rect((int16_t)(w->x + 9), (int16_t)(w->y + 44),
                    (int16_t)(w->w - 18u), 15);
}

static void mark_start_menu_dirty(void) {
    mark_dirty_rect(2, START_Y, 96, (int16_t)(UZEOS_TASKBAR_Y - START_Y));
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
    int16_t cx = 42, cy = 8;
    for (uint8_t i = 0; i < NUM_WINS; i++) {
        WmWindow *w = &wins[i];
        if (!(w->flags & WIN_OPEN)) continue;
        w->flags &= (uint8_t)~(WIN_MIN | WIN_MAX);
        w->x = cx; w->y = cy; w->w = w->rw; w->h = w->rh;
        cx = (int16_t)(cx + 16); cy = (int16_t)(cy + 14);
    }
    start_open = 0;
    mark_dirty_all();
}

/* =========================================================================
 * Bootloader 5 Native .UZE Launcher & Flash-Rewrite Confirmation Dialog
 * ========================================================================= */
#define DLG_X   44
#define DLG_Y   44
#define DLG_W  200
#define DLG_H  104

static uint8_t dlg_open = 0;
static uint8_t dlg_fs_idx = 0;
static uint8_t dlg_dont_remind = 0;
static uint8_t dlg_err = 0;

static void mark_dlg_dirty(void) {
    mark_dirty_rect(DLG_X, DLG_Y, DLG_W + 2, DLG_H + 2);
}

static void launch_uze_entry(uint8_t idx) {
    if (idx >= fs_count || fs_entries[idx].type != FS_TYPE_UZE) return;
    uint32_t clus = fs_entries[idx].cluster;
    if (clus != 0ul && MBFS_HasLoader()) {
        uos_coproc_uze_status = 1u;
        /* Cleanly exit ESP8266 Coprocessor so the launched .UZE finds normal AT/UART */
        (void)coproc_send_and_ack(COPROC_CMD_EXIT, NULL, 0);
        SetRenderingParameters(FIRST_RENDER_LINE, 0);
        cli();
        UCSR0B = 0;
        DDRA |= _BV(PA4);
        PORTA |= _BV(PA4); /* deselect SPI RAM before SD/Bootloader5 handoff */
        mb_sdc_t sd;
        if (sd_mount_bl5(&sd) == 0u) {
            MBFS_Select_Cluster(&sd, clus);
            MBBootld_Request(&sd); /* noreturn: rewrites flash & boots .UZE */
        }
        /* Only reached if SD init failed at launch time */
        MBSD_Release();
        sei();
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    }
    /* No Bootloader 5 / SD ROM cluster (e.g. standalone demo without SD card) */
    uos_coproc_uze_status = 2u;
    dlg_err = 1u;
    if (!dlg_open) {
        dlg_open = 1u;
        dlg_fs_idx = idx;
        dlg_dont_remind = uze_skip_warn;
    }
    uos_coproc_dlg_open = 1u;
    mark_dlg_dirty();
}

static void request_launch_uze(uint8_t idx) {
    if (idx >= fs_count || fs_entries[idx].type != FS_TYPE_UZE) return;
    uos_coproc_uze_status = 0u;
    dlg_err = 0u;
    if (uze_skip_warn) {
        launch_uze_entry(idx);
        return;
    }
    start_open = 0;
    dlg_open = 1u;
    dlg_fs_idx = idx;
    dlg_dont_remind = 0u;
    uos_coproc_dlg_open = 1u;
    mark_dlg_dirty();
}

static void close_uze_dialog(void) {
    if (!dlg_open) return;
    dlg_open = 0u;
    dlg_err = 0u;
    uos_coproc_dlg_open = 0u;
    mark_dlg_dirty();
}

static void confirm_uze_dialog(void) {
    uint8_t idx = dlg_fs_idx;
    if (dlg_dont_remind) {
        uze_prefs_save(1u);
        uos_coproc_uze_skip = 1u;
    }
    dlg_open = 0u;
    dlg_err = 0u;
    uos_coproc_dlg_open = 0u;
    mark_dlg_dirty();
    launch_uze_entry(idx);
}

static void draw_uze_dialog(void) {
    if (!dlg_open) return;
    if (DLG_X >= cur_dx1 || DLG_Y >= cur_dy1 ||
        DLG_X + DLG_W + 2 <= cur_dx0 || DLG_Y + DLG_H + 2 <= cur_dy0) return;

    uint8_t chk_only = (uint8_t)(
        cur_dx0 >= DLG_X + 6 && cur_dy0 >= DLG_Y + 58 &&
        cur_dx1 <= DLG_X + DLG_W - 6 && cur_dy1 <= DLG_Y + 74);

    if (chk_only) {
        if (!cp_clip_intersect(DLG_X + 4, DLG_Y + 16, DLG_W - 8, DLG_H - 20)) return;
        cp_rect(cur_dx0, cur_dy0, (uint16_t)(cur_dx1 - cur_dx0), (uint16_t)(cur_dy1 - cur_dy0), 1);
    } else {
        if (!cp_clip_intersect(0, 0, UZEOS_SCREEN_W, UZEOS_TASKBAR_Y)) return;
        cp_rect(DLG_X + 2, DLG_Y + DLG_H, DLG_W, 1, 0);
        cp_rect(DLG_X + DLG_W, DLG_Y + 2, 1, DLG_H, 0);
        cp_bevel(DLG_X, DLG_Y, DLG_W, DLG_H, 2, 1);
        /* Titlebar + [X] close button */
        cp_rect(DLG_X + 2, DLG_Y + 2, DLG_W - 4, 11, 3);
        cp_text_P(DLG_X + 6, DLG_Y + 4, PSTR("Launch .UZE ROM"), 1);
        cp_bevel(DLG_X + DLG_W - 11, DLG_Y + 3, 9, 9, 2, 1);
        cp_line(DLG_X + DLG_W - 9, DLG_Y + 5, DLG_X + DLG_W - 5, DLG_Y + 9, 0);
        cp_line(DLG_X + DLG_W - 5, DLG_Y + 5, DLG_X + DLG_W - 9, DLG_Y + 9, 0);
        /* Client area */
        cp_bevel(DLG_X + 3, DLG_Y + 15, DLG_W - 6, DLG_H - 18, 1, 0);
        if (!cp_clip_intersect(DLG_X + 4, DLG_Y + 16, DLG_W - 8, DLG_H - 20)) return;
        /* 16x16 .UZE cartridge icon + warning message */
        cp_bevel(DLG_X + 10, DLG_Y + 21, 20, 20, 2, 1);
        cp_icon16(DLG_X + 12, DLG_Y + 23, ICON_UZE, 0);
        if (dlg_fs_idx < fs_count) {
            cp_text(DLG_X + 36, DLG_Y + 22, fs_entries[dlg_fs_idx].name, 3);
        }
        cp_text_P(DLG_X + 36, DLG_Y + 33, PSTR("This will rewrite flash"), 0);
        cp_text_P(DLG_X + 36, DLG_Y + 44,
                  dlg_err ? PSTR("No SD/BL5 ROM found!") : PSTR("and reboot the Uzebox."),
                  dlg_err ? 3u : 0u);
    }

    /* Checkbox: crisp 11x11 box [ ] / [X] Dont remind again */
    cp_rect(DLG_X + 10, DLG_Y + 60, 11, 11, 0);
    cp_rect(DLG_X + 11, DLG_Y + 61, 9, 9, 1);
    cp_rect(DLG_X + 11, DLG_Y + 70, 10, 1, 2);
    cp_rect(DLG_X + 20, DLG_Y + 61, 1, 10, 2);
    if (dlg_dont_remind) {
        cp_line(DLG_X + 12, DLG_Y + 62, DLG_X + 18, DLG_Y + 68, 3);
        cp_line(DLG_X + 18, DLG_Y + 62, DLG_X + 12, DLG_Y + 68, 3);
    }
    cp_text_P(DLG_X + 26, DLG_Y + 62, PSTR("Dont remind again"), 0);

    if (!chk_only) {
        /* OK + Cancel buttons */
        cp_bevel(DLG_X + 38, DLG_Y + 78, 54, 16, 3, 1);
        cp_text_P(DLG_X + 59, DLG_Y + 83, PSTR("OK"), 1);
        cp_bevel(DLG_X + 104, DLG_Y + 78, 60, 16, 2, 1);
        cp_text_P(DLG_X + 116, DLG_Y + 83, PSTR("Cancel"), 0);
    }
}

static void open_fs_entry(uint8_t idx) {
    if (idx >= fs_count) return;
    const FsEntry *e = &fs_entries[idx];
    if (e->type == FS_TYPE_UZE) {
        request_launch_uze(idx);
    } else if (e->type == FS_TYPE_TXT) {
        doc_load_slot(e->target, e->name);
        open_or_focus_win(APP_EDIT);
    } else {
        open_or_focus_win(e->target);
    }
}

static uint8_t ci_eq_P(const char *s, PGM_P p) {
    for (;;) {
        char a = *s++;
        char b = (char)pgm_read_byte(p++);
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

static void cmd_execute(const char *line) {
    char echo[CMD_LINE_STRIDE];
    strcpy_P(echo, PSTR("> "));
    strncat(echo, line, CMD_LINE_STRIDE - 3u);
    cmd_push_line(echo);

    while (*line == ' ') line++;
    if (*line == 0) { mark_cmd_body_dirty(); return; }

    if (ci_eq_P(line, PSTR("help")) || ci_eq_P(line, PSTR("?"))) {
        cmd_push_line_P(PSTR("dir cat run play radio"));
        cmd_push_line_P(PSTR("rate <1|2> theme <0-7>"));
        cmd_push_line_P(PSTR("stop mem cls"));
    } else if (ci_eq_P(line, PSTR("cls")) || ci_eq_P(line, PSTR("clear"))) {
        cmd_clear_log();
    } else if (ci_eq_P(line, PSTR("dir")) || ci_eq_P(line, PSTR("ls"))) {
        for (uint8_t i = 0; i < fs_count && i < 6u; i++) {
            char row[CMD_LINE_STRIDE];
            strcpy_P(row, fs_entries[i].type == FS_TYPE_UZE ? PSTR("[UZE] ") :
                          (fs_entries[i].type == FS_TYPE_TXT ? PSTR("[TXT] ") : PSTR("[APP] ")));
            strncat(row, fs_entries[i].name, 14);
            cmd_push_line(row);
        }
    } else if (ci_eq_P(line, PSTR("mem"))) {
        cmd_push_line_P(PSTR("288x216 4+4 ESP 1.79M"));
        cmd_push_line_P(fs_sd_mounted ? PSTR("SD:BL5 OK  RAM:128K") : PSTR("SD:NONE    RAM:128K"));
    } else if (ci_eq_P(line, PSTR("radio")) || ci_pfx_P(line, PSTR("radio "))) {
        if (ci_eq_P(line, PSTR("radio stop"))) {
            music_playing = 0u;
            uos_coproc_music_play = 0u;
            radio_close_stream();
            cmd_push_line_P(PSTR("Radio stopped."));
        } else {
            if (line[5] == ' ' && line[6] >= '1' && line[6] <= '3') {
                music_track = (uint8_t)(line[6] - '1');
                uos_coproc_music_trk = music_track;
            }
            radio_mode = 1u;
            music_playing = 1u;
            uos_coproc_music_play = 1u;
            uos_coproc_radio_mode = 1u;
            radio_open_stream();
            cmd_push_line_P(radio_half_rate ? PSTR("Radio ON (7.87kHz 1/2)") : PSTR("Radio ON (15.7kHz 1x)"));
        }
        if (wins[APP_MUSIC].flags & WIN_OPEN) mark_win_dirty(APP_MUSIC);
    } else if (ci_pfx_P(line, PSTR("rate "))) {
        if (line[5] == '1' || line[5] == '2') {
            radio_half_rate = (uint8_t)(line[5] == '2');
            uos_coproc_radio_half = radio_half_rate;
            if (radio_mode && radio_stream_ok == 2u) radio_send_preset();
            cmd_push_line_P(radio_half_rate ? PSTR("Rate: 7.87kHz (1/2)") : PSTR("Rate: 15.7kHz (1x)"));
            if (wins[APP_MUSIC].flags & WIN_OPEN) mark_win_dirty(APP_MUSIC);
        } else {
            cmd_push_line_P(PSTR("Usage: rate 1|2"));
        }
    } else if (ci_eq_P(line, PSTR("play")) || ci_pfx_P(line, PSTR("play "))) {
        if (radio_mode) { radio_close_stream(); radio_mode = 0u; uos_coproc_radio_mode = 0u; }
        if (line[4] == ' ' && line[5] >= '1' && line[5] <= '3') {
            music_track = (uint8_t)(line[5] - '1');
            music_step = 0; music_tick = 0;
        }
        music_playing = 1u;
        uos_coproc_music_play = 1u;
        uos_coproc_music_trk = music_track;
        cmd_push_line_P((PGM_P)pgm_read_word(&music_names_pgm[music_track]));
        if (wins[APP_MUSIC].flags & WIN_OPEN) mark_win_dirty(APP_MUSIC);
    } else if (ci_eq_P(line, PSTR("stop"))) {
        music_playing = 0u;
        uos_coproc_music_play = 0u;
        if (radio_mode) radio_close_stream();
        cmd_push_line_P(PSTR("Music stopped."));
        if (wins[APP_MUSIC].flags & WIN_OPEN) mark_win_dirty(APP_MUSIC);
    } else if (ci_pfx_P(line, PSTR("theme "))) {
        if (line[6] >= '0' && line[6] < (char)('0' + NUM_THEMES)) {
            apply_theme((uint8_t)(line[6] - '0'));
            cmd_push_line_P(themes_pgm[cur_theme].name);
            if (wins[APP_CTRL].flags & WIN_OPEN) mark_win_dirty(APP_CTRL);
        } else {
            cmd_push_line_P(PSTR("Usage: theme 0..7"));
        }
    } else if (ci_pfx_P(line, PSTR("cat "))) {
        const char *arg = line + 4;
        uint8_t found = 0;
        for (uint8_t i = 0; i < fs_count; i++) {
            if (fs_entries[i].type == FS_TYPE_TXT && ci_eq_ram(arg, fs_entries[i].name)) {
                char buf[64];
                UosSpiRead(DOC_SPI_BANK, (uint16_t)(fs_entries[i].target * DOC_SLOT_SIZE), buf, 63u);
                buf[63] = 0;
                uint8_t p = 0;
                for (uint8_t ln = 0; ln < 2u && buf[p]; ln++) {
                    char out[CMD_LINE_STRIDE];
                    uint8_t n = 0;
                    while (buf[p] && buf[p] != '\n' && n < 24u) out[n++] = buf[p++];
                    if (buf[p] == '\n') p++;
                    out[n] = 0;
                    cmd_push_line(out);
                }
                found = 1;
                break;
            }
        }
        if (!found) cmd_push_line_P(PSTR("File not found."));
    } else if (ci_pfx_P(line, PSTR("run "))) {
        const char *arg = line + 4;
        uint8_t found = 0;
        for (uint8_t i = 0; i < fs_count; i++) {
            if (ci_eq_ram(arg, fs_entries[i].name)) {
                open_fs_entry(i);
                found = 1;
                break;
            }
        }
        if (!found) cmd_push_line_P(PSTR("ROM/App not found."));
    } else {
        cmd_push_line_P(PSTR("Unknown cmd (try help)"));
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

        /* Titlebar + Min/Max/Close gadgets */
        cp_rect((int16_t)(x + 2), (int16_t)(y + 2), (uint16_t)(ww - 4), 11, is_top ? 3u : 0u);
        if (id == APP_EDIT) cp_text((int16_t)(x + 5), (int16_t)(y + 4), edit_title, 1);
        else cp_text_P((int16_t)(x + 5), (int16_t)(y + 4), (PGM_P)pgm_read_word(&win_titles_pgm[id]), 1);

        cp_bevel((int16_t)(x + (int16_t)ww - 31), (int16_t)(y + 3), 9, 9, 2, 1);
        cp_rect((int16_t)(x + (int16_t)ww - 29), (int16_t)(y + 9), 5, 1, 0);
        cp_bevel((int16_t)(x + (int16_t)ww - 21), (int16_t)(y + 3), 9, 9, 2, 1);
        cp_rect((int16_t)(x + (int16_t)ww - 19), (int16_t)(y + 5), 5, 1, 0);
        cp_rect((int16_t)(x + (int16_t)ww - 19), (int16_t)(y + 9), 5, 1, 0);
        cp_rect((int16_t)(x + (int16_t)ww - 19), (int16_t)(y + 5), 1, 5, 0);
        cp_rect((int16_t)(x + (int16_t)ww - 15), (int16_t)(y + 5), 1, 5, 0);
        cp_bevel((int16_t)(x + (int16_t)ww - 11), (int16_t)(y + 3), 9, 9, 2, 1);
        cp_line((int16_t)(x + (int16_t)ww - 9), (int16_t)(y + 5),
                (int16_t)(x + (int16_t)ww - 5), (int16_t)(y + 9), 0);
        cp_line((int16_t)(x + (int16_t)ww - 5), (int16_t)(y + 5),
                (int16_t)(x + (int16_t)ww - 9), (int16_t)(y + 9), 0);

        cp_bevel((int16_t)(x + 3), (int16_t)(y + 15), (uint16_t)(ww - 6), (uint16_t)(wh - 18), 1, 0);
        if (!(w->flags & WIN_MAX)) {
            cp_line((int16_t)(x + (int16_t)ww - 8), (int16_t)(y + (int16_t)wh - 3),
                    (int16_t)(x + (int16_t)ww - 3), (int16_t)(y + (int16_t)wh - 8), 0);
            cp_line((int16_t)(x + (int16_t)ww - 5), (int16_t)(y + (int16_t)wh - 3),
                    (int16_t)(x + (int16_t)ww - 3), (int16_t)(y + (int16_t)wh - 5), 0);
        }
    }

    if (!cp_clip_intersect((int16_t)(x + 4), (int16_t)(y + 16),
                           (uint16_t)(ww - 8), (uint16_t)(wh - 20))) return;

    if (client_only) {
        cp_rect(cur_dx0, cur_dy0,
                (uint16_t)(cur_dx1 - cur_dx0), (uint16_t)(cur_dy1 - cur_dy0), 1);
    }

    if (id == APP_FILES) {
        char szbuf[8];
        cp_text_P((int16_t)(x + 6), (int16_t)(y + 18), PSTR("NAME          BYTES"), 0);
        cp_rect((int16_t)(x + 5), (int16_t)(y + 27), (uint16_t)(ww - 16), 1, 2);
        uint8_t shown = (fs_count > 6u) ? 6u : fs_count;
        for (uint8_t i = 0; i < shown; i++) {
            int16_t ry = (int16_t)(y + 30 + i * 12);
            if (ry + 10 <= cur_dy0 || ry - 1 >= cur_dy1) continue;
            uint8_t sel = (uint8_t)(i == files_sel);
            if (sel) cp_rect((int16_t)(x + 5), (int16_t)(ry - 1), (uint16_t)(ww - 16), 10, 3);
            if (fs_entries[i].type == FS_TYPE_UZE) {
                /* Mini 7x7 .UZE cartridge badge beside .UZE ROM rows */
                uint8_t bc = sel ? 1u : 3u;
                cp_rect((int16_t)(x + 7), ry, 7, 5, bc);
                cp_rect((int16_t)(x + 8), (int16_t)(ry + 5), 1, 2, bc);
                cp_rect((int16_t)(x + 10), (int16_t)(ry + 5), 1, 2, bc);
                cp_rect((int16_t)(x + 12), (int16_t)(ry + 5), 1, 2, bc);
                cp_text((int16_t)(x + 16), ry, fs_entries[i].name, sel ? 1u : 0u);
            } else {
                cp_text((int16_t)(x + 7), ry, fs_entries[i].name, sel ? 1u : 0u);
            }
            fmt_i32(szbuf, fs_entries[i].size);
            cp_text((int16_t)(x + 96), ry, szbuf, sel ? 1u : 0u);
        }
        /* Open button + SD/RAM mount indicator */
        cp_bevel((int16_t)(x + 6), (int16_t)(y + (int16_t)wh - 19), 42, 13, 2, 1);
        cp_text_P((int16_t)(x + 15), (int16_t)(y + (int16_t)wh - 16), PSTR("Open"), 0);
        cp_text_P((int16_t)(x + 54), (int16_t)(y + (int16_t)wh - 16),
                  fs_sd_mounted ? PSTR("SD+SPI RAM") : PSTR("SPI RAM FS"), 0);
    } else if (id == APP_EDIT) {
        /* Multi-line document view (up to 6 lines x 24 chars), culled by dirty Y */
        char line[26];
        uint8_t pos = 0, lno = 0, last_n = 0;
        while (pos < edit_len && lno < 6u) {
            uint8_t n = 0;
            while (pos < edit_len && n < 24u && edit_buf[pos] != '\n') line[n++] = edit_buf[pos++];
            if (pos < edit_len && edit_buf[pos] == '\n') pos++;
            line[n] = 0;
            int16_t ly = (int16_t)(y + 19 + lno * 10);
            if (ly + 9 > cur_dy0 && ly < cur_dy1) {
                cp_text((int16_t)(x + 7), ly, line, 0);
            }
            last_n = n;
            lno++;
        }
        /* Blink-free end-of-text cursor bar */
        if (lno > 0u && edit_len > 0u && edit_buf[edit_len - 1u] != '\n' && last_n < 24u) {
            int16_t cy_bar = (int16_t)(y + 19 + (lno - 1u) * 10 + 7);
            if (cy_bar >= cur_dy0 && cy_bar < cur_dy1) {
                cp_rect((int16_t)(x + 7 + last_n * 6), cy_bar, 5, 1, 3);
            }
        } else if (lno < 6u) {
            int16_t cy_bar = (int16_t)(y + 19 + lno * 10 + 7);
            if (cy_bar >= cur_dy0 && cy_bar < cur_dy1) {
                cp_rect((int16_t)(x + 7), cy_bar, 5, 1, 3);
            }
        }
        /* Compact click-to-type Mini-Keyboard (skipped entirely during fast text edits!) */
        int16_t ky0 = (int16_t)(y + (int16_t)wh - 54);
        if (cur_dy1 > ky0 - 2) {
            cp_rect((int16_t)(x + 5), (int16_t)(ky0 - 2), (uint16_t)(ww - 10), 1, 2);
            static PGM_P const krows[3] = { kb_row0_pgm, kb_row1_pgm, kb_row2_pgm };
            char ks[2]; ks[1] = 0;
            for (uint8_t r = 0; r < 3u; r++) {
                int16_t ky = (int16_t)(ky0 + r * 12);
                if (ky + 11 <= cur_dy0 || ky >= cur_dy1) continue;
                for (uint8_t c = 0; c < 13u; c++) {
                    int16_t kx = (int16_t)(x + 6 + c * 12);
                    cp_bevel(kx, ky, 11, 11, 2, 1);
                    ks[0] = (char)pgm_read_byte(krows[r] + c);
                    cp_text((int16_t)(kx + 3), (int16_t)(ky + 2), ks, 0);
                }
            }
            int16_t by = (int16_t)(ky0 + 36);
            if (by + 12 > cur_dy0 && by < cur_dy1) {
                cp_bevel((int16_t)(x + 6),   by, 34, 12, 2, 1); cp_text_P((int16_t)(x + 12),  (int16_t)(by + 3), PSTR("SPC"),  0);
                cp_bevel((int16_t)(x + 42),  by, 32, 12, 2, 1); cp_text_P((int16_t)(x + 48),  (int16_t)(by + 3), PSTR("ENT"),  0);
                cp_bevel((int16_t)(x + 76),  by, 26, 12, 2, 1); cp_text_P((int16_t)(x + 83),  (int16_t)(by + 3), PSTR("BS"),   0);
                cp_bevel((int16_t)(x + 104), by, 48, 12, 3, 1); cp_text_P((int16_t)(x + 115), (int16_t)(by + 3), PSTR("Save"), 1);
            }
        }
    } else if (id == APP_PAINT) {
        /* Toolbar: 4 color swatches + Pen / Box / Circ / Clr */
        if (cur_dy0 < y + 31) {
            for (uint8_t c = 0; c < 4u; c++) {
                int16_t sx = (int16_t)(x + 6 + c * 14);
                cp_bevel(sx, (int16_t)(y + 18), 12, 12, c, (uint8_t)(paint_color != c));
            }
            static const char t0[] PROGMEM = "Pen";
            static const char t1[] PROGMEM = "Box";
            static const char t2[] PROGMEM = "Cir";
            static const char t3[] PROGMEM = "Clr";
            static const char *const tlbl[4] PROGMEM = { t0, t1, t2, t3 };
            for (uint8_t t = 0; t < 4u; t++) {
                int16_t tx = (int16_t)(x + 64 + t * 21);
                uint8_t act = (uint8_t)(t < 3u && paint_tool == t);
                cp_bevel(tx, (int16_t)(y + 18), 20, 12, act ? 3u : 2u, (uint8_t)!act);
                cp_text_P((int16_t)(tx + 2), (int16_t)(y + 21), (PGM_P)pgm_read_word(&tlbl[t]), act ? 1u : 0u);
            }
        }
        /* Sunken Paint Canvas clipped cleanly to interior */
        if (cur_dy1 > y + 32) {
            int16_t cx = (int16_t)(x + 6), cy = (int16_t)(y + 33);
            uint16_t cw = (uint16_t)(ww - 12), ch = (uint16_t)(wh - 39);
            cp_bevel(cx, cy, cw, ch, 1, 0);
            if (cp_clip_intersect((int16_t)(cx + 1), (int16_t)(cy + 1),
                                  (uint16_t)(cw - 2), (uint16_t)(ch - 2))) {
                for (uint8_t i = 0; i < paint_count; i++) {
                    PaintStroke st;
                    UosSpiRead(DOC_SPI_BANK, (uint16_t)(PAINT_SPI_ADDR + (uint16_t)i * sizeof(st)),
                               &st, sizeof(st));
                    if (st.tool == PAINT_TOOL_PEN) {
                        cp_line((int16_t)(cx + st.x0), (int16_t)(cy + st.y0),
                                (int16_t)(cx + st.x1), (int16_t)(cy + st.y1), st.color);
                    } else if (st.tool == PAINT_TOOL_BOX) {
                        cp_rect((int16_t)(cx + st.x0), (int16_t)(cy + st.y0),
                                (uint16_t)(st.x1 - st.x0), (uint16_t)(st.y1 - st.y0), st.color);
                    } else {
                        cp_circle((int16_t)(cx + st.x0), (int16_t)(cy + st.y0), st.x1, st.color, 0);
                    }
                }
            }
        }
    } else if (id == APP_MINES) {
        char buf[8];
        /* Top bar: Mines left + Smiley Reset button */
        if (cur_dy0 < y + 32) {
            cp_bevel((int16_t)(x + 7), (int16_t)(y + 18), 32, 13, 0, 0);
            fmt_i32(buf, (int32_t)(MINE_TOTAL - mine_flags));
            cp_text((int16_t)(x + 17), (int16_t)(y + 21), buf, 1);
            cp_bevel((int16_t)(x + 52), (int16_t)(y + 18), 28, 13, 2, 1);
            cp_text_P((int16_t)(x + 59), (int16_t)(y + 21),
                      mine_state == 1u ? PSTR("B)") : (mine_state == 2u ? PSTR("X(") : PSTR(":)")), 0);
        }
        /* 8 x 6 Minesweeper grid (14x13 cells), row-culled */
        char chs[2]; chs[1] = 0;
        for (uint8_t r = 0; r < MINE_H; r++) {
            int16_t gy = (int16_t)(y + 35 + r * 13);
            if (gy + 12 <= cur_dy0 || gy >= cur_dy1) continue;
            for (uint8_t c = 0; c < MINE_W; c++) {
                uint8_t cell = mine_grid[r * MINE_W + c];
                int16_t gx = (int16_t)(x + 11 + c * 14);
                if (cell & MC_OPEN) {
                    cp_bevel(gx, gy, 13, 12, 1, 0);
                    if (cell & MC_MINE) {
                        cp_circle((int16_t)(gx + 6), (int16_t)(gy + 6), 3, 0, 0);
                    } else if ((cell & 0x0Fu) > 0u) {
                        chs[0] = (char)('0' + (cell & 0x0Fu));
                        cp_text((int16_t)(gx + 4), (int16_t)(gy + 3), chs, ((cell & 0x0Fu) == 1u) ? 3u : 0u);
                    }
                } else {
                    cp_bevel(gx, gy, 13, 12, 2, 1);
                    if (cell & MC_FLAG) {
                        chs[0] = 'F';
                        cp_text((int16_t)(gx + 4), (int16_t)(gy + 3), chs, 3u);
                    }
                }
            }
        }
    } else if (id == APP_CALC) {
        char buf[16], ks[2]; ks[1] = 0;
        if (cur_dy0 < y + 34) {
            cp_bevel((int16_t)(x + 7), (int16_t)(y + 19), (uint16_t)(ww - 14), 14, 0, 0);
            fmt_i32(buf, calc_cur);
            cp_text((int16_t)(x + 12), (int16_t)(y + 23), buf, 1);
        }
        if (cur_dy1 > y + 36) {
            for (uint8_t r = 0; r < 4u; r++) {
                for (uint8_t c = 0; c < 4u; c++) {
                    int16_t bx = (int16_t)(x + 7 + c * 23);
                    int16_t by = (int16_t)(y + 37 + r * 16);
                    cp_bevel(bx, by, 21, 14, 2, 1);
                    ks[0] = (char)pgm_read_byte(&calc_kmap_pgm[r * 4u + c]);
                    cp_text((int16_t)(bx + 8), (int16_t)(by + 4), ks, 0);
                }
            }
        }
    } else if (id == APP_CTRL) {
        cp_text_P((int16_t)(x + 7), (int16_t)(y + 19), PSTR("4+4 Hardware Themes (1-8):"), 0);
        for (uint8_t i = 0; i < NUM_THEMES; i++) {
            uint8_t col = (uint8_t)(i & 1u);
            uint8_t row = (uint8_t)(i >> 1);
            int16_t bx = (int16_t)(x + 7 + col * 81);
            int16_t by = (int16_t)(y + 30 + row * 16);
            uint8_t sel = (uint8_t)(i == cur_theme);
            cp_bevel(bx, by, 79, 14, sel ? 3u : 2u, (uint8_t)!sel);
            cp_text_P((int16_t)(bx + 4), (int16_t)(by + 4), themes_pgm[i].name, sel ? 1u : 0u);
        }
        cp_bevel((int16_t)(x + 7), (int16_t)(y + 98), (uint16_t)(ww - 16), 13, 2, 1);
        cp_text_P((int16_t)(x + 15), (int16_t)(y + 101),
                  uze_skip_warn ? PSTR(".UZE Flash Warn: OFF") : PSTR(".UZE Flash Warn: ON"), 0);
    } else if (id == APP_CMD) {
        /* Classic dark Command Prompt console + clickable quick-command bar */
        if (cur_dy0 < y + 104) {
            int16_t fill_y0 = (cur_dy0 > y + 16) ? cur_dy0 : (int16_t)(y + 16);
            int16_t fill_y1 = (cur_dy1 < y + 104) ? cur_dy1 : (int16_t)(y + 104);
            if (fill_y0 < fill_y1) {
                cp_rect((int16_t)(x + 4), fill_y0, (uint16_t)(ww - 8u), (uint16_t)(fill_y1 - fill_y0), 0);
            }
            for (uint8_t i = 0; i < cmd_line_cnt && i < CMD_MAX_LINES; i++) {
                int16_t ly = (int16_t)(y + 18 + i * 9);
                if (ly + 8 <= cur_dy0 || ly >= cur_dy1) continue;
                char ln[CMD_LINE_STRIDE];
                UosSpiRead(DOC_SPI_BANK, (uint16_t)(CMD_SPI_ADDR + (uint16_t)i * CMD_LINE_STRIDE),
                           ln, CMD_LINE_STRIDE);
                ln[CMD_LINE_STRIDE - 1u] = 0;
                cp_text((int16_t)(x + 7), ly, ln, (ln[0] == '>') ? 3u : 1u);
            }
            if (y + 101 > cur_dy0 && y + 92 < cur_dy1) {
                cp_text_P((int16_t)(x + 7), (int16_t)(y + 92), PSTR("UNOS>"), 3);
                if (cmd_in_len) cp_text((int16_t)(x + 39), (int16_t)(y + 92), cmd_in, 1);
                cp_rect((int16_t)(x + 39 + cmd_in_len * 6), (int16_t)(y + 99), 5, 1, 1);
            }
        }
        if (cur_dy1 > y + 104) {
            int16_t by = (int16_t)(y + 106);
            cp_bevel((int16_t)(x + 6),   by, 28, 13, 2, 1); cp_text_P((int16_t)(x + 11),  (int16_t)(by + 3), PSTR("dir"),  0);
            cp_bevel((int16_t)(x + 36),  by, 34, 13, 2, 1); cp_text_P((int16_t)(x + 41),  (int16_t)(by + 3), PSTR("help"), 0);
            cp_bevel((int16_t)(x + 72),  by, 34, 13, 2, 1); cp_text_P((int16_t)(x + 77),  (int16_t)(by + 3), PSTR("play"), 0);
            cp_bevel((int16_t)(x + 108), by, 28, 13, 2, 1); cp_text_P((int16_t)(x + 113), (int16_t)(by + 3), PSTR("mem"),  0);
            cp_bevel((int16_t)(x + 138), by, 30, 13, 2, 1); cp_text_P((int16_t)(x + 144), (int16_t)(by + 3), PSTR("cls"),  0);
        }
    } else if (id == APP_MUSIC) {
        /* Dark LCD screen with track/station title + 3-bar live VU meters */
        if (cur_dy0 < y + 62) {
            if (cur_dy0 < y + 44) {
                cp_bevel((int16_t)(x + 7), (int16_t)(y + 19), (uint16_t)(ww - 14u), 42, 0, 0);
                if (radio_mode) {
                    cp_text((int16_t)(x + 12), (int16_t)(y + 22), radio_label, 1);
                } else {
                    cp_text_P((int16_t)(x + 12), (int16_t)(y + 22),
                              (PGM_P)pgm_read_word(&music_names_pgm[music_track]), 1);
                }
                char st[22];
                if (radio_mode) {
                    if (!music_playing) {
                        strcpy_P(st, PSTR("RADIO STOP  V:"));
                        uint8_t sl = (uint8_t)strlen(st);
                        st[sl] = (char)('0' + music_vol); st[sl + 1u] = 0;
                    } else if (!radio_connected) {
                        strcpy_P(st, PSTR("UMX1 CONNECTING..."));
                    } else if (!radio_started) {
                        strcpy_P(st, PSTR("BUFFERING ADPCM..."));
                    } else {
                        strcpy_P(st, radio_half_rate ? PSTR("LIVE 0b 7.8k V:") : PSTR("LIVE 0b 15k  V:"));
                        st[5] = (char)('0' + (radio_bits & 7u));
                        uint8_t sl = (uint8_t)strlen(st);
                        st[sl] = (char)('0' + music_vol); st[sl + 1u] = 0;
                    }
                } else {
                    strcpy_P(st, music_playing ? PSTR("PLAYING  VOL:") : PSTR("STOPPED  VOL:"));
                    uint8_t sl = (uint8_t)strlen(st);
                    st[sl] = (char)('0' + music_vol); st[sl + 1u] = 0;
                }
                cp_text((int16_t)(x + 12), (int16_t)(y + 33), st, music_playing ? 3u : 2u);
            } else {
                cp_rect((int16_t)(x + 9), (int16_t)(y + 44), (uint16_t)(ww - 18u), 15, 0);
            }
            for (uint8_t ch = 0; ch < 3u; ch++) {
                int16_t vy = (int16_t)(y + 45 + ch * 5);
                uint16_t bw = (uint16_t)(music_vu[ch] * 5u);
                if (bw > 120u) bw = 120u;
                cp_rect((int16_t)(x + 12), vy, 120, 3, 2);
                if (bw) cp_rect((int16_t)(x + 12), vy, bw, 3, (ch == 0u) ? 1u : 3u);
            }
        }
        /* Row 1: Transport & Volume: |<  Play/Stop  >|  -  + */
        if (cur_dy1 > y + 64) {
            int16_t by = (int16_t)(y + 66);
            cp_bevel((int16_t)(x + 7),   by, 22, 16, 2, 1); cp_text_P((int16_t)(x + 12),  (int16_t)(by + 5), PSTR("|<"), 0);
            cp_bevel((int16_t)(x + 31),  by, 46, 16, music_playing ? 3u : 2u, (uint8_t)!music_playing);
            cp_text_P((int16_t)(x + 42), (int16_t)(by + 5), music_playing ? PSTR("Stop") : PSTR("Play"), music_playing ? 1u : 0u);
            cp_bevel((int16_t)(x + 79),  by, 22, 16, 2, 1); cp_text_P((int16_t)(x + 84),  (int16_t)(by + 5), PSTR(">|"), 0);
            cp_bevel((int16_t)(x + 105), by, 20, 16, 2, 1); cp_text_P((int16_t)(x + 112), (int16_t)(by + 5), PSTR("-"), 0);
            cp_bevel((int16_t)(x + 127), by, 20, 16, 2, 1); cp_text_P((int16_t)(x + 134), (int16_t)(by + 5), PSTR("+"), 0);
        }
        /* Row 2: Source & Rate: [Synth] [Radio] [7.8k / 15.7k] */
        if (cur_dy1 > y + 84) {
            int16_t by2 = (int16_t)(y + 86);
            cp_bevel((int16_t)(x + 7),   by2, 44, 16, !radio_mode ? 3u : 2u, radio_mode);
            cp_text_P((int16_t)(x + 14), (int16_t)(by2 + 5), PSTR("Synth"), !radio_mode ? 1u : 0u);
            cp_bevel((int16_t)(x + 53),  by2, 46, 16, radio_mode ? 3u : 2u, (uint8_t)!radio_mode);
            cp_text_P((int16_t)(x + 61), (int16_t)(by2 + 5), PSTR("Radio"), radio_mode ? 1u : 0u);
            cp_bevel((int16_t)(x + 103), by2, 44, 16, radio_half_rate ? 3u : 2u, (uint8_t)!radio_half_rate);
            cp_text_P((int16_t)(x + 112),(int16_t)(by2 + 5),
                      radio_half_rate ? PSTR("7.8k") : PSTR("15k"), radio_half_rate ? 1u : 0u);
        }
    }
}

static void composite_dirty_on_coproc(void) {
    if (!has_dirty) return;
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
                cp_rect(cur_dx0, cur_dy0, (uint16_t)(cur_dx1 - cur_dx0),
                        (uint16_t)((cur_dy1 < UZEOS_TASKBAR_Y ? cur_dy1 : UZEOS_TASKBAR_Y) - cur_dy0), 3);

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

        /* Start Menu (8 Apps + Cascade) */
        if (start_open && cp_clip_intersect(2, START_Y, 96, (uint16_t)(UZEOS_TASKBAR_Y - START_Y))) {
            static const char m0[] PROGMEM = "Files";
            static const char m1[] PROGMEM = "Text Editor";
            static const char m2[] PROGMEM = "Paint";
            static const char m3[] PROGMEM = "Minesweeper";
            static const char m4[] PROGMEM = "Calculator";
            static const char m5[] PROGMEM = "Themes (4+4)";
            static const char m6[] PROGMEM = "Command Prompt";
            static const char m7[] PROGMEM = "Music Player";
            static const char m8[] PROGMEM = "Cascade All";
            static const char *const mitems[9] PROGMEM = { m0, m1, m2, m3, m4, m5, m6, m7, m8 };
            cp_bevel(2, START_Y, 94, (uint16_t)(UZEOS_TASKBAR_Y - START_Y), 2, 1);
            cp_rect(4, START_Y + 2, 90, 12, 3);
            cp_text_P(8, START_Y + 5, PSTR("UNOS v2"), 1);
            for (uint8_t i = 0; i < 9u; i++) {
                cp_text_P(8, (int16_t)(START_Y + 17 + i * 11), (PGM_P)pgm_read_word(&mitems[i]), 0);
            }
        }
    }

    /* Enterprise-128 4+4 Taskbar (dynamic tab widths for all open apps) */
    if (cur_dy1 > UZEOS_TASKBAR_Y &&
        cp_clip_intersect(0, UZEOS_TASKBAR_Y, UZEOS_SCREEN_W, UZEOS_TASKBAR_H)) {
        uint8_t top_id = top_visible_win();
        uint8_t open_cnt = 0;
        for (uint8_t i = 0; i < NUM_WINS; i++) if (wins[i].flags & WIN_OPEN) open_cnt++;
        uint16_t tab_w = (open_cnt <= 4u) ? 46u : (uint16_t)(196u / open_cnt);

        cp_rect(0, UZEOS_TASKBAR_Y, UZEOS_SCREEN_W, UZEOS_TASKBAR_H, 2);
        cp_rect(0, UZEOS_TASKBAR_Y, UZEOS_SCREEN_W, 1, 1);
        cp_bevel(2, (int16_t)(UZEOS_TASKBAR_Y + 2), 38, 12, 3, (uint8_t)!start_open);
        cp_text_P(6, (int16_t)(UZEOS_TASKBAR_Y + 5), PSTR("UNOS"), 0);

        int16_t bx = 43;
        for (uint8_t i = 0; i < NUM_WINS; i++) {
            if (!(wins[i].flags & WIN_OPEN)) continue;
            uint8_t is_active = (uint8_t)(i == top_id);
            cp_bevel(bx, (int16_t)(UZEOS_TASKBAR_Y + 2), (uint16_t)(tab_w - 2u), 12,
                     is_active ? 3u : 2u, (uint8_t)!is_active);
            cp_text_P((int16_t)(bx + 4), (int16_t)(UZEOS_TASKBAR_Y + 5),
                      (PGM_P)pgm_read_word(&win_tabs_pgm[i]), is_active ? 0u : 1u);
            bx = (int16_t)(bx + (int16_t)tab_w);
        }

        char clk[8];
        clk[0] = '1'; clk[1] = '8';
        clk[2] = (clk_sec & 1u) ? ':' : ' ';
        clk[3] = (char)('0' + (clk_min / 10)); clk[4] = (char)('0' + (clk_min % 10));
        clk[5] = 0;
        cp_bevel(244, (int16_t)(UZEOS_TASKBAR_Y + 2), 42, 12, 0, 0);
        cp_text(249, (int16_t)(UZEOS_TASKBAR_Y + 5), clk, 3);
    }

    draw_flush();

    uos_coproc_active_win = top_visible_win();
    uos_coproc_calc_val   = calc_cur;
    uos_coproc_edit_len   = edit_len;
    uos_coproc_paint_cnt  = paint_count;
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
    ucp_avr_tx_frame(COPROC_CMD_FB_READ_LINES, ++ucp_seq, COPROC_FLAG_NO_CRC,
                     &rl, sizeof(rl), uart_put, NULL);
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
                    UosSpiWrite(UZEOS_FB_BANK, (uint16_t)(y * UZEOS_FB_STRIDE),
                                row_buf, UZEOS_FB_STRIDE);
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
        if (wins[id].flags & WIN_OPEN) {
            open_or_focus_win(id);
            return;
        }
    }
}

static void handle_key(uint8_t key, uint8_t mods) {
    if (key == 0u) return;
    uos_coproc_last_key = key;
    uos_coproc_key_cnt++;

    /* Modal .UZE confirmation dialog captures keyboard input while open */
    if (dlg_open) {
        if (key == UOS_KEY_ESC) { close_uze_dialog(); return; }
        if (key == UOS_KEY_ENTER) { confirm_uze_dialog(); return; }
        if (key == ' ') {
            dlg_dont_remind ^= 1u;
            mark_dirty_rect(DLG_X + 8, DLG_Y + 59, 130, 14);
        }
        return;
    }

    /* Global shortcuts */
    if (key == UOS_KEY_ESC) {
        start_open ^= 1u;
        mark_start_menu_dirty();
        mark_dirty_taskbar();
        return;
    }
    if (key >= UOS_KEY_F1 && key <= UOS_KEY_F5) {
        start_open = 0;
        open_or_focus_win((uint8_t)(key - UOS_KEY_F1));
        return;
    }
    if (key == UOS_KEY_F6 || ((mods & (UOS_MOD_CTRL | UOS_MOD_ALT)) && key == UOS_KEY_TAB)) {
        start_open = 0;
        cycle_open_window();
        return;
    }

    uint8_t top = top_visible_win();
    if (top == 0xFFu) return;

    if (top == APP_EDIT) {
        if ((mods & UOS_MOD_CTRL) && (key == 's' || key == 'S')) {
            doc_save_current();
            mark_edit_text_dirty(0u);
        } else if (key == UOS_KEY_BKSP || key == UOS_KEY_DEL) {
            if (edit_len > 0u) {
                uint8_t old_lno = edit_cursor_line();
                edit_buf[--edit_len] = 0;
                mark_edit_text_dirty((uint8_t)(edit_cursor_line() != old_lno));
            }
        } else if (key == UOS_KEY_ENTER) {
            if (edit_len + 1u < EDIT_BUF_MAX) {
                edit_buf[edit_len++] = '\n'; edit_buf[edit_len] = 0;
                mark_edit_text_dirty(1u);
            }
        } else if (key >= 0x20u && key <= 0x7Eu) {
            if (edit_len + 1u < EDIT_BUF_MAX) {
                uint8_t old_lno = edit_cursor_line();
                edit_buf[edit_len++] = (char)key; edit_buf[edit_len] = 0;
                mark_edit_text_dirty((uint8_t)(edit_cursor_line() != old_lno));
            }
        }
    } else if (top == APP_CALC) {
        if (key == UOS_KEY_ENTER) key = '=';
        else if (key == UOS_KEY_BKSP || key == 'c') key = 'C';
        if ((key >= '0' && key <= '9') || key == '+' || key == '-' ||
            key == '*' || key == '/' || key == '=' || key == 'C') {
            calc_press((char)key);
            mark_calc_lcd_dirty();
        }
    } else if (top == APP_FILES) {
        if (key == UOS_KEY_UP && files_sel > 0u) {
            files_sel--; mark_files_list_dirty();
        } else if (key == UOS_KEY_DOWN && files_sel + 1u < fs_count) {
            files_sel++; mark_files_list_dirty();
        } else if (key == UOS_KEY_ENTER) {
            open_fs_entry(files_sel);
        }
    } else if (top == APP_CTRL) {
        if (key >= '1' && key <= (char)('0' + NUM_THEMES)) {
            apply_theme((uint8_t)(key - '1'));
            mark_win_dirty(APP_CTRL);
        } else if (key == UOS_KEY_UP && cur_theme > 0u) {
            apply_theme((uint8_t)(cur_theme - 1u));
            mark_win_dirty(APP_CTRL);
        } else if (key == UOS_KEY_DOWN && cur_theme + 1u < NUM_THEMES) {
            apply_theme((uint8_t)(cur_theme + 1u));
            mark_win_dirty(APP_CTRL);
        }
    } else if (top == APP_MINES) {
        if (key == 'r' || key == 'R' || key == UOS_KEY_ENTER) {
            mines_reset((uint8_t)(uos_audio_frame_counter + 1u));
            mark_mines_client_dirty();
        }
    } else if (top == APP_PAINT) {
        if (key >= '1' && key <= '4') { paint_color = (uint8_t)(key - '1'); mark_paint_toolbar_dirty(); }
        else if (key == 'p' || key == 'P') { paint_tool = PAINT_TOOL_PEN;  mark_paint_toolbar_dirty(); }
        else if (key == 'b' || key == 'B') { paint_tool = PAINT_TOOL_BOX;  mark_paint_toolbar_dirty(); }
        else if (key == 'c' || key == 'C') { paint_tool = PAINT_TOOL_CIRC; mark_paint_toolbar_dirty(); }
        else if (key == 'x' || key == 'X') { paint_clear();                mark_paint_canvas_dirty(); }
    } else if (top == APP_CMD) {
        if (key == UOS_KEY_BKSP || key == UOS_KEY_DEL) {
            if (cmd_in_len > 0u) { cmd_in[--cmd_in_len] = 0; mark_cmd_prompt_dirty(); }
        } else if (key == UOS_KEY_ENTER) {
            char runbuf[CMD_IN_MAX];
            memcpy(runbuf, cmd_in, CMD_IN_MAX);
            cmd_in_len = 0; cmd_in[0] = 0;
            cmd_execute(runbuf);
        } else if (key >= 0x20u && key <= 0x7Eu && cmd_in_len + 1u < CMD_IN_MAX) {
            cmd_in[cmd_in_len++] = (char)key;
            cmd_in[cmd_in_len] = 0;
            mark_cmd_prompt_dirty();
        }
    } else if (top == APP_MUSIC) {
        if (key == ' ' || key == UOS_KEY_ENTER) {
            music_playing ^= 1u;
            uos_coproc_music_play = music_playing;
            if (radio_mode) {
                if (music_playing) radio_open_stream();
                else radio_close_stream();
            }
            mark_win_dirty(APP_MUSIC);
        } else if (key == 'r' || key == 'R') {
            if (!radio_mode) {
                radio_mode = 1u; uos_coproc_radio_mode = 1u;
                radio_ring_reset();
                if (music_playing) radio_open_stream();
                else strcpy_P(radio_label, PSTR("Press Play for Radio"));
            } else {
                radio_close_stream(); radio_mode = 0u; uos_coproc_radio_mode = 0u;
            }
            mark_win_dirty(APP_MUSIC);
        } else if (key == 'h' || key == 'H') {
            radio_half_rate ^= 1u; uos_coproc_radio_half = radio_half_rate;
            if (radio_mode && radio_stream_ok == 2u) radio_send_preset();
            mark_win_dirty(APP_MUSIC);
        } else if (key == UOS_KEY_LEFT) {
            music_track = (uint8_t)((music_track + MUSIC_NUM_TRACKS - 1u) % MUSIC_NUM_TRACKS);
            music_step = 0; music_tick = 0; uos_coproc_music_trk = music_track;
            if (radio_mode && radio_stream_ok == 2u) radio_send_preset();
            mark_music_lcd_dirty();
        } else if (key == UOS_KEY_RIGHT) {
            music_track = (uint8_t)((music_track + 1u) % MUSIC_NUM_TRACKS);
            music_step = 0; music_tick = 0; uos_coproc_music_trk = music_track;
            if (radio_mode && radio_stream_ok == 2u) radio_send_preset();
            mark_music_lcd_dirty();
        } else if (key == '+' || key == '=') {
            if (music_vol < 3u) music_vol++;
            mark_music_lcd_dirty();
        } else if (key == '-') {
            if (music_vol > 1u) music_vol--;
            mark_music_lcd_dirty();
        }
    }
}

/* =========================================================================
 * Pointer & App Event Routing
 * ========================================================================= */
static void handle_pointer(const UosPointerInput *p) {
    int16_t px = UosCursorX(), py = UosCursorY();
    uint8_t pressed_a = (uint8_t)(p->pressed & UOS_POINTER_PRIMARY);
    uint8_t pressed_b = (uint8_t)(p->pressed & UOS_POINTER_SECONDARY);
    uint8_t held_a    = (uint8_t)(p->buttons & UOS_POINTER_PRIMARY);

    if (p->source != UOS_INPUT_NONE) uos_coproc_input_src = p->source;
    if (p->key != 0u) handle_key(p->key, UosPs2Modifiers());

    if (p->raw_pressed & BTN_START) {
        start_open ^= 1u;
        mark_start_menu_dirty();
        mark_dirty_taskbar();
        return;
    }
    if (p->raw_pressed & BTN_SELECT) {
        start_open = 0;
        cycle_open_window();
        return;
    }

    if (drag_mode != DRAG_NONE) {
        if (!held_a) { drag_mode = DRAG_NONE; return; }
        uint8_t id = top_visible_win();
        if (id == 0xFFu) { drag_mode = DRAG_NONE; return; }
        WmWindow *w = &wins[id];
        if (drag_mode == DRAG_MOVE) {
            int16_t nx = (int16_t)(px - drag_ox);
            int16_t ny = (int16_t)(py - drag_oy);
            if (nx < 0) nx = 0;
            if (ny < 0) ny = 0;
            if (nx + (int16_t)w->w > UZEOS_SCREEN_W) nx = (int16_t)(UZEOS_SCREEN_W - (int16_t)w->w);
            if (ny + (int16_t)w->h > UZEOS_TASKBAR_Y) ny = (int16_t)(UZEOS_TASKBAR_Y - (int16_t)w->h);
            if (nx != w->x || ny != w->y) {
                mark_win_dirty(id);
                w->x = nx; w->y = ny;
                mark_win_dirty(id);
            }
        } else {
            int16_t nw = (int16_t)(px - w->x + 3);
            int16_t nh = (int16_t)(py - w->y + 3);
            if (nw < (int16_t)w->min_w) nw = (int16_t)w->min_w;
            if (nh < (int16_t)w->min_h) nh = (int16_t)w->min_h;
            if (w->x + nw > UZEOS_SCREEN_W) nw = (int16_t)(UZEOS_SCREEN_W - w->x);
            if (w->y + nh > UZEOS_TASKBAR_Y) nh = (int16_t)(UZEOS_TASKBAR_Y - w->y);
            if ((uint16_t)nw != w->w || (uint16_t)nh != w->h) {
                mark_win_dirty(id);
                w->w = (uint16_t)nw; w->h = (uint16_t)nh;
                mark_win_dirty(id);
            }
        }
        return;
    }

    if (!pressed_a && !pressed_b) return;

    /* 0. Modal .UZE Flash-Rewrite Confirmation Dialog intercepts clicks */
    if (dlg_open) {
        if (pressed_a) {
            if (px >= DLG_X + DLG_W - 12 && px < DLG_X + DLG_W &&
                py >= DLG_Y + 2 && py < DLG_Y + 14) {
                close_uze_dialog();
            } else if (px >= DLG_X + 10 && px < DLG_X + 150 &&
                       py >= DLG_Y + 58 && py < DLG_Y + 74) {
                dlg_dont_remind ^= 1u;
                mark_dirty_rect(DLG_X + 8, DLG_Y + 59, 130, 14);
            } else if (px >= DLG_X + 38 && px < DLG_X + 92 &&
                       py >= DLG_Y + 78 && py < DLG_Y + 94) {
                confirm_uze_dialog();
            } else if (px >= DLG_X + 104 && px < DLG_X + 164 &&
                       py >= DLG_Y + 78 && py < DLG_Y + 94) {
                close_uze_dialog();
            }
        }
        return;
    }

    /* 1. Taskbar clicks */
    if (pressed_a && py >= UZEOS_TASKBAR_Y) {
        if (px < 41) {
            start_open ^= 1u;
            mark_start_menu_dirty();
            mark_dirty_taskbar();
            return;
        }
        uint8_t open_cnt = 0;
        for (uint8_t i = 0; i < NUM_WINS; i++) if (wins[i].flags & WIN_OPEN) open_cnt++;
        uint16_t tab_w = (open_cnt <= 4u) ? 46u : (uint16_t)(196u / open_cnt);
        int16_t bx = 43;
        for (uint8_t i = 0; i < NUM_WINS; i++) {
            if (!(wins[i].flags & WIN_OPEN)) continue;
            if (px >= bx && px < bx + (int16_t)tab_w) {
                if (start_open) { start_open = 0; mark_start_menu_dirty(); }
                if (i == top_visible_win()) {
                    mark_win_dirty(i); wins[i].flags |= WIN_MIN; mark_dirty_taskbar();
                } else {
                    open_or_focus_win(i);
                }
                return;
            }
            bx = (int16_t)(bx + (int16_t)tab_w);
        }
        return;
    }

    /* 2. Start Menu item clicks */
    if (pressed_a && start_open && px >= 2 && px < 96 && py >= START_Y && py < UZEOS_TASKBAR_Y) {
        start_open = 0;
        mark_start_menu_dirty();
        mark_dirty_taskbar();
        if (py >= START_Y + 15) {
            uint8_t item = (uint8_t)((py - (START_Y + 15)) / 11);
            if (item < NUM_WINS) open_or_focus_win(item);
            else if (item == 8u) cascade_windows();
        }
        return;
    }
    if (start_open) {
        start_open = 0;
        mark_start_menu_dirty();
        mark_dirty_taskbar();
    }

    /* 3. Overlapping windows hit-test (top -> bottom) */
    for (int8_t zi = (int8_t)(NUM_WINS - 1); zi >= 0; zi--) {
        uint8_t id = zorder[zi];
        WmWindow *w = &wins[id];
        if (!(w->flags & WIN_OPEN) || (w->flags & WIN_MIN)) continue;
        if (px < w->x || px >= w->x + (int16_t)w->w ||
            py < w->y || py >= w->y + (int16_t)w->h) continue;

        if (id != top_visible_win()) raise_window(id);

        if (pressed_a && py < w->y + 14) {
            if (px >= w->x + (int16_t)w->w - 11) {
                mark_win_dirty(id);
                w->flags &= (uint8_t)~(WIN_OPEN | WIN_MIN | WIN_MAX);
                mark_dirty_taskbar();
            } else if (px >= w->x + (int16_t)w->w - 21) {
                toggle_max_win(id);
            } else if (px >= w->x + (int16_t)w->w - 31) {
                mark_win_dirty(id);
                w->flags |= WIN_MIN;
                mark_dirty_taskbar();
            } else if (!(w->flags & WIN_MAX)) {
                drag_mode = DRAG_MOVE;
                drag_ox = (int16_t)(px - w->x);
                drag_oy = (int16_t)(py - w->y);
            }
            return;
        }

        if (pressed_a && !(w->flags & WIN_MAX) &&
            px >= w->x + (int16_t)w->w - 10 && py >= w->y + (int16_t)w->h - 10) {
            drag_mode = DRAG_RESIZE;
            return;
        }

        /* App-specific client click handlers */
        if (id == APP_FILES && pressed_a) {
            if (py >= w->y + (int16_t)w->h - 20 && px >= w->x + 6 && px < w->x + 48) {
                open_fs_entry(files_sel);
            } else if (py >= w->y + 29 && py < w->y + 101) {
                uint8_t row = (uint8_t)((py - (w->y + 29)) / 12);
                if (row < fs_count) {
                    if (row == files_sel) open_fs_entry(row);
                    else { files_sel = row; mark_files_list_dirty(); }
                }
            }
        } else if (id == APP_EDIT && pressed_a) {
            int16_t ky0 = (int16_t)(w->y + (int16_t)w->h - 54);
            if (py >= ky0 && py < ky0 + 36 && px >= w->x + 6) {
                int16_t r = (int16_t)((py - ky0) / 12);
                int16_t c = (int16_t)((px - (w->x + 6)) / 12);
                if (r >= 0 && r < 3 && c >= 0 && c < 13 && edit_len + 1u < EDIT_BUF_MAX) {
                    PGM_P rp = (r == 0) ? kb_row0_pgm : (r == 1 ? kb_row1_pgm : kb_row2_pgm);
                    uint8_t old_lno = edit_cursor_line();
                    edit_buf[edit_len++] = (char)pgm_read_byte(rp + c);
                    edit_buf[edit_len] = 0;
                    mark_edit_text_dirty((uint8_t)(edit_cursor_line() != old_lno));
                }
            } else if (py >= ky0 + 36 && py < ky0 + 49) {
                if (px >= w->x + 6 && px < w->x + 40 && edit_len + 1u < EDIT_BUF_MAX) {
                    uint8_t old_lno = edit_cursor_line();
                    edit_buf[edit_len++] = ' '; edit_buf[edit_len] = 0;
                    mark_edit_text_dirty((uint8_t)(edit_cursor_line() != old_lno));
                } else if (px >= w->x + 42 && px < w->x + 74 && edit_len + 1u < EDIT_BUF_MAX) {
                    edit_buf[edit_len++] = '\n'; edit_buf[edit_len] = 0;
                    mark_edit_text_dirty(1u);
                } else if (px >= w->x + 76 && px < w->x + 102 && edit_len > 0u) {
                    uint8_t old_lno = edit_cursor_line();
                    edit_buf[--edit_len] = 0;
                    mark_edit_text_dirty((uint8_t)(edit_cursor_line() != old_lno));
                } else if (px >= w->x + 104 && px < w->x + 152) {
                    doc_save_current();
                    mark_edit_text_dirty(0u);
                }
            }
        } else if (id == APP_PAINT && pressed_a) {
            if (py >= w->y + 18 && py < w->y + 30) {
                if (px >= w->x + 6 && px < w->x + 62) {
                    paint_color = (uint8_t)((px - (w->x + 6)) / 14);
                    if (paint_color > 3u) paint_color = 3u;
                    mark_paint_toolbar_dirty();
                } else if (px >= w->x + 64 && px < w->x + 148) {
                    uint8_t t = (uint8_t)((px - (w->x + 64)) / 21);
                    if (t < 3u) { paint_tool = t; mark_paint_toolbar_dirty(); }
                    else { paint_clear(); mark_paint_canvas_dirty(); }
                }
            } else if (py >= w->y + 34 && px >= w->x + 7) {
                uint8_t lx = (uint8_t)(px - (w->x + 6));
                uint8_t ly = (uint8_t)(py - (w->y + 33));
                if (paint_tool == PAINT_TOOL_PEN) {
                    paint_add_stroke(PAINT_TOOL_PEN, paint_color, lx, ly,
                                     (uint8_t)(lx + 10u), (uint8_t)(ly + 4u));
                } else if (paint_tool == PAINT_TOOL_BOX) {
                    paint_add_stroke(PAINT_TOOL_BOX, paint_color,
                                     (uint8_t)(lx > 8u ? lx - 8u : 1u),
                                     (uint8_t)(ly > 6u ? ly - 6u : 1u),
                                     (uint8_t)(lx + 8u), (uint8_t)(ly + 6u));
                } else {
                    paint_add_stroke(PAINT_TOOL_CIRC, paint_color, lx, ly, 9u, 0u);
                }
                mark_paint_canvas_dirty();
            }
        } else if (id == APP_MINES) {
            if (pressed_a && py >= w->y + 18 && py < w->y + 31 && px >= w->x + 52 && px < w->x + 80) {
                mines_reset((uint8_t)(uos_audio_frame_counter + 1u));
                mark_mines_client_dirty();
            } else if (py >= w->y + 35 && px >= w->x + 11) {
                int16_t col = (int16_t)((px - (w->x + 11)) / 14);
                int16_t row = (int16_t)((py - (w->y + 35)) / 13);
                if (col >= 0 && col < (int16_t)MINE_W && row >= 0 && row < (int16_t)MINE_H) {
                    uint8_t idx = (uint8_t)(row * (int16_t)MINE_W + col);
                    if (pressed_b) mines_toggle_flag(idx);
                    else mines_reveal(idx);
                    mark_mines_client_dirty();
                }
            }
        } else if (id == APP_CALC && pressed_a && py >= w->y + 37 && px >= w->x + 7) {
            int16_t col = (int16_t)((px - (w->x + 7)) / 23);
            int16_t row = (int16_t)((py - (w->y + 37)) / 16);
            if (col >= 0 && col < 4 && row >= 0 && row < 4) {
                calc_press((char)pgm_read_byte(&calc_kmap_pgm[row * 4 + col]));
                mark_calc_lcd_dirty();
            }
        } else if (id == APP_CTRL && pressed_a && py >= w->y + 30) {
            if (py >= w->y + 96 && py < w->y + 112) {
                uze_prefs_save((uint8_t)!uze_skip_warn);
                uos_coproc_uze_skip = uze_skip_warn;
                mark_dirty_rect((int16_t)(w->x + 6), (int16_t)(w->y + 96),
                                (int16_t)(w->w - 12u), 16);
            } else if (py < w->y + 94 && px >= w->x + 7 && px < w->x + 167) {
                uint8_t col = (px >= w->x + 88) ? 1u : 0u;
                uint8_t row = (uint8_t)((py - (w->y + 30)) / 16);
                uint8_t ti = (uint8_t)(row * 2u + col);
                if (ti < NUM_THEMES) {
                    apply_theme(ti);
                    mark_win_dirty(APP_CTRL);
                }
            }
        } else if (id == APP_CMD && pressed_a && py >= w->y + 105 && py < w->y + 120) {
            char qcmd[8];
            if (px >= w->x + 6 && px < w->x + 34)        { strcpy_P(qcmd, PSTR("dir")); cmd_execute(qcmd); }
            else if (px >= w->x + 36 && px < w->x + 70)  { strcpy_P(qcmd, PSTR("help")); cmd_execute(qcmd); }
            else if (px >= w->x + 72 && px < w->x + 106) { strcpy_P(qcmd, music_playing ? PSTR("stop") : PSTR("play")); cmd_execute(qcmd); }
            else if (px >= w->x + 108 && px < w->x + 136){ strcpy_P(qcmd, PSTR("mem")); cmd_execute(qcmd); }
            else if (px >= w->x + 138 && px < w->x + 168){ strcpy_P(qcmd, PSTR("cls")); cmd_execute(qcmd); }
        } else if (id == APP_MUSIC && pressed_a) {
            if (py >= w->y + 66 && py < w->y + 82) {
                if (px >= w->x + 7 && px < w->x + 29) {
                    music_track = (uint8_t)((music_track + MUSIC_NUM_TRACKS - 1u) % MUSIC_NUM_TRACKS);
                    music_step = 0; music_tick = 0; uos_coproc_music_trk = music_track;
                    if (radio_mode && radio_stream_ok == 2u) radio_send_preset();
                    mark_music_lcd_dirty();
                } else if (px >= w->x + 31 && px < w->x + 77) {
                    music_playing ^= 1u;
                    uos_coproc_music_play = music_playing;
                    if (radio_mode) {
                        if (music_playing) radio_open_stream();
                        else radio_close_stream();
                    }
                    mark_dirty_rect((int16_t)(w->x + 5), (int16_t)(w->y + 18),
                                    (int16_t)(w->w - 10u), 66);
                } else if (px >= w->x + 79 && px < w->x + 101) {
                    music_track = (uint8_t)((music_track + 1u) % MUSIC_NUM_TRACKS);
                    music_step = 0; music_tick = 0; uos_coproc_music_trk = music_track;
                    if (radio_mode && radio_stream_ok == 2u) radio_send_preset();
                    mark_music_lcd_dirty();
                } else if (px >= w->x + 105 && px < w->x + 125) {
                    if (music_vol > 1u) music_vol--;
                    mark_music_lcd_dirty();
                } else if (px >= w->x + 127 && px < w->x + 147) {
                    if (music_vol < 3u) music_vol++;
                    mark_music_lcd_dirty();
                }
            } else if (py >= w->y + 86 && py < w->y + 102) {
                if (px >= w->x + 7 && px < w->x + 51) {
                    if (radio_mode) { radio_close_stream(); radio_mode = 0u; uos_coproc_radio_mode = 0u; }
                    mark_win_dirty(APP_MUSIC);
                } else if (px >= w->x + 53 && px < w->x + 99) {
                    if (!radio_mode) {
                        radio_mode = 1u;
                        uos_coproc_radio_mode = 1u;
                        radio_ring_reset();
                        if (music_playing) {
                            radio_open_stream();
                        } else {
                            strcpy_P(radio_label, PSTR("Press Play for Radio"));
                        }
                        mark_win_dirty(APP_MUSIC);
                    }
                } else if (px >= w->x + 103 && px < w->x + 147) {
                    radio_half_rate ^= 1u;
                    uos_coproc_radio_half = radio_half_rate;
                    if (radio_mode) {
                        radio_ring_reset();
                        if (radio_stream_ok == 2u) radio_send_preset();
                    }
                    mark_dirty_rect((int16_t)(w->x + 5), (int16_t)(w->y + 84),
                                    (int16_t)(w->w - 10u), 20);
                }
            }
        }
        return;
    }

    /* 4. Desktop 16x16 icon clicks (Files, Edit, Paint, Mines, Calc, .UZE) */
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
 * Asset Upload & Boot Sequence
 * ========================================================================= */
static uint8_t upload_assets(void) {
    uint16_t total = 95u * 5u;
    for (uint16_t off = 0; off < total; ) {
        uint16_t n = (total - off > 230u) ? 230u : (uint16_t)(total - off);
        coproc_cmd_arena_load_t ah = { SLOT_FONT5X7, COPROC_BUF_RAW, off, total };
        memcpy(tx_buf, &ah, sizeof(ah));
        for (uint16_t i = 0; i < n; i++) {
            uint16_t idx = (uint16_t)(off + i);
            uint8_t g[5];
            UosGfxGlyph((char)(32u + idx / 5u), g);
            tx_buf[sizeof(ah) + i] = g[idx % 5u];
        }
        if (!coproc_send_and_ack(COPROC_CMD_ARENA_LOAD, tx_buf, (uint16_t)(sizeof(ah) + n))) return 0;
        off = (uint16_t)(off + n);
    }
    /* Slot 1: 6 x 16x16 1bpp SymbOS desktop icons (192 B, incl. .UZE ROM icon) */
    {
        uint16_t ibytes = (uint16_t)(NUM_ICONS16 * 32u);
        coproc_cmd_arena_load_t ah = { SLOT_ICONS16, COPROC_BUF_RAW, 0, ibytes };
        memcpy(tx_buf, &ah, sizeof(ah));
        for (uint16_t i = 0; i < ibytes; i++) {
            tx_buf[sizeof(ah) + i] = pgm_read_byte(&((const uint8_t *)icons16_pgm)[i]);
        }
        if (!coproc_send_and_ack(COPROC_CMD_ARENA_LOAD, tx_buf, (uint16_t)(sizeof(ah) + ibytes))) return 0;
    }
    return 1;
}

static uint8_t init_coprocessor(void) {
    DDRD |= _BV(PD3); PORTD &= (uint8_t)~_BV(PD3);
    for (volatile uint32_t i = 0; i < 40000ul; i++) {}
    PORTD |= _BV(PD3);
    for (volatile uint32_t i = 0; i < 300000ul; i++) {}

    uart_set_115200();
    uart_flush_rx();
    uart_puts_P(PSTR("AT\r\n"));
    if (!uart_wait_sub_P(PSTR("OK\r\n"), 400000ul)) {
        uart_set_9600();
        uart_flush_rx();
        uart_puts_P(PSTR("AT\r\n"));
        if (!uart_wait_sub_P(PSTR("OK\r\n"), 800000ul)) { uos_coproc_err = 1; return 0; }
    }

    /* Start non-blocking UMX1 UDP tunnel (wait full OK\r\n even at 9600 baud so
     * its reply can never be misread as AT+COPROC's OK!) */
    uart_flush_rx();
    uart_puts_P(PSTR("AT+UNMUX=1,00000001,000102030405060708090a0b0c0d0e0f101112131415161718191a1b1c1d1e1f,127.0.0.1,19991\r\n"));
    (void)uart_wait_sub_P(PSTR("OK\r\n"), 400000ul);
    for (volatile uint32_t i = 0; i < 30000ul; i++) {}
    uart_flush_rx();

    uart_puts_P(PSTR("AT+COPROC=1,1789772,20480\r\n"));
    if (!uart_wait_sub_P(PSTR("OK\r\n"), 800000ul)) { uos_coproc_err = 2; return 0; }
    for (volatile uint32_t i = 0; i < 30000ul; i++) {}

    uart_set_1790k();
    uart_flush_rx();

    uint8_t pong_ok = 0u;
    for (uint8_t tries = 0; tries < 3u && !pong_ok; tries++) {
        ucp_avr_ping(++ucp_seq, COPROC_FLAG_NO_CRC, uart_put, NULL);
        pong_ok = coproc_recv_reply(COPROC_RSP_PONG, 400000ul);
    }
    if (!pong_ok) { uos_coproc_err = 3; return 0; }
    if (!upload_assets()) { uos_coproc_err = 4; return 0; }

    coproc_cmd_fb_config_t fc = {
        UZEOS_SCREEN_W, UZEOS_SCREEN_H, COPROC_FMT_2BPP, 3,
        COPROC_FB_FLAG_PACKED_2BPP, 0, {0}, {0}, {0}
    };
    if (!coproc_send_and_ack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc))) {
        uos_coproc_err = 6; return 0;
    }
    return 1;
}

int main(void) {
    uint8_t banks;
    UosPointerInput pointer;

    DDRC = 0xff; PORTC = 0;
    if (pgm_read_byte(&unos_v2_rom_id[0]) == 0u) return 0; /* keep UZROMID1 marker */
    SetRenderingParameters(FIRST_RENDER_LINE, 0);

    /* Probe real SD FAT root directory before releasing SD for SPI RAM */
    sd_probe_and_release();

    banks = SpiRamInitGetSize();
    UosSpiInit();
    if (banks < 2u) { PORTC = 0xff; for (;;) {} }

    UosGfxBegin(); UosGfxClear(0); UosGfxEnd();
    apps_init_spiram();
    cmd_clear_log();
    mines_reset(1u);

    if (!init_coprocessor()) {
        UosGfxBegin(); UosGfxDrawString(12, 12, "COPROC INIT ERR", 1); UosGfxEnd();
        UosAudioInit();
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        for (;;) { UosAudioWaitFrame(); UosAudioService(); }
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

    for (;;) {
        UosAudioWaitFrame();
        uint8_t cur_fc = uos_audio_frame_counter;
        UosAudioService();

        /* Poll input & move cursor FIRST in guaranteed uninterrupted post-VSYNC VBLANK
         * so SNES Mouse 32-bit shifts & cursor SPI blit never collide with active video! */
        UosInputPoll(&pointer);
        UosCursorService(&pointer);
        handle_pointer(&pointer);
        UosAudioService();

        /* Pump live UzeNet Radio UMX1 audio/metadata packets in top VBLANK */
        uint8_t radio_live = (uint8_t)(radio_mode && music_playing);
        if (radio_live && !uos_spi_video_request) {
            /* Always drain incoming packets first so CU_UMX_EVQ_CAP=4 never overflows;
             * loop exits immediately when pending==0 (typically 1 pkt = ~6 lines). */
            uint8_t pump_n = (streaming || has_dirty) ? 2u : 4u;
            coproc_radio_pump(pump_n);
            UosAudioService();
            if (radio_label_dirty) {
                radio_label_dirty = 0u;
                if ((wins[APP_MUSIC].flags & WIN_OPEN) && !(wins[APP_MUSIC].flags & WIN_MIN)) {
                    mark_music_lcd_dirty();
                }
            }
        }

        if (++clk_tick >= 60u) {
            clk_tick = 0;
            if (++clk_sec >= 60u) { clk_sec = 0; if (++clk_min >= 60u) clk_min = 0; }
            if (!radio_live || clk_sec == 0u) {
                mark_dirty_rect(244, UZEOS_TASKBAR_Y, 44, UZEOS_TASKBAR_H);
            }
        }
        /* Gentle VU meter refresh (5 Hz in Synth, 1 Hz in Radio when buffer healthy) */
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

        /* Reclaim bottom-blanking (sync_pulse 12..8) for 1 safe radio poll ONLY
         * — never runs past sync_pulse 8 so VSYNC & UosAudioService are NEVER delayed! */
        if (radio_live && !uos_spi_video_request) {
            while (uos_audio_frame_counter == cur_fc) {
                if (sync_phase == 3u && sync_pulse <= 12u && sync_pulse >= 8u &&
                    !uos_spi_video_active && !uos_spi_video_request) {
                    coproc_radio_pump(1u);
                    break;
                }
            }
        }
    }
}
