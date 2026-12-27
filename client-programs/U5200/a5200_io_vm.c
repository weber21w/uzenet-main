/*
 * U5200 — Atari 5200 SuperSystem (1982) ANTIC + GTIA + POKEY VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO Atari 5200 firmware hardcoding!):
 *   - COPROC_CPU_6502 (MOS 6502C SALLY @ 1.7897725 MHz = 29,868 cyc/frame NTSC)
 *   - COPROC_CMD_CPU_IO_HOOK (COPROC_IO_HOOK_VM trapping $C000-$EFFF):
 *       * GTIA  ($C000-$CFFF): 128->16 Atari NTSC palette, 4 Hardware Players (P0..3),
 *                              4 Hardware Missiles (M0..3), Hardware Collisions (M0PF..P3PL),
 *                              Bottom Fire Buttons (TRIG0..3), Controller Mux (CONSOL)
 *       * ANTIC ($D400-$D7FF): Display List DMA (Modes 2/6/7/D/E/F + Blank/LMS/JMP/JVB)
 *                              + Real Display List Interrupts (DLI NMI) & VBI NMI!
 *       * POKEY ($E800-$EFFF): 4-channel audio -> 4 generic APU voices (PULSE + LFSR),
 *                              Analog Joystick Pots (POT0..POT7, $10..$D4 center $72),
 *                              Top Fire Button (SKSTAT bit 3), 5200 Keypad (KBCODE + KBD IRQ),
 *                              17-bit LFSR RANDOM
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slot assignments (must match main.c!) */
#define SLOT_VM_DATA   0
#define SLOT_VM_CODE   1
#define SLOT_FONT4     2
#define SLOT_FONT8     3
#define SLOT_LUT_C1    4
#define SLOT_LUT_C2    5
#define SLOT_LUT_C3    6

/* Generic GPU opcodes */
#define FB_OP_RECT      0x02
#define FB_OP_BLIT_COPY 0x0E
#define FB_OP_GLYPH_RUN 0x0F
#define GLYPH_OPAQUE    0x01

/* Generic APU write opcodes */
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

/* IO_HOOK_VM mailbox op kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Atari 5200 NTSC: 1.7897725 MHz / 60 Hz = 29,868 cycles/frame (262 * 114) */
#define A5200_FRAME_CYC 29868u
#define MAX_DLI_ZONES   12

/* MUST be first global (offset 4 in SLOT_VM_DATA): 16 KiB Atari 5200 RAM ($0000-$3FFF) */
uint8_t atari_ram[16384];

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

/* Host-written Atari 5200 inputs (16 bytes, uploaded once per frame by AVR):
 *   [0] pot0:      P1 Analog X ($10=Left, $72=Center, $D4=Right)
 *   [1] pot1:      P1 Analog Y ($10=Up,   $72=Center, $D4=Down)
 *   [2] pot2:      P2 Analog X ($10..$D4, $72=Center)
 *   [3] pot3:      P2 Analog Y ($10..$D4, $72=Center)
 *   [4] trig_bot:  Bottom fire buttons active-LOW (bit 0 = P1 TRIG0, bit 1 = P2 TRIG1; 0xFF=none)
 *   [5] trig_top:  Top fire buttons active-LOW (bit 0 = P1 top fire, bit 1 = P2 top fire; 0xFF=none)
 *   [6] kb_code:   Atari 5200 keypad scan code (0xFF = none; Start=0x19, Pause=0x11, Reset=0x09)
 *   [7] kb_seq:    increments on each new keypad press
 *   [8] kb_held:   bit 0 = keypad key held
 *   [9] cfg_flags: bit 0 = force_redraw, bit 1 = has_cart
 *   [10..15] reserved */
uint8_t host_io[16];

/* VM status read back by AVR (8 bytes) */
uint8_t vm_status[8];

/* Per-row dirty hash (for Mode D/E/F & Mode 2/6/7) */
uint16_t row_hash[192];

/* Scratch command buffer (4-byte aligned; cb = &cmd_buf[1] aligns cb[15] to 4 B!) */
uint32_t cmd_words[18];
#define cmd_buf ((uint8_t *)cmd_words)

/* GTIA registers ($C000-$C01F) */
uint8_t hposp[4];
uint8_t hposm[4];
uint8_t sizep[4];
uint8_t sizem;
uint8_t grafp[4];
uint8_t grafm;
uint8_t colpm[4];
uint8_t colpf[4];
uint8_t colbk;
uint8_t prior;
uint8_t vdelay;
uint8_t gractl;
uint8_t consol_out;
/* Hardware collision latches ($C000-$C00F reads) */
uint8_t m2pf[4];
uint8_t p2pf[4];
uint8_t m2pl[4];
uint8_t p2pl[4];

/* POKEY registers ($E800-$E80F) */
uint8_t  audf[4];
uint8_t  audc[4];
uint8_t  audctl;
uint8_t  irqen;
uint8_t  irqst;
uint8_t  kbcode;
uint8_t  last_kb_seq;
uint8_t  skctl;
uint8_t  pokey_src[4];
uint32_t prng_state;

/* ANTIC registers ($D400-$D40F) */
uint8_t  dmactl;
uint8_t  chactl;
uint16_t dlist;
uint8_t  hscrol;
uint8_t  vscrol;
uint8_t  pmbase;
uint8_t  chbase;
uint8_t  nmien;
uint8_t  nmist;

/* DLI per-zone color capture (up to MAX_DLI_ZONES zones!) */
uint8_t  dli_cnt;
uint8_t  dli_idx;
uint8_t  dli_vy[MAX_DLI_ZONES];
uint8_t  zone_col[(MAX_DLI_ZONES + 1) * 5]; /* 5 bytes/zone: bk, pf0, pf1, pf2, pf3 */

/* Timing & render tracking */
uint32_t frame_start_cyc;
uint32_t next_tick_cyc;
uint8_t  frame_seq;
uint8_t  vcount_polls;
uint8_t  force_redraw;

/* Bounding boxes of PMG sprites for fast hardware collision checks */
uint8_t  pm_x0[4], pm_x1[4], pm_y0[4], pm_y1[4];
uint8_t  ms_x0[4], ms_x1[4], ms_y0[4], ms_y1[4];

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

/* Map authentic Atari GTIA 8-bit color (HHHHLLL0) -> 16-color Atari 5200 NTSC palette */
static uint8_t gtia_col(uint8_t v) {
    uint8_t lum = (uint8_t)((v >> 1) & 7u);
    uint8_t hue = (uint8_t)(v >> 4);
    if (lum == 0u) return 0u; /* Black */
    if (hue == 0u) {
        if (lum >= 6u) return 3u; /* White */
        if (lum >= 3u) return 5u; /* Light Gray */
        return 4u;                /* Dark Gray */
    }
    if (hue == 1u || hue == 2u) {
        if (lum <= 2u) return 14u;             /* Brown */
        if (hue == 2u && lum <= 4u) return 7u; /* Orange */
        return 6u;                             /* Gold / Yellow */
    }
    if (hue == 3u) return (lum <= 2u) ? 14u : 7u;  /* Orange */
    if (hue == 4u) return 8u;                      /* Red */
    if (hue == 5u || hue == 6u) return (lum >= 4u) ? 9u : 10u; /* Magenta / Purple */
    if (hue == 7u) return 10u;                     /* Purple */
    if (hue == 8u || hue == 9u) return (lum >= 4u) ? 2u : 1u;  /* Sky Blue / Deep Blue */
    if (hue == 10u) return (lum >= 4u) ? 11u : 1u; /* Cyan / Blue */
    if (hue == 11u || hue == 12u) return (lum >= 4u) ? 13u : 12u; /* Bright / Dark Green */
    if (hue == 13u || hue == 14u) return (lum >= 4u) ? 15u : 12u; /* Olive / Dark Green */
    return (lum >= 4u) ? 7u : 14u;                 /* Hue 15: Orange / Brown */
}

/* Update one POKEY audio voice (0..3) -> generic Coprocessor APU (15,734 Hz) */
static void pokey_update_voice(int ch) {
    uint8_t c = audc[ch];
    uint8_t vol = (uint8_t)(c & 0x0Fu);
    uint8_t vol_only = (uint8_t)((c >> 4) & 1u);
    uint8_t dist = (uint8_t)((c >> 5) & 7u);
    if (vol == 0u || vol_only != 0u) {
        cmd_buf[0] = APU_W_VOL_PAN;
        cmd_buf[1] = (uint8_t)ch;
        cmd_buf[2] = 0;
        cmd_buf[3] = 0;
        __apu_write(cmd_buf, 4);
        return;
    }

    uint32_t base_clk = (audctl & 1u) ? 15700u : 63921u;
    uint32_t div = (uint32_t)audf[ch] + 1u;
    uint32_t hz = base_clk / (div * 2u);
    uint8_t want_src = (dist == 5u || dist == 7u) ? APU_SRC_PULSE : APU_SRC_LFSR;
    if (want_src == APU_SRC_LFSR) {
        hz = hz * 4u;
        if (hz < 60u) hz = 60u;
        if (hz > 7500u) hz = 7500u;
    } else {
        if (hz < 30u) hz = 30u;
        if (hz > 4200u) hz = 4200u;
    }
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(vol * 14u);

    if (pokey_src[ch] != want_src) {
        pokey_src[ch] = want_src;
        cmd_buf[0] = APU_W_TRIGGER;
        cmd_buf[1] = (uint8_t)ch;
        cmd_buf[2] = want_src;
        cmd_buf[3] = 128;
        cmd_buf[4] = 0; cmd_buf[5] = 0; cmd_buf[6] = 0; cmd_buf[7] = 0;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON;
        cmd_buf[13] = 15;
        cmd_buf[14] = 0;
        cmd_buf[15] = 0;
        __apu_write(cmd_buf, 16);

        if (want_src == APU_SRC_PULSE) {
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = (uint8_t)ch;
            cmd_buf[2] = APU_P_DUTY;  cmd_buf[3] = 128;
            __apu_write(cmd_buf, 4);
        } else {
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = (uint8_t)ch;
            cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x09;
            cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = (uint8_t)ch;
            cmd_buf[6] = APU_P_LFSR_W; cmd_buf[7] = (dist == 4u) ? 7u : 17u;
            __apu_write(cmd_buf, 8);
        }
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = (uint8_t)ch;
        cmd_buf[2] = v8; cmd_buf[3] = 0;
        __apu_write(cmd_buf, 4);
    } else {
        cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = (uint8_t)ch; cmd_buf[2] = 0; cmd_buf[3] = 0;
        wr32(&cmd_buf[4], pinc);
        cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = (uint8_t)ch;
        cmd_buf[10] = v8; cmd_buf[11] = 0;
        __apu_write(cmd_buf, 12);
    }
}

static void draw_rect(int x, int y, int w, int h, int col) {
    if (w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > 160) w = 160 - x;
    if (w <= 0) return;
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
    wr16(&cmd_buf[2], 0);
    wr16(&cmd_buf[4], (uint16_t)sy);
    wr16(&cmd_buf[6], 0);
    wr16(&cmd_buf[8], (uint16_t)dy);
    wr16(&cmd_buf[10], 160);
    wr16(&cmd_buf[12], 1);
    __fb_draw(cmd_buf, 14);
}

static uint16_t hash_bytes(int ram_off, int n, uint32_t salt) {
    uint32_t h = 0x5A3C91E7u ^ salt;
    uint32_t *wp = (uint32_t *)&atari_ram[ram_off & 0x3FFCu];
    int nw = n >> 2;
    int i;
    for (i = 0; i + 1 < nw; i += 2) {
        h = (h * 33u) ^ wp[i];
        h = (h * 33u) ^ wp[i + 1];
    }
    if (i < nw) h = (h * 33u) ^ wp[i];
    h ^= (h >> 16);
    return (uint16_t)(h & 0xFFFFu);
}

/* ANTIC Mode D / E 4-color 2bpp row (40 bytes = 160 px exact!) */
static void draw_c4_row_160(int y, int ram_off, int c0, int c1, int c2, int c3) {
    uint8_t *cb = &cmd_buf[1];
    uint32_t *d32 = &cmd_words[4]; /* == cb + 15, 4-byte aligned! */
    uint32_t any = 0;
    int i;
    if ((ram_off & 3) == 0) {
        uint32_t *s32 = (uint32_t *)&atari_ram[ram_off & 0x3FFCu];
        for (i = 0; i < 10; i++) {
            uint32_t w = s32[i];
            d32[i] = w;
            any |= w;
        }
    } else {
        uint8_t *src = &atari_ram[ram_off & 0x3FFF];
        uint8_t *dst = &cb[15];
        for (i = 0; i < 40; i++) { dst[i] = src[i]; any |= src[i]; }
    }
    if (any == 0u) {
        draw_rect(0, y, 160, 1, c0);
        return;
    }
    cb[0] = FB_OP_GLYPH_RUN;
    cb[1] = SLOT_LUT_C1;
    cb[2] = (uint8_t)c1;
    cb[3] = (uint8_t)c0;
    cb[4] = 4;  /* glyph_w */
    cb[5] = 1;  /* glyph_h */
    cb[6] = 4;  /* stride_x */
    cb[7] = 0;
    cb[8] = 1;
    cb[9] = GLYPH_OPAQUE;
    wr16(&cb[10], 0);
    wr16(&cb[12], (uint16_t)y);
    cb[14] = 40;
    __fb_draw(cb, 55);

    cb[1] = SLOT_LUT_C2;
    cb[2] = (uint8_t)c2;
    cb[9] = 0;
    __fb_draw(cb, 55);

    cb[1] = SLOT_LUT_C3;
    cb[2] = (uint8_t)c3;
    __fb_draw(cb, 55);
}

/* ANTIC Mode 2: 40 chars x 4x8 px = 160x8 exact! */
static void draw_mode2_row(int y, int ram_off, int fg, int bg) {
    int base = ram_off & 0x3FFF;
    int c = 0;
    while (c < 40) {
        uint8_t b = atari_ram[(base + c) & 0x3FFF];
        uint8_t inv = (uint8_t)(b & 0x80u);
        int start = c;
        int cnt = 0;
        while (c < 40) {
            uint8_t ch = atari_ram[(base + c) & 0x3FFF];
            if ((ch & 0x80u) != inv) break;
            cmd_buf[15 + cnt] = (uint8_t)(ch & 0x7Fu);
            cnt++;
            c++;
        }
        cmd_buf[0] = FB_OP_GLYPH_RUN;
        cmd_buf[1] = SLOT_FONT4;
        cmd_buf[2] = (uint8_t)(inv ? bg : fg);
        cmd_buf[3] = (uint8_t)(inv ? fg : bg);
        cmd_buf[4] = 4;
        cmd_buf[5] = 8;
        cmd_buf[6] = 4;
        cmd_buf[7] = 0;
        cmd_buf[8] = 8;
        cmd_buf[9] = GLYPH_OPAQUE;
        wr16(&cmd_buf[10], (uint16_t)(start * 4));
        wr16(&cmd_buf[12], (uint16_t)y);
        cmd_buf[14] = (uint8_t)cnt;
        __fb_draw(cmd_buf, (unsigned)(15 + cnt));
    }
}

/* ANTIC Mode 6 / 7: 20 chars x 8x8 px = 160x8 (or 160x16) 5-color text! */
static void draw_mode6_row(int y, int ram_off, int bg, int c0, int c1, int c2, int c3) {
    int base = ram_off & 0x3FFF;
    int pal[4];
    pal[0] = c0; pal[1] = c1; pal[2] = c2; pal[3] = c3;
    int c = 0;
    while (c < 20) {
        uint8_t b = atari_ram[(base + c) & 0x3FFF];
        uint8_t ci = (uint8_t)((b >> 6) & 3u);
        int start = c;
        int cnt = 0;
        while (c < 20) {
            uint8_t ch = atari_ram[(base + c) & 0x3FFF];
            if (((ch >> 6) & 3u) != ci) break;
            cmd_buf[15 + cnt] = (uint8_t)(ch & 0x3Fu);
            cnt++;
            c++;
        }
        cmd_buf[0] = FB_OP_GLYPH_RUN;
        cmd_buf[1] = SLOT_FONT8;
        cmd_buf[2] = (uint8_t)pal[ci];
        cmd_buf[3] = (uint8_t)bg;
        cmd_buf[4] = 8;
        cmd_buf[5] = 8;
        cmd_buf[6] = 8;
        cmd_buf[7] = 0;
        cmd_buf[8] = 8;
        cmd_buf[9] = GLYPH_OPAQUE;
        wr16(&cmd_buf[10], (uint16_t)(start * 8));
        wr16(&cmd_buf[12], (uint16_t)y);
        cmd_buf[14] = (uint8_t)cnt;
        __fb_draw(cmd_buf, (unsigned)(15 + cnt));
    }
}

/* Snapshot current GTIA playfield colors into DLI zone z */
static void capture_zone(uint8_t z) {
    if (z > MAX_DLI_ZONES) return;
    int off = (int)z * 5;
    zone_col[off + 0] = colbk;
    zone_col[off + 1] = colpf[0];
    zone_col[off + 2] = colpf[1];
    zone_col[off + 3] = colpf[2];
    zone_col[off + 4] = colpf[3];
}

/* Pre-scan Display List to find active DLI trigger scanlines for this frame */
static void scan_dli_schedule(void) {
    dli_cnt = 0;
    dli_idx = 0;
    if ((dmactl & 0x20u) == 0u || (nmien & 0x80u) == 0u || dlist >= 0x4000u) return;

    uint16_t dl = dlist;
    int vy = 0;
    int steps = 0;
    while (vy < 216 && steps < 220 && dli_cnt < MAX_DLI_ZONES) {
        uint8_t op = atari_ram[dl & 0x3FFF];
        uint8_t mode = (uint8_t)(op & 0x0Fu);
        dl = (uint16_t)((dl + 1u) & 0x3FFF);
        steps++;
        int lh = 0;
        if (mode == 0u) {
            lh = ((op >> 4) & 7) + 1;
        } else if (mode == 1u) {
            uint16_t lo = atari_ram[dl & 0x3FFF];
            uint16_t hi = atari_ram[(dl + 1u) & 0x3FFF];
            dl = (uint16_t)(lo | (hi << 8));
            if (op & 0x40u) break;
            continue;
        } else {
            if (op & 0x40u) dl = (uint16_t)((dl + 2u) & 0x3FFF);
            if (mode == 2u || mode == 6u) lh = 8;
            else if (mode == 7u) lh = 16;
            else if (mode == 0x0Du) lh = 2;
            else if (mode == 0x0Eu || mode == 0x0Fu) lh = 1;
            else lh = 8;
        }
        vy += lh;
        if ((op & 0x80u) != 0u && vy > 0 && vy < 248) {
            dli_vy[dli_cnt++] = (uint8_t)vy;
        }
    }
}

/* Render GTIA Player/Missile Graphics on top of playfield + compute collisions */
static void render_gtia_pmg(void) {
    int p, y;
    int single_line = (dmactl & 0x10u) ? 1 : 0;
    uint16_t base = (uint16_t)((uint16_t)(pmbase & (single_line ? 0xF8u : 0xFCu)) << 8);
    int pmg_on = ((dmactl & 0x0Cu) != 0u && (gractl & 0x03u) != 0u && base <= 0x3800u);

    for (p = 0; p < 4; p++) {
        pm_x0[p] = 255; pm_x1[p] = 0; pm_y0[p] = 255; pm_y1[p] = 0;
        ms_x0[p] = 255; ms_x1[p] = 0; ms_y0[p] = 255; ms_y1[p] = 0;
    }
    if (!pmg_on) return;

    /* Draw 4 Hardware Players (P0..P3) */
    if ((dmactl & 0x08u) && (gractl & 0x02u)) {
        uint16_t p0_off = single_line ? (uint16_t)(base + 0x0400u) : (uint16_t)(base + 0x0200u);
        uint16_t p_str  = single_line ? 0x0100u : 0x0080u;
        int step = single_line ? 1 : 2;
        int idx0 = single_line ? 32 : 16;
        int nwords = single_line ? 48 : 24;
        uint32_t *w0p = (uint32_t *)&atari_ram[(p0_off + idx0) & 0x3FFCu];
        uint32_t *w1p = (uint32_t *)&atari_ram[(p0_off + p_str + idx0) & 0x3FFCu];
        uint32_t *w2p = (uint32_t *)&atari_ram[(p0_off + p_str * 2u + idx0) & 0x3FFCu];
        uint32_t *w3p = (uint32_t *)&atari_ram[(p0_off + p_str * 3u + idx0) & 0x3FFCu];
        int wi;
        for (wi = 0; wi < nwords; wi++) {
            uint32_t w0 = w0p[wi];
            uint32_t w1 = w1p[wi];
            uint32_t w2 = w2p[wi];
            uint32_t w3 = w3p[wi];
            if ((w0 | w1 | w2 | w3) == 0u) continue;
            int sub;
            for (sub = 0; sub < 4; sub++) {
                uint8_t b0 = (uint8_t)(w0 & 0xFFu); w0 >>= 8;
                uint8_t b1 = (uint8_t)(w1 & 0xFFu); w1 >>= 8;
                uint8_t b2 = (uint8_t)(w2 & 0xFFu); w2 >>= 8;
                uint8_t b3 = (uint8_t)(w3 & 0xFFu); w3 >>= 8;
                if ((b0 | b1 | b2 | b3) == 0u) continue;
                y = (wi * 4 + sub) * step;
                row_hash[y] = 0xDEADu;
                row_hash[y & 0xF8] = 0xDEADu;
                if (step == 2 && y + 1 < 192) row_hash[y + 1] = 0xDEADu;
                for (p = 0; p < 4; p++) {
                    uint8_t bits = (p == 0) ? b0 : ((p == 1) ? b1 : ((p == 2) ? b2 : b3));
                    if (!bits) continue;
                    int hp = (int)hposp[p];
                    if (hp < 40 || hp > 216) continue;
                    int sx = hp - 48;
                    int scale = (sizep[p] == 1u) ? 2 : ((sizep[p] == 3u) ? 4 : 1);
                    int col = gtia_col(colpm[p]);
                    if (y < pm_y0[p]) pm_y0[p] = (uint8_t)y;
                    if (y + step - 1 > pm_y1[p]) pm_y1[p] = (uint8_t)(y + step - 1);
                    if (sx >= 0 && sx < pm_x0[p]) pm_x0[p] = (uint8_t)sx;
                    if (sx + 8 * scale - 1 > pm_x1[p]) {
                        int ex = sx + 8 * scale - 1;
                        pm_x1[p] = (uint8_t)(ex > 159 ? 159 : ex);
                    }
                    int bx = 0;
                    while (bx < 8) {
                        if ((bits & (0x80u >> bx)) == 0u) { bx++; continue; }
                        int st = bx;
                        while (bx < 8 && (bits & (0x80u >> bx)) != 0u) bx++;
                        draw_rect(sx + st * scale, y, (bx - st) * scale, step, col);
                    }
                }
            }
        }
    }

    /* Draw 4 Hardware Missiles (M0..M3) */
    if ((dmactl & 0x04u) && (gractl & 0x01u)) {
        uint16_t m_off = single_line ? (uint16_t)(base + 0x0300u) : (uint16_t)(base + 0x0180u);
        int step = single_line ? 1 : 2;
        int idx0 = single_line ? 32 : 16;
        int nwords = single_line ? 48 : 24;
        uint32_t *wmp = (uint32_t *)&atari_ram[(m_off + idx0) & 0x3FFCu];
        int wi;
        for (wi = 0; wi < nwords; wi++) {
            uint32_t wm = wmp[wi];
            if (wm == 0u) continue;
            int sub;
            for (sub = 0; sub < 4; sub++) {
                uint8_t mb = (uint8_t)(wm & 0xFFu); wm >>= 8;
                if (!mb) continue;
                y = (wi * 4 + sub) * step;
                row_hash[y] = 0xDEADu;
                row_hash[y & 0xF8] = 0xDEADu;
                if (step == 2 && y + 1 < 192) row_hash[y + 1] = 0xDEADu;
                for (p = 0; p < 4; p++) {
                    uint8_t bits = (uint8_t)((mb >> (p * 2)) & 3u);
                    if (!bits) continue;
                    int hp = (int)hposm[p];
                    if (hp < 44 || hp > 212) continue;
                    int sx = hp - 48;
                    int msz = (sizem >> (p * 2)) & 3;
                    int scale = (msz == 1) ? 2 : ((msz == 3) ? 4 : 1);
                    int col = gtia_col(colpm[p]);
                    if (y < ms_y0[p]) ms_y0[p] = (uint8_t)y;
                    if (y + step - 1 > ms_y1[p]) ms_y1[p] = (uint8_t)(y + step - 1);
                    if (sx >= 0 && sx < ms_x0[p]) ms_x0[p] = (uint8_t)sx;
                    if (sx + 2 * scale - 1 > ms_x1[p]) {
                        int ex = sx + 2 * scale - 1;
                        ms_x1[p] = (uint8_t)(ex > 159 ? 159 : ex);
                    }
                    if (bits == 3u) draw_rect(sx, y, 2 * scale, step, col);
                    else if (bits == 2u) draw_rect(sx, y, scale, step, col);
                    else draw_rect(sx + scale, y, scale, step, col);
                }
            }
        }
    }

    /* Update GTIA Hardware Collision Latches */
    for (p = 0; p < 4; p++) {
        int q;
        if (pm_x0[p] <= pm_x1[p]) {
            for (q = 0; q < 4; q++) {
                if (p == q || pm_x0[q] > pm_x1[q]) continue;
                if (pm_x0[p] <= pm_x1[q] && pm_x1[p] >= pm_x0[q] &&
                    pm_y0[p] <= pm_y1[q] && pm_y1[p] >= pm_y0[q]) {
                    p2pl[p] |= (uint8_t)(1u << q);
                }
            }
        }
        if (ms_x0[p] <= ms_x1[p]) {
            for (q = 0; q < 4; q++) {
                if (pm_x0[q] > pm_x1[q]) continue;
                if (ms_x0[p] <= pm_x1[q] && ms_x1[p] >= pm_x0[q] &&
                    ms_y0[p] <= pm_y1[q] && ms_y1[p] >= pm_y0[q]) {
                    m2pl[p] |= (uint8_t)(1u << q);
                }
            }
        }
    }
}

/* Walk real Atari 5200 ANTIC Display List (with DLI zone colors!) & render dirty lines */
static void render_antic_frame(void) {
    if ((host_io[9] & 1u) != 0u) {
        force_redraw = 1;
        host_io[9] = (uint8_t)(host_io[9] & 0xFEu);
    }
    if (force_redraw) {
        int i;
        for (i = 0; i < 192; i++) row_hash[i] = (uint16_t)(row_hash[i] ^ 0xFFFFu);
        force_redraw = 0;
    }

    int z = 0;
    int c_bk = gtia_col(zone_col[0]);
    int c_p0 = gtia_col(zone_col[1]);
    int c_p1 = gtia_col(zone_col[2]);
    int c_p2 = gtia_col(zone_col[3]);
    int c_p3 = gtia_col(zone_col[4]);

    if ((dmactl & 0x20u) == 0u || dlist >= 0x4000u) {
        draw_rect(0, 0, 160, 192, c_bk);
        return;
    }

    uint16_t dl = dlist;
    uint16_t lms = 0;
    int vy = 0;
    int steps = 0;
    int dirty = 0;

    while (vy < 216 && steps < 220) {
        uint8_t op = atari_ram[dl & 0x3FFF];
        uint8_t mode = (uint8_t)(op & 0x0Fu);
        dl = (uint16_t)((dl + 1u) & 0x3FFF);
        steps++;

        uint32_t csalt = (uint32_t)c_bk | ((uint32_t)c_p0 << 4) | ((uint32_t)c_p1 << 8) |
                         ((uint32_t)c_p2 << 12) | ((uint32_t)c_p3 << 16);

        if (mode == 0u) {
            int cnt = ((op >> 4) & 7) + 1;
            int k;
            for (k = 0; k < cnt && vy < 216; k++, vy++) {
                int y = vy - 24;
                if (y >= 0 && y < 192) {
                    uint16_t h = (uint16_t)(0xB000u | (uint16_t)c_bk);
                    if (h != row_hash[y]) {
                        draw_rect(0, y, 160, 1, c_bk);
                        row_hash[y] = h;
                    }
                }
            }
        } else if (mode == 1u) {
            uint16_t lo = atari_ram[dl & 0x3FFF];
            uint16_t hi = atari_ram[(dl + 1u) & 0x3FFF];
            dl = (uint16_t)(lo | (hi << 8));
            if (op & 0x40u) break;
            continue;
        } else {
            if (op & 0x40u) {
                uint16_t lo = atari_ram[dl & 0x3FFF];
                uint16_t hi = atari_ram[(dl + 1u) & 0x3FFF];
                lms = (uint16_t)(lo | (hi << 8));
                dl = (uint16_t)((dl + 2u) & 0x3FFF);
            }

            int y = vy - 24;
            if (mode == 2u) {
                if (y >= 0 && y + 8 <= 192) {
                    uint16_t h = hash_bytes(lms, 40, 0x200000u ^ csalt);
                    if (h != row_hash[y]) {
                        draw_mode2_row(y, lms, c_p1, c_p2);
                        row_hash[y] = h;
                        dirty++;
                    }
                }
                lms = (uint16_t)((lms + 40u) & 0x3FFF);
                vy += 8;
            } else if (mode == 6u || mode == 7u) {
                int lh = (mode == 7u) ? 16 : 8;
                if (y >= 0 && y + 8 <= 192) {
                    uint16_t h = hash_bytes(lms, 20, 0x600000u ^ csalt);
                    if (h != row_hash[y]) {
                        draw_mode6_row(y, lms, c_bk, c_p0, c_p1, c_p2, c_p3);
                        if (lh == 16 && y + 16 <= 192) {
                            int k;
                            for (k = 7; k >= 0; k--) {
                                draw_blit_row(y + k, y + k * 2 + 1);
                                draw_blit_row(y + k, y + k * 2);
                            }
                        }
                        row_hash[y] = h;
                        dirty++;
                    }
                }
                lms = (uint16_t)((lms + 20u) & 0x3FFF);
                vy += lh;
            } else if (mode == 0x0Du) {
                if (y >= 0 && y + 1 < 192 && dirty < 40) {
                    uint16_t h = hash_bytes(lms, 40, 0xD00000u ^ csalt);
                    if (h != row_hash[y]) {
                        draw_c4_row_160(y, lms, c_bk, c_p0, c_p1, c_p2);
                        draw_blit_row(y, y + 1);
                        row_hash[y] = h;
                        dirty++;
                    }
                }
                lms = (uint16_t)((lms + 40u) & 0x3FFF);
                vy += 2;
            } else if (mode == 0x0Eu || mode == 0x0Fu) {
                if (y >= 0 && y < 192 && dirty < 64) {
                    uint16_t h = hash_bytes(lms, 40, 0xE00000u ^ csalt);
                    if (h != row_hash[y]) {
                        if (mode == 0x0Eu) draw_c4_row_160(y, lms, c_bk, c_p0, c_p1, c_p2);
                        else               draw_c4_row_160(y, lms, c_p2, c_p1, c_p1, c_p1);
                        row_hash[y] = h;
                        dirty++;
                    }
                }
                lms = (uint16_t)((lms + 40u) & 0x3FFF);
                vy += 1;
            } else {
                vy += 8;
            }
        }

        /* Advance DLI color zone if this DL instruction had DLI bit 7 set! */
        if ((op & 0x80u) != 0u && z < (int)dli_cnt) {
            z++;
            int off = z * 5;
            c_bk = gtia_col(zone_col[off + 0]);
            c_p0 = gtia_col(zone_col[off + 1]);
            c_p1 = gtia_col(zone_col[off + 2]);
            c_p2 = gtia_col(zone_col[off + 3]);
            c_p3 = gtia_col(zone_col[off + 4]);
        }
    }

    render_gtia_pmg();

    frame_seq++;
    vm_status[0] = frame_seq;
    vm_status[1] = dmactl;
    vm_status[2] = (uint8_t)dirty;
    vm_status[3] = colbk;
}

static void a5200_init(uint32_t cyc) {
    int i;
    uint32_t *wp = (uint32_t *)atari_ram;
    for (i = 0; i < 4096; i++) wp[i] = 0;

    for (i = 0; i < 4; i++) {
        hposp[i] = 0; hposm[i] = 0; sizep[i] = 0; grafp[i] = 0;
        colpm[i] = 0; colpf[i] = 0;
        m2pf[i] = 0; p2pf[i] = 0; m2pl[i] = 0; p2pl[i] = 0;
        audf[i] = 0; audc[i] = 0; pokey_src[i] = 0;
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = (uint8_t)i; cmd_buf[2] = 0; cmd_buf[3] = 0;
        __apu_write(cmd_buf, 4);
    }
    sizem = 0; grafm = 0; colbk = 0; prior = 0; vdelay = 0; gractl = 0; consol_out = 0;
    audctl = 0; irqen = 0; irqst = 0xFF; kbcode = 0xFF; last_kb_seq = 0; skctl = 0;
    prng_state = 0xACE1u;
    dmactl = 0; chactl = 0; dlist = 0; hscrol = 0; vscrol = 0;
    pmbase = 0; chbase = 0xF8; nmien = 0; nmist = 0;
    dli_cnt = 0; dli_idx = 0;

    host_io[0] = 0x72; host_io[1] = 0x72; host_io[2] = 0x72; host_io[3] = 0x72;
    host_io[4] = 0xFF; host_io[5] = 0xFF; host_io[6] = 0xFF; host_io[7] = 0;
    host_io[8] = 0;    host_io[9] = 1;
    for (i = 0; i < 8; i++) vm_status[i] = 0;
    for (i = 0; i < 192; i++) row_hash[i] = 0xBEEFu;

    frame_seq = 0;
    vcount_polls = 0;
    force_redraw = 1;
    frame_start_cyc = cyc;
    next_tick_cyc = cyc + A5200_FRAME_CYC;
    mbox.next_event_cyc = next_tick_cyc;
    mbox.ctl_flags = 0;
}

int main(void) {
    uint32_t kind = mbox.op;
    uint32_t cyc  = mbox.total_cycles;

    if (kind == KIND_INIT) {
        a5200_init(cyc);
        return 0;
    }

    if (kind == KIND_TICK) {
        /* DLI mid-frame tick vs VBI end-of-frame tick! */
        if (dli_idx < dli_cnt) {
            capture_zone(dli_idx);
            dli_idx++;
            if (dli_idx < dli_cnt) {
                next_tick_cyc = frame_start_cyc + (uint32_t)dli_vy[dli_idx] * 114u;
            } else {
                next_tick_cyc = frame_start_cyc + A5200_FRAME_CYC;
            }
            if ((int32_t)(next_tick_cyc - cyc) < 120) {
                next_tick_cyc = cyc + 120u;
            }
            mbox.next_event_cyc = next_tick_cyc;
            nmist = (uint8_t)((nmist & 0x3Fu) | 0x80u); /* bit 7 = DLI! */
            {
                uint32_t ctl = (((uint8_t)(~irqst) & irqen) != 0u) ? 1u : 0u;
                if ((nmien & 0x80u) != 0u) ctl |= 2u; /* NMI edge! */
                mbox.ctl_flags = ctl;
            }
            return 0;
        }

        /* End-of-frame VBI! */
        capture_zone(dli_cnt);
        frame_start_cyc = cyc;
        vcount_polls = 0;

        /* Latch new 5200 keypad press from host_io */
        if (host_io[7] != last_kb_seq) {
            last_kb_seq = host_io[7];
            kbcode = host_io[6];
            irqst = (uint8_t)(irqst & (uint8_t)~0x40u); /* bit 6 = KBD IRQ */
        }

        /* Render frame with captured DLI zone colors! */
        render_antic_frame();

        /* Scan DLI schedule for upcoming frame */
        scan_dli_schedule();
        if (dli_cnt > 0u) {
            next_tick_cyc = frame_start_cyc + (uint32_t)dli_vy[0] * 114u;
            if ((int32_t)(next_tick_cyc - cyc) < 200) next_tick_cyc = cyc + 200u;
        } else {
            next_tick_cyc = frame_start_cyc + A5200_FRAME_CYC;
        }
        mbox.next_event_cyc = next_tick_cyc;

        nmist = (uint8_t)((nmist & 0x3Fu) | 0x40u); /* bit 6 = VBI! */
        {
            uint32_t ctl = 0;
            if ((nmien & 0x40u) != 0u) ctl |= 2u; /* NMI edge! */
            if (((uint8_t)(~irqst) & irqen) != 0u) ctl |= 1u; /* IRQ level */
            mbox.ctl_flags = ctl;
        }
        return 0;
    }

    {
        uint16_t addr = (uint16_t)(mbox.addr & 0xFFFFu);
        uint8_t  page = (uint8_t)(addr >> 8);
        uint32_t ctl  = (((uint8_t)(~irqst) & irqen) != 0u) ? 1u : 0u;

        /* $C000-$CFFF: GTIA (Atari 5200 relocated!) */
        if ((page & 0xF0u) == 0xC0u) {
            uint8_t reg = (uint8_t)(addr & 0x1Fu);
            if (kind == KIND_READ) {
                if (reg < 4u)       mbox.val = m2pf[reg];
                else if (reg < 8u)  mbox.val = p2pf[reg - 4u];
                else if (reg < 12u) mbox.val = m2pl[reg - 8u];
                else if (reg < 16u) mbox.val = p2pl[reg - 12u];
                else if (reg == 0x10u) mbox.val = (uint8_t)(host_io[4] & 1u);         /* TRIG0 (P1 Bottom Fire) */
                else if (reg == 0x11u) mbox.val = (uint8_t)((host_io[4] >> 1) & 1u);  /* TRIG1 (P2 Bottom Fire) */
                else if (reg == 0x12u || reg == 0x13u) mbox.val = 1u;
                else if (reg == 0x14u) mbox.val = 0x0Fu; /* NTSC */
                else if (reg == 0x1Fu) mbox.val = (uint8_t)(consol_out & 0x07u);
                else mbox.val = 0x0Fu;
            } else {
                uint8_t v = (uint8_t)(mbox.val & 0xFFu);
                if (reg < 4u)          hposp[reg] = v;
                else if (reg < 8u)     hposm[reg - 4u] = v;
                else if (reg < 12u)    sizep[reg - 8u] = (uint8_t)(v & 3u);
                else if (reg == 0x0Cu) sizem = v;
                else if (reg < 0x11u)  grafp[reg - 0x0Du] = v;
                else if (reg == 0x11u) grafm = v;
                else if (reg < 0x16u)  colpm[reg - 0x12u] = v;
                else if (reg < 0x1Au)  colpf[reg - 0x16u] = v;
                else if (reg == 0x1Au) colbk = v;
                else if (reg == 0x1Bu) prior = v;
                else if (reg == 0x1Cu) vdelay = v;
                else if (reg == 0x1Du) gractl = v;
                else if (reg == 0x1Eu) {
                    int k;
                    for (k = 0; k < 4; k++) { m2pf[k] = 0; p2pf[k] = 0; m2pl[k] = 0; p2pl[k] = 0; }
                } else if (reg == 0x1Fu) consol_out = v;
            }
        }
        /* $D400-$D7FF: ANTIC */
        else if ((page & 0xFCu) == 0xD4u) {
            uint8_t r = (uint8_t)(addr & 0x0Fu);
            if (kind == KIND_READ) {
                if (r == 0x0Bu) {
                    uint32_t el = cyc - frame_start_cyc;
                    uint32_t vc = el / 228u;
                    if (vc > 130u) vc = 130u;
                    mbox.val = (uint8_t)vc;
                    vcount_polls++;
                    if (vcount_polls >= 8u && (int32_t)(next_tick_cyc - cyc) > 300) {
                        ctl |= 8u; /* Idle-poll fast-forward */
                    }
                } else if (r == 0x0Fu) {
                    mbox.val = nmist;
                } else {
                    mbox.val = 0xFFu;
                }
            } else {
                uint8_t v = (uint8_t)(mbox.val & 0xFFu);
                vcount_polls = 0;
                if (r == 0x00u)      dmactl = v;
                else if (r == 0x01u) chactl = v;
                else if (r == 0x02u) dlist = (uint16_t)((dlist & 0xFF00u) | v);
                else if (r == 0x03u) dlist = (uint16_t)((dlist & 0x00FFu) | ((uint16_t)v << 8));
                else if (r == 0x04u) hscrol = v;
                else if (r == 0x05u) vscrol = v;
                else if (r == 0x07u) pmbase = v;
                else if (r == 0x09u) chbase = v;
                else if (r == 0x0Au) { /* WSYNC */ }
                else if (r == 0x0Eu) nmien = v;
                else if (r == 0x0Fu) nmist = (uint8_t)(nmist & 0x3Fu); /* NMIRES */
            }
        }
        /* $E800-$EFFF: POKEY (Atari 5200 relocated!) */
        else if ((page & 0xF8u) == 0xE8u) {
            uint8_t r = (uint8_t)(addr & 0x0Fu);
            if (kind == KIND_READ) {
                if (r < 4u) {
                    /* POT0..POT3: Authentic Atari 5200 Analog Joysticks! */
                    mbox.val = host_io[r];
                } else if (r < 8u) {
                    mbox.val = 0x72u; /* POT4..POT7 centered */
                } else if (r == 0x08u) {
                    mbox.val = 0x00u; /* ALLPOT: all ready */
                } else if (r == 0x09u) {
                    mbox.val = kbcode; /* 5200 Keypad KBCODE */
                } else if (r == 0x0Au) {
                    /* Hardware 17-bit LFSR RANDOM register */
                    uint32_t s = prng_state ^ (cyc & 0xFFu);
                    s ^= s << 7;
                    s ^= s >> 9;
                    s ^= s << 8;
                    prng_state = s ? s : 0xACE1u;
                    mbox.val = (uint8_t)(prng_state & 0xFFu);
                } else if (r == 0x0Eu) {
                    mbox.val = irqst;
                } else if (r == 0x0Fu) {
                    /* SKSTAT: bit 3 = Top Fire Button (active-LOW!), bit 2 = Keypad held */
                    uint8_t sk = 0xFFu;
                    uint8_t port = (uint8_t)(consol_out & 3u);
                    if (port == 0u && (host_io[5] & 1u) == 0u) sk &= (uint8_t)~0x08u;
                    if (port == 1u && (host_io[5] & 2u) == 0u) sk &= (uint8_t)~0x08u;
                    if ((host_io[8] & 1u) != 0u)               sk &= (uint8_t)~0x04u;
                    mbox.val = sk;
                } else {
                    mbox.val = 0xFFu;
                }
            } else {
                uint8_t v = (uint8_t)(mbox.val & 0xFFu);
                if (r < 8u) {
                    int ch = (int)(r >> 1);
                    if ((r & 1u) == 0u) audf[ch] = v;
                    else                audc[ch] = v;
                    pokey_update_voice(ch);
                } else if (r == 0x08u) {
                    audctl = v;
                    pokey_update_voice(0); pokey_update_voice(1);
                    pokey_update_voice(2); pokey_update_voice(3);
                } else if (r == 0x0Bu) {
                    /* POTGO */
                } else if (r == 0x0Eu) {
                    irqen = v;
                    irqst = (uint8_t)(irqst | (uint8_t)(~v));
                    ctl = (((uint8_t)(~irqst) & irqen) != 0u) ? 1u : 0u;
                } else if (r == 0x0Fu) {
                    skctl = v;
                }
            }
        } else if (kind == KIND_READ) {
            mbox.val = 0xFFu;
        }

        mbox.next_event_cyc = next_tick_cyc;
        mbox.ctl_flags = ctl;
        return 0;
    }
}
