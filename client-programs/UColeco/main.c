/*
 * UColeco — ColecoVision (1982) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Architecture:
 *   - Zilog Z80A CPU @ 3.579545 MHz on ESP8266 / WebAssembly coprocessor
 *   - Z80 I/O port hooks (COPROC_IO_HOOK_FLAG_Z80_IO) in vmcc VM:
 *       * TMS9918A VDP ($BE/$BF) with 16 KiB VRAM -> native GPU
 *         COPROC_FB_OP_TMS9918 16-color packed 4bpp renderer (all 4 modes +
 *         32 sprites, 4/line limit, collision & 5th sprite flags, dirty lines)
 *       * TI SN76489 4-channel PSG ($E0-$FF) -> Coprocessor APU (3x PULSE +
 *         1x LFSR) streamed at 15,734 Hz via FAST16 4-bit ADPCM -> UNOS
 *         double-buffered HSync PCM audio!
 *       * Dual ColecoVision controllers ($80/$C0 mode, $FC/$FF read) mapped
 *         to SNES gamepad(s) + PS/2 keyboard (0-9, *, #, arrows, Z/X)
 *   - Custom 160x208 16-color 4bpp SPI-RAM video mode (exact 1,820 clks/line,
 *     authentic 16-color TMS9918A palette, 160x192 game + 16-line HUD bar)
 *   - Automatic SD COLECO.ROM loading with built-in clean-room OS7 BIOS
 *     fallback, plus 16-color SD cartridge browser for .ROM / .COL files!
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>
#include <spiram.h>

#include "uos_display.h"
#include "uos_spi.h"
#include "uos_audio.h"
#include "videoModeColeco/videoModeColeco.h"
#include "kernel/petitfatfs/pff.h"

#include "coproc/uzenet_coproc.h"
#include "coproc/un_coproc_avr.h"
#include "coproc/un_coproc_boot.h"
#include "coproc/un_pa7.h"

#include "coleco_io_vm_gen.h"
#include "coleco_assets.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Arena slot assignments (SLOT_VM_DATA must match coleco_io_vm.c!) */
#define SLOT_RAM       0u
#define SLOT_VM_DATA   1u
#define SLOT_VM_CODE   2u
#define SLOT_BIOS      3u
#define SLOT_CART      4u
#define SLOT_SNAP      5u  /* Wave 2 STATE_SNAP quick-save/load slot */

/* TMS9918A color indices for HUD & SD browser */
#define COL_BLACK      1u
#define COL_MGREEN     2u
#define COL_LGREEN     3u
#define COL_DBLUE      4u
#define COL_LBLUE      5u
#define COL_DRED       6u
#define COL_CYAN       7u
#define COL_MRED       8u
#define COL_DYELLOW   10u
#define COL_LYELLOW   11u
#define COL_MAGENTA   13u
#define COL_GRAY      14u
#define COL_WHITE     15u

#define COLECO_RX_CAP     640u  /* FRAME_SYNC response: audio + video batch + hdr */
#define COLECO_FRAME_CYC  59659ul
#define COLECO_MAX_ROMS   20u
#define COLECO_MAX_PUB    10u
#define COLECO_NET_CHUNK  192u
#define COLECO_CART_FLASH_OFF 0x00000ul

/* UzeNet Emulator Hub (uzenet-emunet) UMX1 server defaults */
#ifndef EMUNET_IP_0
#define EMUNET_IP_0     54u
#define EMUNET_IP_1     91u
#define EMUNET_IP_2     103u
#define EMUNET_IP_3     195u
#endif
#ifndef EMUNET_PORT
#define EMUNET_PORT     8448u
#endif
#define EMUNET_SID        0x55454D55ul /* "UEMU" */
#define UMX_SVC_EMUNET    0x09u
#define UMX_FLAG_UNREL    0x01u

#define EN_C_HELLO        0x01u
#define EN_C_LIST_ROMS    0x10u
#define EN_C_GET_ROM      0x11u
#define EN_C_GET_SYS_ROM  0x12u
#define EN_S_HELLO_OK     0x81u
#define EN_S_ROM_LIST     0x90u
#define EN_S_ROM_DATA     0x91u
#define EN_S_SYS_ROM_DATA 0x92u

#define TAB_SD            0u
#define TAB_PUBLIC        1u

/* Embedded UzeNet ROM identity so web emulator auto-routes /emunet/ws */
static const char k_uzenet_rom_id[] PROGMEM __attribute__((used)) = "UZROMID1UCOLECO1";

static const uint8_t hud_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State (compact for >1.6 KiB AVR stack headroom)
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[COLECO_RX_CAP];
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_video_off = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_has_wave2 = 0u;
static uint8_t      g_async_inflight = 0u;
static uint8_t      g_big_strip = 0u;
static uint8_t      g_snap_saved = 0u;
static uint8_t      g_hud_toast = 0u;
static uint8_t      g_hud_toast_tmr = 0u;
static uint16_t     g_arena_cart_cap = 16384u;
static uint8_t      g_use_flash_cart = 0u;
static uint16_t     g_cart_flash_page = 0u;
static uint8_t      g_has_sd_bios = 0u; /* 0=clean-room, 1=SD, 2=NET */
static uint8_t      g_cart_loaded = 0u;
static uint8_t      g_cart_lost = 0u;   /* load failed after the cart slot/flash was overwritten */
static uint8_t      g_init_err = 0u;
static uint8_t      g_dirty_strips[6];
static uint8_t      g_scan_strip = 0u;
static char         g_cart_name[13];

typedef struct {
    uint8_t  idx;
    uint32_t size;
    uint32_t crc32;
    char     name[13];
} pub_rom_t;

static uint8_t      g_menu_tab = TAB_SD;
static uint8_t      g_net_conn = 0u;
static uint8_t      g_net_sys_cnt = 0u;
static pub_rom_t    g_pub_roms[COLECO_MAX_PUB];
static uint8_t      g_pub_count = 0u;
static uint8_t      g_pub_sel = 0u;

/* Host -> VM 8-byte controller/flags block */
static uint8_t      g_host_in[8];
static uint8_t      g_kb_ps2_present = 0u;
static uint8_t      g_kb_is_up = 0u;
static uint8_t      g_kb_is_ext = 0u;
static uint8_t      g_kb_menu_req = 0u;
static uint8_t      g_kb_nav_press = 0u;  /* bit0=UP bit1=DN bit2=ENT bit3=ESC */
static uint8_t      g_kb_joy_mask = 0u;   /* bit0=U bit1=R bit2=D bit3=L bit6=F1 */
static uint8_t      g_kb_f2_down = 0u;    /* Right Fire (X key) */
static uint8_t      g_kb_kp_code = 0x0Fu; /* Active-low 4-bit Coleco keypad code */
static uint16_t     g_prev_joy0 = 0u;

/* FAST16 4-bit ADPCM decoder state (2:1 UART savings at 15,734 Hz) */
static uint8_t g_adpcm_state = 0u;
static uint8_t g_adpcm_accum = 0x80u;
static const uint8_t k_adpcm4_steps[16] PROGMEM = {
    1u, 2u, 3u, 4u, 6u, 9u, 13u, 18u, 25u, 35u, 49u, 68u, 88u, 106u, 120u, 127u
};
static const int8_t k_adpcm4_adj[8] PROGMEM = {
    -1, -1, -1, 0, 1, 2, 3, 4
};

/* Petit FatFs + ROM list */
static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;
static char    g_sd_names[COLECO_MAX_ROMS][13];
static uint8_t g_sd_count = 0u;
static uint8_t g_sd_sel = 0u;

/* =========================================================================
 * Low-level UART @ 9600 / 115200 / 1,789,772 bps + VBlank Guard
 * ========================================================================= */
static __attribute__((unused)) void cp_uart_9600(void) {
    UCSR0A = 0u; UBRR0H = 0u; UBRR0L = 185u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static __attribute__((unused)) void cp_uart_115200(void) {
    UCSR0A = _BV(U2X0); UBRR0H = 0u; UBRR0L = 30u;
    UCSR0B = _BV(RXEN0) | _BV(TXEN0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
}

static __attribute__((unused)) void cp_uart_1789k(void) {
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

static __attribute__((unused)) void cp_tx_drain(void) {
    while (!(UCSR0A & _BV(TXC0))) {}
}

static __attribute__((unused)) void cp_puts_P(const char *s) {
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

static __attribute__((unused)) uint8_t cp_wait_substr_P(const char *needle, uint32_t max_spins) {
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

static uint8_t cp_uart_safe_now(uint8_t need_long) {
    if (g_video_off) return 1u;
    if (uos_spi_video_request || uos_spi_video_active) return 0u;
    if (sync_phase != 3u) return 1u;
    if (sync_pulse <= 26u) return 1u;
    return need_long ? (uint8_t)(sync_pulse >= 242u) : (uint8_t)(sync_pulse >= 231u);
}

static void cp_wait_uart_safe(uint8_t need_long) {
    if (!g_cp_ready || g_video_off) return;
    while (!cp_uart_safe_now(need_long)) {}
}

static uint8_t cp_wait_rsp(uint8_t expect_op, uint8_t expect_seq) {
    uint8_t b;
    uint32_t idle = 0ul;
    uint32_t max_idle = g_cp_ready ? 120000ul : 600000ul;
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

static uint8_t cp_send_cmd_flags(uint8_t op, uint8_t flags, const void *pl, uint16_t len, uint8_t expect_rsp) {
    if (expect_rsp) cp_wait_uart_safe((uint8_t)(op == COPROC_CMD_CPU_STEP));
    uint8_t seq = cp_next_seq();
    ucp_avr_tx_frame(op, seq, flags, pl, len, cp_put, 0);
    if (!expect_rsp) return 1u;
    return cp_wait_rsp(expect_rsp, seq);
}

static uint8_t cp_send_cmd(uint8_t op, const void *pl, uint16_t len, uint8_t expect_rsp) {
    return cp_send_cmd_flags(op, COPROC_FLAG_NO_CRC, pl, len, expect_rsp);
}

static uint8_t cp_arena_load_stream(uint8_t slot_id, uint8_t buf_type, uint16_t total_bytes,
                                    uint16_t byte_offset, uint16_t chunk_len,
                                    const uint8_t *pgm_src, uint8_t fill_byte, uint8_t use_pgm) {
    cp_wait_uart_safe(0u);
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
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    for (uint8_t i = 0; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    for (uint16_t i = 0; i < chunk_len; i++) {
        cp_put(0, use_pgm ? pgm_read_byte(pgm_src + i) : fill_byte);
    }
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

static uint8_t cp_arena_load_ram(uint8_t slot_id, uint8_t buf_type, uint16_t total_bytes,
                                 uint16_t byte_offset, const uint8_t *src, uint16_t chunk_len,
                                 uint8_t no_ack) {
    if (!no_ack) cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + chunk_len);
    coproc_cmd_arena_load_t cmd = {
        .slot_id = slot_id, .buf_type = buf_type,
        .byte_offset = byte_offset, .total_bytes = total_bytes
    };
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_ARENA_LOAD, seq,
        (uint8_t)(COPROC_FLAG_NO_CRC | (no_ack ? COPROC_FLAG_NO_ACK : 0u)),
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    for (uint8_t i = 0; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    for (uint16_t i = 0; i < chunk_len; i++) cp_put(0, src[i]);
    if (no_ack) return 1u;
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

static uint8_t cp_flash_write_ram(uint32_t flash_off, const uint8_t *src, uint16_t len) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_flash_write_t) + len);
    coproc_cmd_flash_write_t cmd;
    cmd.flash_offset = flash_off;
    cmd.byte_len = len;
    cmd.reserved = 0u;
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_FLASH_WRITE, seq, COPROC_FLAG_NO_CRC,
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    for (uint8_t i = 0; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    for (uint16_t i = 0; i < len; i++) cp_put(0, src[i]);
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *p, uint16_t n) {
    for (uint16_t i = 0u; i < n; i++) {
        crc ^= p[i];
        for (uint8_t b = 0u; b < 8u; b++) {
            crc = (crc & 1ul) ? ((crc >> 1) ^ 0xEDB88320ul) : (crc >> 1);
        }
    }
    return crc;
}

static uint8_t cp_flash_slot_open(uint32_t byte_len, uint32_t crc32,
                                  uint32_t *out_off, uint8_t *out_status) {
    coproc_cmd_flash_slot_t req;
    memset(&req, 0, sizeof(req));
    req.op = COPROC_FSLOT_OP_OPEN;
    req.tag[0] = 'U'; req.tag[1] = 'C'; req.tag[2] = 'O'; req.tag[3] = 'L';
    req.tag[4] = 'E'; req.tag[5] = 'C'; req.tag[6] = 'O'; req.tag[7] = '1';
    req.byte_len = byte_len;
    req.crc32 = crc32;
    if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT) ||
        g_rx.hdr.length < sizeof(coproc_rsp_flash_slot_t)) {
        /* Legacy firmware fallback */
        *out_off = COLECO_CART_FLASH_OFF;
        *out_status = COPROC_FSLOT_ST_MISS;
        return 1u;
    }
    coproc_rsp_flash_slot_t rsp;
    memcpy(&rsp, ucp_avr_rx_payload(&g_rx), sizeof(rsp));
    if (rsp.status != COPROC_FSLOT_ST_HIT && rsp.status != COPROC_FSLOT_ST_MISS) return 0u;
    *out_off = rsp.flash_offset;
    *out_status = rsp.status;
    return 1u;
}

static void cp_flash_slot_commit(uint32_t byte_len, uint32_t crc32) {
    coproc_cmd_flash_slot_t req;
    memset(&req, 0, sizeof(req));
    req.op = COPROC_FSLOT_OP_COMMIT;
    req.tag[0] = 'U'; req.tag[1] = 'C'; req.tag[2] = 'O'; req.tag[3] = 'L';
    req.tag[4] = 'E'; req.tag[5] = 'C'; req.tag[6] = 'O'; req.tag[7] = '1';
    req.byte_len = byte_len;
    req.crc32 = crc32;
    (void)cp_send_cmd(COPROC_CMD_FLASH_SLOT, &req, sizeof(req), COPROC_RSP_FLASH_SLOT);
}

/* =========================================================================
 * SPI RAM 4bpp 16-Color Drawing Helpers (160x208 = 80 B/row in Bank 0)
 * ========================================================================= */
static void fb_clear_region(uint16_t y0, uint16_t y1, uint8_t col) {
    uint8_t c = (uint8_t)(col & 0x0Fu);
    uint8_t fill = (uint8_t)((c << 4) | c);
    memset(g_row_buf, fill, COLECO_FB_STRIDE);
    for (uint16_t y = y0; y < y1; y++) {
        UosSpiWrite(0u, (uint16_t)(y * COLECO_FB_STRIDE), g_row_buf, COLECO_FB_STRIDE);
    }
}

static void fb_hline(uint16_t y, uint8_t col) {
    uint8_t c = (uint8_t)(col & 0x0Fu);
    memset(g_row_buf, (uint8_t)((c << 4) | c), COLECO_FB_STRIDE);
    UosSpiWrite(0u, (uint16_t)(y * COLECO_FB_STRIDE), g_row_buf, COLECO_FB_STRIDE);
}

static void fb_draw_str_impl(uint16_t px, uint16_t py, const char *s, uint8_t is_pgm, uint8_t fg, uint8_t bg) {
    uint8_t len = 0u;
    while (len < 27u) {
        char c = is_pgm ? (char)pgm_read_byte(s + len) : s[len];
        if (!c) break;
        len++;
    }
    fg &= 0x0Fu;
    bg &= 0x0Fu;
    for (uint8_t r = 0u; r < 7u; r++) {
        uint16_t row_addr = (uint16_t)((py + r) * COLECO_FB_STRIDE);
        UosSpiRead(0u, row_addr, g_row_buf, COLECO_FB_STRIDE);
        uint16_t x = px;
        for (uint8_t ci = 0u; ci < len; ci++) {
            uint8_t ch = is_pgm ? pgm_read_byte(s + ci) : (uint8_t)s[ci];
            if (ch < 32u || ch > 126u) ch = 32u;
            uint8_t gi = (uint8_t)(ch - 32u);
            for (uint8_t gx = 0u; gx < 6u; gx++, x++) {
                if (x >= COLECO_FB_W) break;
                uint8_t on = (gx < 5u) ? ((pgm_read_byte(&hud_font5x7[gi][gx]) >> r) & 1u) : 0u;
                uint8_t col = on ? fg : bg;
                uint8_t bi = (uint8_t)(x >> 1);
                if (x & 1u) g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0xF0u) | col);
                else        g_row_buf[bi] = (uint8_t)((g_row_buf[bi] & 0x0Fu) | (col << 4));
            }
        }
        UosSpiWrite(0u, row_addr, g_row_buf, COLECO_FB_STRIDE);
    }
}

static void fb_draw_str(uint16_t px, uint16_t py, const char *s, uint8_t fg, uint8_t bg) {
    fb_draw_str_impl(px, py, s, 0u, fg, bg);
}

static void fb_draw_str_P(uint16_t px, uint16_t py, const char *s, uint8_t fg, uint8_t bg) {
    fb_draw_str_impl(px, py, s, 1u, fg, bg);
}

static void draw_hud_bar(void) {
    fb_clear_region(COLECO_HUD_Y, COLECO_FB_H, COL_DBLUE);
    fb_hline(COLECO_HUD_Y, COL_CYAN);
    fb_draw_str_P(2u, COLECO_HUD_Y + 5u, PSTR("COLECO "), COL_LYELLOW, COL_DBLUE);
    if (g_cart_loaded && g_cart_name[0]) {
        fb_draw_str(44u, COLECO_HUD_Y + 5u, g_cart_name, COL_WHITE, COL_DBLUE);
    } else {
        fb_draw_str_P(44u, COLECO_HUD_Y + 5u, PSTR("NO CART"), COL_GRAY, COL_DBLUE);
    }
    if (g_hud_toast == 1u)      fb_draw_str_P(116u, COLECO_HUD_Y + 5u, PSTR("SAVED!"), COL_LYELLOW, COL_DBLUE);
    else if (g_hud_toast == 2u) fb_draw_str_P(116u, COLECO_HUD_Y + 5u, PSTR("LOADED"), COL_CYAN, COL_DBLUE);
    else                        fb_draw_str_P(116u, COLECO_HUD_Y + 5u, PSTR("SEL:SD"), COL_LGREEN, COL_DBLUE);
}

/* =========================================================================
 * Coprocessor Audio Callback for UNOS Double-Buffered HSync Mixer (15,734 Hz)
 * FAST16 4-bit ADPCM (131 B/frame = 0.73 ms @ 1.79 Mbps)
 * ========================================================================= */
static uint8_t adpcm4_decode_nib(uint8_t code) {
    uint8_t step = pgm_read_byte(&k_adpcm4_steps[g_adpcm_state & 15u]);
    uint8_t mag = (uint8_t)(code & 7u);
    uint16_t prod = (uint16_t)((uint8_t)(mag * 2u + 1u)) * (uint16_t)step;
    uint8_t delta = (uint8_t)((prod + 4u) >> 3);
    if (delta == 0u) delta = 1u;
    else if (delta > 127u) delta = 127u;
    if (code & 8u) g_adpcm_accum = (uint8_t)(g_adpcm_accum - delta);
    else           g_adpcm_accum = (uint8_t)(g_adpcm_accum + delta);
    int8_t ns = (int8_t)(g_adpcm_state & 15u) + (int8_t)pgm_read_byte(&k_adpcm4_adj[mag]);
    if (ns < 0) ns = 0;
    else if (ns > 15) ns = 15;
    g_adpcm_state = (uint8_t)ns;
    return g_adpcm_accum;
}

static void adpcm4_decode_buf(volatile uint8_t *dst, uint16_t samples,
                              const uint8_t *enc, uint16_t avail) {
    uint16_t out = 0u;
    for (uint16_t i = 0u; i < avail && out < samples; i++) {
        uint8_t b = enc[i];
        dst[out++] = adpcm4_decode_nib((uint8_t)(b & 0x0Fu));
        if (out < samples) dst[out++] = adpcm4_decode_nib((uint8_t)(b >> 4));
    }
    while (out < samples) dst[out++] = 128u;
}

void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples) {
    if (!g_cp_ready || !g_apu_ready || !g_cart_loaded) {
        for (uint16_t i = 0; i < samples; i++) dst[i] = 128u;
        return;
    }
    coproc_cmd_apu_render_t ren;
    ren.sample_count = samples;
    ren.out_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ren.flags = 0u;
    if (!cp_send_cmd(COPROC_CMD_APU_RENDER, &ren, sizeof(ren), COPROC_RSP_APU_PCM)) {
        for (uint16_t i = 0; i < samples; i++) dst[i] = 128u;
        return;
    }
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    uint16_t plen = g_rx.hdr.length;
    if (plen <= sizeof(coproc_rsp_apu_pcm_t)) {
        for (uint16_t i = 0; i < samples; i++) dst[i] = 128u;
        return;
    }
    adpcm4_decode_buf(dst, samples, pl + sizeof(coproc_rsp_apu_pcm_t),
                      (uint16_t)(plen - sizeof(coproc_rsp_apu_pcm_t)));
}

/* =========================================================================
 * PS/2 Keyboard + SNES Gamepad -> ColecoVision Controller Mapping
 * ========================================================================= */
#define PS2_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")
#define PS2_WAIT_100NS() asm volatile("lpm\n\t")

static void ps2_start(void) {
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for (uint8_t i = 0; i < 5u; i++) PS2_WAIT_200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    for (uint8_t i = 0; i < 5u; i++) PS2_WAIT_200NS();
}

static uint8_t ps2_xfer(uint8_t cmd) {
    uint8_t data = 0u;
    for (uint8_t i = 0; i < 8u; i++) {
        data <<= 1;
        if (cmd & 0x80u) JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
        else             JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
        cmd <<= 1;
        PS2_WAIT_100NS();
        if (JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN)) data |= 1u;
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    }
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    return data;
}

static void kb_init(void) {
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    ps2_start();
    (void)ps2_xfer(0x02u);
    for (uint8_t i = 0; i < 4u; i++) PS2_WAIT_200NS();
    uint8_t id = ps2_xfer(0x01u);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    g_kb_ps2_present = (id == 0xCCu) ? 1u : 0u;
}

/* Map PS/2 key -> ColecoVision active-low 4-bit keypad code (0x0F = none) */
static uint8_t ps2_to_coleco_kp(uint8_t sc) {
    switch (sc) {
        case 0x16u: return 0x0Du; /* 1 */
        case 0x1Eu: return 0x07u; /* 2 */
        case 0x26u: return 0x0Cu; /* 3 */
        case 0x25u: return 0x02u; /* 4 */
        case 0x2Eu: return 0x03u; /* 5 */
        case 0x36u: return 0x0Eu; /* 6 */
        case 0x3Du: return 0x05u; /* 7 */
        case 0x3Eu: return 0x01u; /* 8 */
        case 0x46u: return 0x0Bu; /* 9 */
        case 0x45u: return 0x0Au; /* 0 */
        case 0x4Eu: return 0x09u; /* - => * */
        case 0x55u: return 0x06u; /* = => # */
        default:    return 0xFFu;
    }
}

static void kb_poll_ps2(void) {
    if (!g_kb_ps2_present) return;
    for (uint8_t limit = 0u; limit < 12u; limit++) {
        ps2_start();
        uint8_t sc = ps2_xfer(0x00u);
        (void)ps2_xfer(0x01u);
        JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
        JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
        if (sc == 0u || sc == 0xFFu) break;
        if (sc == 0xF0u) { g_kb_is_up = 1u; continue; }
        if (sc == 0xE0u) { g_kb_is_ext = 1u; continue; }
        uint8_t down = g_kb_is_up ? 0u : 1u;
        uint8_t ext = g_kb_is_ext;
        g_kb_is_up = 0u;
        g_kb_is_ext = 0u;

        if (!ext && (sc == 0x07u || sc == 0x0Du)) { /* F12 / Tab */
            if (down) g_kb_menu_req = 1u;
            continue;
        }
        if (down) {
            if (ext && sc == 0x75u)  g_kb_nav_press |= 0x01u; /* Up */
            if (ext && sc == 0x72u)  g_kb_nav_press |= 0x02u; /* Down */
            if (!ext && sc == 0x5Au) g_kb_nav_press |= 0x04u; /* Enter */
            if (!ext && sc == 0x76u) g_kb_nav_press |= 0x08u; /* Esc */
            if (ext && sc == 0x6Bu)  g_kb_nav_press |= 0x10u; /* Left */
            if (ext && sc == 0x74u)  g_kb_nav_press |= 0x20u; /* Right */
        }
        uint8_t bit = 0u;
        if ((ext && sc == 0x75u) || (!ext && sc == 0x1Du)) bit = 0x01u; /* Up / W */
        else if ((ext && sc == 0x74u) || (!ext && sc == 0x23u)) bit = 0x02u; /* Right / D */
        else if ((ext && sc == 0x72u) || (!ext && sc == 0x1Bu)) bit = 0x04u; /* Down / S */
        else if ((ext && sc == 0x6Bu) || (!ext && sc == 0x1Cu)) bit = 0x08u; /* Left / A */
        else if (!ext && (sc == 0x1Au || sc == 0x29u)) bit = 0x40u; /* Z / Space -> Fire 1 */
        if (bit) {
            if (down) g_kb_joy_mask |= bit;
            else      g_kb_joy_mask &= (uint8_t)~bit;
            continue;
        }
        if (!ext && sc == 0x22u) { /* X -> Fire 2 */
            g_kb_f2_down = down;
            continue;
        }
        if (!ext) {
            uint8_t kp = ps2_to_coleco_kp(sc);
            if (kp != 0xFFu) {
                if (down) g_kb_kp_code = kp;
                else if (g_kb_kp_code == kp) g_kb_kp_code = 0x0Fu;
            }
        }
    }
}

static uint16_t poll_joypad_port(uint8_t port) {
    if (port == 0u) ReadControllers();
    return ReadJoypad(port);
}

static void encode_coleco_pad(uint16_t btn, uint8_t kb_joy, uint8_t kb_f2, uint8_t kb_kp,
                              uint8_t *out_joy, uint8_t *out_key) {
    uint8_t j = 0xFFu;
    uint8_t pressed_j = kb_joy;
    if (btn & BTN_UP)    pressed_j |= 0x01u;
    if (btn & BTN_RIGHT) pressed_j |= 0x02u;
    if (btn & BTN_DOWN)  pressed_j |= 0x04u;
    if (btn & BTN_LEFT)  pressed_j |= 0x08u;
    if (btn & BTN_A)     pressed_j |= 0x40u;
    j &= (uint8_t)~pressed_j;

    uint8_t kp = kb_kp;
    if (kp == 0x0Fu) {
        if (btn & BTN_START) kp = 0x0Du; /* Keypad 1 */
        else if (btn & BTN_X) kp = 0x07u; /* Keypad 2 */
        else if (btn & BTN_Y) kp = 0x0Cu; /* Keypad 3 */
        else if (btn & BTN_SL) kp = 0x09u; /* Keypad * */
        else if (btn & BTN_SR) kp = 0x06u; /* Keypad # */
    }
    uint8_t k = (uint8_t)(0xF0u | (kp & 0x0Fu));
    if ((btn & BTN_B) || kb_f2) k &= (uint8_t)~0x40u; /* Right Fire */

    *out_joy = j;
    *out_key = k;
}

/* =========================================================================
 * Safe SD Card Access (Arbitrated with SPI-RAM Video)
 * ========================================================================= */
static void spi_restore_fast(void) {
    PORTD |= _BV(PD6); /* SD CS high */
    PORTA |= _BV(PA4); /* SPI RAM CS high */
    SPCR = _BV(MSTR) | _BV(SPE);
    SPSR = _BV(SPI2X);
}

static uint8_t sd_mount_safe(void) {
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_mount(&g_fs);
    spi_restore_fast();
    SREG = sreg;
    g_sd_ok = (fr == FR_OK) ? 1u : 0u;
    return g_sd_ok;
}

static uint8_t has_coleco_ext(const char *name) {
    /* Exclude COLECO.ROM (BIOS) from cartridge list */
    if (strcmp_P(name, PSTR("COLECO.ROM")) == 0) return 0u;
    const char *dot = strchr(name, '.');
    if (!dot) return 0u;
    return (strcmp_P(dot, PSTR(".ROM")) == 0 || strcmp_P(dot, PSTR(".COL")) == 0) ? 1u : 0u;
}

static void sd_scan_roms(void) {
    g_sd_count = 0u;
    if (!g_sd_ok) return;
    DIR dir;
    FILINFO fno;
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_opendir(&dir, "");
    spi_restore_fast();
    SREG = sreg;
    if (fr != FR_OK) return;

    while (g_sd_count < COLECO_MAX_ROMS) {
        UosSpiWaitSafe();
        sreg = SREG;
        cli();
        PORTA |= _BV(PA4);
        fr = pf_readdir(&dir, &fno);
        spi_restore_fast();
        SREG = sreg;
        if (fr != FR_OK || fno.fname[0] == 0) break;
        if (fno.fattrib & AM_DIR) continue;
        if (!has_coleco_ext(fno.fname)) continue;
        strncpy(g_sd_names[g_sd_count], fno.fname, 12u);
        g_sd_names[g_sd_count][12] = 0;
        g_sd_count++;
    }
    if (g_sd_sel >= g_sd_count) g_sd_sel = 0u;
}

static uint8_t sd_load_file_to_arena(const char *path, uint8_t slot_id, uint16_t slot_total, uint16_t max_bytes) {
    if (!g_sd_ok) return 0u;
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_open(path);
    spi_restore_fast();
    SREG = sreg;
    if (fr != FR_OK) return 0u;

    uint16_t off = 0u;
    while (off < max_bytes) {
        UINT br = 0u;
        uint16_t want = (uint16_t)(max_bytes - off);
        if (want > 256u) want = 256u;
        UosSpiWaitSafe();
        sreg = SREG;
        cli();
        PORTA |= _BV(PA4);
        fr = pf_read(g_rx_buf, want, &br);
        spi_restore_fast();
        SREG = sreg;
        if (fr != FR_OK || br == 0u) break;
        if (!cp_arena_load_ram(slot_id, COPROC_BUF_RAW, slot_total, off, g_rx_buf, (uint16_t)br, 0u)) {
            return 0u;
        }
        off = (uint16_t)(off + br);
    }
    return (off > 0u) ? 1u : 0u;
}

static uint8_t sd_read_file_to_spiram(const char *path, uint32_t *out_size, uint32_t *out_crc) {
    if (!g_sd_ok) return 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    PORTA |= _BV(PA4);
    FRESULT fr = pf_open(path);
    spi_restore_fast();
    if (fr != FR_OK) {
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        g_video_off = 0u;
        return 0u;
    }

    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t rd_err = 0u;
    while (off < 32768ul) {
        UINT br = 0u;
        uint16_t want = (32768ul - off > 256ul) ? 256u : (uint16_t)(32768ul - off);
        PORTA |= _BV(PA4);
        fr = pf_read(g_rx_buf, want, &br);
        spi_restore_fast();
        if (fr != FR_OK) { rd_err = 1u; break; }
        if (br == 0u) break;
        UosSpiWrite(1u, (uint16_t)off, g_rx_buf, br);
        crc = crc32_update(crc, g_rx_buf, (uint16_t)br);
        off += br;
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    if (off == 0ul || rd_err) return 0u; /* SD read error: don't boot a truncated image */
    *out_size = off;
    *out_crc = ~crc;
    return 1u;
}

/* =========================================================================
 * Coprocessor Session + ColecoVision Machine Initialization
 * ========================================================================= */
static uint8_t coleco_install_mem_map(void) {
    struct {
        coproc_cmd_cpu_mem_map_t h;
        coproc_mem_region_t      r[16];
    } mm;
    memset(&mm, 0, sizeof(mm));
    mm.h.enabled = 1u;
    mm.h.first_page = 0u;
    mm.h.page_count = 16u;
    for (uint8_t p = 0u; p < 16u; p++) {
        mm.r[p].kind = COPROC_MAP_UNMAPPED;
        mm.r[p].fill_byte = 0xFFu;
    }
    /* $0000-$1FFF: 8 KiB ColecoVision OS7 BIOS */
    mm.r[0].kind = COPROC_MAP_ARENA_RO; mm.r[0].slot_id = SLOT_BIOS; mm.r[0].slot_off = 0x0000u;
    mm.r[1].kind = COPROC_MAP_ARENA_RO; mm.r[1].slot_id = SLOT_BIOS; mm.r[1].slot_off = 0x1000u;

    /* $4000: Read-only 8-byte host_status alias for AVR CPU_MEM_IO polling */
    mm.r[4].kind = COPROC_MAP_ARENA_RO;
    mm.r[4].slot_id = SLOT_VM_DATA;
    mm.r[4].slot_off = COLECO_IO_VM_host_status;
    mm.r[4].limit_bytes = 8u;

    /* $6000-$7FFF: ColecoVision RAM (4 KiB slot mirrored at $6000 & $7000) */
    mm.r[6].kind = COPROC_MAP_ARENA_RW; mm.r[6].slot_id = SLOT_RAM; mm.r[6].slot_off = 0x0000u;
    mm.r[7].kind = COPROC_MAP_ARENA_RW; mm.r[7].slot_id = SLOT_RAM; mm.r[7].slot_off = 0x0000u;

    /* $8000-$FFFF: up to 32 KiB Cartridge ROM (Arena RO for <=16K on 64K, Flash-Slot RO otherwise) */
    for (uint8_t p = 0u; p < 8u; p++) {
        if (g_use_flash_cart) {
            mm.r[8u + p].kind = COPROC_MAP_FLASH_RO;
            mm.r[8u + p].slot_id = 0u;
            mm.r[8u + p].slot_off = (uint16_t)(g_cart_flash_page + p);
        } else {
            uint16_t off = (uint16_t)p * 4096u;
            if (off < g_arena_cart_cap) {
                mm.r[8u + p].kind = COPROC_MAP_ARENA_RO;
                mm.r[8u + p].slot_id = SLOT_CART;
                mm.r[8u + p].slot_off = off;
            }
        }
    }
    return cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK);
}

static void coleco_drain_async(void) {
    if (!g_async_inflight) return;
    g_async_inflight = 0u;
    (void)cp_send_cmd(COPROC_CMD_ASYNC_POLL, 0, 0u, COPROC_RSP_CPU_RESULT);
}

static uint8_t coleco_reset_machine(void) {
    coleco_drain_async();
    g_snap_saved = 0u;
    /* Clear 4 KiB Coleco RAM + 16,896 B VM_DATA (VRAM + VDP/PSG state) */
    for (uint16_t off = 0u; off < 4096u; off += 1024u) {
        if (!cp_arena_load_stream(SLOT_RAM, COPROC_BUF_RAW, 4096u, off, 1024u, 0, 0x00u, 0u)) return 0u;
    }
    for (uint16_t off = 0u; off < COLECO_IO_VM_DATA_BYTES; off += 1024u) {
        uint16_t chunk = (uint16_t)(COLECO_IO_VM_DATA_BYTES - off);
        if (chunk > 1024u) chunk = 1024u;
        if (!cp_arena_load_stream(SLOT_VM_DATA, COPROC_BUF_RAW, COLECO_IO_VM_DATA_BYTES,
                                  off, chunk, 0, 0x00u, 0u)) return 0u;
    }

    /* Reset Z80 CPU at $0000 BEFORE IO_HOOK INIT_TICK */
    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_Z80;
        cc.mem_slot = SLOT_RAM;
        cc.init_pc = 0x0000u;
        cc.init_sp = 0x73B9u;
        cc.flags = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    /* Install Z80 I/O port hook ($00-$FF) and run KIND_INIT (arms 60 Hz TICK + APU voices) */
    {
        coproc_cmd_cpu_io_hook_t ih;
        ih.mode = COPROC_IO_HOOK_VM;
        ih.flags = COPROC_IO_HOOK_FLAG_Z80_IO | COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo = 0x0000u;
        ih.io_hi = 0x00FFu;
        ih.code_slot = SLOT_VM_CODE;
        ih.data_slot = SLOT_VM_DATA;
        ih.entry_pc = COLECO_IO_VM_ENTRY_main;
        ih.stack_top = COLECO_IO_VM_STACK_TOP;
        ih.mbox_off = COLECO_IO_VM_io_mbox;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    g_adpcm_state = 0u;
    g_adpcm_accum = 0x80u;
    g_host_in[0] = 0xFFu;
    g_host_in[1] = 0xFFu;
    g_host_in[2] = 0xFFu;
    g_host_in[3] = 0xFFu;
    g_host_in[4] = 1u; /* force full TMS9918A redraw on frame 1 */
    memset(g_dirty_strips, 0xFFu, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    return 1u;
}


static uint8_t coleco_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, COLECO_RX_CAP);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 20u, 64u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br;
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        return 0u;
    }
    g_arena_cart_cap = (pong.arena_cap >= 61440ul) ? 16384u : 0u;
    g_use_flash_cart = (g_arena_cart_cap == 0u) ? 1u : 0u;

    /* Pause active scanout briefly during bulk slot upload */
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;

    /* 1. Allocate SLOT_RAM (4 KiB) + SLOT_VM_DATA (16,896 B) */
    for (uint16_t off = 0u; off < 4096u; off += 1024u) {
        if (!cp_arena_load_stream(SLOT_RAM, COPROC_BUF_RAW, 4096u, off, 1024u, 0, 0x00u, 0u)) { g_init_err = 4u; return 0u; }
    }
    for (uint16_t off = 0u; off < COLECO_IO_VM_DATA_BYTES; off += 1024u) {
        uint16_t chunk = (uint16_t)(COLECO_IO_VM_DATA_BYTES - off);
        if (chunk > 1024u) chunk = 1024u;
        if (!cp_arena_load_stream(SLOT_VM_DATA, COPROC_BUF_RAW, COLECO_IO_VM_DATA_BYTES,
                                  off, chunk, 0, 0x00u, 0u)) { g_init_err = 5u; return 0u; }
    }

    /* 2. Upload SLOT_VM_CODE (2,852 B) */
    for (uint16_t off = 0u; off < COLECO_IO_VM_CODE_BYTES; off += 512u) {
        uint16_t chunk = (uint16_t)(COLECO_IO_VM_CODE_BYTES - off);
        if (chunk > 512u) chunk = 512u;
        if (!cp_arena_load_stream(SLOT_VM_CODE, COPROC_BUF_VM_CODE, COLECO_IO_VM_CODE_BYTES,
                                  off, chunk, coleco_io_vm_code + off, 0u, 1u)) { g_init_err = 6u; return 0u; }
    }

    /* 3. Upload SLOT_BIOS (8 KiB: COLECO.ROM from SD if present, else clean-room OS7) */
    for (uint16_t off = 0u; off < 8192u; off += 1024u) {
        if (!cp_arena_load_stream(SLOT_BIOS, COPROC_BUF_RAW, 8192u, off, 1024u, 0, 0x00u, 0u)) { g_init_err = 7u; return 0u; }
    }
    g_has_sd_bios = 0u;
    if (g_sd_ok && sd_load_file_to_arena("COLECO.ROM", SLOT_BIOS, 8192u, 8192u)) {
        g_has_sd_bios = 1u;
    } else {
        for (uint8_t ci = 0u; ci < COLECO_BIOS_CHUNK_COUNT; ci++) {
            uint16_t addr = pgm_read_word(&coleco_bios_chunks[ci].addr);
            uint16_t len  = pgm_read_word(&coleco_bios_chunks[ci].len);
            uint16_t doff = pgm_read_word(&coleco_bios_chunks[ci].data_off);
            uint16_t pos = 0u;
            while (pos < len) {
                uint16_t ch = (uint16_t)(len - pos);
                if (ch > 512u) ch = 512u;
                if (!cp_arena_load_stream(SLOT_BIOS, COPROC_BUF_RAW, 8192u,
                                          (uint16_t)(addr + pos), ch,
                                          coleco_bios_blob + doff + pos, 0u, 1u)) { g_init_err = 8u; return 0u; }
                pos = (uint16_t)(pos + ch);
            }
        }
    }

    /* 4. Note: SLOT_CART is allocated on demand (<=16K on 64K arena; >16K uses FLASH_SLOT
     *    so >=16 KiB arena always remains free for Wave 2 STATE_SNAP quick-save!) */

    /* 5. Configure Coprocessor GPU: 160x192 packed 4bpp 16-color (15,360 B) */
    {
        coproc_cmd_fb_config_t fc;
        memset(&fc, 0, sizeof(fc));
        fc.width = COLECO_FB_W;
        fc.height = COLECO_GAME_H;
        fc.out_fmt = COPROC_FMT_4BPP;
        fc.clear_color = COL_BLACK;
        fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
        if (!cp_send_cmd(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc), COPROC_RSP_ACK)) { g_init_err = 10u; return 0u; }
    }

    /* 6. Install Z80 16-page sparse memory map */
    if (!coleco_install_mem_map()) { g_init_err = 11u; return 0u; }

    /* 7. Configure Coprocessor APU (4 voices: 3x PULSE + 1x LFSR for SN76489 PSG) */
    g_apu_ready = 0u;
    {
        coproc_cmd_apu_config_t ac;
        memset(&ac, 0, sizeof(ac));
        ac.num_voices = 4u;
        ac.out_rate = 15734u;
        ac.out_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        ac.master_vol = 255u;
        ac.flags = COPROC_APU_FLAG_SOFT_CLIP;
        ac.filt_mode = COPROC_APU_FILT_LP1_HP1;
        ac.lp_alpha = 210u;
        ac.hp_alpha = 250u;
        if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) {
            g_apu_ready = 1u;
        }
    }

    /* 8. Probe Wave 2 firmware (FRAME_SYNC + STATE_SNAP); falls back cleanly to Wave 1 */
    {
        coproc_cmd_frame_sync_t probe;
        memset(&probe, 0, sizeof(probe));
        probe.strip_lines = 4u;
        probe.pack_mode   = COPROC_FB_PACK_DIRTY_RLE;
        probe.max_bytes   = 64u;
        g_has_wave2 = cp_send_cmd(COPROC_CMD_FRAME_SYNC, &probe, sizeof(probe), COPROC_RSP_FRAME_SYNC) ? 1u : 0u;
    }

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    g_cp_ready = 1u;
    return 1u;
}

static uint8_t coleco_load_cart_from_spiram(uint32_t fsize, uint32_t fcrc, const char *filename);

static uint8_t coleco_load_cart_from_sd(const char *filename) {
    if (!g_cp_ready || !g_sd_ok) return 0u;
    uint32_t fsize = 0ul, fcrc = 0ul;
    if (!sd_read_file_to_spiram(filename, &fsize, &fcrc)) return 0u;
    return coleco_load_cart_from_spiram(fsize, fcrc, filename);
}

/* =========================================================================
 * GPU Packed 4bpp DIRTY_RLE -> Uzebox SPI RAM Bank 0 Streaming
 * ========================================================================= */
static void coleco_decode_batch_strips(const uint8_t *pl, uint16_t plen,
                                       uint8_t strips_sent, uint8_t strip_lines) {
    uint16_t pos = 0u;
    uint16_t mbytes = (uint16_t)((strip_lines + 7u) >> 3);
    for (uint8_t si = 0u; si < strips_sent && pos + 4u <= plen; si++) {
        uint8_t sidx = pl[pos];
        uint8_t lc   = pl[pos + 1u];
        uint16_t slen = (uint16_t)pl[pos + 2u] | ((uint16_t)pl[pos + 3u] << 8);
        pos = (uint16_t)(pos + 4u);
        uint16_t next_pos = (uint16_t)(pos + slen);
        if (next_pos > plen) break;
        if (lc > strip_lines) lc = strip_lines;
        if (pos + mbytes > next_pos) { pos = next_pos; continue; }
        const uint8_t *dmask = pl + pos;
        uint16_t sp = (uint16_t)(pos + mbytes);
        uint16_t y0 = (uint16_t)sidx * (uint16_t)strip_lines;
        for (uint8_t i = 0u; i < lc; i++) {
            if (!(dmask[i >> 3] & (uint8_t)(1u << (i & 7u)))) continue;
            uint8_t out_x = 0u;
            while (sp < next_pos) {
                uint8_t ctrl = pl[sp++];
                if (ctrl == COPROC_RLE_EOL) break;
                if (ctrl & 0x80u) {
                    uint8_t run = (uint8_t)(ctrl & 0x7Fu);
                    if (sp >= next_pos) break;
                    uint8_t v = pl[sp++];
                    while (run-- && out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = v;
                } else {
                    uint8_t lit = ctrl;
                    while (lit-- && sp < next_pos) {
                        uint8_t v = pl[sp++];
                        if (out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = v;
                    }
                }
            }
            while (out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = 0u;
            if (y0 + i < COLECO_GAME_H) {
                uint16_t dst_addr = (uint16_t)((uint16_t)(y0 + i) * COLECO_FB_STRIDE);
                UosSpiWrite(0u, dst_addr, g_row_buf, COLECO_FB_STRIDE);
            }
        }
        pos = next_pos;
    }
}

static void coleco_fire_next_frame(void) {
    (void)cp_arena_load_ram(SLOT_VM_DATA, COPROC_BUF_RAW, COLECO_IO_VM_DATA_BYTES,
                            COLECO_IO_VM_host_in, g_host_in, 8u, 1u);
    g_host_in[4] = 0u;
    coproc_cmd_cpu_step_t st;
    st.cycle_budget = COLECO_FRAME_CYC;
    st.out_offset = 0u;
    st.out_bytes = 0u;
    uint8_t seq = cp_next_seq();
    ucp_avr_tx_frame(COPROC_CMD_CPU_STEP, seq,
                     (uint8_t)(COPROC_FLAG_NO_CRC | COPROC_FLAG_DEFER_RSP),
                     &st, sizeof(st), cp_put, 0);
    g_async_inflight = 1u;
}

static void coleco_vblank_exchange(void) {
    uint8_t has_force = (uint8_t)(g_dirty_strips[0] | g_dirty_strips[1] | g_dirty_strips[2] |
                                  g_dirty_strips[3] | g_dirty_strips[4] | g_dirty_strips[5]);
    if (g_has_wave2) {
        volatile uint8_t *abank = UosAudioBeginExternalFill();
        coproc_cmd_frame_sync_t fs;
        memset(&fs, 0, sizeof(fs));
        fs.audio_samples = UOS_AUDIO_BANK_SAMPLES;
        fs.audio_fmt     = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
        fs.strip_lines   = 4u;
        fs.pack_mode     = COPROC_FB_PACK_DIRTY_RLE;
        fs.start_strip   = g_scan_strip;
        fs.max_bytes     = g_big_strip ? 528u : 256u;
        fs.flags         = has_force ? 0u : COPROC_FSYNC_AUTO_DIRTY;
        if (g_async_inflight) fs.flags |= COPROC_FSYNC_INCLUDE_ASYNC;
        if (abank && g_apu_ready) fs.flags |= COPROC_FSYNC_INCLUDE_AUDIO;
        if (has_force) memcpy(fs.dirty_mask, g_dirty_strips, 6u);

        uint8_t got_sync = cp_send_cmd(COPROC_CMD_FRAME_SYNC, &fs, sizeof(fs), COPROC_RSP_FRAME_SYNC);
        uint16_t plen = got_sync ? g_rx.hdr.length : 0u;

        if (got_sync) g_async_inflight = 0u;
        coleco_fire_next_frame();

        if (got_sync && plen >= sizeof(coproc_rsp_frame_sync_t)) {
            const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
            coproc_rsp_frame_sync_t rsp;
            memcpy(&rsp, pl, sizeof(rsp));
            uint16_t off = (uint16_t)(sizeof(rsp) + rsp.async_bytes);
            if (abank && rsp.audio_bytes > 0u && off + rsp.audio_bytes <= plen) {
                adpcm4_decode_buf(abank, UOS_AUDIO_BANK_SAMPLES, pl + off, rsp.audio_bytes);
                UosAudioCommitExternalFill();
            }
            off = (uint16_t)(off + rsp.audio_bytes);
            if (has_force) {
                for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
            }
            g_scan_strip = (rsp.next_strip >= 48u) ? 0u : rsp.next_strip;
            g_big_strip = (rsp.strips_sent == 0u && (rsp.flags & COPROC_FSYNC_RSP_MORE_DIRTY)) ? 1u : 0u;
            if (rsp.strips_sent > 0u && off < plen) {
                coleco_decode_batch_strips(pl + off, (uint16_t)(plen - off),
                                           rsp.strips_sent, rsp.strip_lines);
            }
        }
        return;
    }

    /* Wave 1 fallback */
    coleco_drain_async();
    UosAudioService();
    uint8_t got_b = 0u;
    if (cp_uart_safe_now(0u)) {
        coproc_cmd_fb_read_dirty_batch_t br;
        memset(&br, 0, sizeof(br));
        br.strip_lines = 4u;
        br.pack_mode   = COPROC_FB_PACK_DIRTY_RLE;
        br.max_bytes   = 256u;
        br.start_strip = g_scan_strip;
        br.flags       = has_force ? 0u : COPROC_FB_BATCH_AUTO_DIRTY;
        if (has_force) memcpy(br.dirty_mask, g_dirty_strips, 6u);
        got_b = cp_send_cmd(COPROC_CMD_FB_READ_DIRTY_BATCH, &br, sizeof(br), COPROC_RSP_FB_BATCH);
    }
    uint16_t bplen = got_b ? g_rx.hdr.length : 0u;
    coleco_fire_next_frame();
    if (got_b && bplen >= sizeof(coproc_rsp_fb_batch_t)) {
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        coproc_rsp_fb_batch_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        if (has_force) {
            for (uint8_t i = 0u; i < 6u; i++) g_dirty_strips[i] &= (uint8_t)~rsp.sent_mask[i];
        }
        g_scan_strip = (rsp.next_strip >= 48u) ? 0u : rsp.next_strip;
        if (rsp.strips_sent > 0u) {
            coleco_decode_batch_strips(pl + sizeof(rsp), (uint16_t)(bplen - sizeof(rsp)),
                                       rsp.strips_sent, rsp.strip_lines);
        }
    }
}

static void coleco_quick_snap(uint8_t is_load) {
    if (!g_has_wave2) return;
    if (is_load && !g_snap_saved) return;
    coleco_drain_async();
    coproc_cmd_state_snap_t sn;
    memset(&sn, 0, sizeof(sn));
    sn.op        = is_load ? COPROC_SNAP_OP_RESTORE_SLOT : COPROC_SNAP_OP_SAVE_SLOT;
    sn.dst_slot  = SLOT_SNAP;
    sn.slot_mask = (uint16_t)((1u << SLOT_RAM) | (1u << SLOT_VM_DATA));
    sn.max_bytes = 12288u;
    if (cp_send_cmd(COPROC_CMD_STATE_SNAP, &sn, sizeof(sn), COPROC_RSP_STATE_SNAP)) {
        coproc_rsp_state_snap_t sr;
        if (g_rx.hdr.length >= sizeof(sr)) {
            memcpy(&sr, ucp_avr_rx_payload(&g_rx), sizeof(sr));
            if (sr.status == COPROC_SNAP_OK) {
                if (!is_load) g_snap_saved = 1u;
                else {
                    g_host_in[4] |= 1u;
                    memset(g_dirty_strips, 0xFFu, sizeof(g_dirty_strips));
                    g_scan_strip = 0u;
                    g_adpcm_state = 0u;
                    g_adpcm_accum = 0x80u;
                }
                g_hud_toast = is_load ? 2u : 1u;
                g_hud_toast_tmr = 90u;
                draw_hud_bar();
            }
        }
    }
}

/* =========================================================================
 * UzeNet Emulator Hub (uzenet-emunet, platform = "coleco")
 * ========================================================================= */
static uint16_t rd_le16(const uint8_t *p) {
    return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static uint32_t rd_le32(const uint8_t *p) {
    return (uint32_t)rd_le16(p) | ((uint32_t)rd_le16(p + 2) << 16);
}

static void wr_le16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void wr_le32(uint8_t *p, uint32_t v) {
    wr_le16(p, (uint16_t)(v & 0xFFFFu));
    wr_le16(p + 2, (uint16_t)(v >> 16));
}

static uint8_t emunet_umx_io(uint8_t op, uint8_t stream_id, uint8_t arg0,
                             const void *tx_data, uint16_t tx_len,
                             coproc_rsp_umx_io_t *rsp_out,
                             const uint8_t **rx_data, uint16_t *rx_len) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_umx_io_t) + tx_len);
    coproc_cmd_umx_io_t cmd;
    cmd.op        = op;
    cmd.stream_id = stream_id;
    cmd.arg0      = arg0;
    cmd.reserved  = 0u;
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

static uint8_t emunet_send(const void *data, uint16_t len) {
    coproc_rsp_umx_io_t rsp;
    return emunet_umx_io(COPROC_UMX_OP_SEND, 0u, UMX_FLAG_UNREL, data, len, &rsp, 0, 0);
}

static uint8_t emunet_poll(coproc_rsp_umx_io_t *rsp, const uint8_t **data, uint16_t *len) {
    if (!emunet_umx_io(COPROC_UMX_OP_POLL, 0u, 0u, 0, 0u, rsp, data, len)) return 0u;
    return (uint8_t)(rsp->status == 0u);
}

static uint8_t emunet_fetch_sys_rom_to_spiram(const char *rname, uint32_t expect_sz) {
    uint8_t nlen = (uint8_t)strlen(rname);
    if (nlen == 0u || nlen > 16u) return 0u;
    uint32_t off = 0ul;
    uint32_t total = expect_sz;
    uint8_t retries = 0u;
    while (off < total) {
        uint8_t req[24];
        req[0] = EN_C_GET_SYS_ROM;
        req[1] = nlen;
        memcpy(req + 2u, rname, nlen);
        wr_le32(req + 2u + nlen, off);
        uint16_t want = (total - off > COLECO_NET_CHUNK) ? COLECO_NET_CHUNK : (uint16_t)(total - off);
        wr_le16(req + 6u + nlen, want);
        (void)emunet_send(req, (uint16_t)(8u + nlen));
        uint8_t got = 0u;
        for (uint8_t f = 0u; f < 45u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 10u && d[0] == EN_S_SYS_ROM_DATA) {
                    if (d[1] != 0u) return 0u; /* NOT_FOUND */
                    uint32_t srv_sz = rd_le32(d + 2u);
                    uint32_t roff   = rd_le32(d + 6u);
                    if (expect_sz && srv_sz != expect_sz) return 0u;
                    total = srv_sz;
                    if (roff == off) {
                        uint16_t n = (uint16_t)(dl - 10u);
                        if (n == 0u) return 0u;
                        if (off + n > total) n = (uint16_t)(total - off);
                        UosSpiWrite(1u, (uint16_t)off, d + 10u, n);
                        off += n;
                        got = 1u;
                        retries = 0u;
                        break;
                    }
                }
            }
        }
        if (!got && ++retries >= 5u) return 0u;
    }
    return (total > 0ul && off == total) ? 1u : 0u;
}

static void emunet_sync_sys_bios(void) {
    if (g_has_sd_bios != 0u || g_net_sys_cnt == 0u) return;
    if (!emunet_fetch_sys_rom_to_spiram("COLECO.ROM", 8192ul)) return;
    uint8_t prev_ready = g_cp_ready;
    g_cp_ready = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;
    uint8_t ok = 1u;
    for (uint16_t off = 0u; off < 8192u; off += 256u) {
        UosSpiRead(1u, off, g_rx_buf, 256u);
        if (!cp_arena_load_ram(SLOT_BIOS, COPROC_BUF_RAW, 8192u, off, g_rx_buf, 256u, 0u)) {
            ok = 0u; break;
        }
    }
    g_cp_ready = prev_ready;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;
    if (ok) g_has_sd_bios = 2u;
}

static uint8_t emunet_connect(void) {
    if (g_net_conn) return 1u;
    coproc_umx_start_t st;
    st.session_id = EMUNET_SID;
    st.port       = EMUNET_PORT;
    st.ip[0] = EMUNET_IP_0; st.ip[1] = EMUNET_IP_1;
    st.ip[2] = EMUNET_IP_2; st.ip[3] = EMUNET_IP_3;
    for (uint8_t i = 0u; i < 32u; i++) st.key[i] = (uint8_t)((0x45u + (uint16_t)i * 7u) & 0xFFu);

    coproc_rsp_umx_io_t rsp;
    if (!emunet_umx_io(COPROC_UMX_OP_START, 0u, 0u, &st, sizeof(st), &rsp, 0, 0)) return 0u;

    uint8_t connected = rsp.connected;
    for (uint8_t f = 0u; f < 180u && !connected; f++) {
        WaitVsync(1u); UosAudioService();
        if (emunet_poll(&rsp, 0, 0) && rsp.connected) connected = 1u;
    }
    if (!connected) return 0u;

    if (!emunet_umx_io(COPROC_UMX_OP_OPEN, 0u, UMX_SVC_EMUNET, 0, 0u, &rsp, 0, 0)) return 0u;
    uint8_t opened = 0u;
    for (uint8_t f = 0u; f < 120u && !opened; f++) {
        WaitVsync(1u); UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x82u) opened = 1u;
    }
    if (!opened) return 0u;

    uint8_t hello[8] = { EN_C_HELLO, 6u, 'c', 'o', 'l', 'e', 'c', 'o' };
    (void)emunet_send(hello, sizeof(hello));
    for (uint8_t f = 0u; f < 90u; f++) {
        WaitVsync(1u); UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x03u && dl >= 3u && d[0] == EN_S_HELLO_OK) {
            g_net_conn = 1u;
            g_net_sys_cnt = (dl >= 4u) ? d[3] : 0u;
            emunet_sync_sys_bios();
            return 1u;
        }
    }
    return 0u;
}

static uint8_t emunet_fetch_roms(void) {
    if (!emunet_connect()) return 0u;
    g_pub_count = 0u;
    uint8_t start = 0u;
    while (g_pub_count < COLECO_MAX_PUB) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        (void)emunet_send(req, 2u);
        uint8_t got = 0u;
        uint8_t total = 0u;
        uint8_t cnt = 0u;
        for (uint8_t f = 0u; f < 90u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 4u && d[0] == EN_S_ROM_LIST) {
                    total = d[1];
                    cnt = d[3];
                    uint16_t pos = 4u;
                    for (uint8_t i = 0u; i < cnt && g_pub_count < COLECO_MAX_PUB && pos + 21u <= dl; i++) {
                        pub_rom_t *e = &g_pub_roms[g_pub_count++];
                        e->idx  = d[pos];
                        e->size = rd_le32(d + pos + 1u);
                        e->crc32 = rd_le32(d + pos + 5u);
                        memcpy(e->name, d + pos + 9u, 12u);
                        e->name[12] = '\0';
                        pos = (uint16_t)(pos + 21u);
                    }
                    start = (uint8_t)(start + cnt);
                    got = 1u;
                    break;
                }
            }
        }
        if (!got || cnt == 0u || start >= total || start == 0u) break; /* cnt==0: no progress */
    }
    if (g_pub_sel >= g_pub_count) g_pub_sel = 0u;
    return 1u;
}

static uint8_t coleco_load_cart_from_spiram(uint32_t fsize, uint32_t fcrc, const char *filename) {
    if (!g_cp_ready || fsize < 512ul || fsize > 32768ul) return 0u;
    coleco_drain_async();
    uint8_t prev_ready = g_cp_ready;
    g_cp_ready = 0u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    g_video_off = 1u;

    uint8_t ok = 1u;
    uint8_t want_flash = (fsize > (uint32_t)g_arena_cart_cap) ? 1u : 0u;
    uint8_t touched = 0u; /* set once the running cart's slot/flash/mem map is overwritten */
    if (want_flash) {
        uint32_t fbase = COLECO_CART_FLASH_OFF;
        uint8_t fst = COPROC_FSLOT_ST_MISS;
        if (!cp_flash_slot_open(32768ul, fcrc, &fbase, &fst)) {
            ok = 0u;
        } else if (fst == COPROC_FSLOT_ST_MISS) {
            touched = 1u;
            for (uint32_t off = 0ul; off < 32768ul; off += 256ul) {
                if (off < fsize) {
                    uint16_t avail = (fsize - off > 256ul) ? 256u : (uint16_t)(fsize - off);
                    UosSpiRead(1u, (uint16_t)off, g_rx_buf, avail);
                    if (avail < 256u) memset(g_rx_buf + avail, 0xFFu, (size_t)(256u - avail));
                } else {
                    memset(g_rx_buf, 0xFFu, 256u);
                }
                if (!cp_flash_write_ram(fbase + off, g_rx_buf, 256u)) { ok = 0u; break; }
            }
            if (ok) cp_flash_slot_commit(32768ul, fcrc);
        }
        if (ok) {
            g_use_flash_cart = 1u;
            g_cart_flash_page = (uint16_t)(fbase >> 12);
        }
    } else {
        /* Always allocate SLOT_CART at the full cap: the firmware refuses to resize an
         * allocated slot (ARENA_LOAD -> BAD_LENGTH) and this client never ARENA_RESETs, so
         * a per-cart size made every later cart of another size fail until power-cycle.
         * 4K RAM + VM data/code + 8K BIOS + 16K cart still leaves >12K for SLOT_SNAP on the
         * >=60K arenas that enable this path. Bytes past fsize are 0xFF filled. */
        uint16_t pad_end = g_arena_cart_cap;
        touched = 1u;
        for (uint32_t off = 0ul; off < (uint32_t)pad_end; off += 256ul) {
            if (off < fsize) {
                uint16_t avail = (fsize - off > 256ul) ? 256u : (uint16_t)(fsize - off);
                UosSpiRead(1u, (uint16_t)off, g_rx_buf, avail);
                if (avail < 256u) memset(g_rx_buf + avail, 0xFFu, (size_t)(256u - avail));
            } else {
                memset(g_rx_buf, 0xFFu, 256u);
            }
            if (!cp_arena_load_ram(SLOT_CART, COPROC_BUF_RAW, pad_end, (uint16_t)off, g_rx_buf, 256u, 0u)) {
                ok = 0u; break;
            }
        }
        if (ok) g_use_flash_cart = 0u;
    }
    if (ok) { touched = 1u; ok = coleco_install_mem_map(); }
    if (ok) ok = coleco_reset_machine();

    g_cp_ready = prev_ready;
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_video_off = 0u;

    if (!ok && touched) {
        g_cart_loaded = 0u;
        g_cart_lost = 1u;
        g_cart_name[0] = 0;
    }
    if (ok) {
        g_cart_loaded = 1u;
        g_cart_lost = 0u;
        strncpy(g_cart_name, filename, 12u);
        g_cart_name[12] = 0;
        fb_clear_region(0u, COLECO_GAME_H, COL_BLACK);
        draw_hud_bar();
    }
    return ok;
}

static uint8_t emunet_download_pub_rom(uint8_t sel) {
    if (sel >= g_pub_count) return 0u;
    const pub_rom_t *e = &g_pub_roms[sel];
    if (e->size < 512ul || e->size > 32768ul) return 0u;
    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t retries = 0u;
    while (off < e->size) {
        uint8_t req[8];
        req[0] = EN_C_GET_ROM;
        req[1] = e->idx;
        wr_le32(req + 2u, off);
        uint16_t want = (e->size - off > COLECO_NET_CHUNK) ? COLECO_NET_CHUNK : (uint16_t)(e->size - off);
        wr_le16(req + 6u, want);
        (void)emunet_send(req, sizeof(req));
        uint8_t got = 0u;
        for (uint8_t f = 0u; f < 45u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl > 6u && d[0] == EN_S_ROM_DATA && d[1] == e->idx) {
                    uint32_t roff = rd_le32(d + 2u);
                    if (roff == off) {
                        uint16_t n = (uint16_t)(dl - 6u);
                        if (off + n > e->size) n = (uint16_t)(e->size - off);
                        UosSpiWrite(1u, (uint16_t)off, d + 6u, n);
                        crc = crc32_update(crc, d + 6u, n);
                        off += n;
                        got = 1u;
                        retries = 0u;
                        break;
                    }
                }
            }
        }
        if (!got && ++retries >= 5u) return 0u;
    }
    if ((~crc) != e->crc32) return 0u; /* catalog CRC */
    return coleco_load_cart_from_spiram(e->size, ~crc, e->name);
}

/* =========================================================================
 * 16-Color ColecoVision Cartridge Browser Overlay ([SD] / [PUBLIC])
 * ========================================================================= */
static void draw_sd_browser(const char *msg) {
    fb_clear_region(0u, COLECO_GAME_H, COL_BLACK);

    /* Authentic ColecoVision rainbow header stripes! */
    fb_hline(0u, COL_MRED);
    fb_hline(1u, COL_MRED);
    fb_hline(2u, COL_LYELLOW);
    fb_hline(3u, COL_LYELLOW);
    fb_hline(4u, COL_LGREEN);
    fb_hline(5u, COL_LGREEN);
    fb_hline(6u, COL_CYAN);
    fb_hline(7u, COL_CYAN);

    fb_clear_region(8u, 22u, COL_DBLUE);
    fb_draw_str_P(4u, 11u, PSTR("UCOLECO"), COL_WHITE, COL_DBLUE);
    fb_draw_str_P(54u, 11u, PSTR("[SD]"),
                  (g_menu_tab == TAB_SD) ? COL_LYELLOW : COL_GRAY, COL_DBLUE);
    fb_draw_str_P(88u, 11u, PSTR("[PUBLIC]"),
                  (g_menu_tab == TAB_PUBLIC) ? COL_LYELLOW : COL_GRAY, COL_DBLUE);
    fb_hline(22u, COL_LBLUE);

    /* System info bar */
    fb_draw_str_P(4u, 26u,
                  (g_has_sd_bios == 1u) ? PSTR("BIOS:SD ROM   ") :
                  (g_has_sd_bios == 2u) ? PSTR("BIOS:NET ROM  ") :
                                          PSTR("BIOS:OS7 CLEAN"),
                  COL_CYAN, COL_BLACK);
    fb_draw_str_P(104u, 26u, g_use_flash_cart ? PSTR("CART:FLSH") : PSTR("CART:RAM "),
                  COL_GRAY, COL_BLACK);
    fb_hline(35u, COL_DBLUE);

    if (g_menu_tab == TAB_SD) {
        if (!g_sd_ok) {
            fb_draw_str_P(12u, 64u, PSTR("NO SD CARD DETECTED"), COL_MRED, COL_BLACK);
            fb_draw_str_P(12u, 78u, PSTR("TRY [PUBLIC] TAB!"), COL_LGREEN, COL_BLACK);
        } else if (g_sd_count == 0u) {
            fb_draw_str_P(12u, 64u, PSTR("NO .ROM/.COL ON SD"), COL_LYELLOW, COL_BLACK);
            fb_draw_str_P(12u, 78u, PSTR("TRY [PUBLIC] TAB!"), COL_LGREEN, COL_BLACK);
        } else {
            uint8_t top = (g_sd_sel >= 11u) ? (uint8_t)(g_sd_sel - 10u) : 0u;
            for (uint8_t row = 0u; row < 11u && (uint8_t)(top + row) < g_sd_count; row++) {
                uint8_t idx = (uint8_t)(top + row);
                uint16_t y = (uint16_t)(40u + (uint16_t)row * 10u);
                uint8_t sel = (idx == g_sd_sel) ? 1u : 0u;
                uint8_t bg = sel ? COL_DBLUE : COL_BLACK;
                uint8_t fg = sel ? COL_LYELLOW : COL_WHITE;
                if (sel) fb_clear_region(y, (uint16_t)(y + 9u), COL_DBLUE);
                fb_draw_str_P(4u, (uint16_t)(y + 1u), sel ? PSTR(">") : PSTR(" "), fg, bg);
                fb_draw_str(12u, (uint16_t)(y + 1u), g_sd_names[idx], fg, bg);
            }
        }
    } else {
        if (!g_net_conn) {
            fb_draw_str_P(12u, 64u, PSTR("EMUNET OFFLINE"), COL_MRED, COL_BLACK);
            fb_draw_str_P(12u, 78u, PSTR("PRESS Y TO RETRY"), COL_GRAY, COL_BLACK);
        } else if (g_pub_count == 0u) {
            fb_draw_str_P(12u, 64u, PSTR("NO PUBLIC ROMS YET"), COL_LYELLOW, COL_BLACK);
            fb_draw_str_P(12u, 78u, PSTR("PRESS Y TO REFRESH"), COL_GRAY, COL_BLACK);
        } else {
            uint8_t top = (g_pub_sel >= 11u) ? (uint8_t)(g_pub_sel - 10u) : 0u;
            for (uint8_t row = 0u; row < 11u && (uint8_t)(top + row) < g_pub_count; row++) {
                uint8_t idx = (uint8_t)(top + row);
                uint16_t y = (uint16_t)(40u + (uint16_t)row * 10u);
                uint8_t sel = (idx == g_pub_sel) ? 1u : 0u;
                uint8_t bg = sel ? COL_DBLUE : COL_BLACK;
                uint8_t fg = sel ? COL_LYELLOW : COL_WHITE;
                if (sel) fb_clear_region(y, (uint16_t)(y + 9u), COL_DBLUE);
                fb_draw_str_P(4u, (uint16_t)(y + 1u), sel ? PSTR(">") : PSTR(" "), fg, bg);
                fb_draw_str(12u, (uint16_t)(y + 1u), g_pub_roms[idx].name, fg, bg);
            }
        }
    }

    fb_hline(154u, COL_DBLUE);
    if (msg && msg[0]) {
        fb_draw_str(4u, 158u, msg, COL_LGREEN, COL_BLACK);
    } else if (g_menu_tab == TAB_PUBLIC) {
        fb_draw_str_P(4u, 158u, PSTR("A:GET Y:SYNC L/R:TAB"), COL_LGREEN, COL_BLACK);
    } else {
        fb_draw_str_P(4u, 158u, PSTR("A:LOAD B:PLAY L/R:TAB"), COL_LGREEN, COL_BLACK);
    }
    fb_draw_str_P(4u, 169u, PSTR("PLAY: A/B=FIRE ST=1"), COL_GRAY, COL_BLACK);
    fb_draw_str_P(4u, 179u, PSTR("      X=2 Y=3 L=* R=#"), COL_GRAY, COL_BLACK);
    draw_hud_bar();
}

static void browser_enter_tab(uint8_t tab) {
    g_menu_tab = tab;
    if (tab == TAB_PUBLIC) {
        draw_sd_browser("CONNECTING EMUNET...");
        (void)emunet_fetch_roms();
    }
    draw_sd_browser(0);
}

static void run_sd_browser(void) {
    /* Pause audio output cleanly while in browser */
    coleco_drain_async();
    uint8_t saved_loaded = g_cart_loaded;
    g_cart_loaded = 0u;
    UosAudioService();

    sd_scan_roms();
    draw_sd_browser(0);

    for (;;) {
        WaitVsync(1u);
        UosAudioService();
        kb_poll_ps2();
        uint16_t joy = poll_joypad_port(0u);
        uint16_t edge = (uint16_t)(joy & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = joy;
        uint8_t nav = g_kb_nav_press;
        g_kb_nav_press = 0u;
        g_kb_menu_req = 0u;

        if ((edge & (BTN_LEFT | BTN_SL)) || (nav & 0x10u)) {
            browser_enter_tab(g_menu_tab == TAB_SD ? TAB_PUBLIC : TAB_SD);
            continue;
        }
        if ((edge & (BTN_RIGHT | BTN_SR)) || (nav & 0x20u)) {
            browser_enter_tab(g_menu_tab == TAB_SD ? TAB_PUBLIC : TAB_SD);
            continue;
        }

        if (g_menu_tab == TAB_SD) {
            if ((edge & BTN_UP) || (nav & 0x01u)) {
                if (g_sd_count > 0u) {
                    g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(g_sd_count - 1u) : (uint8_t)(g_sd_sel - 1u);
                    draw_sd_browser(0);
                }
            } else if ((edge & BTN_DOWN) || (nav & 0x02u)) {
                if (g_sd_count > 0u) {
                    g_sd_sel = (uint8_t)((g_sd_sel + 1u) % g_sd_count);
                    draw_sd_browser(0);
                }
            } else if ((edge & (BTN_A | BTN_START)) || (nav & 0x04u)) {
                if (g_sd_count > 0u) {
                    draw_sd_browser("LOADING CARTRIDGE...");
                    if (coleco_load_cart_from_sd(g_sd_names[g_sd_sel])) {
                        return;
                    }
                    draw_sd_browser("LOAD FAILED!");
                }
            }
        } else {
            if ((edge & BTN_UP) || (nav & 0x01u)) {
                if (g_pub_count > 0u) {
                    g_pub_sel = (g_pub_sel == 0u) ? (uint8_t)(g_pub_count - 1u) : (uint8_t)(g_pub_sel - 1u);
                    draw_sd_browser(0);
                }
            } else if ((edge & BTN_DOWN) || (nav & 0x02u)) {
                if (g_pub_count > 0u) {
                    g_pub_sel = (uint8_t)((g_pub_sel + 1u) % g_pub_count);
                    draw_sd_browser(0);
                }
            } else if (edge & BTN_Y) {
                g_net_conn = 0u;
                browser_enter_tab(TAB_PUBLIC);
            } else if ((edge & (BTN_A | BTN_START)) || (nav & 0x04u)) {
                if (g_pub_count > 0u) {
                    draw_sd_browser("DOWNLOADING ROM...");
                    if (emunet_download_pub_rom(g_pub_sel)) {
                        return;
                    }
                    draw_sd_browser("DOWNLOAD FAILED!");
                }
            }
        }

        if ((edge & (BTN_B | BTN_SELECT)) || (nav & 0x08u)) {
            if (saved_loaded && !g_cart_lost) {
                g_cart_loaded = 1u;
                g_host_in[4] |= 1u; /* force full TMS9918A redraw on resume */
                memset(g_dirty_strips, 0xFFu, sizeof(g_dirty_strips));
                g_scan_strip = 0u;
                draw_hud_bar();
                return;
            }
        }
    }
}

/* =========================================================================
 * Main Entry Point
 * ========================================================================= */
int main(void) {
    /* Configure Uzebox RGB332 video DAC & SPI-RAM sequential mode */
    DDRC = 0xFFu;
    PORTC = 0x00u;

    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    spi_restore_fast();
    SpiRamInit();
    PORTA &= (uint8_t)~_BV(PA4);
    SPDR = 0x01u; while (!(SPSR & _BV(SPIF))) {}
    SPDR = 0x40u; while (!(SPSR & _BV(SPIF))) {}
    PORTA |= _BV(PA4);

    UosSpiInit();
    InitializeVideoMode();
    UosAudioInit();
    kb_init();

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    fb_clear_region(0u, COLECO_FB_H, COL_BLACK);
    fb_hline(0u, COL_MRED);
    fb_hline(1u, COL_LYELLOW);
    fb_hline(2u, COL_LGREEN);
    fb_hline(3u, COL_CYAN);
    fb_draw_str_P(8u, 14u, PSTR("UCOLECO COLECOVISION"), COL_WHITE, COL_BLACK);
    fb_draw_str_P(8u, 28u, PSTR("Z80 3.58 + TMS9918A"), COL_CYAN, COL_BLACK);
    fb_draw_str_P(8u, 44u, PSTR("MOUNTING SD CARD..."), COL_GRAY, COL_BLACK);

    (void)sd_mount_safe();
    fb_draw_str_P(8u, 56u, g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                  g_sd_ok ? COL_LGREEN : COL_LYELLOW, COL_BLACK);

    if (!coleco_coproc_init()) {
        char err[24];
        strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u));
        err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_str(8u, 76u, err, COL_MRED, COL_BLACK);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    /* Open 16-color SD Cartridge Browser so user can pick WAR2014.ROM (or any .ROM/.COL) */
    run_sd_browser();

    /* Main 60 Hz Pipelined ColecoVision Emulation Loop (Wave 2 FRAME_SYNC + DEFER_RSP) */
    for (;;) {
        UosAudioWaitFrame();

        /* 1. Poll PS/2 keyboard + SNES gamepads */
        kb_poll_ps2();
        uint16_t j0 = poll_joypad_port(0u);
        uint16_t j0_edge = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;
        uint16_t j1 = g_kb_ps2_present ? 0u : poll_joypad_port(1u);

        if (g_hud_toast_tmr && --g_hud_toast_tmr == 0u) {
            g_hud_toast = 0u;
            draw_hud_bar();
        }

        if ((j0_edge & BTN_SELECT) && (j0 & (BTN_SL | BTN_SR))) {
            coleco_quick_snap((j0 & BTN_SR) ? 1u : 0u);
        } else if ((j0_edge & BTN_SELECT) || g_kb_menu_req) {
            g_kb_menu_req = 0u;
            run_sd_browser();
            continue;
        }

        encode_coleco_pad(j0, g_kb_joy_mask, g_kb_f2_down, g_kb_kp_code, &g_host_in[0], &g_host_in[1]);
        encode_coleco_pad(j1, 0u, 0u, 0x0Fu, &g_host_in[2], &g_host_in[3]);

        /* 2. Single-roundtrip VBlank FRAME_SYNC (async + audio + video) + DEFER_RSP next step */
        coleco_vblank_exchange();
    }
}
