/*
 * UCoCo — TRS-80 Color Computer 1/2 (1980) PIA0 + PIA1 + MC6883 SAM + MC6847 VDG VM (vmcc)
 *
 * 100% client-side on existing generic UzeNet Coprocessor primitives (ZERO firmware changes!):
 *   - COPROC_CPU_6809 + COPROC_CMD_CPU_MEM_MAP + COPROC_CMD_CPU_IO_HOOK (io_lo=0xFF00, io_hi=0xFFFF)
 *   - COPROC_FB_OP_GLYPH_RUN + COPROC_FB_OP_RECT + COPROC_FB_OP_BLIT_COPY (160x192 4bpp GPU)
 *   - COPROC_APU_W_PIN_EDGE (cycle-accurate 6-bit DAC & 1-bit speaker @ 894,886 Hz!)
 *   - Generic IO_HOOK_VM idle-poll fast-forward (ctl_flags bit 3)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slot assignments (must match main.c & bench_ucoco.c) */
#define SLOT_VM_DATA   0
#define SLOT_VM_CODE   1
#define SLOT_FONT      2
#define SLOT_LUT_C1    3
#define SLOT_LUT_C2    4
#define SLOT_LUT_C3    5
#define SLOT_LUT_1B    6

/* Generic GPU opcodes */
#define FB_OP_CLEAR     0x01
#define FB_OP_RECT      0x02
#define FB_OP_BLIT_COPY 0x0C
#define FB_OP_GLYPH_RUN 0x0F
#define GLYPH_OPAQUE    0x01

/* Generic APU write opcodes */
#define APU_W_PIN_EDGE  0x0D

/* IO_HOOK_VM mailbox op kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* CoCo 0.894886 MHz NTSC -> 14,917 cycles per 60 Hz VSync frame */
#define COCO_FRAME_CYC  14917u

/* Authentic 16-color CoCo MC6847 palette indices (matches videoMode2600.c) */
#define C_BLACK    0
#define C_GREEN    1
#define C_YELLOW   2
#define C_BLUE     3
#define C_RED      4
#define C_BUFF     5
#define C_CYAN     6
#define C_MAGENTA  7
#define C_ORANGE   8
#define C_DGREEN   9
#define C_DORANGE 10
#define C_ARTBLUE 11

/* MUST be first global: 16 KiB CoCo RAM ($0000-$3FFF, mirrored $4000-$7FFF)
 * Mapped directly into 6809 CPU_MEM_MAP so VM reads display RAM at zero cost! */
uint8_t coco_ram[16384];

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

/* Host-written inputs (16 bytes, uploaded by AVR once per frame):
 *   [0..7]  CoCo 7x8 keyboard matrix columns (active-low bits 0..6; 0x7F = released)
 *   [8]     P1 (Right) Joystick X (0..63, center 31)
 *   [9]     P1 (Right) Joystick Y (0..63, center 31)
 *   [10]    P2 (Left)  Joystick X (0..63, center 31)
 *   [11]    P2 (Left)  Joystick Y (0..63, center 31)
 *   [12]    Joystick Fire buttons (active-low: bit0=P1 fire -> PA0, bit1=P2 fire -> PA1)
 *   [13]    Config: bit0=force_redraw, bit1=artifact_swap, bit2=rg6_mono, bit3=cart_present
 *   [14..15] reserved */
uint8_t host_io[16];

/* VM-written status (8 bytes, read by AVR once per frame):
 *   [0] frame_seq
 *   [1] vdg_mode ((pia1_orb >> 3) & 0x1F)
 *   [2] dirty_y0 (0..192, 192=clean)
 *   [3] dirty_y1 (0..191)
 *   [4] dirty_strips (6-bit mask for 6x32-line strips 0..5)
 *   [5] sam_f (0..127)
 *   [6] dac_active
 *   [7] sam_v (0..7) */
uint8_t vm_status[8];

/* 16-byte 6809 hardware vector table ($FFF0-$FFFF -> redirected from BASIC ROM $BFF0-$BFFF) */
uint8_t vec_table[16];

/* Per-row 16-bit hash for dirty-only MC6847 VDG GPU rendering */
uint16_t row_hash[192];

/* Scratch command buffer for __fb_draw() and __apu_write() (+1 offset aligns payload[15] to 4B!) */
uint8_t cmd_buf[68];

/* PIA0 ($FF00-$FF03) & PIA1 ($FF20-$FF23) registers */
uint8_t pia0_ora, pia0_ddra, pia0_cra;
uint8_t pia0_orb, pia0_ddrb, pia0_crb;
uint8_t pia1_ora, pia1_ddra, pia1_cra;
uint8_t pia1_orb, pia1_ddrb, pia1_crb;

/* MC6883 SAM state */
uint8_t  sam_v;         /* V0..V2 (0..7) */
uint8_t  sam_f;         /* F0..F6 (0..127), display base = (sam_f << 9) & 0x3E00 */
uint8_t  sam_r;         /* R0..R1 CPU speed bits */

/* Rendering & timing state */
uint8_t  prev_vdg_key;
uint8_t  prev_sam_f;
uint8_t  prev_cfg_bits;
uint8_t  force_redraw;
uint8_t  frame_seq;
uint8_t  last_dac_val;
uint8_t  last_spk_bit;
uint8_t  dac_quiet_frames;
uint8_t  poll_cnt;
uint32_t next_tick_cyc;

static void wr16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

static void emit_pin_edge(int level, uint32_t cyc) {
    cmd_buf[0] = APU_W_PIN_EDGE;
    cmd_buf[1] = (uint8_t)(level & 0xFF);
    cmd_buf[2] = 0;
    cmd_buf[3] = 0;
    wr32(&cmd_buf[4], cyc);
    __apu_write(cmd_buf, 8);
}

static void draw_rect(int x, int y, int w, int h, int col) {
    cmd_buf[0] = FB_OP_RECT;
    cmd_buf[1] = (uint8_t)col;
    wr16(&cmd_buf[2], (uint16_t)x);
    wr16(&cmd_buf[4], (uint16_t)y);
    wr16(&cmd_buf[6], (uint16_t)w);
    wr16(&cmd_buf[8], (uint16_t)h);
    __fb_draw(cmd_buf, 10);
}

static void draw_blit_row(int sy, int dy) {
    cmd_buf[0] = FB_OP_BLIT_COPY;
    cmd_buf[1] = 0;
    wr16(&cmd_buf[2], 16);
    wr16(&cmd_buf[4], (uint16_t)sy);
    wr16(&cmd_buf[6], 16);
    wr16(&cmd_buf[8], (uint16_t)dy);
    wr16(&cmd_buf[10], 128);
    wr16(&cmd_buf[12], 1);
    __fb_draw(cmd_buf, 14);
}

static uint16_t hash_row(int off, int n) {
    uint32_t h = 0x5A3C91E7u;
    uint32_t *wp = (uint32_t *)&coco_ram[off & 0x3FFCu];
    if (n == 32) {
        h = (h * 33u) ^ wp[0];
        h = (h * 33u) ^ wp[1];
        h = (h * 33u) ^ wp[2];
        h = (h * 33u) ^ wp[3];
        h = (h * 33u) ^ wp[4];
        h = (h * 33u) ^ wp[5];
        h = (h * 33u) ^ wp[6];
        h = (h * 33u) ^ wp[7];
    } else {
        h = (h * 33u) ^ wp[0];
        h = (h * 33u) ^ wp[1];
        h = (h * 33u) ^ wp[2];
        h = (h * 33u) ^ wp[3];
    }
    h ^= (h >> 16);
    return (uint16_t)(h & 0xFFFFu);
}

/* 4-color 2bpp row (32 bytes = 128 px centered at x=16) via 3 GPU GLYPH_RUN passes */
static void draw_c4_row(int y, int ram_off, int c0, int c1, int c2, int c3) {
    uint8_t *cb = &cmd_buf[1];
    uint32_t *src = (uint32_t *)&coco_ram[ram_off & 0x3FFCu];
    uint32_t *dst = (uint32_t *)&cmd_buf[16];
    cb[0] = FB_OP_GLYPH_RUN;
    cb[1] = SLOT_LUT_C1;
    cb[2] = (uint8_t)c1;
    cb[3] = (uint8_t)c0;
    cb[4] = 4;  /* glyph_w = 4 px */
    cb[5] = 1;  /* glyph_h = 1 px */
    cb[6] = 4;  /* stride_x = 4 px */
    cb[7] = 0;  /* first_char = 0 */
    cb[8] = 1;  /* glyph_bytes = 1 */
    cb[9] = GLYPH_OPAQUE;
    wr16(&cb[10], 16);
    wr16(&cb[12], (uint16_t)y);
    cb[14] = 32;
    dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2]; dst[3] = src[3];
    dst[4] = src[4]; dst[5] = src[5]; dst[6] = src[6]; dst[7] = src[7];
    __fb_draw(cb, 47);

    cb[1] = SLOT_LUT_C2;
    cb[2] = (uint8_t)c2;
    cb[9] = 0;
    __fb_draw(cb, 47);

    cb[1] = SLOT_LUT_C3;
    cb[2] = (uint8_t)c3;
    __fb_draw(cb, 47);
}

/* 2-color 1bpp row (16 bytes = 128 px centered at x=16) via 1 GPU GLYPH_RUN pass */
static void draw_m1_row(int y, int ram_off, int fg, int bg) {
    uint8_t *cb = &cmd_buf[1];
    uint32_t *src = (uint32_t *)&coco_ram[ram_off & 0x3FFCu];
    uint32_t *dst = (uint32_t *)&cmd_buf[16];
    cb[0] = FB_OP_GLYPH_RUN;
    cb[1] = SLOT_LUT_1B;
    cb[2] = (uint8_t)fg;
    cb[3] = (uint8_t)bg;
    cb[4] = 8;
    cb[5] = 1;
    cb[6] = 8;
    cb[7] = 0;
    cb[8] = 1;
    cb[9] = GLYPH_OPAQUE;
    wr16(&cb[10], 16);
    wr16(&cb[12], (uint16_t)y);
    cb[14] = 16;
    dst[0] = src[0]; dst[1] = src[1]; dst[2] = src[2]; dst[3] = src[3];
    __fb_draw(cb, 31);
}

/* Render one row of MC6847 Alphanumeric + Semigraphics 4 (32 cells, 5x12 px = 160x192 exact!) */
static void render_alpha_row(int r, int fb_base, int css) {
    int base = (fb_base + r * 32) & 0x3FFF;
    int y = r * 12;
    int fg_n = css ? C_DORANGE : C_DGREEN;
    int bg_n = css ? C_ORANGE  : C_GREEN;
    int c = 0;
    while (c < 32) {
        uint8_t b = coco_ram[(base + c) & 0x3FFF];
        if ((b & 0x80u) == 0u) {
            /* Text character: bit 6 = inverse (CoCo convention: bit 6=1 is normal dark-on-green!)
             * Wait: On real TRS-80 CoCo:
             *   0x00..0x3F = Inverted (bright green on dark green)
             *   0x40..0x7F = Normal   (dark green on bright green)! */
            uint8_t norm = (uint8_t)(b & 0x40u);
            int start = c;
            int cnt = 0;
            while (c < 32) {
                uint8_t ch = coco_ram[(base + c) & 0x3FFF];
                if ((ch & 0xC0u) != norm) break;
                cmd_buf[15 + cnt] = (uint8_t)(ch & 0x3Fu);
                cnt++;
                c++;
            }
            cmd_buf[0] = FB_OP_GLYPH_RUN;
            cmd_buf[1] = SLOT_FONT;
            cmd_buf[2] = (uint8_t)(norm ? fg_n : bg_n);
            cmd_buf[3] = (uint8_t)(norm ? bg_n : fg_n);
            cmd_buf[4] = 5;
            cmd_buf[5] = 12;
            cmd_buf[6] = 5;
            cmd_buf[7] = 0;
            cmd_buf[8] = 12;
            cmd_buf[9] = GLYPH_OPAQUE;
            wr16(&cmd_buf[10], (uint16_t)(start * 5));
            wr16(&cmd_buf[12], (uint16_t)y);
            cmd_buf[14] = (uint8_t)cnt;
            __fb_draw(cmd_buf, (unsigned)(15 + cnt));
        } else {
            /* Semigraphics 4: bits 6..4 = 8 true MC6847 colors (1..8), bits 3..0 = TL,TR,BL,BR */
            int x = c * 5;
            int col = 1 + ((b >> 4) & 7);
            uint8_t mask = (uint8_t)(b & 0x0Fu);
            if (mask == 0x0Fu) {
                draw_rect(x, y, 5, 12, col);
            } else if (mask == 0x00u) {
                draw_rect(x, y, 5, 12, C_BLACK);
            } else {
                draw_rect(x,     y,     2, 6, (mask & 0x08u) ? col : C_BLACK);
                draw_rect(x + 2, y,     3, 6, (mask & 0x04u) ? col : C_BLACK);
                draw_rect(x,     y + 6, 2, 6, (mask & 0x02u) ? col : C_BLACK);
                draw_rect(x + 2, y + 6, 3, 6, (mask & 0x01u) ? col : C_BLACK);
            }
            c++;
        }
    }
}

/* Render one row of CG1 (64x64 4-color, 16 B/row -> 128x192 at x=16, 2x3 px each) */
static void render_cg1_row(int r, int fb_base, int c0, int c1, int c2, int c3) {
    int base = (fb_base + r * 16) & 0x3FFF;
    int y = r * 3;
    int px = 0;
    int pal[4];
    pal[0] = c0; pal[1] = c1; pal[2] = c2; pal[3] = c3;
    while (px < 64) {
        uint8_t b0 = coco_ram[(base + (px >> 2)) & 0x3FFF];
        int col = (b0 >> (6 - ((px & 3) * 2))) & 3;
        int start = px;
        px++;
        while (px < 64) {
            uint8_t bn = coco_ram[(base + (px >> 2)) & 0x3FFF];
            if (((bn >> (6 - ((px & 3) * 2))) & 3) != col) break;
            px++;
        }
        draw_rect(16 + start * 2, y, (px - start) * 2, 3, pal[col]);
    }
}

static void render_vdg_frame(void) {
    uint8_t vdg = (uint8_t)((pia1_orb >> 3) & 0x1Fu); /* bit4=A/G, bits3..1=GM2..0, bit0=CSS */
    uint8_t ag  = (uint8_t)((vdg >> 4) & 1u);
    uint8_t gm  = (uint8_t)((vdg >> 1) & 7u);
    uint8_t css = (uint8_t)(vdg & 1u);
    uint8_t cfg = (uint8_t)(host_io[13] & 0x06u);
    int fb_base = ((int)sam_f << 9) & 0x3E00;
    int i;
    int dirty = 0;
    int dmin = 192;
    int dmax = 0;
    uint8_t strips = 0;

    if ((host_io[13] & 1u) != 0u || vdg != prev_vdg_key || sam_f != prev_sam_f || cfg != prev_cfg_bits) {
        force_redraw = 1;
        prev_vdg_key = vdg;
        prev_sam_f = sam_f;
        prev_cfg_bits = cfg;
        host_io[13] = (uint8_t)(host_io[13] & 0xFEu);
    }

    if (force_redraw) {
        for (i = 0; i < 192; i++) row_hash[i] = (uint16_t)(row_hash[i] ^ 0xFFFFu);
        force_redraw = 0;
        if (ag) {
            /* Draw crisp 16px left & right CRT borders around 128px graphics viewport */
            int bcol = C_BLACK;
            if (gm == 0 || gm == 2 || gm == 4 || gm == 6) {
                bcol = css ? C_BUFF : C_GREEN;
            }
            draw_rect(0,   0, 16, 192, bcol);
            draw_rect(144, 0, 16, 192, bcol);
            dmin = 0; dmax = 191; strips = 0x3Fu;
        }
    }

    if (!ag) {
        /* Alphanumeric + Semigraphics 4 (32x16 cells = 160x192 exact) */
        for (i = 0; i < 16; i++) {
            uint16_t h = hash_row(fb_base + i * 32, 32);
            if (h != row_hash[i]) {
                int y0 = i * 12;
                int y1 = y0 + 11;
                render_alpha_row(i, fb_base, css);
                row_hash[i] = h; /* after the draw: a fuel stop can't leave it stale */
                if (y0 < dmin) dmin = y0;
                if (y1 > dmax) dmax = y1;
                strips |= (uint8_t)(1u << (y0 >> 5));
                strips |= (uint8_t)(1u << (y1 >> 5));
                dirty++;
            }
        }
    } else {
        int c0 = css ? C_BUFF    : C_GREEN;
        int c1 = css ? C_CYAN    : C_YELLOW;
        int c2 = css ? C_MAGENTA : C_BLUE;
        int c3 = css ? C_ORANGE  : C_RED;

        if (gm == 7) {
            /* RG6 (PMODE 4): 256x192 1bpp -> 128x192 NTSC Artifact 4-Color (or mono) */
            int ac1 = (cfg & 2u) ? C_ORANGE  : C_ARTBLUE;
            int ac2 = (cfg & 2u) ? C_ARTBLUE : C_ORANGE;
            int ac3 = css ? C_BUFF : C_GREEN;
            if (cfg & 4u) { ac1 = ac3; ac2 = ac3; } /* mono mode */
            for (i = 0; i < 192; i++) {
                uint16_t h = hash_row(fb_base + i * 32, 32);
                if (h != row_hash[i]) {
                    draw_c4_row(i, fb_base + i * 32, C_BLACK, ac1, ac2, ac3);
                    row_hash[i] = h;
                    if (i < dmin) dmin = i;
                    if (i > dmax) dmax = i;
                    strips |= (uint8_t)(1u << (i >> 5));
                    dirty++;
                }
            }
        } else if (gm == 6) {
            /* CG6 (PMODE 3): 128x192 4-color (32 B/row) */
            for (i = 0; i < 192; i++) {
                uint16_t h = hash_row(fb_base + i * 32, 32);
                if (h != row_hash[i]) {
                    draw_c4_row(i, fb_base + i * 32, c0, c1, c2, c3);
                    row_hash[i] = h;
                    if (i < dmin) dmin = i;
                    if (i > dmax) dmax = i;
                    strips |= (uint8_t)(1u << (i >> 5));
                    dirty++;
                }
            }
        } else if (gm == 5) {
            /* RG3 (PMODE 2): 128x192 2-color (16 B/row) */
            int fg = css ? C_BUFF : C_GREEN;
            for (i = 0; i < 192; i++) {
                uint16_t h = hash_row(fb_base + i * 16, 16);
                if (h != row_hash[i]) {
                    draw_m1_row(i, fb_base + i * 16, fg, C_BLACK);
                    row_hash[i] = h;
                    if (i < dmin) dmin = i;
                    if (i > dmax) dmax = i;
                    strips |= (uint8_t)(1u << (i >> 5));
                    dirty++;
                }
            }
        } else if (gm == 4 || gm == 2) {
            /* CG3 / CG2 (PMODE 1): 128x96 4-color (32 B/row, 2x vertical) */
            for (i = 0; i < 96; i++) {
                uint16_t h = hash_row(fb_base + i * 32, 32);
                if (h != row_hash[i]) {
                    int y = i * 2;
                    draw_c4_row(y, fb_base + i * 32, c0, c1, c2, c3);
                    draw_blit_row(y, y + 1);
                    row_hash[i] = h;
                    if (y < dmin) dmin = y;
                    if (y + 1 > dmax) dmax = y + 1;
                    strips |= (uint8_t)(1u << (y >> 5));
                    strips |= (uint8_t)(1u << ((y + 1) >> 5));
                    dirty++;
                }
            }
        } else if (gm == 3 || gm == 1) {
            /* RG2 / RG1 (PMODE 0): 128x96 2-color (16 B/row, 2x vertical) */
            int fg = css ? C_BUFF : C_GREEN;
            for (i = 0; i < 96; i++) {
                uint16_t h = hash_row(fb_base + i * 16, 16);
                if (h != row_hash[i]) {
                    int y = i * 2;
                    draw_m1_row(y, fb_base + i * 16, fg, C_BLACK);
                    draw_blit_row(y, y + 1);
                    row_hash[i] = h;
                    if (y < dmin) dmin = y;
                    if (y + 1 > dmax) dmax = y + 1;
                    strips |= (uint8_t)(1u << (y >> 5));
                    strips |= (uint8_t)(1u << ((y + 1) >> 5));
                    dirty++;
                }
            }
        } else {
            /* CG1: 64x64 4-color (16 B/row, 2x3 px) */
            for (i = 0; i < 64; i++) {
                uint16_t h = hash_row(fb_base + i * 16, 16);
                if (h != row_hash[i]) {
                    int y0 = i * 3;
                    int y1 = y0 + 2;
                    render_cg1_row(i, fb_base, c0, c1, c2, c3);
                    row_hash[i] = h;
                    if (y0 < dmin) dmin = y0;
                    if (y1 > dmax) dmax = y1;
                    strips |= (uint8_t)(1u << (y0 >> 5));
                    strips |= (uint8_t)(1u << (y1 >> 5));
                    dirty++;
                }
            }
        }
    }

    frame_seq++;
    vm_status[0] = frame_seq;
    vm_status[1] = vdg;
    vm_status[2] = (uint8_t)dmin;
    vm_status[3] = (uint8_t)dmax;
    vm_status[4] = (uint8_t)(vm_status[4] | strips);
    vm_status[5] = sam_f;
    vm_status[6] = (dac_quiet_frames < 4) ? 1u : 0u;
    vm_status[7] = sam_v;
}

static uint8_t pia0_read_porta(void) {
    uint8_t res = 0x7Fu;
    uint8_t col_mask = (uint8_t)(pia0_orb | (uint8_t)(~pia0_ddrb));
    int c;
    for (c = 0; c < 8; c++) {
        if ((col_mask & (1u << c)) == 0u) {
            res = (uint8_t)(res & host_io[c]);
        }
    }
    /* CoCo joystick fire buttons pull PA0 (P1 Right) and PA1 (P2 Left) directly low */
    if ((host_io[12] & 0x01u) == 0u) res = (uint8_t)(res & 0xFEu);
    if ((host_io[12] & 0x02u) == 0u) res = (uint8_t)(res & 0xFDu);

    /* Bit 7: analog joystick comparator (axis >= 6-bit DAC -> 1, else 0) */
    {
        uint8_t sel = (uint8_t)(((pia0_crb >> 2) & 2u) | ((pia0_cra >> 3) & 1u));
        uint8_t axis = (uint8_t)(host_io[8 + sel] & 0x3Fu);
        uint8_t dac  = (uint8_t)((pia1_ora >> 2) & 0x3Fu);
        if (axis >= dac) res = (uint8_t)(res | 0x80u);
    }
    return res;
}

static void coco_init(uint32_t cyc) {
    int i;
    uint32_t *wp = (uint32_t *)coco_ram;
    for (i = 0; i < 4096; i++) wp[i] = 0;
    pia0_ora = 0xFF; pia0_ddra = 0x00; pia0_cra = 0x00;
    pia0_orb = 0xFF; pia0_ddrb = 0xFF; pia0_crb = 0x00;
    pia1_ora = 0x80; pia1_ddra = 0xFC; pia1_cra = 0x00;
    pia1_orb = 0x00; pia1_ddrb = 0xFA; pia1_crb = 0x00;
    sam_v = 0;
    sam_f = 2; /* Default CoCo text display start = $0400 (2 * 512) */
    sam_r = 0;
    prev_vdg_key = 0xFF;
    prev_sam_f = 0xFF;
    prev_cfg_bits = 0xFF;
    force_redraw = 1;
    frame_seq = 0;
    last_dac_val = 0x80;
    last_spk_bit = 0;
    dac_quiet_frames = 4;
    poll_cnt = 0;

    for (i = 0; i < 8; i++) host_io[i] = 0x7Fu;
    host_io[8] = 31; host_io[9] = 31;
    host_io[10] = 31; host_io[11] = 31;
    host_io[12] = 0xFF;
    for (i = 0; i < 8; i++) vm_status[i] = 0;
    for (i = 0; i < 192; i++) row_hash[i] = 0xBEEFu;

    next_tick_cyc = cyc + COCO_FRAME_CYC;
    mbox.next_event_cyc = next_tick_cyc;
    mbox.ctl_flags = 0;
}

static uint32_t current_irq_flag(void) {
    uint32_t ctl = 0;
    if ((pia0_crb & 0x81u) == 0x81u) ctl |= 1u;  /* VSync IRQ */
    if ((pia1_crb & 0x81u) == 0x81u) ctl |= 16u; /* PIA1 CB1 Cartridge FIRQ */
    return ctl;
}

int main(void) {
    uint32_t kind = mbox.op;
    uint32_t cyc  = mbox.total_cycles;

    if (kind == KIND_INIT) {
        coco_init(cyc);
        return 0;
    }

    if (kind == KIND_TICK) {
        pia0_crb = (uint8_t)(pia0_crb | 0x80u); /* 60 Hz Field Sync flag */
        if (host_io[13] & 0x08u) {
            pia1_crb = (uint8_t)(pia1_crb | 0x80u); /* Cart Q-clock -> PIA1 CB1 FIRQ */
        }
        poll_cnt = 0;

        /* Return DAC pin stream smoothly to 0 when quiet so no DC drift */
        if (dac_quiet_frames < 4) {
            dac_quiet_frames++;
            if (dac_quiet_frames == 4) {
                emit_pin_edge(0, cyc);
                last_dac_val = 0x80;
            }
        }

        next_tick_cyc += COCO_FRAME_CYC;
        if ((int32_t)(next_tick_cyc - cyc) < 1000) {
            next_tick_cyc = cyc + COCO_FRAME_CYC;
        }
        mbox.next_event_cyc = next_tick_cyc;
        mbox.ctl_flags = current_irq_flag();

        /* Render last: the schedule and IRQ above must not depend on the draw finishing */
        render_vdg_frame();
        return 0;
    }

    {
        uint16_t addr = (uint16_t)(mbox.addr & 0xFFFFu);
        uint32_t ctl  = current_irq_flag();

        /* $FFF0-$FFFF: 6809 Hardware Interrupt/Reset Vectors (SAM redirects from BASIC ROM) */
        if (addr >= 0xFFF0u) {
            if (kind == KIND_READ) {
                mbox.val = vec_table[addr & 0x0Fu];
            }
            mbox.next_event_cyc = next_tick_cyc;
            mbox.ctl_flags = ctl;
            return 0;
        }

        /* $FFC0-$FFDF: MC6883 SAM Control Registers (even=clear bit, odd=set bit) */
        if (addr >= 0xFFC0u && addr <= 0xFFDFu) {
            if (kind == KIND_WRITE) {
                uint8_t bit_idx = (uint8_t)((addr - 0xFFC0u) >> 1);
                uint8_t set_bit = (uint8_t)(addr & 1u);
                if (bit_idx < 3u) {
                    if (set_bit) sam_v |= (uint8_t)(1u << bit_idx);
                    else         sam_v &= (uint8_t)~(1u << bit_idx);
                } else if (bit_idx >= 3u && bit_idx < 10u) {
                    uint8_t fb = (uint8_t)(bit_idx - 3u);
                    if (set_bit) sam_f |= (uint8_t)(1u << fb);
                    else         sam_f &= (uint8_t)~(1u << fb);
                } else if (bit_idx == 11u || bit_idx == 12u) {
                    uint8_t rb = (uint8_t)(bit_idx - 11u);
                    if (set_bit) sam_r |= (uint8_t)(1u << rb);
                    else         sam_r &= (uint8_t)~(1u << rb);
                }
            } else {
                mbox.val = 0xFFu;
            }
            mbox.next_event_cyc = next_tick_cyc;
            mbox.ctl_flags = ctl;
            return 0;
        }

        /* $FF00-$FF1F: PIA0 (Keyboard Matrix, Joystick Comparator, 60 Hz VSync IRQ) */
        if (addr < 0xFF20u) {
            uint8_t r = (uint8_t)(addr & 3u);
            if (kind == KIND_READ) {
                if (r == 0u) {
                    if (pia0_cra & 0x04u) {
                        pia0_cra &= 0x7Fu;
                        mbox.val = pia0_read_porta();
                    } else {
                        mbox.val = pia0_ddra;
                    }
                } else if (r == 1u) {
                    /* Toggle HSync bit 7 on reads so HSync wait loops never hang */
                    pia0_cra ^= 0x80u;
                    mbox.val = pia0_cra;
                } else if (r == 2u) {
                    if (pia0_crb & 0x04u) {
                        pia0_crb &= 0x7Fu; /* Reading DRB clears 60 Hz VSync IRQ flag! */
                        poll_cnt = 0;
                        ctl = current_irq_flag();
                        mbox.val = pia0_orb;
                    } else {
                        mbox.val = pia0_ddrb;
                    }
                } else {
                    mbox.val = pia0_crb;
                    if ((pia0_crb & 0x80u) == 0u) {
                        poll_cnt++;
                        if (poll_cnt >= 6u && (int32_t)(next_tick_cyc - cyc) > 64) {
                            ctl |= 8u; /* Generic IO_HOOK_VM idle-poll fast-forward! */
                        }
                    } else {
                        poll_cnt = 0;
                    }
                }
            } else {
                uint8_t v = (uint8_t)(mbox.val & 0xFFu);
                poll_cnt = 0;
                if (r == 0u) {
                    if (pia0_cra & 0x04u) pia0_ora = v;
                    else                  pia0_ddra = v;
                } else if (r == 1u) {
                    pia0_cra = (uint8_t)((pia0_cra & 0xC0u) | (v & 0x3Fu));
                } else if (r == 2u) {
                    if (pia0_crb & 0x04u) pia0_orb = v;
                    else                  pia0_ddrb = v;
                } else {
                    pia0_crb = (uint8_t)((pia0_crb & 0xC0u) | (v & 0x3Fu));
                    ctl = current_irq_flag();
                }
            }
            mbox.next_event_cyc = next_tick_cyc;
            mbox.ctl_flags = ctl;
            return 0;
        }

        /* $FF20-$FF3F: PIA1 (6-bit DAC Audio, 1-bit Speaker, MC6847 VDG Mode) */
        if (addr < 0xFF40u) {
            uint8_t r = (uint8_t)(addr & 3u);
            if (kind == KIND_READ) {
                if (r == 0u) {
                    mbox.val = (pia1_cra & 0x04u) ? (uint8_t)(pia1_ora & 0xFEu) : pia1_ddra;
                } else if (r == 1u) {
                    mbox.val = pia1_cra;
                } else if (r == 2u) {
                    if (pia1_crb & 0x04u) {
                        pia1_crb &= 0x7Fu;
                        ctl = current_irq_flag();
                        mbox.val = pia1_orb;
                    } else {
                        mbox.val = pia1_ddrb;
                    }
                } else {
                    mbox.val = pia1_crb;
                }
            } else {
                uint8_t v = (uint8_t)(mbox.val & 0xFFu);
                poll_cnt = 0;
                if (r == 0u) {
                    if (pia1_cra & 0x04u) {
                        uint8_t dac = (uint8_t)(v & 0xFCu);
                        pia1_ora = v;
                        if ((pia1_crb & 0x08u) != 0u && dac != last_dac_val) {
                            int lvl = (int)dac - 128;
                            last_dac_val = dac;
                            dac_quiet_frames = 0;
                            emit_pin_edge(lvl, cyc);
                        }
                    } else {
                        pia1_ddra = v;
                    }
                } else if (r == 1u) {
                    pia1_cra = (uint8_t)((pia1_cra & 0xC0u) | (v & 0x3Fu));
                } else if (r == 2u) {
                    if (pia1_crb & 0x04u) {
                        uint8_t spk = (uint8_t)((v >> 1) & 1u);
                        pia1_orb = v;
                        if (spk != last_spk_bit) {
                            last_spk_bit = spk;
                            dac_quiet_frames = 0;
                            emit_pin_edge(spk ? 96 : -96, cyc);
                        }
                    } else {
                        pia1_ddrb = v;
                    }
                } else {
                    pia1_crb = (uint8_t)((pia1_crb & 0xC0u) | (v & 0x3Fu));
                    ctl = current_irq_flag();
                }
            }
            mbox.next_event_cyc = next_tick_cyc;
            mbox.ctl_flags = ctl;
            return 0;
        }

        /* Unmapped $FF40-$FFBF */
        if (kind == KIND_READ) mbox.val = 0xFFu;
        mbox.next_event_cyc = next_tick_cyc;
        mbox.ctl_flags = ctl;
        return 0;
    }
}
