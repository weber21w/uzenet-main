/*
 * UC64 — Commodore 64 (1982) VIC-II + SID 6581/8580 + CIA1/CIA2 + Color RAM VM (vmcc)
 *
 * 100% client-side on existing generic UzeNet Coprocessor primitives (ZERO C64 firmware hardcoding!):
 *   - COPROC_CPU_6502 (6510-compatible @ 1.022727 MHz NTSC = 17,045 cyc/frame, 263 lines * 65 cyc)
 *   - COPROC_CMD_CPU_IO_HOOK (COPROC_IO_HOOK_VM trapping $D000-$DFFF):
 *       * $D000-$D3FF: VIC-II (40x25 Text, Multicolor Text, ECM, Hi-Res & Multicolor Bitmap,
 *                      all 8 Hardware Sprites w/ Multicolor, X/Y Expand, HW Collisions,
 *                      Raster Counter & Raster IRQ, Live Border Color $D020)
 *       * $D400-$D7FF: SID 6581/8580 -> 3 generic APU voices (COPROC_APU_SRC_SID_COMBO,
 *                      ADSR_EXP, Hard Sync, Ring Mod, 23-bit LFSR Noise, SVF LP/BP/HP Filter,
 *                      OSC3/ENV3 readback)
 *       * $D800-$DBFF: 1000-byte 4-bit Color RAM
 *       * $DC00-$DCFF: CIA1 (8x8 Keyboard Matrix, Dual Joysticks Port 1 & Port 2, Timer A/B IRQ)
 *       * $DD00-$DDFF: CIA2 (VIC-II bank select, Timer A/B NMI)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slot assignments (must match main.c & bench_uc64.c) */
#define SLOT_VM_DATA   0
#define SLOT_VM_CODE   1
#define SLOT_FONT      2
#define SLOT_LUT_1B    3

/* Generic GPU opcodes */
#define FB_OP_RECT      0x02
#define FB_OP_GLYPH_RUN 0x0F
#define GLYPH_OPAQUE    0x01

/* Generic APU write opcodes & constants */
#define APU_W_TRIGGER    0x01
#define APU_W_GATE       0x02
#define APU_W_PITCH      0x03
#define APU_W_VOL_PAN    0x04
#define APU_W_PARAM      0x05
#define APU_W_ENV        0x06
#define APU_W_FILTER     0x08
#define APU_W_MASTER     0x09
#define APU_W_MOD        0x0A

#define APU_SRC_SID_COMBO 12
#define APU_ENV_ADSR_EXP  6
#define APU_GATE_ON       0x01
#define APU_GATE_OFF      0x02
#define APU_GATE_RST_PH   0x04
#define APU_GATE_RST_ENV  0x08
#define APU_MOD_NONE      0
#define APU_MOD_HARD_SYNC 1
#define APU_MOD_RING_MOD  2
#define APU_FILT_LP1_HP1  3
#define APU_FILT_SVF_LP   4
#define APU_FILT_SVF_BP   5
#define APU_FILT_SVF_HP   6
#define APU_FLAG_SOFTCLIP 0x02
#define APU_P_DUTY_SHAPE  1
#define APU_P_FILT_EN     17

/* IO_HOOK_VM mailbox op kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Commodore 64 NTSC: 1.022727 MHz / 60 Hz = 17,045 cycles/frame (263 lines * 65 cyc) */
#define C64_FRAME_CYC   17045u
#define C64_LINE_CYC    65u
#define C64_LINES       263u

/* MUST be first global (offset 4 in SLOT_VM_DATA): 16 KiB base C64 RAM ($0000-$3FFF) */
uint8_t c64_ram[16384];

/* 1 KiB VIC-II Color RAM ($D800-$DBFF, low 4 bits) */
uint8_t color_ram[1024];

/* 24-byte COPROC_IO_HOOK_VM mailbox */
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
 *   [0..7]  kb_rows[0..7] (8x8 C64 keyboard matrix, active-low, 0xFF=none)
 *   [8]     joy2          (Port 2 bits 0..4 active-low: U,D,L,R,Fire; 0x1F=neutral)
 *   [9]     joy1          (Port 1 bits 0..4 active-low: U,D,L,R,Fire; 0x1F=neutral)
 *   [10]    cfg_flags     (bit0=force_redraw, bit1=swap_joy, bit2=keep_ram, bit3=restore_nmi)
 *   [11]    ascii_key     (optional direct ASCII for Open KERNAL fast path)
 *   [12]    ascii_seq     (increments on new ASCII key)
 *   [13..23] reserved */
uint8_t host_io[24];

/* VM-written status (8 bytes, read by AVR for live border bar & HUD) */
uint8_t vm_status[8];

/* Per-character-row 16-bit dirty hash (25 rows) */
uint16_t row_hash[25];

/* Scratch command buffer (18 * 4 = 72 B) */
uint32_t cmd_words[18];
#define cmd_buf ((uint8_t *)cmd_words)

/* VIC-II registers ($D000-$D02F) */
uint8_t vic[48];
uint8_t vic_spr_spr_col;
uint8_t vic_spr_bg_col;
uint8_t vic_irq_flag;
uint8_t vic_irq_mask;

/* SID 6581/8580 registers ($D400-$D41F) */
uint8_t sid[32];
uint8_t sid_gate_prev[3];
uint8_t sid_voice_dirty[3];
uint8_t sid_filt_dirty;
uint32_t sid_rng;

/* CIA1 ($DC00-$DC0F) */
uint8_t  cia1_pra;
uint8_t  cia1_prb;
uint8_t  cia1_ddra;
uint8_t  cia1_ddrb;
uint16_t cia1_ta_latch;
uint16_t cia1_tb_latch;
uint8_t  cia1_icr_data;
uint8_t  cia1_icr_mask;
uint8_t  cia1_cra;
uint8_t  cia1_crb;
uint32_t cia1_ta_start;

/* CIA2 ($DD00-$DD0F) */
uint8_t  cia2_pra;
uint8_t  cia2_prb;
uint8_t  cia2_ddra;
uint8_t  cia2_ddrb;
uint16_t cia2_ta_latch;
uint8_t  cia2_icr_data;
uint8_t  cia2_icr_mask;
uint8_t  cia2_cra;

/* Frame & rendering bookkeeping */
uint32_t frame_start_cyc;
uint32_t next_frame_cyc;
uint32_t frame_cnt;
uint8_t  prev_mode_key;
uint8_t  prev_spr_en;
uint8_t  force_redraw;
uint8_t  last_ascii_seq;
uint8_t  prev_restore;
uint8_t  irq_cnt;
uint8_t  plane_bits[20];

/* =========================================================================
 * Low-Level GPU Helpers
 * ========================================================================= */
static void fb_rect(int16_t x, int16_t y, uint16_t w, uint16_t h, uint8_t col) {
    uint8_t *b = cmd_buf;
    b[0] = FB_OP_RECT;
    b[1] = col;
    b[2] = (uint8_t)(x & 0xFF);
    b[3] = (uint8_t)((x >> 8) & 0xFF);
    b[4] = (uint8_t)(y & 0xFF);
    b[5] = (uint8_t)((y >> 8) & 0xFF);
    b[6] = (uint8_t)(w & 0xFF);
    b[7] = (uint8_t)((w >> 8) & 0xFF);
    b[8] = (uint8_t)(h & 0xFF);
    b[9] = (uint8_t)((h >> 8) & 0xFF);
    __fb_draw(b, 10);
}

static void fb_glyph_run(uint8_t font_slot, uint8_t fg, uint8_t bg,
                         uint8_t gw, uint8_t gh, uint8_t sx, uint8_t gbytes,
                         uint8_t flags, int16_t x, int16_t y,
                         uint8_t *chars, uint8_t count) {
    uint8_t *b = cmd_buf;
    uint8_t i;
    if (count == 0) return;
    if (count > 40) count = 40;
    b[0]  = FB_OP_GLYPH_RUN;
    b[1]  = font_slot;
    b[2]  = fg;
    b[3]  = bg;
    b[4]  = gw;
    b[5]  = gh;
    b[6]  = sx;
    b[7]  = 0;
    b[8]  = gbytes;
    b[9]  = flags;
    b[10] = (uint8_t)(x & 0xFF);
    b[11] = (uint8_t)((x >> 8) & 0xFF);
    b[12] = (uint8_t)(y & 0xFF);
    b[13] = (uint8_t)((y >> 8) & 0xFF);
    b[14] = count;
    for (i = 0; i < count; i++) b[15 + i] = chars[i];
    __fb_draw(b, 15 + count);
}

static void fb_blit_1bpp_row(int16_t y, uint8_t col) {
    uint8_t i = 0;
    while (i < 20) {
        uint8_t run_start;
        while (i < 20 && plane_bits[i] == 0) i++;
        if (i >= 20) break;
        run_start = i;
        while (i < 20 && plane_bits[i] != 0) i++;
        fb_glyph_run(SLOT_LUT_1B, col, 0, 8, 1, 8, 1, 0,
                     (int16_t)(run_start << 3), y, &plane_bits[run_start], (uint8_t)(i - run_start));
    }
}

/* =========================================================================
 * SID 6581/8580 -> Generic Coprocessor APU Bridge (3 Voices + SVF Filter)
 * ========================================================================= */
static uint8_t sid_rate_to_env(uint8_t nib) {
    /* Exponential 255 -> 1 curve for 240 Hz ADSR_EXP */
    if (nib == 0) return 255;
    if (nib < 4) return (uint8_t)(210 - nib * 38);
    if (nib < 9) return (uint8_t)(72 >> (nib - 4));
    if (nib < 13) return (uint8_t)(14 - nib);
    return 1;
}

static void sid_sync_voice(uint8_t v) {
    uint8_t base = (uint8_t)(v * 7);
    uint16_t freq = (uint16_t)sid[base] | ((uint16_t)sid[base + 1] << 8);
    uint8_t  pw4  = (uint8_t)(sid[base + 3] & 0x0F);
    uint8_t  ctrl = sid[base + 4];
    uint8_t  ad   = sid[base + 5];
    uint8_t  sr   = sid[base + 6];
    uint8_t  gate = (uint8_t)(ctrl & 1);
    uint8_t  wmask = (uint8_t)((ctrl >> 4) & 0x0F);
    uint8_t  duty_shape;
    uint32_t pinc;
    uint8_t *b = cmd_buf;

    if (pw4 == 0) pw4 = 1;
    duty_shape = (uint8_t)((pw4 << 4) | wmask);
    pinc = ((ctrl & 8) || wmask == 0) ? 0u : ((uint32_t)freq * 16641u);

    /* Envelope (ADSR_EXP) */
    b[0] = APU_W_ENV; b[1] = v; b[2] = APU_ENV_ADSR_EXP; b[3] = 0;
    b[4] = sid_rate_to_env((uint8_t)(ad >> 4));
    b[5] = sid_rate_to_env((uint8_t)(ad & 0x0F));
    b[6] = (uint8_t)((sr & 0xF0) | (sr >> 4));
    b[7] = sid_rate_to_env((uint8_t)(sr & 0x0F));
    b[8] = 0; b[9] = 0; b[10] = 0; b[11] = 0;
    __apu_write(b, 12);

    /* Hard Sync / Ring Mod (modulated by voice (v+2)%3) */
    b[0] = APU_W_MOD; b[1] = v;
    b[2] = (uint8_t)((v == 0) ? 2 : (v - 1));
    b[3] = (ctrl & 4) ? APU_MOD_RING_MOD : ((ctrl & 2) ? APU_MOD_HARD_SYNC : APU_MOD_NONE);
    b[4] = 255; b[5] = 0;
    __apu_write(b, 6);

    if (gate && !sid_gate_prev[v]) {
        b[0] = APU_W_TRIGGER; b[1] = v; b[2] = APU_SRC_SID_COMBO; b[3] = duty_shape;
        b[4] = 0; b[5] = 0;
        b[6] = (uint8_t)((v == 2 && (sid[24] & 0x80)) ? 0 : 180);
        b[7] = 0;
        b[8]  = (uint8_t)(pinc & 0xFF);
        b[9]  = (uint8_t)((pinc >> 8) & 0xFF);
        b[10] = (uint8_t)((pinc >> 16) & 0xFF);
        b[11] = (uint8_t)((pinc >> 24) & 0xFF);
        b[12] = (uint8_t)(APU_GATE_ON | APU_GATE_RST_ENV | ((ctrl & 8) ? APU_GATE_RST_PH : 0));
        b[13] = 23; b[14] = 0; b[15] = 0;
        __apu_write(b, 16);
    } else {
        b[0] = APU_W_PITCH; b[1] = v; b[2] = 0; b[3] = 0;
        b[4] = (uint8_t)(pinc & 0xFF);
        b[5] = (uint8_t)((pinc >> 8) & 0xFF);
        b[6] = (uint8_t)((pinc >> 16) & 0xFF);
        b[7] = (uint8_t)((pinc >> 24) & 0xFF);
        __apu_write(b, 8);

        b[0] = APU_W_PARAM; b[1] = v; b[2] = APU_P_DUTY_SHAPE; b[3] = duty_shape;
        __apu_write(b, 4);

        if (!gate && sid_gate_prev[v]) {
            b[0] = APU_W_GATE; b[1] = v; b[2] = APU_GATE_OFF; b[3] = 0;
            __apu_write(b, 4);
        }
    }
    sid_gate_prev[v] = gate;
}

static void sid_sync_filter_and_master(void) {
    uint8_t *b = cmd_buf;
    uint8_t rf = sid[23];
    uint8_t mv = sid[24];
    uint8_t v, fmode;

    for (v = 0; v < 3; v++) {
        b[0] = APU_W_PARAM; b[1] = v; b[2] = APU_P_FILT_EN; b[3] = (uint8_t)((rf >> v) & 1);
        __apu_write(b, 4);
    }
    b[0] = APU_W_VOL_PAN; b[1] = 2; b[2] = (uint8_t)((mv & 0x80) ? 0 : 180); b[3] = 0;
    __apu_write(b, 4);

    fmode = (mv & 0x10) ? APU_FILT_SVF_LP : (mv & 0x20) ? APU_FILT_SVF_BP : (mv & 0x40) ? APU_FILT_SVF_HP : APU_FILT_LP1_HP1;
    b[0] = APU_W_FILTER;
    b[1] = fmode;
    b[2] = 210;
    b[3] = 250;
    b[4] = (uint8_t)(10 + (((uint16_t)sid[22] * 168u) >> 8));
    b[5] = (uint8_t)(232 - ((rf >> 4) & 0x0F) * 12);
    __apu_write(b, 6);

    b[0] = APU_W_MASTER; b[1] = (uint8_t)((mv & 0x0F) * 17); b[2] = APU_FLAG_SOFTCLIP; b[3] = 0;
    __apu_write(b, 4);
}

static void sid_flush_dirty(void) {
    uint8_t v;
    for (v = 0; v < 3; v++) {
        if (sid_voice_dirty[v]) {
            sid_voice_dirty[v] = 0;
            sid_sync_voice(v);
        }
    }
    if (sid_filt_dirty) {
        sid_filt_dirty = 0;
        sid_sync_filter_and_master();
    }
}

/* =========================================================================
 * VIC-II Renderer (160x200 16-Color 4bpp: Text, MCM, ECM, Bitmap + 8 Sprites)
 * ========================================================================= */
static uint8_t pack_8to4(uint8_t b) {
    uint8_t out = 0;
    if (b & 0xC0) out |= 8;
    if (b & 0x30) out |= 4;
    if (b & 0x0C) out |= 2;
    if (b & 0x03) out |= 1;
    return out;
}

/* Fast ROM Text & ECM renderer using batched FB_OP_GLYPH_RUN */
static void vic_render_rom_text(uint8_t mode, uint16_t scr_base, uint8_t lower_off) {
    uint8_t bg0 = (uint8_t)(vic[0x21] & 0x0F);
    uint8_t spr_en = vic[0x15];
    uint8_t row, col;
    uint8_t run_buf[40];

    for (row = 0; row < 25; row++) {
        uint16_t r_off = (uint16_t)(row * 40);
        uint16_t h = (uint16_t)(0x4264u ^ mode ^ ((uint16_t)bg0 << 4) ^ ((uint16_t)lower_off << 8));
        for (col = 0; col < 40; col++) {
            uint8_t sc = c64_ram[(scr_base + r_off + col) & 0x3FFF];
            uint8_t cc = (uint8_t)(color_ram[r_off + col] & 0x0F);
            h = (uint16_t)(((h << 5) + h) ^ sc ^ ((uint16_t)cc << 8));
        }
        if (!force_redraw && spr_en == 0 && prev_spr_en == 0 && row_hash[row] == h) continue;

        col = 0;
        while (col < 40) {
            uint8_t sc = c64_ram[(scr_base + r_off + col) & 0x3FFF];
            uint8_t fg = (uint8_t)(color_ram[r_off + col] & 0x0F);
            uint8_t bg = bg0;
            uint8_t ch;
            uint8_t run_col = col;
            uint8_t n = 0;
            if (mode == 2) {
                bg = (uint8_t)(vic[0x21 + ((sc >> 6) & 3)] & 0x0F);
                ch = (uint8_t)((sc & 0x3F) + lower_off);
            } else {
                ch = (uint8_t)((sc & 0x7F) + lower_off);
                if (sc & 0x80) { uint8_t t = fg; fg = bg; bg = t; }
            }
            run_buf[n++] = ch;
            col++;
            while (col < 40) {
                uint8_t sc2 = c64_ram[(scr_base + r_off + col) & 0x3FFF];
                uint8_t fg2 = (uint8_t)(color_ram[r_off + col] & 0x0F);
                uint8_t bg2 = bg0;
                uint8_t ch2;
                if (mode == 2) {
                    bg2 = (uint8_t)(vic[0x21 + ((sc2 >> 6) & 3)] & 0x0F);
                    ch2 = (uint8_t)((sc2 & 0x3F) + lower_off);
                } else {
                    ch2 = (uint8_t)((sc2 & 0x7F) + lower_off);
                    if (sc2 & 0x80) { uint8_t t = fg2; fg2 = bg2; bg2 = t; }
                }
                if (fg2 != fg || bg2 != bg) break;
                run_buf[n++] = ch2;
                col++;
            }
            fb_glyph_run(SLOT_FONT, fg, bg, 4, 8, 4, 8, GLYPH_OPAQUE,
                         (int16_t)(run_col << 2), (int16_t)(row << 3), run_buf, n);
        }
        row_hash[row] = h; /* only once the row is drawn: a fuel abort mid-row redraws it next frame */
    }
}

/* Unified Pixel-Row Renderer for Custom RAM Charset (mode=0), MCM Text (1), Hi-Res BM (3), MCM BM (4) */
static void vic_render_pixels(uint8_t mode, uint16_t scr_base, uint16_t chr_base) {
    uint16_t bm_base = (uint16_t)((vic[0x18] & 0x08) ? 0x2000 : 0x0000);
    uint8_t  bg0 = (uint8_t)(vic[0x21] & 0x0F);
    uint8_t  bg1 = (uint8_t)(vic[0x22] & 0x0F);
    uint8_t  bg2 = (uint8_t)(vic[0x23] & 0x0F);
    uint8_t  spr_en = vic[0x15];
    uint8_t  row, col, sl;

    for (row = 0; row < 25; row++) {
        uint16_t r_off = (uint16_t)(row * 40);
        uint16_t bm_row = (uint16_t)(row * 320);
        uint16_t h = (uint16_t)(0xB100u ^ ((uint16_t)mode << 12) ^ bg0 ^ ((uint16_t)bg1 << 4));
        for (col = 0; col < 40; col++) {
            uint8_t sc = c64_ram[(scr_base + r_off + col) & 0x3FFF];
            h = (uint16_t)(((h << 5) + h) ^ sc ^ ((uint16_t)(color_ram[r_off + col] & 0x0F) << 8));
            if (mode >= 3) {
                uint16_t bo = (uint16_t)(bm_base + bm_row + (col << 3));
                h ^= c64_ram[bo & 0x3FFF] ^ c64_ram[(bo + 4) & 0x3FFF];
            }
        }
        if (!force_redraw && spr_en == 0 && prev_spr_en == 0 && row_hash[row] == h) continue;

        fb_rect(0, (int16_t)(row << 3), 160, 8, bg0);
        for (sl = 0; sl < 8; sl++) {
            uint8_t c_idx;
            for (c_idx = 0; c_idx < 16; c_idx++) {
                uint8_t any = 0;
                uint8_t j;
                if (c_idx == bg0) continue;
                for (j = 0; j < 20; j++) plane_bits[j] = 0;
                for (col = 0; col < 40; col++) {
                    uint8_t sc = c64_ram[(scr_base + r_off + col) & 0x3FFF];
                    uint8_t cc = (uint8_t)(color_ram[r_off + col] & 0x0F);
                    uint8_t g  = (mode >= 3)
                        ? c64_ram[(bm_base + bm_row + (col << 3) + sl) & 0x3FFF]
                        : c64_ram[(chr_base + ((uint16_t)sc << 3) + sl) & 0x3FFF];
                    uint8_t nib = 0;
                    if (mode == 4 || (mode == 1 && (cc & 8))) {
                        /* 4-color 2bpp exact 1:1 multicolor (160x200) */
                        uint8_t c1 = (mode == 4) ? (uint8_t)((sc >> 4) & 0x0F) : bg1;
                        uint8_t c2 = (mode == 4) ? (uint8_t)(sc & 0x0F) : bg2;
                        uint8_t c3 = (mode == 4) ? cc : (uint8_t)(cc & 7);
                        uint8_t p;
                        for (p = 0; p < 4; p++) {
                            uint8_t bits = (uint8_t)((g >> (6 - (p << 1))) & 3);
                            uint8_t pc = (bits == 0) ? bg0 : (bits == 1) ? c1 : (bits == 2) ? c2 : c3;
                            if (pc == c_idx) nib |= (uint8_t)(8u >> p);
                        }
                    } else if (mode == 3) {
                        uint8_t fg4 = pack_8to4(g);
                        if (((sc >> 4) & 0x0F) == c_idx) nib |= fg4;
                        if ((sc & 0x0F) == c_idx) nib |= (uint8_t)((~fg4) & 0x0F);
                    } else {
                        if (cc == c_idx) nib = pack_8to4(g);
                    }
                    if (nib) {
                        any = 1;
                        if (col & 1) plane_bits[col >> 1] |= nib;
                        else plane_bits[col >> 1] |= (uint8_t)(nib << 4);
                    }
                }
                if (any) fb_blit_1bpp_row((int16_t)((row << 3) + sl), c_idx);
            }
        }
        row_hash[row] = h; /* only once the row is drawn: a fuel abort mid-row redraws it next frame */
    }
}

/* Fast Sprite-by-Sprite Hardware Sprite Renderer (all 8 sprites + Multicolor + X/Y Expand + HW Collisions) */
static void vic_render_sprites(uint16_t scr_base) {
    uint8_t en = vic[0x15];
    uint8_t mc_mask, xexp_mask, yexp_mask, mc0, mc1, si, s, a, b;
    if (en == 0) return;

    mc_mask = vic[0x1C]; xexp_mask = vic[0x1D]; yexp_mask = vic[0x17];
    mc0 = (uint8_t)(vic[0x25] & 0x0F);
    mc1 = (uint8_t)(vic[0x26] & 0x0F);

    /* Fast O(1) bounding-box sprite-sprite collision check ($D01E) */
    for (a = 0; a < 7; a++) {
        uint8_t ba = (uint8_t)(1u << a);
        int16_t ax, ay, aw, ah;
        if (!(en & ba)) continue;
        ax = (int16_t)((((int16_t)vic[a * 2] | ((vic[0x10] & ba) ? 256 : 0)) - 24) >> 1);
        ay = (int16_t)vic[a * 2 + 1] - 50;
        aw = (xexp_mask & ba) ? 24 : 12;
        ah = (yexp_mask & ba) ? 42 : 21;
        for (b = (uint8_t)(a + 1); b < 8; b++) {
            uint8_t bb = (uint8_t)(1u << b);
            int16_t bx, by, bw, bh;
            if (!(en & bb)) continue;
            bx = (int16_t)((((int16_t)vic[b * 2] | ((vic[0x10] & bb) ? 256 : 0)) - 24) >> 1);
            by = (int16_t)vic[b * 2 + 1] - 50;
            bw = (xexp_mask & bb) ? 24 : 12;
            bh = (yexp_mask & bb) ? 42 : 21;
            if (ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by) {
                vic_spr_spr_col |= (uint8_t)(ba | bb);
            }
        }
    }

    /* Paint sprites back-to-front (7 down to 0 so sprite 0 wins priority) */
    for (si = 0; si < 8; si++) {
        uint8_t bit, is_mc, is_xexp, is_yexp, scol, r;
        int16_t sx, sy0;
        uint16_t ptr_addr;
        s = (uint8_t)(7 - si);
        bit = (uint8_t)(1u << s);
        if (!(en & bit)) continue;

        sx = (int16_t)((((int16_t)vic[s * 2] | ((vic[0x10] & bit) ? 256 : 0)) - 24) >> 1);
        sy0 = (int16_t)vic[s * 2 + 1] - 50;
        is_mc   = (uint8_t)((mc_mask & bit) != 0);
        is_xexp = (uint8_t)((xexp_mask & bit) != 0);
        is_yexp = (uint8_t)((yexp_mask & bit) != 0);
        scol    = (uint8_t)(vic[0x27 + s] & 0x0F);
        ptr_addr = (uint16_t)((uint16_t)c64_ram[(scr_base + 0x03F8 + s) & 0x3FFF] << 6);

        for (r = 0; r < 21; r++) {
            int16_t y = (int16_t)(sy0 + (is_yexp ? (r << 1) : r));
            uint8_t h = is_yexp ? 2 : 1;
            uint8_t b0, b1, b2;
            if (y + h <= 0 || y >= 200) continue;
            b0 = c64_ram[(ptr_addr + r * 3 + 0) & 0x3FFF];
            b1 = c64_ram[(ptr_addr + r * 3 + 1) & 0x3FFF];
            b2 = c64_ram[(ptr_addr + r * 3 + 2) & 0x3FFF];
            if ((b0 | b1 | b2) == 0) continue;

            if (!is_mc && !is_xexp) {
                /* Ultra-fast 1bpp path: pack 24->12 px into 2 bytes -> single 2-glyph blit! */
                uint8_t g2[2];
                g2[0] = (uint8_t)((pack_8to4(b0) << 4) | pack_8to4(b1));
                g2[1] = (uint8_t)(pack_8to4(b2) << 4);
                fb_glyph_run(SLOT_LUT_1B, scol, 0, 8, 1, 8, 1, 0, sx, y, g2, 2);
                if (is_yexp && y + 1 < 200) {
                    fb_glyph_run(SLOT_LUT_1B, scol, 0, 8, 1, 8, 1, 0, sx, (int16_t)(y + 1), g2, 2);
                }
            } else {
                /* Multicolor or X-expanded sprite: emit horizontal color runs */
                uint8_t i = 0;
                uint8_t scale = is_xexp ? 2 : 1;
                while (i < 12) {
                    uint8_t sb = (i < 4) ? b0 : (i < 8) ? b1 : b2;
                    uint8_t pair = (uint8_t)((sb >> (6 - ((i & 3) << 1))) & 3);
                    uint8_t c = 0xFF;
                    if (is_mc) {
                        if (pair == 1) c = mc0;
                        else if (pair == 2) c = scol;
                        else if (pair == 3) c = mc1;
                    } else if (pair != 0) {
                        c = scol;
                    }
                    if (c == 0xFF) { i++; continue; }
                    {
                        uint8_t st = i;
                        i++;
                        while (i < 12) {
                            uint8_t sb2 = (i < 4) ? b0 : (i < 8) ? b1 : b2;
                            uint8_t p2 = (uint8_t)((sb2 >> (6 - ((i & 3) << 1))) & 3);
                            uint8_t c2 = is_mc ? ((p2 == 1) ? mc0 : (p2 == 2) ? scol : (p2 == 3) ? mc1 : 0xFF)
                                               : (p2 ? scol : 0xFF);
                            if (c2 != c) break;
                            i++;
                        }
                        fb_rect((int16_t)(sx + st * scale), y, (uint16_t)((i - st) * scale), h, c);
                    }
                }
            }
        }
    }
}

static void vic_render_frame(void) {
    uint8_t bmm = (uint8_t)((vic[0x11] >> 5) & 1);
    uint8_t ecm = (uint8_t)((vic[0x11] >> 6) & 1);
    uint8_t mcm = (uint8_t)((vic[0x16] >> 4) & 1);
    uint8_t mode = bmm ? (uint8_t)(mcm ? 4 : 3) : ecm ? 2 : mcm ? 1 : 0;
    uint8_t den = (uint8_t)((vic[0x11] >> 4) & 1);
    uint8_t border = (uint8_t)(vic[0x20] & 0x0F);

    if (!den) {
        if (force_redraw || prev_mode_key != (uint8_t)(0x80 | border)) {
            fb_rect(0, 0, 160, 200, border);
            prev_mode_key = (uint8_t)(0x80 | border);
        }
    } else {
        uint16_t scr_base = (uint16_t)((vic[0x18] & 0xF0) << 6);
        uint16_t chr_base = (uint16_t)((vic[0x18] & 0x0E) << 10);
        uint8_t bank = (uint8_t)((~cia2_pra) & 3);
        uint8_t use_rom = (uint8_t)((bank == 0 || bank == 2) && (chr_base == 0x1000 || chr_base == 0x1800));
        uint8_t mkey = (uint8_t)(mode | ((vic[0x18] & 0xFE) ^ (vic[0x21] & 0x0F)));
        if (mkey != prev_mode_key) { force_redraw = 1; prev_mode_key = mkey; }

        if ((mode == 0 || mode == 2) && use_rom) {
            vic_render_rom_text(mode, scr_base, (uint8_t)((chr_base == 0x1800) ? 128 : 0));
        } else {
            vic_render_pixels(mode, scr_base, chr_base);
        }
        vic_render_sprites(scr_base);
        prev_spr_en = vic[0x15];
        force_redraw = 0;
    }

    vm_status[0] = border;
    vm_status[1] = mode;
    vm_status[2] = vic[0x15];
    vm_status[3] = (uint8_t)(sid[24] & 0x0F);
    vm_status[4] = (uint8_t)(frame_cnt & 0xFF);
    vm_status[5] = irq_cnt;
    vm_status[6] = (uint8_t)(vic[0x21] & 0x0F);
    vm_status[7] = 0;
}

/* =========================================================================
 * CIA1 Keyboard Matrix + Joystick + IRQ
 * ========================================================================= */
static uint8_t cia1_read_port_a(void) {
    uint8_t joy2 = (host_io[10] & 2) ? host_io[9] : host_io[8];
    uint8_t out  = (uint8_t)((cia1_pra | (uint8_t)(~cia1_ddra)) & (0xE0 | (joy2 & 0x1F)));
    uint8_t pb_drive = (uint8_t)(cia1_prb | (uint8_t)(~cia1_ddrb));
    if (pb_drive != 0xFF) {
        uint8_t r;
        for (r = 0; r < 8; r++) {
            if (((~host_io[r]) & (~pb_drive)) != 0) out &= (uint8_t)(~(1u << r));
        }
    }
    return out;
}

static uint8_t cia1_read_port_b(void) {
    uint8_t joy1 = (host_io[10] & 2) ? host_io[8] : host_io[9];
    uint8_t out  = (uint8_t)((cia1_prb | (uint8_t)(~cia1_ddrb)) & (0xE0 | (joy1 & 0x1F)));
    uint8_t pa_drive = (uint8_t)(cia1_pra | (uint8_t)(~cia1_ddra));
    uint8_t r;
    for (r = 0; r < 8; r++) {
        if ((pa_drive & (uint8_t)(1u << r)) == 0) out &= host_io[r];
    }
    return out;
}

static uint32_t compute_irq_flags(void) {
    if ((cia1_icr_data & cia1_icr_mask & 0x1F) != 0) return 1u;
    if ((vic_irq_flag & vic_irq_mask & 0x0F) != 0)   return 1u;
    return 0u;
}

/* =========================================================================
 * VM Init & I/O Dispatch ($D000-$DFFF + 60 Hz Tick)
 * ========================================================================= */
static void c64_vm_init(void) {
    uint16_t i;
    if (!(host_io[10] & 4)) {
        for (i = 0; i < 16384; i++) c64_ram[i] = 0;
    }
    c64_ram[0] = 0x2F;
    c64_ram[1] = 0x37;

    for (i = 0; i < 1024; i++) color_ram[i] = 14;
    for (i = 0; i < 25; i++) row_hash[i] = 0xFFFFu;
    for (i = 0; i < 48; i++) vic[i] = 0;
    for (i = 0; i < 32; i++) sid[i] = 0;

    vic[0x11] = 0x1B; vic[0x16] = 0xC8; vic[0x18] = 0x14;
    vic[0x20] = 14; vic[0x21] = 6;
    vic_spr_spr_col = 0; vic_spr_bg_col = 0;
    vic_irq_flag = 0; vic_irq_mask = 0;

    sid[24] = 0x0F;
    sid_gate_prev[0] = sid_gate_prev[1] = sid_gate_prev[2] = 0;
    sid_voice_dirty[0] = sid_voice_dirty[1] = sid_voice_dirty[2] = 0;
    sid_filt_dirty = 1;
    sid_rng = 0xC641541Au;

    cia1_pra = 0xFF; cia1_prb = 0xFF; cia1_ddra = 0xFF; cia1_ddrb = 0x00;
    cia1_ta_latch = (uint16_t)C64_FRAME_CYC; cia1_tb_latch = 0xFFFFu;
    cia1_icr_data = 0; cia1_icr_mask = 0x01; cia1_cra = 0x01; cia1_crb = 0;
    cia1_ta_start = mbox.total_cycles;

    cia2_pra = 0x03; cia2_prb = 0xFF; cia2_ddra = 0x03; cia2_ddrb = 0x00;
    cia2_ta_latch = 0xFFFFu; cia2_icr_data = 0; cia2_icr_mask = 0; cia2_cra = 0;

    for (i = 0; i < 8; i++) { if (host_io[i] == 0) host_io[i] = 0xFF; }
    if (host_io[8] == 0) host_io[8] = 0x1F;
    if (host_io[9] == 0) host_io[9] = 0x1F;

    frame_start_cyc = mbox.total_cycles;
    next_frame_cyc  = mbox.total_cycles + C64_FRAME_CYC;
    frame_cnt = 0; irq_cnt = 0;
    prev_mode_key = 0xFF; prev_spr_en = 0; force_redraw = 1;
    last_ascii_seq = host_io[12]; prev_restore = 0;

    sid_flush_dirty();
    mbox.ctl_flags = 0;
    mbox.next_event_cyc = next_frame_cyc;
}

static void c64_io_read(uint16_t addr) {
    uint8_t val = 0xFF;
    if (addr < 0xD400u) {
        uint8_t reg = (uint8_t)(addr & 0x3Fu);
        if (reg == 0x11 || reg == 0x12) {
            uint16_t rline = (uint16_t)(((mbox.total_cycles - frame_start_cyc) / C64_LINE_CYC) % C64_LINES);
            val = (reg == 0x12) ? (uint8_t)(rline & 0xFF)
                                : (uint8_t)((vic[0x11] & 0x7F) | ((rline & 0x100) ? 0x80 : 0));
        } else if (reg == 0x19) {
            uint8_t f = (uint8_t)(vic_irq_flag & 0x0F);
            if (f & vic_irq_mask) f |= 0x80;
            val = (uint8_t)(f | 0x70);
        } else if (reg == 0x1A) {
            val = (uint8_t)((vic_irq_mask & 0x0F) | 0xF0);
        } else if (reg == 0x1E) { val = vic_spr_spr_col; vic_spr_spr_col = 0; }
        else if (reg == 0x1F)   { val = vic_spr_bg_col;  vic_spr_bg_col = 0; }
        else if (reg <= 0x2E)   { val = (uint8_t)(vic[reg] | ((reg >= 0x20) ? 0xF0 : 0)); }
    } else if (addr < 0xD800u) {
        uint8_t reg = (uint8_t)(addr & 0x1Fu);
        if (reg == 0x1B) {
            sid_rng ^= sid_rng << 13; sid_rng ^= sid_rng >> 17; sid_rng ^= sid_rng << 5;
            val = (uint8_t)((sid_rng ^ mbox.total_cycles) & 0xFF);
        } else if (reg == 0x1C) val = (uint8_t)(sid_gate_prev[2] ? 0xC0 : 0);
        else if (reg < 0x19) val = sid[reg];
    } else if (addr < 0xDC00u) {
        val = (uint8_t)((color_ram[addr & 0x03FFu] & 0x0F) | 0xF0);
    } else if (addr < 0xDD00u) {
        uint8_t reg = (uint8_t)(addr & 0x0Fu);
        if (reg == 0) val = cia1_read_port_a();
        else if (reg == 1) val = cia1_read_port_b();
        else if (reg == 2) val = cia1_ddra;
        else if (reg == 3) val = cia1_ddrb;
        else if (reg == 4 || reg == 5) {
            uint16_t per = cia1_ta_latch ? cia1_ta_latch : 0xFFFFu;
            uint16_t rem = (uint16_t)(per - (uint16_t)((mbox.total_cycles - cia1_ta_start) % per));
            val = (reg == 4) ? (uint8_t)(rem & 0xFF) : (uint8_t)(rem >> 8);
        } else if (reg == 0x0D) {
            val = cia1_icr_data;
            if (cia1_icr_data & cia1_icr_mask & 0x1F) val |= 0x80;
            cia1_icr_data = 0;
        } else if (reg == 0x0E) val = cia1_cra;
        else if (reg == 0x0F) val = cia1_crb;
        else val = 0;
    } else if (addr < 0xDE00u) {
        uint8_t reg = (uint8_t)(addr & 0x0Fu);
        if (reg == 0) val = (uint8_t)(cia2_pra | 0xC0);
        else if (reg == 1) val = cia2_prb;
        else if (reg == 2) val = cia2_ddra;
        else if (reg == 3) val = cia2_ddrb;
        else if (reg == 0x0D) {
            val = cia2_icr_data;
            if (cia2_icr_data & cia2_icr_mask & 0x1F) val |= 0x80;
            cia2_icr_data = 0;
        } else if (reg == 0x0E) val = cia2_cra;
    } else if (addr == 0xDF00u) {
        if (host_io[12] != last_ascii_seq) { last_ascii_seq = host_io[12]; val = host_io[11]; }
        else val = 0;
    } else if (addr == 0xDF01u) {
        val = (uint8_t)(host_io[12] != last_ascii_seq ? 1 : 0);
    }
    mbox.val = val;
    mbox.ctl_flags = compute_irq_flags();
}

static void c64_io_write(uint16_t addr, uint8_t val) {
    if (addr < 0xD400u) {
        uint8_t reg = (uint8_t)(addr & 0x3Fu);
        if (reg == 0x19) vic_irq_flag &= (uint8_t)(~(val & 0x0F));
        else if (reg == 0x1A) vic_irq_mask = (uint8_t)(val & 0x0F);
        else if (reg <= 0x2E && reg != 0x1E && reg != 0x1F) vic[reg] = val;
    } else if (addr < 0xD800u) {
        uint8_t reg = (uint8_t)(addr & 0x1Fu);
        sid[reg] = val;
        if (reg < 7) sid_voice_dirty[0] = 1;
        else if (reg < 14) sid_voice_dirty[1] = 1;
        else if (reg < 21) sid_voice_dirty[2] = 1;
        else if (reg <= 24) sid_filt_dirty = 1;
    } else if (addr < 0xDC00u) {
        color_ram[addr & 0x03FFu] = (uint8_t)(val & 0x0F);
    } else if (addr < 0xDD00u) {
        uint8_t reg = (uint8_t)(addr & 0x0Fu);
        if (reg == 0) cia1_pra = val;
        else if (reg == 1) cia1_prb = val;
        else if (reg == 2) cia1_ddra = val;
        else if (reg == 3) cia1_ddrb = val;
        else if (reg == 4) cia1_ta_latch = (uint16_t)((cia1_ta_latch & 0xFF00u) | val);
        else if (reg == 5) { cia1_ta_latch = (uint16_t)((cia1_ta_latch & 0x00FFu) | ((uint16_t)val << 8)); cia1_ta_start = mbox.total_cycles; }
        else if (reg == 0x0D) {
            if (val & 0x80) cia1_icr_mask |= (uint8_t)(val & 0x1F);
            else cia1_icr_mask &= (uint8_t)(~(val & 0x1F));
        } else if (reg == 0x0E) { cia1_cra = val; if (val & 0x10) cia1_ta_start = mbox.total_cycles; }
        else if (reg == 0x0F) cia1_crb = val;
    } else if (addr < 0xDE00u) {
        uint8_t reg = (uint8_t)(addr & 0x0Fu);
        if (reg == 0) cia2_pra = val;
        else if (reg == 1) cia2_prb = val;
        else if (reg == 2) cia2_ddra = val;
        else if (reg == 3) cia2_ddrb = val;
        else if (reg == 0x0D) {
            if (val & 0x80) cia2_icr_mask |= (uint8_t)(val & 0x1F);
            else cia2_icr_mask &= (uint8_t)(~(val & 0x1F));
        } else if (reg == 0x0E) cia2_cra = val;
    }
    mbox.ctl_flags = compute_irq_flags();
}

static void c64_frame_tick(void) {
    uint32_t nmi = 0;
    frame_cnt++;
    /* Schedule from the previous deadline, not from "now", so frames don't drift; if we are a
     * whole frame or more behind (reset, lost fuel), resync instead of bursting ticks. */
    frame_start_cyc = next_frame_cyc;
    next_frame_cyc += C64_FRAME_CYC;
    if ((int32_t)(mbox.total_cycles - next_frame_cyc) >= 0 ||
        (int32_t)(next_frame_cyc - mbox.total_cycles) > (int32_t)(2ul * C64_FRAME_CYC)) {
        frame_start_cyc = mbox.total_cycles;
        next_frame_cyc  = mbox.total_cycles + C64_FRAME_CYC;
    }
    mbox.next_event_cyc = next_frame_cyc;

    if (host_io[10] & 1) { force_redraw = 1; host_io[10] &= (uint8_t)~1u; }
    {
        uint8_t rst = (uint8_t)((host_io[10] >> 3) & 1);
        if (rst && !prev_restore) nmi = 2u;
        prev_restore = rst;
    }
    if (cia1_cra & 1) { cia1_icr_data |= 0x01; cia1_ta_start = mbox.total_cycles; }
    if (vic_irq_mask & 0x01) vic_irq_flag |= 0x01;

    sid_flush_dirty();
    /* Assert this frame's IRQ/NMI before rendering: if the render runs out of fuel the VM is
     * abandoned and only what is already in the mailbox reaches the CPU. */
    mbox.ctl_flags = compute_irq_flags() | nmi;
    vic_render_frame();

    {
        uint32_t f = compute_irq_flags() | nmi;
        if (f & 1u) irq_cnt++;
        mbox.ctl_flags = f;
    }
    mbox.next_event_cyc = next_frame_cyc;
}

int main(void) {
    uint32_t op = mbox.op;
    if (op == KIND_INIT) c64_vm_init();
    else if (op == KIND_READ) c64_io_read((uint16_t)mbox.addr);
    else if (op == KIND_WRITE) c64_io_write((uint16_t)mbox.addr, (uint8_t)mbox.val);
    else if (op == KIND_TICK) c64_frame_tick();
    return 0;
}
