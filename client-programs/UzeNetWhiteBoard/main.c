/*
 * UzeNetWhiteBoard — Collaborative 16-Color Whiteboard + Multi-User Voice Chat
 *
 * Architecture:
 *   - 160x208 16-color 4bpp SPI-RAM display (videoModeWB / color4bpp_scanline.inc)
 *       * Top toolbar:   160x16  (y=  0..15)  10 clickable tool/net/voice buttons
 *       * Shared canvas: 160x176 (y= 16..191) backed by ESP8266 Coprocessor 4bpp FB
 *       * Bottom HUD:    160x16  (y=192..207) 16 color swatches + Users + Voice VU
 *   - ESP8266 Coprocessor GPU @ 1,789,772 bps (AT+COPROC + COPROC_FB_FLAG_PACKED_4BPP):
 *       * Offloads 160x176 4bpp framebuffer (14,080 B), PEN/LINE/RECT/CIRCLE/
 *         FLOOD_FILL/GLYPH_RUN/CLEAR, and DIRTY_RLE scanline streaming.
 *   - Non-Destructive 60 FPS Overlay Layer:
 *       * SPI RAM Bank 1 (0x0000..0x36FF) mirrors the clean canvas; Bank 0 displays
 *         the live cursor, rubber-band shape previews, and up to 8 remote cursors.
 *   - Central Server via UMX1 (COPROC_CMD_UMX_IO — zero 4/8 player room cap!):
 *       * Stream 1 (WB_STREAM_DRAW):  Rooms (up to 64+ users), drawing ops, cursors,
 *                                     16-level server undo, late-joiner RLE snapshots.
 *       * Stream 2 (WB_STREAM_VOICE): Unreliable full-duplex 3,933 Hz 4-bit IMA-ADPCM
 *                                     with server-side N-minus-1 voice mixing!
 *   - Input & Audio:
 *       * Port 1: Auto-detected SNES Mouse OR SNES Joypad.
 *       * Port 2: Auto-detected UzeMic (ATtiny85 UzeBus 0xA0..0xAF, 3,933 Hz ADPCM4).
 *       * Speaker: 15,734 Hz double-buffered DAC (soundMixerUOSBuffered.s) with 4x
 *         linearly-interpolated voice playback + subtle UI feedback clicks/chimes.
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <util/delay.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include <spiram.h>

#include "uos_display.h"
#include "uos_spi.h"
#include "uos_audio.h"
#include "videoModeWB/videoModeWB.h"

#include "coproc/uzenet_coproc.h"
#include "coproc/un_coproc_avr.h"
#include "coproc/un_pa7.h"
#include "coproc/uzemic_protocol.h"
#include "wb_protocol.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Palette indices matching videoModeWB.c */
#define C_WHITE   0u
#define C_BLACK   1u
#define C_DGRAY   2u
#define C_LGRAY   3u
#define C_RED     4u
#define C_ORANGE  5u
#define C_YELLOW  6u
#define C_LIME    7u
#define C_GREEN   8u
#define C_CYAN    9u
#define C_SKY    10u
#define C_BLUE   11u
#define C_NAVY   12u
#define C_PURPLE 13u
#define C_PINK   14u
#define C_BROWN  15u

/* Coprocessor Arena slots */
#define SLOT_FONT       0u  /* 475 B: 95 x 5-byte column-major 5x7 ASCII font */
#define SLOT_ROW        1u  /* 160 B: 8bpp scanline staging for snapshot push */

/* SPI RAM layout */
#define SPI_BANK_DISP   0u
#define SPI_BANK_SHADOW 1u
#define SPI_SHADOW_OFF  0x0000u  /* 14,080 B: clean 160x176 4bpp canvas copy */
#define SPI_UNDO_OFF    0x4000u  /* 14,080 B: offline local 1-level undo copy */

/* Drawing tools */
enum {
    TOOL_PEN = 0,
    TOOL_LINE,
    TOOL_RECT,
    TOOL_CIRCLE,
    TOOL_FILL,
    TOOL_ERASE,
    TOOL_TEXT,
    TOOL_COUNT
};

/* Voice modes */
enum {
    VMODE_PTT = 0,
    VMODE_OPEN,
    VMODE_LOOP,
    VMODE_MUTE,
    VMODE_COUNT
};

/* Network states */
enum {
    NET_OFFLINE = 0,
    NET_ONLINE
};

/* UzeBus / SNES PORTA pins */
#define WB_PIN_P1_DATA  _BV(PA0)
#define WB_PIN_P2_DATA  _BV(PA1)
#define WB_PIN_LATCH    _BV(PA2)
#define WB_PIN_CLK      _BV(PA3)

#define WB_RX_CAP       384u
#define WB_NUM_STRIPS   44u  /* 176 rows / 4 rows per strip */
#define WB_MAX_REM_CUR  8u
#define WB_MAX_ROOMS    6u

/* Embedded 20-byte UzeNet ROM identity (UZROMID1 | room_rom_id[8] | build_le32)
 * so both uzenet.us/try/ (/whiteboard/ws) and the official ROM catalog detect it. */
static const uint8_t k_wb_rom_id[20] PROGMEM __attribute__((used)) = {
    'U','Z','R','O','M','I','D','1',
    'U','Z','W','B','0','0','0','1',
    0x05u, 0x00u, 0x00u, 0x00u
};

static const uint8_t wb_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* Preset text stamps (selectable when TOOL_TEXT is active via SELECT or click) */
static const char k_stamps[6][10] PROGMEM = {
    "HELLO!", "UZEBOX", "OK!", "IDEA:", "->HERE", "NICE!"
};

/* =========================================================================
 * Global State (compact AVR SRAM footprint -> >1.7 KiB stack headroom)
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[WB_RX_CAP];
static uint8_t      g_snap_buf[256];
static uint8_t      g_row_buf[WB_FB_STRIDE];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_init_err = 0u;
static uint8_t      g_dirty_strips[6];
static uint8_t      g_scan_strip = 0u;
static uint16_t     g_frame = 0u;

/* Pointer & input state */
static int16_t      g_cur_x = 80;
static int16_t      g_cur_y = 104;
static int16_t      g_prev_cur_x = -1;
static int16_t      g_prev_cur_y = -1;
static uint16_t     g_joy_prev = 0u;
static uint8_t      g_btn_prev = 0u;   /* bit0=primary, bit1=secondary */
static uint8_t      g_joy_hold = 0u;
static uint8_t      g_mouse_seen = 0u;

/* Drawing tool state */
static uint8_t      g_tool = TOOL_PEN;
static uint8_t      g_color = C_BLACK;
static uint8_t      g_brush = 1u;      /* 0=1px, 1=3px, 2=5px */
static uint8_t      g_filled = 0u;     /* 0=outline, 1=filled (for RECT/CIRCLE) */
static uint8_t      g_stamp_idx = 0u;
static uint8_t      g_dragging = 0u;
static uint8_t      g_drag_x0 = 0u;
static uint8_t      g_drag_y0 = 0u;
static uint8_t      g_pen_last_x = 0u;
static uint8_t      g_pen_last_y = 0u;
static uint8_t      g_has_local_undo = 0u;
static uint8_t      g_ui_dirty = 1u;
static uint8_t      g_hud_dirty = 1u;

/* Modal network/room/voice menu state */
static uint8_t      g_menu_open = 0u;
static uint8_t      g_menu_sel = 0u;
static uint8_t      g_menu_dirty = 0u;
static uint8_t      g_use_local_srv =
#ifdef WB_DEFAULT_LOCAL
    1u;
#else
    0u;
#endif

/* Network & Room state (UMX1) */
static uint8_t      g_net_state = NET_OFFLINE;
static uint16_t     g_my_uid = 0u;
static uint8_t      g_room_id = 0u;
static uint8_t      g_room_users = 1u;
static uint8_t      g_max_users = 64u;
static char         g_room_name[11] = "SOLO";
static uint8_t      g_cur_tx_div = 0u;
static uint8_t      g_net_err_msg = 0u; /* 0=none, 1=connect fail, 2=join fail */

typedef struct {
    uint8_t id;
    uint8_t users;
    char    name[11];
} wb_room_entry_t;
static wb_room_entry_t g_rooms[WB_MAX_ROOMS];
static uint8_t      g_room_cnt = 0u;
static uint8_t      g_room_pick = 0u;

/* Remote collaborator cursors */
typedef struct {
    uint16_t uid;
    uint8_t  x, y;
    uint8_t  prev_x, prev_y;
    uint8_t  color;
    uint8_t  flags;
    uint8_t  ttl;
} wb_rem_cursor_t;
static wb_rem_cursor_t g_rem[WB_MAX_REM_CUR];

/* Voice Chat & Audio state */
static uint8_t      g_mic_present = 0u;
static uint8_t      g_voice_mode = VMODE_PTT;
static uint8_t      g_voice_seq = 0u;
static uint8_t      g_voice_tx_active = 0u;
static uint8_t      g_voice_rx_vu = 0u;
static uint8_t      g_voice_talkers = 0u;
static uint8_t      g_voice_rx_hold = 0u;
static uint8_t      g_test_tone_frames = 0u;
static uint8_t      g_sfx_beep_frames = 0u;
static uint8_t      g_sfx_phase = 0u;
static uint8_t      g_sfx_step = 10u;

/* 3,933 Hz unsigned 8-bit PCM playback ring (256 B = ~65 ms jitter buffer) */
static volatile uint8_t g_vring[256];
static volatile uint8_t g_vring_wr = 0u;
static volatile uint8_t g_vring_rd = 0u;
static uint8_t          g_vring_prev = 0x80u;
static uzemic_adpcm_state_t g_loop_dec;

/* =========================================================================
 * 15,734 Hz Double-Buffered Audio Callback (4x Linear Interpolation + SFX)
 * ========================================================================= */
void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples) {
    uint8_t rd = g_vring_rd;
    uint8_t wr = g_vring_wr;
    uint8_t prev = g_vring_prev;
    uint8_t avail = (uint8_t)(wr - rd);

    if (avail >= 4u) {
        /* 66 voice samples @ 3,933 Hz -> 262 samples @ 15,734 Hz (4x linear interp) */
        uint16_t i = 0u;
        while (i < samples) {
            uint8_t cur;
            if (rd != wr) {
                cur = g_vring[rd++];
            } else {
                /* Gentle decay to center 0x80 on underrun */
                cur = (prev > 0x80u) ? (uint8_t)(prev - 1u)
                    : (prev < 0x80u) ? (uint8_t)(prev + 1u) : 0x80u;
            }
            int16_t d = (int16_t)cur - (int16_t)prev;
            if (i < samples) dst[i++] = (uint8_t)(prev + (d >> 2));
            if (i < samples) dst[i++] = (uint8_t)(prev + (d >> 1));
            if (i < samples) dst[i++] = (uint8_t)(prev + ((d * 3) >> 2));
            if (i < samples) dst[i++] = cur;
            prev = cur;
        }
        g_vring_rd = rd;
        g_vring_prev = prev;
        return;
    }

    /* Idle or subtle UI click/chime */
    if (g_sfx_beep_frames > 0u) {
        g_sfx_beep_frames--;
        uint8_t ph = g_sfx_phase;
        uint8_t st = g_sfx_step;
        for (uint16_t i = 0u; i < samples; i++) {
            ph = (uint8_t)(ph + st);
            dst[i] = (ph & 0x80u) ? 0x9Au : 0x66u;
        }
        g_sfx_phase = ph;
    } else {
        for (uint16_t i = 0u; i < samples; i++) dst[i] = 0x80u;
    }
    g_vring_prev = 0x80u;
}

static void wb_sfx(uint8_t step, uint8_t frames) {
    if (g_voice_rx_hold) return; /* Don't interrupt incoming voice */
    g_sfx_step = step;
    g_sfx_beep_frames = frames;
}

static void wb_voice_push_adpcm(const uint8_t *adpcm, uint8_t bytes, uzemic_adpcm_state_t *st) {
    uint8_t wr = g_vring_wr;
    uint8_t rd = g_vring_rd;
    for (uint8_t i = 0u; i < bytes; i++) {
        uint8_t b = adpcm[i];
        int16_t s0 = uzemic_adpcm_decode_nibble(st, (uint8_t)(b & 0x0Fu));
        int16_t s1 = uzemic_adpcm_decode_nibble(st, (uint8_t)(b >> 4));
        uint8_t u0 = (uint8_t)((uint16_t)(s0 >> 8) + 0x80u);
        uint8_t u1 = (uint8_t)((uint16_t)(s1 >> 8) + 0x80u);
        if ((uint8_t)(wr + 1u) != rd) g_vring[wr++] = u0;
        if ((uint8_t)(wr + 1u) != rd) g_vring[wr++] = u1;
    }
    g_vring_wr = wr;
}

/* =========================================================================
 * UART @ 9600 / 115200 / 1,789,772 bps + VBlank Guard (matches UColeco/UINTV)
 * ========================================================================= */
static void cp_uart_9600(void) {
    UCSR0A = 0u; UBRR0H = 0u; UBRR0L = 185u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void cp_uart_115200(void) {
    UCSR0A = _BV(U2X0); UBRR0H = 0u; UBRR0L = 30u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void cp_uart_895k(void) {
    UCSR0A = 0u; UBRR0H = 0u; UBRR0L = 1u; /* 894,886 bps: ~0% err on ESP8266 */
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void cp_uart_1789k(void) {
    UCSR0A = _BV(U2X0); UBRR0H = 0u; UBRR0L = 1u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static void cp_put(void *u, uint8_t b) {
    (void)u;
    while (!(UCSR0A & _BV(UDRE0))) {}
    UCSR0A |= _BV(TXC0);
    UDR0 = b;
}

static void cp_tx_drain(void) {
    while (!(UCSR0A & _BV(TXC0))) {}
}

static void cp_puts_P(const char *s) {
    uint8_t c;
    while ((c = pgm_read_byte(s++)) != 0u) cp_put(0, c);
}

static uint8_t cp_getc_timeout(uint8_t *out, uint32_t spins) {
    while (spins--) {
        if (UCSR0A & _BV(RXC0)) {
            *out = UDR0;
            return 1u;
        }
    }
    return 0u;
}

static uint8_t cp_wait_substr_P(const char *needle, uint32_t max_spins) {
    uint8_t nlen = (uint8_t)strlen_P(needle);
    uint8_t match = 0u, b;
    while (max_spins) {
        if (!cp_getc_timeout(&b, 4096ul)) {
            max_spins = (max_spins > 4096ul) ? (max_spins - 4096ul) : 0ul;
            continue;
        }
        if (b == pgm_read_byte(needle + match)) {
            if (++match == nlen) return 1u;
        } else {
            match = (b == pgm_read_byte(needle)) ? 1u : 0u;
        }
    }
    return 0u;
}

static uint8_t cp_next_seq(void) {
    uint8_t s = g_seq++;
    if (!g_seq) g_seq = 1u;
    return s;
}

static uint8_t cp_uart_safe_now(void) {
    if (uos_spi_video_request || uos_spi_video_active) return 0u;
    if (sync_phase != 3u) return 1u;
    if (sync_pulse <= 16u) return 1u;
    return (uint8_t)(sync_pulse >= 231u);
}

static void cp_wait_uart_safe(void) {
    if (!g_cp_ready) return;
    while (!cp_uart_safe_now()) {}
}

static uint8_t cp_wait_rsp(uint8_t expect_op, uint8_t expect_seq) {
    uint8_t b;
    uint32_t idle = 0ul;
    uint32_t max_idle = g_cp_ready ? 100000ul : 500000ul;
    ucp_avr_rx_reset(&g_rx);
    while (idle < max_idle) {
        if (!cp_getc_timeout(&b, 1024ul)) {
            idle += 1024ul;
            continue;
        }
        idle = 0ul;
        if (ucp_avr_rx_feed(&g_rx, b)) {
            return (g_rx.hdr.opcode == expect_op && g_rx.hdr.seq == expect_seq) ? 1u : 0u;
        }
    }
    return 0u;
}

static uint8_t cp_send_cmd(uint8_t op, const void *pl, uint16_t len, uint8_t expect_rsp) {
    cp_wait_uart_safe();
    uint8_t seq = cp_next_seq();
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    ucp_avr_tx_frame(op, seq, COPROC_FLAG_NO_CRC, pl, len, cp_put, 0);
    if (!expect_rsp) return 1u;
    return cp_wait_rsp(expect_rsp, seq);
}

static uint8_t cp_arena_load_bytes(uint8_t slot_id, uint8_t buf_type, uint16_t total_bytes,
                                   uint16_t byte_offset, uint16_t chunk_len,
                                   const uint8_t *src, uint8_t is_pgm) {
    cp_wait_uart_safe();
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + chunk_len);
    coproc_cmd_arena_load_t cmd = {
        .slot_id = slot_id, .buf_type = buf_type,
        .byte_offset = byte_offset, .total_bytes = total_bytes
    };
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_ARENA_LOAD, seq, COPROC_FLAG_NO_CRC,
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0u; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    for (uint16_t i = 0u; i < chunk_len; i++) {
        uint8_t v = src ? (is_pgm ? pgm_read_byte(src + i) : src[i]) : 0u;
        cp_put(0, v);
    }
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

/* =========================================================================
 * UMX1 Bridge over Coprocessor (COPROC_CMD_UMX_IO)
 * ========================================================================= */
static uint8_t wb_umx_io(uint8_t op, uint8_t stream_id, uint8_t arg0,
                         const void *tx_data, uint16_t tx_len,
                         coproc_rsp_umx_io_t *rsp_out,
                         const uint8_t **rx_data, uint16_t *rx_len) {
    if (!g_cp_ready) return 0u;
    cp_wait_uart_safe();
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_umx_io_t) + tx_len);
    coproc_cmd_umx_io_t cmd = { op, stream_id, arg0, 0u };
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_UMX_IO, seq, COPROC_FLAG_NO_CRC,
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0u; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    const uint8_t *dp = (const uint8_t *)tx_data;
    for (uint16_t i = 0u; i < tx_len; i++) cp_put(0, dp[i]);
    if (!cp_wait_rsp(COPROC_RSP_UMX_IO, seq)) return 0u;
    if (g_rx.hdr.length < sizeof(coproc_rsp_umx_io_t)) return 0u;
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    if (rsp_out) memcpy(rsp_out, pl, sizeof(coproc_rsp_umx_io_t));
    if (rx_data) *rx_data = pl + sizeof(coproc_rsp_umx_io_t);
    if (rx_len)  *rx_len  = (uint16_t)(g_rx.hdr.length - sizeof(coproc_rsp_umx_io_t));
    return 1u;
}

static uint8_t wb_umx_send(uint8_t sid, uint8_t flags, const void *data, uint16_t len) {
    coproc_rsp_umx_io_t rsp;
    return wb_umx_io(COPROC_UMX_OP_SEND, sid, flags, data, len, &rsp, 0, 0);
}

static uint8_t wb_umx_poll(coproc_rsp_umx_io_t *rsp, const uint8_t **data, uint16_t *len) {
    if (!wb_umx_io(COPROC_UMX_OP_POLL, 0u, 0u, 0, 0u, rsp, data, len)) return 0u;
    return (uint8_t)(rsp->status == 0u);
}

/* =========================================================================
 * SPI RAM Direct 4bpp Drawing Helpers (for Top Toolbar, Bottom HUD, Cursors)
 * ========================================================================= */
static void spi_put_px(uint8_t bank, uint16_t base_off, uint8_t x, uint8_t y, uint8_t c) {
    if (x >= WB_FB_W) return;
    uint16_t addr = (uint16_t)(base_off + (uint16_t)y * WB_FB_STRIDE + (x >> 1));
    uint8_t b = 0u;
    UosSpiRead(bank, addr, &b, 1u);
    if (x & 1u) b = (uint8_t)((b & 0xF0u) | (c & 0x0Fu));
    else        b = (uint8_t)((b & 0x0Fu) | (uint8_t)((c & 0x0Fu) << 4));
    UosSpiWrite(bank, addr, &b, 1u);
}

static void spi_fill_rect_disp(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c) {
    if (!w || !h || x >= WB_FB_W || y >= WB_FB_H) return;
    if ((uint16_t)x + w > WB_FB_W) w = (uint8_t)(WB_FB_W - x);
    if ((uint16_t)y + h > WB_FB_H) h = (uint8_t)(WB_FB_H - y);
    uint8_t fill = (uint8_t)(((c & 0x0Fu) << 4) | (c & 0x0Fu));
    for (uint8_t py = y; py < (uint8_t)(y + h); py++) {
        uint8_t x0 = x, x1 = (uint8_t)(x + w);
        if (x0 & 1u) {
            spi_put_px(SPI_BANK_DISP, 0u, x0, py, c);
            x0++;
        }
        if ((x1 & 1u) && x1 > x0) {
            x1--;
            spi_put_px(SPI_BANK_DISP, 0u, x1, py, c);
        }
        if (x1 > x0) {
            uint8_t nb = (uint8_t)((x1 - x0) >> 1);
            memset(g_row_buf, fill, nb);
            UosSpiWrite(SPI_BANK_DISP, (uint16_t)((uint16_t)py * WB_FB_STRIDE + (x0 >> 1)), g_row_buf, nb);
        }
    }
}

static void spi_draw_char_disp(uint8_t x, uint8_t y, char ch, uint8_t fg, uint8_t bg, uint8_t opaque) {
    if (ch < 32 || ch > 126) ch = '?';
    uint8_t idx = (uint8_t)(ch - 32);
    for (uint8_t col = 0u; col < 5u; col++) {
        uint8_t bits = pgm_read_byte(&wb_font5x7[idx][col]);
        for (uint8_t row = 0u; row < 7u; row++) {
            uint8_t px = (uint8_t)(x + col);
            uint8_t py = (uint8_t)(y + row);
            if (px >= WB_FB_W || py >= WB_FB_H) continue;
            if (bits & (uint8_t)(1u << row)) spi_put_px(SPI_BANK_DISP, 0u, px, py, fg);
            else if (opaque)                 spi_put_px(SPI_BANK_DISP, 0u, px, py, bg);
        }
    }
}

static void spi_draw_str_disp(uint8_t x, uint8_t y, const char *s, uint8_t fg, uint8_t bg, uint8_t opaque) {
    while (*s && x + 5u <= WB_FB_W) {
        spi_draw_char_disp(x, y, *s++, fg, bg, opaque);
        x = (uint8_t)(x + 6u);
    }
}

static void spi_draw_str_P_disp(uint8_t x, uint8_t y, const char *s, uint8_t fg, uint8_t bg, uint8_t opaque) {
    char c;
    while ((c = (char)pgm_read_byte(s++)) != 0 && x + 5u <= WB_FB_W) {
        spi_draw_char_disp(x, y, c, fg, bg, opaque);
        x = (uint8_t)(x + 6u);
    }
}

static void spi_draw_u8_2d(uint8_t x, uint8_t y, uint8_t v, uint8_t fg, uint8_t bg) {
    char buf[3];
    if (v > 99u) v = 99u;
    buf[0] = (char)('0' + (v / 10u));
    buf[1] = (char)('0' + (v % 10u));
    buf[2] = '\0';
    spi_draw_str_disp(x, y, buf, fg, bg, 1u);
}

static void spi_draw_box_outline_disp(uint8_t x, uint8_t y, uint8_t w, uint8_t h, uint8_t c) {
    if (w < 2u || h < 2u) return;
    spi_fill_rect_disp(x, y, w, 1u, c);
    spi_fill_rect_disp(x, (uint8_t)(y + h - 1u), w, 1u, c);
    spi_fill_rect_disp(x, y, 1u, h, c);
    spi_fill_rect_disp((uint8_t)(x + w - 1u), y, 1u, h, c);
}

/* Restore a small rectangular patch on Bank 0 from clean Bank 1 canvas shadow */
static void wb_restore_canvas_patch(int16_t sx, int16_t sy, int16_t w, int16_t h) {
    int16_t x0 = sx < 0 ? 0 : sx;
    int16_t y0 = sy < WB_CANVAS_Y ? WB_CANVAS_Y : sy;
    int16_t x1 = (sx + w) > WB_FB_W ? WB_FB_W : (sx + w);
    int16_t y1 = (sy + h) > (WB_CANVAS_Y + WB_CANVAS_H) ? (WB_CANVAS_Y + WB_CANVAS_H) : (sy + h);
    if (x0 >= x1 || y0 >= y1) return;
    uint8_t bx0 = (uint8_t)(x0 >> 1);
    uint8_t bx1 = (uint8_t)((x1 + 1) >> 1);
    uint8_t nb = (uint8_t)(bx1 - bx0);
    for (int16_t y = y0; y < y1; y++) {
        uint16_t coff = (uint16_t)((uint16_t)(y - WB_CANVAS_Y) * WB_FB_STRIDE + bx0);
        uint16_t doff = (uint16_t)((uint16_t)y * WB_FB_STRIDE + bx0);
        UosSpiRead(SPI_BANK_SHADOW, (uint16_t)(SPI_SHADOW_OFF + coff), g_row_buf, nb);
        UosSpiWrite(SPI_BANK_DISP, doff, g_row_buf, nb);
    }
}

static void wb_restore_full_canvas_from_shadow(void) {
    for (uint8_t y = 0u; y < WB_CANVAS_H; y++) {
        uint16_t coff = (uint16_t)((uint16_t)y * WB_FB_STRIDE);
        uint16_t doff = (uint16_t)((uint16_t)(y + WB_CANVAS_Y) * WB_FB_STRIDE);
        UosSpiRead(SPI_BANK_SHADOW, (uint16_t)(SPI_SHADOW_OFF + coff), g_row_buf, WB_FB_STRIDE);
        UosSpiWrite(SPI_BANK_DISP, doff, g_row_buf, WB_FB_STRIDE);
    }
}

/* =========================================================================
 * Coprocessor GPU Drawing & DIRTY_RLE -> SPI RAM Streaming
 * ========================================================================= */
static void wb_mark_dirty_rows(uint8_t y0, uint8_t y1) {
    if (y0 >= WB_CANVAS_H) y0 = WB_CANVAS_H - 1u;
    if (y1 >= WB_CANVAS_H) y1 = WB_CANVAS_H - 1u;
    if (y0 > y1) { uint8_t t = y0; y0 = y1; y1 = t; }
    uint8_t s0 = (uint8_t)(y0 >> 2);
    uint8_t s1 = (uint8_t)(y1 >> 2);
    for (uint8_t s = s0; s <= s1 && s < WB_NUM_STRIPS; s++) {
        g_dirty_strips[s >> 3] |= (uint8_t)(1u << (s & 7u));
    }
}

static void wb_mark_all_dirty(void) {
    memset(g_dirty_strips, 0xFFu, sizeof(g_dirty_strips));
}

/* Save clean Bank 1 shadow -> Bank 1 offline Undo snapshot */
static void wb_save_local_undo(void) {
    for (uint8_t y = 0u; y < WB_CANVAS_H; y++) {
        uint16_t off = (uint16_t)((uint16_t)y * WB_FB_STRIDE);
        UosSpiRead(SPI_BANK_SHADOW, (uint16_t)(SPI_SHADOW_OFF + off), g_row_buf, WB_FB_STRIDE);
        UosSpiWrite(SPI_BANK_SHADOW, (uint16_t)(SPI_UNDO_OFF + off), g_row_buf, WB_FB_STRIDE);
    }
    g_has_local_undo = 1u;
}

/* Push one packed 4bpp row (80 B) into ESP8266 Coprocessor FB via SLOT_ROW + SPRITE */
static void wb_push_row_to_coproc(uint8_t y, const uint8_t *packed4) {
    uint8_t unpacked[WB_FB_W];
    for (uint8_t i = 0u; i < WB_FB_STRIDE; i++) {
        uint8_t b = packed4[i];
        unpacked[i * 2u]      = (uint8_t)(b >> 4);
        unpacked[i * 2u + 1u] = (uint8_t)(b & 0x0Fu);
    }
    (void)cp_arena_load_bytes(SLOT_ROW, COPROC_BUF_SPRITE_SHEET, WB_FB_W, 0u, WB_FB_W, unpacked, 0u);
    coproc_fb_op_sprite_t sp;
    sp.op = COPROC_FB_OP_SPRITE;
    sp.sheet_slot = SLOT_ROW;
    sp.flags = 0u; /* color 0 (white) is opaque */
    sp.reserved = 0u;
    sp.dst_x = 0;
    sp.dst_y = (int16_t)y;
    sp.src_w = WB_FB_W;
    sp.src_h = 1u;
    sp.src_offset = 0u;
    sp.sheet_stride = WB_FB_W;
    (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &sp, sizeof(sp), COPROC_RSP_ACK);
}

static void wb_apply_local_undo(void) {
    if (!g_has_local_undo) return;
    uint8_t tmp[WB_FB_STRIDE];
    for (uint8_t y = 0u; y < WB_CANVAS_H; y++) {
        uint16_t off = (uint16_t)((uint16_t)y * WB_FB_STRIDE);
        UosSpiRead(SPI_BANK_SHADOW, (uint16_t)(SPI_SHADOW_OFF + off), g_row_buf, WB_FB_STRIDE);
        UosSpiRead(SPI_BANK_SHADOW, (uint16_t)(SPI_UNDO_OFF + off), tmp, WB_FB_STRIDE);
        if (memcmp(g_row_buf, tmp, WB_FB_STRIDE) != 0) {
            UosSpiWrite(SPI_BANK_SHADOW, (uint16_t)(SPI_SHADOW_OFF + off), tmp, WB_FB_STRIDE);
            UosSpiWrite(SPI_BANK_SHADOW, (uint16_t)(SPI_UNDO_OFF + off), g_row_buf, WB_FB_STRIDE);
            if (!g_menu_open) {
                UosSpiWrite(SPI_BANK_DISP, (uint16_t)((uint16_t)(y + WB_CANVAS_Y) * WB_FB_STRIDE), tmp, WB_FB_STRIDE);
            }
            wb_push_row_to_coproc(y, tmp);
        }
    }
    wb_sfx(14u, 2u);
}

/* Execute a Whiteboard Drawing Op directly on the ESP8266 Coprocessor 4bpp FB */
static void wb_exec_coproc_op(uint8_t op, uint8_t color, uint8_t arg,
                              uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1,
                              const uint8_t *text, uint8_t text_len) {
    if (!g_cp_ready) return;
    color &= 0x0Fu;

    if (op == WB_OP_PEN || op == WB_OP_LINE) {
        uint8_t r = arg > 2u ? 2u : arg;
        uint8_t dlist[64];
        uint16_t pos = 0u;
        coproc_fb_op_line_t ln = { COPROC_FB_OP_LINE, color, (int16_t)x0, (int16_t)y0, (int16_t)x1, (int16_t)y1 };
        memcpy(dlist + pos, &ln, sizeof(ln)); pos += sizeof(ln);
        if (r >= 1u) {
            /* Thick brush: parallel offset lines + rounded endcap discs */
            static const int8_t offs[4][2] PROGMEM = { {1,0}, {-1,0}, {0,1}, {0,-1} };
            for (uint8_t k = 0u; k < 4u && pos + sizeof(ln) <= sizeof(dlist); k++) {
                int8_t ox = (int8_t)pgm_read_byte(&offs[k][0]);
                int8_t oy = (int8_t)pgm_read_byte(&offs[k][1]);
                coproc_fb_op_line_t l2 = {
                    COPROC_FB_OP_LINE, color,
                    (int16_t)(x0 + ox), (int16_t)(y0 + oy),
                    (int16_t)(x1 + ox), (int16_t)(y1 + oy)
                };
                memcpy(dlist + pos, &l2, sizeof(l2)); pos += sizeof(l2);
            }
            if (r >= 2u && pos + sizeof(coproc_fb_op_circle_t) <= sizeof(dlist)) {
                coproc_fb_op_circle_t c1 = { COPROC_FB_OP_CIRCLE, color, 0u, 2u, (int16_t)x1, (int16_t)y1 };
                memcpy(dlist + pos, &c1, sizeof(c1)); pos += sizeof(c1);
            }
        }
        (void)cp_send_cmd(COPROC_CMD_FB_DRAW, dlist, pos, COPROC_RSP_ACK);
        uint8_t ymin = y0 < y1 ? y0 : y1;
        uint8_t ymax = y0 > y1 ? y0 : y1;
        wb_mark_dirty_rows(ymin > 3u ? (uint8_t)(ymin - 3u) : 0u,
                           (uint8_t)(ymax + 3u));
        return;
    }

    if (op == WB_OP_RECT) {
        if (x0 > x1) { uint8_t t = x0; x0 = x1; x1 = t; }
        if (y0 > y1) { uint8_t t = y0; y0 = y1; y1 = t; }
        uint16_t w = (uint16_t)(x1 - x0 + 1u);
        uint16_t h = (uint16_t)(y1 - y0 + 1u);
        if (arg != 0u) {
            coproc_fb_op_rect_t rc = { COPROC_FB_OP_RECT, color, (int16_t)x0, (int16_t)y0, w, h };
            (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &rc, sizeof(rc), COPROC_RSP_ACK);
        } else {
            coproc_fb_op_rect_t r4[4] = {
                { COPROC_FB_OP_RECT, color, (int16_t)x0, (int16_t)y0, w, 1u },
                { COPROC_FB_OP_RECT, color, (int16_t)x0, (int16_t)y1, w, 1u },
                { COPROC_FB_OP_RECT, color, (int16_t)x0, (int16_t)y0, 1u, h },
                { COPROC_FB_OP_RECT, color, (int16_t)x1, (int16_t)y0, 1u, h }
            };
            (void)cp_send_cmd(COPROC_CMD_FB_DRAW, r4, sizeof(r4), COPROC_RSP_ACK);
        }
        wb_mark_dirty_rows(y0, y1);
        return;
    }

    if (op == WB_OP_CIRCLE) {
        uint8_t r = x1;
        coproc_fb_op_circle_t ci = {
            COPROC_FB_OP_CIRCLE, color, (uint8_t)(arg ? 0u : 1u), r, (int16_t)x0, (int16_t)y0
        };
        (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &ci, sizeof(ci), COPROC_RSP_ACK);
        uint8_t ymin = (y0 > r) ? (uint8_t)(y0 - r) : 0u;
        uint8_t ymax = ((uint16_t)y0 + r >= WB_CANVAS_H) ? (WB_CANVAS_H - 1u) : (uint8_t)(y0 + r);
        wb_mark_dirty_rows(ymin, ymax);
        return;
    }

    if (op == WB_OP_FILL) {
        coproc_fb_op_flood_fill_t fl = {
            COPROC_FB_OP_FLOOD_FILL, color, 0u, 0u, (int16_t)x0, (int16_t)y0
        };
        (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &fl, sizeof(fl), COPROC_RSP_ACK);
        wb_mark_all_dirty();
        return;
    }

    if (op == WB_OP_TEXT && text && text_len > 0u) {
        if (text_len > 24u) text_len = 24u;
        uint8_t pkt[sizeof(coproc_fb_op_glyph_run_t) + 24u];
        coproc_fb_op_glyph_run_t gr = {
            COPROC_FB_OP_GLYPH_RUN, SLOT_FONT, color, C_WHITE,
            5u, 7u, 6u, 32u, 5u, COPROC_GLYPH_FLAG_COLMAJ,
            (int16_t)x0, (int16_t)y0, text_len
        };
        memcpy(pkt, &gr, sizeof(gr));
        memcpy(pkt + sizeof(gr), text, text_len);
        (void)cp_send_cmd(COPROC_CMD_FB_DRAW, pkt, (uint16_t)(sizeof(gr) + text_len), COPROC_RSP_ACK);
        wb_mark_dirty_rows(y0, (uint8_t)(y0 + 7u));
        return;
    }

    if (op == WB_OP_CLEAR) {
        coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, color };
        (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &cl, sizeof(cl), COPROC_RSP_ACK);
        wb_mark_all_dirty();
        return;
    }
}

/* Stream dirty 4bpp rows via DIRTY_RLE from Coprocessor -> Bank 1 shadow + Bank 0 disp */
static void wb_stream_dirty_budget(void) {
    if (!g_cp_ready) return;
    for (uint8_t sent = 0u; sent < 10u; sent++) {
        if (!cp_uart_safe_now()) break;

        uint8_t found = 0xFFu;
        for (uint8_t k = 0u; k < WB_NUM_STRIPS; k++) {
            uint8_t s = (uint8_t)(g_scan_strip + k);
            if (s >= WB_NUM_STRIPS) s = (uint8_t)(s - WB_NUM_STRIPS);
            if (g_dirty_strips[s >> 3] & (uint8_t)(1u << (s & 7u))) {
                found = s;
                break;
            }
        }
        if (found == 0xFFu) break;

        uint16_t y0 = (uint16_t)found * 4u;
        coproc_cmd_fb_read_lines_t req = { y0, 4u, COPROC_FB_PACK_DIRTY_RLE, 0u };
        if (!cp_send_cmd(COPROC_CMD_FB_READ_LINES, &req, sizeof(req), COPROC_RSP_FB_LINES)) break;

        g_dirty_strips[found >> 3] &= (uint8_t)~(1u << (found & 7u));
        g_scan_strip = (uint8_t)(found + 1u);
        if (g_scan_strip >= WB_NUM_STRIPS) g_scan_strip = 0u;

        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        uint16_t plen = g_rx.hdr.length;
        if (plen < sizeof(coproc_rsp_fb_lines_t) + 1u) continue;
        coproc_rsp_fb_lines_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        uint16_t lc = rsp.line_count > 4u ? 4u : rsp.line_count;
        uint16_t mbytes = (uint16_t)((lc + 7u) >> 3);
        uint16_t pos = (uint16_t)(sizeof(coproc_rsp_fb_lines_t) + mbytes);
        if (pos > plen) continue;
        const uint8_t *dmask = pl + sizeof(coproc_rsp_fb_lines_t);

        for (uint16_t i = 0u; i < lc; i++) {
            if (!(dmask[i >> 3] & (uint8_t)(1u << (i & 7u)))) continue;
            uint8_t out_x = 0u;
            while (pos < plen) {
                uint8_t ctrl = pl[pos++];
                if (ctrl == COPROC_RLE_EOL) break;
                if (ctrl & 0x80u) {
                    uint8_t run = (uint8_t)(ctrl & 0x7Fu);
                    if (pos >= plen) break;
                    uint8_t v = pl[pos++];
                    while (run-- && out_x < WB_FB_STRIDE) g_row_buf[out_x++] = v;
                } else {
                    uint8_t lit = ctrl;
                    while (lit-- && pos < plen) {
                        uint8_t v = pl[pos++];
                        if (out_x < WB_FB_STRIDE) g_row_buf[out_x++] = v;
                    }
                }
            }
            uint16_t cy = (uint16_t)(y0 + i);
            if (cy < WB_CANVAS_H) {
                uint16_t coff = (uint16_t)(cy * WB_FB_STRIDE);
                UosSpiWrite(SPI_BANK_SHADOW, (uint16_t)(SPI_SHADOW_OFF + coff), g_row_buf, WB_FB_STRIDE);
                if (!g_menu_open) {
                    uint16_t doff = (uint16_t)((cy + WB_CANVAS_Y) * WB_FB_STRIDE);
                    UosSpiWrite(SPI_BANK_DISP, doff, g_row_buf, WB_FB_STRIDE);
                }
            }
        }
    }
}

/* =========================================================================
 * Port 1 SNES Mouse / Joypad + Port 2 UzeMic Hardware Drivers
 * ========================================================================= */
#define WB_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")

static int8_t wb_decode_mouse_axis(uint8_t raw) {
    int8_t mag = (int8_t)(raw & 0x7Fu);
    return (raw & 0x80u) ? (int8_t)(-mag) : mag;
}

static uint8_t wb_snes_byte_p1(void) {
    uint8_t v = 0u;
    for (uint8_t i = 0u; i < 8u; i++) {
        v <<= 1;
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        if ((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0u) v |= 1u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for (uint8_t j = 0u; j < 10u; j++) WB_WAIT_200NS();
    }
    return v;
}

static void wb_poll_input(uint16_t *pad_out, uint16_t *pad_edge_out,
                          uint8_t *btn_out, uint8_t *btn_edge_out) {
    uint16_t p0 = 0u;
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for (uint8_t i = 0u; i < 9u; i++) WB_WAIT_200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);

    for (uint8_t i = 0u; i < 16u; i++) {
        p0 >>= 1;
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        if ((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN)) == 0u) p0 |= 0x8000u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        for (uint8_t j = 0u; j < 10u; j++) WB_WAIT_200NS();
    }

    uint8_t btn = 0u;
    uint16_t pad = 0u;
    int16_t dx = 0, dy = 0;

    if ((p0 & 0xF0FEu) == 0x8000u) {
        /* SNES Mouse detected on Port 1 */
        g_mouse_seen = 1u;
        uint8_t dy_raw = wb_snes_byte_p1();
        uint8_t dx_raw = wb_snes_byte_p1();
        dx = wb_decode_mouse_axis(dx_raw);
        dy = wb_decode_mouse_axis(dy_raw);
        if (p0 & BTN_MOUSE_LEFT)  btn |= 1u;
        if (p0 & BTN_MOUSE_RIGHT) btn |= 2u;
    } else {
        pad = p0;
        uint16_t dirs = (uint16_t)(pad & (BTN_LEFT | BTN_RIGHT | BTN_UP | BTN_DOWN));
        if (dirs) { if (g_joy_hold < 255u) g_joy_hold++; }
        else g_joy_hold = 0u;
        int16_t step = (g_joy_hold < 10u) ? 1 : ((g_joy_hold < 24u) ? 2 : 3);
        if (pad & BTN_LEFT)  dx -= step;
        if (pad & BTN_RIGHT) dx += step;
        if (pad & BTN_UP)    dy -= step;
        if (pad & BTN_DOWN)  dy += step;
        if (pad & BTN_A) btn |= 1u;
        if (pad & BTN_B) btn |= 2u;
    }

    if (!g_menu_open) {
        g_cur_x += dx;
        g_cur_y += dy;
        if (g_cur_x < 0) g_cur_x = 0;
        if (g_cur_x >= WB_FB_W) g_cur_x = WB_FB_W - 1;
        if (g_cur_y < 0) g_cur_y = 0;
        if (g_cur_y >= WB_FB_H) g_cur_y = WB_FB_H - 1;
    }

    *pad_out = pad;
    *pad_edge_out = (uint16_t)(pad & ~g_joy_prev);
    g_joy_prev = pad;
    *btn_out = btn;
    *btn_edge_out = (uint8_t)(btn & ~g_btn_prev);
    g_btn_prev = btn;
}

/* Port 2 UzeBus bit-bang for UzeMic (0xA0..0xAF — collision-free with Port 1) */
static void ubus_start(void) {
    uint8_t base = (uint8_t)(PORTA & (uint8_t)~(WB_PIN_LATCH | WB_PIN_CLK));
    PORTA = (uint8_t)(base | WB_PIN_CLK);   _delay_us(2);
    PORTA = (uint8_t)(base | WB_PIN_LATCH); _delay_us(2);
    PORTA = (uint8_t)(base | WB_PIN_CLK);   _delay_us(2);
}

static uint8_t ubus_xfer_p2(uint8_t tx) {
    uint8_t base = (uint8_t)(PORTA & (uint8_t)~(WB_PIN_LATCH | WB_PIN_CLK));
    uint8_t rx = 0u;
    for (uint8_t bit = 0u; bit < 8u; bit++) {
        uint8_t latch = (tx & 0x80u) ? WB_PIN_LATCH : 0u;
        tx <<= 1;
        PORTA = (uint8_t)(base | WB_PIN_CLK | latch);
        PORTA = (uint8_t)(base | latch);
        rx <<= 1;
        if (PINA & WB_PIN_P2_DATA) rx |= 1u;
        PORTA = (uint8_t)(base | WB_PIN_CLK | latch);
    }
    return rx;
}

static void ubus_idle(void) {
    uint8_t base = (uint8_t)(PORTA & (uint8_t)~(WB_PIN_LATCH | WB_PIN_CLK));
    PORTA = (uint8_t)(base | WB_PIN_CLK);
}

static void wb_probe_mic(void) {
    ubus_start();
    (void)ubus_xfer_p2(UZEMIC_CMD_PROBE);
    uint8_t id = ubus_xfer_p2(0u);
    (void)ubus_xfer_p2(0u);
    ubus_idle();
    if (id == UZEMIC_DEVICE_ID) {
        g_mic_present = 1u;
        /* Configure 3,933 Hz 4-bit IMA-ADPCM (33 B/frame = 1.98 KB/s) */
        ubus_start();
        (void)ubus_xfer_p2(UZEMIC_CMD_CONFIG);
        (void)ubus_xfer_p2((uint8_t)(UZEMIC_CFG_RATE_3933 | UZEMIC_CFG_RESET_BUF));
        (void)ubus_xfer_p2(0u);
        ubus_idle();
        uzemic_adpcm_reset(&g_loop_dec);
        g_hud_dirty = 1u;
    }
}

/* =========================================================================
 * UI Chrome: Top Toolbar, Bottom 16-Color Palette + Voice VU, & Net Modal
 * ========================================================================= */
static const char k_tool_lbl[10][3] PROGMEM = {
    "PN", "LN", "BX", "CR", "FL", "ER", "TX", "UN", "VC", "NT"
};

static void wb_draw_top_bar(void) {
    spi_fill_rect_disp(0u, 0u, WB_FB_W, WB_TOP_H, C_NAVY);
    for (uint8_t i = 0u; i < 10u; i++) {
        uint8_t bx = (uint8_t)(i * 16u);
        uint8_t bg = C_DGRAY;
        uint8_t fg = C_WHITE;
        if (i < TOOL_COUNT && i == g_tool) {
            bg = C_YELLOW;
            fg = C_BLACK;
        } else if (i == 8u) {
            /* Voice button reflects live state */
            if (g_voice_tx_active)       { bg = C_RED;   fg = C_WHITE; }
            else if (g_voice_mode == VMODE_MUTE) { bg = C_DGRAY; fg = C_LGRAY; }
            else if (g_voice_mode == VMODE_OPEN) { bg = C_GREEN; fg = C_WHITE; }
            else if (g_voice_mode == VMODE_LOOP) { bg = C_PURPLE; fg = C_WHITE; }
            else                         { bg = C_BLUE;  fg = C_WHITE; }
        } else if (i == 9u) {
            bg = (g_net_state == NET_ONLINE) ? C_CYAN : C_DGRAY;
            fg = (g_net_state == NET_ONLINE) ? C_BLACK : C_WHITE;
        }
        spi_fill_rect_disp((uint8_t)(bx + 1u), 1u, 14u, 13u, bg);
        char lbl[3];
        lbl[0] = (char)pgm_read_byte(&k_tool_lbl[i][0]);
        lbl[1] = (char)pgm_read_byte(&k_tool_lbl[i][1]);
        lbl[2] = '\0';
        spi_draw_str_disp((uint8_t)(bx + 2u), 4u, lbl, fg, bg, 0u);
        /* Filled indicator dot for BX/CR or brush size dots on PN/ER */
        if ((i == TOOL_RECT || i == TOOL_CIRCLE) && g_filled) {
            spi_fill_rect_disp((uint8_t)(bx + 12u), 2u, 2u, 2u, (i == g_tool) ? C_RED : C_YELLOW);
        } else if (i == TOOL_PEN) {
            for (uint8_t b = 0u; b <= g_brush; b++) {
                spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)(bx + 2u + b * 2u), 12u, (i == g_tool) ? C_RED : C_CYAN);
            }
        }
    }
    spi_fill_rect_disp(0u, 15u, WB_FB_W, 1u, C_BLACK);
    g_ui_dirty = 0u;
}

static void wb_draw_bottom_bar(void) {
    spi_fill_rect_disp(0u, WB_BOT_Y, WB_FB_W, WB_BOT_H, C_NAVY);
    spi_fill_rect_disp(0u, WB_BOT_Y, WB_FB_W, 1u, C_BLACK);

    /* 16 Color swatches (x=0..127, 8px each) */
    for (uint8_t c = 0u; c < 16u; c++) {
        uint8_t sx = (uint8_t)(c * 8u);
        spi_fill_rect_disp((uint8_t)(sx + 1u), (uint8_t)(WB_BOT_Y + 2u), 6u, 12u, c);
        if (c == g_color) {
            uint8_t border = (c == C_YELLOW || c == C_WHITE) ? C_BLACK : C_YELLOW;
            spi_draw_box_outline_disp(sx, (uint8_t)(WB_BOT_Y + 1u), 8u, 14u, border);
        }
    }

    /* Right HUD (x=128..159): Users count + Voice VU bar */
    spi_fill_rect_disp(129u, (uint8_t)(WB_BOT_Y + 2u), 30u, 12u, C_BLACK);
    if (g_net_state == NET_ONLINE) {
        spi_draw_char_disp(130u, (uint8_t)(WB_BOT_Y + 2u), 'U', C_CYAN, C_BLACK, 1u);
        spi_draw_u8_2d(136u, (uint8_t)(WB_BOT_Y + 2u), g_room_users, C_WHITE, C_BLACK);
    } else {
        spi_draw_str_P_disp(130u, (uint8_t)(WB_BOT_Y + 2u), PSTR("SOL"), C_LGRAY, C_BLACK, 1u);
    }

    /* Mic / Talk indicator letter */
    uint8_t tc = g_voice_tx_active ? C_RED : (g_voice_rx_hold ? C_LIME : (g_mic_present ? C_SKY : C_DGRAY));
    char tch = g_voice_tx_active ? 'T' : (g_voice_rx_hold ? 'R' : (g_mic_present ? 'M' : '-'));
    spi_draw_char_disp(152u, (uint8_t)(WB_BOT_Y + 2u), tch, tc, C_BLACK, 1u);

    /* 7-segment Voice VU meter (y=202..204) */
    uint8_t vu = g_voice_rx_hold ? g_voice_rx_vu : (g_voice_tx_active ? 5u : 0u);
    for (uint8_t s = 0u; s < 7u; s++) {
        uint8_t vc = (s < vu) ? ((s < 4u) ? C_LIME : ((s < 6u) ? C_YELLOW : C_RED)) : C_DGRAY;
        spi_fill_rect_disp((uint8_t)(130u + s * 4u), (uint8_t)(WB_BOT_Y + 10u), 3u, 3u, vc);
    }
    g_hud_dirty = 0u;
}

static const char k_vmode_names[VMODE_COUNT][5] PROGMEM = { "PTT ", "OPEN", "LOOP", "MUTE" };

static void wb_draw_menu_modal(void) {
    const uint8_t mx = 14u, my = 26u, mw = 132u, mh = 152u;
    spi_fill_rect_disp(mx, my, mw, mh, C_NAVY);
    spi_draw_box_outline_disp(mx, my, mw, mh, C_CYAN);
    spi_fill_rect_disp((uint8_t)(mx + 2u), (uint8_t)(my + 2u), (uint8_t)(mw - 4u), 11u, C_BLUE);
    spi_draw_str_P_disp((uint8_t)(mx + 6u), (uint8_t)(my + 4u), PSTR("UZENET WHITEBOARD"), C_YELLOW, C_BLUE, 0u);

    /* Status line */
    if (g_net_state == NET_ONLINE) {
        spi_draw_str_P_disp((uint8_t)(mx + 6u), (uint8_t)(my + 16u), PSTR("RM:"), C_LGRAY, C_NAVY, 1u);
        spi_draw_str_disp((uint8_t)(mx + 24u), (uint8_t)(my + 16u), g_room_name, C_LIME, C_NAVY, 1u);
        spi_draw_char_disp((uint8_t)(mx + 96u), (uint8_t)(my + 16u), 'U', C_CYAN, C_NAVY, 1u);
        spi_draw_u8_2d((uint8_t)(mx + 102u), (uint8_t)(my + 16u), g_room_users, C_WHITE, C_NAVY);
    } else if (g_net_err_msg == 1u) {
        spi_draw_str_P_disp((uint8_t)(mx + 6u), (uint8_t)(my + 16u), PSTR("ERR: NO UDP/NET"), C_RED, C_NAVY, 1u);
    } else if (g_net_err_msg == 2u) {
        spi_draw_str_P_disp((uint8_t)(mx + 6u), (uint8_t)(my + 16u), PSTR("ERR: ROOM FULL!"), C_RED, C_NAVY, 1u);
    } else if (g_net_err_msg == 3u) {
        spi_draw_str_P_disp((uint8_t)(mx + 6u), (uint8_t)(my + 16u), PSTR("ERR: OPEN FAIL!"), C_RED, C_NAVY, 1u);
    } else if (g_net_err_msg == 4u) {
        spi_draw_str_P_disp((uint8_t)(mx + 6u), (uint8_t)(my + 16u), PSTR("ERR: JOIN FAIL!"), C_RED, C_NAVY, 1u);
    } else {
        spi_draw_str_P_disp((uint8_t)(mx + 6u), (uint8_t)(my + 16u), PSTR("STATUS: OFFLINE"), C_LGRAY, C_NAVY, 1u);
    }

    /* Mic status */
    spi_draw_str_P_disp((uint8_t)(mx + 6u), (uint8_t)(my + 26u),
                        g_mic_present ? PSTR("UZEMIC: READY") : PSTR("UZEMIC: NONE"),
                        g_mic_present ? C_LIME : C_ORANGE, C_NAVY, 1u);

    /* 8 selectable menu items */
    for (uint8_t i = 0u; i < 8u; i++) {
        uint8_t iy = (uint8_t)(my + 38u + i * 13u);
        uint8_t bg = (i == g_menu_sel) ? C_YELLOW : C_DGRAY;
        uint8_t fg = (i == g_menu_sel) ? C_BLACK  : C_WHITE;
        spi_fill_rect_disp((uint8_t)(mx + 6u), iy, (uint8_t)(mw - 12u), 11u, bg);
        uint8_t tx = (uint8_t)(mx + 10u);
        uint8_t ty = (uint8_t)(iy + 2u);
        switch (i) {
            case 0u:
                spi_draw_str_P_disp(tx, ty, (g_net_state == NET_ONLINE) ? PSTR("DISCONNECT") : PSTR("CONNECT LOBBY"), fg, bg, 0u);
                break;
            case 1u:
                spi_draw_str_P_disp(tx, ty, g_use_local_srv ? PSTR("SRV: 127.0.0.1") : PSTR("SRV: UZENET.US"), fg, bg, 0u);
                break;
            case 2u:
                spi_draw_str_P_disp(tx, ty, PSTR("CREATE NEW ROOM"), fg, bg, 0u);
                break;
            case 3u:
                spi_draw_str_P_disp(tx, ty, PSTR("JOIN: "), fg, bg, 0u);
                if (g_room_cnt > 0u && g_room_pick < g_room_cnt) {
                    spi_draw_str_disp((uint8_t)(tx + 36u), ty, g_rooms[g_room_pick].name, fg, bg, 0u);
                } else {
                    spi_draw_str_P_disp((uint8_t)(tx + 36u), ty, PSTR("(REFRESH)"), fg, bg, 0u);
                }
                break;
            case 4u:
                spi_draw_str_P_disp(tx, ty, PSTR("VOICE: "), fg, bg, 0u);
                spi_draw_str_P_disp((uint8_t)(tx + 42u), ty, k_vmode_names[g_voice_mode], fg, bg, 0u);
                break;
            case 5u:
                spi_draw_str_P_disp(tx, ty, PSTR("SEND VOICE BEEP"), fg, bg, 0u);
                break;
            case 6u:
                spi_draw_str_P_disp(tx, ty, PSTR("SYNC / CLEAR"), fg, bg, 0u);
                break;
            case 7u:
                spi_draw_str_P_disp(tx, ty, PSTR("BACK TO CANVAS"), fg, bg, 0u);
                break;
        }
    }
    spi_draw_str_P_disp((uint8_t)(mx + 6u), (uint8_t)(my + mh - 9u), PSTR("A:OK B:BACK L:PTT"), C_SKY, C_NAVY, 0u);
    g_menu_dirty = 0u;
}

/* =========================================================================
 * Non-Destructive Cursors (Local + up to 8 Remote Users + Rubber-Band)
 * ========================================================================= */
static void wb_draw_crosshair(int16_t x, int16_t y, uint8_t c, uint8_t talking) {
    if (y < WB_CANVAS_Y || y >= WB_BOT_Y) return;
    uint8_t outline = (c == C_WHITE || c == C_YELLOW) ? C_BLACK : C_WHITE;
    /* Crisp 5x5 crosshair with contrasting center */
    for (int8_t d = -3; d <= 3; d++) {
        if (d == 0) continue;
        int16_t px = x + d, py = y + d;
        if (px >= 0 && px < WB_FB_W) spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)px, (uint8_t)y, (d == -1 || d == 1) ? outline : c);
        if (py >= WB_CANVAS_Y && py < WB_BOT_Y) spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)x, (uint8_t)py, (d == -1 || d == 1) ? outline : c);
    }
    spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)x, (uint8_t)y, talking ? C_LIME : c);
    if (talking && x + 3 < WB_FB_W && y - 3 >= WB_CANVAS_Y) {
        spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)(x + 2), (uint8_t)(y - 3), C_LIME);
        spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)(x + 3), (uint8_t)(y - 3), C_LIME);
        spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)(x + 2), (uint8_t)(y - 2), C_LIME);
    }
}

static void wb_draw_pointer_top_or_bot(int16_t x, int16_t y) {
    /* Small 3x3 inverted indicator when hovering toolbar or bottom palette */
    if (y >= WB_CANVAS_Y && y < WB_BOT_Y) return;
    uint8_t c = (g_frame & 8u) ? C_WHITE : C_RED;
    if (x >= 1 && x < WB_FB_W - 1 && y >= 1 && y < WB_FB_H - 1) {
        spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)x, (uint8_t)y, c);
        spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)(x - 1), (uint8_t)y, C_BLACK);
        spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)(x + 1), (uint8_t)y, C_BLACK);
        spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)x, (uint8_t)(y - 1), C_BLACK);
        spi_put_px(SPI_BANK_DISP, 0u, (uint8_t)x, (uint8_t)(y + 1), C_BLACK);
    }
}

static void wb_update_cursors(void) {
    if (g_menu_open) return;

    /* 1. Restore previous local cursor patch */
    if (g_prev_cur_x >= 0) {
        if (g_prev_cur_y >= WB_CANVAS_Y && g_prev_cur_y < WB_BOT_Y) {
            wb_restore_canvas_patch(g_prev_cur_x - 4, g_prev_cur_y - 4, 9, 9);
        } else if (g_prev_cur_y < WB_TOP_H) {
            g_ui_dirty = 1u;
        } else if (g_prev_cur_y >= WB_BOT_Y) {
            g_hud_dirty = 1u;
        }
    }

    /* 2. Restore & decay remote cursors */
    for (uint8_t i = 0u; i < WB_MAX_REM_CUR; i++) {
        if (!g_rem[i].ttl) continue;
        wb_restore_canvas_patch((int16_t)g_rem[i].prev_x - 4, (int16_t)(g_rem[i].prev_y + WB_CANVAS_Y) - 4, 9, 9);
        g_rem[i].ttl--;
    }

    if (g_ui_dirty) wb_draw_top_bar();
    if (g_hud_dirty) wb_draw_bottom_bar();

    /* 3. Draw active remote cursors */
    for (uint8_t i = 0u; i < WB_MAX_REM_CUR; i++) {
        if (!g_rem[i].ttl) continue;
        wb_draw_crosshair((int16_t)g_rem[i].x, (int16_t)(g_rem[i].y + WB_CANVAS_Y),
                          g_rem[i].color, (uint8_t)(g_rem[i].flags & WB_CUR_TALKING));
        g_rem[i].prev_x = g_rem[i].x;
        g_rem[i].prev_y = g_rem[i].y;
    }

    /* 4. Draw local cursor */
    if (g_cur_y >= WB_CANVAS_Y && g_cur_y < WB_BOT_Y) {
        uint8_t cc = (g_tool == TOOL_ERASE) ? C_PINK : g_color;
        wb_draw_crosshair(g_cur_x, g_cur_y, cc, g_voice_tx_active);
    } else {
        wb_draw_pointer_top_or_bot(g_cur_x, g_cur_y);
    }
    g_prev_cur_x = g_cur_x;
    g_prev_cur_y = g_cur_y;
}

/* =========================================================================
 * Network Protocol Handlers (Stream 1: Whiteboard, Stream 2: Voice)
 * ========================================================================= */
static void wb_send_draw_op(uint8_t op, uint8_t color, uint8_t arg,
                            uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1,
                            const uint8_t *text, uint8_t text_len) {
    if (g_net_state != NET_ONLINE || g_room_id == 0u) return;
    uint8_t pkt[32];
    pkt[0] = WB_C_DRAW_OP;
    pkt[1] = op;
    pkt[2] = color & 0x0Fu;
    pkt[3] = arg;
    pkt[4] = x0;
    pkt[5] = y0;
    pkt[6] = x1;
    pkt[7] = y1;
    uint16_t plen = 8u;
    if (op == WB_OP_TEXT && text && text_len > 0u) {
        if (text_len > 24u) text_len = 24u;
        pkt[3] = text_len;
        memcpy(pkt + 8u, text, text_len);
        plen = (uint16_t)(8u + text_len);
    }
    (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, pkt, plen);
}

static void wb_upsert_remote_cursor(uint16_t uid, uint8_t x, uint8_t y, uint8_t color, uint8_t flags) {
    uint8_t slot = 0xFFu;
    for (uint8_t i = 0u; i < WB_MAX_REM_CUR; i++) {
        if (g_rem[i].ttl && g_rem[i].uid == uid) { slot = i; break; }
    }
    if (slot == 0xFFu) {
        for (uint8_t i = 0u; i < WB_MAX_REM_CUR; i++) {
            if (!g_rem[i].ttl) { slot = i; break; }
        }
    }
    if (slot == 0xFFu) slot = (uint8_t)(uid % WB_MAX_REM_CUR);
    if (!g_rem[slot].ttl) {
        g_rem[slot].prev_x = x;
        g_rem[slot].prev_y = y;
    }
    g_rem[slot].uid = uid;
    g_rem[slot].x = x >= WB_FB_W ? (WB_FB_W - 1u) : x;
    g_rem[slot].y = y >= WB_CANVAS_H ? (WB_CANVAS_H - 1u) : y;
    g_rem[slot].color = color & 0x0Fu;
    g_rem[slot].flags = flags;
    g_rem[slot].ttl = 180u; /* ~3 sec timeout */
}

static void wb_handle_snap_rows(const uint8_t *pl, uint16_t len) {
    if (len < 4u) return;
    if (len > sizeof(g_snap_buf)) len = sizeof(g_snap_buf);
    /* Copy out of g_rx_buf first so wb_push_row_to_coproc() ACK frames don't clobber pl! */
    memcpy(g_snap_buf, pl, len);
    uint8_t start_row = g_snap_buf[1];
    uint8_t row_cnt = g_snap_buf[2];
    uint16_t pos = 4u;
    for (uint8_t r = 0u; r < row_cnt && (uint16_t)start_row + r < WB_CANVAS_H; r++) {
        uint8_t out_x = 0u;
        while (pos < len) {
            uint8_t ctrl = g_snap_buf[pos++];
            if (ctrl == COPROC_RLE_EOL) break;
            if (ctrl & 0x80u) {
                uint8_t run = (uint8_t)(ctrl & 0x7Fu);
                if (pos >= len) break;
                uint8_t v = g_snap_buf[pos++];
                while (run-- && out_x < WB_FB_STRIDE) g_row_buf[out_x++] = v;
            } else {
                uint8_t lit = ctrl;
                while (lit-- && pos < len) {
                    uint8_t v = g_snap_buf[pos++];
                    if (out_x < WB_FB_STRIDE) g_row_buf[out_x++] = v;
                }
            }
        }
        uint8_t y = (uint8_t)(start_row + r);
        uint16_t coff = (uint16_t)((uint16_t)y * WB_FB_STRIDE);
        UosSpiWrite(SPI_BANK_SHADOW, (uint16_t)(SPI_SHADOW_OFF + coff), g_row_buf, WB_FB_STRIDE);
        if (!g_menu_open) {
            UosSpiWrite(SPI_BANK_DISP, (uint16_t)((uint16_t)(y + WB_CANVAS_Y) * WB_FB_STRIDE), g_row_buf, WB_FB_STRIDE);
        }
        wb_push_row_to_coproc(y, g_row_buf);
    }
}

static void wb_on_draw_packet(const uint8_t *pl, uint16_t len) {
    if (!len) return;
    uint8_t op = pl[0];
    if (op == WB_S_HELLO_OK && len >= 5u) {
        g_my_uid = (uint16_t)pl[1] | ((uint16_t)pl[2] << 8);
        g_max_users = pl[3];
        g_hud_dirty = 1u;
    } else if (op == WB_S_ROOM_LIST && len >= 2u) {
        uint8_t cnt = pl[1];
        if (cnt > WB_MAX_ROOMS) cnt = WB_MAX_ROOMS;
        g_room_cnt = 0u;
        uint16_t pos = 2u;
        for (uint8_t i = 0u; i < cnt && pos + 13u <= len; i++) {
            g_rooms[g_room_cnt].id = pl[pos];
            g_rooms[g_room_cnt].users = pl[pos + 1u];
            memcpy(g_rooms[g_room_cnt].name, pl + pos + 3u, 10u);
            g_rooms[g_room_cnt].name[10] = '\0';
            g_room_cnt++;
            pos = (uint16_t)(pos + 13u);
        }
        if (g_room_pick >= g_room_cnt) g_room_pick = 0u;
        if (g_menu_open) g_menu_dirty = 1u;
    } else if (op == WB_S_ROOM_JOINED && len >= 16u) {
        uint8_t status = pl[1];
        if (status == 0u) {
            g_room_id = pl[2];
            g_my_uid = (uint16_t)pl[3] | ((uint16_t)pl[4] << 8);
            g_room_users = pl[5];
            memcpy(g_room_name, pl + 6u, 10u);
            g_room_name[10] = '\0';
            g_net_state = NET_ONLINE;
            g_net_err_msg = 0u;
            memset(g_rem, 0, sizeof(g_rem));
            /* Clear local canvas to white; server immediately streams non-blank rows */
            wb_exec_coproc_op(WB_OP_CLEAR, C_WHITE, 0u, 0u, 0u, 0u, 0u, 0, 0u);
            wb_sfx(18u, 3u);
        } else {
            g_net_err_msg = 2u;
        }
        g_ui_dirty = 1u;
        g_hud_dirty = 1u;
        if (g_menu_open) g_menu_dirty = 1u;
    } else if (op == WB_S_ROOM_USERS && len >= 4u) {
        if (pl[1] == g_room_id) {
            g_room_users = pl[2];
            g_hud_dirty = 1u;
            if (g_menu_open) g_menu_dirty = 1u;
        }
    } else if (op == WB_S_DRAW_OP && len >= 10u) {
        uint8_t dop = pl[3];
        uint8_t col = pl[4];
        uint8_t arg = pl[5];
        uint8_t x0 = pl[6], y0 = pl[7], x1 = pl[8], y1 = pl[9];
        uint8_t tbuf[24];
        uint8_t tlen = (len > 10u) ? (uint8_t)(len - 10u) : 0u;
        if (tlen > 24u) tlen = 24u;
        if (tlen) memcpy(tbuf, pl + 10u, tlen);
        wb_exec_coproc_op(dop, col, arg, x0, y0, x1, y1, tlen ? tbuf : 0, tlen);
    } else if (op == WB_S_CURSOR && len >= 8u) {
        uint16_t uid = (uint16_t)pl[1] | ((uint16_t)pl[2] << 8);
        wb_upsert_remote_cursor(uid, pl[3], pl[4], pl[5], pl[7]);
    } else if (op == WB_S_SNAP_ROWS) {
        wb_handle_snap_rows(pl, len);
    } else if (op == WB_S_PEER_LEFT && len >= 4u) {
        uint16_t uid = (uint16_t)pl[1] | ((uint16_t)pl[2] << 8);
        g_room_users = pl[3];
        for (uint8_t i = 0u; i < WB_MAX_REM_CUR; i++) {
            if (g_rem[i].ttl && g_rem[i].uid == uid) {
                wb_restore_canvas_patch((int16_t)g_rem[i].prev_x - 4, (int16_t)(g_rem[i].prev_y + WB_CANVAS_Y) - 4, 9, 9);
                g_rem[i].ttl = 0u;
            }
        }
        g_hud_dirty = 1u;
    }
}

static void wb_on_voice_packet(const uint8_t *pl, uint16_t len) {
    if (len < WB_VOICE_RX_HDR_SIZE || pl[0] != WB_S_VOICE_RX) return;
    if (g_voice_mode == VMODE_MUTE) return;
    uint8_t st = pl[1];
    g_voice_rx_vu = (uint8_t)(st & WB_VRX_VU_MASK);
    g_voice_talkers = pl[2];
    if (st & WB_VRX_ACTIVE) g_voice_rx_hold = 15u;

    uzemic_adpcm_state_t dec;
    dec.pred = (int16_t)((uint16_t)pl[5] | ((uint16_t)pl[6] << 8));
    dec.step_index = pl[7];
    if (dec.step_index > 88u) dec.step_index = 88u;
    uint8_t adpcm_len = (uint8_t)(len - WB_VOICE_RX_HDR_SIZE);
    if (adpcm_len > 66u) adpcm_len = 66u;
    wb_voice_push_adpcm(pl + WB_VOICE_RX_HDR_SIZE, adpcm_len, &dec);
    g_hud_dirty = 1u;
}

static void wb_net_poll(void) {
    if (g_net_state != NET_ONLINE) return;
    for (uint8_t i = 0u; i < 10u; i++) {
        if (!cp_uart_safe_now()) break;
        coproc_rsp_umx_io_t rsp;
        const uint8_t *d = 0;
        uint16_t dl = 0u;
        if (!wb_umx_poll(&rsp, &d, &dl)) break;
        if (!rsp.ev_type) break;
        if (rsp.ev_type == 0x03u && dl > 0u) { /* UMX_DATA */
            if (rsp.stream_id == WB_STREAM_VOICE) wb_on_voice_packet(d, dl);
            else                                  wb_on_draw_packet(d, dl);
        }
    }
}

static void wb_net_disconnect(void) {
    if (g_net_state == NET_ONLINE) {
        uint8_t bye = WB_C_LEAVE_ROOM;
        (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, &bye, 1u);
        coproc_rsp_umx_io_t rsp;
        (void)wb_umx_io(COPROC_UMX_OP_STOP, 0u, 0u, 0, 0u, &rsp, 0, 0);
    }
    g_net_state = NET_OFFLINE;
    g_room_id = 0u;
    g_room_users = 1u;
    strcpy_P(g_room_name, PSTR("SOLO"));
    memset(g_rem, 0, sizeof(g_rem));
    g_ui_dirty = 1u;
    g_hud_dirty = 1u;
    g_menu_dirty = 1u;
}

static uint8_t wb_net_connect_and_join(uint8_t target_room) {
    if (!g_cp_ready) return 0u;
    g_net_err_msg = 0u;
    coproc_umx_start_t st;
    st.session_id = WB_UMX_SID;
    st.port       = WB_DEFAULT_PORT;
    if (g_use_local_srv) {
        st.ip[0] = 127u; st.ip[1] = 0u; st.ip[2] = 0u; st.ip[3] = 1u;
    } else {
        st.ip[0] = WB_PUBLIC_IP_0; st.ip[1] = WB_PUBLIC_IP_1;
        st.ip[2] = WB_PUBLIC_IP_2; st.ip[3] = WB_PUBLIC_IP_3;
    }
    for (uint8_t i = 0u; i < 32u; i++) st.key[i] = WB_UMX_KEY_BYTE(i);

    coproc_rsp_umx_io_t rsp;
    if (!wb_umx_io(COPROC_UMX_OP_START, 0u, 0u, &st, sizeof(st), &rsp, 0, 0)) {
        g_net_err_msg = 1u; return 0u;
    }

    /* Wait up to ~3.5s for UMX1 HELLO_OK (retries START once at ~1.7s if Wi-Fi DHCP just finished) */
    uint8_t conn = rsp.connected;
    for (uint8_t f = 0u; f < 210u && !conn; f++) {
        UosAudioWaitFrame();
        UosAudioService();
        if (f == 105u) {
            (void)wb_umx_io(COPROC_UMX_OP_START, 0u, 0u, &st, sizeof(st), &rsp, 0, 0);
            if (rsp.connected) { conn = 1u; break; }
        }
        while (wb_umx_poll(&rsp, 0, 0)) {
            if (rsp.connected) conn = 1u;
            if (!rsp.ev_type) break;
        }
    }
    if (!conn) { g_net_err_msg = 1u; return 0u; }

    /* Open Stream 1 (Whiteboard) and wait for UMX_OPEN_OK before sending data
     * (paced so real ESP8266's 4-slot umx_evq never overflows). */
    (void)wb_umx_io(COPROC_UMX_OP_OPEN, WB_STREAM_DRAW, WB_UMX_SVC_WB, 0, 0u, &rsp, 0, 0);
    uint8_t s1_open = 0u;
    for (uint8_t f = 0u; f < 60u && !s1_open; f++) {
        UosAudioWaitFrame();
        UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        while (wb_umx_poll(&rsp, &d, &dl)) {
            if (rsp.ev_type == 0x82u && rsp.stream_id == WB_STREAM_DRAW) s1_open = 1u;
            if (!rsp.ev_type) break;
        }
    }
    if (!s1_open) { g_net_err_msg = 3u; return 0u; }

    /* Open Stream 2 (Voice) and drain its OPEN_OK */
    (void)wb_umx_io(COPROC_UMX_OP_OPEN, WB_STREAM_VOICE, WB_UMX_SVC_AUDIO, 0, 0u, &rsp, 0, 0);
    for (uint8_t f = 0u; f < 30u; f++) {
        UosAudioWaitFrame();
        UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        uint8_t got2 = 0u;
        while (wb_umx_poll(&rsp, &d, &dl)) {
            if (rsp.ev_type == 0x82u && rsp.stream_id == WB_STREAM_VOICE) got2 = 1u;
            if (!rsp.ev_type) break;
        }
        if (got2) break;
    }

    /* Send HELLO and drain its reply before JOIN_ROOM */
    uint8_t hello[7] = { WB_C_HELLO, WB_PROTO_VER, 4u, 'U', 'Z', 'E', '1' };
    (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, hello, sizeof(hello));
    for (uint8_t f = 0u; f < 10u; f++) {
        UosAudioWaitFrame();
        UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        while (wb_umx_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl > 0u && rsp.stream_id == WB_STREAM_DRAW) {
                wb_on_draw_packet(d, dl);
            }
        }
        if (g_my_uid != 0u) break;
    }

    if (target_room > 0u) {
        uint8_t jreq[2] = { WB_C_JOIN_ROOM, target_room };
        (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, jreq, 2u);
    } else {
        uint8_t lreq = WB_C_LIST_ROOMS;
        (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, &lreq, 1u);
    }

    for (uint8_t f = 0u; f < 120u; f++) {
        UosAudioWaitFrame();
        UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        while (wb_umx_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl > 0u) {
                if (rsp.stream_id == WB_STREAM_DRAW) wb_on_draw_packet(d, dl);
            }
        }
        if (target_room == 0u && g_my_uid != 0u) return 1u;
        if (g_net_state == NET_ONLINE && g_room_id != 0u) return 1u;
    }
    g_net_err_msg = 4u;
    return 0u;
}

/* =========================================================================
 * Per-Frame Voice Uplink (UzeMic -> Stream 2 or Local Loopback)
 * ========================================================================= */
static void wb_service_voice_tx(uint16_t pad) {
    if (g_voice_rx_hold > 0u) {
        g_voice_rx_hold--;
        if (g_voice_rx_hold == 0u) { g_voice_rx_vu = 0u; g_hud_dirty = 1u; }
    }

    uint8_t want_tx = 0u;
    if (g_voice_mode == VMODE_OPEN) want_tx = 1u;
    else if (g_voice_mode == VMODE_PTT) want_tx = (uint8_t)((pad & (BTN_SL | BTN_SR)) != 0u);
    else if (g_voice_mode == VMODE_LOOP) want_tx = 1u;

    uint8_t prev_tx = g_voice_tx_active;
    g_voice_tx_active = (uint8_t)((want_tx && g_mic_present) || (g_test_tone_frames > 0u));
    if (g_voice_tx_active != prev_tx) {
        g_ui_dirty = 1u;
        g_hud_dirty = 1u;
    }

    /* Send micless test tone burst when requested from menu */
    if (g_test_tone_frames > 0u) {
        g_test_tone_frames--;
        if (g_net_state == NET_ONLINE) {
            uint8_t pkt[3] = { WB_C_VOICE_TX, WB_VTX_TEST_TONE, g_voice_seq++ };
            (void)wb_umx_send(WB_STREAM_VOICE, WB_UMX_FLAG_UNREL, pkt, sizeof(pkt));
        } else {
            wb_sfx(12u, 2u);
        }
        return;
    }

    if (!g_mic_present) return;

    /* Always drain UzeMic FIFO so it doesn't overflow when muted */
    uint8_t tx_pkt[3u + WB_VOICE_FRAME_BYTES + 4u];
    ubus_start();
    (void)ubus_xfer_p2(UZEMIC_CMD_READ);
    uint8_t mflags = ubus_xfer_p2(0u);
    uint8_t orig = ubus_xfer_p2(0u);
    uint8_t avail = orig > WB_VOICE_FRAME_BYTES ? WB_VOICE_FRAME_BYTES : orig;
    for (uint8_t i = 0u; i < avail; i++) {
        tx_pkt[3u + i] = ubus_xfer_p2(0u);
    }
    if (orig > WB_VOICE_FRAME_BYTES) (void)ubus_xfer_p2(UZEMIC_CMD_END);
    ubus_idle();

    if (mflags & UZEMIC_FLAG_OVERFLOW) {
        /* Ring buffer overflow dropped ADPCM bytes; reset encoder/FIFO to stay in sync */
        ubus_start();
        (void)ubus_xfer_p2(UZEMIC_CMD_CONFIG);
        (void)ubus_xfer_p2((uint8_t)(UZEMIC_CFG_RATE_3933 | UZEMIC_CFG_RESET_BUF));
        (void)ubus_xfer_p2(0u);
        ubus_idle();
        return;
    }

    if (!want_tx || avail == 0u) return;

    if (g_voice_mode == VMODE_LOOP) {
        if (mflags & UZEMIC_FLAG_TX_RESET) uzemic_adpcm_reset(&g_loop_dec);
        wb_voice_push_adpcm(tx_pkt + 3u, avail, &g_loop_dec);
        g_voice_rx_vu = 4u;
        g_voice_rx_hold = 8u;
        g_hud_dirty = 1u;
        return;
    }

    if (g_net_state == NET_ONLINE && g_room_id != 0u) {
        uint8_t vflags = 0u;
        if (mflags & UZEMIC_FLAG_TX_RESET) vflags |= WB_VTX_RESET;
        if (!(mflags & UZEMIC_FLAG_RATE_HALF)) vflags |= WB_VTX_RATE_7867;
        if (g_voice_mode == VMODE_PTT) vflags |= WB_VTX_PTT;
        if (mflags & UZEMIC_FLAG_VAD_ACTIVE) vflags |= WB_VTX_VAD;
        tx_pkt[0] = WB_C_VOICE_TX;
        tx_pkt[1] = vflags;
        tx_pkt[2] = g_voice_seq++;
        (void)wb_umx_send(WB_STREAM_VOICE, WB_UMX_FLAG_UNREL, tx_pkt, (uint16_t)(3u + avail));
    }
}

/* =========================================================================
 * Toolbar, Palette, Canvas & Menu Interaction
 * ========================================================================= */
static void wb_trigger_undo(void) {
    if (g_net_state == NET_ONLINE && g_room_id != 0u) {
        wb_send_draw_op(WB_OP_UNDO, 0u, 0u, 0u, 0u, 0u, 0u, 0, 0u);
        wb_sfx(14u, 2u);
    } else {
        wb_apply_local_undo();
    }
}

static void wb_trigger_clear(void) {
    if (g_net_state != NET_ONLINE) wb_save_local_undo();
    wb_exec_coproc_op(WB_OP_CLEAR, C_WHITE, 0u, 0u, 0u, 0u, 0u, 0, 0u);
    wb_send_draw_op(WB_OP_CLEAR, C_WHITE, 0u, 0u, 0u, 0u, 0u, 0, 0u);
    wb_sfx(8u, 3u);
}

static void wb_handle_toolbar_click(uint8_t bx) {
    uint8_t idx = (uint8_t)(bx >> 4);
    if (idx < TOOL_COUNT) {
        if (idx == g_tool) {
            if (idx == TOOL_PEN || idx == TOOL_ERASE) g_brush = (uint8_t)((g_brush + 1u) % 3u);
            else if (idx == TOOL_RECT || idx == TOOL_CIRCLE) g_filled ^= 1u;
            else if (idx == TOOL_TEXT) g_stamp_idx = (uint8_t)((g_stamp_idx + 1u) % 6u);
        } else {
            g_tool = idx;
        }
        g_dragging = 0u;
        g_ui_dirty = 1u;
        wb_sfx(16u, 1u);
    } else if (idx == 7u) {
        wb_trigger_undo();
    } else if (idx == 8u) {
        g_voice_mode = (uint8_t)((g_voice_mode + 1u) % VMODE_COUNT);
        g_ui_dirty = 1u;
        g_hud_dirty = 1u;
        wb_sfx(20u, 1u);
    } else if (idx == 9u) {
        g_menu_open = 1u;
        g_menu_dirty = 1u;
        g_dragging = 0u;
        if (g_net_state == NET_ONLINE) {
            uint8_t req = WB_C_LIST_ROOMS;
            (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, &req, 1u);
        }
        wb_sfx(18u, 2u);
    }
}

static void wb_handle_menu_input(uint16_t pad_edge, uint8_t btn_edge) {
    if (pad_edge & BTN_UP) {
        g_menu_sel = (g_menu_sel == 0u) ? 7u : (uint8_t)(g_menu_sel - 1u);
        g_menu_dirty = 1u;
        wb_sfx(16u, 1u);
    }
    if (pad_edge & BTN_DOWN) {
        g_menu_sel = (g_menu_sel >= 7u) ? 0u : (uint8_t)(g_menu_sel + 1u);
        g_menu_dirty = 1u;
        wb_sfx(16u, 1u);
    }
    if ((pad_edge & BTN_LEFT) || (pad_edge & BTN_RIGHT)) {
        if (g_menu_sel == 1u) { g_use_local_srv ^= 1u; g_menu_dirty = 1u; }
        else if (g_menu_sel == 3u && g_room_cnt > 0u) {
            g_room_pick = (uint8_t)((g_room_pick + 1u) % g_room_cnt);
            g_menu_dirty = 1u;
        } else if (g_menu_sel == 4u) {
            g_voice_mode = (uint8_t)((g_voice_mode + 1u) % VMODE_COUNT);
            g_menu_dirty = 1u; g_ui_dirty = 1u;
        }
    }
    if ((pad_edge & (BTN_B | BTN_START)) || (btn_edge & 2u)) {
        g_menu_open = 0u;
        wb_restore_full_canvas_from_shadow();
        g_ui_dirty = 1u;
        g_hud_dirty = 1u;
        return;
    }
    if ((pad_edge & BTN_A) || (btn_edge & 1u)) {
        switch (g_menu_sel) {
            case 0u:
                if (g_net_state == NET_ONLINE) {
                    wb_net_disconnect();
                } else {
                    if (wb_net_connect_and_join(1u)) {
                        g_menu_open = 0u;
                        wb_restore_full_canvas_from_shadow();
                    }
                }
                g_menu_dirty = 1u;
                break;
            case 1u:
                g_use_local_srv ^= 1u;
                g_menu_dirty = 1u;
                break;
            case 2u:
                if (g_net_state != NET_ONLINE) (void)wb_net_connect_and_join(0u);
                if (g_net_state == NET_ONLINE || g_my_uid != 0u) {
                    uint8_t pkt[8] = { WB_C_CREATE_ROOM, 5u, 'R', 'O', 'O', 'M', (uint8_t)('0' + (g_frame & 7u)) };
                    (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, pkt, 7u);
                    g_menu_open = 0u;
                    wb_restore_full_canvas_from_shadow();
                }
                break;
            case 3u:
                if (g_net_state == NET_ONLINE) {
                    if (g_room_cnt > 0u && g_room_pick < g_room_cnt) {
                        uint8_t jreq[2] = { WB_C_JOIN_ROOM, g_rooms[g_room_pick].id };
                        (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, jreq, 2u);
                        g_menu_open = 0u;
                        wb_restore_full_canvas_from_shadow();
                    } else {
                        uint8_t lreq = WB_C_LIST_ROOMS;
                        (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, &lreq, 1u);
                    }
                }
                break;
            case 4u:
                g_voice_mode = (uint8_t)((g_voice_mode + 1u) % VMODE_COUNT);
                g_menu_dirty = 1u; g_ui_dirty = 1u;
                break;
            case 5u:
                g_test_tone_frames = 30u; /* 0.5s 440 Hz room voice test tone */
                g_menu_open = 0u;
                wb_restore_full_canvas_from_shadow();
                break;
            case 6u:
                if (g_net_state == NET_ONLINE) {
                    uint8_t sreq[2] = { WB_C_REQ_SYNC, 0u };
                    (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, sreq, 2u);
                } else {
                    wb_trigger_clear();
                }
                g_menu_open = 0u;
                wb_restore_full_canvas_from_shadow();
                break;
            case 7u:
                g_menu_open = 0u;
                wb_restore_full_canvas_from_shadow();
                break;
        }
    }
}

static void wb_handle_canvas_input(uint16_t pad_edge, uint8_t btn, uint8_t btn_edge) {
    /* Shortcut buttons on SNES pad */
    if (pad_edge & BTN_START) {
        g_menu_open = 1u; g_menu_dirty = 1u; g_dragging = 0u;
        if (g_net_state == NET_ONLINE) {
            uint8_t req = WB_C_LIST_ROOMS;
            (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, &req, 1u);
        }
        return;
    }
    if (pad_edge & BTN_Y) {
        g_tool = (uint8_t)((g_tool + 1u) % TOOL_COUNT);
        g_dragging = 0u; g_ui_dirty = 1u; wb_sfx(16u, 1u);
    }
    if (pad_edge & BTN_X) {
        g_color = (uint8_t)((g_color + 1u) & 0x0Fu);
        g_hud_dirty = 1u; wb_sfx(18u, 1u);
    }
    if (pad_edge & BTN_SELECT) {
        if (g_tool == TOOL_RECT || g_tool == TOOL_CIRCLE) g_filled ^= 1u;
        else if (g_tool == TOOL_TEXT) g_stamp_idx = (uint8_t)((g_stamp_idx + 1u) % 6u);
        else g_brush = (uint8_t)((g_brush + 1u) % 3u);
        g_ui_dirty = 1u; wb_sfx(14u, 1u);
    }
    if (btn_edge & 2u) {
        if (g_dragging) { g_dragging = 0u; }
        else { g_tool = (g_tool == TOOL_ERASE) ? TOOL_PEN : TOOL_ERASE; g_ui_dirty = 1u; }
    }

    /* Click in Top Toolbar */
    if ((btn_edge & 1u) && g_cur_y < WB_TOP_H) {
        wb_handle_toolbar_click((uint8_t)g_cur_x);
        return;
    }
    /* Click in Bottom Palette */
    if ((btn_edge & 1u) && g_cur_y >= WB_BOT_Y) {
        if (g_cur_x < 128) {
            g_color = (uint8_t)((uint8_t)g_cur_x >> 3);
            if (g_tool == TOOL_ERASE) g_tool = TOOL_PEN;
            g_ui_dirty = 1u; g_hud_dirty = 1u; wb_sfx(18u, 1u);
        } else {
            g_voice_mode = (uint8_t)((g_voice_mode + 1u) % VMODE_COUNT);
            g_ui_dirty = 1u; g_hud_dirty = 1u; wb_sfx(20u, 1u);
        }
        return;
    }

    /* Inside Shared Canvas (y=16..191 -> canvas cy=0..175) */
    if (g_cur_y < WB_CANVAS_Y || g_cur_y >= WB_BOT_Y) return;
    uint8_t cx = (uint8_t)g_cur_x;
    uint8_t cy = (uint8_t)(g_cur_y - WB_CANVAS_Y);
    uint8_t draw_col = (g_tool == TOOL_ERASE) ? C_WHITE : g_color;

    if (g_tool == TOOL_PEN || g_tool == TOOL_ERASE) {
        if (btn_edge & 1u) {
            if (g_net_state != NET_ONLINE) wb_save_local_undo();
            g_pen_last_x = cx; g_pen_last_y = cy;
            wb_exec_coproc_op(WB_OP_PEN, draw_col, g_brush, cx, cy, cx, cy, 0, 0u);
            wb_send_draw_op(WB_OP_PEN, draw_col, g_brush, cx, cy, cx, cy, 0, 0u);
        } else if ((btn & 1u) && (cx != g_pen_last_x || cy != g_pen_last_y)) {
            wb_exec_coproc_op(WB_OP_PEN, draw_col, g_brush, g_pen_last_x, g_pen_last_y, cx, cy, 0, 0u);
            wb_send_draw_op(WB_OP_PEN, draw_col, g_brush, g_pen_last_x, g_pen_last_y, cx, cy, 0, 0u);
            g_pen_last_x = cx; g_pen_last_y = cy;
        }
    } else if (g_tool == TOOL_LINE || g_tool == TOOL_RECT || g_tool == TOOL_CIRCLE) {
        if (btn_edge & 1u) {
            if (!g_dragging) {
                g_dragging = 1u;
                g_drag_x0 = cx; g_drag_y0 = cy;
                wb_sfx(20u, 1u);
            } else {
                g_dragging = 0u;
                if (g_net_state != NET_ONLINE) wb_save_local_undo();
                if (g_tool == TOOL_LINE) {
                    wb_exec_coproc_op(WB_OP_LINE, g_color, g_brush, g_drag_x0, g_drag_y0, cx, cy, 0, 0u);
                    wb_send_draw_op(WB_OP_LINE, g_color, g_brush, g_drag_x0, g_drag_y0, cx, cy, 0, 0u);
                } else if (g_tool == TOOL_RECT) {
                    wb_exec_coproc_op(WB_OP_RECT, g_color, g_filled, g_drag_x0, g_drag_y0, cx, cy, 0, 0u);
                    wb_send_draw_op(WB_OP_RECT, g_color, g_filled, g_drag_x0, g_drag_y0, cx, cy, 0, 0u);
                } else {
                    int16_t dx = (int16_t)cx - (int16_t)g_drag_x0;
                    int16_t dy = (int16_t)cy - (int16_t)g_drag_y0;
                    if (dx < 0) dx = -dx;
                    if (dy < 0) dy = -dy;
                    uint8_t rad = (uint8_t)((dx > dy ? dx : dy) > 80 ? 80 : (dx > dy ? dx : dy));
                    wb_exec_coproc_op(WB_OP_CIRCLE, g_color, g_filled, g_drag_x0, g_drag_y0, rad, 0u, 0, 0u);
                    wb_send_draw_op(WB_OP_CIRCLE, g_color, g_filled, g_drag_x0, g_drag_y0, rad, 0u, 0, 0u);
                }
                wb_sfx(12u, 2u);
            }
        }
    } else if (g_tool == TOOL_FILL && (btn_edge & 1u)) {
        if (g_net_state != NET_ONLINE) wb_save_local_undo();
        wb_exec_coproc_op(WB_OP_FILL, g_color, 0u, cx, cy, 0u, 0u, 0, 0u);
        wb_send_draw_op(WB_OP_FILL, g_color, 0u, cx, cy, 0u, 0u, 0, 0u);
        wb_sfx(10u, 2u);
    } else if (g_tool == TOOL_TEXT && (btn_edge & 1u)) {
        char buf[10];
        strcpy_P(buf, k_stamps[g_stamp_idx]);
        uint8_t slen = (uint8_t)strlen(buf);
        if (g_net_state != NET_ONLINE) wb_save_local_undo();
        wb_exec_coproc_op(WB_OP_TEXT, g_color, slen, cx, cy, 0u, 0u, (const uint8_t *)buf, slen);
        wb_send_draw_op(WB_OP_TEXT, g_color, slen, cx, cy, 0u, 0u, (const uint8_t *)buf, slen);
        wb_sfx(15u, 2u);
    }
}

/* =========================================================================
 * Coprocessor Initialization (Hardware-hardened ESP8266 + CUEX + Web Emu)
 *   - Open-drain ONLY on PA7 & PD3 (never drives 5V high into 3.3V ESP8266)
 *   - Tries warm AT+COPROC first (no forced reset), with 2048B borrow_net=1
 *     arena (0 B heap) so full 14,080 B 4bpp FB + UMX1 fit on real ESP8266!
 *   - On failure: open-drain PD3 cold reset + 2.4s boot settle + AT retry,
 *     plus pure-binary PA7 fallback (matching UNOS hardware init).
 *   - Auto-negotiates 1,789,772 bps with 894,886 bps hardware-safe fallback.
 * ========================================================================= */
static uint8_t wb_pa7_enter_once(void) {
    DDRA &= (uint8_t)~_BV(PA7); PORTA &= (uint8_t)~_BV(PA7);
    uint16_t hi = 0u, g = 600u;
    while (hi < 140u) {
        if (!g--) return 0u;
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
        _delay_us(900);
        if (PINA & _BV(PA7)) hi++; else hi = 0u;
    }
    DDRA |= _BV(PA7);
    _delay_ms(50); /* ~50 ms UM_PULSE (33..90 ms) */
    DDRA &= (uint8_t)~_BV(PA7);
    for (g = 1700u; (PINA & _BV(PA7)) && g--; ) {
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
        _delay_us(900);
    }
    if (PINA & _BV(PA7)) return 0u;
    for (g = 600u; !(PINA & _BV(PA7)) && g--; ) {
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
        _delay_us(900);
    }
    if (!(PINA & _BV(PA7))) return 0u;
    _delay_ms(4);
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    DDRA |= _BV(PA7); /* Assert PA7 READY */
    uint8_t st = 0u;
    for (uint8_t outer = 0u; outer < 6u; outer++) {
        for (uint16_t sp = 60000u; sp--; ) {
            if (UCSR0A & _BV(RXC0)) {
                uint8_t b = UDR0;
                if (b == 0x7Eu) { if (st == 4u) return 1u; st = 1u; }
                else if (st == 1u && b == 0x80u) st = 2u;
                else if (st == 2u && b == 'U')   st = 3u;
                else if (st == 3u && b == 'N')   st = 4u;
            }
        }
    }
    DDRA &= (uint8_t)~_BV(PA7);
    return 0u;
}

static uint8_t wb_try_at_enter(uint8_t *baud_mode_out) {
    /* Request minimal 2 KiB arena with borrow_net=1 (0 B heap) via binary PING open */
    static const uint16_t kArenas[4] PROGMEM = { 2048u, 2048u, 4096u, 0u };
    static const uint8_t  kFlags[4]  PROGMEM = { 1u,    0u,    0u,    0u };
    ucp_avr_rx_init(&g_rx, g_rx_buf, WB_RX_CAP);
    for (uint8_t bm = 0u; bm < 2u; bm++) {
        if (bm == 0u) cp_uart_9600();
        else          cp_uart_115200();
        *baud_mode_out = bm;
        for (uint8_t ci = 0u; ci < 4u; ci++) {
            uint16_t ar = pgm_read_word(&kArenas[ci]);
            uint8_t fl = pgm_read_byte(&kFlags[ci]);
            uint8_t op[8] = { 0,0,0,0, (uint8_t)(ar & 0xFFu), (uint8_t)(ar >> 8), fl, 0 };
            /* Pause video scanline IRQs during the ~24 ms 9600-baud PONG RX so
             * the 2-byte ATmega644 hardware UART FIFO cannot overrun. */
            SetRenderingParameters(FIRST_RENDER_LINE, 0u);
            uint8_t sreg = SREG;
            cli();
            while (UCSR0A & _BV(RXC0)) (void)UDR0;
            ucp_avr_rx_reset(&g_rx);
            uint8_t seq = cp_next_seq();
            ucp_avr_tx_frame(COPROC_CMD_PING, seq, 0u, op, 8u, cp_put, 0);
            uint8_t ok = cp_wait_rsp(COPROC_RSP_PONG, seq);
            SREG = sreg;
            if (ok) return 1u;
        }
    }
    return 0u;
}

static uint8_t wb_coproc_init(void) {
    /* Open-drain ONLY on PA7 (GPIO0) & PD3 (ESP RST); never drive 5V high! */
    DDRA &= (uint8_t)~_BV(PA7); PORTA &= (uint8_t)~_BV(PA7);
    DDRD &= (uint8_t)~_BV(PD3); PORTD &= (uint8_t)~_BV(PD3);

    uint8_t boot_bm = 0u; /* 0=9600, 1=115200 */
    uint8_t entered = wb_try_at_enter(&boot_bm);

    if (!entered) {
        /* Cold open-drain PD3 reset + 2.4s settle for real ESP8266 boot */
        spi_fill_rect_disp(20u, 88u, 120u, 20u, C_NAVY);
        spi_draw_str_P_disp(26u, 94u, PSTR("BOOTING ESP8266..."), C_YELLOW, C_NAVY, 1u);
        DDRD |= _BV(PD3);
        WaitVsync(4u);
        DDRD &= (uint8_t)~_BV(PD3);
        WaitVsync(145u); /* ~2.42 s for ESP8266 ROM + ESP-AT + WiFi settle */
        entered = wb_try_at_enter(&boot_bm);
    }

    if (!entered) {
        /* Fallback: pure-binary PA7 UzeNet entry (0xA5 mux @ 9600, like UNOS) */
        cp_uart_9600();
        boot_bm = 0u;
        if (wb_pa7_enter_once()) {
            uint8_t seq = cp_next_seq();
            ucp_avr_tx_frame(COPROC_CMD_EXIT, seq, (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_NO_ACK), 0, 0u, cp_put, 0);
            WaitVsync(4u);
            while (UCSR0A & _BV(RXC0)) (void)UDR0;
            entered = 1u;
        }
    }

    if (!entered) { g_init_err = 1u; return 0u; }

    ucp_avr_rx_init(&g_rx, g_rx_buf, WB_RX_CAP);
    {
        uint8_t pong_ok = 0u;
        for (uint8_t tries = 0u; tries < 3u && !pong_ok; tries++) {
            uint8_t seq = cp_next_seq();
            ucp_avr_ping(seq, COPROC_FLAG_NO_CRC, cp_put, 0);
            if (cp_wait_rsp(COPROC_RSP_PONG, seq)) pong_ok = 1u;
        }
        if (!pong_ok) { g_init_err = 2u; return 0u; }
    }

    /* Try 1,789,772 bps first; fall back cleanly to 894,886 bps (0% ESP8266 err) */
    {
        uint8_t pong_ok = 0u;
        uint8_t seq = cp_next_seq();
        ucp_avr_set_baud(seq, 1789772ul, COPROC_FLAG_NO_ACK | COPROC_FLAG_NO_CRC, cp_put, 0);
        cp_tx_drain();
        WaitVsync(2u);
        cp_uart_1789k();
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
        for (uint8_t tries = 0u; tries < 3u && !pong_ok; tries++) {
            seq = cp_next_seq();
            ucp_avr_ping(seq, COPROC_FLAG_NO_CRC, cp_put, 0);
            if (cp_wait_rsp(COPROC_RSP_PONG, seq)) pong_ok = 1u;
        }
        if (!pong_ok) {
            /* Restore boot baud and negotiate rock-solid 894,886 bps */
            if (boot_bm == 0u) cp_uart_9600(); else cp_uart_115200();
            WaitVsync(1u);
            seq = cp_next_seq();
            ucp_avr_set_baud(seq, 894886ul, COPROC_FLAG_NO_ACK | COPROC_FLAG_NO_CRC, cp_put, 0);
            cp_tx_drain();
            WaitVsync(2u);
            cp_uart_895k();
            while (UCSR0A & _BV(RXC0)) (void)UDR0;
            for (uint8_t tries = 0u; tries < 3u && !pong_ok; tries++) {
                seq = cp_next_seq();
                ucp_avr_ping(seq, COPROC_FLAG_NO_CRC, cp_put, 0);
                if (cp_wait_rsp(COPROC_RSP_PONG, seq)) pong_ok = 1u;
            }
        }
        if (!pong_ok) { g_init_err = 3u; return 0u; }
    }

    SetRenderingParameters(FIRST_RENDER_LINE, 0u);

    /* Upload 5x7 font into SLOT_FONT (475 B) and pre-alloc SLOT_ROW (160 B) */
    if (!cp_arena_load_bytes(SLOT_FONT, COPROC_BUF_RAW, 475u, 0u, 475u,
                             (const uint8_t *)wb_font5x7, 1u)) {
        g_init_err = 4u; return 0u;
    }
    if (!cp_arena_load_bytes(SLOT_ROW, COPROC_BUF_SPRITE_SHEET, WB_FB_W, 0u, WB_FB_W, 0, 0u)) {
        g_init_err = 5u; return 0u;
    }

    /* Configure 160x176 Packed 4bpp 16-color Whiteboard Framebuffer (14,080 B) */
    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width = WB_FB_W;
    fc.height = WB_CANVAS_H;
    fc.out_fmt = COPROC_FMT_4BPP;
    fc.clear_color = C_WHITE;
    fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
    if (!cp_send_cmd(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc), COPROC_RSP_ACK)) {
        g_init_err = 6u; return 0u;
    }

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;

    /* Draw subtle welcome watermark in top-left of fresh solo canvas */
    wb_exec_coproc_op(WB_OP_TEXT, C_LGRAY, 16u, 32u, 80u, 0u, 0u,
                      (const uint8_t *)"UZENETWHITEBOARD", 16u);
    wb_mark_all_dirty();
    return 1u;
}

/* =========================================================================
 * Main Entry Point
 * ========================================================================= */
int main(void) {
    /* Configure Uzebox RGB332 video DAC & 23LC1024 SPI-RAM sequential mode */
    DDRC = 0xFFu;
    PORTC = 0x00u;

    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    PORTD |= _BV(PD6); /* SD CS high */
    PORTA |= _BV(PA4); /* SPI RAM CS high */
    SPCR = _BV(MSTR) | _BV(SPE);
    SPSR = _BV(SPI2X);
    SpiRamInit();
    PORTA &= (uint8_t)~_BV(PA4);
    SPDR = 0x01u; while (!(SPSR & _BV(SPIF))) {}
    SPDR = 0x40u; while (!(SPSR & _BV(SPIF))) {}
    PORTA |= _BV(PA4);

    UosSpiInit();
    InitializeVideoMode();
    UosAudioInit();

    /* Clear SPI RAM Bank 0 (display) & Bank 1 (shadow + undo) to White (0x00) */
    memset(g_row_buf, 0x00u, WB_FB_STRIDE);
    for (uint8_t y = 0u; y < WB_FB_H; y++) {
        UosSpiWrite(SPI_BANK_DISP, (uint16_t)((uint16_t)y * WB_FB_STRIDE), g_row_buf, WB_FB_STRIDE);
    }
    for (uint8_t y = 0u; y < WB_CANVAS_H; y++) {
        uint16_t off = (uint16_t)((uint16_t)y * WB_FB_STRIDE);
        UosSpiWrite(SPI_BANK_SHADOW, (uint16_t)(SPI_SHADOW_OFF + off), g_row_buf, WB_FB_STRIDE);
        UosSpiWrite(SPI_BANK_SHADOW, (uint16_t)(SPI_UNDO_OFF + off), g_row_buf, WB_FB_STRIDE);
    }

    wb_draw_top_bar();
    wb_draw_bottom_bar();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);

    if (!wb_coproc_init()) {
        spi_fill_rect_disp(16u, 84u, 128u, 36u, C_RED);
        spi_draw_str_P_disp(24u, 92u, PSTR("COPROC INIT ERR"), C_WHITE, C_RED, 1u);
        spi_draw_u8_2d(72u, 104u, g_init_err, C_YELLOW, C_RED);
        for (;;) { UosAudioWaitFrame(); UosAudioService(); }
    }

#ifdef WB_AUTO_CONNECT_LOCAL
    g_use_local_srv = 1u;
#endif
    /* Auto-connect to shared LOBBY on startup so painting syncs immediately
     * across web emulator and hardware; falls back cleanly to SOLO if offline. */
    spi_fill_rect_disp(18u, 88u, 124u, 20u, C_NAVY);
    spi_draw_str_P_disp(24u, 94u, PSTR("JOINING LOBBY..."), C_CYAN, C_NAVY, 1u);
    if (!wb_net_connect_and_join(1u)) {
        spi_fill_rect_disp(18u, 88u, 124u, 20u, C_NAVY);
        spi_draw_str_P_disp(24u, 94u, PSTR("OFFLINE SOLO MODE"), C_YELLOW, C_NAVY, 1u);
        for (uint8_t f = 0u; f < 45u; f++) { UosAudioWaitFrame(); UosAudioService(); }
        wb_restore_full_canvas_from_shadow();
        wb_mark_all_dirty();
    } else {
        wb_draw_top_bar();
        wb_draw_bottom_bar();
    }

    wb_probe_mic();
#ifdef WB_AUTO_VOICE_OPEN
    g_voice_mode = VMODE_OPEN;
    g_ui_dirty = 1u;
#endif

    for (;;) {
        UosAudioWaitFrame();
        UosAudioService();
        g_frame++;

        /* Re-probe Port 2 UzeMic periodically if not yet detected */
        if (!g_mic_present && (g_frame & 127u) == 16u) {
            wb_probe_mic();
        }

        /* 1. Read SNES Mouse / Joypad input */
        uint16_t pad = 0u, pad_edge = 0u;
        uint8_t btn = 0u, btn_edge = 0u;
        wb_poll_input(&pad, &pad_edge, &btn, &btn_edge);

        /* 2. Dispatch UI / Canvas / Network Menu actions */
        if (g_menu_open) {
            wb_handle_menu_input(pad_edge, btn_edge);
            if (g_menu_open && g_menu_dirty) wb_draw_menu_modal();
        } else {
            wb_handle_canvas_input(pad_edge, btn, btn_edge);
        }

        /* 3. Service UzeMic Voice Uplink (Stream 2 / Loopback) */
        wb_service_voice_tx(pad);

        /* 4. Broadcast throttled cursor position (~12 Hz) when online */
        if (g_net_state == NET_ONLINE && g_room_id != 0u && (++g_cur_tx_div >= 5u)) {
            g_cur_tx_div = 0u;
            if (g_cur_y >= WB_CANVAS_Y && g_cur_y < WB_BOT_Y) {
                uint8_t cflags = (uint8_t)((btn & 1u) ? WB_CUR_DRAWING : 0u);
                if (g_voice_tx_active) cflags |= WB_CUR_TALKING;
                uint8_t cpkt[6] = {
                    WB_C_CURSOR, (uint8_t)g_cur_x, (uint8_t)(g_cur_y - WB_CANVAS_Y),
                    g_color, g_tool, cflags
                };
                (void)wb_umx_send(WB_STREAM_DRAW, WB_UMX_FLAG_UNREL, cpkt, sizeof(cpkt));
            }
        }

        /* 5. Poll incoming UMX1 whiteboard ops, snapshots, & mixed voice audio */
        wb_net_poll();

        /* 6. Stream dirty 4bpp rows via DIRTY_RLE -> SPI RAM shadow + display */
        wb_stream_dirty_budget();

        /* 7. Render non-destructive local & remote cursors */
        wb_update_cursors();
    }
    return 0;
}
