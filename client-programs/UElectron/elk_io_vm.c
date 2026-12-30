/*
 * UElectron — Acorn Electron (1983) ULA I/O, video, sound and ROM-paging VM
 *
 * Runs on generic UzeNet Coprocessor primitives:
 *   - COPROC_CPU_6502, 2.00 MHz guest clock; one PAL frame = 40,000 guest cycles
 *     (the AVR steps 33,333 cycles per 60 Hz Uzebox frame, so guest time runs at 2 MHz)
 *   - 32 KiB RAM: $0000-$2FFF in SLOT_RAM_LO, $3000-$7FFF in SLOT_VM_DATA (elk_vram)
 *   - ULA ($FE00-$FE0F) trapped by COPROC_IO_HOOK_VM ($FE00-$FEFF):
 *       * $FE00: interrupt status (R: master, POR, display end, RTC) / enable (W)
 *       * $FE02-$FE03: screen start address, wrapped at $8000 per byte like the ULA
 *       * $FE04: cassette data register (no tape)
 *       * $FE05: interrupt clear (b4 display end, b5 RTC, b6 high tone) and ROM select;
 *                pages $8000-$BFFF are remapped at run time (CPU_MEM_MAP via SYS DISPATCH):
 *                ROM 8/9 = keyboard (SLOT_KBD table), 10/11 = BASIC (SLOT_BASIC, if loaded),
 *                others read $FF
 *       * $FE06: sound counter, f = 31,250 / (N+1) Hz (as MAME's electron_ula)
 *       * $FE07: b5..3 = MODE 0..6, b2..1 = 01 sound on, b7 = caps lock LED
 *       * $FE08-$FE0F: palette, bit layout as MAME electron_ula update_palette(); no
 *                      hardware flash (the MOS flashes colours by rewriting the palette)
 *       * $FE10-$FE15: (non-Electron) 3-voice sound expansion used by the built-ins
 *       * $FE20-$FE2F / $FEFC-$FEFD: (non-Electron) keyboard columns, pads, ASCII queue
 *         for the clean-room MOS and built-ins. The ULA registers are not mirrored here.
 *   - Video: 160x192 4bpp FB, 48 strips of 4 lines; each strip is gathered from the
 *     cell-ordered screen RAM, de-interleaved by a native LUT remap and drawn with
 *     FB_OP_BITMAP_SCALE. host_io[16] b4 selects the whole 256-line screen squeezed
 *     into 192 lines (6 of every 8 lines kept) instead of the top 192 lines 1:1.
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA    0
#define SLOT_VM_CODE    1
#define SLOT_KBD        4   /* keyboard read table for ROM 8/9 + language stub (main.c) */
#define SLOT_BASIC      5   /* 16 KiB BASIC ROM for ROM 10/11 (main.c, optional) */

/* Generic GPU opcodes */
#define FB_OP_BITMAP_SCALE 0x23
#define BM_FMT_2BPP     1   /* COPROC_BMSCALE_FMT_2BPP_CHUNKY */
#define BM_FMT_4BPP     3   /* COPROC_BMSCALE_FMT_4BPP_PACKED */

/* Coprocessor commands / memory map kinds used through __dispatch */
#define CMD_CPU_MEM_MAP 0x48
#define MAP_UNMAPPED    0
#define MAP_ARENA_RO    2

/* host_io[16] cfg bits (main.c) */
#define CFG_FORCE       0x01u
#define CFG_HAS_BASIC   0x08u
#define CFG_FULL_VIEW   0x10u
#define CFG_LANG_STUB   0x20u
#define CFG_HAS_KBD     0x40u
#define CFG_ROM_MASK    (CFG_HAS_BASIC | CFG_LANG_STUB | CFG_HAS_KBD)

/* native VM memops */
#define MEMOP_CRC32     4
#define MEMOP_LUT_REMAP 5

/* Generic APU opcodes */
#define APU_W_TRIGGER   0x01
#define APU_W_PITCH     0x03
#define APU_W_VOL_PAN   0x04
#define APU_W_PARAM     0x05
#define APU_SRC_PULSE   1
#define APU_SRC_LFSR    3
#define APU_GATE_ON     0x01
#define APU_P_DUTY      1
#define APU_P_LFSR_LO   7  /* COPROC_APU_P_LFSR_TAP_LO (4 is P_VOL) */
#define APU_P_LFSR_W    6

/* IO_HOOK_VM mailbox kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Electron PAL timing: 2.00 MHz / 50 Hz = 40,000 guest cycles per frame.
 * 4 render bands x 10,000 cycles = 12 strips/band (48 strips = 192 FB lines).
 * The RTC IRQ fires once per frame (band 1, ~line 156; the ULA uses line 99) and
 * display end once per frame (band 3). */
#define ELK_FRAME_CYC   40000u
#define ELK_BAND_CYC    10000u

/* MUST be first global (offset 4 in SLOT_VM_DATA): 20 KiB Electron High/Video RAM ($3000-$7FFF) */
uint8_t elk_vram[20480];

/* Standard 24-byte COPROC_IO_HOOK_VM mailbox */
typedef struct {
    uint32_t addr;
    uint32_t val;
    uint32_t op;
    uint32_t total_cycles;
    uint32_t ctl_flags;
    uint32_t next_event_cyc;
} io_mbox_t;

io_mbox_t mbox;

/* Host-written inputs (24 bytes, uploaded once per frame by AVR):
 *   [0..13] 14 Acorn Electron keyboard columns (bits 3..0 active-HIGH)
 *   [14]    P1 gamepad active-HIGH: b0=R b1=L b2=U b3=D b4=Fire1 b5=Fire2 b6=Sel b7=Start
 *   [15]    P2 gamepad active-HIGH: b0=R b1=L b2=U b3=D b4=Fire1 b5=Fire2 b6=Sel b7=Start
 *   [16]    cfg_flags: b0=force_redraw, b1=net2p_active, b2=net2p_seat, b3=BASIC in
 *           SLOT_BASIC, b4=256-line view, b5=language stub in ROM 10/11, b6=SLOT_KBD
 *   [17]    kbd_ascii_char (latest PS/2 ASCII key for Electron MOS fast-key queue; 0=none)
 *   [18]    kbd_ascii_seq  (incremented by AVR on each new key press)
 *   [19..23] reserved */
uint8_t host_io[24];

/* Host-readable Electron ULA status (16 bytes, returned in CPU_STEP out_bytes):
 *   [0]     frame_seq
 *   [1]     ula_mode (0..6)
 *   [2]     ula_misc ($FE07)
 *   [3]     rom_bank ($FE05 low nibble)
 *   [4]     apu_active_mask (bits 0..3)
 *   [5]     dirty_strip_count
 *   [6..11] 48-bit dirty strip mask (strips 0..47 -> 192 rows / 4 rows/strip)
 *   [12..15] reserved */
uint8_t elk_status[16];

/* Strip scratch (640 B): [0..319] 4 gathered lines (or the keyboard table while
 * the keyboard is rebuilt), [384..639] the 256-byte de-interleave LUT. */
uint8_t strip_buf[640];
#define PX_LUT (strip_buf + 384)

/* Dirty-strip hash cache (48 strips of 160x4 = 192 lines) */
static uint32_t strip_hash[48];
static uint8_t  acc_dirty[6];
static uint8_t  acc_cnt;

/* 4-byte-aligned APU command buffer, BITMAP_SCALE record, MEM_MAP request */
static uint32_t cmd_words[8];
#define cmd_buf ((uint8_t *)cmd_words)
static uint32_t bm_words[11];
#define bm_cmd ((uint8_t *)bm_words)
static uint32_t map_words[9];
static uint32_t map_rsp[4];

/* ULA ($FE00-$FE0F) state */
static uint8_t  ula_isr;         /* $FE00 read: b0=Master, b1=POR, b2=DispEnd, b3=RTC, b4=Rx, b5=Tx, b6=HT */
static uint8_t  ula_ier;         /* $FE00 write: interrupt enable mask */
static uint8_t  ula_scr_lo;      /* $FE02: screen start low */
static uint8_t  ula_scr_hi;      /* $FE03: screen start high */
static uint8_t  ula_cass_data;   /* $FE04: cassette shift reg */
static uint8_t  ula_rom_bank;    /* $FE05 low nibble: active sideways ROM bank */
static uint8_t  rom_class_cur;   /* mapping now on $8000-$BFFF: 0 kbd, 1 BASIC, 2 stub, 3 empty */
static uint8_t  rom_cfg_last;    /* host_io[16] & CFG_ROM_MASK when it was mapped */
static uint8_t  ula_snd_div;     /* $FE06: ULA tone counter (f = 31,250 / (N+1) Hz) */
static uint8_t  ula_misc;        /* $FE07: b5..3=MODE(0..6), b2..1=sound/cass, b7=caps */
static uint8_t  ula_pal_raw[8];  /* $FE08-$FE0F raw inverted ULA palette registers */
static uint8_t  ula_pal[20];     /* [0..15] RGB 0..7 per pen; [16] mode, [17] view (strip signature) */

/* Optional Electron Sound Expansion ($FE10-$FE15) for rich 4-voice arcade sound */
static uint8_t  exp_div[3];      /* ch1 bass, ch2 chord, ch3 noise divider */
static uint8_t  exp_vol[3];      /* 0..15 volume */
static uint8_t  apu_init_mask;
static uint8_t  apu_active_mask;

/* Timing & frame scheduler */
static uint32_t next_band_cyc;
static uint8_t  band_idx;

/* Renderer setup for the current band */
static uint16_t r_scr, r_base, r_span, r_stride, r_cells;
static uint8_t  r_rows, r_pitch10, r_full, lut_mode;

/* Last keyboard columns written to SLOT_KBD */
static uint8_t  kb_last[14];
static uint8_t  kb_valid;

/* Fast ASCII key ring (fed by host_io[17..18]) */
static uint8_t  key_ring[16];
static uint8_t  key_head, key_tail, last_key_seq;

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

/* =========================================================================
 * ULA palette ($FE08-$FE0F -> ula_pal[0..15]), as MAME electron_ula update_palette():
 * registers are active low; for each even/odd pair e/o (inverted):
 *   pen+0:  R=o.0 G=o.4 B=e.4      pen+2:  R=o.1 G=o.5 B=e.5
 *   pen+8:  R=o.2 G=e.2 B=e.6      pen+10: R=o.3 G=e.3 B=e.7
 * with pen = 0, 4, 5, 1 for the pairs at $FE08, $FE0A, $FE0C, $FE0E.
 * ula_pal: R=bit0, G=bit1, B=bit2.
 * ========================================================================= */
static void ula_decode_pair(uint8_t ev, uint8_t od, uint8_t pen) {
    uint8_t e = (uint8_t)(ev ^ 0xFFu);
    uint8_t o = (uint8_t)(od ^ 0xFFu);
    ula_pal[pen]       = (uint8_t)((o & 1u)        | ((o >> 3) & 2u) | ((e >> 2) & 4u));
    ula_pal[pen + 2u]  = (uint8_t)(((o >> 1) & 1u) | ((o >> 4) & 2u) | ((e >> 3) & 4u));
    ula_pal[pen + 8u]  = (uint8_t)(((o >> 2) & 1u) | ((e >> 1) & 2u) | ((e >> 4) & 4u));
    ula_pal[pen + 10u] = (uint8_t)(((o >> 3) & 1u) | ((e >> 2) & 2u) | ((e >> 5) & 4u));
}

static void ula_rebuild_palette(void) {
    ula_decode_pair(ula_pal_raw[0], ula_pal_raw[1], 0u);
    ula_decode_pair(ula_pal_raw[2], ula_pal_raw[3], 4u);
    ula_decode_pair(ula_pal_raw[4], ula_pal_raw[5], 5u);
    ula_decode_pair(ula_pal_raw[6], ula_pal_raw[7], 1u);
}

static void ula_set_default_palette(void) {
    /* Power-on palette: pen c -> RGB (c & 7). Raw values checked against MAME's decoder. */
    ula_pal_raw[0] = 0xF7u; ula_pal_raw[1] = 0xDFu;
    ula_pal_raw[2] = 0x07u; ula_pal_raw[3] = 0xDFu;
    ula_pal_raw[4] = 0x07u; ula_pal_raw[5] = 0xD0u;
    ula_pal_raw[6] = 0xF7u; ula_pal_raw[7] = 0xD0u;
    ula_rebuild_palette();
}

/* =========================================================================
 * ULA sound ($FE06/$FE07) + non-Electron expansion ($FE10-$FE15)
 * ========================================================================= */
static void apu_set_pulse(uint8_t ch, uint32_t hz, uint8_t vol8) {
    if (vol8 == 0u) {
        apu_active_mask &= (uint8_t)~(1u << ch);
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch;
        cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        return;
    }
    if (hz < 32u) hz = 32u;
    if (hz > 4800u) hz = 4800u;
    uint32_t pinc = hz * 272974u;
    apu_active_mask |= (uint8_t)(1u << ch);

    if ((apu_init_mask & (1u << ch)) == 0u) {
        apu_init_mask |= (uint8_t)(1u << ch);
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = ch;
        cmd_buf[2] = APU_SRC_PULSE; cmd_buf[3] = 128u;
        cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = ch;
        cmd_buf[2] = APU_P_DUTY; cmd_buf[3] = 128u;
        __apu_write(cmd_buf, 4);
    }
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = ch; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = ch;
    cmd_buf[10] = vol8; cmd_buf[11] = 0u;
    __apu_write(cmd_buf, 12);
}

static void apu_set_noise(uint32_t hz, uint8_t vol8) {
    if (vol8 == 0u) {
        apu_active_mask &= (uint8_t)~8u;
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 3u;
        cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        return;
    }
    if (hz < 180u) hz = 180u;
    if (hz > 7600u) hz = 7600u;
    uint32_t pinc = hz * 272974u;
    apu_active_mask |= 8u;

    if ((apu_init_mask & 8u) == 0u) {
        apu_init_mask |= 8u;
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = 3u;
        cmd_buf[2] = APU_SRC_LFSR; cmd_buf[3] = 128u;
        cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u; cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x09u;
        cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = 3u; cmd_buf[6] = APU_P_LFSR_W;  cmd_buf[7] = 17u;
        __apu_write(cmd_buf, 8);
    }
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = 3u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = 3u;
    cmd_buf[10] = vol8; cmd_buf[11] = 0u;
    __apu_write(cmd_buf, 12);
}

static void ula_sync_sound(void) {
    /* Voice 0: ULA sound ($FE06 divider, $FE07 bits 2..1 == 01). MAME electron_ula:
     * f = (16 MHz / 16) / (32 * (N+1)) = 31,250 / (N+1) Hz. */
    uint8_t snd_on = ((ula_misc & 0x06u) == 0x02u);
    if (snd_on) {
        uint32_t hz = 31250u / ((uint32_t)ula_snd_div + 1u);
        apu_set_pulse(0u, hz, 165u);
    } else {
        apu_set_pulse(0u, 440u, 0u);
    }
}

static void exp_sync_sound(uint8_t idx) {
    if (idx < 2u) {
        uint32_t hz = 31250u / ((uint32_t)exp_div[idx] + 1u);
        apu_set_pulse((uint8_t)(1u + idx), hz, (uint8_t)(exp_vol[idx] * 11u));
    } else {
        uint32_t hz = 62500u / ((uint32_t)exp_div[2] + 1u);
        apu_set_noise(hz, (uint8_t)(exp_vol[2] * 11u));
    }
}

static void ula_update_irq(void) {
    if ((ula_isr & ula_ier & 0x7Cu) != 0u) {
        ula_isr |= 0x01u;
        mbox.ctl_flags |= 1u;
    } else {
        ula_isr &= (uint8_t)~0x01u;
        mbox.ctl_flags &= ~1u;
    }
}

/* =========================================================================
 * Sideways ROM paging: remap $8000-$BFFF (pages 8..11) when the ROM class changes
 * ========================================================================= */
static void rom_apply(void) {
    uint8_t cfg = (uint8_t)(host_io[16] & CFG_ROM_MASK);
    uint8_t bank = ula_rom_bank;
    uint8_t cls = 3u;
    if ((bank & 0x0Eu) == 0x08u) {
        if (cfg & CFG_HAS_KBD) cls = 0u;
    } else if ((bank & 0x0Eu) == 0x0Au) {
        if (cfg & CFG_LANG_STUB)      cls = 2u;
        else if (cfg & CFG_HAS_BASIC) cls = 1u;
    }
    if (cls == rom_class_cur && cfg == rom_cfg_last) return;
    rom_class_cur = cls;
    rom_cfg_last = cfg;

    uint8_t *q = (uint8_t *)map_words;
    q[0] = 1u; q[1] = 8u; q[2] = 4u; q[3] = 0u;
    uint8_t pg;
    for (pg = 0u; pg < 4u; pg++) {
        uint8_t *r = q + 4u + (pg << 3);
        r[0] = MAP_UNMAPPED; r[1] = 0u; r[2] = 0u; r[3] = 0u;
        r[4] = 0u; r[5] = 0u; r[6] = 0xFFu; r[7] = 0u;
        if (cls == 0u) {
            /* Keyboard: a read ORs the columns whose address line A0..A13 is low.
             * SLOT_KBD holds the bytes the MOS reads (see kb_update); page p maps at
             * slot offset 3-p so the A12/A13 variants land on separate bytes. */
            r[0] = MAP_ARENA_RO; r[1] = SLOT_KBD; r[2] = (uint8_t)(3u - pg); r[6] = 0u;
        } else if (cls == 1u) {
            r[0] = MAP_ARENA_RO; r[1] = SLOT_BASIC; r[3] = (uint8_t)(pg << 4);
        } else if (cls == 2u && pg == 0u) {
            /* 64-byte language ROM stub at SLOT_KBD+0x100 (written by main.c) */
            r[0] = MAP_ARENA_RO; r[1] = SLOT_KBD; r[3] = 0x01u; r[4] = 64u;
        }
    }
    __dispatch(CMD_CPU_MEM_MAP, q, 36, map_rsp, 16);
}

/* Rebuild the keyboard bytes in SLOT_KBD when host_io[0..13] changes.
 * Bytes read by Electron MOS 1.00: $8000 (all columns), $A000 (all but 13),
 * $9FFF (13), $AFFF (12), $B7FF/$BBFF/$BDFF/$BEFF (11..8), $BF00+Y (0..7, any Y). */
static void kb_update(void) {
    if (!(host_io[16] & CFG_HAS_KBD)) return;
    if (kb_valid && memcmp(kb_last, host_io, 14) == 0) return;
    memcpy(kb_last, host_io, 14);
    kb_valid = 1u;
    uint8_t *t = strip_buf;
    uint16_t m, j;
    uint8_t k;
    t[255] = 0u;
    for (k = 0u, m = 1u; k < 8u; k++, m = (uint16_t)(m << 1)) {
        uint8_t col = (uint8_t)(host_io[k] & 15u);
        for (j = 0u; j < m; j++) t[255u - j - m] = (uint8_t)(t[255u - j] | col);
    }
    uint8_t c12 = (uint8_t)(host_io[12] & 15u), c13 = (uint8_t)(host_io[13] & 15u);
    uint8_t lo = (uint8_t)(t[0] | host_io[8] | host_io[9] | host_io[10] | host_io[11]);
    lo &= 15u;
    t[256] = (uint8_t)(lo | c12);        /* slot 1      = $A000 */
    t[257] = (uint8_t)(lo | c13);        /* slot 2      = $9000 */
    t[258] = (uint8_t)(lo | c12 | c13);  /* slot 3      = $8000 */
    t[259] = c12;                        /* slot 0x1000 = $AFFF */
    t[260] = c13;                        /* slot 0x1001 = $9FFF */
    t[261] = (uint8_t)(c12 | c13);       /* slot 0x1002 = $8FFF */
    t[262] = (uint8_t)(host_io[11] & 15u);
    t[263] = (uint8_t)(host_io[10] & 15u);
    t[264] = (uint8_t)(host_io[9] & 15u);
    t[265] = (uint8_t)(host_io[8] & 15u);
    __slot_copy(SLOT_KBD, 0xF00, 0xFF, t, 256);
    __slot_copy(SLOT_KBD, 1, 0xFF, t + 256, 3);
    __slot_copy(SLOT_KBD, 0x1000, 0xFF, t + 259, 3);
    __slot_copy(SLOT_KBD, 0x7FF, 0xFF, t + 262, 1);
    __slot_copy(SLOT_KBD, 0xBFF, 0xFF, t + 263, 1);
    __slot_copy(SLOT_KBD, 0xDFF, 0xFF, t + 264, 1);
    __slot_copy(SLOT_KBD, 0xEFF, 0xFF, t + 265, 1);
}

/* =========================================================================
 * Video: MODE 0..6 -> 160x192 4bpp. Pixel bits as MAME electron_ula:
 * pen = bitswap(byte, 7,5,3,1) & {8 (2 col), 0xA (4 col), 0xF (16 col)}, then <<1.
 * ========================================================================= */
static void build_lut(uint8_t mode) {
    uint8_t *lut = PX_LUT;
    uint16_t b;
    for (b = 0u; b < 256u; b++) {
        uint8_t v;
        if (mode == 2u) {
            /* 2 px/byte -> packed 4bpp pens */
            v = (uint8_t)((b & 0x80u) | ((b & 0x20u) << 1) | ((b & 0x08u) << 2) | ((b & 0x02u) << 3) |
                          ((b & 0x40u) >> 3) | ((b & 0x10u) >> 2) | ((b & 0x04u) >> 1) | (b & 0x01u));
        } else if (mode == 1u || mode == 5u) {
            /* 4 px/byte, 2bpp index i -> pen 0,2,8,10 */
            uint8_t q0 = (uint8_t)(((b >> 6) & 2u) | ((b >> 3) & 1u));
            uint8_t q1 = (uint8_t)(((b >> 5) & 2u) | ((b >> 2) & 1u));
            uint8_t q2 = (uint8_t)(((b >> 4) & 2u) | ((b >> 1) & 1u));
            uint8_t q3 = (uint8_t)(((b >> 3) & 2u) | (b & 1u));
            if (mode == 5u) v = (uint8_t)((q0 << 6) | (q1 << 4) | (q2 << 2) | q3);
            else            v = (uint8_t)(((q0 ? q0 : q1) << 6) | ((q2 ? q2 : q3) << 2)); /* 320->160 */
        } else if (mode == 0u || mode == 3u) {
            /* 8 px/byte at 640 -> 2 px (any set = foreground) */
            v = (uint8_t)(((b & 0xF0u) ? 0x40u : 0u) | ((b & 0x0Fu) ? 0x04u : 0u));
        } else {
            /* MODE 4/6: 8 px/byte at 320 -> 4 px */
            v = (uint8_t)(((b & 0xC0u) ? 0x40u : 0u) | ((b & 0x30u) ? 0x10u : 0u) |
                          ((b & 0x0Cu) ? 0x04u : 0u) | ((b & 0x03u) ? 0x01u : 0u));
        }
        lut[b] = v;
    }
    lut_mode = mode;
}

/* Copy n cells (stride 8 in screen RAM) to d */
static void copy_cells(uint8_t *d, uint8_t *p, uint16_t n) {
    uint8_t *e = d + (n & 0xFFFCu);
    while (d < e) {
        d[0] = p[0]; d[1] = p[8]; d[2] = p[16]; d[3] = p[24];
        d += 4; p += 32;
    }
    e = e + (n & 3u);
    while (d < e) { *d = *p; d++; p += 8; }
}

/* Gather FB line y (0..191) of the current mode into d (r_cells bytes) */
static void gather_line(uint8_t *d, uint16_t y) {
    uint16_t row, sub;
    if (r_full) {
        /* whole screen in 192 lines: keep character lines 0,1,3,4,5,6 of each row
         * (MODE 3/6: 25 rows of those 6 lines + 1 blank) */
        if (r_pitch10) { row = y / 7u; sub = (uint16_t)(y - row * 7u); if (sub == 6u) sub = 8u; }
        else           { row = y / 6u; sub = (uint16_t)(y - row * 6u); }
        if (sub >= 2u && sub < 8u) sub++;
    } else if (r_pitch10) {
        row = y / 10u; sub = (uint16_t)(y - row * 10u);   /* lines 8,9 blank */
    } else {
        row = (uint16_t)(y >> 3); sub = (uint16_t)(y & 7u);
    }
    if (sub >= 8u || row >= r_rows) { memset(d, 0, r_cells); return; }
    uint16_t ra = (uint16_t)(r_scr + row * r_stride);
    while (ra >= 0x8000u) ra = (uint16_t)(ra - r_span);
    /* The ULA wraps every byte address >= $8000 back by the mode size */
    uint16_t n1 = (uint16_t)((0x8000u - ra) >> 3);
    if (n1 > r_cells) n1 = r_cells;
    copy_cells(d, &elk_vram[(uint16_t)(ra - 0x3000u + sub)], n1);
    if (n1 < r_cells)
        copy_cells(d + n1, &elk_vram[(uint16_t)(r_base - 0x3000u + sub)], (uint16_t)(r_cells - n1));
}

static void elk_render_band(uint8_t s0, uint8_t s1) {
    if (host_io[16] & CFG_FORCE) {
        uint8_t i;
        for (i = 0u; i < 48u; i++) strip_hash[i] = 0x5A5A5A5Au;
        host_io[16] &= (uint8_t)~CFG_FORCE;
    }

    uint8_t mode = (uint8_t)((ula_misc >> 3) & 7u);
    if (mode > 6u) mode = 6u;
    if (mode != lut_mode) build_lut(mode);

    /* Mode RAM base, wrap size (MAME mode_size) and bytes per character row */
    if (mode <= 2u)      { r_base = 0x3000u; r_span = 0x5000u; r_stride = 640u; }
    else if (mode == 3u) { r_base = 0x4000u; r_span = 0x4000u; r_stride = 640u; }
    else if (mode == 6u) { r_base = 0x6000u; r_span = 0x2000u; r_stride = 320u; }
    else                 { r_base = 0x5800u; r_span = 0x2800u; r_stride = 320u; }
    r_cells = (uint16_t)(r_stride >> 3);
    r_pitch10 = (uint8_t)((mode == 3u || mode == 6u) ? 1u : 0u);
    r_rows = (uint8_t)(r_pitch10 ? 25u : 32u);
    r_full = (uint8_t)((host_io[16] & CFG_FULL_VIEW) ? 1u : 0u);

    r_scr = (uint16_t)((((uint16_t)ula_scr_hi & 0x3Fu) << 9) |
                       (((uint16_t)ula_scr_lo & 0xE0u) << 1));
    if (r_scr < 0x3000u) r_scr = r_base; /* $0000-$2FFF is not in elk_vram */

    /* BITMAP_SCALE record (dst_y per strip) */
    uint8_t i;
    for (i = 0u; i < 44u; i++) bm_cmd[i] = 0u;
    bm_cmd[0] = FB_OP_BITMAP_SCALE;
    bm_cmd[1] = SLOT_VM_DATA;
    uint16_t so = (uint16_t)((uint32_t)strip_buf);
    bm_cmd[4] = (uint8_t)(so & 0xFFu); bm_cmd[5] = (uint8_t)(so >> 8);
    bm_cmd[6] = (uint8_t)r_cells;
    uint16_t sw;
    if (mode == 2u) {
        bm_cmd[2] = BM_FMT_4BPP; sw = 160u;
        for (i = 0u; i < 16u; i++) bm_cmd[28u + i] = ula_pal[i];
    } else {
        bm_cmd[2] = BM_FMT_2BPP;
        sw = (uint16_t)((r_cells == 80u) ? 320u : 160u);
        if (mode == 1u || mode == 5u) {
            bm_cmd[28] = ula_pal[0]; bm_cmd[29] = ula_pal[2];
            bm_cmd[30] = ula_pal[8]; bm_cmd[31] = ula_pal[10];
        } else {
            bm_cmd[28] = ula_pal[0]; bm_cmd[29] = ula_pal[8];
        }
    }
    bm_cmd[8] = (uint8_t)(sw & 0xFFu); bm_cmd[9] = (uint8_t)(sw >> 8);
    bm_cmd[10] = 4u;
    bm_cmd[16] = 160u;
    bm_cmd[18] = 4u;

    /* Strip signature: CRC of the gathered bytes ^ CRC of pens + mode + view */
    ula_pal[16] = mode; ula_pal[17] = r_full; ula_pal[18] = 0u; ula_pal[19] = 0u;
    uint32_t psig = (uint32_t)__memop(MEMOP_CRC32, ula_pal, 20, 0);
    uint16_t nbytes = (uint16_t)(r_cells << 2);

    uint8_t s;
    for (s = s0; s < s1; s++) {
        uint16_t y0 = (uint16_t)s << 2;
        gather_line(strip_buf, y0);
        gather_line(strip_buf + r_cells, (uint16_t)(y0 + 1u));
        gather_line(strip_buf + (r_cells << 1), (uint16_t)(y0 + 2u));
        gather_line(strip_buf + r_cells * 3u, (uint16_t)(y0 + 3u));
        uint32_t h = (uint32_t)__memop(MEMOP_CRC32, strip_buf, nbytes, 0) ^ psig;
        if (h == strip_hash[s]) continue;

        __memop(MEMOP_LUT_REMAP, strip_buf, PX_LUT, nbytes);
        bm_cmd[14] = (uint8_t)y0;
        __fb_draw(bm_cmd, 44);

        strip_hash[s] = h;
        acc_dirty[s >> 3] |= (uint8_t)(1u << (s & 7u));
        acc_cnt++;
    }
}

static void elk_init(void) {
    uint16_t i;
    uint32_t *vp = (uint32_t *)elk_vram;
    uint32_t *ve = vp + 5120u;
    while (vp < ve) {
        vp[0] = 0u; vp[1] = 0u; vp[2] = 0u; vp[3] = 0u;
        vp[4] = 0u; vp[5] = 0u; vp[6] = 0u; vp[7] = 0u;
        vp += 8;
    }

    ula_isr = 0x82u; /* Bit7=1, Bit1=Power-On Reset */
    ula_ier = 0x04u; /* Enable Display End IRQ by default */
    ula_scr_lo = 0x00u;
    ula_scr_hi = 0x18u; /* $3000 start */
    ula_cass_data = 0u;
    ula_rom_bank = 10u; /* BASIC slot; the MOS selects its own */
    rom_class_cur = 0xFFu;
    rom_apply();
    kb_valid = 0u;
    lut_mode = 0xFFu;
    ula_snd_div = 141u;
    ula_misc = 0x10u;   /* Default MODE 2 (bits 5..3 = 2), sound off */
    ula_set_default_palette();

    for (i = 0u; i < 3u; i++) { exp_div[i] = 100u; exp_vol[i] = 0u; }
    apu_init_mask = 0u;
    apu_active_mask = 0u;
    ula_sync_sound();
    exp_sync_sound(0u);
    exp_sync_sound(1u);
    exp_sync_sound(2u);

    for (i = 0u; i < 48u; i++) strip_hash[i] = 0x5A5A5A5Au;
    for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;
    acc_cnt = 0u;
    for (i = 0u; i < 16u; i++) elk_status[i] = 0u;

    key_head = 0u; key_tail = 0u; last_key_seq = host_io[18];
    band_idx = 0u;
    next_band_cyc = mbox.total_cycles + ELK_BAND_CYC;
    mbox.ctl_flags = 0u;
    mbox.next_event_cyc = next_band_cyc;
}

static void elk_io_write(uint16_t addr, uint8_t val) {
    uint8_t reg = (uint8_t)(addr & 0xFFu);
    if (reg <= 0x0Fu) {
        switch (reg) {
            case 0x00u:
                ula_ier = val;
                ula_update_irq();
                break;
            case 0x02u:
                ula_scr_lo = val;
                break;
            case 0x03u:
                ula_scr_hi = val;
                break;
            case 0x04u:
                ula_cass_data = val;
                break;
            case 0x05u:
                /* MAME: with ROM 8..11 selected only ROMs 8..15 can be selected */
                if ((ula_rom_bank & 0x0Cu) != 0x08u || (val & 0x08u))
                    ula_rom_bank = (uint8_t)(val & 0x0Fu);
                rom_apply();
                if (val & 0x10u) ula_isr &= (uint8_t)~0x04u; /* Clear Display End IRQ */
                if (val & 0x20u) ula_isr &= (uint8_t)~0x08u; /* Clear 100 Hz RTC IRQ */
                if (val & 0x40u) ula_isr &= (uint8_t)~0x40u; /* Clear High Tone IRQ */
                ula_update_irq();
                break;
            case 0x06u:
                ula_snd_div = val;
                ula_sync_sound();
                break;
            case 0x07u:
                ula_misc = val;
                ula_sync_sound();
                break;
            default:
                /* $FE08-$FE0F: palette */
                ula_pal_raw[reg - 0x08u] = val;
                ula_rebuild_palette();
                break;
        }
    } else if (reg >= 0x10u && reg <= 0x15u) {
        /* Optional Electron Plus-Sound 3-voice expansion ($FE10-$FE15) */
        uint8_t ch = (uint8_t)((reg - 0x10u) >> 1);
        if ((reg & 1u) == 0u) exp_div[ch] = val;
        else                  exp_vol[ch] = (uint8_t)(val & 0x0Fu);
        exp_sync_sound(ch);
    }
}

static uint8_t elk_io_read(uint16_t addr) {
    uint8_t reg = (uint8_t)(addr & 0xFFu);
    if (reg == 0x00u) {
        uint8_t r = (uint8_t)(ula_isr | 0x80u);
        ula_isr &= (uint8_t)~0x02u; /* POR clears after first read */
        return r;
    }
    if (reg == 0x04u) return ula_cass_data;
    /* $FE01-$FE03 and $FE05-$FE0F are write-only (read $FF, as MAME) */

    /* $FE20-$FE2D: Acorn Electron 14x4 Keyboard Columns (for Open MOS OSBYTE $79!) */
    if (reg >= 0x20u && reg <= 0x2Du) return host_io[reg - 0x20u];
    /* $FE2E/$FE2F: P1 & P2 Plus-1 Gamepads (active-HIGH: R,L,U,D,F1,F2,Sel,Start) */
    if (reg == 0x2Eu) return host_io[14];
    if (reg == 0x2Fu) return host_io[15];

    /* $FEFC/$FEFD: Fast ASCII key queue (for interactive Open Electron BASIC) */
    if (reg == 0xFCu) return (key_head != key_tail) ? 1u : 0u;
    if (reg == 0xFDu) {
        if (key_head == key_tail) return 0u;
        uint8_t ch = key_ring[key_tail];
        key_tail = (uint8_t)((key_tail + 1u) & 15u);
        return ch;
    }
    return 0xFFu;
}

static void elk_tick(void) {
    uint32_t now = mbox.total_cycles;

    /* Latch any new PS/2 ASCII key press from host_io[17..18] */
    if (host_io[18] != last_key_seq) {
        last_key_seq = host_io[18];
        uint8_t ch = host_io[17];
        if (ch) {
            uint8_t nxt = (uint8_t)((key_head + 1u) & 15u);
            if (nxt != key_tail) {
                key_ring[key_head] = ch;
                key_head = nxt;
            }
        }
    }

    /* ROM 8..11 mapping follows cfg (BASIC / stub / keyboard slot) */
    if ((uint8_t)(host_io[16] & CFG_ROM_MASK) != rom_cfg_last) rom_apply();
    kb_update();

    if ((int32_t)(now - next_band_cyc) >= 0) {
        /* Raise the IRQ before rendering so a fuel restart cannot delay it */
        if (band_idx == 1u) {
            /* RTC IRQ, once per frame (50 Hz) */
            ula_isr |= 0x08u;
            ula_update_irq();
        } else if (band_idx == 3u) {
            /* Display end IRQ, once per frame */
            ula_isr |= 0x04u;
            ula_update_irq();
        }

        uint8_t s0 = (uint8_t)(band_idx * 12u);
        uint8_t s1 = (uint8_t)(s0 + 12u);
        elk_render_band(s0, s1);

        if (band_idx == 3u) {
            /* publish dirty strip mask */
            elk_status[0]++;
            elk_status[1] = (uint8_t)((ula_misc >> 3) & 7u);
            elk_status[2] = ula_misc;
            elk_status[3] = ula_rom_bank;
            elk_status[4] = apu_active_mask;
            elk_status[5] = acc_cnt;
            uint8_t i;
            for (i = 0u; i < 6u; i++) {
                elk_status[6u + i] = acc_dirty[i];
                acc_dirty[i] = 0u;
            }
            acc_cnt = 0u;
        }

        band_idx = (uint8_t)((band_idx + 1u) & 3u);
        next_band_cyc += ELK_BAND_CYC;
        if ((int32_t)(next_band_cyc - now) <= 0) next_band_cyc = now + ELK_BAND_CYC;
    }

    mbox.next_event_cyc = next_band_cyc;
}

int main(void) {
    uint32_t kind = mbox.op & 3u;
    if (kind == KIND_INIT) {
        elk_init();
        return 0;
    }
    if (kind == KIND_TICK) {
        elk_tick();
        return 0;
    }
    if (kind == KIND_WRITE) {
        elk_io_write((uint16_t)mbox.addr, (uint8_t)mbox.val);
    } else {
        mbox.val = (uint32_t)elk_io_read((uint16_t)mbox.addr);
    }
    mbox.next_event_cyc = next_band_cyc;
    return 0;
}
