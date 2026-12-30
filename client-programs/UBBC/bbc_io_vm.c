/*
 * UBBC — Acorn BBC Microcomputer Model B (1981) Hardware I/O & Video VM
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO BBC firmware hardcoding!):
 *   - COPROC_CPU_6502 @ 2.00 MHz (40,000 cycles/frame @ 50 Hz PAL)
 *   - 32 KiB Model B RAM ($0000-$7FFF) in SLOT_VM_DATA (zero-overhead native 6502 access)
 *   - 16 KiB Sideways ROM ($8000-$BFFF) + 16 KiB MOS 1.20 ($C000-$FFFF) in Coprocessor Flash
 *   - SHEILA ($FE00-$FEFF) trapped by COPROC_IO_HOOK_VM:
 *       * $FE00-$FE01: MC6845 CRTC (R0..R17, hardware scroll R12/R13, cursor R14/R15)
 *       * $FE20-$FE21: Video ULA (Mode 0/1/2/4/5/7 control + 16-entry color/flash LUT)
 *       * $FE30:       ROMSEL sideways bank register
 *       * $FE40-$FE4F: System VIA 6522 (50 Hz VSync CA1 IRQ, 100 Hz Timer 1 IRQ,
 *                      IC32 Slow Data Bus -> SN76489 PSG & 8x10 BBC keyboard matrix)
 *       * $FE60-$FE6F: User VIA 6522 (2P UzeNet Joypad / Link port + timers)
 *       * $FEC0-$FEC3: uPD7002 4-channel 12-bit Analogue Joystick ADC
 *   - SN76489 4-ch PSG @ 4.00 MHz -> 3x APU_SRC_PULSE + 1x APU_SRC_LFSR generic APU voices
 *   - BBC Multi-Mode Video Renderer (MODE 2 160x256 8-color 1:1 native, MODE 5 160x256 4-color,
 *     MODE 1/4/0, MODE 7 SAA5050 Teletext 40x25) -> 160x192 4bpp dirty-hashed 160x4 strips!
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slot assignments (must match main.c & bench_ubbc.c!) */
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
#define APU_P_LFSR_LO   7   /* COPROC_APU_P_LFSR_TAP_LO (4 is VOL) */
#define APU_P_LFSR_W    6

/* IO_HOOK_VM mailbox kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Authentic BBC Micro Model B PAL timing: 2.00 MHz / 50 Hz = 40,000 cycles/frame */
#define BBC_FRAME_CYC   40000u
#define BBC_BAND_CYC    10000u  /* 4 bands x 12 strips/frame; 100 Hz T1 on b1,b3; 50 Hz VSync on b3 */

/* MUST be first global (offset 4 in SLOT_VM_DATA): 20 KiB BBC High/Video RAM ($3000-$7FFF)
 * (Low 12 KiB RAM $0000-$2FFF lives in SLOT_RAM_LO; ALL video modes 0..7 live in $3000-$7FFF!) */
uint8_t bbc_vram[20480];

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
 *   [0..9]  10 BBC keyboard columns (bit r = 1 if row r, col c is pressed! r=0..7)
 *   [10]    P1 gamepad active-high: b0=R b1=L b2=U b3=D b4=Fire1 b5=Fire2 b6=Sel b7=Start
 *   [11]    P2 gamepad active-high: b0=R b1=L b2=U b3=D b4=Fire1 b5=Fire2 b6=Sel b7=Start
 *   [12]    cfg_flags: b0=force_redraw, b1=net2p_active, b2=net2p_seat
 *   [13]    kbd_ascii_char (latest PS/2 ASCII key for MOS fast-key queue; 0=none)
 *   [14]    kbd_ascii_seq  (incremented by AVR on each new ASCII key press)
 *   [15..23] reserved */
uint8_t host_io[24];

/* Host-readable status (16 bytes, returned in CPU_STEP out_bytes):
 *   [0]     frame_seq
 *   [1]     cur_mode (0,1,2,4,5,7)
 *   [2]     ula_ctrl
 *   [3]     romsel
 *   [4]     apu_active_mask (bits 0..3)
 *   [5]     dirty_strip_count
 *   [6..11] 48-bit dirty strip mask (strips 0..47 -> 192 rows / 4 rows/strip)
 *   [12..15] reserved */
uint8_t bbc_status[16];

/* Compact 4x7 Teletext / MOS font for ASCII 32..127 (96 * 7 = 672 B, uploaded by AVR on init!) */
uint8_t bbc_font[672];

/* 160x4 opaque strip buffer for COPROC_FB_OP_SPRITE (640 B, stays in SLOT_VM_DATA!) */
uint8_t strip_buf[640];

/* Per-strip dirty hash (48 strips x 4 rows = 192 rows) + latched 4-band accumulator */
static uint16_t strip_hash[48];
static uint8_t  acc_dirty[6];
static uint8_t  acc_cnt;
static uint8_t  cmd_buf[20];

/* MC6845 CRTC state ($FE00-$FE01) */
static uint8_t  crtc_idx;
static uint8_t  crtc_reg[18];

/* Video ULA state ($FE20-$FE21) */
static uint8_t  ula_ctrl;
static uint8_t  ula_pal[16]; /* raw value written ^ 7 in low 3 bits; bit 3 = flash flag (1=flash) */
static uint8_t  romsel;

/* System VIA 6522 ($FE40-$FE4F) + IC32 Slow Data Bus */
static uint8_t  sys_ora, sys_orb, sys_ddra, sys_ddrb;
static uint8_t  sys_acr, sys_pcr, sys_ifr, sys_ier;
static uint16_t sys_t1l;
static uint8_t  ic32_latch; /* bit0=sound_we(0=active), bit3=kb_auto_scan */
static uint8_t  kb_row_sel, kb_col_sel;

/* User VIA 6522 ($FE60-$FE6F) */
static uint8_t  usr_ora, usr_orb, usr_ddra, usr_ddrb;
static uint8_t  usr_acr, usr_pcr, usr_ifr, usr_ier;

/* uPD7002 ADC ($FEC0-$FEC3) */
static uint8_t  adc_status;
static uint8_t  adc_hi, adc_lo;

/* Fast ASCII key ring (fed by host_io[13..14], readable at $FEFC/$FEFD by clean-room MOS) */
static uint8_t  last_ascii_seq;
static uint8_t  key_q[16];
static uint8_t  key_head, key_tail;

/* SN76489 PSG state (4.00 MHz clock -> 3x PULSE + 1x LFSR) */
static uint8_t  sn_latch;
static uint16_t sn_tone[3];
static uint8_t  sn_noise;
static uint8_t  sn_vol[4];
static uint8_t  apu_init_mask;

/* Frame & timer scheduling */
static uint32_t next_tick_cyc;
static uint8_t  tick_phase; /* alternates 0 (100Hz T1 only) / 1 (100Hz T1 + 50Hz VSync & render!) */
static uint8_t  frame_seq;
static uint8_t  flash_phase;

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static uint8_t sn_vol_to_u8(uint8_t att) {
    uint8_t a = att & 0x0Fu;
    if (a >= 15u) return 0u;
    /* Logarithmic 2 dB/step SN76489 attenuation scaled for 4-ch mix */
    if (a == 0u)  return 160u;
    if (a == 1u)  return 132u;
    if (a == 2u)  return 108u;
    if (a == 3u)  return 88u;
    if (a == 4u)  return 72u;
    if (a == 5u)  return 58u;
    if (a == 6u)  return 47u;
    if (a == 7u)  return 38u;
    if (a == 8u)  return 30u;
    if (a == 9u)  return 24u;
    if (a == 10u) return 19u;
    if (a == 11u) return 15u;
    if (a == 12u) return 11u;
    if (a == 13u) return 8u;
    return 5u;
}

static void sn_sync_voice(uint8_t ch) {
    uint8_t v8 = sn_vol_to_u8(sn_vol[ch]);
    uint32_t pinc = 0u;
    uint8_t src = APU_SRC_PULSE;
    uint8_t shape = 128u; /* 50% square wave */

    if (ch < 3u) {
        uint16_t per = sn_tone[ch] & 0x03FFu;
        if (per == 0u) per = 1024u;
        uint32_t hz = 125000u / (uint32_t)per;
        if (hz < 30u) hz = 30u;
        if (hz > 7600u) hz = 7600u;
        pinc = hz * 272974u;
    } else {
        uint8_t rate = sn_noise & 0x03u;
        uint32_t hz;
        if (rate == 0u)      hz = 7812u;
        else if (rate == 1u) hz = 3906u;
        else if (rate == 2u) hz = 1953u;
        else {
            uint16_t p2 = sn_tone[2] & 0x03FFu;
            if (p2 == 0u) p2 = 1024u;
            hz = 125000u / (uint32_t)p2;
        }
        if (hz < 60u) hz = 60u;
        if (hz > 7800u) hz = 7800u;
        pinc = hz * 272974u;
        if (sn_noise & 0x04u) {
            src = APU_SRC_LFSR;
        } else {
            /* Periodic noise -> narrow buzz pulse */
            src = APU_SRC_PULSE;
            shape = 24u;
        }
    }

    if (v8 == 0u) {
        if (apu_init_mask & (uint8_t)(1u << ch)) {
            cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch;
            cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            __apu_write(cmd_buf, 4);
        }
        return;
    }

    uint8_t need_trig = (uint8_t)((apu_init_mask & (uint8_t)(1u << ch)) == 0u);
    if (ch == 3u) {
        /* Re-trigger noise voice when switching periodic vs white */
        uint8_t want_w = (sn_noise & 0x04u) ? 0x10u : 0u;
        if ((apu_init_mask & 0x10u) != want_w) {
            apu_init_mask = (uint8_t)((apu_init_mask & 0xEFu) | want_w);
            need_trig = 1u;
        }
    }

    if (need_trig) {
        apu_init_mask |= (uint8_t)(1u << ch);
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = ch;
        cmd_buf[2] = src; cmd_buf[3] = shape;
        cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
        if (ch == 3u && src == APU_SRC_LFSR) {
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u;
            cmd_buf[2] = APU_P_LFSR_W; cmd_buf[3] = 15u;
            __apu_write(cmd_buf, 4);
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u;
            cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x03u; /* 15-bit bit0^bit1, maximal length */
            __apu_write(cmd_buf, 4);
        }
    } else {
        cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = ch;
        cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        wr32(&cmd_buf[4], pinc);
        __apu_write(cmd_buf, 8);
    }

    cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch;
    cmd_buf[2] = v8; cmd_buf[3] = 0u;
    __apu_write(cmd_buf, 4);
}

static void sn_write(uint8_t b) {
    if (b & 0x80u) {
        sn_latch = b;
        uint8_t ch = (b >> 5) & 0x03u;
        if (b & 0x10u) {
            sn_vol[ch] = b & 0x0Fu;
            sn_sync_voice(ch);
        } else if (ch < 3u) {
            sn_tone[ch] = (uint16_t)((sn_tone[ch] & 0x03F0u) | (uint16_t)(b & 0x0Fu));
            sn_sync_voice(ch);
        } else {
            sn_noise = b & 0x07u;
            sn_sync_voice(3u);
        }
    } else {
        uint8_t ch = (sn_latch >> 5) & 0x03u;
        if (sn_latch & 0x10u) {
            sn_vol[ch] = b & 0x0Fu;
            sn_sync_voice(ch);
        } else if (ch < 3u) {
            sn_tone[ch] = (uint16_t)((sn_tone[ch] & 0x000Fu) | ((uint16_t)(b & 0x3Fu) << 4));
            sn_sync_voice(ch);
        } else {
            sn_noise = b & 0x07u;
            sn_sync_voice(3u);
        }
    }
}

static void update_irq_line(void) {
    uint8_t s_pend = (uint8_t)(sys_ifr & sys_ier & 0x7Fu);
    if (s_pend) sys_ifr |= 0x80u; else sys_ifr &= 0x7Fu;
    uint8_t u_pend = (uint8_t)(usr_ifr & usr_ier & 0x7Fu);
    if (u_pend) usr_ifr |= 0x80u; else usr_ifr &= 0x7Fu;
    if (s_pend || u_pend) mbox.ctl_flags |= 1u;
    else                  mbox.ctl_flags &= ~1u;
}

static uint8_t  pal_lut[16]; /* Precomputed physical color per frame/band */

static void build_pal_lut(void) {
    uint8_t i;
    for (i = 0u; i < 16u; i++) {
        uint8_t p = ula_pal[i];
        uint8_t c = p & 0x07u;
        if ((p & 0x08u) && flash_phase) c ^= 0x07u;
        pal_lut[i] = c;
    }
}

static uint16_t calc_pal_sig(uint8_t mode) {
    uint16_t h = (uint16_t)(((uint16_t)mode << 8) ^ ula_ctrl ^ (flash_phase ? 0x55AAu : 0u) ^
                            ((uint16_t)crtc_reg[6] << 4) ^ crtc_reg[12] ^ crtc_reg[13]);
    uint8_t i;
    for (i = 0u; i < 16u; i++) h = (uint16_t)(((h << 3) - h) ^ pal_lut[i]);
    return h;
}

static uint8_t detect_bbc_mode(void) {
    if (ula_ctrl & 0x02u) return 7u;
    uint8_t ch = (ula_ctrl >> 2) & 0x03u;
    if (ula_ctrl & 0x10u) {
        if (ch == 3u) return 0u;
        if (ch == 2u) return 1u;
        return 2u;
    } else {
        if (ch >= 2u) return 4u;
        return 5u;
    }
}

/* =========================================================================
 * BBC Micro Video Renderer (MODE 0/1/2/4/5 & MODE 7 Teletext -> 160x192 4bpp)
 * ========================================================================= */
static void render_mode7_row(uint8_t y, uint8_t *dst) {
    uint8_t trow = (uint8_t)(y >> 3); /* 0..23 (24 rows x 8px = 192px) */
    uint8_t fy   = (uint8_t)(y & 7u);
    uint16_t ma  = (uint16_t)((((uint16_t)(crtc_reg[12] & 0x3Fu) << 8) | crtc_reg[13]) ^ 0x2000u);
    uint16_t base = (uint16_t)(0x7C00u + (((ma + (uint16_t)trow * 40u)) & 0x03FFu));

    uint8_t fg = 7u; /* White */
    uint8_t bg = 0u; /* Black */
    uint8_t gfx = 0u;
    uint8_t fls = 0u;
    uint8_t c;
    for (c = 0u; c < 40u; c++) {
        uint16_t addr = (uint16_t)(0x7C00u + ((base - 0x7C00u + c) & 0x03FFu));
        uint8_t ch = bbc_vram[addr - 0x3000u] & 0x7Fu;
        uint8_t x0 = (uint8_t)(c << 2);

        if (ch < 0x20u) {
            /* SAA5050 Teletext control code (occupies 1 space cell) */
            if (ch >= 0x01u && ch <= 0x07u) { fg = ch; gfx = 0u; }
            else if (ch >= 0x11u && ch <= 0x17u) { fg = (uint8_t)(ch & 7u); gfx = 1u; }
            else if (ch == 0x08u) { fls = 1u; }
            else if (ch == 0x09u) { fls = 0u; }
            else if (ch == 0x1Cu) { bg = 0u; }
            else if (ch == 0x1Du) { bg = fg; }
            dst[x0] = bg; dst[x0 + 1u] = bg; dst[x0 + 2u] = bg; dst[x0 + 3u] = bg;
            continue;
        }

        uint8_t eff_fg = (fls && flash_phase) ? bg : fg;
        if (gfx && (ch & 0x20u)) {
            /* 2x3 Teletext mosaic sixel graphics */
            uint8_t lb = 0u, rb = 0u;
            if (fy < 3u) {
                lb = (ch & 0x01u) ? 1u : 0u;
                rb = (ch & 0x02u) ? 1u : 0u;
            } else if (fy < 6u) {
                lb = (ch & 0x04u) ? 1u : 0u;
                rb = (ch & 0x08u) ? 1u : 0u;
            } else {
                lb = (ch & 0x10u) ? 1u : 0u;
                rb = (ch & 0x40u) ? 1u : 0u;
            }
            dst[x0]      = lb ? eff_fg : bg;
            dst[x0 + 1u] = lb ? eff_fg : bg;
            dst[x0 + 2u] = rb ? eff_fg : bg;
            dst[x0 + 3u] = rb ? eff_fg : bg;
        } else if (fy < 7u) {
            uint8_t bits = bbc_font[(uint16_t)(ch - 32u) * 7u + fy];
            /* Compact 4px crisp glyph: bits 7..4 (or 4..1 from 5-bit font) */
            dst[x0]      = (bits & 0x10u) ? eff_fg : bg;
            dst[x0 + 1u] = (bits & 0x08u) ? eff_fg : bg;
            dst[x0 + 2u] = (bits & 0x04u) ? eff_fg : bg;
            dst[x0 + 3u] = (bits & 0x02u) ? eff_fg : bg;
        } else {
            /* Row 7: blank inter-line gap or blinking cursor */
            uint16_t cur = (uint16_t)((((uint16_t)(crtc_reg[14] & 0x3Fu) << 8) | crtc_reg[15]) ^ 0x2000u);
            uint16_t cur_addr = (uint16_t)(0x7C00u + (cur & 0x03FFu));
            uint8_t col = (addr == cur_addr && !flash_phase) ? 7u : bg;
            dst[x0] = col; dst[x0 + 1u] = col; dst[x0 + 2u] = col; dst[x0 + 3u] = col;
        }
    }
}

static void render_bitmap_row(uint8_t mode, uint8_t y, uint8_t *dst) {
    /* If CRTC R6 <= 24 (192 lines, e.g. 1:1 games), exact 1:1 y; else scale 256 -> 192 */
    uint16_t bbc_y = (crtc_reg[6] > 24u) ? (uint16_t)(((uint32_t)y * 256u) / 192u) : (uint16_t)y;
    uint8_t  crow  = (uint8_t)(bbc_y >> 3);
    uint8_t  sline = (uint8_t)(bbc_y & 7u);

    uint16_t screen_base = (mode <= 2u) ? 0x3000u : 0x5800u;
    uint16_t row_bytes   = (mode <= 2u) ? 640u    : 320u;
    uint16_t ma          = (uint16_t)(((uint16_t)(crtc_reg[12] & 0x3Fu) << 8) | crtc_reg[13]);
    uint32_t addr        = ((uint32_t)(ma << 3) & 0x7FF8u) + (uint32_t)crow * row_bytes + sline;
    if (addr < screen_base) addr = screen_base + (addr & 0x0FFFu);
    while (addr >= 0x8000u) addr -= (0x8000u - screen_base);

    if (mode == 2u) {
        /* MODE 2: 160x256, 4bpp (80 char cols x 8B, 2 pixels/byte -> exact 160px 1:1!) */
        uint8_t c;
        for (c = 0u; c < 80u; c++) {
            uint8_t b = bbc_vram[addr - 0x3000u];
            addr += 8u;
            if (addr >= 0x8000u) addr -= 0x5000u;
            uint8_t p0 = (uint8_t)(((b & 0x80u) >> 4) | ((b & 0x20u) >> 3) |
                                   ((b & 0x08u) >> 2) | ((b & 0x02u) >> 1));
            uint8_t p1 = (uint8_t)(((b & 0x40u) >> 3) | ((b & 0x10u) >> 2) |
                                   ((b & 0x04u) >> 1) |  (b & 0x01u));
            dst[(uint8_t)(c << 1)]      = pal_lut[p0];
            dst[(uint8_t)(c << 1) + 1u] = pal_lut[p1];
        }
    } else if (mode == 5u) {
        /* MODE 5: 160x256, 2bpp (40 char cols x 8B, 4 pixels/byte -> exact 160px 1:1!) */
        uint8_t c;
        for (c = 0u; c < 40u; c++) {
            uint8_t b = bbc_vram[addr - 0x3000u];
            addr += 8u;
            if (addr >= 0x8000u) addr -= 0x2800u;
            uint8_t x = (uint8_t)(c << 2);
            dst[x]      = pal_lut[((b & 0x80u) >> 4) | ((b & 0x08u) >> 2)];
            dst[x + 1u] = pal_lut[((b & 0x40u) >> 3) | ((b & 0x04u) >> 1)];
            dst[x + 2u] = pal_lut[((b & 0x20u) >> 2) |  (b & 0x02u)];
            dst[x + 3u] = pal_lut[((b & 0x10u) >> 1) | ((b & 0x01u) << 1)];
        }
    } else if (mode == 1u) {
        /* MODE 1: 320x256, 2bpp (80 char cols -> 2:1 downsample to 160px) */
        uint8_t c;
        for (c = 0u; c < 80u; c++) {
            uint8_t b = bbc_vram[addr - 0x3000u];
            addr += 8u;
            if (addr >= 0x8000u) addr -= 0x5000u;
            uint8_t q0 = (uint8_t)(((b & 0x80u) >> 4) | ((b & 0x08u) >> 2));
            uint8_t q1 = (uint8_t)(((b & 0x40u) >> 3) | ((b & 0x04u) >> 1));
            uint8_t q2 = (uint8_t)(((b & 0x20u) >> 2) |  (b & 0x02u));
            uint8_t q3 = (uint8_t)(((b & 0x10u) >> 1) | ((b & 0x01u) << 1));
            dst[(uint8_t)(c << 1)]      = pal_lut[q0 ? q0 : q1];
            dst[(uint8_t)(c << 1) + 1u] = pal_lut[q2 ? q2 : q3];
        }
    } else if (mode == 4u) {
        /* MODE 4: 320x256, 1bpp (40 char cols -> 2:1 downsample to 160px) */
        uint8_t c0 = pal_lut[0u];
        uint8_t c1 = pal_lut[8u];
        uint8_t c;
        for (c = 0u; c < 40u; c++) {
            uint8_t b = bbc_vram[addr - 0x3000u];
            addr += 8u;
            if (addr >= 0x8000u) addr -= 0x2800u;
            uint8_t x = (uint8_t)(c << 2);
            dst[x]      = (b & 0xC0u) ? c1 : c0;
            dst[x + 1u] = (b & 0x30u) ? c1 : c0;
            dst[x + 2u] = (b & 0x0Cu) ? c1 : c0;
            dst[x + 3u] = (b & 0x03u) ? c1 : c0;
        }
    } else {
        /* MODE 0: 640x256, 1bpp (80 char cols -> 4:1 downsample to 160px) */
        uint8_t c0 = pal_lut[0u];
        uint8_t c1 = pal_lut[8u];
        uint8_t c;
        for (c = 0u; c < 80u; c++) {
            uint8_t b = bbc_vram[addr - 0x3000u];
            addr += 8u;
            if (addr >= 0x8000u) addr -= 0x5000u;
            dst[(uint8_t)(c << 1)]      = (b & 0xF0u) ? c1 : c0;
            dst[(uint8_t)(c << 1) + 1u] = (b & 0x0Fu) ? c1 : c0;
        }
    }
}

static uint16_t hash_raw_strip(uint8_t mode, uint8_t s, uint16_t psig) {
    uint16_t h = (uint16_t)(psig ^ ((uint16_t)s * 257u));
    if (mode == 7u) {
        uint8_t trow = (uint8_t)(s >> 1);
        uint16_t ma = (uint16_t)((((uint16_t)(crtc_reg[12] & 0x3Fu) << 8) | crtc_reg[13]) ^ 0x2000u);
        uint16_t base = (uint16_t)(0x4C00u + (((ma + (uint16_t)trow * 40u)) & 0x03FFu));
        h ^= (uint16_t)(((uint16_t)crtc_reg[14] << 8) | crtc_reg[15]);
        uint8_t c;
        for (c = 0u; c < 40u; c += 2u) {
            uint16_t off = (uint16_t)(0x4C00u + ((base - 0x4C00u + c) & 0x03FFu));
            uint16_t w = (uint16_t)bbc_vram[off] | ((uint16_t)bbc_vram[off + 1u] << 8);
            h = (uint16_t)(((h << 5) - h) ^ w);
        }
        return h;
    }
    uint8_t y0 = (uint8_t)(s << 2);
    uint16_t bbc_y = (crtc_reg[6] > 24u) ? (uint16_t)(((uint32_t)y0 * 256u) / 192u) : (uint16_t)y0;
    uint8_t crow = (uint8_t)(bbc_y >> 3);
    uint8_t sl   = (uint8_t)(bbc_y & 7u);
    uint16_t sbase = (mode <= 2u) ? 0x3000u : 0x5800u;
    uint16_t rbytes = (mode <= 2u) ? 640u : 320u;
    uint16_t ma = (uint16_t)(((uint16_t)(crtc_reg[12] & 0x3Fu) << 8) | crtc_reg[13]);
    uint32_t addr = ((uint32_t)(ma << 3) & 0x7FF8u) + (uint32_t)crow * rbytes + sl;
    if (addr < sbase) addr = sbase + (addr & 0x0FFFu);
    while (addr >= 0x8000u) addr -= (0x8000u - sbase);
    uint16_t voff = (uint16_t)(addr - 0x3000u);
    uint8_t step = (mode <= 2u) ? 8u : 8u;
    uint8_t cols = (mode <= 2u) ? 80u : 40u;
    uint8_t c;
    for (c = 0u; c < cols; c++) {
        uint16_t w = (uint16_t)bbc_vram[voff] ^ ((uint16_t)bbc_vram[voff + 1u] << 8) ^
                     ((uint16_t)bbc_vram[voff + 2u] << 4) ^ ((uint16_t)bbc_vram[voff + 3u] << 1);
        h = (uint16_t)(((h << 5) - h) ^ w);
        voff = (uint16_t)(voff + step);
        if (voff >= 20480u) voff = (uint16_t)(voff - (0x8000u - sbase));
    }
    return h;
}

static void render_bbc_band(uint8_t band) {
    uint8_t mode = detect_bbc_mode();
    if (band == 0u) {
        if (host_io[12] & 1u) {
            host_io[12] &= 0xFEu;
            uint8_t i;
            for (i = 0u; i < 48u; i++) strip_hash[i] ^= 0xFFFFu;
        }
        flash_phase = (uint8_t)((frame_seq >> 4) & 1u);
        uint8_t i;
        for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;
        acc_cnt = 0u;
    }

    build_pal_lut();
    uint16_t psig = calc_pal_sig(mode);
    uint16_t strip_off = (uint16_t)((uint32_t)(&strip_buf[0]));
    uint8_t s0 = (uint8_t)(band * 12u);
    uint8_t s1 = (uint8_t)(s0 + 12u);
    uint8_t s;
    for (s = s0; s < s1; s++) {
        uint16_t h = hash_raw_strip(mode, s, psig);
        if (h == strip_hash[s]) continue;
        acc_cnt++;
        acc_dirty[s >> 3] |= (uint8_t)(1u << (s & 7u));

        uint8_t y0 = (uint8_t)(s << 2);
        uint8_t dy;
        for (dy = 0u; dy < 4u; dy++) {
            uint8_t *dst = &strip_buf[(uint16_t)dy * 160u];
            if (mode == 7u) render_mode7_row((uint8_t)(y0 + dy), dst);
            else            render_bitmap_row(mode, (uint8_t)(y0 + dy), dst);
        }

        /* Blit 160x4 opaque strip to 4bpp FB via COPROC_FB_OP_SPRITE (marks fb_dirty_rows!) */
        cmd_buf[0]  = FB_OP_SPRITE;
        cmd_buf[1]  = SLOT_VM_DATA;
        cmd_buf[2]  = 0u;
        cmd_buf[3]  = 0u;
        cmd_buf[4]  = 0u;   cmd_buf[5]  = 0u;
        cmd_buf[6]  = y0;   cmd_buf[7]  = 0u;
        cmd_buf[8]  = 160u; cmd_buf[9]  = 0u;
        cmd_buf[10] = 4u;   cmd_buf[11] = 0u;
        cmd_buf[12] = (uint8_t)(strip_off & 0xFFu);
        cmd_buf[13] = (uint8_t)((strip_off >> 8) & 0xFFu);
        cmd_buf[14] = 160u; cmd_buf[15] = 0u;
        __fb_draw(cmd_buf, 16);
        strip_hash[s] = h; /* only once the strip is drawn: a fuel abort mid-strip redraws it */
    }

    if (band == 3u) {
        frame_seq++;
        bbc_status[0] = frame_seq;
        bbc_status[1] = mode;
        bbc_status[2] = ula_ctrl;
        bbc_status[3] = romsel;
        bbc_status[4] = (uint8_t)(((sn_vol[0] < 15u) ? 1u : 0u) |
                                  ((sn_vol[1] < 15u) ? 2u : 0u) |
                                  ((sn_vol[2] < 15u) ? 4u : 0u) |
                                  ((sn_vol[3] < 15u) ? 8u : 0u));
        bbc_status[5] = acc_cnt;
        uint8_t i;
        for (i = 0u; i < 6u; i++) bbc_status[6u + i] = acc_dirty[i];
    }
}

static void pump_host_keys(void) {
    uint8_t seq = host_io[14];
    if (seq != last_ascii_seq) {
        last_ascii_seq = seq;
        uint8_t ch = host_io[13];
        if (ch) {
            uint8_t nxt = (uint8_t)((key_head + 1u) & 15u);
            if (nxt != key_tail) {
                key_q[key_head] = ch;
                key_head = nxt;
            }
        }
    }
}

/* =========================================================================
 * SHEILA ($FE00-$FEFF) I/O Read / Write Handlers
 * ========================================================================= */
static uint8_t bbc_io_read(uint8_t reg, uint32_t now) {
    /* $FE00-$FE07: MC6845 CRTC */
    if (reg < 0x08u) {
        if ((reg & 1u) == 0u) return crtc_idx;
        if (crtc_idx < 18u)   return crtc_reg[crtc_idx];
        return 0u;
    }
    /* $FE40-$FE5F: System VIA 6522 */
    if (reg >= 0x40u && reg < 0x60u) {
        uint8_t r = reg & 0x0Fu;
        if (r == 0x00u) {
            /* Port B: bits 4..5 = Fire buttons (active-low: 0=pressed) */
            uint8_t p1 = host_io[10];
            uint8_t p2 = host_io[11];
            uint8_t inb = 0xFFu;
            if (p1 & 0x10u) inb &= (uint8_t)~0x10u; /* PB4 = Joystick 1 Fire */
            if (p2 & 0x10u) inb &= (uint8_t)~0x20u; /* PB5 = Joystick 2 Fire */
            return (uint8_t)((sys_orb & sys_ddrb) | (inb & (uint8_t)(~sys_ddrb)));
        }
        if (r == 0x01u || r == 0x0Fu) {
            if (r == 0x01u) { sys_ifr &= (uint8_t)~0x03u; update_irq_line(); }
            /* Keyboard matrix sense on PA7 when IC32 bit 3 == 0 */
            uint8_t val = sys_ora & 0x7Fu;
            if ((ic32_latch & 0x08u) == 0u) {
                uint8_t col = kb_col_sel;
                uint8_t row = kb_row_sel;
                if (col < 10u && (host_io[col] & (uint8_t)(1u << row))) {
                    val |= 0x80u;
                }
            }
            return val;
        }
        if (r == 0x02u) return sys_ddrb;
        if (r == 0x03u) return sys_ddra;
        if (r == 0x04u) { sys_ifr &= (uint8_t)~0x40u; update_irq_line(); return (uint8_t)(now & 0xFFu); }
        if (r == 0x05u) return (uint8_t)((now >> 8) & 0xFFu);
        if (r == 0x06u) return (uint8_t)(sys_t1l & 0xFFu);
        if (r == 0x07u) return (uint8_t)(sys_t1l >> 8);
        if (r == 0x0Bu) return sys_acr;
        if (r == 0x0Cu) return sys_pcr;
        if (r == 0x0Du) return sys_ifr;
        if (r == 0x0Eu) return (uint8_t)(sys_ier | 0x80u);
        return 0xFFu;
    }
    /* $FE60-$FE7F: User VIA 6522 (+ fast P1/P2 gamepad & netplay registers!) */
    if (reg >= 0x60u && reg < 0x80u) {
        uint8_t r = reg & 0x0Fu;
        if (r == 0x00u) return host_io[10]; /* Port B: P1 Gamepad (active-high!) */
        if (r == 0x01u) return host_io[11]; /* Port A: P2 Gamepad (active-high!) */
        if (r == 0x02u) return usr_ddrb;
        if (r == 0x03u) return usr_ddra;
        if (r == 0x0Du) return usr_ifr;
        if (r == 0x0Eu) return (uint8_t)(usr_ier | 0x80u);
        if (r == 0x0Fu) return host_io[12]; /* Net2P status flags */
        return 0xFFu;
    }
    /* $FEC0-$FECF: uPD7002 4-channel ADC (Analogue Joysticks) */
    if (reg >= 0xC0u && reg < 0xD0u) {
        uint8_t r = reg & 0x03u;
        if (r == 0u) return adc_status;
        if (r == 1u) return adc_hi;
        if (r == 2u) return adc_lo;
        return 0u;
    }
    /* $FEFC-$FEFF: Clean-Room MOS Fast ASCII Keyboard Queue & Frame Counter */
    if (reg == 0xFCu) {
        pump_host_keys();
        return (key_head != key_tail) ? 1u : 0u;
    }
    if (reg == 0xFDu) {
        pump_host_keys();
        if (key_head == key_tail) return 0u;
        uint8_t c = key_q[key_tail];
        key_tail = (uint8_t)((key_tail + 1u) & 15u);
        return c;
    }
    if (reg == 0xFEu) return frame_seq;
    if (reg == 0xFFu) return host_io[12];
    return 0xFFu;
}

static void bbc_io_write(uint8_t reg, uint8_t v) {
    /* $FE00-$FE07: MC6845 CRTC */
    if (reg < 0x08u) {
        if ((reg & 1u) == 0u) crtc_idx = v & 0x1Fu;
        else if (crtc_idx < 18u) crtc_reg[crtc_idx] = v;
        return;
    }
    /* $FE20-$FE2F: Video ULA */
    if (reg >= 0x20u && reg < 0x30u) {
        if ((reg & 1u) == 0u) {
            ula_ctrl = v;
        } else {
            uint8_t log = (uint8_t)(v >> 4);
            uint8_t phy = (uint8_t)((v & 0x07u) ^ 0x07u);
            uint8_t fls = (uint8_t)((v & 0x08u) ? 0u : 0x08u); /* real BBC bit3=0 -> solid, bit3=1 -> flash! Wait: in BBC ULA, physical col 0..7 solid, 8..15 flash -> after XOR 7, bit3=1 means flash! */
            /* Real BBC ULA palette byte: low nibble is (phys_0_to_15 ^ 7), so bit3 is inverted? No: XOR 7 only flips bits 0..2! So bit 3 == 1 IS flash! */
            fls = (uint8_t)(v & 0x08u);
            ula_pal[log] = (uint8_t)(phy | fls);
        }
        return;
    }
    /* $FE30-$FE3F: ROMSEL */
    if (reg >= 0x30u && reg < 0x40u) {
        romsel = v & 0x0Fu;
        return;
    }
    /* $FE40-$FE5F: System VIA 6522 */
    if (reg >= 0x40u && reg < 0x60u) {
        uint8_t r = reg & 0x0Fu;
        if (r == 0x00u) {
            sys_orb = v;
            /* IC32 addressable latch: bits 0..2 select bit, bit 3 is value */
            uint8_t bit = v & 0x07u;
            if (v & 0x08u) ic32_latch |= (uint8_t)(1u << bit);
            else           ic32_latch &= (uint8_t)~(1u << bit);
            /* Sound chip strobe when bit 0 goes LOW (0) */
            if (bit == 0u && (v & 0x08u) == 0u) {
                sn_write(sys_ora);
            }
            return;
        }
        if (r == 0x01u || r == 0x0Fu) {
            sys_ora = v;
            if (r == 0x01u) { sys_ifr &= (uint8_t)~0x03u; update_irq_line(); }
            if ((ic32_latch & 0x08u) == 0u) {
                kb_col_sel = v & 0x0Fu;
                kb_row_sel = (v >> 4) & 0x07u;
            }
            if ((ic32_latch & 0x01u) == 0u) {
                sn_write(v);
            }
            return;
        }
        if (r == 0x02u) { sys_ddrb = v; return; }
        if (r == 0x03u) { sys_ddra = v; return; }
        if (r == 0x04u || r == 0x06u) { sys_t1l = (uint16_t)((sys_t1l & 0xFF00u) | v); return; }
        if (r == 0x05u) {
            sys_t1l = (uint16_t)((sys_t1l & 0x00FFu) | ((uint16_t)v << 8));
            sys_ifr &= (uint8_t)~0x40u;
            update_irq_line();
            return;
        }
        if (r == 0x07u) { sys_t1l = (uint16_t)((sys_t1l & 0x00FFu) | ((uint16_t)v << 8)); return; }
        if (r == 0x0Bu) { sys_acr = v; return; }
        if (r == 0x0Cu) { sys_pcr = v; return; }
        if (r == 0x0Du) { sys_ifr &= (uint8_t)(~(v & 0x7Fu)); update_irq_line(); return; }
        if (r == 0x0Eu) {
            if (v & 0x80u) sys_ier |= (v & 0x7Fu);
            else           sys_ier &= (uint8_t)(~(v & 0x7Fu));
            update_irq_line();
            return;
        }
        return;
    }
    /* $FE60-$FE7F: User VIA 6522 */
    if (reg >= 0x60u && reg < 0x80u) {
        uint8_t r = reg & 0x0Fu;
        if (r == 0x00u) usr_orb = v;
        else if (r == 0x01u || r == 0x0Fu) usr_ora = v;
        else if (r == 0x02u) usr_ddrb = v;
        else if (r == 0x03u) usr_ddra = v;
        else if (r == 0x0Bu) usr_acr = v;
        else if (r == 0x0Cu) usr_pcr = v;
        else if (r == 0x0Du) { usr_ifr &= (uint8_t)(~(v & 0x7Fu)); update_irq_line(); }
        else if (r == 0x0Eu) {
            if (v & 0x80u) usr_ier |= (v & 0x7Fu);
            else           usr_ier &= (uint8_t)(~(v & 0x7Fu));
            update_irq_line();
        }
        return;
    }
    /* $FEC0-$FECF: uPD7002 ADC conversion start */
    if (reg >= 0xC0u && reg < 0xD0u) {
        uint8_t ch = v & 0x03u;
        uint8_t pad = (ch < 2u) ? host_io[10] : host_io[11];
        uint16_t av = 0x8000u; /* center */
        if ((ch & 1u) == 0u) {
            /* X axis: BBC Micro 0xFFFF = Left, 0x0000 = Right */
            if (pad & 0x02u) av = 0xFFFFu;
            else if (pad & 0x01u) av = 0x0000u;
        } else {
            /* Y axis: BBC Micro 0xFFFF = Up, 0x0000 = Down */
            if (pad & 0x04u) av = 0xFFFFu;
            else if (pad & 0x08u) av = 0x0000u;
        }
        adc_hi = (uint8_t)(av >> 8);
        adc_lo = (uint8_t)(av & 0xFFu);
        adc_status = (uint8_t)(0x40u | ch); /* EOC ready! */
        return;
    }
    /* $FEFB: Direct SN76489 fast-write alias (convenience for MOS SOUND) */
    if (reg == 0xFBu) {
        sn_write(v);
        return;
    }
}

/* =========================================================================
 * VM Initialization & Main Dispatch
 * ========================================================================= */
static void bbc_init(uint32_t now) {
    uint16_t i;
    for (i = 0u; i < 18u; i++) crtc_reg[i] = 0u;
    /* Default to authentic BBC Micro MODE 7 Teletext boot setup */
    crtc_idx = 0u;
    crtc_reg[1]  = 40u;
    crtc_reg[6]  = 25u;
    crtc_reg[9]  = 18u;
    crtc_reg[12] = 0x28u; /* MA = $2800 -> $7C00 in Mode 7 */
    crtc_reg[13] = 0x00u;
    crtc_reg[14] = 0x28u;
    crtc_reg[15] = 0x00u;

    ula_ctrl = 0x4Bu; /* Mode 7 Teletext */
    for (i = 0u; i < 16u; i++) {
        ula_pal[i] = (uint8_t)(i & 0x0Fu); /* identity 0..7 solid, 8..15 flash */
    }
    romsel = 15u;

    sys_ora = 0xFFu; sys_orb = 0xFFu; sys_ddra = 0u; sys_ddrb = 0x0Fu;
    sys_acr = 0x40u; sys_pcr = 0x04u; sys_ifr = 0u; sys_ier = 0x42u; /* T1 + CA1 VSync enabled */
    sys_t1l = 10000u;
    ic32_latch = 0x0Fu;
    kb_row_sel = 0u; kb_col_sel = 0u;

    usr_ora = 0u; usr_orb = 0u; usr_ddra = 0u; usr_ddrb = 0u;
    usr_acr = 0u; usr_pcr = 0u; usr_ifr = 0u; usr_ier = 0u;

    adc_status = 0x40u; adc_hi = 0x80u; adc_lo = 0x00u;

    last_ascii_seq = host_io[14];
    key_head = 0u; key_tail = 0u;

    sn_latch = 0x80u;
    sn_tone[0] = 0u; sn_tone[1] = 0u; sn_tone[2] = 0u;
    sn_noise = 0u;
    for (i = 0u; i < 4u; i++) {
        sn_vol[i] = 15u;
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = (uint8_t)i;
        cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
    }
    apu_init_mask = 0u;

    for (i = 0u; i < 48u; i++) strip_hash[i] = 0xDEADu;
    for (i = 0u; i < 16u; i++) bbc_status[i] = 0u;

    frame_seq = 0u;
    flash_phase = 0u;
    tick_phase = 0u;
    next_tick_cyc = now + BBC_BAND_CYC;
    mbox.ctl_flags = 0u;
    mbox.next_event_cyc = next_tick_cyc;
}

int main(void) {
    uint32_t op = mbox.op;
    uint32_t now = mbox.total_cycles;

    if (op == KIND_INIT) {
        bbc_init(now);
        return 0;
    }

    if (op == KIND_READ) {
        mbox.val = bbc_io_read((uint8_t)(mbox.addr & 0xFFu), now);
    } else if (op == KIND_WRITE) {
        bbc_io_write((uint8_t)(mbox.addr & 0xFFu), (uint8_t)(mbox.val & 0xFFu));
    } else if (op == KIND_TICK) {
        pump_host_keys();
        uint8_t band = tick_phase & 3u;
        /* Raise IRQs, advance the phase and schedule the next band BEFORE rendering: if the
         * render runs out of fuel the VM is abandoned and only the mailbox survives. */
        if (band == 1u || band == 3u) {
            /* 100 Hz System VIA Timer 1 IRQ */
            sys_ifr |= 0x40u;
        }
        if (band == 3u) {
            /* 50 Hz VSync CA1 IRQ */
            sys_ifr |= 0x02u;
        }
        tick_phase = (uint8_t)((band + 1u) & 3u);
        update_irq_line();
        /* From the previous deadline, not "now" (no drift); resync if a whole band behind */
        next_tick_cyc += BBC_BAND_CYC;
        if ((int32_t)(now - next_tick_cyc) >= 0 ||
            (int32_t)(next_tick_cyc - now) > (int32_t)(2ul * BBC_BAND_CYC))
            next_tick_cyc = now + BBC_BAND_CYC;
        mbox.next_event_cyc = next_tick_cyc;
        render_bbc_band(band);
    }
    return 0;
}
