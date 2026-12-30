/*
 * U5200 — Atari 5200 SuperSystem (1982) ANTIC + GTIA + POKEY VM (vmcc)
 *
 * Client-side on generic UzeNet Coprocessor primitives (no Atari 5200 code in the firmware):
 *   - COPROC_CPU_6502 (6502C SALLY @ 1.7897725 MHz = 29,868 cyc/frame NTSC, 262 lines x 114)
 *   - COPROC_CMD_CPU_IO_HOOK (COPROC_IO_HOOK_VM trapping $C000-$EFFF):
 *       * GTIA  ($C000-$CFFF): 128->16 colour palette, 4 players + 4 missiles (whole-frame
 *                              registers, no per-DLI P/M changes), P/M-vs-P/M collisions only
 *                              (one bounding box per object per frame; no playfield collisions),
 *                              TRIG0..3, CONSOL
 *       * ANTIC ($D400-$D7FF): display list modes 2-F + blank/LMS/JMP/JVB, fetched through the
 *                              5200 address map (RAM, cart ROM, BIOS ROM), CHBASE character sets,
 *                              DLI colour zones + DLI/VBI NMIs at their scanlines, VCOUNT.
 *                              Not emulated: HSCROL/VSCROL, WSYNC (the 6502 core can't stall),
 *                              the 4K wrap of the memory scan counter, mode 3 descenders.
 *       * POKEY ($E800-$EFFF): 4 voices -> generic APU (pulse / LFSR 4, 5, 9, 17 bit), AUDCTL
 *                              clocks and 16-bit joins (no high-pass filters, no volume-only
 *                              mode), POT0..7, SKSTAT top fire, keypad KBCODE + IRQ, RANDOM
 *                              (xorshift, not POKEY's LFSR), no timer IRQs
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
#define SLOT_FONT4     2   /* CHBASE charset squeezed to 4 px wide (mode 2/3), VM-written */
#define SLOT_FONT8     3   /* CHBASE charset as is (mode 6/7), VM-written */
#define SLOT_LUT_C1    4
#define SLOT_LUT_C2    5
#define SLOT_LUT_C3    6
#define SLOT_BIOS_ROM  7   /* $F000-$FFFF */
#define SLOT_CART_ROM  8   /* 4K/8K carts */
#define SLOT_M4_C1     9   /* mode 4/5 charset: mask of colour-1 pixels (VM-written) */
#define SLOT_M4_C2     10
#define SLOT_M4_C3     11
#define SLOT_LUT_DS    12  /* 8 px -> 4 px squeeze LUT */
#define SLOT_IDENT     13  /* identity LUT: 1bpp bytes as 8x1 glyphs */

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
#define APU_P_LFSR_LO   7  /* COPROC_APU_P_LFSR_TAP_LO (4 is P_VOL) */
#define APU_P_LFSR_W    6

/* IO_HOOK_VM mailbox op kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Atari 5200 NTSC: 1.7897725 MHz / 60 Hz = 29,868 cycles/frame (262 * 114) */
#define A5200_FRAME_CYC 29868u
#define LINE_CYC        114u
#define VBI_LINE        248u   /* VBI NMI scanline (VCOUNT 124) */
#define MAX_DLI_ZONES   12

/* Native SYS_MEMOP helpers */
#define MEMCPY(d, s, n)  __memop(0, (d), (s), (n))
#define MEMSET(d, v, n)  __memop(1, (d), (v), (n))
#define CRC32(p, n)      ((uint32_t)__memop(4, (p), (n), 0))
#define LUTMAP(d, l, n)  __memop(5, (d), (l), (n))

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

/* Host-written Atari 5200 inputs (uploaded once per frame by AVR, 11 bytes):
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
 *   [10] cart_mode: main.c g_cart_mode (0 none, 1 4K, 2 8K, 3 16K one-chip, 4 32K, 5 16K two-chip)
 *   [11..15] reserved */
uint8_t host_io[16];

/* VM status read back by AVR (8 bytes) */
uint8_t vm_status[8];

/* Per-line dirty hash, kept on the first screen line of each mode line */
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
uint8_t  pokey_w[4];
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
uint32_t vbi_cyc;      /* cycle of the last VBI (scanline 248) */
uint32_t line0_cyc;    /* cycle of scanline 0 of the frame that VBI belongs to */
uint32_t vbi_due;      /* cycle of the next VBI */
uint32_t next_tick_cyc;
uint8_t  frame_seq;
uint8_t  force_redraw;
uint8_t  cart_mode;

/* ANTIC fetch staging */
uint32_t line_words[12];   /* one playfield line (up to 48 B), 4-byte aligned */
#define line_buf ((uint8_t *)line_words)
uint32_t font_words[256];  /* 1 KiB character set staging */
#define font_buf ((uint8_t *)font_words)
uint8_t  lut_buf[256];
uint8_t  dl_cache[32];     /* display list bytes outside RAM */
uint16_t dl_cache_tag;
uint8_t  row_top[192];     /* first screen line of the mode line covering each line */
uint8_t  nib_dbl[16];      /* 4 x 1bpp pixels -> 4 x 2-wide pixels (1bpp) */
uint8_t  nib_dbl2[16];     /* 2 x 2bpp pixels -> 2 x 2-wide pixels (2bpp) */
uint8_t  m_lines[16];      /* scanlines per mode line */
uint8_t  m_bpl[16];        /* bytes per line at normal width */
uint8_t  m_nact[16];       /* bytes fetched at the current DMACTL width */
uint32_t font_sig;
uint16_t font_base;
uint8_t  font_valid;
uint8_t  font_synced;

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

/* Map Atari GTIA 8-bit color (HHHHLLL0) -> 16-color Atari 5200 NTSC palette */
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

static void pokey_voice_off(int ch) {
    cmd_buf[0] = APU_W_VOL_PAN;
    cmd_buf[1] = (uint8_t)ch;
    cmd_buf[2] = 0;
    cmd_buf[3] = 0;
    __apu_write(cmd_buf, 4);
}

/* Update one POKEY audio voice (0..3) -> generic Coprocessor APU (15,734 Hz) */
static void pokey_update_voice(int ch) {
    uint8_t c = audc[ch];
    uint8_t vol = (uint8_t)(c & 0x0Fu);
    uint8_t dist = (uint8_t)((c >> 5) & 7u);
    /* Low half of a joined 16-bit pair is silent; volume-only mode (bit 4) is a DC level
     * that would need sub-frame APU timing to be audible, so it stays muted. */
    if ((ch == 0 && (audctl & 0x10u) != 0u) || (ch == 2 && (audctl & 0x08u) != 0u) ||
        vol == 0u || (c & 0x10u) != 0u) {
        pokey_voice_off(ch);
        return;
    }

    uint32_t clk = (audctl & 1u) ? 15700u : 63921u;
    uint32_t div;
    if ((ch == 1 && (audctl & 0x10u) != 0u) || (ch == 3 && (audctl & 0x08u) != 0u)) {
        uint8_t fast = (ch == 1) ? (uint8_t)(audctl & 0x40u) : (uint8_t)(audctl & 0x20u);
        div = ((uint32_t)audf[ch] << 8) | (uint32_t)audf[ch - 1];
        if (fast) { clk = 1789790u; div += 7u; } else div += 1u;
    } else {
        uint8_t fast = (ch == 0) ? (uint8_t)(audctl & 0x40u) : ((ch == 2) ? (uint8_t)(audctl & 0x20u) : 0u);
        div = (uint32_t)audf[ch];
        if (fast) { clk = 1789790u; div += 4u; } else div += 1u;
    }
    uint32_t hz = clk / (div * 2u);
    uint8_t want_src = (dist == 5u || dist == 7u) ? APU_SRC_PULSE : APU_SRC_LFSR;
    /* AUDC bits 7-5: bit 5 pure (5-bit poly gate only), bit 6 4-bit poly, else 17-bit (9 with AUDCTL bit 7) */
    uint8_t want_w = (dist & 1u) ? 5u : ((dist & 2u) ? 4u : ((audctl & 0x80u) ? 9u : 17u));
    if (want_src == APU_SRC_LFSR) {
        hz = hz * 4u;
        if (hz < 60u) hz = 60u;
        if (hz > 7500u) hz = 7500u;
    } else {
        want_w = 0u;
        if (hz < 30u) hz = 30u;
        if (hz > 4200u) hz = 4200u;
    }
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(vol * 14u);

    if (pokey_src[ch] != want_src) {
        pokey_src[ch] = want_src;
        pokey_w[ch] = 0u;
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
        }
    }
    if (want_w != 0u && pokey_w[ch] != want_w) {
        pokey_w[ch] = want_w;
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = (uint8_t)ch;
        cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x09; /* taps 0/3: maximal for 4, 5, 9 and 17 bits */
        cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = (uint8_t)ch;
        cmd_buf[6] = APU_P_LFSR_W; cmd_buf[7] = want_w;
        __apu_write(cmd_buf, 8);
    }
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = (uint8_t)ch; cmd_buf[2] = 0; cmd_buf[3] = 0;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = (uint8_t)ch;
    cmd_buf[10] = v8; cmd_buf[11] = 0;
    __apu_write(cmd_buf, 12);
}

static void draw_rect(int x, int y, int w, int h, int col) {
    if (w <= 0 || h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (x + w > 160) w = 160 - x;
    if (w <= 0) return;
    if (y + h > 192) h = 192 - y;
    if (h <= 0) return;
    cmd_buf[0] = FB_OP_RECT;
    cmd_buf[1] = (uint8_t)col;
    wr16(&cmd_buf[2], (uint16_t)x);
    wr16(&cmd_buf[4], (uint16_t)y);
    wr16(&cmd_buf[6], (uint16_t)w);
    wr16(&cmd_buf[8], (uint16_t)h);
    __fb_draw(cmd_buf, 10);
}

static void draw_blit_row(int sy, int dy) {
    if (dy >= 192) return;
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

/* Copy row y onto the next lh-1 lines */
static void repeat_rows(int y, int lh) {
    int k;
    for (k = 1; k < lh; k++) draw_blit_row(y, y + k);
}

/* Stretch rows y..y+7 to y..y+15 (mode 5 / 7 double-height lines) */
static void double_rows(int y) {
    int k;
    for (k = 7; k >= 0; k--) {
        draw_blit_row(y + k, y + k * 2 + 1);
        draw_blit_row(y + k, y + k * 2);
    }
}

/* ---- ANTIC memory access through the 5200 address map ----
 * $0000-$3FFF RAM, $4000-$BFFF cart (as main.c maps it), $C000-$EFFF I/O (reads $FF),
 * $F000-$FFFF BIOS. 'a' never crosses a 4 KiB page here. */
static void fetch_region(uint32_t a, uint8_t *dst, int n) {
    uint32_t pg = a >> 12;
    if (pg < 4u) { MEMCPY(dst, &atari_ram[a], n); return; }
    if (pg == 15u) { __slot_copy(0xFF, dst, SLOT_BIOS_ROM, a & 0x0FFFu, n); return; }
    if (pg < 12u) {
        if (cart_mode == 1u) { __slot_copy(0xFF, dst, SLOT_CART_ROM, a & 0x0FFFu, n); return; }
        if (cart_mode == 2u) { __slot_copy(0xFF, dst, SLOT_CART_ROM, a & 0x1FFFu, n); return; }
        if (cart_mode == 3u) { if (__flash_read((a - 0x4000u) & 0x3FFFu, dst, n) == 0) return; }
        else if (cart_mode == 4u) { if (__flash_read(a - 0x4000u, dst, n) == 0) return; }
        else if (cart_mode == 5u) { if (__flash_read(((a >> 2) & 0x2000u) | (a & 0x1FFFu), dst, n) == 0) return; }
    }
    MEMSET(dst, 0xFF, n);
}

static void antic_fetch(uint32_t a, uint8_t *dst, int n) {
    while (n > 0) {
        int ch = (int)(0x1000u - (a & 0x0FFFu));
        if (ch > n) ch = n;
        fetch_region(a, dst, ch);
        dst += ch;
        n -= ch;
        a = (a + (uint32_t)ch) & 0xFFFFu;
    }
}

static uint8_t dl_rd(uint16_t a) {
    if (a < 0x4000u) return atari_ram[a];
    if ((uint16_t)(a & 0xFFE0u) != dl_cache_tag) {
        fetch_region((uint32_t)(a & 0xFFE0u), dl_cache, 32);
        dl_cache_tag = (uint16_t)(a & 0xFFE0u);
    }
    return dl_cache[a & 31u];
}

/* Display list counter: 10-bit increment, the upper 6 bits stay put */
static uint16_t dl_next(uint16_t dl) {
    return (uint16_t)((dl & 0xFC00u) | ((dl + 1u) & 0x03FFu));
}

/* Scanlines per mode line, and bytes per line at normal playfield width */
static int mode_lines(int mode) {
    if (mode == 3) return 10;
    if (mode == 5 || mode == 7) return 16;
    if (mode <= 8) return 8;
    if (mode <= 10) return 4;
    if (mode == 11 || mode == 13) return 2;
    return 1;
}

static int mode_bpl(int mode) {
    if (mode == 6 || mode == 7 || mode == 10 || mode == 11 || mode == 12) return 20;
    if (mode == 8 || mode == 9) return 10;
    return 40;
}

/* Bytes actually fetched for the DMACTL playfield width (1 narrow, 2 normal, 3 wide) */
static int width_bytes(int bpl) {
    int w = (int)(dmactl & 3u);
    if (w == 1) return bpl - bpl / 5;
    if (w == 3) return bpl + bpl / 5;
    return bpl;
}

/* line_buf[0..bpl) = the bytes shown across the 160 px window */
static void fetch_line(uint16_t lms, int bpl, int nact) {
    if (nact == bpl) {
        antic_fetch(lms, line_buf, bpl);
    } else if (nact < bpl) {
        int pad = (bpl - nact) >> 1;
        MEMSET(line_buf, 0, bpl);
        antic_fetch(lms, line_buf + pad, nact);
    } else {
        antic_fetch((uint32_t)((lms + (uint32_t)((nact - bpl) >> 1)) & 0xFFFFu), line_buf, bpl);
    }
}

/* Load the CHBASE character set (1 KiB at (CHBASE & $FC) << 8) into the glyph slots:
 * FONT8 as is (modes 6/7), FONT4 squeezed to 4 px (modes 2/3), M4_C1..C3 colour masks (4/5). */
static void font_sync(void) {
    uint16_t base = (uint16_t)((uint16_t)(chbase & 0xFCu) << 8);
    uint32_t sig;
    int c;
    font_synced = 1;
    if (base < 0x4000u) {
        sig = CRC32(&atari_ram[base], 1024);
    } else {
        if (font_valid && font_base == base) return; /* ROM: content can't change */
        sig = 0x5200u;
    }
    sig ^= (uint32_t)base << 16;
    if (font_valid && font_base == base && font_sig == sig) return;
    font_sig = sig;
    font_base = base;
    font_valid = 1;
    antic_fetch(base, font_buf, 1024);
    __slot_copy(SLOT_FONT8, 0, 0xFF, font_buf, 1024);
    __slot_copy(0xFF, lut_buf, SLOT_LUT_DS, 0, 256);
    LUTMAP(font_buf, lut_buf, 1024);
    __slot_copy(SLOT_FONT4, 0, 0xFF, font_buf, 1024);
    for (c = 0; c < 3; c++) {
        __slot_copy(0xFF, font_buf, SLOT_FONT8, 0, 1024);
        __slot_copy(0xFF, lut_buf, SLOT_LUT_C1 + c, 0, 256);
        LUTMAP(font_buf, lut_buf, 1024);
        __slot_copy(SLOT_M4_C1 + c, 0, 0xFF, font_buf, 1024);
    }
}

/* 2bpp 40-byte line in line_buf -> 160 px (modes 8, A, D, E, F) */
static void draw_c4_row_160(int y, int c0, int c1, int c2, int c3) {
    uint8_t *cb = &cmd_buf[1];
    uint32_t *d32 = &cmd_words[4]; /* == cb + 15, 4-byte aligned! */
    uint32_t any = 0;
    int i;
    for (i = 0; i < 10; i++) {
        uint32_t w = line_words[i];
        d32[i] = w;
        any |= w;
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

/* 1bpp 20-byte line in line_buf -> 160 px (modes 9, B, C) */
static void draw_1bpp_row(int y, int fg, int bg) {
    int i;
    for (i = 0; i < 20; i++) cmd_buf[15 + i] = line_buf[i];
    cmd_buf[0] = FB_OP_GLYPH_RUN;
    cmd_buf[1] = SLOT_IDENT;
    cmd_buf[2] = (uint8_t)fg;
    cmd_buf[3] = (uint8_t)bg;
    cmd_buf[4] = 8;
    cmd_buf[5] = 1;
    cmd_buf[6] = 8;
    cmd_buf[7] = 0;
    cmd_buf[8] = 1;
    cmd_buf[9] = GLYPH_OPAQUE;
    wr16(&cmd_buf[10], 0);
    wr16(&cmd_buf[12], (uint16_t)y);
    cmd_buf[14] = 20;
    __fb_draw(cmd_buf, 35);
}

static void glyph_hdr(int slot, int fg, int bg, int w, int x, int y, int cnt, int flags) {
    cmd_buf[0] = FB_OP_GLYPH_RUN;
    cmd_buf[1] = (uint8_t)slot;
    cmd_buf[2] = (uint8_t)fg;
    cmd_buf[3] = (uint8_t)bg;
    cmd_buf[4] = (uint8_t)w;
    cmd_buf[5] = 8;
    cmd_buf[6] = (uint8_t)w;
    cmd_buf[7] = 0;
    cmd_buf[8] = 8;
    cmd_buf[9] = (uint8_t)flags;
    wr16(&cmd_buf[10], (uint16_t)x);
    wr16(&cmd_buf[12], (uint16_t)y);
    cmd_buf[14] = (uint8_t)cnt;
}

/* ANTIC Mode 2/3: 40 chars x 4x8 px (hi-res glyphs squeezed to 4 px) */
static void draw_mode2_row(int y, int fg, int bg) {
    int c = 0;
    while (c < 40) {
        uint8_t inv = (uint8_t)(line_buf[c] & 0x80u);
        int start = c;
        int cnt = 0;
        while (c < 40) {
            uint8_t ch = line_buf[c];
            if ((ch & 0x80u) != inv) break;
            cmd_buf[15 + cnt] = (uint8_t)(ch & 0x7Fu);
            cnt++;
            c++;
        }
        int f = fg, b = bg;
        if (inv) {
            if (chactl & 1u) { f = (chactl & 2u) ? fg : bg; b = f; } /* blanked */
            else if (chactl & 2u) { f = bg; b = fg; }               /* inverse video */
        }
        glyph_hdr(SLOT_FONT4, f, b, 4, start * 4, y, cnt, GLYPH_OPAQUE);
        __fb_draw(cmd_buf, (unsigned)(15 + cnt));
    }
}

/* ANTIC Mode 4/5: 40 chars x 4x8 px, 2bpp glyphs; bit 7 picks PF3 for '11' pixels */
static void draw_mode4_row(int y, int bk, int p0, int p1, int p2, int p3) {
    int c;
    uint8_t anyinv = 0;
    for (c = 0; c < 40; c++) {
        uint8_t ch = line_buf[c];
        anyinv |= ch;
        cmd_buf[15 + c] = (uint8_t)(ch & 0x7Fu);
    }
    glyph_hdr(SLOT_M4_C1, p0, bk, 4, 0, y, 40, GLYPH_OPAQUE);
    __fb_draw(cmd_buf, 55);
    glyph_hdr(SLOT_M4_C2, p1, bk, 4, 0, y, 40, 0);
    __fb_draw(cmd_buf, 55);
    if ((anyinv & 0x80u) == 0u) {
        glyph_hdr(SLOT_M4_C3, p2, bk, 4, 0, y, 40, 0);
        __fb_draw(cmd_buf, 55);
        return;
    }
    c = 0;
    while (c < 40) {
        uint8_t inv = (uint8_t)(line_buf[c] & 0x80u);
        int start = c;
        int cnt = 0;
        while (c < 40 && (uint8_t)(line_buf[c] & 0x80u) == inv) {
            cmd_buf[15 + cnt] = (uint8_t)(line_buf[c] & 0x7Fu);
            cnt++;
            c++;
        }
        glyph_hdr(SLOT_M4_C3, inv ? p3 : p2, bk, 4, start * 4, y, cnt, 0);
        __fb_draw(cmd_buf, (unsigned)(15 + cnt));
    }
}

/* ANTIC Mode 6 / 7: 20 chars x 8x8 px, 64-char set, bits 7-6 pick PF0..PF3 */
static void draw_mode6_row(int y, int bg, int c0, int c1, int c2, int c3) {
    int pal[4];
    uint8_t half = (uint8_t)((chbase & 2u) ? 64u : 0u);
    pal[0] = c0; pal[1] = c1; pal[2] = c2; pal[3] = c3;
    int c = 0;
    while (c < 20) {
        uint8_t ci = (uint8_t)((line_buf[c] >> 6) & 3u);
        int start = c;
        int cnt = 0;
        while (c < 20) {
            uint8_t ch = line_buf[c];
            if (((ch >> 6) & 3u) != ci) break;
            cmd_buf[15 + cnt] = (uint8_t)((ch & 0x3Fu) + half);
            cnt++;
            c++;
        }
        glyph_hdr(SLOT_FONT8, pal[ci], bg, 8, start * 8, y, cnt, GLYPH_OPAQUE);
        __fb_draw(cmd_buf, (unsigned)(15 + cnt));
    }
}

/* Widen line_buf in place: mode 8 (10 B, 4 px/pixel), A (20 B, 2 px/pixel) -> 40 B 2bpp;
 * mode 9 (10 B 1bpp, 2 px/pixel) -> 20 B 1bpp. Runs backwards so nothing unread is overwritten. */
static void expand_line(int mode) {
    int i;
    if (mode == 8) {
        for (i = 9; i >= 0; i--) {
            uint8_t b = line_buf[i];
            line_buf[i * 4 + 3] = (uint8_t)((b & 3u) * 0x55u);
            line_buf[i * 4 + 2] = (uint8_t)(((b >> 2) & 3u) * 0x55u);
            line_buf[i * 4 + 1] = (uint8_t)(((b >> 4) & 3u) * 0x55u);
            line_buf[i * 4 + 0] = (uint8_t)((b >> 6) * 0x55u);
        }
    } else if (mode == 10) {
        for (i = 19; i >= 0; i--) {
            uint8_t b = line_buf[i];
            line_buf[i * 2 + 1] = nib_dbl2[b & 15u];
            line_buf[i * 2 + 0] = nib_dbl2[b >> 4];
        }
    } else {
        for (i = 9; i >= 0; i--) {
            uint8_t b = line_buf[i];
            line_buf[i * 2 + 1] = nib_dbl[b & 15u];
            line_buf[i * 2 + 0] = nib_dbl[b >> 4];
        }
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

/* Pre-scan Display List to find the DLI scanlines for this frame (same walk as the renderer) */
static void scan_dli_schedule(void) {
    dli_cnt = 0;
    dli_idx = 0;
    if ((dmactl & 0x20u) == 0u || (nmien & 0x80u) == 0u) return;

    uint16_t dl = dlist;
    int vy = 0;
    int steps = 0;
    while (vy < 240 && steps < 240 && dli_cnt < MAX_DLI_ZONES) {
        uint8_t op = dl_rd(dl);
        uint8_t mode = (uint8_t)(op & 0x0Fu);
        dl = dl_next(dl);
        steps++;
        int lh;
        if (mode == 0u) {
            lh = ((op >> 4) & 7) + 1;
        } else if (mode == 1u) {
            uint16_t lo = dl_rd(dl);
            uint16_t hi = dl_rd(dl_next(dl));
            dl = (uint16_t)(lo | (hi << 8));
            if (op & 0x40u) break;
            lh = 1; /* JMP takes one blank scanline */
        } else {
            if (op & 0x40u) dl = dl_next(dl_next(dl));
            lh = (int)m_lines[mode];
        }
        vy += lh;
        if ((op & 0x80u) != 0u && vy <= 240) {
            dli_vy[dli_cnt++] = (uint8_t)vy;
        }
    }
}

/* Mark the mode line that covers screen line y for redraw next frame (P/M erase) */
static void mark_row(int y) {
    if (y >= 0 && y < 192) row_hash[row_top[y]] = 0xDEADu;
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
                mark_row(y);
                if (step == 2) mark_row(y + 1);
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
                mark_row(y);
                if (step == 2) mark_row(y + 1);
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

/* One background-colour scanline (blank DL lines, DMA off, below JVB) */
static void blank_line(int y, int c_bk) {
    if (y < 0 || y >= 192) return;
    uint16_t h = (uint16_t)(0xB000u | (uint16_t)c_bk);
    row_top[y] = (uint8_t)y;
    if (h != row_hash[y]) {
        draw_rect(0, y, 160, 1, c_bk);
        row_hash[y] = h;
    }
}

/* Walk the ANTIC display list (with DLI zone colors) & render dirty mode lines */
static void render_antic_frame(void) {
    if ((host_io[9] & 1u) != 0u) {
        force_redraw = 1;
        host_io[9] = (uint8_t)(host_io[9] & 0xFEu);
    }
    if (force_redraw) {
        int i;
        for (i = 0; i < 192; i++) row_hash[i] = (uint16_t)(row_hash[i] ^ 0xFFFFu);
        font_valid = 0;
        dl_cache_tag = 1u;
        force_redraw = 0;
    }
    font_synced = 0;

    int z = 0;
    int c_bk = gtia_col(zone_col[0]);
    int c_p0 = gtia_col(zone_col[1]);
    int c_p1 = gtia_col(zone_col[2]);
    int c_p2 = gtia_col(zone_col[3]);
    int c_p3 = gtia_col(zone_col[4]);
    int vy = 0;
    int dirty = 0;

    /* DL DMA on and a playfield width set: walk the list. Otherwise every line is
     * background (hashed like blank lines, so rows redraw when DMA comes back). */
    if ((dmactl & 0x20u) != 0u && (dmactl & 0x03u) != 0u) {
        uint16_t dl = dlist;
        uint16_t lms = 0;
        int steps = 0;
        int m;
        uint32_t csalt = (uint32_t)c_bk | ((uint32_t)c_p0 << 4) | ((uint32_t)c_p1 << 8) |
                         ((uint32_t)c_p2 << 12) | ((uint32_t)c_p3 << 16);
        for (m = 2; m < 16; m++) m_nact[m] = (uint8_t)width_bytes((int)m_bpl[m]);

        while (vy < 216 && steps < 240) {
            uint8_t op = (dl < 0x4000u) ? atari_ram[dl] : dl_rd(dl);
            int mode = (int)(op & 0x0Fu);
            dl = (uint16_t)((dl & 0xFC00u) | ((dl + 1u) & 0x03FFu));
            steps++;

            if (mode == 0) {
                int cnt = ((op >> 4) & 7) + 1;
                int k;
                for (k = 0; k < cnt && vy < 216; k++, vy++) blank_line(vy - 24, c_bk);
            } else if (mode == 1) {
                uint16_t lo = dl_rd(dl);
                uint16_t hi = dl_rd(dl_next(dl));
                dl = (uint16_t)(lo | (hi << 8));
                if (op & 0x40u) break; /* JVB: rest of the frame is blank */
                blank_line(vy - 24, c_bk); /* JMP takes one blank scanline */
                vy++;
            } else {
                if (op & 0x40u) {
                    uint16_t lo = dl_rd(dl);
                    uint16_t hi = dl_rd(dl_next(dl));
                    lms = (uint16_t)(lo | (hi << 8));
                    dl = dl_next(dl_next(dl));
                }
                int lh = (int)m_lines[mode];
                int bpl = (int)m_bpl[mode];
                int nact = (int)m_nact[mode];
                int y = vy - 24;
                if (y >= 0 && y < 192) {
                    int k;
                    row_top[y] = (uint8_t)y;
                    for (k = 1; k < lh && y + k < 192; k++) row_top[y + k] = (uint8_t)y;
                    if (lh > 2 || dirty < 64) {
                        uint32_t salt = ((uint32_t)mode << 24) ^ csalt;
                        if (mode <= 7) {
                            if (!font_synced) font_sync();
                            salt ^= font_sig ^ ((uint32_t)(chactl & 3u) << 20) ^ ((uint32_t)(chbase & 2u) << 21);
                        }
                        if (nact == bpl && (uint32_t)lms + (uint32_t)bpl <= 0x4000u)
                            MEMCPY(line_buf, &atari_ram[lms], bpl);
                        else
                            fetch_line(lms, bpl, nact);
                        uint32_t hc = CRC32(line_buf, bpl) ^ salt;
                        uint16_t h = (uint16_t)((hc ^ (hc >> 16)) & 0xFFFFu);
                        if (h != row_hash[y]) {
                            if (mode == 2 || mode == 3) {
                                draw_mode2_row(y, c_p1, c_p2);
                                if (mode == 3) draw_rect(0, y + 8, 160, 2, c_p2);
                            } else if (mode == 4 || mode == 5) {
                                draw_mode4_row(y, c_bk, c_p0, c_p1, c_p2, c_p3);
                                if (mode == 5) double_rows(y);
                            } else if (mode == 6 || mode == 7) {
                                draw_mode6_row(y, c_bk, c_p0, c_p1, c_p2, c_p3);
                                if (mode == 7) double_rows(y);
                            } else if (mode == 9 || mode == 11 || mode == 12) {
                                if (mode == 9) expand_line(9);
                                draw_1bpp_row(y, c_p0, c_bk);
                                repeat_rows(y, lh);
                            } else if (mode == 15) {
                                draw_c4_row_160(y, c_p2, c_p1, c_p1, c_p1);
                            } else {
                                if (mode == 8 || mode == 10) expand_line(mode);
                                draw_c4_row_160(y, c_bk, c_p0, c_p1, c_p2);
                                repeat_rows(y, lh);
                            }
                            row_hash[y] = h;
                            for (k = 1; k < lh && y + k < 192; k++) row_hash[y + k] = 0xDEADu;
                            dirty++;
                        }
                    }
                }
                lms = (uint16_t)(lms + (uint16_t)nact);
                vy += lh;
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
                csalt = (uint32_t)c_bk | ((uint32_t)c_p0 << 4) | ((uint32_t)c_p1 << 8) |
                        ((uint32_t)c_p2 << 12) | ((uint32_t)c_p3 << 16);
            }
        }
    }
    while (vy < 216) {
        blank_line(vy - 24, c_bk);
        vy++;
    }

    render_gtia_pmg();

    frame_seq++;
    vm_status[0] = frame_seq;
    vm_status[1] = dmactl;
    vm_status[2] = (uint8_t)dirty;
    vm_status[3] = colbk;
}

/* Cycle of the DLI at the end of a mode line that ends at DL-relative line vy_end:
 * ANTIC starts the list at scanline 8 and raises the NMI on the line's last scanline. */
static uint32_t dli_time(uint8_t vy_end) {
    return vbi_cyc + ((262u - VBI_LINE) + 8u + (uint32_t)vy_end - 1u) * LINE_CYC + 10u;
}

static void a5200_init(uint32_t cyc) {
    int i;
    uint32_t *wp = (uint32_t *)atari_ram;
    for (i = 0; i < 4096; i++) wp[i] = 0;

    for (i = 0; i < 4; i++) {
        hposp[i] = 0; hposm[i] = 0; sizep[i] = 0; grafp[i] = 0;
        colpm[i] = 0; colpf[i] = 0;
        m2pf[i] = 0; p2pf[i] = 0; m2pl[i] = 0; p2pl[i] = 0;
        audf[i] = 0; audc[i] = 0; pokey_src[i] = 0; pokey_w[i] = 0;
        pokey_voice_off(i);
    }
    for (i = 0; i < 16; i++) {
        uint8_t d = 0, d2 = 0;
        if (i & 8) d |= 0xC0u;
        if (i & 4) d |= 0x30u;
        if (i & 2) d |= 0x0Cu;
        if (i & 1) d |= 0x03u;
        d2 = (uint8_t)((((i >> 2) & 3) * 0x50) | ((i & 3) * 0x05));
        nib_dbl[i] = d;
        nib_dbl2[i] = d2;
        m_lines[i] = (uint8_t)mode_lines(i);
        m_bpl[i] = (uint8_t)mode_bpl(i);
        m_nact[i] = m_bpl[i];
    }
    sizem = 0; grafm = 0; colbk = 0; prior = 0; vdelay = 0; gractl = 0; consol_out = 0;
    audctl = 0; irqen = 0; irqst = 0xFF; kbcode = 0xFF; last_kb_seq = 0; skctl = 0;
    prng_state = 0xACE1u;
    dmactl = 0; chactl = 0; dlist = 0; hscrol = 0; vscrol = 0;
    pmbase = 0; chbase = 0xF8; nmien = 0; nmist = 0;
    dli_cnt = 0; dli_idx = 0;
    cart_mode = 0; font_valid = 0; font_synced = 0; font_sig = 0; font_base = 0;
    dl_cache_tag = 1u;

    host_io[0] = 0x72; host_io[1] = 0x72; host_io[2] = 0x72; host_io[3] = 0x72;
    host_io[4] = 0xFF; host_io[5] = 0xFF; host_io[6] = 0xFF; host_io[7] = 0;
    host_io[8] = 0;    host_io[9] = 1;   host_io[10] = 0;
    for (i = 0; i < 8; i++) vm_status[i] = 0;
    for (i = 0; i < 192; i++) { row_hash[i] = 0xBEEFu; row_top[i] = (uint8_t)i; }

    frame_seq = 0;
    force_redraw = 1;
    /* The CPU starts at a VBI boundary: VCOUNT reads 124 at reset */
    vbi_cyc = cyc;
    line0_cyc = cyc - VBI_LINE * LINE_CYC;
    vbi_due = cyc + A5200_FRAME_CYC;
    next_tick_cyc = vbi_due;
    mbox.next_event_cyc = next_tick_cyc;
    mbox.ctl_flags = 0;
}

int main(void) {
    uint32_t kind = mbox.op;
    uint32_t cyc  = mbox.total_cycles;

    /* Fast path for VCOUNT ($D40B and mirrors), the register wait loops hammer:
     * VCOUNT = scanline / 2, advancing with the cycle count. */
    if (kind == KIND_READ && (mbox.addr & 0xFC0Fu) == 0xD40Bu) {
        uint32_t line = (cyc - line0_cyc) / LINE_CYC;
        if (line >= 262u) line -= 262u;
        if (line >= 262u) line = 261u;
        mbox.val = line >> 1;
        mbox.next_event_cyc = next_tick_cyc;
        mbox.ctl_flags = (((uint8_t)(~irqst) & irqen) != 0u) ? 1u : 0u;
        return 0;
    }

    if (kind == KIND_INIT) {
        a5200_init(cyc);
        return 0;
    }

    if (kind == KIND_TICK) {
        /* DLI mid-frame tick vs VBI end-of-frame tick! */
        if (dli_idx < dli_cnt) {
            capture_zone(dli_idx);
            dli_idx++;
            next_tick_cyc = (dli_idx < dli_cnt) ? dli_time(dli_vy[dli_idx]) : vbi_due;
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

        /* End-of-frame VBI (scanline 248). Keep the schedule unless the tick is far off. */
        capture_zone(dli_cnt);
        {
            uint32_t t = vbi_due;
            if ((int32_t)(cyc - t) < 0 || (cyc - t) > 2000u) t = cyc;
            vbi_cyc = t;
            line0_cyc = t - VBI_LINE * LINE_CYC;
            vbi_due = t + A5200_FRAME_CYC;
        }
        cart_mode = host_io[10];

        /* Latch new 5200 keypad press from host_io (IRQ only while IRQEN bit 6 is set) */
        if (host_io[7] != last_kb_seq) {
            last_kb_seq = host_io[7];
            kbcode = host_io[6];
            if ((irqen & 0x40u) != 0u) irqst = (uint8_t)(irqst & (uint8_t)~0x40u);
        }

        /* Render frame with captured DLI zone colors! */
        render_antic_frame();

        /* Scan DLI schedule for upcoming frame */
        scan_dli_schedule();
        if (dli_cnt > 0u) {
            next_tick_cyc = dli_time(dli_vy[0]);
            if ((int32_t)(next_tick_cyc - cyc) < 200) next_tick_cyc = cyc + 200u;
        } else {
            next_tick_cyc = vbi_due;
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
                if (r == 0x0Fu) {
                    mbox.val = nmist;
                } else {
                    mbox.val = 0xFFu;
                }
            } else {
                uint8_t v = (uint8_t)(mbox.val & 0xFFu);
                if (r == 0x00u)      dmactl = v;
                else if (r == 0x01u) chactl = v;
                else if (r == 0x02u) dlist = (uint16_t)((dlist & 0xFF00u) | v);
                else if (r == 0x03u) dlist = (uint16_t)((dlist & 0x00FFu) | ((uint16_t)v << 8));
                else if (r == 0x04u) hscrol = v;
                else if (r == 0x05u) vscrol = v;
                else if (r == 0x07u) pmbase = v;
                else if (r == 0x09u) chbase = v;
                else if (r == 0x0Au) { /* WSYNC: needs a CPU stall the 6502 core doesn't offer */ }
                else if (r == 0x0Eu) nmien = v;
                else if (r == 0x0Fu) nmist = (uint8_t)(nmist & 0x3Fu); /* NMIRES */
            }
        }
        /* $E800-$EFFF: POKEY (Atari 5200 relocated!) */
        else if ((page & 0xF8u) == 0xE8u) {
            uint8_t r = (uint8_t)(addr & 0x0Fu);
            if (kind == KIND_READ) {
                if (r < 4u) {
                    /* POT0..POT3: Atari 5200 analog joysticks */
                    mbox.val = host_io[r];
                } else if (r < 8u) {
                    mbox.val = 0x72u; /* POT4..POT7 centered */
                } else if (r == 0x08u) {
                    mbox.val = 0x00u; /* ALLPOT: all ready */
                } else if (r == 0x09u) {
                    mbox.val = kbcode; /* 5200 Keypad KBCODE */
                } else if (r == 0x0Au) {
                    /* RANDOM (xorshift stand-in for POKEY's 17-bit poly) */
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
                    if ((ch < 2 && (audctl & 0x10u) != 0u) || (ch >= 2 && (audctl & 0x08u) != 0u)) {
                        pokey_update_voice(ch & 2);       /* joined pair: both halves */
                        pokey_update_voice((ch & 2) + 1);
                    } else {
                        pokey_update_voice(ch);
                    }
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
