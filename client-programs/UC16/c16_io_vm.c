/*
 * UC16 — Commodore 16 / Plus/4 (1984, MOS 7501 + TED 7360) Hardware & Video VM
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO C16 firmware hardcoding!):
 *   - COPROC_CPU_6502 (MOS 7501/8501 compatible) @ 1.76 MHz PAL (35,200 cyc/frame, 4 bands)
 *   - 24 KiB contiguous RAM ($0000-$5FFF, $6000-$7FFF mirror) right inside SLOT_VM_DATA!
 *   - Clean-Room C16 KERNAL + BASIC 3.5 ROM ($8000-$FFFF) in SLOT_ROM (or SD C16KERN.ROM)
 *   - TED 7360 ($FF00-$FF3F) trapped by COPROC_IO_HOOK_VM:
 *       * $FF00-$FF05 : 3x 16-bit Programmable Timers (T1, T2, T3)
 *       * $FF06-$FF07 : Video Control (Text 40x24, Multicolor Bitmap 160x192 1:1, Hi-Res, MCM Char)
 *       * $FF08       : 8x8 Keyboard Matrix & Joystick 1/2 Latch
 *       * $FF09-$FF0B : Interrupt Flag / Mask / Raster Compare
 *       * $FF0C-$FF0D : Hardware Blinking Cursor Position (0..999)
 *       * $FF0E-$FF12 : TED 2-Voice Sound Generator (2x Square + Noise -> 3 generic APU voices)
 *       * $FF13-$FF14 : Character & Video/Color Matrix Base Addresses
 *       * $FF15-$FF19 : 16-Hue TED Background & Border Colors
 *       * $FF1C-$FF1D : Live Raster Line Counter
 *       * $FF30-$FF33 : Fast UzeNet 2P Gamepad & PS/2 ASCII Key Queue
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

#define FB_OP_SPRITE    0x05

#define APU_W_TRIGGER   0x01
#define APU_W_PITCH     0x03
#define APU_W_VOL_PAN   0x04
#define APU_W_PARAM     0x05
#define APU_SRC_PULSE   1
#define APU_SRC_LFSR    3
#define APU_GATE_ON     0x01
#define APU_P_LFSR_LO   7   /* COPROC_APU_P_LFSR_TAP_LO (4 is VOL) */
#define APU_P_LFSR_W    6

#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Authentic Commodore 16 PAL timing: ~1.76 MHz / 50 Hz = 35,200 cycles/frame */
#define C16_BAND_CYC    4400u /* 8 bands x 6 strips = 48 strips x 4 rows = 192px */

/* MUST be first global (offset 4 in SLOT_VM_DATA): 24 KiB C16 RAM ($0000-$5FFF)
 * Holds zero-page, stack, color RAM ($0800), screen RAM ($0C00), BASIC ($1001),
 * and full 8 KiB TED Bitmap ($2000-$3FFF) + extra 8 KiB expansion ($4000-$5FFF)! */
uint8_t c16_ram[24576];

typedef struct {
    uint32_t addr;
    uint32_t val;
    uint32_t op;
    uint32_t total_cycles;
    uint32_t ctl_flags;
    uint32_t next_event_cyc;
} io_mbox_t;

io_mbox_t mbox;

/* Host-written inputs (20 bytes, uploaded once per frame by AVR):
 *   [0..7]  8x8 C16 keyboard matrix rows (active-low bits 0..7, default 0xFF)
 *   [8]     P1 gamepad active-high: b0=R b1=L b2=U b3=D b4=A b5=B b6=Sel b7=Start
 *   [9]     P2 gamepad active-high: b0=R b1=L b2=U b3=D b4=A b5=B b6=Sel b7=Start
 *   [10]    cfg_flags: b0=force_redraw, b1=net2p_active, b2=net2p_seat
 *   [11]    kbd_ascii_char (PS/2 ASCII key for Clean-Room BASIC 3.5; 0=none)
 *   [12]    kbd_ascii_seq  (incremented by AVR on each new keypress)
 *   [13..19] reserved */
uint8_t host_io[20];

/* Host-readable status (16 bytes, returned in CPU_STEP out_bytes):
 *   [0]     frame_seq
 *   [1]     video_mode (0=TXT40, 1=MCM_CHAR, 2=HIRES, 3=MCM_BMP 160x192)
 *   [2]     ted_ff11 (sound control)
 *   [3]     apu_active_mask (bits 0..2)
 *   [4]     dirty_strip_count
 *   [5]     border_col
 *   [6..11] 48-bit dirty strip mask (strips 0..47 -> 192 rows / 4 rows/strip)
 *   [12..15] reserved */
uint8_t c16_status[16];

/* 96-glyph 4x8 C16/PETSCII character set (96 * 8 = 768 B, uploaded by AVR on init!)
 * Bit 3 = leftmost pixel (x=0), Bit 0 = rightmost pixel (x=3). */
uint8_t c16_font[768];

/* 160x4 opaque strip buffer for COPROC_FB_OP_SPRITE (640 B, stays in SLOT_VM_DATA!) */
uint8_t strip_buf[640];

/* Per-strip dirty hash (48 strips) + latched 4-band dirty accumulator */
static uint16_t strip_hash[48];
static uint8_t  acc_dirty[6];
static uint8_t  acc_cnt;
static uint8_t  cmd_buf[20];

/* TED 7360 Registers ($FF00-$FF3F) */
static uint8_t  ted_reg[64];
static uint16_t tmr_val[3];
static uint16_t tmr_reload[3];
static uint8_t  kb_latch;
static uint8_t  band_idx;
static uint8_t  frame_seq;
static uint8_t  vsync_latch;
static uint8_t  last_ascii_seq;
static uint8_t  pending_ascii;
static uint8_t  apu_init_mask;
static uint32_t next_band_cyc;

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

/* Map TED color byte (bits 0..3 = hue 0..15, bits 4..6 = luma 0..7) -> 4bpp palette 0..15 */
static uint8_t ted_col(uint8_t v) {
    uint8_t hue = (uint8_t)(v & 0x0Fu);
    if (hue == 0u) return 0u;
    if (hue == 1u) {
        uint8_t luma = (uint8_t)((v >> 4) & 0x07u);
        if (luma <= 2u) return 14u; /* Dark grey */
        return 1u;                  /* Crisp white */
    }
    return hue;
}

/* =========================================================================
 * TED 7360 2-Channel Square + Noise Audio -> 3 Generic APU Voices
 * Authentic TED PAL frequency: f = 110840 / (1024 - reload) Hz
 * ========================================================================= */
static void apu_set_voice(uint8_t ch, uint8_t src, uint32_t hz, uint8_t amp) {
    if (amp == 0u) {
        if (apu_init_mask & (uint8_t)(1u << ch)) {
            cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch;
            cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            __apu_write(cmd_buf, 4);
        }
        return;
    }
    if (hz < 40u) hz = 40u;
    if (hz > 7600u) hz = 7600u;
    uint32_t pinc = hz * 272974u;

    if ((apu_init_mask & (uint8_t)(1u << ch)) == 0u) {
        apu_init_mask |= (uint8_t)(1u << ch);
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = ch;
        cmd_buf[2] = src; cmd_buf[3] = 128u;
        cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
        if (ch == 2u && src == APU_SRC_LFSR) {
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 2u;
            cmd_buf[2] = APU_P_LFSR_W; cmd_buf[3] = 15u;
            __apu_write(cmd_buf, 4);
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 2u;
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
    cmd_buf[2] = amp; cmd_buf[3] = 0u;
    __apu_write(cmd_buf, 4);
}

static void ted_sync_audio(void) {
    uint8_t ctrl = ted_reg[0x11];
    uint8_t vol = (uint8_t)(ctrl & 0x0Fu);
    if (vol > 8u) vol = 8u;
    uint8_t amp = (uint8_t)(vol * 24u);
    uint8_t active = 0u;

    /* Voice 0: TED Channel 1 Square Wave ($FF0E lo, $FF12 bits 0..1 hi, $FF11 bit 4 enable) */
    uint16_t f1 = (uint16_t)ted_reg[0x0E] | (((uint16_t)(ted_reg[0x12] & 0x03u)) << 8);
    if ((ctrl & 0x10u) && amp > 0u && f1 < 1022u) {
        uint32_t hz = 110840u / (uint32_t)(1024u - f1);
        apu_set_voice(0u, APU_SRC_PULSE, hz, amp);
        active |= 0x01u;
    } else {
        apu_set_voice(0u, APU_SRC_PULSE, 440u, 0u);
    }

    /* Voice 1: TED Channel 2 Square Wave ($FF0F lo, $FF10 bits 0..1 hi, $FF11 bit 5 enable) */
    uint16_t f2 = (uint16_t)ted_reg[0x0F] | (((uint16_t)(ted_reg[0x10] & 0x03u)) << 8);
    if ((ctrl & 0x20u) && amp > 0u && f2 < 1022u) {
        uint32_t hz = 110840u / (uint32_t)(1024u - f2);
        apu_set_voice(1u, APU_SRC_PULSE, hz, amp);
        active |= 0x02u;
    } else {
        apu_set_voice(1u, APU_SRC_PULSE, 440u, 0u);
    }

    /* Voice 2: TED Channel 2 White Noise ($FF11 bit 6 enable) */
    if ((ctrl & 0x40u) && amp > 0u && f2 < 1022u) {
        uint32_t hz = 221680u / (uint32_t)(1024u - f2);
        apu_set_voice(2u, APU_SRC_LFSR, hz, (uint8_t)((uint16_t)amp * 3u >> 2));
        active |= 0x04u;
    } else {
        apu_set_voice(2u, APU_SRC_LFSR, 1000u, 0u);
    }

    c16_status[2] = ctrl;
    c16_status[3] = active;
}

/* =========================================================================
 * TED 7360 Multi-Mode Video Renderer (160x192 4bpp Dirty-Hashed Strips)
 *   Mode 0: 40x24 Color Text (4x8 = 160x192 exact!)
 *   Mode 1: 40x24 Multicolor Text (160x192 1:1!)
 *   Mode 2: 320x192 Hi-Res Bitmap (2:1 downsample to 160x192)
 *   Mode 3: 160x192 Multicolor Bitmap (1:1 NATIVE! 4 colors/cell!)
 * ========================================================================= */
static uint8_t detect_ted_mode(void) {
    uint8_t bmm = (ted_reg[0x06] & 0x20u) ? 2u : 0u;
    uint8_t mcm = (ted_reg[0x07] & 0x10u) ? 1u : 0u;
    return (uint8_t)(bmm | mcm);
}

static void render_strip(uint8_t strip_idx, uint8_t mode, uint8_t force_all) {
    uint8_t trow = (uint8_t)(strip_idx >> 1); /* 0..23 char row */
    uint8_t half = (uint8_t)(strip_idx & 1u); /* 0=scanlines 0..3, 1=4..7 */
    uint8_t gy0  = (uint8_t)(half << 2);

    uint16_t scr_base = (uint16_t)(((ted_reg[0x14] >> 3) & 0x1Fu) * 1024u);
    if (scr_base + 1000u > 24576u) scr_base = 0x0C00u;
    uint16_t col_base = (scr_base >= 0x0400u) ? (uint16_t)(scr_base - 0x0400u) : 0x0800u;
    uint16_t bmp_base = (uint16_t)(((ted_reg[0x12] >> 3) & 0x07u) * 8192u);
    if (bmp_base + 7680u > 24576u) bmp_base = 0x2000u;

    uint8_t bg0 = ted_col(ted_reg[0x15]);
    uint8_t bg1 = ted_col(ted_reg[0x16]);
    uint8_t bg2 = ted_col(ted_reg[0x17]);
    uint16_t cur_pos = (uint16_t)(((uint16_t)(ted_reg[0x0C] & 0x03u) << 8) | ted_reg[0x0D]);
    uint8_t flash_on = (uint8_t)((frame_seq >> 4) & 1u);

    /* Fast pre-decode hash of raw RAM backing this strip */
    uint16_t h = (uint16_t)(0xC160u ^ ((uint16_t)mode << 12) ^ ((uint16_t)bg0 << 4) ^ (uint16_t)bg1 ^ ((uint16_t)bg2 << 8));
    uint16_t cell_row = (uint16_t)trow * 40u;
    uint8_t c;
    if (mode >= 2u) {
        /* Bitmap mode: bijective rolling hash across all 40 cols (no left-shift drop!) */
        uint16_t bpos = (uint16_t)(bmp_base + (uint16_t)trow * 320u + gy0);
        for (c = 0u; c < 40u; c++) {
            uint16_t bp = (uint16_t)(bpos + (uint16_t)c * 8u);
            uint16_t w0 = (uint16_t)c16_ram[bp] | ((uint16_t)c16_ram[bp + 1u] << 8);
            uint16_t w1 = (uint16_t)c16_ram[bp + 2u] | ((uint16_t)c16_ram[bp + 3u] << 8);
            uint16_t sc = (uint16_t)c16_ram[scr_base + cell_row + c];
            h = (uint16_t)((h * 33u) + w0 + (w1 ^ 0x5A5Au) + sc);
        }
    } else {
        /* Text mode: bijective rolling hash across all 40 cols + cursor blink */
        if (cur_pos >= cell_row && cur_pos < (uint16_t)(cell_row + 40u)) {
            h ^= (uint16_t)(0xA500u | (flash_on ? 0x55u : 0xAAu) | (cur_pos - cell_row));
        }
        for (c = 0u; c < 40u; c++) {
            uint16_t w = (uint16_t)c16_ram[scr_base + cell_row + c] |
                         ((uint16_t)c16_ram[col_base + cell_row + c] << 8);
            h = (uint16_t)((h * 33u) + w);
        }
    }

    if (!force_all && h == strip_hash[strip_idx]) return;

    /* Decode 160x4 pixels into strip_buf[640] */
    if (mode == 3u) {
        /* Mode 3: TED 160x192 Multicolor Bitmap (1:1 NATIVE! Fast 4-entry LUT!) */
        uint8_t lut[4];
        lut[0] = bg0;
        lut[3] = bg1;
        uint16_t bpos = (uint16_t)(bmp_base + (uint16_t)trow * 320u + gy0);
        for (c = 0u; c < 40u; c++) {
            uint8_t chr = c16_ram[scr_base + cell_row + c];
            lut[1] = (uint8_t)((chr >> 4) & 0x0Fu);
            lut[2] = (uint8_t)(chr & 0x0Fu);
            uint8_t x0 = (uint8_t)(c << 2);
            uint16_t bp = (uint16_t)(bpos + (uint16_t)c * 8u);
            uint8_t dy;
            for (dy = 0u; dy < 4u; dy++) {
                uint8_t bits = c16_ram[bp + dy];
                uint16_t p = (uint16_t)dy * 160u + x0;
                strip_buf[p]      = lut[bits >> 6];
                strip_buf[p + 1u] = lut[(bits >> 4) & 3u];
                strip_buf[p + 2u] = lut[(bits >> 2) & 3u];
                strip_buf[p + 3u] = lut[bits & 3u];
            }
        }
    } else if (mode == 2u) {
        /* Mode 2: TED 320x192 Hi-Res Bitmap (2:1 horizontal downsample to 160x192) */
        uint16_t bpos = (uint16_t)(bmp_base + (uint16_t)trow * 320u + gy0);
        for (c = 0u; c < 40u; c++) {
            uint8_t chr = c16_ram[scr_base + cell_row + c];
            uint8_t fg = (uint8_t)((chr >> 4) & 0x0Fu);
            uint8_t bg = (uint8_t)(chr & 0x0Fu);
            uint8_t x0 = (uint8_t)(c << 2);
            uint16_t bp = (uint16_t)(bpos + (uint16_t)c * 8u);
            uint8_t dy;
            for (dy = 0u; dy < 4u; dy++) {
                uint8_t bits = c16_ram[bp + dy];
                uint16_t p = (uint16_t)dy * 160u + x0;
                strip_buf[p]      = (bits & 0xC0u) ? fg : bg;
                strip_buf[p + 1u] = (bits & 0x30u) ? fg : bg;
                strip_buf[p + 2u] = (bits & 0x0Cu) ? fg : bg;
                strip_buf[p + 3u] = (bits & 0x03u) ? fg : bg;
            }
        }
    } else {
        /* Mode 0/1: 40x24 TED Color Text (4x8 = 160x192 exact!) */
        for (c = 0u; c < 40u; c++) {
            uint16_t idx = (uint16_t)(cell_row + c);
            uint8_t sc = c16_ram[scr_base + idx];
            uint8_t ca = c16_ram[col_base + idx];
            uint8_t inv = (sc & 0x80u) ? 1u : 0u;
            if (idx == cur_pos && flash_on) inv ^= 1u;
            uint8_t fg = ted_col(ca);
            uint8_t bg = bg0;
            if (inv) { uint8_t t = fg; fg = bg; bg = t; }
            uint8_t ch = (uint8_t)(sc & 0x7Fu);
            if (ch >= 96u) ch = (uint8_t)(ch & 0x3Fu);
            uint16_t fbase = (uint16_t)ch * 8u + gy0;
            uint8_t x0 = (uint8_t)(c << 2);
            uint8_t dy;
            for (dy = 0u; dy < 4u; dy++) {
                uint8_t bits = c16_font[fbase + dy];
                uint16_t p = (uint16_t)dy * 160u + x0;
                strip_buf[p]      = (bits & 0x08u) ? fg : bg;
                strip_buf[p + 1u] = (bits & 0x04u) ? fg : bg;
                strip_buf[p + 2u] = (bits & 0x02u) ? fg : bg;
                strip_buf[p + 3u] = (bits & 0x01u) ? fg : bg;
            }
        }
    }

    /* Blit 160x4 opaque strip via COPROC_FB_OP_SPRITE */
    uint8_t y0 = (uint8_t)(strip_idx << 2);
    uint16_t strip_off = (uint16_t)((uint32_t)(&strip_buf[0]));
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
    strip_hash[strip_idx] = h; /* only once the strip is drawn: a fuel abort mid-strip redraws it */

    acc_dirty[strip_idx >> 3] |= (uint8_t)(1u << (strip_idx & 7u));
    acc_cnt++;
}

static void render_band(uint8_t band) {
    uint8_t mode = detect_ted_mode();
    uint8_t force = 0u;
    if (band == 0u) {
        if (host_io[10] & 0x01u) {
            host_io[10] &= 0xFEu;
            uint8_t k;
            for (k = 0u; k < 48u; k++) strip_hash[k] ^= 0xFFFFu;
            force = 1u;
        }
        uint8_t i;
        for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;
        acc_cnt = 0u;
    }

    /* Update live TED raster line counter ($FF1C/$FF1D) */
    uint16_t rline = (uint16_t)band * 39u;
    ted_reg[0x1C] = (uint8_t)((rline >> 8) & 1u);
    ted_reg[0x1D] = (uint8_t)(rline & 0xFFu);

    uint8_t s0 = (uint8_t)(band * 6u);
    uint8_t i;
    for (i = 0u; i < 6u; i++) {
        render_strip((uint8_t)(s0 + i), mode, force);
    }

    if (band == 7u) {
        frame_seq++;
        vsync_latch = 1u;
        c16_status[0] = frame_seq;
        c16_status[1] = mode;
        c16_status[4] = acc_cnt;
        c16_status[5] = ted_col(ted_reg[0x19]);
        for (i = 0u; i < 6u; i++) c16_status[6u + i] = acc_dirty[i];

        /* Latch any new PS/2 ASCII keypress for Clean-Room BASIC 3.5 */
        if (host_io[12] != last_ascii_seq) {
            last_ascii_seq = host_io[12];
            pending_ascii = host_io[11];
        }

        /* TED Raster IRQ flag ($FF09 bit 1) is raised by the tick before rendering */
        ted_sync_audio();
    }
}

/* =========================================================================
 * TED 7360 Register I/O ($FF00-$FF3F)
 * ========================================================================= */
static void update_irq(void) {
    uint8_t pending = (uint8_t)(ted_reg[0x09] & ted_reg[0x0A] & 0x5Eu);
    if (pending) {
        ted_reg[0x09] |= 0x80u;
        mbox.ctl_flags = 1u;
    } else {
        ted_reg[0x09] &= 0x7Fu;
        mbox.ctl_flags = 0u;
    }
}

static uint8_t ted_read(uint8_t r) {
    if (r < 6u) {
        uint8_t t = (uint8_t)(r >> 1);
        return (r & 1u) ? (uint8_t)(tmr_val[t] >> 8) : (uint8_t)(tmr_val[t] & 0xFFu);
    }
    if (r == 0x08u) return kb_latch;
    if (r == 0x09u) return (uint8_t)(ted_reg[0x09] | 0x25u);
    if (r == 0x0Au) return (uint8_t)(ted_reg[0x0A] | 0xA1u);
    if (r == 0x1Cu) return (uint8_t)(ted_reg[0x1C] | 0xFEu);
    if (r == 0x1Du) return ted_reg[0x1D];
    /* Fast UzeNet 2P Gamepad & PS/2 ASCII Key Queue ($FF30-$FF33) */
    if (r == 0x30u) return host_io[8];  /* P1 active-high gamepad */
    if (r == 0x31u) return host_io[9];  /* P2 active-high gamepad */
    if (r == 0x32u) {
        uint8_t st = (uint8_t)((vsync_latch ? 1u : 0u) | (host_io[10] & 0x06u));
        vsync_latch = 0u;
        return st;
    }
    if (r == 0x33u) {
        uint8_t c = pending_ascii;
        pending_ascii = 0u;
        return c;
    }
    return ted_reg[r & 0x3Fu];
}

static void ted_write(uint8_t r, uint8_t v) {
    ted_reg[r & 0x3Fu] = v;
    if (r < 6u) {
        uint8_t t = (uint8_t)(r >> 1);
        if ((r & 1u) == 0u) {
            tmr_reload[t] = (uint16_t)((tmr_reload[t] & 0xFF00u) | v);
            tmr_val[t] = (uint16_t)((tmr_val[t] & 0xFF00u) | v);
        } else {
            tmr_reload[t] = (uint16_t)((tmr_reload[t] & 0x00FFu) | ((uint16_t)v << 8));
            tmr_val[t] = tmr_reload[t];
        }
        return;
    }
    if (r == 0x08u) {
        /* Latch 8x8 C16 keyboard matrix + joystick 1/2 (active-low!) */
        uint8_t out = 0xFFu;
        uint8_t row;
        for (row = 0u; row < 8u; row++) {
            if ((v & (uint8_t)(1u << row)) == 0u) out &= host_io[row];
        }
        /* Joystick 1 (bit 2 low) / Joystick 2 (bit 1 low) active-low: b0=U b1=D b2=L b3=R b6/7=Fire */
        if ((v & 0x04u) == 0u) {
            uint8_t p1 = host_io[8];
            if (p1 & 0x04u) out &= (uint8_t)~0x01u;
            if (p1 & 0x08u) out &= (uint8_t)~0x02u;
            if (p1 & 0x02u) out &= (uint8_t)~0x04u;
            if (p1 & 0x01u) out &= (uint8_t)~0x08u;
            if (p1 & 0x10u) out &= (uint8_t)~0x40u;
        }
        if ((v & 0x02u) == 0u) {
            uint8_t p2 = host_io[9];
            if (p2 & 0x04u) out &= (uint8_t)~0x01u;
            if (p2 & 0x08u) out &= (uint8_t)~0x02u;
            if (p2 & 0x02u) out &= (uint8_t)~0x04u;
            if (p2 & 0x01u) out &= (uint8_t)~0x08u;
            if (p2 & 0x10u) out &= (uint8_t)~0x80u;
        }
        kb_latch = out;
        return;
    }
    if (r == 0x09u) {
        /* Write 1 bits clear IRQ flags */
        ted_reg[0x09] &= (uint8_t)~(v & 0x5Eu);
        update_irq();
        return;
    }
    if (r == 0x0Au) {
        update_irq();
        return;
    }
    if (r >= 0x0Eu && r <= 0x12u) {
        ted_sync_audio();
        return;
    }
}

static void c16_init(uint32_t now) {
    uint8_t i;
    for (i = 0u; i < 64u; i++) ted_reg[i] = 0u;
    for (i = 0u; i < 16u; i++) c16_status[i] = 0u;
    for (i = 0u; i < 48u; i++) strip_hash[i] = 0xFFFFu;
    for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;
    acc_cnt = 0u;

    /* Authentic Commodore 16 boot defaults: 40x24 Text @ $0C00, Color @ $0800,
     * Bitmap @ $2000, White BG ($71), Lilac Border ($64), Cursor off ($03FF) */
    ted_reg[0x06] = 0x1Bu; /* DEN=1, 25 rows, text mode */
    ted_reg[0x07] = 0x08u; /* 40 cols, PAL */
    ted_reg[0x0C] = 0x03u;
    ted_reg[0x0D] = 0xFFu;
    ted_reg[0x12] = 0x08u; /* Bitmap @ $2000 */
    ted_reg[0x14] = 0x18u; /* Screen @ $0C00, Color @ $0800 */
    ted_reg[0x15] = 0x71u; /* Background 0: Crisp C16 White */
    ted_reg[0x16] = 0x00u; /* Background 1: Black */
    ted_reg[0x17] = 0x53u; /* Background 2: Cyan */
    ted_reg[0x19] = 0x64u; /* Border: Iconic C16 Lilac/Purple */

    tmr_val[0] = 0u; tmr_val[1] = 0u; tmr_val[2] = 0u;
    tmr_reload[0] = 0u; tmr_reload[1] = 0u; tmr_reload[2] = 0u;
    kb_latch = 0xFFu;
    band_idx = 0u;
    frame_seq = 0u;
    vsync_latch = 0u;
    last_ascii_seq = host_io[12];
    pending_ascii = 0u;
    apu_init_mask = 0u;
    mbox.ctl_flags = 0u;
    next_band_cyc = now + C16_BAND_CYC;
    mbox.next_event_cyc = next_band_cyc;
}

int main(void) {
    uint32_t op = mbox.op;
    uint32_t now = mbox.total_cycles;

    if (op == KIND_INIT) {
        c16_init(now);
        return 0;
    }
    if (op == KIND_READ) {
        mbox.val = (uint32_t)ted_read((uint8_t)(mbox.addr & 0x3Fu));
    } else if (op == KIND_WRITE) {
        ted_write((uint8_t)(mbox.addr & 0x3Fu), (uint8_t)(mbox.val & 0xFFu));
    } else if (op == KIND_TICK) {
        uint8_t band = band_idx;
        /* Advance, raise the raster IRQ and schedule BEFORE rendering: if the render runs out
         * of fuel the VM is abandoned and only the mailbox survives. */
        band_idx = (uint8_t)((band + 1u) & 7u);
        if (band == 7u) ted_reg[0x09] |= 0x02u; /* TED Raster IRQ flag ($FF09 bit 1) */
        update_irq();
        /* From the previous deadline, not "now" (no drift); resync if a whole band behind */
        next_band_cyc += C16_BAND_CYC;
        if ((int32_t)(now - next_band_cyc) >= 0 ||
            (int32_t)(next_band_cyc - now) > (int32_t)(2u * C16_BAND_CYC))
            next_band_cyc = now + C16_BAND_CYC;
        mbox.next_event_cyc = next_band_cyc;
        render_band(band);
    }
    return 0;
}
