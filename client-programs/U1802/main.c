/*
 * U1802 — All-in-One COSMAC 1802 + CDP1861/1864 Multi-System Emulator for Uzebox + UzeNet Coprocessor
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO firmware hardcoding):
 *   - Authentic Hughes 0488 16x16 segmented LCD rendered crisp 8x (128x128) inside 1979 shell
 *   - Live rotating rotary paddle knob + 12-key keypad + 4 kHz piezo beeper -> ADPCM4 APU
 *   - TI TMS1100 4-bit CPU core for real 2 KiB Microvision .BIN dumps + native 16x16 cartridges
 *   - 3-Tab [SD] / [PUBLIC] / [NET2P] Party Lobby v2 (platform "microvision", .BIN/.MV)
 */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <stdint.h>
#include <uzebox.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <petitfatfs/diskio.h>

#include "videoMode2600/a2600_display.h"
#include "videoMode2600/videoMode2600.h"
#include "uos_spi.h"
#include "uos_audio.h"
#include "coproc/uzenet_coproc.h"
#include "coproc/un_coproc_avr.h"
#include "coproc/un_coproc_boot.h"
#include "coproc/un_pa7.h"
#include "../common/emunet_party.h"
#include "cosmac1802_vm_gen.h"

static const uint8_t font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

static const uint8_t k_adpcm4_steps[16] PROGMEM = {
    1u, 2u, 3u, 4u, 6u, 9u, 13u, 18u, 25u, 35u, 49u, 68u, 88u, 106u, 120u, 127u
};
static const int8_t k_adpcm4_adj[8] PROGMEM = {
    -1, -1, -1, 0, 1, 2, 3, 4
};
static uint8_t g_adpcm_state = 0u;
static uint8_t g_adpcm_accum = 0x80u;

const char g_uzromid_banner[] PROGMEM __attribute__((used)) = "UZROMID1U1802001";

extern volatile unsigned char sync_phase;
extern volatile unsigned char sync_pulse;
extern volatile unsigned char uos_spi_video_request;
extern volatile unsigned char uos_spi_video_active;

#define ADV_RX_CAP             640u
#define ADV_FB_READ_LINES      200u
#define ADV_ROM_MAX_BYTES     8192ul

#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_FONT             2u

#define COL_BLACK             0u
#define COL_DGRAY             1u
#define COL_LGRAY             2u
#define COL_WHITE             3u
#define COL_BROWN             4u
#define COL_YELLOW            5u
#define COL_ORANGE            6u
#define COL_RED               7u
#define COL_PINK              8u
#define COL_PURPLE            9u
#define COL_BLUE              10u
#define COL_LBLUE             11u
#define COL_CYAN              12u
#define COL_DGREEN            13u
#define COL_GREEN             14u
#define COL_OLIVE             15u

#define TAB_SD                0u
#define TAB_PUBLIC            1u
#define TAB_NETPLAY           2u

#define SD_MAX_FILES          20u
#define PUB_MAX_ROMS          16u
#define NET_MAX_ROOMS         8u

#define EMUNET_IP_0           54u
#define EMUNET_IP_1           91u
#define EMUNET_IP_2           103u
#define EMUNET_IP_3           195u
#define EMUNET_PORT           8448u
#define EMUNET_SID            0x55454D55ul
#define UMX_SVC_EMUNET        0x09u

#define EN_C_HELLO            0x01u
#define EN_C_LIST_ROMS        0x10u
#define EN_C_GET_ROM          0x11u
#define EN_C_LIST_ROOMS       0x20u
#define EN_C_CREATE_ROOM      0x21u
#define EN_C_JOIN_ROOM        0x22u
#define EN_C_LEAVE_ROOM       0x23u
#define EN_C_ROM_STATUS       0x24u
#define EN_C_ROM_CHUNK        0x25u
#define EN_C_ROM_ACK          0x26u
#define EN_C_INPUT            0x30u

#define EN_S_HELLO_OK         0x81u
#define EN_S_ROM_LIST         0x90u
#define EN_S_ROM_DATA         0x91u
#define EN_S_ROOM_LIST        0xA0u
#define EN_S_ROOM_JOINED      0xA1u
#define EN_S_PEER_JOINED      0xA2u
#define EN_S_PEER_LEFT        0xA3u
#define EN_S_ROM_REQ          0xA4u
#define EN_S_ROM_CHUNK        0xA5u
#define EN_S_MATCH_START      0xA6u
#define EN_S_STEP_INPUTS      0xB0u

#define NET_OFFLINE           0u
#define NET_LOBBY             1u
#define NET_PLAYING           2u
#define NET_STEP_FRAMES       2u
#define NET_RING_SIZE         8u

static uint8_t  g_rx_buf[ADV_RX_CAP];
static ucp_avr_rx_t g_rx;
static uint8_t  g_row_buf[COLECO_FB_STRIDE];
static uint8_t  g_io_buf[256];
static uint8_t  g_seq = 0u;

static uint8_t  g_cp_ready = 0u;
static uint8_t  g_apu_ready = 0u;
static uint8_t  g_emu_running = 0u;
static uint8_t  g_init_err = 0u;
static uint8_t  g_scan_y = 0u;
static uint16_t g_prev_joy0 = 0u;
static uint8_t  g_in_browser = 0u;
static uint8_t  g_need_reset_pc = 1u;
static uint8_t  g_need_redraw = 1u;
static uint8_t  g_cart_in_spiram = 0u;
static uint32_t g_prog_size = 0ul;
static uint32_t g_prog_crc32 = 0ul;
static uint8_t  g_mach_type = 0u;
static char     g_prog_name[13] = "";

static FATFS    g_fs;
static uint8_t  g_sd_ok = 0u;
static uint8_t  g_sd_count = 0u;
static uint8_t  g_sd_sel = 0u;
static char     g_sd_names[SD_MAX_FILES][13];

static uint8_t  g_menu_tab = TAB_SD;
static uint8_t  g_net_conn = 0u;
static uint8_t  g_net_state = NET_OFFLINE;
static uint8_t  g_net_role = 0u;
static uint8_t  g_pub_count = 0u, g_pub_sel = 0u;
static char     g_pub_names[PUB_MAX_ROMS][13];
static uint32_t g_pub_sizes[PUB_MAX_ROMS];
static uint32_t g_pub_crcs[PUB_MAX_ROMS];
static uint8_t  g_room_count = 0u, g_room_sel = 0u;
static uint8_t  g_room_ids[NET_MAX_ROOMS];
static char     g_room_names[NET_MAX_ROOMS][13];
static uint32_t g_room_sizes[NET_MAX_ROOMS];
static uint32_t g_room_crcs[NET_MAX_ROOMS];

typedef struct { uint16_t step, p1, p2; uint8_t valid; } net_step_t;
static net_step_t g_net_ring[NET_RING_SIZE];
static uint16_t   g_net_exec_step = 0u, g_net_send_step = 0u;
static uint16_t   g_net_p1_j = 0u, g_net_p2_j = 0u, g_net_accum_j = 0u;
static uint8_t    g_net_subframe = 0u;

static void spi_restore_fast(void) { SPCR = _BV(SPE) | _BV(MSTR); SPSR = _BV(SPI2X); }
static void fb_write_row(uint16_t y, const uint8_t *row) {
    if (y >= COLECO_FB_H) return;
    UosSpiWrite(0u, (uint16_t)(y * COLECO_FB_STRIDE), row, COLECO_FB_STRIDE);
}
static void fb_fill_rows(uint16_t y0, uint16_t count, uint8_t col) {
    uint8_t px = (uint8_t)((col << 4) | (col & 0x0Fu));
    memset(g_row_buf, px, COLECO_FB_STRIDE);
    for (uint16_t i = 0u; i < count; i++) fb_write_row((uint16_t)(y0 + i), g_row_buf);
}
static void fb_draw_text_row(uint16_t y0, uint8_t x0, const char *s,
                             uint8_t fg, uint8_t bg, uint8_t is_pgm, uint8_t clear_row) {
    uint8_t bg2 = (uint8_t)((bg << 4) | (bg & 0x0Fu));
    for (uint8_t r = 0u; r < 7u; r++) {
        if (clear_row) memset(g_row_buf, bg2, COLECO_FB_STRIDE);
        else UosSpiRead(0u, (uint16_t)((y0 + r) * COLECO_FB_STRIDE), g_row_buf, COLECO_FB_STRIDE);
        uint16_t cx = x0;
        for (uint8_t idx = 0u; cx + 5u <= 160u; idx++) {
            char ch = is_pgm ? (char)pgm_read_byte(s + idx) : s[idx];
            if (!ch) break;
            if (ch < 0x20 || ch > 0x7E) ch = ' ';
            for (uint8_t col = 0u; col < 5u; col++) {
                uint8_t bits = pgm_read_byte(&font5x7[(uint8_t)(ch - 0x20)][col]);
                if (bits & (uint8_t)(1u << r)) {
                    uint16_t px = (uint16_t)(cx + col);
                    uint8_t b = g_row_buf[px >> 1];
                    if (px & 1u) b = (uint8_t)((b & 0xF0u) | (fg & 0x0Fu));
                    else         b = (uint8_t)((b & 0x0Fu) | (fg << 4));
                    g_row_buf[px >> 1] = b;
                }
            }
            cx = (uint16_t)(cx + 6u);
        }
        fb_write_row((uint16_t)(y0 + r), g_row_buf);
    }
}

static void cp_put(void *u, uint8_t b) { (void)u; while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = b; }
static uint8_t cp_next_seq(void) { uint8_t s = ++g_seq; if (!s) s = ++g_seq; return s; }
static uint8_t cp_uart_safe_now(uint8_t allow_active) {
    if (allow_active) return 1u;
    uint8_t ph = sync_phase, sp = sync_pulse;
    return (uint8_t)(ph != 2u || sp <= 16u || sp >= 231u);
}
static void cp_wait_uart_safe(uint8_t allow_active) {
    if (allow_active) return;
    uint16_t guard = 0u;
    while (!cp_uart_safe_now(0u) && ++guard < 28000u) {}
}
static uint8_t cp_wait_rsp(uint8_t expect_rsp, uint8_t seq) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, sizeof(g_rx_buf));
    uint32_t spins = 240000ul;
    while (spins--) {
        if (UCSR0A & _BV(RXC0)) {
            if (ucp_avr_rx_feed(&g_rx, UDR0)) {
                if (g_rx.hdr.seq == seq) return (uint8_t)(g_rx.hdr.opcode == expect_rsp);
                ucp_avr_rx_init(&g_rx, g_rx_buf, sizeof(g_rx_buf));
            }
        }
    }
    return 0u;
}
static uint8_t cp_send_cmd_flags(uint8_t op, uint8_t extra_flags, const void *pl, uint16_t len, uint8_t expect_rsp) {
    uint8_t seq = cp_next_seq();
    cp_wait_uart_safe((uint8_t)(op == COPROC_CMD_VM_STEP && !expect_rsp));
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    ucp_avr_tx_frame(op, seq, (uint8_t)(COPROC_FLAG_NO_CRC | extra_flags), pl, len, cp_put, 0);
    if (!expect_rsp) return 1u;
    return cp_wait_rsp(expect_rsp, seq);
}
static uint8_t cp_send_cmd(uint8_t op, const void *pl, uint16_t len, uint8_t expect_rsp) {
    return cp_send_cmd_flags(op, 0u, pl, len, expect_rsp);
}
static uint8_t cp_arena_upload_chunk(uint8_t slot, uint8_t buf_type, uint16_t off,
                                     uint16_t total, const uint8_t *src, uint16_t len, uint8_t no_ack) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + len);
    coproc_cmd_arena_load_t al = { slot, buf_type, off, total };
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_ARENA_LOAD, seq,
        (uint8_t)(COPROC_FLAG_NO_CRC | (no_ack ? COPROC_FLAG_NO_ACK : 0u)),
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    const uint8_t *ap = (const uint8_t *)&al;
    for (uint8_t i = 0u; i < (uint8_t)sizeof(al); i++) cp_put(0, ap[i]);
    for (uint16_t i = 0u; i < len; i++) cp_put(0, src[i]);
    if (no_ack) return 1u;
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}
static uint8_t cp_arena_upload_pgm(uint8_t slot, uint8_t buf_type, uint16_t dst_off,
                                   uint16_t total, const uint8_t *src_p, uint16_t len) {
    for (uint16_t off = 0u; off < len; off += 256u) {
        uint16_t n = (len - off > 256u) ? 256u : (uint16_t)(len - off);
        for (uint16_t i = 0u; i < n; i++) g_io_buf[i] = pgm_read_byte(src_p + off + i);
        if (!cp_arena_upload_chunk(slot, buf_type, (uint16_t)(dst_off + off), total, g_io_buf, n, 0u)) return 0u;
    }
    return 1u;
}

static uint8_t adpcm4_decode_nib(uint8_t nib) {
    uint8_t mag = (uint8_t)(nib & 0x07u);
    int16_t step = (int16_t)pgm_read_byte(&k_adpcm4_steps[g_adpcm_state]);
    int16_t delta = (int16_t)((((uint16_t)step * (uint16_t)(mag * 2u + 1u)) + 4u) >> 3); /* match firmware encoder rounding */
    if (delta < 1) delta = 1; else if (delta > 127) delta = 127;
    if (nib & 0x08u) delta = -delta;
    int16_t acc = (int16_t)g_adpcm_accum + delta;
    if (acc < 0) acc = 0; else if (acc > 255) acc = 255;
    g_adpcm_accum = (uint8_t)acc;
    int8_t st = (int8_t)g_adpcm_state + (int8_t)pgm_read_byte(&k_adpcm4_adj[mag]);
    if (st < 0) st = 0; else if (st > 15) st = 15;
    g_adpcm_state = (uint8_t)st;
    return g_adpcm_accum;
}
uint8_t UosCoprocAudioRender(uint8_t *dst, uint16_t samples) {
    if (!g_cp_ready || !g_apu_ready || !g_emu_running || g_in_browser) return 0u;
    coproc_cmd_apu_render_t ren = { samples, COPROC_APU_OUT_MONO_ADPCM4_FAST16, 0u };
    if (!cp_send_cmd(COPROC_CMD_APU_RENDER, &ren, sizeof(ren), COPROC_RSP_APU_PCM)) return 0u;
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    uint16_t plen = g_rx.hdr.length;
    if (plen <= sizeof(coproc_rsp_apu_pcm_t)) return 0u;
    const uint8_t *ad = pl + sizeof(coproc_rsp_apu_pcm_t);
    uint16_t nbytes = (uint16_t)(plen - sizeof(coproc_rsp_apu_pcm_t));
    uint16_t out = 0u;
    for (uint16_t i = 0u; i < nbytes && out < samples; i++) {
        uint8_t b = ad[i];
        dst[out++] = adpcm4_decode_nib((uint8_t)(b & 0x0Fu));
        if (out < samples) dst[out++] = adpcm4_decode_nib((uint8_t)(b >> 4));
    }
    while (out < samples) dst[out++] = 128u;
    return 1u;
}

static uint8_t uadv_coproc_init(void) {
    ucp_avr_rx_init(&g_rx, g_rx_buf, ADV_RX_CAP);
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    g_init_err = 0u;

    ucp_boot_pong_t pong;
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 20u, 64u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) { g_init_err = br; goto fail; }

    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    ucp_boot_send_noack(COPROC_CMD_ARENA_RESET, 0, 0u);

    coproc_cmd_fb_config_t fc; memset(&fc, 0, sizeof(fc));
    fc.width = 160u; fc.height = ADV_FB_READ_LINES;
    fc.out_fmt = COPROC_FMT_4BPP; fc.flags = COPROC_FB_FLAG_PACKED_4BPP;
    ucp_boot_send_noack(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc));

    coproc_cmd_apu_config_t ac; memset(&ac, 0, sizeof(ac));
    ac.num_voices = 4u; ac.out_fmt = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ac.master_vol = 255u; ac.out_rate = 15734ul;
    ac.flags = COPROC_APU_FLAG_SOFT_CLIP; ac.filt_mode = COPROC_APU_FILT_LP1_HP1;
    ac.lp_alpha = 210u; ac.hp_alpha = 250u;
    if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) g_apu_ready = 1u;

    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < C1802_VM_DATA_BYTES; off += 256u) {
        uint16_t n = (C1802_VM_DATA_BYTES - off > 256u) ? 256u : (uint16_t)(C1802_VM_DATA_BYTES - off);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, off, C1802_VM_DATA_BYTES, g_io_buf, n, 0u)) {
            g_init_err = 6u; goto fail;
        }
    }
    if (!cp_arena_upload_pgm(SLOT_VM_DATA, COPROC_BUF_VM_DATA, C1802_VM_DATA_INIT_OFF, C1802_VM_DATA_BYTES,
                             c1802_vm_data_init, C1802_VM_DATA_INIT_LEN)) { g_init_err = 6u; goto fail; }
    if (!cp_arena_upload_pgm(SLOT_VM_CODE, COPROC_BUF_VM_CODE, 0u, C1802_VM_CODE_BYTES,
                             c1802_vm_code, C1802_VM_CODE_BYTES)) { g_init_err = 6u; goto fail; }
    if (!cp_arena_upload_pgm(SLOT_FONT, COPROC_BUF_RAW, 0u, 475u, &font5x7[0][0], 475u)) {
        g_init_err = 6u; goto fail;
    }

    coproc_cmd_vm_config_t vc = { SLOT_VM_CODE, SLOT_VM_DATA, C1802_VM_ENTRY_main, C1802_VM_STACK_TOP, 0u };
    if (!cp_send_cmd(COPROC_CMD_VM_CONFIG, &vc, sizeof(vc), COPROC_RSP_ACK)) { g_init_err = 7u; goto fail; }

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;
    return 1u;

fail:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *p, uint16_t n) {
    while (n--) {
        crc ^= (uint32_t)(*p++);
        for (uint8_t b = 0u; b < 8u; b++)
            crc = (crc & 1ul) ? ((crc >> 1) ^ 0xEDB88320ul) : (crc >> 1);
    }
    return crc;
}
static uint16_t rd_le16(const uint8_t *p) { return (uint16_t)p[0] | ((uint16_t)p[1] << 8); }
static uint32_t rd_le32(const uint8_t *p) { return (uint32_t)rd_le16(p) | ((uint32_t)rd_le16(p + 2) << 16); }
static void wr_le16(uint8_t *p, uint16_t v) { p[0] = (uint8_t)(v & 0xFFu); p[1] = (uint8_t)(v >> 8); }
static void wr_le32(uint8_t *p, uint32_t v) { wr_le16(p, (uint16_t)(v & 0xFFFFu)); wr_le16(p + 2, (uint16_t)(v >> 16)); }
static uint8_t ends_with_ci(const char *name, const char *ext_p) {
    const char *dot = strrchr(name, '.');
    return (dot && strcmp_P(dot, ext_p) == 0) ? 1u : 0u;
}

static uint8_t load_adv_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 16ul || fsize > ADV_ROM_MAX_BYTES) return 0u;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    uint8_t ok = 0u;
    g_mach_type = 0u; /* VIP default */
    if (ends_with_ci(fname, PSTR(".ST2")))      g_mach_type = 1u;
    else if (ends_with_ci(fname, PSTR(".MPT"))) g_mach_type = 2u;
    else if (ends_with_ci(fname, PSTR(".VIS"))) g_mach_type = 3u;
    else if (ends_with_ci(fname, PSTR(".T18"))) g_mach_type = 4u;
    else if (ends_with_ci(fname, PSTR(".NAN"))) g_mach_type = 5u;
    else if (ends_with_ci(fname, PSTR(".CH8")) || ends_with_ci(fname, PSTR(".C8"))) g_mach_type = 6u;
    uint16_t base_off = (g_mach_type == 6u) ? 0x0200u : 0x0000u;
    uint32_t max_len = (g_mach_type == 6u) ? (ADV_ROM_MAX_BYTES - 0x0200ul) : ADV_ROM_MAX_BYTES;

    for (uint32_t o = 0ul; o < max_len; o += 256ul) {
        if (o < fsize) {
            uint16_t n = (fsize - o > 256ul) ? 256u : (uint16_t)(fsize - o);
            UosSpiRead(1u, (uint16_t)o, g_io_buf, n);
            if (n < 256u) memset(g_io_buf + n, 0, (uint16_t)(256u - n));
        } else {
            memset(g_io_buf, 0, 256u);
        }
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_VM_DATA, (uint16_t)(C1802_VM_mem + base_off + o),
                                   C1802_VM_DATA_BYTES, g_io_buf, 256u, 0u)) goto done;
    }

    g_adpcm_state = 0u; g_adpcm_accum = 0x80u;
    g_need_reset_pc = 1u; g_need_redraw = 1u; g_scan_y = 0u;
    strncpy(g_prog_name, fname, 12); g_prog_name[12] = '\0';
    g_prog_size = fsize; g_prog_crc32 = fcrc;
    g_cart_in_spiram = 1u; g_emu_running = 1u;
    ok = 1u;
done:
    if (!ok) {
        /* Guest RAM was partly overwritten: the old machine can't be resumed or hosted. */
        g_emu_running = 0u; g_cart_in_spiram = 0u;
        g_prog_size = 0ul; g_prog_crc32 = 0ul;
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t sd_mount_safe(void) {
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT fr = pf_mount(&g_fs);
    spi_restore_fast(); SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_sd_ok = (fr == FR_OK) ? 1u : 0u;
    return g_sd_ok;
}

static uint8_t load_adv_from_sd(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    FRESULT fr = pf_open(fname); spi_restore_fast();
    if (fr != FR_OK) { SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u; }
    uint32_t fsize = g_fs.fsize;
    if (fsize < 16ul || fsize > ADV_ROM_MAX_BYTES) {
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u;
    }
    uint32_t done = 0ul, crc = 0xFFFFFFFFul;
    g_cart_in_spiram = 0u; /* SPI bank 1 no longer holds the running cart */
    while (done < fsize) {
        UINT br = 0u;
        uint16_t want = (fsize - done > 256ul) ? 256u : (uint16_t)(fsize - done);
        fr = pf_read(g_io_buf, want, &br); spi_restore_fast();
        if (fr != FR_OK || br == 0u) { SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES); return 0u; }
        crc = crc32_update(crc, g_io_buf, (uint16_t)br);
        UosSpiWrite(1u, (uint16_t)done, g_io_buf, (uint16_t)br);
        done += br;
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return load_adv_from_spiram(done, crc ^ 0xFFFFFFFFul, fname);
}

static void sd_scan_roms(void) {
    g_sd_count = 0u;
    if (!g_sd_ok) return;
    WaitVsync(1u); SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u; uos_spi_video_active = 0u;
    DIR dir; FILINFO fno;
    if (pf_opendir(&dir, "") == FR_OK) {
        while (g_sd_count < SD_MAX_FILES) {
            if (pf_readdir(&dir, &fno) != FR_OK || fno.fname[0] == '\0') break;
            if (fno.fattrib & AM_DIR) continue;
            if (ends_with_ci(fno.fname, PSTR(".VIP")) || ends_with_ci(fno.fname, PSTR(".ST2")) ||
                ends_with_ci(fno.fname, PSTR(".MPT")) || ends_with_ci(fno.fname, PSTR(".VIS")) ||
                ends_with_ci(fno.fname, PSTR(".T18")) || ends_with_ci(fno.fname, PSTR(".NAN")) ||
                ends_with_ci(fno.fname, PSTR(".CH8")) || ends_with_ci(fno.fname, PSTR(".C8"))  ||
                ends_with_ci(fno.fname, PSTR(".BIN")) || ends_with_ci(fno.fname, PSTR(".ROM"))) {
                strncpy(g_sd_names[g_sd_count], fno.fname, 12);
                g_sd_names[g_sd_count][12] = '\0';
                g_sd_count++;
            }
        }
    }
    spi_restore_fast(); SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
}

/* EmuNet ("microvision") */
static uint8_t emunet_send(const uint8_t *data, uint16_t len) {
    uint8_t buf[sizeof(coproc_cmd_umx_io_t) + 216u];
    if (len > 216u) return 0u;
    coproc_cmd_umx_io_t hdr = { COPROC_UMX_OP_SEND, 0u, 0u, 0u };
    memcpy(buf, &hdr, sizeof(hdr));
    if (len) memcpy(buf + sizeof(hdr), data, len);
    return cp_send_cmd(COPROC_CMD_UMX_IO, buf, (uint16_t)(sizeof(hdr) + len), COPROC_RSP_UMX_IO);
}
static uint8_t emunet_poll(coproc_rsp_umx_io_t *out_hdr, const uint8_t **out_data, uint16_t *out_len) {
    coproc_cmd_umx_io_t req = { COPROC_UMX_OP_POLL, 0u, 0u, 0u };
    if (!cp_send_cmd(COPROC_CMD_UMX_IO, &req, sizeof(req), COPROC_RSP_UMX_IO)) return 0u;
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    if (g_rx.hdr.length < sizeof(coproc_rsp_umx_io_t)) return 0u;
    memcpy(out_hdr, pl, sizeof(coproc_rsp_umx_io_t));
    *out_data = pl + sizeof(coproc_rsp_umx_io_t);
    *out_len  = (uint16_t)(g_rx.hdr.length - sizeof(coproc_rsp_umx_io_t));
    return 1u;
}
static uint8_t emunet_wait_msg(uint8_t expect_type, uint16_t timeout_frames, const uint8_t **out_data, uint16_t *out_len) {
    for (uint16_t f = 0u; f < timeout_frames; f++) {
        for (uint8_t p = 0u; p < 6u; p++) {
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x03u && dl >= 1u) {
                if (expect_type == 0u || d[0] == expect_type) { *out_data = d; *out_len = dl; return 1u; }
            }
        }
        WaitVsync(1u); UosAudioService();
    }
    return 0u;
}
static uint8_t emunet_connect(void) {
    if (g_net_conn) return 1u;
    coproc_umx_start_t st;
    st.session_id = EMUNET_SID; st.port = EMUNET_PORT;
    st.ip[0] = EMUNET_IP_0; st.ip[1] = EMUNET_IP_1;
    st.ip[2] = EMUNET_IP_2; st.ip[3] = EMUNET_IP_3;
    for (uint8_t i = 0u; i < 32u; i++) st.key[i] = (uint8_t)((0x45u + (uint16_t)i * 7u) & 0xFFu);
    uint8_t sbuf[sizeof(coproc_cmd_umx_io_t) + sizeof(coproc_umx_start_t)];
    coproc_cmd_umx_io_t shdr = { COPROC_UMX_OP_START, 0u, 0u, 0u };
    memcpy(sbuf, &shdr, sizeof(shdr)); memcpy(sbuf + sizeof(shdr), &st, sizeof(st));
    if (!cp_send_cmd(COPROC_CMD_UMX_IO, sbuf, (uint16_t)sizeof(sbuf), COPROC_RSP_UMX_IO)) return 0u;
    uint8_t connected = 0u;
    if (g_rx.hdr.length >= sizeof(coproc_rsp_umx_io_t)) {
        coproc_rsp_umx_io_t r0; memcpy(&r0, ucp_avr_rx_payload(&g_rx), sizeof(r0));
        connected = r0.connected;
    }
    for (uint8_t w = 0u; w < 150u && !connected; w++) {
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.connected) connected = 1u;
        WaitVsync(1u); UosAudioService();
    }
    if (!connected) return 0u;
    coproc_cmd_umx_io_t open_req = { COPROC_UMX_OP_OPEN, 0u, UMX_SVC_EMUNET, 0u };
    if (!cp_send_cmd(COPROC_CMD_UMX_IO, &open_req, sizeof(open_req), COPROC_RSP_UMX_IO)) return 0u;
    uint8_t opened = 0u;
    for (uint8_t w = 0u; w < 90u && !opened; w++) {
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && (rsp.ev_type == 0x82u || rsp.ev_type == 0x01u)) opened = 1u;
        WaitVsync(1u); UosAudioService();
    }
    if (!opened) return 0u;
    uint8_t hello[12] = { EN_C_HELLO, 10u, 'c','o','s','m','a','c','1','8','0','2' };
    if (!emunet_send(hello, sizeof(hello))) return 0u;
    const uint8_t *d = 0; uint16_t dl = 0u;
    if (!emunet_wait_msg(EN_S_HELLO_OK, 180u, &d, &dl)) return 0u;
    g_net_conn = 1u; g_net_state = NET_LOBBY;
    return 1u;
}
static uint8_t emunet_fetch_public_list(void) {
    g_pub_count = 0u;
    if (!emunet_connect()) return 0u;
    uint8_t start = 0u;
    while (g_pub_count < PUB_MAX_ROMS) {
        uint8_t req[2] = { EN_C_LIST_ROMS, start };
        if (!emunet_send(req, sizeof(req))) break;
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (!emunet_wait_msg(EN_S_ROM_LIST, 120u, &d, &dl) || dl < 4u) break;
        uint8_t total = d[1], cnt = d[3]; uint16_t pos = 4u;
        for (uint8_t i = 0u; i < cnt && g_pub_count < PUB_MAX_ROMS && (uint16_t)(pos + 21u) <= dl; i++) {
            g_pub_sizes[g_pub_count] = rd_le32(d + pos + 1u);
            g_pub_crcs[g_pub_count]  = rd_le32(d + pos + 5u);
            memcpy(g_pub_names[g_pub_count], d + pos + 9u, 12u); g_pub_names[g_pub_count][12] = '\0';
            pos = (uint16_t)(pos + 21u); g_pub_count++;
        }
        start = (uint8_t)(start + cnt);
        if (cnt == 0u || start >= total) break;
    }
    if (g_pub_sel >= g_pub_count) g_pub_sel = 0u;
    return 1u;
}
static uint8_t emunet_download_public_rom(uint8_t idx) {
    if (idx >= g_pub_count) return 0u;
    uint32_t sz = g_pub_sizes[idx];
    if (sz < 16ul || sz > ADV_ROM_MAX_BYTES) return 0u;
    uint32_t off = 0ul, crc = 0xFFFFFFFFul;
    uint8_t req[8]; req[0] = EN_C_GET_ROM; req[1] = idx;
    fb_draw_text_row(136u, 8u, PSTR("DOWNLOADING CART... "), COL_CYAN, COL_BLACK, 1u, 1u);
    g_cart_in_spiram = 0u; /* SPI bank 1 no longer holds the running cart */
    while (off < sz) {
        wr_le32(req + 2u, off); wr_le16(req + 6u, 192u);
        if (!emunet_send(req, sizeof(req))) return 0u;
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (!emunet_wait_msg(EN_S_ROM_DATA, 180u, &d, &dl) || dl < 6u || d[1] != idx) return 0u;
        if (rd_le32(d + 2u) != off) return 0u;
        uint16_t clen = (uint16_t)(dl - 6u); if (clen == 0u) break;
        if ((uint32_t)clen > sz - off) clen = (uint16_t)(sz - off);
        crc = crc32_update(crc, d + 6u, clen);
        UosSpiWrite(1u, (uint16_t)off, d + 6u, clen);
        off += clen;
    }
    if (off != sz) return 0u;
    crc ^= 0xFFFFFFFFul;
    if (g_pub_crcs[idx] != 0ul && crc != g_pub_crcs[idx]) return 0u;
    return load_adv_from_spiram(sz, crc, g_pub_names[idx]);
}
static uint8_t emunet_fetch_rooms(void) {
    g_room_count = 0u;
    if (!emunet_connect()) return 0u;
    uint8_t req[1] = { EN_C_LIST_ROOMS };
    if (!emunet_send(req, 1u)) return 0u;
    const uint8_t *d = 0; uint16_t dl = 0u;
    if (!emunet_wait_msg(EN_S_ROOM_LIST, 180u, &d, &dl) || dl < 2u) return 0u;
    uint8_t cnt = d[1]; if (cnt > NET_MAX_ROOMS) cnt = NET_MAX_ROOMS;
    uint16_t pos = 2u;
    for (uint8_t i = 0u; i < cnt && (uint16_t)(pos + 22u) <= dl; i++) {
        g_room_ids[i] = d[pos]; g_room_sizes[i] = rd_le32(d + pos + 2u); g_room_crcs[i] = rd_le32(d + pos + 6u);
        memcpy(g_room_names[i], d + pos + 10u, 12u); g_room_names[i][12] = '\0';
        pos = (uint16_t)(pos + 22u); g_room_count++;
    }
    if (g_room_sel >= g_room_count) g_room_sel = 0u;
    return 1u;
}
static void emunet_leave_room(void) {
    if (g_net_conn) { uint8_t req[1] = { EN_C_LEAVE_ROOM }; (void)emunet_send(req, 1u); }
    g_net_state = g_net_conn ? NET_LOBBY : NET_OFFLINE;
}
static void net_reset_lockstep(void) {
    memset(g_net_ring, 0, sizeof(g_net_ring));
    g_net_exec_step = 0u; g_net_send_step = 0u;
    g_net_p1_j = 0u; g_net_p2_j = 0u; g_net_accum_j = 0u; g_net_subframe = 0u;
    for (uint8_t i = 0u; i < 2u; i++) {
        uint8_t pkt[5]; pkt[0] = EN_C_INPUT; wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, 0u);
        (void)emunet_send(pkt, sizeof(pkt));
    }
}
static void restore_live_video(void) {
    u1802_video_set_palette(U1802_PAL_PIXIE);
    g_need_redraw = 1u; g_scan_y = 0u;
}

static uint8_t ep_cb_send(const void *data, uint16_t len) { return emunet_send((const uint8_t *)data, len); }
static uint8_t ep_cb_poll(uint8_t *ev, const uint8_t **data, uint16_t *len) {
    coproc_rsp_umx_io_t r; if (!emunet_poll(&r, data, len)) { *ev = 0u; return 0u; }
    *ev = r.ev_type; return 1u;
}
static void ep_cb_draw_text(uint16_t y, uint8_t x, const char *s, uint8_t fg, uint8_t bg, uint8_t is_pgm) {
    fb_draw_text_row(y, x, s, fg, bg, is_pgm, 1u);
}
static uint16_t ep_cb_step_joy(void) { WaitVsync(1u); UosAudioService(); ReadControllers(); return ReadJoypad(0); }
static void ep_cb_refresh_pub(void) { (void)emunet_fetch_public_list(); }
static uint8_t ep_cb_pub_cnt(void) { return g_pub_count; }
static uint8_t ep_cb_pub_info(uint8_t idx, char nm[13], uint32_t *sz, uint32_t *crc) {
    if (idx >= g_pub_count) return 0u;
    memcpy(nm, g_pub_names[idx], 13u); *sz = g_pub_sizes[idx]; *crc = g_pub_crcs[idx]; return 1u;
}
static uint8_t ep_cb_sd_cnt(void) { return g_sd_count; }
static uint8_t ep_cb_sd_name(uint8_t idx, char nm[13]) {
    if (idx >= g_sd_count) return 0u;
    memcpy(nm, g_sd_names[idx], 13u); return 1u;
}
static uint8_t ep_cb_stage_sd(uint8_t idx, uint32_t *sz, uint32_t *crc) {
    if (idx >= g_sd_count || !load_adv_from_sd(g_sd_names[idx]) || !g_cart_in_spiram) return 0u;
    *sz = g_prog_size; *crc = g_prog_crc32; return 1u;
}
static uint8_t ep_cb_fetch_pub(uint8_t idx, uint32_t *sz, uint32_t *crc) {
    if (!emunet_download_public_rom(idx) || !g_cart_in_spiram) return 0u;
    *sz = g_prog_size; *crc = g_prog_crc32; return 1u;
}
static uint8_t ep_cb_has_spi(uint32_t sz, uint32_t crc) {
    return (g_cart_in_spiram && g_prog_size == sz && g_prog_crc32 == crc) ? 1u : 0u;
}
static uint8_t ep_cb_boot_match(uint8_t seat, uint32_t sz, uint32_t crc, const char *nm) {
    if (!load_adv_from_spiram(sz, crc, nm)) { emunet_leave_room(); return 0u; }
    g_net_role = seat; g_net_state = NET_PLAYING; net_reset_lockstep();
    g_in_browser = 0u; restore_live_video(); g_prev_joy0 = ReadJoypad(0); return 1u;
}
static void ep_cb_spi_rd(uint16_t off, uint8_t *dst, uint16_t len) { UosSpiRead(1u, off, dst, len); }
static void ep_cb_spi_wr(uint16_t off, const uint8_t *src, uint16_t len) {
    g_cart_in_spiram = 0u; /* party ROM transfer overwrites the staged cart; boot_match re-validates */
    UosSpiWrite(1u, off, src, len);
}

static const emunet_party_ops_t g_ep_ops = {
    ep_cb_send, ep_cb_poll, emunet_connect, emunet_leave_room,
    fb_fill_rows, ep_cb_draw_text, ep_cb_step_joy,
    ep_cb_refresh_pub, ep_cb_pub_cnt, ep_cb_pub_info,
    ep_cb_sd_cnt, ep_cb_sd_name, ep_cb_stage_sd, ep_cb_fetch_pub,
    ep_cb_has_spi, ep_cb_boot_match, ep_cb_spi_rd, ep_cb_spi_wr,
    ADV_ROM_MAX_BYTES,
    COL_BLACK, COL_RED, COL_BLUE, COL_WHITE, COL_LGRAY, COL_YELLOW, COL_GREEN, COL_RED
};

static uint8_t emunet_host_room(void) {
    if (!g_cart_in_spiram || !g_prog_size || g_prog_size > ADV_ROM_MAX_BYTES) return 0u;
    if (!emunet_connect()) return 0u;
    uint8_t req[21]; memset(req, 0, sizeof(req));
    req[0] = EN_C_CREATE_ROOM; wr_le32(req + 1u, g_prog_size); wr_le32(req + 5u, g_prog_crc32);
    for (uint8_t i = 0u; i < 12u && g_prog_name[i]; i++) req[9u + i] = (uint8_t)g_prog_name[i];
    if (!emunet_send(req, sizeof(req))) return 0u;
    const uint8_t *d = 0; uint16_t dl = 0u;
    if (!emunet_wait_msg(EN_S_ROOM_JOINED, 180u, &d, &dl) || dl < 4u || d[1] != 0u) return 0u;
    g_ep_room_id = d[2]; g_ep_seat = 0u; g_net_role = 0u;
    fb_draw_text_row(136u, 8u, PSTR("WAITING FOR P2...   "), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(146u, 8u, PSTR("B/SEL: CANCEL ROOM  "), COL_LGRAY, COL_BLACK, 1u, 1u);
    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        uint16_t j = ReadJoypad(0), pr = (uint16_t)(j & (uint16_t)~g_prev_joy0); g_prev_joy0 = j;
        if (pr & (BTN_B | BTN_SELECT)) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x03u && dl >= 1u) {
            if (d[0] == EN_S_ROM_REQ && dl >= 5u) {
                uint32_t roff = rd_le32(d + 1u);
                if (roff < g_prog_size) {
                    uint16_t rlen = (g_prog_size - roff > 192ul) ? 192u : (uint16_t)(g_prog_size - roff);
                    uint8_t pkt[5u + 192u]; pkt[0] = EN_C_ROM_CHUNK; wr_le32(pkt + 1u, roff);
                    UosSpiRead(1u, (uint16_t)roff, pkt + 5u, rlen);
                    (void)emunet_send(pkt, (uint16_t)(5u + rlen));
                }
            } else if (d[0] == EN_S_MATCH_START) {
                return ep_cb_boot_match(0u, g_prog_size, g_prog_crc32, g_prog_name);
            }
        }
    }
}
static uint8_t emunet_join_room(uint8_t idx) {
    return (idx < g_room_count) ? emunet_party_join(&g_ep_ops, g_room_ids[idx]) : 0u;
}

static void draw_browser_ui(void) {
    u1802_video_set_palette(U1802_PAL_MENU);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLACK);
    fb_fill_rows(0u, 15u, COL_RED);
    fb_draw_text_row(4u, 2u, PSTR("U1802 COSMAC MULTI  "), COL_YELLOW, COL_RED, 1u, 0u);
    fb_fill_rows(16u, 11u, COL_DGRAY);
    fb_draw_text_row(18u, 2u,   PSTR("[SD]"),     g_menu_tab == TAB_SD      ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(18u, 36u,  PSTR("[PUBLIC]"), g_menu_tab == TAB_PUBLIC  ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);
    fb_draw_text_row(18u, 96u,  PSTR("[NET2P]"),  g_menu_tab == TAB_NETPLAY ? COL_YELLOW : COL_LGRAY, COL_DGRAY, 1u, 0u);

    char line[27];
    if (g_menu_tab == TAB_SD) {
        fb_draw_text_row(30u, 2u, PSTR("VIP/ST2/MPT02/VIS/TELMC"), COL_CYAN, COL_BLACK, 1u, 1u);
        if (g_sd_count == 0u) {
            fb_draw_text_row(52u, 6u, PSTR("NO .BIN/.MV ON SD"), COL_LGRAY, COL_BLACK, 1u, 1u);
        } else {
            uint8_t start = (g_sd_sel >= 11u) ? (uint8_t)(g_sd_sel - 10u) : 0u;
            for (uint8_t row = 0u; row < 12u; row++) {
                uint8_t idx = (uint8_t)(start + row);
                if (idx >= g_sd_count) break;
                uint8_t sel = (idx == g_sd_sel);
                uint16_t yy = (uint16_t)(42u + row * 10u);
                if (sel) fb_fill_rows(yy - 1u, 9u, COL_BLUE);
                line[0] = sel ? '>' : ' '; line[1] = ' ';
                strncpy(line + 2, g_sd_names[idx], 12); line[14] = '\0';
                fb_draw_text_row(yy, 2u, line, sel ? COL_YELLOW : COL_WHITE, sel ? COL_BLUE : COL_BLACK, 0u, 0u);
            }
        }
        fb_draw_text_row(172u, 2u, PSTR("A:PLAY  X:HOST 2P"), COL_GREEN, COL_BLACK, 1u, 1u);
    } else if (g_menu_tab == TAB_PUBLIC) {
        fb_draw_text_row(30u, 2u, PSTR("EMUNET COSMAC 1802"), COL_CYAN, COL_BLACK, 1u, 1u);
        if (g_pub_count == 0u) fb_draw_text_row(52u, 6u, PSTR("NO PUBLIC CARTS"), COL_LGRAY, COL_BLACK, 1u, 1u);
        else {
            uint8_t start = (g_pub_sel >= 11u) ? (uint8_t)(g_pub_sel - 10u) : 0u;
            for (uint8_t row = 0u; row < 12u; row++) {
                uint8_t idx = (uint8_t)(start + row);
                if (idx >= g_pub_count) break;
                uint8_t sel = (idx == g_pub_sel);
                uint16_t yy = (uint16_t)(42u + row * 10u);
                if (sel) fb_fill_rows(yy - 1u, 9u, COL_BLUE);
                line[0] = sel ? '>' : ' '; line[1] = ' ';
                strncpy(line + 2, g_pub_names[idx], 12); line[14] = '\0';
                fb_draw_text_row(yy, 2u, line, sel ? COL_YELLOW : COL_WHITE, sel ? COL_BLUE : COL_BLACK, 0u, 0u);
            }
        }
        fb_draw_text_row(172u, 2u, PSTR("A:PLAY  X:HOST  Y:REFR"), COL_GREEN, COL_BLACK, 1u, 1u);
    } else {
        fb_draw_text_row(30u, 2u, PSTR("EMUNET 2P COSMAC 1802"), COL_CYAN, COL_BLACK, 1u, 1u);
        if (g_room_count == 0u) {
            fb_draw_text_row(52u, 6u, PSTR("NO OPEN ROOMS"), COL_LGRAY, COL_BLACK, 1u, 1u);
            fb_draw_text_row(64u, 6u, PSTR("PRESS X TO OPEN PARTY"), COL_YELLOW, COL_BLACK, 1u, 1u);
        } else {
            for (uint8_t row = 0u; row < g_room_count && row < 8u; row++) {
                uint8_t sel = (row == g_room_sel);
                uint16_t yy = (uint16_t)(42u + row * 12u);
                if (sel) fb_fill_rows(yy - 1u, 10u, COL_BLUE);
                line[0] = sel ? '>' : ' '; line[1] = ' ';
                strncpy(line + 2, g_room_names[row], 12); line[14] = '\0';
                fb_draw_text_row(yy, 2u, line, sel ? COL_YELLOW : COL_WHITE, sel ? COL_BLUE : COL_BLACK, 0u, 0u);
            }
        }
        fb_draw_text_row(172u, 2u, PSTR("A:JOIN  X:PARTY  Y:REFR"), COL_GREEN, COL_BLACK, 1u, 1u);
    }
    fb_draw_text_row(184u, 2u, PSTR("L/R:TABS  IN-GAME L+R:MENU"), COL_LGRAY, COL_BLACK, 1u, 1u);
}

static void browser_enter_tab(uint8_t tab) {
    g_menu_tab = tab; draw_browser_ui();
    if (tab == TAB_PUBLIC) {
        fb_draw_text_row(52u, 6u, PSTR("CONNECTING EMUNET..."), COL_YELLOW, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_public_list(); draw_browser_ui();
    } else if (tab == TAB_NETPLAY) {
        fb_draw_text_row(52u, 6u, PSTR("LOADING ROOMS...    "), COL_YELLOW, COL_BLACK, 1u, 1u);
        (void)emunet_fetch_rooms(); draw_browser_ui();
    }
}

static void run_sd_browser(void) {
    uint8_t saved_running = g_emu_running;
    g_in_browser = 1u;
    if (g_net_state == NET_PLAYING) emunet_leave_room();
    sd_scan_roms();
    if (g_sd_sel >= g_sd_count) g_sd_sel = 0u;
    draw_browser_ui();
    g_prev_joy0 = ReadJoypad(0);

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        uint16_t j = ReadJoypad(0);
        uint16_t pressed = (uint16_t)(j & (uint16_t)~g_prev_joy0); g_prev_joy0 = j;

        if (pressed & (BTN_LEFT | BTN_SL)) { browser_enter_tab((g_menu_tab == 0u) ? TAB_NETPLAY : (uint8_t)(g_menu_tab - 1u)); continue; }
        if (pressed & (BTN_RIGHT | BTN_SR)) { browser_enter_tab((uint8_t)((g_menu_tab + 1u) % 3u)); continue; }

        if (g_menu_tab == TAB_SD) {
            if ((pressed & BTN_UP) && g_sd_count > 0u) { g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(g_sd_count - 1u) : (uint8_t)(g_sd_sel - 1u); draw_browser_ui(); }
            else if ((pressed & BTN_DOWN) && g_sd_count > 0u) { g_sd_sel = (uint8_t)((g_sd_sel + 1u) % g_sd_count); draw_browser_ui(); }
            else if ((pressed & (BTN_A | BTN_START | BTN_X)) && g_sd_count > 0u) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                fb_draw_text_row(156u, 8u, PSTR("LOADING CART...     "), COL_CYAN, COL_BLACK, 1u, 1u);
                if (load_adv_from_sd(g_sd_names[g_sd_sel])) {
                    if (host_after) { if (emunet_host_room()) { g_in_browser = 0u; return; } draw_browser_ui(); continue; }
                    g_in_browser = 0u; restore_live_video(); g_prev_joy0 = ReadJoypad(0); return;
                }
                fb_draw_text_row(156u, 8u, PSTR("LOAD FAILED!        "), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); draw_browser_ui();
            }
        } else if (g_menu_tab == TAB_PUBLIC) {
            if ((pressed & BTN_UP) && g_pub_count > 0u) { g_pub_sel = (g_pub_sel == 0u) ? (uint8_t)(g_pub_count - 1u) : (uint8_t)(g_pub_sel - 1u); draw_browser_ui(); }
            else if ((pressed & BTN_DOWN) && g_pub_count > 0u) { g_pub_sel = (uint8_t)((g_pub_sel + 1u) % g_pub_count); draw_browser_ui(); }
            else if (pressed & BTN_Y) { g_net_conn = 0u; browser_enter_tab(TAB_PUBLIC); }
            else if ((pressed & (BTN_A | BTN_START | BTN_X)) && g_pub_count > 0u) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                if (emunet_download_public_rom(g_pub_sel)) {
                    if (host_after) { if (emunet_host_room()) { g_in_browser = 0u; return; } draw_browser_ui(); continue; }
                    g_in_browser = 0u; restore_live_video(); g_prev_joy0 = ReadJoypad(0); return;
                }
                fb_draw_text_row(156u, 8u, PSTR("DOWNLOAD FAILED!    "), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); draw_browser_ui();
            }
        } else {
            if ((pressed & BTN_UP) && g_room_count > 0u) { g_room_sel = (g_room_sel == 0u) ? (uint8_t)(g_room_count - 1u) : (uint8_t)(g_room_sel - 1u); draw_browser_ui(); }
            else if ((pressed & BTN_DOWN) && g_room_count > 0u) { g_room_sel = (uint8_t)((g_room_sel + 1u) % g_room_count); draw_browser_ui(); }
            else if (pressed & BTN_Y) browser_enter_tab(TAB_NETPLAY);
            else if (pressed & BTN_X) { if (emunet_party_create(&g_ep_ops)) { g_in_browser = 0u; return; } browser_enter_tab(TAB_NETPLAY); }
            else if ((pressed & (BTN_A | BTN_START)) && g_room_count > 0u) {
                if (emunet_join_room(g_room_sel)) { g_in_browser = 0u; return; }
                fb_draw_text_row(156u, 8u, PSTR("JOIN FAILED!        "), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u); browser_enter_tab(TAB_NETPLAY);
            }
        }
        if ((pressed & BTN_B) && saved_running && g_emu_running) {
            g_emu_running = 1u; g_in_browser = 0u; restore_live_video(); g_prev_joy0 = ReadJoypad(0); return;
        }
    }
}

static uint8_t encode_adv_pad(uint16_t j) {
    uint8_t p = 0u;
    if (j & BTN_UP)             p |= 0x01u;
    if (j & BTN_DOWN)           p |= 0x02u;
    if (j & BTN_LEFT)           p |= 0x04u;
    if (j & BTN_RIGHT)          p |= 0x08u;
    if (j & (BTN_A | BTN_X))    p |= 0x10u;
    if (j & (BTN_B | BTN_Y))    p |= 0x20u;
    if (j & BTN_SELECT)         p |= 0x40u;
    if (j & BTN_START)          p |= 0x80u;
    return p;
}

static void adv_pull_video_strips(void) {
    uint16_t scanned = 0u, y = g_scan_y;
    for (uint8_t sent = 0u; sent < 24u && scanned < ADV_FB_READ_LINES; sent++) {
        if (!cp_uart_safe_now(0u)) break;
        if (y >= ADV_FB_READ_LINES) y = 0u;
        uint16_t want = (uint16_t)(ADV_FB_READ_LINES - y);
        if (want > 64u) want = 64u;
        if (want > (uint16_t)(ADV_FB_READ_LINES - scanned)) want = (uint16_t)(ADV_FB_READ_LINES - scanned);
        coproc_cmd_fb_read_lines_t req = { y, want, COPROC_FB_PACK_DIRTY_RLE, COPROC_FB_READ_CAP256(1u) };
        if (!cp_send_cmd(COPROC_CMD_FB_READ_LINES, &req, sizeof(req), COPROC_RSP_FB_LINES)) break;
        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        uint16_t plen = g_rx.hdr.length, mbytes = (uint16_t)((want + 7u) >> 3);
        uint16_t pos = (uint16_t)(sizeof(coproc_rsp_fb_lines_t) + mbytes);
        if (plen < pos) { y = (uint16_t)(y + want); scanned = (uint16_t)(scanned + want); continue; }
        coproc_rsp_fb_lines_t rsp; memcpy(&rsp, pl, sizeof(rsp));
        uint16_t lc = (rsp.line_count > want) ? want : rsp.line_count;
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
                    while (run-- && out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = v;
                } else {
                    uint8_t lit = ctrl;
                    while (lit-- && pos < plen) {
                        uint8_t v = pl[pos++];
                        if (out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = v;
                    }
                }
            }
            while (out_x < COLECO_FB_STRIDE) g_row_buf[out_x++] = 0u;
            fb_write_row((uint16_t)(y + i), g_row_buf);
        }
        if (lc == 0u) lc = 1u;
        y = (uint16_t)(y + lc); if (y >= ADV_FB_READ_LINES) y = 0u;
        scanned = (uint16_t)(scanned + lc);
    }
    g_scan_y = (uint8_t)y;
}

int main(void) {
    DDRC = 0xFFu; PORTC = 0x00u;
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    spi_restore_fast(); SpiRamInit();
    PORTA &= (uint8_t)~_BV(PA4);
    SPDR = 0x01u; while (!(SPSR & _BV(SPIF))) {}
    SPDR = 0x40u; while (!(SPSR & _BV(SPIF))) {}
    PORTA |= _BV(PA4);

    UosSpiInit(); InitializeVideoMode(); UosAudioInit();

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    fb_fill_rows(0u, COLECO_FB_H, COL_BLACK);
    fb_fill_rows(4u, 2u, COL_RED);
    fb_fill_rows(8u, 2u, COL_ORANGE);
    fb_draw_text_row(24u, 8u, PSTR("U1802 COSMAC MULTI  "), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(42u, 8u, PSTR("1802+CDP1861/1864  "),   COL_WHITE,  COL_BLACK, 1u, 1u);
    fb_draw_text_row(60u, 8u, PSTR("MOUNTING SD CARD.."),   COL_LGRAY,  COL_BLACK, 1u, 1u);

    (void)sd_mount_safe();
    if (!uadv_coproc_init()) {
        char err[24]; strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u)); err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(92u, 8u, err, COL_RED, COL_BLACK, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    run_sd_browser();

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        uint16_t j0 = ReadJoypad(0), j1 = ReadJoypad(1);
        uint16_t pressed0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0); g_prev_joy0 = j0;

        if ((j0 & (BTN_SL | BTN_SR)) == (BTN_SL | BTN_SR) && (pressed0 & (BTN_SL | BTN_SR))) {
            if (g_net_state == NET_PLAYING) {
                u1802_video_set_palette(U1802_PAL_MENU);
                uint8_t act = emunet_party_pause_prompt(&g_ep_ops);
                if (act == EP_PAUSE_RESUME) { restore_live_video(); continue; }
                if (act == EP_PAUSE_LOBBY) {
                    g_net_state = NET_LOBBY; g_in_browser = 1u;
                    if (!emunet_party_resume(&g_ep_ops)) run_sd_browser();
                    continue;
                }
            }
            run_sd_browser(); continue;
        }

        if (g_net_state == NET_PLAYING) {
            g_net_accum_j |= j0;
            if (g_net_subframe == 0u) {
                uint8_t slot = (uint8_t)(g_net_exec_step & (NET_RING_SIZE - 1u));
                uint16_t wait_frames = 0u; uint8_t resend_cnt = 0u;
                for (;;) {
                    coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
                    while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                        if (rsp.ev_type != 0x03u || dl < 1u) continue;
                        if (d[0] == EP_S_LOBBY_RETURN) {
                            g_net_state = NET_LOBBY; g_in_browser = 1u; u1802_video_set_palette(U1802_PAL_MENU);
                            if (!emunet_party_resume(&g_ep_ops)) run_sd_browser();
                            goto next_frame;
                        }
                        if (d[0] == EN_S_PEER_LEFT) { emunet_leave_room(); run_sd_browser(); goto next_frame; }
                        if (d[0] == EN_S_STEP_INPUTS && dl >= 7u) {
                            uint16_t st = rd_le16(d + 1u);
                            if ((uint16_t)(st - g_net_exec_step) < NET_RING_SIZE) {
                                uint8_t si = (uint8_t)(st & (NET_RING_SIZE - 1u));
                                g_net_ring[si].step = st; g_net_ring[si].p1 = rd_le16(d + 3u);
                                g_net_ring[si].p2 = rd_le16(d + 5u); g_net_ring[si].valid = 1u;
                            }
                        }
                    }
                    if (g_net_ring[slot].valid && g_net_ring[slot].step == g_net_exec_step) break;
                    WaitVsync(1u); UosAudioService(); ReadControllers();
                    uint16_t cj = ReadJoypad(0);
                    if ((cj & (BTN_SL | BTN_SR)) == (BTN_SL | BTN_SR)) { g_prev_joy0 = cj; run_sd_browser(); goto next_frame; }
                    g_prev_joy0 = cj;
                    if (++resend_cnt >= 15u) {
                        resend_cnt = 0u; uint8_t rp[5]; rp[0] = EN_C_INPUT;
                        wr_le16(rp + 1u, g_net_exec_step); wr_le16(rp + 3u, g_net_accum_j);
                        (void)emunet_send(rp, sizeof(rp));
                    }
                    if (++wait_frames >= 600u) { emunet_leave_room(); run_sd_browser(); goto next_frame; }
                }
                g_net_p1_j = g_net_ring[slot].p1; g_net_p2_j = g_net_ring[slot].p2;
                g_net_ring[slot].valid = 0u; g_net_exec_step++;
                uint8_t pkt[5]; pkt[0] = EN_C_INPUT; wr_le16(pkt + 1u, g_net_send_step++); wr_le16(pkt + 3u, g_net_accum_j);
                (void)emunet_send(pkt, sizeof(pkt)); g_net_accum_j = 0u;
            }
            if (++g_net_subframe >= NET_STEP_FRAMES) g_net_subframe = 0u;
            j0 = g_net_p1_j; j1 = g_net_p2_j;
        }

        adv_pull_video_strips();

        uint8_t buf[sizeof(coproc_cmd_vm_step_t) + 16u];
        coproc_cmd_vm_step_t st; memset(&st, 0, sizeof(st));
        st.fuel_limit = 65535u;
        st.in_offset  = C1802_VM_host_in; st.in_bytes = 16u;
        st.out_offset = C1802_VM_host_status; st.out_bytes = 0u;
        st.reset_pc   = g_need_reset_pc;
        uint8_t hi[16]; memset(hi, 0, sizeof(hi));
        hi[0] = encode_adv_pad(j0);
        hi[1] = encode_adv_pad(j1);
        hi[2] = (uint8_t)((g_need_redraw ? 1u : 0u) | (g_need_reset_pc ? 2u : 0u) |
                          (g_net_state == NET_PLAYING ? 4u : 0u));
        hi[3] = g_mach_type;
        hi[4] = (uint8_t)(g_prog_size & 0xFFul);
        hi[5] = (uint8_t)((g_prog_size >> 8) & 0xFFul);
        if (hi[2] & 3u) {
            /* The VM answers a redraw/reset step with the bezel only and no guest frame.
             * Give it its own step so the frame below still runs: otherwise the peer that
             * redrew (pause/menu return) falls one guest frame behind in netplay. */
            memcpy(buf, &st, sizeof(st)); memcpy(buf + sizeof(st), hi, 16u);
            (void)cp_send_cmd(COPROC_CMD_VM_STEP, buf, sizeof(buf), COPROC_RSP_VM_RESULT);
            st.reset_pc = 0u;
            hi[2] = (uint8_t)(hi[2] & (uint8_t)~3u);
        }
        g_need_reset_pc = 0u; g_need_redraw = 0u;
        memcpy(buf, &st, sizeof(st)); memcpy(buf + sizeof(st), hi, 16u);
        (void)cp_send_cmd_flags(COPROC_CMD_VM_STEP, COPROC_FLAG_NO_ACK, buf, sizeof(buf), 0u);
    next_frame:;
    }
}
