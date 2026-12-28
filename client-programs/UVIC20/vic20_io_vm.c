/*
 * UVIC20 — Commodore VIC-20 (1980) VIC-I 6560 + 4-Ch Sound + Dual VIA 6522 + Color RAM VM (vmcc)
 *
 * 100% client-side on existing generic UzeNet Coprocessor primitives (ZERO VIC-20 firmware hardcoding!):
 *   - COPROC_CPU_6502 @ 1.022727 MHz NTSC (17,045 cyc/frame, 261 lines * 65 cyc)
 *   - COPROC_CMD_CPU_IO_HOOK (COPROC_IO_HOOK_VM trapping $9000-$9FFF):
 *       * $9000-$900F: VIC-I 6560 (22x23 chars at crisp 7x8 = 154x184 centered in 160x200 with
 *                      authentic 4-sided live $900F border, Upper/Lower PETSCII + custom RAM charsets,
 *                      8x16 double-height mode, Multicolor chars, Reverse screen bit, live raster counter)
 *       * $900A-$900E: VIC-I 4-channel sound (Bass, Alto, Soprano square + 15-bit LFSR Noise,
 *                      4-bit global volume) -> 4 native generic APU voices
 *       * $9110-$911F: VIA1 6522 (P1 Joystick U/D/L/Fire on PA2..5, P2 User-Port Joystick on PB0..4, NMI)
 *       * $9120-$912F: VIA2 6522 (8x8 VIC-20 Keyboard Matrix, P1 Joystick Right on PB7, 60 Hz Timer 1 IRQ)
 *       * $9400-$97FF: 1024-byte 4-bit Color RAM (dynamic $9600 unexpanded / $9400 expanded!)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slot assignments (must match main.c & bench_uvic20.c) */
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
#define APU_W_MASTER     0x09
#define APU_SRC_PULSE    1
#define APU_SRC_LFSR     3
#define APU_GATE_ON      0x01
#define APU_GATE_OFF     0x02
#define APU_FLAG_SOFTCLIP 0x02

/* IO_HOOK_VM mailbox op kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Commodore VIC-20 NTSC: 1.022727 MHz / 60 Hz = 17,045 cycles/frame (261 lines * 65 cyc) */
#define VIC_FRAME_CYC   17045u
#define VIC_LINE_CYC    65u
#define VIC_LINES       261u

/* MUST be first global (offset 4 in SLOT_VM_DATA): 16 KiB base VIC-20 RAM ($0000-$3FFF)
 * Covers $0000-$03FF (1K), $0400-$0FFF (+3K), $1000-$1FFF (4K internal), $2000-$3FFF (+8K)! */
uint8_t vic_ram[16384];

/* 1 KiB VIC-I Color RAM ($9400-$97FF, low 4 bits) */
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
 *   [0..7]  kb_rows[0..7] (8x8 VIC-20 keyboard matrix, active-low, 0xFF=none)
 *   [8]     joy1          (P1 bits 0..4 active-low: U,D,L,R,Fire; 0x1F=neutral)
 *   [9]     joy2          (P2 User-Port bits 0..4 active-low: U,D,L,R,Fire; 0x1F=neutral)
 *   [10]    cfg_flags     (bit0=force_redraw, bit1=expanded_8k_plus, bit2=keep_ram, bit3=restore_nmi)
 *   [11]    ascii_key     (optional direct ASCII for Open KERNAL fast path)
 *   [12]    ascii_seq     (increments on new ASCII key)
 *   [13..23] reserved */
uint8_t host_io[24];

/* VM-written status (8 bytes) */
uint8_t vm_status[8];

/* Per-character-row 16-bit dirty hash (up to 25 rows) */
uint16_t row_hash[25];

/* Scratch command buffer (18 * 4 = 72 B) */
uint32_t cmd_words[18];
#define cmd_buf ((uint8_t *)cmd_words)

/* VIC-I registers ($9000-$900F) */
uint8_t vic[16];
uint8_t snd_on[4];
uint8_t snd_dirty;

/* VIA1 ($9110-$911F) */
uint8_t  via1_orb, via1_ora, via1_ddrb, via1_ddra;
uint16_t via1_t1_latch;
uint8_t  via1_ifr, via1_ier;

/* VIA2 ($9120-$912F) */
uint8_t  via2_orb, via2_ora, via2_ddrb, via2_ddra;
uint16_t via2_t1_latch;
uint8_t  via2_ifr, via2_ier, via2_acr;
uint32_t via2_t1_start;

/* Frame & rendering bookkeeping */
uint32_t frame_start_cyc;
uint32_t next_frame_cyc;
uint32_t frame_cnt;
uint8_t  prev_border;
uint8_t  prev_mode_key;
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
    b[2] = (uint8_t)(x & 0xFF); b[3] = (uint8_t)((x >> 8) & 0xFF);
    b[4] = (uint8_t)(y & 0xFF); b[5] = (uint8_t)((y >> 8) & 0xFF);
    b[6] = (uint8_t)(w & 0xFF); b[7] = (uint8_t)((w >> 8) & 0xFF);
    b[8] = (uint8_t)(h & 0xFF); b[9] = (uint8_t)((h >> 8) & 0xFF);
    __fb_draw(b, 10);
}

static void fb_glyph_run(uint8_t font_slot, uint8_t fg, uint8_t bg,
                         uint8_t gw, uint8_t gh, uint8_t sx, uint8_t gbytes,
                         uint8_t flags, int16_t x, int16_t y,
                         uint8_t *chars, uint8_t count) {
    uint8_t *b = cmd_buf;
    uint8_t i;
    if (count == 0) return;
    if (count > 24) count = 24;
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
    b[10] = (uint8_t)(x & 0xFF); b[11] = (uint8_t)((x >> 8) & 0xFF);
    b[12] = (uint8_t)(y & 0xFF); b[13] = (uint8_t)((y >> 8) & 0xFF);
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
 * VIC-I 4-Channel Sound ($900A-$900E) -> 4 Generic APU Voices
 *   Ch 0 ($900A): Bass    f =  7,990 / (128 - n) Hz
 *   Ch 1 ($900B): Alto    f = 15,980 / (128 - n) Hz
 *   Ch 2 ($900C): Soprano f = 31,960 / (128 - n) Hz
 *   Ch 3 ($900D): Noise   f = 15-bit LFSR
 * ========================================================================= */
static void vic_sync_sound(void) {
    uint8_t *b = cmd_buf;
    uint8_t ch;
    uint8_t vol = (uint8_t)(vic[0x0E] & 0x0F);

    b[0] = APU_W_MASTER;
    b[1] = (uint8_t)(vol * 17);
    b[2] = APU_FLAG_SOFTCLIP;
    b[3] = 0;
    __apu_write(b, 4);

    for (ch = 0; ch < 4; ch++) {
        uint8_t reg = vic[0x0A + ch];
        uint8_t en = (uint8_t)((reg & 0x80) != 0 && vol > 0);
        if (!en) {
            if (snd_on[ch]) {
                b[0] = APU_W_GATE; b[1] = ch; b[2] = APU_GATE_OFF; b[3] = 0;
                __apu_write(b, 4);
                snd_on[ch] = 0;
            }
            continue;
        }
        {
            uint32_t div = (uint32_t)(128 - (reg & 0x7F));
            uint32_t pinc;
            if (div < 2) div = 2;
            pinc = 2181062000u / div;
            if (ch == 1 || ch == 3) pinc = pinc << 1;
            else if (ch == 2) pinc = pinc << 2;

            if (!snd_on[ch]) {
                b[0] = APU_W_TRIGGER;
                b[1] = ch;
                b[2] = (uint8_t)((ch == 3) ? APU_SRC_LFSR : APU_SRC_PULSE);
                b[3] = 128; /* 50% square duty */
                b[4] = 0; b[5] = 0;
                b[6] = 140; /* balanced 4-ch mix */
                b[7] = 0;
                b[8]  = (uint8_t)(pinc & 0xFF);
                b[9]  = (uint8_t)((pinc >> 8) & 0xFF);
                b[10] = (uint8_t)((pinc >> 16) & 0xFF);
                b[11] = (uint8_t)((pinc >> 24) & 0xFF);
                b[12] = APU_GATE_ON;
                b[13] = 15; /* 15-bit LFSR noise */
                b[14] = 0; b[15] = 0;
                __apu_write(b, 16);
                snd_on[ch] = 1;
            } else {
                b[0] = APU_W_PITCH; b[1] = ch; b[2] = 0; b[3] = 0;
                b[4] = (uint8_t)(pinc & 0xFF);
                b[5] = (uint8_t)((pinc >> 8) & 0xFF);
                b[6] = (uint8_t)((pinc >> 16) & 0xFF);
                b[7] = (uint8_t)((pinc >> 24) & 0xFF);
                __apu_write(b, 8);
            }
        }
    }
}

/* =========================================================================
 * VIC-I 6560 Renderer: Crisp 22x23 @ 7x8 (154x184) + Live 4-Sided Border
 *   Supports Upper/Lower PETSCII ROM, Custom RAM Charsets, 8x16 Tall Chars,
 *   Multicolor Characters (Color RAM bit 3), and Reverse Screen Bit ($900F b3)
 * ========================================================================= */
static void vic_draw_border(uint8_t bcol, int16_t x0, int16_t y0, uint16_t aw, uint16_t ah) {
    if (y0 > 0) fb_rect(0, 0, 160, (uint16_t)y0, bcol);
    if (y0 + (int16_t)ah < 200) fb_rect(0, (int16_t)(y0 + (int16_t)ah), 160, (uint16_t)(200 - y0 - (int16_t)ah), bcol);
    if (x0 > 0) fb_rect(0, y0, (uint16_t)x0, ah, bcol);
    if (x0 + (int16_t)aw < 160) fb_rect((int16_t)(x0 + (int16_t)aw), y0, (uint16_t)(160 - x0 - (int16_t)aw), ah, bcol);
}

static void vic_set_bit(int16_t px) {
    if (px >= 0 && px < 160) {
        plane_bits[px >> 3] |= (uint8_t)(0x80u >> (px & 7));
    }
}

static void vic_render_frame(void) {
    uint8_t cols = (uint8_t)(vic[2] & 0x7F);
    uint8_t rows = (uint8_t)((vic[3] >> 1) & 0x3F);
    uint8_t tall = (uint8_t)(vic[3] & 1);
    uint8_t ch_h = tall ? 16 : 8;
    uint8_t bcol = (uint8_t)(vic[0x0F] & 0x07);
    uint8_t bg   = (uint8_t)((vic[0x0F] >> 4) & 0x0F);
    uint8_t rev_scr = (uint8_t)((vic[0x0F] & 0x08) == 0); /* bit3=0 => global reverse! */
    uint8_t aux  = (uint8_t)((vic[0x0E] >> 4) & 0x0F);
    uint8_t cbits = (uint8_t)(vic[5] & 0x0F);
    uint16_t scr_base, col_base, chr_ram_base;
    uint8_t use_rom_font, lower_off;
    uint16_t aw, ah;
    int16_t x0, y0;
    uint8_t r, c;
    uint8_t run_buf[24];

    if (cols == 0) cols = 22;
    if (cols > 22) cols = 22;
    if (rows == 0) rows = 23;
    if (tall && rows > 12) rows = 12;
    else if (rows > 25) rows = 25;

    /* Screen RAM base in VIC 14-bit space: bit 13 (vic[5] bit 7)=1 -> internal RAM $0000-$1FFF */
    scr_base = (uint16_t)((((uint16_t)(vic[5] & 0x70) << 6) | ((uint16_t)(vic[2] & 0x80) << 2)) & 0x1FFFu);
    col_base = (uint16_t)((vic[2] & 0x80) ? 0x0200u : 0x0000u);

    /* Charset: cbits 0..3 = ROM ($8000 upper, $8800 lower); 8..15 = RAM ($0000..$1C00) */
    use_rom_font = (uint8_t)(cbits < 8 && !tall);
    lower_off = (uint8_t)((cbits == 2 || cbits == 3) ? 128 : 0);
    chr_ram_base = (uint16_t)((cbits & 7) << 10);

    aw = (uint16_t)(cols * 7);
    ah = (uint16_t)(rows * ch_h);
    x0 = (int16_t)((160 - (int16_t)aw) >> 1);
    y0 = (int16_t)((200 - (int16_t)ah) >> 1);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;

    {
        uint8_t mkey = (uint8_t)((cols ^ (rows << 3) ^ (tall << 7) ^ vic[5] ^ vic[0x0F] ^ (aux << 4)));
        if (mkey != prev_mode_key) { force_redraw = 1; prev_mode_key = mkey; }
    }
    if (force_redraw || bcol != prev_border) {
        vic_draw_border(bcol, x0, y0, aw, ah);
        prev_border = bcol;
    }

    for (r = 0; r < rows; r++) {
        uint16_t roff = (uint16_t)(r * cols);
        uint16_t h = (uint16_t)(0x2065u ^ bg ^ ((uint16_t)bcol << 4) ^ ((uint16_t)aux << 8) ^ ((uint16_t)cbits << 12) ^ rev_scr);
        uint8_t has_mcm = 0;
        for (c = 0; c < cols; c++) {
            uint8_t sc = vic_ram[(scr_base + roff + c) & 0x3FFF];
            uint8_t cc = (uint8_t)(color_ram[(col_base + roff + c) & 0x03FF] & 0x0F);
            if (cc & 8) has_mcm = 1;
            h = (uint16_t)(((h << 5) + h) ^ sc ^ ((uint16_t)cc << 8));
        }
        if (!force_redraw && row_hash[r] == h) continue;

        if (use_rom_font && !has_mcm) {
            /* Ultra-fast batched 7x8 ROM text via FB_OP_GLYPH_RUN! */
            c = 0;
            while (c < cols) {
                uint8_t sc = vic_ram[(scr_base + roff + c) & 0x3FFF];
                uint8_t fg = (uint8_t)(color_ram[(col_base + roff + c) & 0x03FF] & 0x07);
                uint8_t bg_c = bg;
                uint8_t rev = (uint8_t)(((sc & 0x80) != 0) ^ rev_scr);
                uint8_t run_c = c;
                uint8_t n = 0;
                if (rev) { uint8_t t = fg; fg = bg_c; bg_c = t; }
                run_buf[n++] = (uint8_t)((sc & 0x7F) + lower_off);
                c++;
                while (c < cols) {
                    uint8_t sc2 = vic_ram[(scr_base + roff + c) & 0x3FFF];
                    uint8_t fg2 = (uint8_t)(color_ram[(col_base + roff + c) & 0x03FF] & 0x07);
                    uint8_t bg2 = bg;
                    uint8_t rev2 = (uint8_t)(((sc2 & 0x80) != 0) ^ rev_scr);
                    if (rev2) { uint8_t t = fg2; fg2 = bg2; bg2 = t; }
                    if (fg2 != fg || bg2 != bg_c) break;
                    run_buf[n++] = (uint8_t)((sc2 & 0x7F) + lower_off);
                    c++;
                }
                fb_glyph_run(SLOT_FONT, fg, bg_c, 7, 8, 7, 8, GLYPH_OPAQUE,
                             (int16_t)(x0 + run_c * 7), (int16_t)(y0 + r * 8), run_buf, n);
            }
        } else {
            /* Custom RAM charset, 8x16 tall mode, or Multicolor row (Color RAM bit 3)! */
            uint8_t sl;
            int16_t ry = (int16_t)(y0 + r * ch_h);
            fb_rect(x0, ry, aw, ch_h, bg);
            for (sl = 0; sl < ch_h; sl++) {
                uint8_t c_idx;
                uint16_t used = 0;
                for (c = 0; c < cols; c++) {
                    uint8_t cc = (uint8_t)(color_ram[(col_base + roff + c) & 0x03FF] & 0x0F);
                    used |= (uint16_t)(1u << (cc & 7));
                    if (cc & 8) used |= (uint16_t)((1u << bcol) | (1u << aux));
                }
                for (c_idx = 0; c_idx < 16; c_idx++) {
                    uint8_t any = 0;
                    uint8_t j;
                    if (c_idx == bg || !(used & (uint16_t)(1u << c_idx))) continue;
                    for (j = 0; j < 20; j++) plane_bits[j] = 0;
                    for (c = 0; c < cols; c++) {
                        uint8_t sc = vic_ram[(scr_base + roff + c) & 0x3FFF];
                        uint8_t cc = (uint8_t)(color_ram[(col_base + roff + c) & 0x03FF] & 0x0F);
                        uint8_t fg = (uint8_t)(cc & 7);
                        uint16_t gaddr = (uint16_t)((chr_ram_base + ((uint16_t)sc * ch_h) + sl) & 0x3FFF);
                        uint8_t g = (cbits >= 8) ? vic_ram[gaddr] : 0xFF;
                        int16_t cx = (int16_t)(x0 + c * 7);
                        if (cc & 8) {
                            /* Multicolor: 4 double-wide pixels (2+2+2+1 = 7 px) */
                            uint8_t p;
                            for (p = 0; p < 4; p++) {
                                uint8_t bits = (uint8_t)((g >> (6 - (p << 1))) & 3);
                                uint8_t pc = (bits == 0) ? bg : (bits == 1) ? bcol : (bits == 2) ? fg : aux;
                                if (pc == c_idx) {
                                    any = 1;
                                    vic_set_bit((int16_t)(cx + p * 2));
                                    if (p < 3) vic_set_bit((int16_t)(cx + p * 2 + 1));
                                }
                            }
                        } else if (fg == c_idx) {
                            uint8_t b;
                            if (rev_scr) g = (uint8_t)(~g);
                            for (b = 0; b < 7; b++) {
                                if (g & (uint8_t)(0x80u >> b)) {
                                    any = 1;
                                    vic_set_bit((int16_t)(cx + b));
                                }
                            }
                        }
                    }
                    if (any) fb_blit_1bpp_row((int16_t)(ry + sl), c_idx);
                }
            }
        }
        row_hash[r] = h; /* only once the row is drawn: a fuel abort mid-row redraws it next frame */
    }
    force_redraw = 0;

    vm_status[0] = bcol;
    vm_status[1] = bg;
    vm_status[2] = (uint8_t)(vic[0x0E] & 0x0F);
    vm_status[3] = (uint8_t)(frame_cnt & 0xFF);
    vm_status[4] = irq_cnt;
    vm_status[5] = cols;
    vm_status[6] = rows;
    vm_status[7] = 0;
}

/* =========================================================================
 * VIA1 ($9110) & VIA2 ($9120) — Authentic VIC-20 Joystick & Keyboard Matrix
 * ========================================================================= */
static uint8_t via1_read_pa(void) {
    /* VIC-20 P1 Joystick: bit2=Up, bit3=Down, bit4=Left, bit5=Fire (active-low!) */
    uint8_t j1 = host_io[8];
    uint8_t pa = 0xFF;
    if (!(j1 & 0x01)) pa &= (uint8_t)~0x04u; /* Up */
    if (!(j1 & 0x02)) pa &= (uint8_t)~0x08u; /* Down */
    if (!(j1 & 0x04)) pa &= (uint8_t)~0x10u; /* Left */
    if (!(j1 & 0x10)) pa &= (uint8_t)~0x20u; /* Fire */
    return (uint8_t)((via1_ora & via1_ddra) | (pa & (uint8_t)~via1_ddra));
}

static uint8_t via1_read_pb(void) {
    /* User-Port P2 Joystick: bits 0..4 active-low (U,D,L,R,Fire) */
    uint8_t pb = (uint8_t)(0xE0u | (host_io[9] & 0x1Fu));
    return (uint8_t)((via1_orb & via1_ddrb) | (pb & (uint8_t)~via1_ddrb));
}

static uint8_t via2_read_pb(void) {
    /* VIA2 Port B: Keyboard columns + bit7 = P1 Joystick Right (active-low!) */
    uint8_t out = 0xFF;
    uint8_t pa_drive = (uint8_t)(via2_ora | (uint8_t)~via2_ddra);
    uint8_t r;
    for (r = 0; r < 8; r++) {
        if ((pa_drive & (uint8_t)(1u << r)) == 0) out &= host_io[r];
    }
    if (!(host_io[8] & 0x08)) out &= (uint8_t)~0x80u; /* Joy1 Right -> PB7! */
    return (uint8_t)((via2_orb & via2_ddrb) | (out & (uint8_t)~via2_ddrb));
}

static uint8_t via2_read_pa(void) {
    /* VIA2 Port A: Keyboard rows (bidirectional scan) */
    uint8_t out = 0xFF;
    uint8_t pb_drive = (uint8_t)(via2_orb | (uint8_t)~via2_ddrb);
    if (pb_drive != 0xFF) {
        uint8_t r;
        for (r = 0; r < 8; r++) {
            if (((~host_io[r]) & (~pb_drive)) != 0) out &= (uint8_t)~(1u << r);
        }
    }
    return (uint8_t)((via2_ora & via2_ddra) | (out & (uint8_t)~via2_ddra));
}

static uint32_t compute_irq_flags(void) {
    return ((via2_ifr & via2_ier & 0x7F) != 0) ? 1u : 0u;
}

/* =========================================================================
 * VM Init & I/O Dispatch ($9000-$9FFF + 60 Hz Frame Tick)
 * ========================================================================= */
static void vic20_vm_init(void) {
    uint16_t i;
    uint8_t expanded = (uint8_t)((host_io[10] & 2) != 0);
    if (!(host_io[10] & 4)) {
        for (i = 0; i < 16384; i++) vic_ram[i] = 0;
    }
    for (i = 0; i < 1024; i++) color_ram[i] = 6; /* Authentic VIC-20 Blue text */
    for (i = 0; i < 25; i++) row_hash[i] = 0xFFFFu;
    for (i = 0; i < 16; i++) vic[i] = 0;

    /* Default VIC-I power-on state (22x23, Cyan border=3, White bg=1, Normal video) */
    vic[0] = 0x05; vic[1] = 0x19;
    vic[2] = expanded ? 0x16 : 0x96; /* 22 cols; bit7=1 ($1E00/$9600) unexp, bit7=0 ($1000/$9400) exp */
    vic[3] = 0x2E;                   /* 23 rows, 8x8 chars */
    vic[5] = expanded ? 0xC0 : 0xF0; /* Screen=$1000 exp / $1E00 unexp, CharROM=$8000 */
    vic[0x0E] = 0x0F;                /* Vol=15, Aux=0 */
    vic[0x0F] = 0x1B;                /* Bg=White(1), Normal(bit3=1), Border=Cyan(3) */

    snd_on[0] = snd_on[1] = snd_on[2] = snd_on[3] = 0;
    snd_dirty = 1;

    via1_orb = 0xFF; via1_ora = 0xFF; via1_ddrb = 0; via1_ddra = 0;
    via1_t1_latch = 0xFFFFu; via1_ifr = 0; via1_ier = 0;

    via2_orb = 0xFF; via2_ora = 0xFF; via2_ddrb = 0xFF; via2_ddra = 0x00;
    via2_t1_latch = (uint16_t)VIC_FRAME_CYC;
    via2_ifr = 0; via2_ier = 0x40; /* Timer 1 IRQ enabled */
    via2_acr = 0x40;               /* Timer 1 free-running */
    via2_t1_start = mbox.total_cycles;

    for (i = 0; i < 8; i++) { if (host_io[i] == 0) host_io[i] = 0xFF; }
    if (host_io[8] == 0) host_io[8] = 0x1F;
    if (host_io[9] == 0) host_io[9] = 0x1F;

    frame_start_cyc = mbox.total_cycles;
    next_frame_cyc  = mbox.total_cycles + VIC_FRAME_CYC;
    frame_cnt = 0; irq_cnt = 0;
    prev_border = 0xFF; prev_mode_key = 0xFF; force_redraw = 1;
    last_ascii_seq = host_io[12]; prev_restore = 0;

    vic_sync_sound();
    mbox.ctl_flags = 0;
    mbox.next_event_cyc = next_frame_cyc;
}

static void vic20_io_read(uint16_t addr) {
    uint8_t val = 0xFF;
    if (addr < 0x9100u) {
        /* VIC-I ($9000-$900F) */
        uint8_t reg = (uint8_t)(addr & 0x0Fu);
        if (reg == 3 || reg == 4) {
            uint16_t rline = (uint16_t)(((mbox.total_cycles - frame_start_cyc) / VIC_LINE_CYC) % VIC_LINES);
            val = (reg == 4) ? (uint8_t)(rline >> 1) : (uint8_t)((vic[3] & 0x7F) | ((rline & 1) ? 0x80 : 0));
        } else {
            val = vic[reg];
        }
    } else if (addr >= 0x9110u && addr < 0x9120u) {
        /* VIA1 ($9110-$911F) */
        uint8_t reg = (uint8_t)(addr & 0x0Fu);
        if (reg == 0) val = via1_read_pb();
        else if (reg == 1 || reg == 15) val = via1_read_pa();
        else if (reg == 2) val = via1_ddrb;
        else if (reg == 3) val = via1_ddra;
        else if (reg == 13) val = (uint8_t)(via1_ifr | ((via1_ifr & via1_ier & 0x7F) ? 0x80 : 0));
        else if (reg == 14) val = (uint8_t)(via1_ier | 0x80);
        else val = 0;
    } else if (addr >= 0x9120u && addr < 0x9130u) {
        /* VIA2 ($9120-$912F) */
        uint8_t reg = (uint8_t)(addr & 0x0Fu);
        if (reg == 0) val = via2_read_pb();
        else if (reg == 1 || reg == 15) val = via2_read_pa();
        else if (reg == 2) val = via2_ddrb;
        else if (reg == 3) val = via2_ddra;
        else if (reg == 4 || reg == 5) {
            uint16_t per = via2_t1_latch ? via2_t1_latch : 0xFFFFu;
            uint16_t rem = (uint16_t)(per - (uint16_t)((mbox.total_cycles - via2_t1_start) % per));
            if (reg == 4) { via2_ifr &= (uint8_t)~0x40u; val = (uint8_t)(rem & 0xFF); }
            else val = (uint8_t)(rem >> 8);
        } else if (reg == 11) val = via2_acr;
        else if (reg == 13) val = (uint8_t)(via2_ifr | ((via2_ifr & via2_ier & 0x7F) ? 0x80 : 0));
        else if (reg == 14) val = (uint8_t)(via2_ier | 0x80);
        else val = 0;
    } else if (addr >= 0x9400u && addr < 0x9800u) {
        val = (uint8_t)((color_ram[addr & 0x03FFu] & 0x0F) | 0xF0);
    } else if (addr == 0x9F00u) {
        /* Direct ASCII queue for Open KERNAL fast path */
        if (host_io[12] != last_ascii_seq) { last_ascii_seq = host_io[12]; val = host_io[11]; }
        else val = 0;
    } else if (addr == 0x9F01u) {
        val = (uint8_t)(host_io[10] & 2 ? 1 : 0); /* 1 if +8K/+24K expanded */
    }
    mbox.val = val;
    mbox.ctl_flags = compute_irq_flags();
}

static void vic20_io_write(uint16_t addr, uint8_t val) {
    if (addr < 0x9100u) {
        uint8_t reg = (uint8_t)(addr & 0x0Fu);
        vic[reg] = val;
        if (reg >= 0x0A && reg <= 0x0E) snd_dirty = 1;
    } else if (addr >= 0x9110u && addr < 0x9120u) {
        uint8_t reg = (uint8_t)(addr & 0x0Fu);
        if (reg == 0) via1_orb = val;
        else if (reg == 1 || reg == 15) via1_ora = val;
        else if (reg == 2) via1_ddrb = val;
        else if (reg == 3) via1_ddra = val;
        else if (reg == 13) via1_ifr &= (uint8_t)~(val & 0x7F);
        else if (reg == 14) { if (val & 0x80) via1_ier |= (uint8_t)(val & 0x7F); else via1_ier &= (uint8_t)~(val & 0x7F); }
    } else if (addr >= 0x9120u && addr < 0x9130u) {
        uint8_t reg = (uint8_t)(addr & 0x0Fu);
        if (reg == 0) via2_orb = val;
        else if (reg == 1 || reg == 15) via2_ora = val;
        else if (reg == 2) via2_ddrb = val;
        else if (reg == 3) via2_ddra = val;
        else if (reg == 4 || reg == 6) via2_t1_latch = (uint16_t)((via2_t1_latch & 0xFF00u) | val);
        else if (reg == 5 || reg == 7) {
            via2_t1_latch = (uint16_t)((via2_t1_latch & 0x00FFu) | ((uint16_t)val << 8));
            if (reg == 5) { via2_t1_start = mbox.total_cycles; via2_ifr &= (uint8_t)~0x40u; }
        } else if (reg == 11) via2_acr = val;
        else if (reg == 13) via2_ifr &= (uint8_t)~(val & 0x7F);
        else if (reg == 14) { if (val & 0x80) via2_ier |= (uint8_t)(val & 0x7F); else via2_ier &= (uint8_t)~(val & 0x7F); }
    } else if (addr >= 0x9400u && addr < 0x9800u) {
        color_ram[addr & 0x03FFu] = (uint8_t)(val & 0x0F);
    }
    mbox.ctl_flags = compute_irq_flags();
}

static void vic20_frame_tick(void) {
    uint32_t nmi = 0;
    frame_cnt++;
    /* Schedule from the previous deadline, not from "now", so frames don't drift; if we are a
     * whole frame or more behind (reset, lost fuel), resync instead of bursting ticks. */
    frame_start_cyc = next_frame_cyc;
    next_frame_cyc += VIC_FRAME_CYC;
    if ((int32_t)(mbox.total_cycles - next_frame_cyc) >= 0 ||
        (int32_t)(next_frame_cyc - mbox.total_cycles) > (int32_t)(2ul * VIC_FRAME_CYC)) {
        frame_start_cyc = mbox.total_cycles;
        next_frame_cyc  = mbox.total_cycles + VIC_FRAME_CYC;
    }
    mbox.next_event_cyc = next_frame_cyc;

    if (host_io[10] & 1) { force_redraw = 1; host_io[10] &= (uint8_t)~1u; }
    {
        uint8_t rst = (uint8_t)((host_io[10] >> 3) & 1);
        if (rst && !prev_restore) nmi = 2u;
        prev_restore = rst;
    }

    /* Fire VIA2 60 Hz Timer 1 IRQ */
    via2_ifr |= 0x40;
    via2_t1_start = mbox.total_cycles;

    if (snd_dirty) {
        snd_dirty = 0;
        vic_sync_sound();
    }
    /* Assert this frame's IRQ/NMI before rendering: if the render runs out of fuel the VM is
     * abandoned and only what is already in the mailbox reaches the CPU. */
    mbox.ctl_flags = compute_irq_flags() | nmi;
    vic_render_frame();

    {
        uint32_t f = compute_irq_flags() | nmi;
        if (f & 1u) irq_cnt++;
        mbox.ctl_flags = f;
    }
}

int main(void) {
    uint32_t op = mbox.op;
    if (op == KIND_INIT) vic20_vm_init();
    else if (op == KIND_READ) vic20_io_read((uint16_t)mbox.addr);
    else if (op == KIND_WRITE) vic20_io_write((uint16_t)mbox.addr, (uint8_t)mbox.val);
    else if (op == KIND_TICK) vic20_frame_tick();
    return 0;
}
