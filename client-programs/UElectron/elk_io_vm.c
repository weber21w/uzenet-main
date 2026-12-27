/*
 * UElectron — Acorn Electron (1983) Custom ULA Hardware I/O, Video & Sound VM
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO Electron firmware hardcoding!):
 *   - COPROC_CPU_6502 @ 2.00 MHz (40,000 cycles/frame @ 50 Hz PAL)
 *   - 32 KiB Acorn Electron RAM:
 *       * $0000-$2FFF (12 KiB) in SLOT_RAM_LO
 *       * $3000-$7FFF (20 KiB) in SLOT_VM_DATA (elk_vram — all Electron modes 0..6!)
 *   - Authentic Acorn Electron ULA ($FE00-$FE0F) trapped by COPROC_IO_HOOK_VM ($FE00-$FEFF):
 *       * $FE00: Interrupt Status (R: Master, POR, 50Hz Display End, 100Hz RTC) / Enable (W)
 *       * $FE02-$FE03: Hardware Screen Start Address (authentic Electron hardware scroll!)
 *       * $FE04: Cassette Data Shift Register
 *       * $FE05: Interrupt Clear (b4=DispEnd, b5=RTC, b6=HighTone) & Sideways ROM Bank (b3..0)
 *       * $FE06: ULA Programmable Sound Counter (f = 1,000,000 / (16 * (N+1)) = 62,500 / (N+1) Hz)
 *       * $FE07: Mode Control (b5..3 = MODE 0..6, b2..1 = 01 Sound Gen ON, b7 = Caps Lock)
 *       * $FE08-$FE0F: Authentic 8-register Acorn Electron ULA Palette (exact inverted-bit RGB
 *                      mapping for 16-col MODE 2 w/ 1Hz flashing, 4-col MODE 1/5, 2-col MODE 0/3/4/6!)
 *       * $FE10-$FE15: Optional Acorn Electron Plus-Sound 3-voice expansion (bass, chord, LFSR noise)
 *       * $FE20-$FE2F / $FEFC-$FEFD: 14x4 Electron keyboard + P1/P2 Plus-1 joystick + fast ASCII queue
 *   - Video: 160x192 4bpp packed FB via dirty-hashed 160x4 FB_OP_SPRITE strips (48 strips/frame)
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

/* Generic GPU opcodes */
#define FB_OP_SPRITE    0x05

/* Generic APU opcodes */
#define APU_W_TRIGGER   0x01
#define APU_W_PITCH     0x03
#define APU_W_VOL_PAN   0x04
#define APU_W_PARAM     0x05
#define APU_SRC_PULSE   1
#define APU_SRC_LFSR    3
#define APU_GATE_ON     0x01
#define APU_P_DUTY      1
#define APU_P_LFSR_LO   4
#define APU_P_LFSR_W    6

/* IO_HOOK_VM mailbox kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Authentic Acorn Electron PAL timing: 2.00 MHz / 50 Hz = 40,000 cycles/frame
 * 4 render bands x 10,000 cycles = 12 strips/band (48 strips = 192 lines).
 * 100 Hz RTC IRQ fires on bands 1 & 3; 50 Hz Display End IRQ fires on band 3. */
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
 *   [16]    cfg_flags: b0=force_redraw, b1=net2p_active, b2=net2p_seat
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

/* 160x4 opaque strip scratch for COPROC_FB_OP_SPRITE (640 B) */
uint8_t strip_buf[640];

/* Dirty-strip hash cache (48 strips of 160x4 = 192 lines) */
static uint32_t strip_hash[48];
static uint8_t  acc_dirty[6];
static uint8_t  acc_cnt;

/* 4-byte-aligned GPU / APU command buffer */
static uint32_t cmd_words[8];
#define cmd_buf ((uint8_t *)cmd_words)

/* Authentic Acorn Electron ULA ($FE00-$FE0F) state */
static uint8_t  ula_isr;         /* $FE00 read: b0=Master, b1=POR, b2=DispEnd, b3=RTC, b4=Rx, b5=Tx, b6=HT */
static uint8_t  ula_ier;         /* $FE00 write: interrupt enable mask */
static uint8_t  ula_scr_lo;      /* $FE02: screen start low */
static uint8_t  ula_scr_hi;      /* $FE03: screen start high */
static uint8_t  ula_cass_data;   /* $FE04: cassette shift reg */
static uint8_t  ula_rom_bank;    /* $FE05 low nibble: active sideways ROM bank */
static uint8_t  ula_snd_div;     /* $FE06: ULA tone counter (f = 62,500 / (N+1) Hz) */
static uint8_t  ula_misc;        /* $FE07: b5..3=MODE(0..6), b2..1=sound/cass, b7=caps */
static uint8_t  ula_pal_raw[8];  /* $FE08-$FE0F raw inverted ULA palette registers */
static uint8_t  ula_pal[16];     /* decoded physical RGB 0..7 for logical colors 0..15 */

/* Optional Electron Sound Expansion ($FE10-$FE15) for rich 4-voice arcade sound */
static uint8_t  exp_div[3];      /* ch1 bass, ch2 chord, ch3 noise divider */
static uint8_t  exp_vol[3];      /* 0..15 volume */
static uint8_t  apu_init_mask;
static uint8_t  apu_active_mask;

/* Timing & frame scheduler */
static uint32_t next_band_cyc;
static uint8_t  band_idx;
static uint8_t  frame_cnt;
static uint8_t  flash_phase;     /* toggles every 25 frames (1 Hz Acorn Mode 2 flash!) */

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
 * Authentic Acorn Electron ULA Palette Decoder ($FE08-$FE0F -> ula_pal[0..15])
 * Exact Acorn Electron silicon inverted-bit RGB layout!
 * ========================================================================= */
static void ula_decode_pair(uint8_t rg_lo, uint8_t r_hi,
                            uint8_t c0, uint8_t c1, uint8_t c2, uint8_t c3) {
    /* Active-LOW inputs -> invert to active-HIGH RGB bits (R=bit0, G=bit1, B=bit2) */
    uint8_t a = (uint8_t)(rg_lo ^ 0xFFu);
    uint8_t b = (uint8_t)(r_hi ^ 0xFFu);
    ula_pal[c0] = (uint8_t)(((b & 0x01u) ? 1u : 0u) | ((a & 0x01u) ? 2u : 0u) | ((a & 0x04u) ? 4u : 0u));
    ula_pal[c1] = (uint8_t)(((b & 0x02u) ? 1u : 0u) | ((a & 0x02u) ? 2u : 0u) | ((a & 0x08u) ? 4u : 0u));
    ula_pal[c2] = (uint8_t)(((b & 0x10u) ? 1u : 0u) | ((a & 0x10u) ? 2u : 0u) | ((a & 0x40u) ? 4u : 0u));
    ula_pal[c3] = (uint8_t)(((b & 0x20u) ? 1u : 0u) | ((a & 0x20u) ? 2u : 0u) | ((a & 0x80u) ? 4u : 0u));
}

static void ula_rebuild_palette(void) {
    /* Pair 0 ($FE08/$FE09): logical colors 0, 2, 8, 10 */
    ula_decode_pair(ula_pal_raw[0], ula_pal_raw[1], 0u, 2u, 8u, 10u);
    /* Pair 1 ($FE0A/$FE0B): logical colors 4, 6, 12, 14 */
    ula_decode_pair(ula_pal_raw[2], ula_pal_raw[3], 4u, 6u, 12u, 14u);
    /* Pair 2 ($FE0C/$FE0D): logical colors 5, 7, 13, 15 */
    ula_decode_pair(ula_pal_raw[4], ula_pal_raw[5], 5u, 7u, 13u, 15u);
    /* Pair 3 ($FE0E/$FE0F): logical colors 1, 3, 9, 11 */
    ula_decode_pair(ula_pal_raw[6], ula_pal_raw[7], 1u, 3u, 9u, 11u);
}

static void ula_set_default_palette(void) {
    /* Standard Acorn MOS default: logical c -> RGB (c & 7):
     *   0=Black, 1=Red, 2=Green, 3=Yellow, 4=Blue, 5=Magenta, 6=Cyan, 7=White,
     *   8..15=Flashing counterparts (initialized to c & 7, inverted on flash_phase=1) */
    uint8_t c;
    for (c = 0u; c < 16u; c++) ula_pal[c] = (uint8_t)(c & 7u);
    /* Also keep raw registers consistent (inverted bits) */
    ula_pal_raw[0] = 0xDDu; /* c0=0, c2=G(2), c8=0, c10=G(2) -> G bits 1,5 active -> ~0x22=0xDD */
    ula_pal_raw[1] = 0xFFu;
    ula_pal_raw[2] = 0x11u; /* c4=B(4), c6=G+B(6), c12=B(4), c14=G+B(6) -> ~0xEE=0x11 */
    ula_pal_raw[3] = 0xFFu;
    ula_pal_raw[4] = 0x11u; /* c5=R+B, c7=R+G+B, c13=R+B, c15=R+G+B */
    ula_pal_raw[5] = 0xCCu;
    ula_pal_raw[6] = 0xDDu; /* c1=R, c3=R+G, c9=R, c11=R+G */
    ula_pal_raw[7] = 0xCCu;
    ula_rebuild_palette();
}

/* =========================================================================
 * Authentic Acorn Electron ULA Sound ($FE06/$FE07) + Expansion ($FE10-$FE15)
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
    /* Voice 0: Pure authentic Acorn Electron ULA sound ($FE06 divider, $FE07 bits 2..1 == 01) */
    uint8_t snd_on = ((ula_misc & 0x06u) == 0x02u);
    if (snd_on) {
        uint32_t hz = 62500u / ((uint32_t)ula_snd_div + 1u);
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
 * Acorn Electron Multi-Mode Video Renderer (MODE 0..6 -> 160x192 4bpp)
 * ========================================================================= */
static uint8_t map_m2_col(uint8_t logical) {
    uint8_t phys = ula_pal[logical & 15u] & 7u;
    if ((logical & 8u) && flash_phase) phys ^= 7u;
    return phys;
}

static void elk_render_band(uint8_t s0, uint8_t s1) {
    if (host_io[16] & 1u) {
        uint8_t i;
        for (i = 0u; i < 48u; i++) strip_hash[i] = 0x5A5A5A5Au;
        host_io[16] &= (uint8_t)~1u;
    }

    uint8_t mode = (uint8_t)((ula_misc >> 3) & 7u);
    if (mode > 6u) mode = 6u;

    /* Base VRAM offset & wrap span for authentic Electron hardware scroll ($FE02/$FE03) */
    uint16_t mode_base, mode_span, row_stride;
    if (mode <= 2u) {
        mode_base = 0x3000u; mode_span = 0x5000u; row_stride = 640u;
    } else if (mode == 3u) {
        mode_base = 0x4000u; mode_span = 0x4000u; row_stride = 640u;
    } else if (mode == 6u) {
        mode_base = 0x6000u; mode_span = 0x2000u; row_stride = 320u;
    } else {
        mode_base = 0x5800u; mode_span = 0x2800u; row_stride = 320u;
    }

    uint16_t scr_start = (uint16_t)((((uint16_t)ula_scr_hi & 0x3Fu) << 9) |
                                    (((uint16_t)ula_scr_lo & 0xE0u) << 1));
    if (scr_start < mode_base || scr_start >= 0x8000u) scr_start = mode_base;

    /* Palette fingerprint so palette/flash updates invalidate affected strips */
    uint32_t pal_sig = ((uint32_t)mode << 24) | ((uint32_t)flash_phase << 20) |
                       ((uint32_t)ula_pal_raw[0] << 8) | (uint32_t)ula_pal_raw[1];
    pal_sig ^= ((uint32_t)ula_pal_raw[2] << 16) ^ ((uint32_t)ula_pal_raw[4] << 4) ^ (uint32_t)ula_pal_raw[6];

    uint16_t strip_off = (uint16_t)((uint32_t)strip_buf);
    uint8_t s;
    for (s = s0; s < s1; s++) {
        uint8_t y0 = (uint8_t)(s << 2);
        uint8_t crow = (uint8_t)(y0 >> 3);  /* character row 0..23 */
        uint8_t sub0 = (uint8_t)(y0 & 7u);  /* 0 or 4 */

        /* Character row start address wrapped inside mode_base..$7FFF */
        uint16_t r_off = (uint16_t)((scr_start - mode_base) + (uint16_t)crow * row_stride);
        while (r_off >= mode_span) r_off = (uint16_t)(r_off - mode_span);
        uint16_t v_row = (uint16_t)((mode_base - 0x3000u) + r_off);

        /* Fast 32-bit FNV hash over this strip's 4 scanlines */
        uint32_t h = 2166136261u ^ pal_sig;
        uint16_t cells = (row_stride == 640u) ? 80u : 40u;
        uint16_t c;
        for (c = 0u; c < cells; c++) {
            uint16_t cell_off = (uint16_t)(v_row + (c << 3) + sub0);
            uint32_t w = *(uint32_t *)&elk_vram[cell_off];
            h = (h ^ w) * 16777619u;
        }
        if (h == strip_hash[s]) continue;

        /* Decode 4 scanlines into strip_buf[640] (160 px/row) */
        uint8_t sl;
        for (sl = 0u; sl < 4u; sl++) {
            uint16_t dst = (uint16_t)sl * 160u;
            uint8_t sr = (uint8_t)(sub0 + sl);
            if (mode == 2u) {
                /* MODE 2: 160x256 16-color (8 RGB + 8 flash) — 1:1 PIXEL-PERFECT! */
                for (c = 0u; c < 80u; c++) {
                    uint8_t b = elk_vram[v_row + (c << 3) + sr];
                    uint8_t p0 = (uint8_t)(((b & 0x80u) >> 4) | ((b & 0x20u) >> 3) |
                                           ((b & 0x08u) >> 2) | ((b & 0x02u) >> 1));
                    uint8_t p1 = (uint8_t)(((b & 0x40u) >> 3) | ((b & 0x10u) >> 2) |
                                           ((b & 0x04u) >> 1) | (b & 0x01u));
                    strip_buf[dst]      = map_m2_col(p0);
                    strip_buf[dst + 1u] = map_m2_col(p1);
                    dst += 2u;
                }
            } else if (mode == 5u) {
                /* MODE 5: 160x256 4-color — 1:1 PIXEL-PERFECT! */
                uint8_t p4[4];
                p4[0] = ula_pal[0]; p4[1] = ula_pal[2];
                p4[2] = ula_pal[8]; p4[3] = ula_pal[10];
                for (c = 0u; c < 40u; c++) {
                    uint8_t b = elk_vram[v_row + (c << 3) + sr];
                    strip_buf[dst]      = p4[((b >> 6) & 2u) | ((b >> 3) & 1u)];
                    strip_buf[dst + 1u] = p4[((b >> 5) & 2u) | ((b >> 2) & 1u)];
                    strip_buf[dst + 2u] = p4[((b >> 4) & 2u) | ((b >> 1) & 1u)];
                    strip_buf[dst + 3u] = p4[((b >> 3) & 2u) | (b & 1u)];
                    dst += 4u;
                }
            } else if (mode == 1u) {
                /* MODE 1: 320x256 4-color -> bold-preserving 2:1 to 160 px */
                uint8_t p4[4];
                p4[0] = ula_pal[0]; p4[1] = ula_pal[2];
                p4[2] = ula_pal[8]; p4[3] = ula_pal[10];
                for (c = 0u; c < 80u; c++) {
                    uint8_t b = elk_vram[v_row + (c << 3) + sr];
                    uint8_t a0 = (uint8_t)(((b >> 6) & 2u) | ((b >> 3) & 1u));
                    uint8_t a1 = (uint8_t)(((b >> 5) & 2u) | ((b >> 2) & 1u));
                    uint8_t a2 = (uint8_t)(((b >> 4) & 2u) | ((b >> 1) & 1u));
                    uint8_t a3 = (uint8_t)(((b >> 3) & 2u) | (b & 1u));
                    strip_buf[dst]      = p4[a0 ? a0 : a1];
                    strip_buf[dst + 1u] = p4[a2 ? a2 : a3];
                    dst += 2u;
                }
            } else if (mode == 4u || mode == 6u) {
                /* MODE 4/6: 320x256/200 2-color -> 4 px/byte at 160 px */
                uint8_t bg = ula_pal[0], fg = ula_pal[8];
                for (c = 0u; c < 40u; c++) {
                    uint8_t b = elk_vram[v_row + (c << 3) + sr];
                    strip_buf[dst]      = (b & 0xC0u) ? fg : bg;
                    strip_buf[dst + 1u] = (b & 0x30u) ? fg : bg;
                    strip_buf[dst + 2u] = (b & 0x0Cu) ? fg : bg;
                    strip_buf[dst + 3u] = (b & 0x03u) ? fg : bg;
                    dst += 4u;
                }
            } else {
                /* MODE 0/3: 640x256/200 2-color -> 2 px/byte at 160 px */
                uint8_t bg = ula_pal[0], fg = ula_pal[8];
                for (c = 0u; c < 80u; c++) {
                    uint8_t b = elk_vram[v_row + (c << 3) + sr];
                    strip_buf[dst]      = (b & 0xF0u) ? fg : bg;
                    strip_buf[dst + 1u] = (b & 0x0Fu) ? fg : bg;
                    dst += 2u;
                }
            }
        }

        /* Blit 160x4 opaque strip to GPU framebuffer via FB_OP_SPRITE */
        cmd_buf[0]  = FB_OP_SPRITE;
        cmd_buf[1]  = SLOT_VM_DATA;
        cmd_buf[2]  = 0u;
        cmd_buf[3]  = 0u;
        cmd_buf[4]  = 0u; cmd_buf[5]  = 0u;
        cmd_buf[6]  = y0; cmd_buf[7]  = 0u;
        cmd_buf[8]  = 160u; cmd_buf[9]  = 0u;
        cmd_buf[10] = 4u;   cmd_buf[11] = 0u;
        cmd_buf[12] = (uint8_t)(strip_off & 0xFFu);
        cmd_buf[13] = (uint8_t)((strip_off >> 8) & 0xFFu);
        cmd_buf[14] = 160u; cmd_buf[15] = 0u;
        __fb_draw(cmd_buf, 16);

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
    ula_rom_bank = 10u; /* Acorn BASIC ROM bank */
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
    frame_cnt = 0u;
    flash_phase = 0u;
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
                ula_rom_bank = (uint8_t)(val & 0x0Fu);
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
                /* $FE08-$FE0F: Authentic Acorn Electron ULA 8-byte Palette */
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
    if (reg == 0x05u) return ula_rom_bank;
    if (reg == 0x06u) return ula_snd_div;
    if (reg == 0x07u) return ula_misc;
    if (reg >= 0x08u && reg <= 0x0Fu) return ula_pal_raw[reg - 0x08u];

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

    if ((int32_t)(now - next_band_cyc) >= 0) {
        uint8_t s0 = (uint8_t)(band_idx * 12u);
        uint8_t s1 = (uint8_t)(s0 + 12u);
        elk_render_band(s0, s1);

        if (band_idx == 1u) {
            /* 100 Hz RTC IRQ */
            ula_isr |= 0x08u;
            ula_update_irq();
        } else if (band_idx == 3u) {
            /* 50 Hz Display End IRQ + 100 Hz RTC IRQ + publish dirty strip mask */
            ula_isr |= 0x0Cu;
            ula_update_irq();

            frame_cnt++;
            if (frame_cnt >= 25u) {
                frame_cnt = 0u;
                flash_phase ^= 1u;
            }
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
