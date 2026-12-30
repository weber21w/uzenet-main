/*
 * U800XL — Atari 800XL (1983) Emulator for Uzebox + UzeNet Coprocessor
 *
 * Architecture (100% generic coprocessor primitives — ZERO Atari 800XL firmware hardcoding!):
 *   - MOS 6502C (SALLY) @ 1.7897725 MHz (29,868 cyc/frame) via COPROC_CPU_6502 + CPU_MEM_MAP
 *   - Client-side vmcc IO_HOOK_VM (a800_io_vm.c) trapping $D000-$D7FF:
 *       * ANTIC ($D400-$D40F): Display List DMA (Modes 2/6/7/D/E/F + Blank/LMS/JMP/JVB + VBI NMI)
 *         driving COPROC_FB_OP_GLYPH_RUN / RECT / BLIT_COPY on 160x192 4bpp!
 *       * GTIA ($D000-$D01F): 128-color -> 16-color Atari NTSC palette + 4 Hardware Players (P0..3)
 *         + 4 Hardware Missiles (M0..3) + Hardware Collision Latches (M0PL..P3PL, HITCLR)
 *       * POKEY ($D200-$D20F): 4-channel audio -> 4 generic APU voices (PULSE + LFSR) + RANDOM + KBD IRQ
 *       * PIA ($D300-$D303): Dual P1/P2 Atari digital joysticks
 *   - Built-in Clean-Room Open Atari 800XL OS + iconic Blue-Screen <ATARI BASIC> fallback,
 *     with automatic real 16 KiB ATARIXL.ROM detection on SD card
 *   - Supports .A8 (8K/16K), .CAR (auto-strips 16-byte CART header), and .XEX ($FF $FF executable)
 *   - 4-channel POKEY audio @ 15,734 Hz via FAST16 ADPCM4 -> HSync double-buffered PCM
 *   - Full SNES P1/P2 Joypad + Uzebox PS/2 / Web Keyboard support
 *   - 3-tab Browser ([SD] / [PUBLIC] / [NET2P]) with UzeNet Public catalog, Host->Client ROM
 *     transfer, and 2-player lockstep netplay on platform "a800"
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
#include "videoMode2600/videoMode2600.h"
#include "kernel/petitfatfs/pff.h"

#include "coproc/uzenet_coproc.h"
#include "coproc/un_coproc_avr.h"
#include "coproc/un_coproc_boot.h"
#include "coproc/un_pa7.h"
#include "../common/emunet_party.h"
#include "a800_io_vm_gen.h"
#include "a800_os_gen.h"

extern volatile uint8_t sync_phase;
extern volatile uint8_t sync_pulse;

/* Arena slot assignments (must match a800_io_vm.c!) */
#define SLOT_VM_DATA          0u
#define SLOT_VM_CODE          1u
#define SLOT_FONT4            2u
#define SLOT_FONT8            3u
#define SLOT_LUT_C1           4u
#define SLOT_LUT_C2           5u
#define SLOT_LUT_C3           6u
#define SLOT_RAM_HI           7u  /* Optional 32 KiB ($4000-$BFFF) on 64K hosts -> 64K 130XE/800XL! */

#define U800_RAM_HI_BYTES     32768u
#define U800_CART_MAX         131088ul /* up to 128 KiB + 16 B .CAR header (XEGS/AtariMax/5200) */
#define U800_SPIRAM_MAX       65536ul  /* SPI RAM Bank 1 capacity (64 KiB) */
#define U800_FLASH_OS         0x00000ul /* Pages 0..3: 16K ATARIXL.ROM (or Page 3: 4K Clean-Room OS) */
#define U800_FLASH_OS_4K      0x03000ul /* Page 3: $F000-$FFFF Clean-Room OS */
#define U800_FLASH_BASIC      0x04000ul /* Pages 4..5: optional 8K ATARIBAS.ROM ($A000-$BFFF) */
#define U800_FLASH_5200_BIOS  0x06000ul /* Page 6: 2K Atari 5200 BIOS ($F800-$FFFF, mirrored) */
#define U800_FLASH_CART       0x08000ul /* Pages 8..39: up to 128 KiB Cart ROM */
#define U800_FLASH_CART_PAGE  8u
#define U800_FLASH_SCRATCH_SZ 163840ul  /* 40 pages (160 KiB): OS + BASIC + 5200 + 128K Cart */
static uint32_t g_flash_base    = 0ul;
static uint16_t g_flash_base_pg = 0u;

/* Cartridge mapper types */
#define MAP_NONE              0u
#define MAP_STD_8K            1u
#define MAP_STD_16K           2u
#define MAP_XEGS              3u  /* 32K/64K/128K: $D500 wr -> 8K @ $8000, fixed last @ $A000 */
#define MAP_MEGACART          4u  /* 16K..128K: $D500 wr -> 16K @ $8000-$BFFF */
#define MAP_ATARIMAX          5u  /* AtariMax 128K / Williams 32K/64K: $D500+N -> 8K @ $A000 */
#define MAP_5200_32K          6u  /* Atari 5200 32K flat ($4000-$BFFF) */
#define MAP_5200_16K_1C       7u  /* Atari 5200 16K 1-chip ($4000-$7FFF & $8000-$BFFF) */
#define MAP_5200_16K_2C       8u  /* Atari 5200 16K 2-chip ($4000/$6000 & $8000/$A000) */
#define MAP_5200_8K           9u  /* Atari 5200 8K/4K mirrored */

/* Browser Menu UI palette indices (U800_PAL_MENU) */
#define COL_BLACK     0u
#define COL_DGRAY     1u
#define COL_LGRAY     2u
#define COL_WHITE     3u
#define COL_BROWN     4u
#define COL_YELLOW    5u
#define COL_ORANGE    6u
#define COL_RED       7u
#define COL_PINK      8u
#define COL_PURPLE    9u
#define COL_BLUE     10u
#define COL_SKYBLUE  11u
#define COL_CYAN     12u
#define COL_DGREEN   13u
#define COL_GREEN    14u
#define COL_OLIVE    15u

#define U800_RX_CAP     512u
#define U800_FRAME_CYC  29868ul /* 1.7897725 MHz / 60 Hz NTSC VBI (262 * 114) */
#define U800_MAX_ROMS   15u     /* +1 virtual "<ATARI BASIC>" entry */
#define U800_MAX_PUB    8u
#define U800_MAX_ROOMS  6u
#define U800_NET_CHUNK  192u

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
#define EMUNET_SID      0x55454D55ul /* "UEMU" */
#define UMX_SVC_EMUNET  0x09u
#define UMX_FLAG_UNREL  0x01u

/* Emunet App Opcodes */
#define EN_C_HELLO        0x01u
#define EN_C_LIST_ROMS    0x10u
#define EN_C_GET_ROM      0x11u
#define EN_C_GET_SYS_ROM  0x12u
#define EN_C_LIST_ROOMS   0x20u
#define EN_C_CREATE_ROOM  0x21u
#define EN_C_JOIN_ROOM    0x22u
#define EN_C_LEAVE_ROOM   0x23u
#define EN_C_ROM_STATUS   0x24u
#define EN_C_ROM_CHUNK    0x25u
#define EN_C_ROM_ACK      0x26u
#define EN_C_INPUT        0x30u

#define EN_S_HELLO_OK     0x81u
#define EN_S_ROM_LIST     0x90u
#define EN_S_ROM_DATA     0x91u
#define EN_S_SYS_ROM_DATA 0x92u
#define EN_S_ROOM_LIST    0xA0u
#define EN_S_ROOM_JOINED  0xA1u
#define EN_S_PEER_JOINED  0xA2u
#define EN_S_PEER_LEFT    0xA3u
#define EN_S_ROM_REQ      0xA4u
#define EN_S_ROM_CHUNK    0xA5u
#define EN_S_MATCH_START  0xA6u
#define EN_S_STEP_INPUTS  0xB0u

#define TAB_SD       0u
#define TAB_PUBLIC   1u
#define TAB_NETPLAY  2u

#define NET_OFF      0u
#define NET_PLAYING  1u

#define NET_STEP_FRAMES 2u
#define NET_LEAD_STEPS  2u
#define NET_RING_SIZE   8u

/* Embedded UzeNet ROM identity so web emulator auto-routes /emunet/ws */
static const char k_uzenet_rom_id[] PROGMEM __attribute__((used)) = "UZROMID1U800X001";

static const uint8_t hud_font5x7[95][5] PROGMEM = {
#include "font5x7.inc"
};

/* =========================================================================
 * Global State
 * ========================================================================= */
static ucp_avr_rx_t g_rx;
static uint8_t      g_rx_buf[U800_RX_CAP];
static uint8_t      g_io_buf[256];
static uint8_t      g_row_buf[COLECO_FB_STRIDE];
static uint8_t      g_seq = 1u;
static uint8_t      g_cp_ready = 0u;
static uint8_t      g_apu_ready = 0u;
static uint8_t      g_has_sd_os = 0u;
static uint8_t      g_has_basic_rom = 0u; /* 1=SD, 2=NET ATARIBAS.ROM (8K) */
static uint8_t      g_has_5200_bios = 0u; /* 1=SD, 2=NET 5200.ROM (2K) */
static uint8_t      g_has_64k = 0u;       /* 1 = 64 KiB arena (SLOT_RAM_HI 32K -> 64K 130XE/800XL!) */
static uint8_t      g_is_5200 = 0u;       /* 1 = Atari 5200 mode ($C000/$D400/$E800 + 5200 BIOS) */
static uint8_t      g_cart_mapper = MAP_NONE;
static uint8_t      g_cart_banks = 0u;
static uint8_t      g_has_cart = 0u;
static uint8_t      g_is_xex = 0u;
static uint8_t      g_emu_running = 0u;
static uint8_t      g_emu_lost = 0u;      /* a load failed after ARENA_RESET: nothing to resume */
static uint8_t      g_force_pending = 0u; /* CFG_FORCE_REDRAW kept in host_io[6] until a CPU step carries it */
static uint8_t      g_init_err = 0u;
static uint8_t      g_dirty_strips[6];
static uint8_t      g_scan_strip = 0u;
static char         g_cart_name[13];
static uint32_t     g_cart_size = 0ul;
static uint32_t     g_cart_crc32 = 0ul;
static uint16_t     g_prev_joy0 = 0u;
static uint8_t      g_5200_pad_seq = 0u;
static uint8_t      g_5200_pad_code = 0xFFu;
static uint8_t      g_5200_pad_held = 0u;

/* PS/2 Keyboard -> Atari POKEY KBCODE (ASCII for Clean-Room OS) */
static uint8_t      g_kb_ps2_present = 0u;
static uint8_t      g_kb_is_up = 0u;
static uint8_t      g_kb_is_ext = 0u;
static uint8_t      g_kb_shift = 0u;
static uint8_t      g_kb_held = 0u;
static uint8_t      g_kb_code = 0xFFu;
static uint8_t      g_kb_seq = 0u;
static uint8_t      g_kb_menu_req = 0u;
static uint8_t      g_kb_nav_press = 0u; /* bit0=U bit1=D bit2=L bit3=R bit4=ENT bit5=ESC */

/* Menu + UzeNet Public Catalog + 2P Netplay State */
typedef struct {
    uint8_t  idx;
    uint32_t size;
    uint32_t crc32;
    char     name[13];
} pub_rom_t;

typedef struct {
    uint8_t  id;
    uint8_t  players;
    uint32_t size;
    uint32_t crc32;
    char     name[13];
} net_room_t;

typedef struct {
    uint16_t step;
    uint16_t p1;
    uint16_t p2;
    uint8_t  valid;
} net_step_t;

static uint8_t    g_menu_tab = TAB_SD;
static uint8_t    g_net_conn = 0u;
static uint8_t    g_net_state = NET_OFF;
static uint8_t    g_net_seat = 0u;
static uint8_t    g_net_room = 0u;
static pub_rom_t  g_pub_roms[U800_MAX_PUB];
static uint8_t    g_pub_count = 0u;
static uint8_t    g_pub_sel = 0u;
static net_room_t g_rooms[U800_MAX_ROOMS];
static uint8_t    g_room_count = 0u;
static uint8_t    g_room_sel = 0u;

static net_step_t g_net_ring[NET_RING_SIZE];
static uint16_t   g_net_exec_step = 0u;
static uint16_t   g_net_send_step = 0u;
static uint8_t    g_net_subframe = 0u;
static uint16_t   g_net_p1_j = 0u;
static uint16_t   g_net_p2_j = 0u;
static uint16_t   g_net_accum_j = 0u;

/* FAST16 4-bit ADPCM decoder state */
static uint8_t g_adpcm_state = 0u;
static uint8_t g_adpcm_accum = 0x80u;
static const uint8_t k_adpcm4_steps[16] PROGMEM = {
    1u, 2u, 3u, 4u, 6u, 9u, 13u, 18u, 25u, 35u, 49u, 68u, 88u, 106u, 120u, 127u
};
static const int8_t k_adpcm4_adj[8] PROGMEM = {
    -1, -1, -1, 0, 1, 2, 3, 4
};

/* Petit FatFs + SD ROM list (index 0 is always virtual "<ATARI BASIC>") */
static FATFS   g_fs;
static uint8_t g_sd_ok = 0u;
static char    g_sd_names[U800_MAX_ROMS][13];
static uint8_t g_sd_count = 0u; /* number of .A8/.CAR/.XEX files */
static uint8_t g_sd_sel = 0u;   /* 0 = <ATARI BASIC>, 1..g_sd_count = SD carts/exes */

/* =========================================================================
 * Low-level UART Helpers + VBlank Guard
 * ========================================================================= */
static void cp_put(void *u, uint8_t b) {
    (void)u;
    while (!(UCSR0A & _BV(UDRE0))) {}
    UCSR0A |= _BV(TXC0);
    UDR0 = b;
}

static uint8_t cp_next_seq(void) {
    uint8_t s = ++g_seq;
    if (!s) s = ++g_seq;
    return s;
}

static uint8_t cp_uart_safe_now(uint8_t allow_active) {
    if (allow_active) return 1u;
    uint8_t ph = sync_phase;
    uint8_t sp = sync_pulse;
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
            uint8_t b = UDR0;
            if (ucp_avr_rx_feed(&g_rx, b)) {
                if (g_rx.hdr.seq == seq) {
                    return (uint8_t)(g_rx.hdr.opcode == expect_rsp);
                }
                ucp_avr_rx_init(&g_rx, g_rx_buf, sizeof(g_rx_buf));
            }
        }
    }
    return 0u;
}

static uint8_t cp_send_cmd_flags(uint8_t op, uint8_t extra_flags,
                                 const void *pl, uint16_t len, uint8_t expect_rsp) {
    uint8_t seq = cp_next_seq();
    uint8_t fflags = (uint8_t)(COPROC_FLAG_NO_CRC | extra_flags);
    cp_wait_uart_safe((uint8_t)(op == COPROC_CMD_CPU_STEP && !expect_rsp));
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    ucp_avr_tx_frame(op, seq, fflags, pl, len, cp_put, 0);
    if (!expect_rsp) return 1u;
    return cp_wait_rsp(expect_rsp, seq);
}

static uint8_t cp_send_cmd(uint8_t op, const void *pl, uint16_t len, uint8_t expect_rsp) {
    return cp_send_cmd_flags(op, 0u, pl, len, expect_rsp);
}

static uint8_t cp_arena_upload_chunk(uint8_t slot, uint8_t buf_type, uint16_t off,
                                     uint16_t total, const uint8_t *src, uint16_t len,
                                     uint8_t no_ack) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_arena_load_t) + len);
    coproc_cmd_arena_load_t al;
    al.slot_id     = slot;
    al.buf_type    = buf_type;
    al.byte_offset = off;
    al.total_bytes = total;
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

static uint8_t cp_flash_open_scratch(void) {
    coproc_cmd_flash_slot_t fs;
    memset(&fs, 0, sizeof(fs));
    fs.op = COPROC_FSLOT_OP_OPEN;
    memcpy_P(fs.tag, PSTR("U800SCR0"), 8u);
    fs.byte_len = U800_FLASH_SCRATCH_SZ;
    fs.crc32    = 0x800F5CA7ul;
    for (uint8_t tries = 0u; tries < 2u; tries++) {
        if (!cp_send_cmd(COPROC_CMD_FLASH_SLOT, &fs, sizeof(fs), COPROC_RSP_FLASH_SLOT)) return 0u;
        if (g_rx.hdr.length < sizeof(coproc_rsp_flash_slot_t)) return 0u;
        coproc_rsp_flash_slot_t rsp;
        memcpy(&rsp, ucp_avr_rx_payload(&g_rx), sizeof(rsp));
        if (rsp.status == COPROC_FSLOT_ST_MISS) {
            g_flash_base    = rsp.flash_offset;
            g_flash_base_pg = (uint16_t)(g_flash_base >> 12);
            return 1u;
        }
        if (rsp.status == COPROC_FSLOT_ST_HIT) { fs.crc32 ^= 1ul; continue; }
        return 0u;
    }
    return 0u;
}

static uint8_t cp_flash_write_chunk(uint32_t flash_off, const uint8_t *src, uint16_t len) {
    cp_wait_uart_safe(0u);
    uint8_t seq = cp_next_seq();
    uint16_t plen = (uint16_t)(sizeof(coproc_cmd_flash_write_t) + len);
    coproc_cmd_flash_write_t cmd;
    cmd.flash_offset = g_flash_base + flash_off;
    cmd.byte_len     = len;
    cmd.reserved     = 0u;
    uint8_t hdr[COPROC_HDR_SIZE] = {
        COPROC_SYNC_MAGIC, COPROC_CMD_FLASH_WRITE, seq, COPROC_FLAG_NO_CRC,
        (uint8_t)(plen & 0xFFu), (uint8_t)(plen >> 8)
    };
    while (UCSR0A & _BV(RXC0)) (void)UDR0;
    for (uint8_t i = 0u; i < COPROC_HDR_SIZE; i++) cp_put(0, hdr[i]);
    const uint8_t *cp = (const uint8_t *)&cmd;
    for (uint8_t i = 0u; i < (uint8_t)sizeof(cmd); i++) cp_put(0, cp[i]);
    for (uint16_t i = 0u; i < len; i++) cp_put(0, src[i]);
    return cp_wait_rsp(COPROC_RSP_ACK, seq);
}

/* =========================================================================
 * PS/2 Set-2 Keyboard -> Atari POKEY ASCII / KBCODE
 * ========================================================================= */
#define PS2_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t")
#define PS2_WAIT_100NS() asm volatile("lpm\n\t")

static void ps2_start(void) {
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
    for (uint8_t i = 0u; i < 5u; i++) PS2_WAIT_200NS();
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    for (uint8_t i = 0u; i < 5u; i++) PS2_WAIT_200NS();
}

static uint8_t ps2_xfer(uint8_t cmd) {
    uint8_t data = 0u;
    for (uint8_t i = 0u; i < 8u; i++) {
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
    (void)ps2_xfer(0x02u); /* KB_SEND_DEVICE_ID */
    for (uint8_t i = 0u; i < 4u; i++) PS2_WAIT_200NS();
    uint8_t id = ps2_xfer(0x01u); /* KB_SEND_END */
    JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
    JOYPAD_OUT_PORT &= (uint8_t)~_BV(JOYPAD_LATCH_PIN);
    g_kb_ps2_present = (id == 0xCCu) ? 1u : 0u;
}

static uint8_t ps2_to_ascii(uint8_t sc, uint8_t shift) {
    switch (sc) {
        case 0x1Cu: return 'A'; case 0x32u: return 'B'; case 0x21u: return 'C';
        case 0x23u: return 'D'; case 0x24u: return 'E'; case 0x2Bu: return 'F';
        case 0x34u: return 'G'; case 0x33u: return 'H'; case 0x43u: return 'I';
        case 0x3Bu: return 'J'; case 0x42u: return 'K'; case 0x4Bu: return 'L';
        case 0x3Au: return 'M'; case 0x31u: return 'N'; case 0x44u: return 'O';
        case 0x4Du: return 'P'; case 0x15u: return 'Q'; case 0x2Du: return 'R';
        case 0x1Bu: return 'S'; case 0x2Cu: return 'T'; case 0x3Cu: return 'U';
        case 0x2Au: return 'V'; case 0x1Du: return 'W'; case 0x22u: return 'X';
        case 0x35u: return 'Y'; case 0x1Au: return 'Z';
        case 0x45u: return shift ? ')' : '0';
        case 0x16u: return shift ? '!' : '1';
        case 0x1Eu: return shift ? '@' : '2';
        case 0x26u: return shift ? '#' : '3';
        case 0x25u: return shift ? '$' : '4';
        case 0x2Eu: return shift ? '%' : '5';
        case 0x36u: return shift ? '^' : '6';
        case 0x3Du: return shift ? '&' : '7';
        case 0x3Eu: return shift ? '*' : '8';
        case 0x46u: return shift ? '(' : '9';
        case 0x29u: return ' ';
        case 0x5Au: return 0x0Du; /* Enter */
        case 0x66u: return 0x08u; /* Backspace */
        case 0x4Eu: return shift ? '_' : '-';
        case 0x55u: return shift ? '+' : '=';
        case 0x4Cu: return shift ? ':' : ';';
        case 0x52u: return shift ? '"' : '\'';
        case 0x41u: return shift ? '<' : ',';
        case 0x49u: return shift ? '>' : '.';
        case 0x4Au: return shift ? '?' : '/';
        default: return 0u;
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

        if (!ext && (sc == 0x12u || sc == 0x59u)) {
            g_kb_shift = down;
            continue;
        }
        if (!ext && (sc == 0x07u || sc == 0x0Du)) { /* F12 or Tab -> Menu */
            if (down) g_kb_menu_req = 1u;
            continue;
        }
        g_kb_held = down;
        if (down) {
            if (ext && sc == 0x75u)  g_kb_nav_press |= 0x01u;
            if (ext && sc == 0x72u)  g_kb_nav_press |= 0x02u;
            if (ext && sc == 0x6Bu)  g_kb_nav_press |= 0x04u;
            if (ext && sc == 0x74u)  g_kb_nav_press |= 0x08u;
            if (!ext && sc == 0x5Au) g_kb_nav_press |= 0x10u;
            if (!ext && sc == 0x76u) g_kb_nav_press |= 0x20u;
            if (!ext) {
                uint8_t ch = ps2_to_ascii(sc, g_kb_shift);
                if (ch) {
                    g_kb_code = ch;
                    g_kb_seq++;
                }
            }
        }
    }
}

/* =========================================================================
 * 16-Color 4bpp SPI-RAM Drawing Helpers (160x208 = 80 B/row in Bank 0)
 * ========================================================================= */
static void fb_write_row(uint16_t y, const uint8_t *row80) {
    UosSpiWrite(0u, (uint16_t)(y * COLECO_FB_STRIDE), row80, COLECO_FB_STRIDE);
}

static void fb_fill_rows(uint16_t y0, uint16_t count, uint8_t col) {
    uint8_t c = (uint8_t)(col & 0x0Fu);
    memset(g_row_buf, (uint8_t)((c << 4) | c), COLECO_FB_STRIDE);
    for (uint16_t i = 0u; i < count; i++) {
        fb_write_row((uint16_t)(y0 + i), g_row_buf);
    }
}

static void row_set_px(uint8_t *row80, uint8_t x, uint8_t col) {
    if (x >= COLECO_FB_W) return;
    uint8_t bi = (uint8_t)(x >> 1);
    if (x & 1u) row80[bi] = (uint8_t)((row80[bi] & 0xF0u) | (col & 0x0Fu));
    else        row80[bi] = (uint8_t)((row80[bi] & 0x0Fu) | ((col & 0x0Fu) << 4));
}

static void fb_draw_text_row(uint8_t y0, uint8_t x0, const char *s,
                             uint8_t fg, uint8_t bg, uint8_t is_progmem, uint8_t scale_y) {
    uint8_t pair_bg = (uint8_t)(((bg & 0x0Fu) << 4) | (bg & 0x0Fu));
    uint8_t rows = scale_y ? 14u : 7u;
    for (uint8_t ry = 0u; ry < rows; ry++) {
        uint8_t fy = scale_y ? (uint8_t)(ry >> 1) : ry;
        memset(g_row_buf, pair_bg, COLECO_FB_STRIDE);
        uint8_t cx = x0;
        const char *p = s;
        for (;;) {
            uint8_t ch = is_progmem ? pgm_read_byte(p++) : (uint8_t)(*p++);
            if (!ch || cx + 6u > COLECO_FB_W) break;
            if (ch >= 32u && ch <= 126u) {
                uint8_t gi = (uint8_t)(ch - 32u);
                for (uint8_t gx = 0u; gx < 5u; gx++) {
                    uint8_t colbits = pgm_read_byte(&hud_font5x7[gi][gx]);
                    if ((colbits >> fy) & 1u) row_set_px(g_row_buf, (uint8_t)(cx + gx), fg);
                }
            }
            cx = (uint8_t)(cx + 6u);
        }
        fb_write_row((uint16_t)(y0 + ry), g_row_buf);
    }
}

static void fb_draw_hud_bar(void) {
    uint8_t c_line, c_bg, c_tag, c_txt, c_act;
    if (!g_emu_running) {
        c_line = COL_CYAN; c_bg = COL_BLUE; c_tag = COL_YELLOW; c_txt = COL_WHITE; c_act = COL_GREEN;
    } else {
        /* Indices in U800_PAL_ATARI: 2=SkyBlue, 1=DeepBlue, 6=Gold, 3=White, 13=BrightGreen */
        c_line = 2u; c_bg = 1u; c_tag = 6u; c_txt = 3u; c_act = 13u;
    }
    fb_fill_rows(192u, 1u, c_line);
    fb_fill_rows(193u, 15u, c_bg);
    char line[27];
    memset(line, ' ', 26);
    line[26] = '\0';
    if (g_net_state == NET_PLAYING) {
        memcpy_P(line + 0, g_net_seat ? PSTR("P2  ") : PSTR("P1  "), 4);
    } else if (g_is_5200) {
        memcpy_P(line + 0, PSTR("5200"), 4);
    } else if (g_cart_mapper == MAP_XEGS || g_cart_mapper == MAP_ATARIMAX || g_cart_mapper == MAP_MEGACART) {
        memcpy_P(line + 0, PSTR("XEGS"), 4);
    } else if (g_has_64k) {
        memcpy_P(line + 0, PSTR("130X"), 4);
    } else {
        memcpy_P(line + 0, PSTR("800X"), 4);
    }
    if (g_emu_running && g_cart_name[0]) {
        uint8_t n = 0u;
        while (g_cart_name[n] && n < 12u) { line[5 + n] = g_cart_name[n]; n++; }
    } else {
        memcpy_P(line + 5, PSTR("READY"), 5);
    }
    memcpy_P(line + 18, (g_net_state == NET_PLAYING) ? PSTR("SEL:EXIT") : PSTR("SEL:MENU"), 8);

    uint8_t pair_bg = (uint8_t)((c_bg << 4) | c_bg);
    for (uint8_t ry = 0u; ry < 14u; ry++) {
        uint8_t fy = (uint8_t)(ry >> 1);
        memset(g_row_buf, pair_bg, COLECO_FB_STRIDE);
        for (uint8_t ci = 0u; ci < 26u; ci++) {
            uint8_t ch = (uint8_t)line[ci];
            uint8_t fg = (ci < 4u) ? c_tag : (ci >= 18u ? c_act : c_txt);
            if (ch >= 32u && ch <= 126u) {
                uint8_t gi = (uint8_t)(ch - 32u);
                uint8_t cx = (uint8_t)(2u + ci * 6u);
                for (uint8_t gx = 0u; gx < 5u; gx++) {
                    uint8_t colbits = pgm_read_byte(&hud_font5x7[gi][gx]);
                    if ((colbits >> fy) & 1u) row_set_px(g_row_buf, (uint8_t)(cx + gx), fg);
                }
            }
        }
        fb_write_row((uint16_t)(194u + ry), g_row_buf);
    }
}

/* =========================================================================
 * Safe SD Card Access
 * ========================================================================= */
static void spi_restore_fast(void) {
    PORTD |= _BV(PD6);
    PORTA |= _BV(PA4);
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

static FRESULT sd_open_safe(const char *path) {
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_open(path);
    spi_restore_fast();
    SREG = sreg;
    return fr;
}

static FRESULT sd_read_safe(void *buf, UINT want, UINT *br) {
    UosSpiWaitSafe();
    uint8_t sreg = SREG;
    cli();
    PORTA |= _BV(PA4);
    FRESULT fr = pf_read(buf, want, br);
    spi_restore_fast();
    SREG = sreg;
    return fr;
}

/* =========================================================================
 * Coprocessor Audio Callback (15,734 Hz FAST16 ADPCM4 -> HSync Mixer)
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

void UosCoprocAudioRender(volatile uint8_t *dst, uint16_t samples) {
    if (!g_cp_ready || !g_apu_ready || !g_emu_running) {
        for (uint16_t i = 0u; i < samples; i++) dst[i] = 128u;
        return;
    }
    coproc_cmd_apu_render_t ren;
    ren.sample_count = samples;
    ren.out_fmt      = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ren.flags        = 0u;
    if (!cp_send_cmd(COPROC_CMD_APU_RENDER, &ren, sizeof(ren), COPROC_RSP_APU_PCM)) {
        for (uint16_t i = 0u; i < samples; i++) dst[i] = 128u;
        return;
    }
    const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
    uint16_t plen = g_rx.hdr.length;
    if (plen <= sizeof(coproc_rsp_apu_pcm_t)) {
        for (uint16_t i = 0u; i < samples; i++) dst[i] = 128u;
        return;
    }
    const uint8_t *enc = pl + sizeof(coproc_rsp_apu_pcm_t);
    uint16_t avail = (uint16_t)(plen - sizeof(coproc_rsp_apu_pcm_t));
    uint16_t out = 0u;
    for (uint16_t i = 0u; i < avail && out < samples; i++) {
        uint8_t b = enc[i];
        dst[out++] = adpcm4_decode_nib((uint8_t)(b & 0x0Fu));
        if (out < samples) dst[out++] = adpcm4_decode_nib((uint8_t)(b >> 4));
    }
    while (out < samples) dst[out++] = 128u;
}

/* =========================================================================
 * Generic Coprocessor Init & Atari 800XL Machine Wiring
 * ========================================================================= */
static uint8_t cp_upload_os_and_luts(void) {
    /* 1. Allocate SLOT_VM_DATA (16 KiB Atari RAM + VM state = 17,408 B) */
    memset(g_io_buf, 0, 16u);
    if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, 0u,
                               A800_IO_VM_DATA_BYTES, g_io_buf, 4u, 0u)) return 0u;

    /* 2. Upload SLOT_VM_CODE (a800_io_vm.c) */
    for (uint16_t off = 0u; off < A800_IO_VM_CODE_BYTES; off += 256u) {
        uint16_t n = (A800_IO_VM_CODE_BYTES - off > 256u)
                   ? 256u : (uint16_t)(A800_IO_VM_CODE_BYTES - off);
        memcpy_P(g_io_buf, a800_io_vm_code + off, n);
        if (!cp_arena_upload_chunk(SLOT_VM_CODE, COPROC_BUF_VM_CODE, off,
                                   A800_IO_VM_CODE_BYTES, g_io_buf, n, 0u)) return 0u;
    }

    /* 3. Upload SLOT_FONT4 (4x8 Atari font = 1024 B) and SLOT_FONT8 (8x8 Mode 6/7 = 512 B) */
    for (uint16_t off = 0u; off < 1024u; off += 256u) {
        memcpy_P(g_io_buf, a800_font4 + off, 256u);
        if (!cp_arena_upload_chunk(SLOT_FONT4, COPROC_BUF_RAW, off, 1024u, g_io_buf, 256u, 0u)) return 0u;
    }
    for (uint16_t off = 0u; off < 512u; off += 256u) {
        memcpy_P(g_io_buf, a800_font8 + off, 256u);
        if (!cp_arena_upload_chunk(SLOT_FONT8, COPROC_BUF_RAW, off, 512u, g_io_buf, 256u, 0u)) return 0u;
    }

    /* 4. Generate & upload 2bpp -> 1bpp color masks (SLOT_LUT_C1..C3, 256 B each) */
    for (uint8_t col = 1u; col <= 3u; col++) {
        for (uint16_t i = 0u; i < 256u; i++) {
            uint8_t m = 0u;
            for (uint8_t p = 0u; p < 4u; p++) {
                if (((i >> (6u - p * 2u)) & 3u) == col) m |= (uint8_t)(1u << (7u - p));
            }
            g_io_buf[i] = m;
        }
        if (!cp_arena_upload_chunk((uint8_t)(SLOT_LUT_C1 + (col - 1u)),
                                   COPROC_BUF_RAW, 0u, 256u, g_io_buf, 256u, 0u)) return 0u;
    }

    /* 5. Allocate optional 32 KiB high RAM ($4000-$BFFF) on 64K hosts (130XE / 800XL 64K!) */
    if (g_has_64k) {
        memset(g_io_buf, 0, 16u);
        if (!cp_arena_upload_chunk(SLOT_RAM_HI, COPROC_BUF_RAW, 0u,
                                   U800_RAM_HI_BYTES, g_io_buf, 4u, 0u)) {
            g_has_64k = 0u;
        }
    }

    /* 6. Load real 16 KiB ATARIXL.ROM from SD (or keep NET-synced OS), else Clean-Room 4 KiB OS */
    if (g_has_sd_os == 2u) {
        /* Already synced from uzenet-emunet into U800_FLASH_OS */
    } else if (g_sd_ok && sd_open_safe("ATARIXL.ROM") == FR_OK && g_fs.fsize == 16384ul) {
        g_has_sd_os = 0u;
        for (uint16_t off = 0u; off < 16384u; off += 256u) {
            UINT br = 0u;
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) return 0u;
            if (!cp_flash_write_chunk(U800_FLASH_OS + off, g_io_buf, 256u)) return 0u;
        }
        g_has_sd_os = 1u;
    } else {
        g_has_sd_os = 0u;
        for (uint16_t off = 0u; off < 4096u; off += 256u) {
            memcpy_P(g_io_buf, a800_os_rom + off, 256u);
            if (!cp_flash_write_chunk(U800_FLASH_OS_4K + off, g_io_buf, 256u)) return 0u;
        }
    }

    /* 7. Load optional 8 KiB ATARIBAS.ROM from SD (if not already NET-synced) */
    if (g_has_basic_rom != 2u) {
        g_has_basic_rom = 0u;
        if (g_sd_ok && sd_open_safe("ATARIBAS.ROM") == FR_OK && g_fs.fsize == 8192ul) {
            uint8_t bok = 1u;
            for (uint16_t off = 0u; off < 8192u && bok; off += 256u) {
                UINT br = 0u;
                if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) bok = 0u;
                else if (!cp_flash_write_chunk(U800_FLASH_BASIC + off, g_io_buf, 256u)) bok = 0u;
            }
            if (bok) g_has_basic_rom = 1u;
        }
    }

    /* 8. Load 2 KiB Atari 5200 BIOS (real 5200.ROM from SD/NET, else Clean-Room a5200_bios_rom) */
    if (g_has_5200_bios == 2u) {
        /* Already synced into U800_FLASH_5200_BIOS */
    } else if (g_sd_ok && sd_open_safe("5200.ROM") == FR_OK && g_fs.fsize == 2048ul) {
        g_has_5200_bios = 0u;
        uint8_t ok52 = 1u;
        for (uint16_t off = 0u; off < 2048u && ok52; off += 256u) {
            UINT br = 0u;
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br != 256u) ok52 = 0u;
            else if (!cp_flash_write_chunk(U800_FLASH_5200_BIOS + off, g_io_buf, 256u) ||
                     !cp_flash_write_chunk(U800_FLASH_5200_BIOS + 2048ul + off, g_io_buf, 256u)) ok52 = 0u;
        }
        if (ok52) g_has_5200_bios = 1u;
    }
    if (g_has_5200_bios == 0u) {
        for (uint16_t off = 0u; off < 2048u; off += 256u) {
            memcpy_P(g_io_buf, a5200_bios_rom + off, 256u);
            if (!cp_flash_write_chunk(U800_FLASH_5200_BIOS + off, g_io_buf, 256u)) return 0u;
            if (!cp_flash_write_chunk(U800_FLASH_5200_BIOS + 2048ul + off, g_io_buf, 256u)) return 0u;
        }
    }
    return 1u;
}

static uint8_t u800_cfg_flags(uint8_t force_redraw) {
    return (uint8_t)((force_redraw ? 0x01u : 0u) |
                     (g_has_cart ? 0x02u : 0u) |
                     (g_is_xex ? 0x04u : 0u) |
                     (g_is_5200 ? 0x08u : 0u) |
                     ((g_has_64k && !g_is_5200) ? 0x10u : 0u) |
                     ((g_has_basic_rom && !g_is_5200) ? 0x20u : 0u) |
                     ((g_has_sd_os && !g_is_5200) ? 0x40u : 0u));
}

static uint8_t cp_reset_u800_cpu(void) {
    /* 1. Clear or configure declarative COPROC_CMD_CPU_BANK_MAP ($D500-$D5FF) */
    {
        struct { coproc_cmd_cpu_bank_map_t hdr; coproc_bank_rule_t r; } bm;
        memset(&bm, 0, sizeof(bm));
        if (!g_is_5200 && g_has_cart && g_cart_banks > 1u &&
            (g_cart_mapper == MAP_XEGS || g_cart_mapper == MAP_MEGACART || g_cart_mapper == MAP_ATARIMAX)) {
            bm.hdr.rule_count = 1u;
            bm.r.wr_lo        = 0xD500u;
            bm.r.bank_mask    = (uint16_t)(g_cart_banks - 1u);
            bm.r.bank_base    = (uint16_t)(g_flash_base_pg + U800_FLASH_CART_PAGE);
            bm.r.val_shift    = 0u;
            bm.r.cur_bank     = 0u;
            if (g_cart_mapper == MAP_XEGS) {
                bm.r.wr_hi     = 0xD5FFu;
                bm.r.win_lo    = 0x8000u;
                bm.r.win_pages = 2u; /* 8 KiB switched @ $8000-$9FFF */
                bm.r.flags     = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_SWALLOW_WR;
            } else if (g_cart_mapper == MAP_MEGACART) {
                bm.r.wr_hi     = 0xD5FFu;
                bm.r.win_lo    = 0x8000u;
                bm.r.win_pages = 4u; /* 16 KiB switched @ $8000-$BFFF */
                bm.r.flags     = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_SWALLOW_WR;
            } else { /* MAP_ATARIMAX / Williams */
                bm.r.wr_hi     = (uint16_t)(0xD500u + (uint16_t)(g_cart_banks - 1u));
                bm.r.win_lo    = 0xA000u;
                bm.r.win_pages = 2u; /* 8 KiB switched @ $A000-$BFFF */
                bm.r.flags     = COPROC_BANK_FLAG_ENABLE | COPROC_BANK_FLAG_SWALLOW_WR |
                                 COPROC_BANK_FLAG_ON_READ | COPROC_BANK_FLAG_ADDR_IDX;
            }
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm, sizeof(bm), COPROC_RSP_ACK)) return 0u;
        } else {
            if (!cp_send_cmd(COPROC_CMD_CPU_BANK_MAP, &bm.hdr, sizeof(bm.hdr), COPROC_RSP_ACK)) return 0u;
        }
    }

    /* 2. Configure 6502C 16 x 4 KiB CPU_MEM_MAP */
    {
        struct { coproc_cmd_cpu_mem_map_t h; coproc_mem_region_t r[16]; } mm;
        memset(&mm, 0, sizeof(mm));
        mm.h.enabled = 1u; mm.h.first_page = 0u; mm.h.page_count = 16u;
        for (uint8_t p = 0u; p < 16u; p++) {
            mm.r[p].kind = COPROC_MAP_UNMAPPED;
            mm.r[p].fill_byte = 0xFFu;
        }
        /* $0000-$3FFF: 16 KiB Atari RAM in SLOT_VM_DATA */
        for (uint8_t p = 0u; p < 4u; p++) {
            mm.r[p].kind     = COPROC_MAP_ARENA_RW;
            mm.r[p].slot_id  = SLOT_VM_DATA;
            mm.r[p].slot_off = (uint16_t)(A800_IO_VM_atari_ram + (uint16_t)p * 4096u);
        }

        if (g_is_5200) {
            /* Atari 5200: $4000-$BFFF Cartridge ROM + $F000-$FFFF 5200 BIOS (page 6) */
            if (g_cart_mapper == MAP_5200_32K) {
                for (uint8_t p = 0u; p < 8u; p++) {
                    mm.r[4u + p].kind = COPROC_MAP_FLASH_RO;
                    mm.r[4u + p].slot_off = (uint16_t)(g_flash_base_pg + U800_FLASH_CART_PAGE + p);
                }
            } else if (g_cart_mapper == MAP_5200_16K_2C) {
                static const uint8_t m2c[8] PROGMEM = { 0u, 1u, 0u, 1u, 2u, 3u, 2u, 3u };
                for (uint8_t p = 0u; p < 8u; p++) {
                    mm.r[4u + p].kind = COPROC_MAP_FLASH_RO;
                    mm.r[4u + p].slot_off = (uint16_t)(g_flash_base_pg + U800_FLASH_CART_PAGE + pgm_read_byte(&m2c[p]));
                }
            } else if (g_cart_mapper == MAP_5200_8K) {
                for (uint8_t p = 0u; p < 8u; p++) {
                    mm.r[4u + p].kind = COPROC_MAP_FLASH_RO;
                    mm.r[4u + p].slot_off = (uint16_t)(g_flash_base_pg + U800_FLASH_CART_PAGE + (p & 1u));
                }
            } else { /* MAP_5200_16K_1C */
                for (uint8_t p = 0u; p < 8u; p++) {
                    mm.r[4u + p].kind = COPROC_MAP_FLASH_RO;
                    mm.r[4u + p].slot_off = (uint16_t)(g_flash_base_pg + U800_FLASH_CART_PAGE + (p & 3u));
                }
            }
            mm.r[15].kind = COPROC_MAP_FLASH_RO;
            mm.r[15].slot_off = (uint16_t)(g_flash_base_pg + (U800_FLASH_5200_BIOS >> 12));
        } else {
            /* Atari 800XL / 130XE (64K) / XEGS: optional 32 KiB High RAM at $4000-$BFFF */
            if (g_has_64k) {
                for (uint8_t p = 0u; p < 8u; p++) {
                    mm.r[4u + p].kind     = COPROC_MAP_ARENA_RW;
                    mm.r[4u + p].slot_id  = SLOT_RAM_HI;
                    mm.r[4u + p].slot_off = (uint16_t)p * 4096u;
                }
            }
            /* Overlay Cartridge ROM (or optional ATARIBAS.ROM at $A000-$BFFF) */
            if (g_has_cart) {
                if (g_cart_mapper == MAP_STD_8K) {
                    mm.r[10].kind = COPROC_MAP_FLASH_RO; mm.r[10].slot_off = (uint16_t)(g_flash_base_pg + U800_FLASH_CART_PAGE);
                    mm.r[11].kind = COPROC_MAP_FLASH_RO; mm.r[11].slot_off = (uint16_t)(g_flash_base_pg + U800_FLASH_CART_PAGE + 1u);
                    if (!g_has_64k) {
                        mm.r[8].kind = COPROC_MAP_FLASH_RO; mm.r[8].slot_off = (uint16_t)(g_flash_base_pg + U800_FLASH_CART_PAGE);
                        mm.r[9].kind = COPROC_MAP_FLASH_RO; mm.r[9].slot_off = (uint16_t)(g_flash_base_pg + U800_FLASH_CART_PAGE + 1u);
                    }
                } else if (g_cart_mapper == MAP_ATARIMAX) {
                    /* Banked 8K @ $A000-$BFFF: slot_off=0 because bank_rule adds bank_base + cur_bank*2 + (vpage-10) */
                    mm.r[10].kind = COPROC_MAP_FLASH_RO; mm.r[10].slot_off = 0u;
                    mm.r[11].kind = COPROC_MAP_FLASH_RO; mm.r[11].slot_off = 0u;
                } else if (g_cart_mapper == MAP_XEGS) {
                    /* Banked 8K @ $8000-$9FFF (slot_off=0) + fixed last 8K @ $A000-$BFFF */
                    uint16_t last_pg = (uint16_t)(g_flash_base_pg + U800_FLASH_CART_PAGE + (uint16_t)(g_cart_banks - 1u) * 2u);
                    mm.r[8].kind  = COPROC_MAP_FLASH_RO; mm.r[8].slot_off  = 0u;
                    mm.r[9].kind  = COPROC_MAP_FLASH_RO; mm.r[9].slot_off  = 0u;
                    mm.r[10].kind = COPROC_MAP_FLASH_RO; mm.r[10].slot_off = last_pg;
                    mm.r[11].kind = COPROC_MAP_FLASH_RO; mm.r[11].slot_off = (uint16_t)(last_pg + 1u);
                } else if (g_cart_mapper == MAP_MEGACART) {
                    /* Banked 16K @ $8000-$BFFF (slot_off=0) */
                    for (uint8_t p = 0u; p < 4u; p++) {
                        mm.r[8u + p].kind     = COPROC_MAP_FLASH_RO;
                        mm.r[8u + p].slot_off = 0u;
                    }
                } else { /* MAP_STD_16K */
                    for (uint8_t p = 0u; p < 4u; p++) {
                        mm.r[8u + p].kind     = COPROC_MAP_FLASH_RO;
                        mm.r[8u + p].slot_off = (uint16_t)(g_flash_base_pg + U800_FLASH_CART_PAGE + p);
                    }
                }
            } else if (g_has_basic_rom && !g_is_xex) {
                mm.r[10].kind = COPROC_MAP_FLASH_RO; mm.r[10].slot_off = (uint16_t)(g_flash_base_pg + 4u);
                mm.r[11].kind = COPROC_MAP_FLASH_RO; mm.r[11].slot_off = (uint16_t)(g_flash_base_pg + 5u);
            }
            /* $C000-$FFFF: Atari 800XL/130XE OS ROM ($D000-$D4FF trapped by IO_HOOK_VM) */
            if (g_has_sd_os) {
                mm.r[12].kind = COPROC_MAP_FLASH_RO; mm.r[12].slot_off = (uint16_t)(g_flash_base_pg + 0u);
                mm.r[14].kind = COPROC_MAP_FLASH_RO; mm.r[14].slot_off = (uint16_t)(g_flash_base_pg + 2u);
            }
            mm.r[15].kind = COPROC_MAP_FLASH_RO; mm.r[15].slot_off = (uint16_t)(g_flash_base_pg + 3u);
        }
        if (!cp_send_cmd(COPROC_CMD_CPU_MEM_MAP, &mm, sizeof(mm), COPROC_RSP_ACK)) return 0u;
    }

    /* 3. Seed host_io[6] (machine mode + cart/64K/BASIC/OS flags) & host_io[12..13] (flash base page) BEFORE VM INIT_TICK */
    {
        uint8_t cfg = u800_cfg_flags(0u);
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                   (uint16_t)(A800_IO_VM_host_io + 6u),
                                   A800_IO_VM_DATA_BYTES, &cfg, 1u, 0u)) return 0u;
        uint8_t fb_le[2] = { (uint8_t)(g_flash_base_pg & 0xFFu), (uint8_t)(g_flash_base_pg >> 8) };
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                   (uint16_t)(A800_IO_VM_host_io + 12u),
                                   A800_IO_VM_DATA_BYTES, fb_le, 2u, 0u)) return 0u;
    }

    /* 4. Reset generic MOS 6502 core FIRST (init_pc=0xFFFF reads $FFFC/$FFFD reset vector!) */
    {
        coproc_cmd_cpu_config_t cc;
        cc.cpu_kind = COPROC_CPU_6502;
        cc.mem_slot = SLOT_VM_DATA;
        cc.init_pc  = 0xFFFFu;
        cc.init_sp  = 0xFDu;
        cc.flags    = COPROC_CPU_CFG_RESET;
        if (!cp_send_cmd(COPROC_CMD_CPU_CONFIG, &cc, sizeof(cc), COPROC_RSP_ACK)) return 0u;
    }

    /* 5. Install vmcc IO_HOOK_VM: $C000-$EFFF (5200) or $D000-$D4FF (800XL/130XE/XEGS -> $D500 banks!) */
    {
        coproc_cmd_cpu_io_hook_t ih;
        memset(&ih, 0, sizeof(ih));
        ih.mode       = COPROC_IO_HOOK_VM;
        ih.flags      = COPROC_IO_HOOK_FLAG_VM_RESET | COPROC_IO_HOOK_FLAG_INIT_TICK;
        ih.io_lo      = g_is_5200 ? 0xC000u : 0xD000u;
        ih.io_hi      = g_is_5200 ? 0xEFFFu : 0xD4FFu;
        ih.code_slot  = SLOT_VM_CODE;
        ih.data_slot  = SLOT_VM_DATA;
        ih.entry_pc   = A800_IO_VM_ENTRY_main;
        ih.stack_top  = A800_IO_VM_STACK_TOP;
        ih.mbox_off   = A800_IO_VM_mbox;
        ih.fuel_limit = 65535u;
        if (!cp_send_cmd(COPROC_CMD_CPU_IO_HOOK, &ih, sizeof(ih), COPROC_RSP_ACK)) return 0u;
    }

    coproc_fb_op_clear_t cl = { COPROC_FB_OP_CLEAR, 0u };
    (void)cp_send_cmd(COPROC_CMD_FB_DRAW, &cl, sizeof(cl), COPROC_RSP_ACK);

    memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
    g_scan_strip = 0u;
    g_adpcm_state = 0u;
    g_adpcm_accum = 0x80u;
    g_kb_code = 0xFFu;
    g_kb_seq = 0u;
    g_5200_pad_seq = 0u;
    g_5200_pad_code = 0xFFu;
    g_5200_pad_held = 0u;
    return 1u;
}

static uint8_t u800_coproc_init(void) {
    /* One-shot binary open v2: negotiates 29..64 KiB arena (64K 130XE/XL on 64K hosts, 30K on ESP8266!) */
    ucp_boot_pong_t pong;
    memset(&pong, 0, sizeof(pong));
    uint8_t br = ucp_boot_open(UCP_BAUD_1790K, 29u, 64u, COPROC_OPEN_FLAG_AUTO_BORROW, &pong);
    if (br != UCP_BOOT_OK) {
        g_init_err = br;
        return 0u;
    }
    g_has_64k = (pong.arena_cap >= 62400ul) ? 1u : 0u;
    ucp_avr_rx_init(&g_rx, g_rx_buf, U800_RX_CAP);

    SetRenderingParameters(FIRST_RENDER_LINE, 0u);

    if (!cp_send_cmd(COPROC_CMD_ARENA_RESET, 0, 0u, COPROC_RSP_ACK)) { g_init_err = 4u; goto fail; }
    (void)cp_flash_open_scratch();

    coproc_cmd_fb_config_t fc;
    memset(&fc, 0, sizeof(fc));
    fc.width   = 160u;
    fc.height  = 192u;
    fc.out_fmt = COPROC_FMT_4BPP;
    fc.flags   = COPROC_FB_FLAG_PACKED_4BPP;
    if (!cp_send_cmd(COPROC_CMD_FB_CONFIG, &fc, sizeof(fc), COPROC_RSP_ACK)) { g_init_err = 5u; goto fail; }

    /* Configure 4 generic APU voices for POKEY 4-channel audio (PULSE + LFSR @ 15,734 Hz) */
    coproc_cmd_apu_config_t ac;
    memset(&ac, 0, sizeof(ac));
    ac.num_voices = 4u;
    ac.out_fmt    = COPROC_APU_OUT_MONO_ADPCM4_FAST16;
    ac.master_vol = 235u;
    ac.out_rate   = 15734ul;
    ac.synth_rate = 15734ul;
    ac.tick_hz    = 60u;
    ac.flags      = COPROC_APU_FLAG_SOFT_CLIP;
    if (cp_send_cmd(COPROC_CMD_APU_CONFIG, &ac, sizeof(ac), COPROC_RSP_ACK)) {
        g_apu_ready = 1u;
    }

    if (!cp_upload_os_and_luts()) { g_init_err = 6u; goto fail; }

    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    g_cp_ready = 1u;
    return 1u;

fail:
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return 0u;
}

/* =========================================================================
 * Bitwise CRC32 + Unified .A8 / .CAR / .XEX / BASIC Loader
 * ========================================================================= */
static uint32_t crc32_update(uint32_t crc, const uint8_t *p, uint16_t n) {
    while (n--) {
        crc ^= (uint32_t)(*p++);
        for (uint8_t b = 0u; b < 8u; b++) {
            crc = (crc & 1ul) ? ((crc >> 1) ^ 0xEDB88320ul) : (crc >> 1);
        }
    }
    return crc;
}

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

static void u800_mark_lost(void) {
    g_emu_running = 0u;
    g_emu_lost = 1u;
    g_cart_size = 0ul;
    g_cart_crc32 = 0ul;
    g_cart_name[0] = '\0';
}

static uint8_t load_basic_only(void) {
    if (!g_cp_ready) return 0u;
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;

    g_has_cart = 0u;
    g_is_xex = 0u;
    g_is_5200 = 0u;
    g_cart_mapper = MAP_NONE;
    g_cart_banks = 0u;
    g_cart_size = 0ul;
    g_cart_crc32 = 0ul;
    uint8_t ok = cp_reset_u800_cpu();
    if (ok) {
        strcpy_P(g_cart_name, PSTR("ATARI BASIC"));
        g_emu_running = 1u;
        g_emu_lost = 0u;
    } else {
        u800_mark_lost();
    }
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t upload_xex_segments_from_spiram(uint32_t fsize) {
    /* Zero 16 KiB base RAM + optional 32 KiB high RAM ($4000-$BFFF) first */
    memset(g_io_buf, 0, 256u);
    for (uint16_t off = 0u; off < 16384u; off += 256u) {
        if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                   (uint16_t)(A800_IO_VM_atari_ram + off),
                                   A800_IO_VM_DATA_BYTES, g_io_buf, 256u, 0u)) return 0u;
    }
    if (g_has_64k) {
        for (uint16_t off = 0u; off < U800_RAM_HI_BYTES; off += 256u) {
            if (!cp_arena_upload_chunk(SLOT_RAM_HI, COPROC_BUF_RAW, off,
                                       U800_RAM_HI_BYTES, g_io_buf, 256u, 0u)) return 0u;
        }
    }
    uint32_t pos = 0ul;
    uint8_t segs = 0u;
    while (pos + 4ul <= fsize) {
        uint8_t hdr[4];
        UosSpiRead(1u, (uint16_t)pos, hdr, 2u);
        if (hdr[0] == 0xFFu && hdr[1] == 0xFFu) {
            pos += 2ul;
            if (pos + 4ul > fsize) break;
        }
        UosSpiRead(1u, (uint16_t)pos, hdr, 4u);
        pos += 4ul;
        uint16_t saddr = rd_le16(hdr);
        uint16_t eaddr = rd_le16(hdr + 2u);
        if (eaddr < saddr) break;
        uint32_t slen = (uint32_t)(eaddr - saddr) + 1ul;
        if (pos + slen > fsize) slen = fsize - pos;
        uint32_t done = 0ul;
        while (done < slen) {
            uint16_t n = (slen - done > 256ul) ? 256u : (uint16_t)(slen - done);
            UosSpiRead(1u, (uint16_t)(pos + done), g_io_buf, n);
            uint32_t dst = (uint32_t)saddr + done;
            if (dst < 16384ul) {
                uint16_t wn = (dst + n <= 16384ul) ? n : (uint16_t)(16384ul - dst);
                if (!cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                           (uint16_t)(A800_IO_VM_atari_ram + dst),
                                           A800_IO_VM_DATA_BYTES, g_io_buf, wn, 0u)) return 0u;
            } else if (g_has_64k && dst >= 16384ul && dst < 49152ul) {
                uint16_t wn = (dst + n <= 49152ul) ? n : (uint16_t)(49152ul - dst);
                if (!cp_arena_upload_chunk(SLOT_RAM_HI, COPROC_BUF_RAW,
                                           (uint16_t)(dst - 16384ul),
                                           U800_RAM_HI_BYTES, g_io_buf, wn, 0u)) return 0u;
            }
            done += n;
        }
        pos += slen;
        segs++;
    }
    return (segs > 0u) ? 1u : 0u;
}

static void classify_atari_rom(const uint8_t hdr16[16], uint32_t fsize, const char *fname,
                               uint32_t *out_src_off, uint32_t *out_pay_sz,
                               uint8_t *out_is_xex, uint8_t *out_is_5200,
                               uint8_t *out_mapper, uint8_t *out_banks) {
    *out_src_off = 0ul;
    *out_pay_sz  = fsize;
    *out_is_xex  = 0u;
    *out_is_5200 = 0u;
    *out_mapper  = MAP_STD_8K;
    *out_banks   = 1u;

    const char *dot = strrchr(fname, '.');
    uint8_t ext_5200 = (dot && (strcmp_P(dot, PSTR(".A52")) == 0 ||
                                strcmp_P(dot, PSTR(".520")) == 0)) ? 1u : 0u;

    if (!ext_5200 && hdr16[0] == 0xFFu && hdr16[1] == 0xFFu) {
        *out_is_xex = 1u;
        *out_mapper = MAP_NONE;
        return;
    }

    uint32_t ctype = 0ul;
    if (fsize > 16ul &&
        hdr16[0] == 'C' && hdr16[1] == 'A' && hdr16[2] == 'R' && hdr16[3] == 'T') {
        *out_src_off = 16ul;
        *out_pay_sz  = fsize - 16ul;
        ctype = ((uint32_t)hdr16[4] << 24) | ((uint32_t)hdr16[5] << 16) |
                ((uint32_t)hdr16[6] << 8)  | (uint32_t)hdr16[7];
    }
    uint32_t psz = *out_pay_sz;

    /* Explicit Atari800 .CAR cartridge types */
    if (ctype == 4ul) { *out_is_5200 = 1u; *out_mapper = MAP_5200_32K; return; }
    if (ctype == 6ul) { *out_is_5200 = 1u; *out_mapper = MAP_5200_16K_2C; return; }
    if (ctype == 16ul){ *out_is_5200 = 1u; *out_mapper = MAP_5200_16K_1C; return; }
    if (ctype == 19ul || ctype == 20ul) { *out_is_5200 = 1u; *out_mapper = MAP_5200_8K; return; }
    if (ctype == 1ul) { *out_mapper = MAP_STD_8K;  return; }
    if (ctype == 2ul) { *out_mapper = MAP_STD_16K; return; }
    if (ctype == 8ul || ctype == 22ul || ctype == 41ul) {
        *out_mapper = MAP_ATARIMAX;
        uint8_t nb = (uint8_t)(psz >> 13);
        if (nb < 2u) nb = 2u; else if (nb > 16u) nb = 16u;
        *out_banks = nb;
        return;
    }
    if (ctype == 26ul || ctype == 27ul || ctype == 28ul || ctype == 29ul) {
        *out_mapper = MAP_MEGACART;
        uint8_t nb = (uint8_t)(psz >> 14);
        if (nb < 2u) nb = 2u; else if (nb > 8u) nb = 8u;
        *out_banks = nb;
        return;
    }
    if (ctype == 12ul || ctype == 13ul || ctype == 14ul ||
        ctype == 23ul || ctype == 24ul || ctype == 25ul ||
        ctype == 33ul || ctype == 34ul || ctype == 35ul) {
        *out_mapper = MAP_XEGS;
        uint8_t nb = (uint8_t)(psz >> 13);
        if (nb < 4u) nb = 4u; else if (nb > 16u) nb = 16u;
        *out_banks = nb;
        return;
    }

    /* Raw extension / size auto-detection */
    if (ext_5200) {
        *out_is_5200 = 1u;
        if (psz <= 8192ul)       *out_mapper = MAP_5200_8K;
        else if (psz <= 16384ul) *out_mapper = MAP_5200_16K_1C;
        else                     *out_mapper = MAP_5200_32K;
        return;
    }
    if (psz <= 8192ul) {
        *out_mapper = MAP_STD_8K;
    } else if (psz <= 16384ul) {
        *out_mapper = MAP_STD_16K;
    } else {
        /* 32K / 64K / 128K raw .A8 / .XEG -> XEGS bank-switched! */
        *out_mapper = MAP_XEGS;
        uint8_t nb = (uint8_t)((psz + 8191ul) >> 13);
        if (nb < 4u) nb = 4u; else if (nb > 16u) nb = 16u;
        *out_banks = nb;
    }
}

static uint8_t load_cartridge_from_spiram(uint32_t fsize, uint32_t fcrc, const char *fname) {
    if (!g_cp_ready || fsize < 32ul || fsize > U800_SPIRAM_MAX) return 0u;
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;
    uint8_t ok = 0u;

    uint8_t hdr16[16];
    UosSpiRead(1u, 0u, hdr16, 16u);
    uint32_t src_off = 0ul, pay_sz = fsize;
    uint8_t is_xex = 0u, is_5200 = 0u, mapper = MAP_STD_8K, banks = 1u;
    classify_atari_rom(hdr16, fsize, fname, &src_off, &pay_sz, &is_xex, &is_5200, &mapper, &banks);

    /* Reset arena so CPU_MEM_MAP flash cache invalidates cleanly for the new cartridge */
    if (!cp_send_cmd(COPROC_CMD_ARENA_RESET, 0, 0u, COPROC_RSP_ACK)) goto done;
    if (!cp_upload_os_and_luts()) goto done;

    g_is_5200     = is_5200;
    g_cart_mapper = mapper;
    g_cart_banks  = banks;

    if (is_xex) {
        if (!upload_xex_segments_from_spiram(fsize)) goto done;
        g_has_cart = 0u;
        g_is_xex = 1u;
    } else {
        uint32_t pad_sz = (pay_sz <= 8192ul) ? 8192ul
                        : (pay_sz <= 16384ul) ? 16384ul
                        : (pay_sz <= 32768ul) ? 32768ul : 65536ul;
        for (uint32_t off = 0ul; off < pad_sz; off += 256ul) {
            if (off < pay_sz) {
                uint16_t avail = (pay_sz - off > 256ul) ? 256u : (uint16_t)(pay_sz - off);
                UosSpiRead(1u, (uint16_t)(src_off + off), g_io_buf, avail);
                if (avail < 256u) memset(g_io_buf + avail, 0xFF, (size_t)(256u - avail));
            } else {
                memset(g_io_buf, 0xFF, 256u);
            }
            if (!cp_flash_write_chunk(U800_FLASH_CART + off, g_io_buf, 256u)) goto done;
        }
        g_has_cart = 1u;
        g_is_xex = 0u;
    }

    if (cp_reset_u800_cpu()) {
        strncpy(g_cart_name, fname, 12);
        g_cart_name[12] = '\0';
        g_cart_size = fsize;
        g_cart_crc32 = fcrc;
        g_emu_running = 1u;
        g_emu_lost = 0u;
        ok = 1u;
    }

done:
    if (!ok) u800_mark_lost(); /* every goto here is after ARENA_RESET */
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t load_cartridge_from_sd(const char *fname) {
    if (!g_sd_ok || !g_cp_ready) return 0u;
    if (sd_open_safe(fname) != FR_OK) return 0u;
    uint32_t fsize = g_fs.fsize;
    if (fsize < 32ul || fsize > U800_CART_MAX) return 0u;

    /* <= 64 KiB: stage in SPI RAM Bank 1 so 2P netplay ROM transfer works seamlessly */
    if (fsize <= U800_SPIRAM_MAX) {
        UINT br = 0u;
        uint32_t total = 0ul;
        uint32_t crc = 0xFFFFFFFFul;
        while (total < fsize) {
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
            if (total + br > fsize) br = (UINT)(fsize - total);
            if (total == 0ul) { g_cart_size = 0ul; g_cart_crc32 = 0ul; } /* SPI mirror overwritten */
            UosSpiWrite(1u, (uint16_t)total, g_io_buf, (uint16_t)br);
            crc = crc32_update(crc, g_io_buf, (uint16_t)br);
            total += br;
        }
        if (total < 32ul || total != fsize) return 0u; /* SD read error: don't boot a truncated image */
        return load_cartridge_from_spiram(total, ~crc, fname);
    }

    /* > 64 KiB up to 128 KiB (XEGS 128K / AtariMax 128K / MegaCart 128K): stream SD -> Flash! */
    WaitVsync(1u);
    SetRenderingParameters(FIRST_RENDER_LINE, 0u);
    uos_spi_video_request = 0u;
    uos_spi_video_active  = 0u;
    uint8_t ok = 0u;
    uint8_t reset_done = 0u;

    uint8_t hdr16[16];
    UINT br = 0u;
    if (sd_read_safe(hdr16, 16u, &br) != FR_OK || br != 16u) goto done128;
    uint32_t src_off = 0ul, pay_sz = fsize;
    uint8_t is_xex = 0u, is_5200 = 0u, mapper = MAP_XEGS, banks = 16u;
    classify_atari_rom(hdr16, fsize, fname, &src_off, &pay_sz, &is_xex, &is_5200, &mapper, &banks);
    if (is_xex) goto done128;

    reset_done = 1u; /* from here on the old machine is gone */
    if (!cp_send_cmd(COPROC_CMD_ARENA_RESET, 0, 0u, COPROC_RSP_ACK)) goto done128;
    if (!cp_upload_os_and_luts()) goto done128;

    uint32_t crc = crc32_update(0xFFFFFFFFul, hdr16, 16u);
    uint32_t flash_off = 0ul;
    if (src_off == 0ul) {
        memcpy(g_io_buf, hdr16, 16u);
        if (sd_read_safe(g_io_buf + 16u, 240u, &br) != FR_OK || br == 0u) goto done128;
        crc = crc32_update(crc, g_io_buf + 16u, (uint16_t)br);
        if (16u + br < 256u) memset(g_io_buf + 16u + br, 0xFF, (size_t)(240u - br));
        if (!cp_flash_write_chunk(U800_FLASH_CART, g_io_buf, 256u)) goto done128;
        flash_off = 256ul;
    }
    while (flash_off < 131072ul) {
        if (flash_off < pay_sz) {
            uint16_t want = (pay_sz - flash_off > 256ul) ? 256u : (uint16_t)(pay_sz - flash_off);
            if (sd_read_safe(g_io_buf, want, &br) != FR_OK || br == 0u) break;
            crc = crc32_update(crc, g_io_buf, (uint16_t)br);
            if (br < 256u) memset(g_io_buf + br, 0xFF, (size_t)(256u - br));
        } else {
            memset(g_io_buf, 0xFF, 256u);
        }
        if (!cp_flash_write_chunk(U800_FLASH_CART + flash_off, g_io_buf, 256u)) goto done128;
        flash_off += 256ul;
    }

    g_is_5200     = is_5200;
    g_cart_mapper = mapper;
    g_cart_banks  = banks;
    g_has_cart    = 1u;
    g_is_xex      = 0u;
    if (cp_reset_u800_cpu()) {
        strncpy(g_cart_name, fname, 12);
        g_cart_name[12] = '\0';
        g_cart_size = fsize;
        g_cart_crc32 = ~crc;
        g_emu_running = 1u;
        g_emu_lost = 0u;
        ok = 1u;
    }

done128:
    if (!ok && reset_done) u800_mark_lost();
    SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
    return ok;
}

static uint8_t sd_find_matching_rom(uint32_t want_size, uint32_t want_crc, char out_name[13]) {
    if (!g_sd_ok || want_size < 32ul || want_size > U800_SPIRAM_MAX) return 0u;
    for (uint8_t i = 0u; i < g_sd_count; i++) {
        if (sd_open_safe(g_sd_names[i]) != FR_OK) continue;
        if (g_fs.fsize != want_size) continue;
        uint32_t crc = 0xFFFFFFFFul;
        uint32_t got = 0ul;
        UINT br = 0u;
        while (got < want_size) {
            if (sd_read_safe(g_io_buf, 256u, &br) != FR_OK || br == 0u) break;
            crc = crc32_update(crc, g_io_buf, (uint16_t)br);
            got += br;
        }
        if (got == want_size && (~crc) == want_crc) {
            strncpy(out_name, g_sd_names[i], 12);
            out_name[12] = '\0';
            return 1u;
        }
    }
    return 0u;
}

/* =========================================================================
 * SD File Scanner (.A8 / .CAR / .XEX / .A52 / .XEG)
 * ========================================================================= */
static uint8_t is_atari800_file(const char *name) {
    const char *dot = strrchr(name, '.');
    if (!dot) return 0u;
    return (strcmp_P(dot, PSTR(".A8")) == 0 ||
            strcmp_P(dot, PSTR(".CAR")) == 0 ||
            strcmp_P(dot, PSTR(".XEX")) == 0 ||
            strcmp_P(dot, PSTR(".A52")) == 0 ||
            strcmp_P(dot, PSTR(".XEG")) == 0) ? 1u : 0u;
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
    while (g_sd_count < U800_MAX_ROMS) {
        UosSpiWaitSafe();
        sreg = SREG;
        cli();
        PORTA |= _BV(PA4);
        fr = pf_readdir(&dir, &fno);
        spi_restore_fast();
        SREG = sreg;
        if (fr != FR_OK || fno.fname[0] == '\0') break;
        if (fno.fattrib & AM_DIR) continue;
        if (is_atari800_file(fno.fname)) {
            strncpy(g_sd_names[g_sd_count], fno.fname, 12);
            g_sd_names[g_sd_count][12] = '\0';
            g_sd_count++;
        }
    }
}

/* =========================================================================
 * UzeNet Emulator Hub (UMX1 via COPROC_CMD_UMX_IO, platform = "a800")
 * ========================================================================= */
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

static void emunet_leave_room(void) {
    if (g_net_conn && (g_net_room || g_net_state == NET_PLAYING)) {
        uint8_t pkt = EN_C_LEAVE_ROOM;
        (void)emunet_send(&pkt, 1u);
    }
    g_net_state = NET_OFF;
    g_net_room  = 0u;
    g_net_seat  = 0u;
}

/* SPI bank 1 [0, g_cart_size) holds the staged cart that joiners are served from and that
 * netplay boots from (load_cartridge_from_spiram); nothing else lives in bank 1. Stage a
 * downloaded system ROM at the top of the bank when it fits above the cart, otherwise at 0
 * and drop the (now overwritten) cart mirror so it is never advertised or booted. */
static uint8_t g_sys_stage_clobbers = 0u; /* the next system-ROM fetch overwrites the cart mirror */

/* Stage system ROMs above the cart mirror when they fit. Otherwise they go to offset 0 over the
 * mirror; the mirror is only invalidated once the first chunk is really written there. */
static uint16_t u800_sys_stage_base(uint32_t sz) {
    g_sys_stage_clobbers = 0u;
    if (g_cart_size <= U800_SPIRAM_MAX - sz) return (uint16_t)(U800_SPIRAM_MAX - sz);
    if (g_cart_size <= U800_SPIRAM_MAX) g_sys_stage_clobbers = 1u;
    return 0u;
}

static uint8_t emunet_fetch_sys_to_spiram(const char *rname, uint32_t expect_sz, uint16_t base) {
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
        uint16_t want = (total - off > U800_NET_CHUNK) ? U800_NET_CHUNK : (uint16_t)(total - off);
        wr_le16(req + 6u + nlen, want);
        (void)emunet_send(req, (uint16_t)(8u + nlen));
        uint8_t got = 0u;
        for (uint8_t f = 0u; f < 45u && !got; f++) {
            WaitVsync(1u); UosAudioService();
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl >= 10u && d[0] == EN_S_SYS_ROM_DATA) {
                    if (d[1] != 0u) return 0u;
                    uint32_t srv_sz = rd_le32(d + 2u);
                    uint32_t roff   = rd_le32(d + 6u);
                    if (expect_sz && srv_sz != expect_sz) return 0u;
                    total = srv_sz;
                    if (roff == off) {
                        uint16_t n = (uint16_t)(dl - 10u);
                        if (n == 0u) return 0u;
                        if (off + n > total) n = (uint16_t)(total - off);
                        if (g_sys_stage_clobbers) { g_cart_size = 0ul; g_cart_crc32 = 0ul; g_sys_stage_clobbers = 0u; }
                        UosSpiWrite(1u, (uint16_t)(base + off), d + 10u, n);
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

static void emunet_sync_sys_os(uint8_t sys_cnt) {
    if (sys_cnt == 0u) return;
    uint16_t sb = 0u;
    if (g_has_sd_os == 0u && emunet_fetch_sys_to_spiram("ATARIXL.ROM", 16384ul, (sb = u800_sys_stage_base(16384ul)))) {
        WaitVsync(1u);
        SetRenderingParameters(FIRST_RENDER_LINE, 0u);
        uos_spi_video_request = 0u; uos_spi_video_active = 0u;
        uint8_t ok = 1u;
        for (uint16_t off = 0u; off < 16384u && ok; off += 256u) {
            UosSpiRead(1u, (uint16_t)(sb + off), g_io_buf, 256u);
            if (!cp_flash_write_chunk(U800_FLASH_OS + off, g_io_buf, 256u)) ok = 0u;
        }
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        if (ok) g_has_sd_os = 2u;
    }
    if (g_has_basic_rom == 0u && emunet_fetch_sys_to_spiram("ATARIBAS.ROM", 8192ul, (sb = u800_sys_stage_base(8192ul)))) {
        WaitVsync(1u);
        SetRenderingParameters(FIRST_RENDER_LINE, 0u);
        uos_spi_video_request = 0u; uos_spi_video_active = 0u;
        uint8_t ok = 1u;
        for (uint16_t off = 0u; off < 8192u && ok; off += 256u) {
            UosSpiRead(1u, (uint16_t)(sb + off), g_io_buf, 256u);
            if (!cp_flash_write_chunk(U800_FLASH_BASIC + off, g_io_buf, 256u)) ok = 0u;
        }
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        if (ok) g_has_basic_rom = 2u;
    }
    if (g_has_5200_bios == 0u && emunet_fetch_sys_to_spiram("5200.ROM", 2048ul, (sb = u800_sys_stage_base(2048ul)))) {
        WaitVsync(1u);
        SetRenderingParameters(FIRST_RENDER_LINE, 0u);
        uos_spi_video_request = 0u; uos_spi_video_active = 0u;
        uint8_t ok = 1u;
        for (uint16_t off = 0u; off < 2048u && ok; off += 256u) {
            UosSpiRead(1u, (uint16_t)(sb + off), g_io_buf, 256u);
            if (!cp_flash_write_chunk(U800_FLASH_5200_BIOS + off, g_io_buf, 256u) ||
                !cp_flash_write_chunk(U800_FLASH_5200_BIOS + 2048ul + off, g_io_buf, 256u)) ok = 0u;
        }
        SetRenderingParameters(FIRST_RENDER_LINE, FRAME_LINES);
        if (ok) g_has_5200_bios = 2u;
    }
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

    /* Send HELLO "a800" */
    uint8_t hello[6] = { EN_C_HELLO, 4u, 'a', '8', '0', '0' };
    (void)emunet_send(hello, sizeof(hello));
    for (uint8_t f = 0u; f < 90u; f++) {
        WaitVsync(1u); UosAudioService();
        const uint8_t *d = 0; uint16_t dl = 0u;
        if (emunet_poll(&rsp, &d, &dl) && rsp.ev_type == 0x03u && dl >= 3u && d[0] == EN_S_HELLO_OK) {
            g_net_conn = 1u;
            if (dl >= 4u && d[3] > 0u) emunet_sync_sys_os(d[3]);
            return 1u;
        }
    }
    return 0u;
}

static uint8_t emunet_fetch_roms(void) {
    if (!emunet_connect()) return 0u;
    g_pub_count = 0u;
    uint8_t start = 0u;
    while (g_pub_count < U800_MAX_PUB) {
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
                    for (uint8_t i = 0u; i < cnt && g_pub_count < U800_MAX_PUB && pos + 21u <= dl; i++) {
                        pub_rom_t *e = &g_pub_roms[g_pub_count++];
                        e->idx   = d[pos];
                        e->size  = rd_le32(d + pos + 1u);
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

static uint8_t emunet_fetch_rooms(void) {
    if (!emunet_connect()) return 0u;
    g_room_count = 0u;
    uint8_t req = EN_C_LIST_ROOMS;
    (void)emunet_send(&req, 1u);
    for (uint8_t f = 0u; f < 90u; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 2u && d[0] == EN_S_ROOM_LIST) {
                uint8_t cnt = d[1];
                uint16_t pos = 2u;
                for (uint8_t i = 0u; i < cnt && g_room_count < U800_MAX_ROOMS && pos + 22u <= dl; i++) {
                    net_room_t *r = &g_rooms[g_room_count++];
                    r->id      = d[pos];
                    r->players = d[pos + 1u];
                    r->size    = rd_le32(d + pos + 2u);
                    r->crc32   = rd_le32(d + pos + 6u);
                    memcpy(r->name, d + pos + 10u, 12u);
                    r->name[12] = '\0';
                    pos = (uint16_t)(pos + 22u);
                }
                if (g_room_sel >= g_room_count) g_room_sel = 0u;
                return 1u;
            }
        }
    }
    return 0u;
}

static void draw_progress_bar(uint8_t y, uint32_t cur, uint32_t total) {
    uint8_t pct = (total > 0ul) ? (uint8_t)((cur * 100ul) / total) : 0u;
    if (pct > 100u) pct = 100u;
    char msg[22];
    strcpy_P(msg, PSTR("TRANSFER   0%"));
    msg[9]  = (pct >= 100u) ? '1' : ' ';
    msg[10] = (pct >= 10u)  ? (char)('0' + ((pct / 10u) % 10u)) : ' ';
    msg[11] = (char)('0' + (pct % 10u));
    fb_draw_text_row(y, 16u, msg, COL_CYAN, COL_BLACK, 0u, 1u);
}

static uint8_t emunet_download_public_rom(uint8_t list_pos) {
    if (list_pos >= g_pub_count || !emunet_connect()) return 0u;
    const pub_rom_t *rom = &g_pub_roms[list_pos];
    if (rom->size < 32ul || rom->size > U800_SPIRAM_MAX) return 0u;

    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(64u, 8u, PSTR("DOWNLOAD PUBLIC ROM"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(82u, 8u, rom->name, COL_WHITE, COL_BLACK, 0u, 1u);

    uint32_t off = 0ul;
    uint32_t crc = 0xFFFFFFFFul;
    uint8_t retries = 0u;
    while (off < rom->size) {
        draw_progress_bar(102u, off, rom->size);
        uint16_t want = (rom->size - off > U800_NET_CHUNK) ? U800_NET_CHUNK : (uint16_t)(rom->size - off);
        uint8_t req[8];
        req[0] = EN_C_GET_ROM;
        req[1] = rom->idx;
        wr_le32(req + 2u, off);
        wr_le16(req + 6u, want);
        (void)emunet_send(req, sizeof(req));

        uint8_t got = 0u;
        for (uint8_t f = 0u; f < 45u && !got; f++) {
            WaitVsync(1u); UosAudioService(); ReadControllers();
            if (ReadJoypad(0) & BTN_B) return 0u;
            coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
            while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                if (rsp.ev_type == 0x03u && dl > 6u && d[0] == EN_S_ROM_DATA &&
                    d[1] == rom->idx && rd_le32(d + 2u) == off) {
                    uint16_t n = (uint16_t)(dl - 6u);
                    if (off + n > rom->size) n = (uint16_t)(rom->size - off);
                    if (off == 0ul) { g_cart_size = 0ul; g_cart_crc32 = 0ul; } /* SPI mirror overwritten */
                    UosSpiWrite(1u, (uint16_t)off, d + 6u, n);
                    crc = crc32_update(crc, d + 6u, n);
                    off += n;
                    got = 1u;
                    retries = 0u;
                    break;
                }
            }
        }
        if (!got && ++retries >= 5u) return 0u;
    }
    if ((~crc) != rom->crc32) return 0u;
    return load_cartridge_from_spiram(rom->size, rom->crc32, rom->name);
}

static void net_begin_match(uint8_t seat) {
    g_net_seat = seat;
    g_net_state = NET_PLAYING;
    g_net_exec_step = 0u;
    g_net_send_step = 0u;
    g_net_subframe = 0u;
    g_net_p1_j = 0u;
    g_net_p2_j = 0u;
    g_net_accum_j = 0u;
    memset(g_net_ring, 0, sizeof(g_net_ring));
    /* Cold-reset 6502C/ANTIC/GTIA/POKEY identically on both consoles */
    (void)cp_reset_u800_cpu();
    for (uint8_t i = 0u; i < NET_LEAD_STEPS; i++) {
        uint8_t pkt[5];
        pkt[0] = EN_C_INPUT;
        wr_le16(pkt + 1u, g_net_send_step++);
        wr_le16(pkt + 3u, 0u);
        (void)emunet_send(pkt, sizeof(pkt));
    }
    g_emu_running = 1u;
    u800_video_set_palette(U800_PAL_ATARI);
    fb_fill_rows(0u, 192u, 0u);
    fb_draw_hud_bar();
    g_prev_joy0 = ReadJoypad(0);
}

static uint8_t emunet_host_room(void) {
    if (!g_cart_size || !emunet_connect()) return 0u;
    if (!g_cart_size) return 0u; /* first connect's system-ROM sync overwrote the cart mirror */
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(58u, 8u, PSTR("CREATING 2P ROOM..."), COL_YELLOW, COL_BLACK, 1u, 1u);

    uint8_t req[21];
    memset(req, 0, sizeof(req));
    req[0] = EN_C_CREATE_ROOM;
    wr_le32(req + 1u, g_cart_size);
    wr_le32(req + 5u, g_cart_crc32);
    strncpy((char *)(req + 9u), g_cart_name, 12);
    (void)emunet_send(req, sizeof(req));

    uint8_t created = 0u;
    for (uint8_t f = 0u; f < 90u && !created; f++) {
        WaitVsync(1u); UosAudioService();
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type == 0x03u && dl >= 12u && d[0] == EN_S_ROOM_JOINED && d[1] == 0u) {
                g_net_room = d[2]; g_ep_room_id = d[2]; g_ep_seat = 0u;
                g_net_seat = 0u;
                created = 1u;
                break;
            }
        }
    }
    if (!created) return 0u;

    char line[24];
    strcpy_P(line, PSTR("HOSTING ROOM #00"));
    line[14] = (char)('0' + ((g_net_room / 10u) % 10u));
    line[15] = (char)('0' + (g_net_room % 10u));
    fb_fill_rows(46u, 108u, COL_BLACK);
    fb_draw_text_row(54u, 8u, line, COL_GREEN, COL_BLACK, 0u, 1u);
    fb_draw_text_row(72u, 8u, g_cart_name, COL_WHITE, COL_BLACK, 0u, 1u);
    fb_draw_text_row(92u, 8u, PSTR("WAITING FOR P2..."), COL_CYAN, COL_BLACK, 1u, 1u);
    fb_draw_text_row(130u, 8u, PSTR("B:CANCEL"), COL_LGRAY, COL_BLACK, 1u, 1u);

    for (;;) {
        WaitVsync(1u); UosAudioService(); ReadControllers();
        if (ReadJoypad(0) & BTN_B) { emunet_leave_room(); return 0u; }
        coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
        while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
            if (rsp.ev_type != 0x03u || dl < 1u) continue;
            if (d[0] == EN_S_PEER_JOINED) {
                fb_draw_text_row(92u, 8u, PSTR("P2 JOINED! SYNC..."), COL_YELLOW, COL_BLACK, 1u, 1u);
            } else if (d[0] == EN_S_ROM_REQ && dl >= 5u) {
                uint32_t off = rd_le32(d + 1u);
                if (off < g_cart_size) {
                    uint16_t n = (g_cart_size - off > U800_NET_CHUNK) ? U800_NET_CHUNK : (uint16_t)(g_cart_size - off);
                    g_io_buf[0] = EN_C_ROM_CHUNK;
                    wr_le32(g_io_buf + 1u, off);
                    UosSpiRead(1u, (uint16_t)off, g_io_buf + 5u, n);
                    (void)emunet_send(g_io_buf, (uint16_t)(5u + n));
                    fb_draw_text_row(92u, 8u, PSTR("SENDING ROM TO P2"), COL_YELLOW, COL_BLACK, 1u, 1u);
                    draw_progress_bar(110u, off + n, g_cart_size);
                }
            } else if (d[0] == EN_S_MATCH_START && dl >= 6u) {
                net_begin_match(d[1]);
                return 1u;
            } else if (d[0] == EN_S_PEER_LEFT) {
                fb_draw_text_row(92u, 8u, PSTR("P2 LEFT. WAITING.."), COL_RED, COL_BLACK, 1u, 1u);
            }
        }
    }
}


/* EmuNet v2 Linked Party Lobby callbacks (shared via ../common/emunet_party.h) */
static uint8_t ep_cb_poll(uint8_t *ev, const uint8_t **data, uint16_t *len) {
    coproc_rsp_umx_io_t r;
    if (!emunet_poll(&r, data, len)) { *ev = 0u; return 0u; }
    *ev = r.ev_type; return 1u;
}
static void ep_cb_draw_text(uint16_t y, uint8_t x, const char *str, uint8_t fg, uint8_t bg, uint8_t is_pgm) {
    fb_draw_text_row(y, x, str, fg, bg, is_pgm, 1u);
}
static uint16_t ep_cb_step_joy(void) {
    WaitVsync(1u); UosAudioService(); ReadControllers(); kb_poll_ps2(); return ReadJoypad(0);
}
static void ep_cb_refresh_pub(void) { (void)emunet_fetch_roms(); }
static uint8_t ep_cb_pub_cnt(void) { return g_pub_count; }
static uint8_t ep_cb_pub_info(uint8_t idx, char nm[13], uint32_t *sz, uint32_t *crc) {
    if (idx >= g_pub_count) return 0u;
    memcpy(nm, g_pub_roms[idx].name, 13u);
    *sz = g_pub_roms[idx].size; *crc = g_pub_roms[idx].crc32; return 1u;
}
static uint8_t ep_cb_sd_cnt(void) { return g_sd_count; }
static uint8_t ep_cb_sd_name(uint8_t idx, char nm[13]) {
    if (idx >= g_sd_count) return 0u;
    memcpy(nm, g_sd_names[idx], 13u); return 1u;
}
static uint8_t ep_cb_stage_sd(uint8_t idx, uint32_t *sz, uint32_t *crc) {
    if (idx >= g_sd_count || !load_cartridge_from_sd(g_sd_names[idx]) || !g_cart_size) return 0u;
    *sz = g_cart_size; *crc = g_cart_crc32; return 1u;
}
static uint8_t ep_cb_fetch_pub(uint8_t idx, uint32_t *sz, uint32_t *crc) {
    if (idx >= g_pub_count || !emunet_download_public_rom(idx) || !g_cart_size) return 0u;
    *sz = g_cart_size; *crc = g_cart_crc32; return 1u;
}
static uint8_t ep_cb_has_spi(uint32_t sz, uint32_t crc) {
    if (sz == 0ul) return 0u;
    if (g_cart_size == sz && g_cart_crc32 == crc) return 1u;
    char mnm[13];
    if (sd_find_matching_rom(sz, crc, mnm) && load_cartridge_from_sd(mnm)) return 1u;
    return 0u;
}
static uint8_t ep_cb_boot_match(uint8_t seat, uint32_t sz, uint32_t crc, const char *nm) {
    if (!load_cartridge_from_spiram(sz, crc, nm)) { emunet_leave_room(); return 0u; }
    net_begin_match(seat);
    return 1u;
}
static void ep_cb_spi_rd(uint16_t off, uint8_t *dst, uint16_t len) { UosSpiRead(1u, off, dst, len); }
static void ep_cb_spi_wr(uint16_t off, const uint8_t *src, uint16_t len) {
    if (off == 0u) { g_cart_size = 0ul; g_cart_crc32 = 0ul; } /* host ROM replaces the SPI mirror */
    UosSpiWrite(1u, off, src, len);
}

static const emunet_party_ops_t g_ep_ops = {
    emunet_send, ep_cb_poll, emunet_connect, emunet_leave_room,
    fb_fill_rows, ep_cb_draw_text, ep_cb_step_joy,
    ep_cb_refresh_pub, ep_cb_pub_cnt, ep_cb_pub_info,
    ep_cb_sd_cnt, ep_cb_sd_name, ep_cb_stage_sd, ep_cb_fetch_pub,
    ep_cb_has_spi, ep_cb_boot_match, ep_cb_spi_rd, ep_cb_spi_wr,
    65536ul,
    COL_BLACK, COL_BLUE, COL_BLUE, COL_WHITE, COL_LGRAY, COL_YELLOW, COL_GREEN, COL_RED
};

static uint8_t emunet_join_room(uint8_t list_pos) {
    if (list_pos >= g_room_count) return 0u;
    return emunet_party_join(&g_ep_ops, g_rooms[list_pos].id);
}


/* =========================================================================
 * 3-Tab Browser UI ([SD] / [PUBLIC] / [NET2P])
 * ========================================================================= */
static void draw_browser_ui(void) {
    /* Classic Atari 800XL Brown / Silver / Gold bezel stripe header */
    fb_fill_rows(0u,  6u, COL_BLACK);
    fb_fill_rows(6u,  3u, COL_BROWN);
    fb_fill_rows(9u,  3u, COL_LGRAY);
    fb_fill_rows(12u, 2u, COL_YELLOW);
    fb_fill_rows(14u, 15u, COL_BLUE);
    fb_draw_text_row(14u, 6u, PSTR("U800XL XL/XE/5200"), COL_YELLOW, COL_BLUE, 1u, 1u);
    fb_fill_rows(29u, 1u, COL_SKYBLUE);
    fb_fill_rows(30u, 15u, COL_BLACK);

    char tabs[27];
    memset(tabs, ' ', 26); tabs[26] = '\0';
    memcpy_P(tabs + 0,  (g_menu_tab == TAB_SD)      ? PSTR("[SD]   ") : PSTR(" SD    "), 7);
    memcpy_P(tabs + 7,  (g_menu_tab == TAB_PUBLIC)  ? PSTR("[PUBLIC]") : PSTR(" PUBLIC "), 8);
    memcpy_P(tabs + 16, (g_menu_tab == TAB_NETPLAY) ? PSTR("[NET2P]")  : PSTR(" NET2P "), 7);
    fb_draw_text_row(31u, 4u, tabs, COL_CYAN, COL_BLACK, 0u, 1u);
    fb_fill_rows(45u, 1u, COL_BLUE);

    fb_fill_rows(46u, 108u, COL_BLACK);
    if (g_menu_tab == TAB_SD) {
        uint8_t total_items = (uint8_t)(g_sd_count + 1u); /* item 0 = <ATARI BASIC> */
        uint8_t first = (g_sd_sel >= 7u) ? (uint8_t)(g_sd_sel - 6u) : 0u;
        for (uint8_t row = 0u; row < 7u; row++) {
            uint8_t idx = (uint8_t)(first + row);
            if (idx >= total_items) break;
            uint8_t y = (uint8_t)(48u + row * 15u);
            uint8_t sel = (idx == g_sd_sel);
            uint8_t fg = sel ? COL_YELLOW : (idx == 0u ? COL_SKYBLUE : COL_WHITE);
            uint8_t bg = sel ? COL_BLUE : COL_BLACK;
            char line[24];
            line[0] = sel ? '>' : ' '; line[1] = ' ';
            if (idx == 0u) {
                strcpy_P(line + 2, PSTR("<ATARI BASIC>"));
            } else {
                strncpy(line + 2, g_sd_names[idx - 1u], 12);
                line[14] = '\0';
            }
            fb_fill_rows(y, 14u, bg);
            fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
        }
    } else if (g_menu_tab == TAB_PUBLIC) {
        if (!g_net_conn) {
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_LGRAY, COL_BLACK, 1u, 1u);
        } else if (g_pub_count == 0u) {
            fb_draw_text_row(70u, 8u, PSTR("NO PUBLIC ROMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
        } else {
            uint8_t first = (g_pub_sel >= 7u) ? (uint8_t)(g_pub_sel - 6u) : 0u;
            for (uint8_t row = 0u; row < 7u; row++) {
                uint8_t idx = (uint8_t)(first + row);
                if (idx >= g_pub_count) break;
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (idx == g_pub_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_BLUE : COL_BLACK;
                char line[25];
                memset(line, ' ', 24); line[24] = '\0';
                line[0] = sel ? '>' : ' ';
                uint8_t n = 0u;
                while (g_pub_roms[idx].name[n] && n < 12u) { line[2 + n] = g_pub_roms[idx].name[n]; n++; }
                uint8_t kb = (uint8_t)((g_pub_roms[idx].size + 1023ul) >> 10);
                line[16] = (kb >= 10u) ? (char)('0' + (kb / 10u)) : ' ';
                line[17] = (char)('0' + (kb % 10u));
                line[18] = 'K';
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
        }
    } else {
        if (!g_net_conn) {
            fb_draw_text_row(70u, 8u, PSTR("UZENET OFFLINE"), COL_RED, COL_BLACK, 1u, 1u);
            fb_draw_text_row(88u, 8u, PSTR("PRESS Y TO RETRY"), COL_LGRAY, COL_BLACK, 1u, 1u);
        } else if (g_room_count == 0u) {
            fb_draw_text_row(64u, 8u, PSTR("NO OPEN 2P ROOMS"), COL_YELLOW, COL_BLACK, 1u, 1u);
            fb_draw_text_row(84u, 8u, PSTR("X:HOST LOADED ROM"), COL_GREEN, COL_BLACK, 1u, 1u);
            fb_draw_text_row(102u, 8u, PSTR("Y:REFRESH ROOMS"), COL_CYAN, COL_BLACK, 1u, 1u);
        } else {
            for (uint8_t row = 0u; row < g_room_count && row < 6u; row++) {
                uint8_t y = (uint8_t)(48u + row * 15u);
                uint8_t sel = (row == g_room_sel);
                uint8_t fg = sel ? COL_YELLOW : COL_WHITE;
                uint8_t bg = sel ? COL_BLUE : COL_BLACK;
                char line[25];
                memset(line, ' ', 24); line[24] = '\0';
                line[0] = sel ? '>' : ' ';
                line[1] = '#';
                line[2] = (char)('0' + ((g_rooms[row].id / 10u) % 10u));
                line[3] = (char)('0' + (g_rooms[row].id % 10u));
                uint8_t n = 0u;
                while (g_rooms[row].name[n] && n < 12u) { line[5 + n] = g_rooms[row].name[n]; n++; }
                line[18] = (char)('0' + g_rooms[row].players);
                line[19] = '/'; line[20] = '2';
                fb_fill_rows(y, 14u, bg);
                fb_draw_text_row(y, 4u, line, fg, bg, 0u, 1u);
            }
        }
    }

    fb_fill_rows(154u, 1u, COL_BLUE);
    fb_fill_rows(155u, 37u, COL_BLACK);
    if (g_menu_tab == TAB_NETPLAY) {
        fb_draw_text_row(157u, 4u, PSTR("A:JOIN X:PRTY Y:REFR"), COL_GREEN, COL_BLACK, 1u, 1u);
    } else {
        fb_draw_text_row(157u, 4u, PSTR("A:PLAY X:HOST L/R:TB"), COL_GREEN, COL_BLACK, 1u, 1u);
    }
    char info[27];
    memset(info, ' ', 26); info[26] = '\0';
    memcpy_P(info + 0,  g_has_64k ? PSTR("130XE 64K   ") : PSTR("XL/XEGS/5200"), 12);
    memcpy_P(info + 12, (g_has_sd_os == 1u) ? PSTR("OS:SD ") :
                        (g_has_sd_os == 2u) ? PSTR("OS:NET") : PSTR("OPEN  "), 6);
    memcpy_P(info + 18, g_net_conn ? PSTR("NET:OK") : PSTR("L/R:TB"), 6);
    fb_draw_text_row(173u, 4u, info, COL_LGRAY, COL_BLACK, 0u, 1u);
    fb_draw_hud_bar();
}

static void browser_enter_tab(uint8_t tab) {
    g_menu_tab = tab;
    if (tab == TAB_PUBLIC || tab == TAB_NETPLAY) {
        fb_fill_rows(46u, 108u, COL_BLACK);
        fb_draw_text_row(76u, 8u, PSTR("CONNECTING UZENET.."), COL_CYAN, COL_BLACK, 1u, 1u);
        if (tab == TAB_PUBLIC) (void)emunet_fetch_roms();
        else                   (void)emunet_fetch_rooms();
    }
    draw_browser_ui();
}

static void run_sd_browser(void) {
    u800_video_set_palette(U800_PAL_MENU);
    uint8_t saved_running = g_emu_running;
    if (g_net_state == NET_PLAYING) {
        emunet_leave_room();
    }
    g_emu_running = 0u; /* mute audio during browser */
    sd_scan_roms();
    uint8_t total_items = (uint8_t)(g_sd_count + 1u);
    if (g_sd_sel >= total_items) g_sd_sel = 0u;
    if (!saved_running && g_sd_count == 0u) {
        browser_enter_tab(TAB_PUBLIC);
    } else {
        draw_browser_ui();
    }

    uint16_t prev = ReadJoypad(0);
    g_kb_nav_press = 0u;
    g_kb_menu_req = 0u;
    for (;;) {
        WaitVsync(1u);
        UosAudioService();
        ReadControllers();
        kb_poll_ps2();
        uint16_t now = ReadJoypad(0);
        uint16_t pressed = (uint16_t)(now & (uint16_t)~prev);
        prev = now;
        if (g_kb_nav_press & 0x01u) pressed |= BTN_UP;
        if (g_kb_nav_press & 0x02u) pressed |= BTN_DOWN;
        if (g_kb_nav_press & 0x04u) pressed |= BTN_LEFT;
        if (g_kb_nav_press & 0x08u) pressed |= BTN_RIGHT;
        if (g_kb_nav_press & 0x10u) pressed |= BTN_A;
        if (g_kb_nav_press & 0x20u) pressed |= BTN_B;
        g_kb_nav_press = 0u;
        if (g_kb_menu_req) { g_kb_menu_req = 0u; pressed |= BTN_B; }

        if (pressed & (BTN_SR | BTN_RIGHT)) {
            browser_enter_tab((uint8_t)((g_menu_tab + 1u) % 3u));
            continue;
        }
        if (pressed & (BTN_SL | BTN_LEFT)) {
            browser_enter_tab((uint8_t)((g_menu_tab + 2u) % 3u));
            continue;
        }

        if (g_menu_tab == TAB_SD) {
            if (pressed & BTN_UP) {
                g_sd_sel = (g_sd_sel == 0u) ? (uint8_t)(total_items - 1u) : (uint8_t)(g_sd_sel - 1u);
                draw_browser_ui();
            } else if (pressed & BTN_DOWN) {
                g_sd_sel = (uint8_t)((g_sd_sel + 1u) % total_items);
                draw_browser_ui();
            } else if (pressed & (BTN_A | BTN_START | BTN_X)) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                fb_fill_rows(46u, 108u, COL_BLACK);
                uint8_t ok;
                if (g_sd_sel == 0u) {
                    fb_draw_text_row(84u, 10u, PSTR("BOOTING ATARI BASIC.."), COL_SKYBLUE, COL_BLACK, 1u, 1u);
                    ok = load_basic_only();
                    host_after = 0u;
                } else {
                    fb_draw_text_row(84u, 10u, PSTR("LOADING ATARI ROM..."), COL_YELLOW, COL_BLACK, 1u, 1u);
                    ok = load_cartridge_from_sd(g_sd_names[g_sd_sel - 1u]);
                }
                if (ok) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                        continue;
                    }
                    u800_video_set_palette(U800_PAL_ATARI);
                    fb_fill_rows(0u, 192u, 0u);
                    fb_draw_hud_bar();
                    g_prev_joy0 = ReadJoypad(0);
                    return;
                }
                fb_draw_text_row(102u, 10u, PSTR("LOAD FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u);
                draw_browser_ui();
            }
        } else if (g_menu_tab == TAB_PUBLIC) {
            if ((pressed & BTN_UP) && g_pub_count > 0u) {
                g_pub_sel = (g_pub_sel == 0u) ? (uint8_t)(g_pub_count - 1u) : (uint8_t)(g_pub_sel - 1u);
                draw_browser_ui();
            } else if ((pressed & BTN_DOWN) && g_pub_count > 0u) {
                g_pub_sel = (uint8_t)((g_pub_sel + 1u) % g_pub_count);
                draw_browser_ui();
            } else if (pressed & BTN_Y) {
                g_net_conn = 0u;
                browser_enter_tab(TAB_PUBLIC);
            } else if ((pressed & (BTN_A | BTN_START | BTN_X)) && g_pub_count > 0u) {
                uint8_t host_after = (pressed & BTN_X) ? 1u : 0u;
                if (emunet_download_public_rom(g_pub_sel)) {
                    if (host_after) {
                        if (emunet_host_room()) return;
                        draw_browser_ui();
                        continue;
                    }
                    u800_video_set_palette(U800_PAL_ATARI);
                    fb_fill_rows(0u, 192u, 0u);
                    fb_draw_hud_bar();
                    g_prev_joy0 = ReadJoypad(0);
                    return;
                }
                fb_draw_text_row(120u, 10u, PSTR("DOWNLOAD FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u);
                draw_browser_ui();
            }
        } else {
            if ((pressed & BTN_UP) && g_room_count > 0u) {
                g_room_sel = (g_room_sel == 0u) ? (uint8_t)(g_room_count - 1u) : (uint8_t)(g_room_sel - 1u);
                draw_browser_ui();
            } else if ((pressed & BTN_DOWN) && g_room_count > 0u) {
                g_room_sel = (uint8_t)((g_room_sel + 1u) % g_room_count);
                draw_browser_ui();
            } else if (pressed & BTN_Y) {
                browser_enter_tab(TAB_NETPLAY);
            } else if (pressed & BTN_X) {
                if (emunet_party_create(&g_ep_ops)) return;
                browser_enter_tab(TAB_NETPLAY);
            } else if ((pressed & (BTN_A | BTN_START)) && g_room_count > 0u) {
                if (emunet_join_room(g_room_sel)) return;
                fb_draw_text_row(120u, 8u, PSTR("JOIN FAILED!"), COL_RED, COL_BLACK, 1u, 1u);
                WaitVsync(45u);
                browser_enter_tab(TAB_NETPLAY);
            }
        }

        if ((pressed & (BTN_B | BTN_SELECT)) && saved_running && !g_emu_lost) {
            g_emu_running = 1u;
            g_force_pending = 1u;
            u800_video_set_palette(U800_PAL_ATARI);
            fb_fill_rows(0u, 192u, 0u);
            fb_draw_hud_bar();
            /* Force full ANTIC repaint on resume */
            uint8_t cfg = u800_cfg_flags(1u);
            (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW,
                                        (uint16_t)(A800_IO_VM_host_io + 6u),
                                        A800_IO_VM_DATA_BYTES, &cfg, 1u, 1u);
            memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
            g_prev_joy0 = ReadJoypad(0);
            return;
        }
    }
}

/* =========================================================================
 * Encode SNES P1/P2 + Console Keys + 5200 Pots/Keypad + PS/2 -> host_io[16]
 * ========================================================================= */
static uint8_t ascii_to_5200_key(uint8_t ch) {
    switch (ch) {
        case '1': return 0x1Fu; case '2': return 0x1Du; case '3': return 0x1Bu;
        case '4': return 0x17u; case '5': return 0x15u; case '6': return 0x13u;
        case '7': return 0x0Fu; case '8': return 0x0Du; case '9': return 0x0Bu;
        case '*': return 0x07u; case '0': return 0x05u; case '#': return 0x03u;
        case 0x0Du: return 0x19u; /* Enter -> 5200 START */
        case 'P':   return 0x11u; /* P     -> 5200 PAUSE */
        case 'R':   return 0x09u; /* R     -> 5200 RESET */
        default:    return 0xFFu;
    }
}

static void encode_u800_host_io(uint16_t j0, uint16_t j1, uint8_t out[16], uint8_t force_redraw) {
    memset(out, 0, 16u);
    /* [0] PIA PORTA: bits 0..3 = P1 joy (U,D,L,R active-low), bits 4..7 = P2 joy */
    uint8_t pa = 0xFFu;
    if (j0 & BTN_UP)    pa &= (uint8_t)~0x01u;
    if (j0 & BTN_DOWN)  pa &= (uint8_t)~0x02u;
    if (j0 & BTN_LEFT)  pa &= (uint8_t)~0x04u;
    if (j0 & BTN_RIGHT) pa &= (uint8_t)~0x08u;
    if (j1 & BTN_UP)    pa &= (uint8_t)~0x10u;
    if (j1 & BTN_DOWN)  pa &= (uint8_t)~0x20u;
    if (j1 & BTN_LEFT)  pa &= (uint8_t)~0x40u;
    if (j1 & BTN_RIGHT) pa &= (uint8_t)~0x80u;
    out[0] = pa;

    /* [1] GTIA TRIG0 / TRIG1 + 5200 Top Fire (bits 2..3, active-low) */
    uint8_t trig = 0xFFu;
    if (g_is_5200) {
        if (j0 & (BTN_B | BTN_A)) trig &= (uint8_t)~0x01u;
        if (j1 & (BTN_B | BTN_A)) trig &= (uint8_t)~0x02u;
        if (j0 & (BTN_Y | BTN_X)) trig &= (uint8_t)~0x04u; /* 5200 P1 Top Fire */
        if (j1 & (BTN_Y | BTN_X)) trig &= (uint8_t)~0x08u; /* 5200 P2 Top Fire */
    } else {
        if (j0 & (BTN_A | BTN_B | BTN_Y)) trig &= (uint8_t)~0x01u;
        if (j1 & (BTN_A | BTN_B | BTN_Y)) trig &= (uint8_t)~0x02u;
    }
    out[1] = trig;

    /* [2] GTIA CONSOL: bit0=START, bit1=SELECT, bit2=OPTION (active-low) */
    uint8_t cons = 0x07u;
    if (j0 & BTN_START) cons &= (uint8_t)~0x01u;
    if (j0 & BTN_SL)    cons &= (uint8_t)~0x02u;
    if (j0 & BTN_SR)    cons &= (uint8_t)~0x04u;
    out[2] = cons;

    /* [3..5] POKEY Keyboard / Atari 5200 Keypad */
    if (g_is_5200) {
        uint8_t k52 = 0xFFu;
        if (j0 & BTN_START)      k52 = 0x19u; /* 5200 START */
        else if (j0 & BTN_SL)    k52 = 0x11u; /* 5200 PAUSE */
        else if (j0 & BTN_SR)    k52 = 0x09u; /* 5200 RESET */
        else if (g_kb_held && g_net_state != NET_PLAYING) k52 = ascii_to_5200_key(g_kb_code);

        if (k52 != 0xFFu) {
            if (!g_5200_pad_held || k52 != g_5200_pad_code) {
                g_5200_pad_code = k52;
                g_5200_pad_seq++;
            }
            g_5200_pad_held = 1u;
        } else {
            g_5200_pad_held = 0u;
        }
        out[3] = g_5200_pad_code;
        out[4] = g_5200_pad_seq;
        out[5] = g_5200_pad_held ? 1u : 0u;
    } else if (g_net_state == NET_PLAYING) {
        out[3] = 0xFFu;
        out[4] = 0u;
        out[5] = 0u;
    } else {
        out[3] = g_kb_code;
        out[4] = g_kb_seq;
        out[5] = (uint8_t)((g_kb_held ? 1u : 0u) | (g_kb_shift ? 2u : 0u));
    }

    /* [6] cfg_flags */
    out[6] = u800_cfg_flags(force_redraw);

    /* [7..10] Atari 5200 Analog Pots (POT0=P1X, POT1=P1Y, POT2=P2X, POT3=P2Y, center=114) */
    out[7]  = (j0 & BTN_LEFT)  ? 16u : ((j0 & BTN_RIGHT) ? 212u : 114u);
    out[8]  = (j0 & BTN_UP)    ? 16u : ((j0 & BTN_DOWN)  ? 212u : 114u);
    out[9]  = (j1 & BTN_LEFT)  ? 16u : ((j1 & BTN_RIGHT) ? 212u : 114u);
    out[10] = (j1 & BTN_UP)    ? 16u : ((j1 & BTN_DOWN)  ? 212u : 114u);
}

/* =========================================================================
 * GPU DIRTY_RLE Strip Blitter (48 strips of 4 rows = 192 lines, round-robin)
 * ========================================================================= */
static void a800_pull_video_strips(void) {
    for (uint8_t sent = 0u; sent < 24u; sent++) {
        if (!cp_uart_safe_now(0u)) break;

        uint8_t found = 0xFFu;
        for (uint8_t k = 0u; k < 48u; k++) {
            uint8_t s = (uint8_t)(g_scan_strip + k);
            if (s >= 48u) s = (uint8_t)(s - 48u);
            if (g_dirty_strips[s >> 3] & (uint8_t)(1u << (s & 7u))) {
                found = s;
                break;
            }
        }
        if (found == 0xFFu) break;

        g_dirty_strips[found >> 3] &= (uint8_t)~(1u << (found & 7u));
        g_scan_strip = (uint8_t)(found + 1u);
        if (g_scan_strip >= 48u) g_scan_strip = 0u;

        uint16_t y0 = (uint16_t)found * 4u;
        coproc_cmd_fb_read_lines_t req;
        req.start_line = y0;
        req.line_count = 4u;
        req.pack_mode  = COPROC_FB_PACK_DIRTY_RLE;
        req.reserved   = 0u;
        if (!cp_send_cmd(COPROC_CMD_FB_READ_LINES, &req, sizeof(req), COPROC_RSP_FB_LINES)) break;

        const uint8_t *pl = ucp_avr_rx_payload(&g_rx);
        uint16_t plen = g_rx.hdr.length;
        if (plen < sizeof(coproc_rsp_fb_lines_t) + 1u) continue;
        coproc_rsp_fb_lines_t rsp;
        memcpy(&rsp, pl, sizeof(rsp));
        uint16_t lc = rsp.line_count;
        if (lc > 4u) lc = 4u;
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
            fb_write_row((uint16_t)(y0 + i), g_row_buf);
        }
    }
}

/* =========================================================================
 * Main Entry Point
 * ========================================================================= */
int main(void) {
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
    fb_fill_rows(0u, COLECO_FB_H, COL_BLACK);
    fb_fill_rows(4u, 3u, COL_BROWN);
    fb_fill_rows(7u, 3u, COL_LGRAY);
    fb_fill_rows(10u, 2u, COL_YELLOW);
    fb_draw_text_row(18u, 8u, PSTR("U800XL XL/XE/5200"), COL_YELLOW, COL_BLACK, 1u, 1u);
    fb_draw_text_row(36u, 8u, PSTR("6502C ANTIC GTIA POKEY"), COL_SKYBLUE, COL_BLACK, 1u, 1u);
    fb_draw_text_row(54u, 8u, PSTR("MOUNTING SD CARD..."), COL_LGRAY, COL_BLACK, 1u, 1u);

    (void)sd_mount_safe();
    fb_draw_text_row(70u, 8u,
                     g_sd_ok ? PSTR("SD OK! INIT COPROC..") : PSTR("NO SD! INIT COPROC.."),
                     g_sd_ok ? COL_GREEN : COL_YELLOW, COL_BLACK, 1u, 1u);

    if (!u800_coproc_init()) {
        char err[24];
        strcpy_P(err, PSTR("COPROC ERR 00"));
        err[11] = (char)('0' + (g_init_err / 10u));
        err[12] = (char)('0' + (g_init_err % 10u));
        fb_draw_text_row(90u, 8u, err, COL_RED, COL_BLACK, 0u, 1u);
        for (;;) { WaitVsync(1u); UosAudioService(); }
    }

    run_sd_browser();

    /* Main 60 Hz pipelined emulation loop */
    for (;;) {
        WaitVsync(1u);
        UosAudioService();
        ReadControllers();
        kb_poll_ps2();
        uint16_t j0 = ReadJoypad(0);
        uint16_t j1 = ReadJoypad(1);
        uint16_t pressed0 = (uint16_t)(j0 & (uint16_t)~g_prev_joy0);
        g_prev_joy0 = j0;

        if ((pressed0 & BTN_SELECT) || g_kb_menu_req) {
            g_kb_menu_req = 0u; 
            if (g_net_state == NET_PLAYING) {
                u800_video_set_palette(U800_PAL_MENU);
                uint8_t act = emunet_party_pause_prompt(&g_ep_ops);
                if (act == EP_PAUSE_RESUME) { u800_video_set_palette(U800_PAL_ATARI); fb_fill_rows(0u, 192u, COL_BLACK); fb_draw_hud_bar(); continue; }
                if (act == EP_PAUSE_LOBBY) {
                    g_net_state = NET_OFF;
                    if (!emunet_party_resume(&g_ep_ops)) run_sd_browser();
                    continue;
                }
            }
            run_sd_browser();
            continue;
        }

        if (g_net_state == NET_PLAYING) {
            g_net_accum_j |= j0;
            if (g_net_subframe == 0u) {
                uint8_t slot = (uint8_t)(g_net_exec_step & (NET_RING_SIZE - 1u));
                uint16_t wait_frames = 0u;
                uint8_t resend_cnt = 0u;
                for (;;) {
                    coproc_rsp_umx_io_t rsp; const uint8_t *d = 0; uint16_t dl = 0u;
                    while (emunet_poll(&rsp, &d, &dl) && rsp.ev_type) {
                        if (rsp.ev_type != 0x03u || dl < 1u) continue;
                        if (d[0] == EP_S_LOBBY_RETURN) {
                            g_net_state = NET_OFF; u800_video_set_palette(U800_PAL_MENU);
                            if (!emunet_party_resume(&g_ep_ops)) run_sd_browser();
                            goto next_frame;
                        }
                        if (d[0] == EN_S_PEER_LEFT) {
                            emunet_leave_room();
                            run_sd_browser();
                            goto next_frame;
                        }
                        if (d[0] == EN_S_STEP_INPUTS && dl >= 7u) {
                            uint16_t st = rd_le16(d + 1u);
                            if ((uint16_t)(st - g_net_exec_step) < NET_RING_SIZE) {
                                uint8_t si = (uint8_t)(st & (NET_RING_SIZE - 1u));
                                g_net_ring[si].step  = st;
                                g_net_ring[si].p1    = rd_le16(d + 3u);
                                g_net_ring[si].p2    = rd_le16(d + 5u);
                                g_net_ring[si].valid = 1u;
                            }
                        }
                    }
                    if (g_net_ring[slot].valid && g_net_ring[slot].step == g_net_exec_step) break;
                    WaitVsync(1u);
                    UosAudioService();
                    ReadControllers();
                    uint16_t cj = ReadJoypad(0);
                    if ((cj & BTN_SELECT) && !(g_prev_joy0 & BTN_SELECT)) {
                        g_prev_joy0 = cj;
                        run_sd_browser();
                        goto next_frame;
                    }
                    g_prev_joy0 = cj;
                    if (++resend_cnt >= 15u) {
                        resend_cnt = 0u;
                        uint8_t rp[5];
                        rp[0] = EN_C_INPUT;
                        wr_le16(rp + 1u, g_net_exec_step);
                        wr_le16(rp + 3u, g_net_accum_j);
                        (void)emunet_send(rp, sizeof(rp));
                    }
                    if (++wait_frames >= 600u) {
                        emunet_leave_room();
                        run_sd_browser();
                        goto next_frame;
                    }
                }
                g_net_p1_j = g_net_ring[slot].p1;
                g_net_p2_j = g_net_ring[slot].p2;
                g_net_ring[slot].valid = 0u;
                g_net_exec_step++;
                uint8_t pkt[5];
                pkt[0] = EN_C_INPUT;
                wr_le16(pkt + 1u, g_net_send_step++);
                wr_le16(pkt + 3u, g_net_accum_j);
                (void)emunet_send(pkt, sizeof(pkt));
                g_net_accum_j = 0u;
            }
            if (++g_net_subframe >= NET_STEP_FRAMES) g_net_subframe = 0u;
            j0 = g_net_p1_j;
            j1 = g_net_p2_j;
        }

        /* 1. Upload PIA P1/P2 joysticks + GTIA TRIG/CONSOL + POKEY keyboard (NO_ACK) */
        uint8_t hio[16];
        encode_u800_host_io(j0, j1, hio, g_force_pending);
        (void)cp_arena_upload_chunk(SLOT_VM_DATA, COPROC_BUF_RAW, A800_IO_VM_host_io,
                                    A800_IO_VM_DATA_BYTES, hio, 16u, 1u);

        memset(g_dirty_strips, 0xFF, sizeof(g_dirty_strips));
        a800_pull_video_strips();

        /* 2. Fire pipelined NO_ACK generic 6502C + ANTIC/GTIA/POKEY VM step (29,868 cyc = 1.79 MHz!) */
        coproc_cmd_cpu_step_t cs;
        cs.cycle_budget = U800_FRAME_CYC;
        cs.out_offset   = 0u;
        cs.out_bytes    = 0u;
        (void)cp_send_cmd_flags(COPROC_CMD_CPU_STEP, COPROC_FLAG_NO_ACK,
                                &cs, sizeof(cs), 0u);
        g_force_pending = 0u; /* this step carried CFG_FORCE_REDRAW */
    next_frame:;
    }
}
