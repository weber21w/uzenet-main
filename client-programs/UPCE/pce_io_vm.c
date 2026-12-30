/*
 * pce_io_vm.c — PC Engine-style HuC6270 VDC + HuC6260 VCE + PSG subset, as an IO-hook VM
 *
 * Client-side on generic UzeNet Coprocessor primitives (no firmware changes):
 *   - COPROC_CPU_6502: the firmware's NMOS 6502 core, NOT a HuC6280 (no MPR banking, no
 *     HuC6280/65C02 opcodes, 6502 vector layout), 8 KiB Work RAM @ $0000-$1FFF, ROM @ $C000-$FFFF
 *     (or $8000-$FFFF for 32K images). Only programs written for this map run (the built-ins).
 *   - COPROC_CMD_CPU_IO_HOOK (COPROC_IO_HOOK_VM trapping $2000-$3FFF):
 *       * $2000-$2003: HuC6270 VDC subset: 32x32 BAT, 64 BG tiles decoded from VRAM $1000-$13FF,
 *                      20 16x16 sprite patterns from VRAM $2000-$24FF, 64 SATB sprites from VRAM
 *                      $3E00 (palette, H/V flip, CGX/CGY sizes; no SPBG priority), BAT palettes,
 *                      BXR/BYR scroll, static RCR split, VBlank IRQ1, SATB DMA status/IRQ
 *       * $2400-$2405: HuC6260 VCE (9-bit GRB333 512-entry palette -> nearest of 16 master colours)
 *       * $2800-$2809: 6-channel PSG -> 4 generic APU voices @ 15,734 Hz (no DDA)
 *       * $2C00-$2C01: Timer, clocked from the CPU cycle count
 *       * $3000      : 4-bit CLR/SEL muxed pad port (TurboTap pads 1-2)
 *       * $3402-$3403: IRQ mask & status
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slots (must match main.c!) */
#define SLOT_VM_DATA   0
#define SLOT_VM_CODE   1

/* Generic GPU opcodes */
#define FB_OP_CLEAR    0x01
#define FB_OP_RECT     0x02
#define FB_OP_SPRITE   0x05
#define FB_OP_BILLBOARD 0x12  /* used for sprites: per-draw palette via LIGHT tables, H/V flip */
#define FB_OP_PAL_REMAP 0x13  /* used for BG palettes: remap raw 0..15 tile pixels per run */
#define FB_OP_LIGHT_TABLE 0x19
#define BB_FLAG_KEY    0x01
#define BB_FLAG_FLIPX  0x02
#define BB_FLAG_FLIPY  0x04
#define BB_FLAG_LIGHT  0x40

/* Arena slot holding 16 x 256 B light tables, one per sprite palette (only bytes 0..15 of
 * each are used). main.c allocates it; the VM fills it from spr_lut[] with __slot_copy. */
#define SLOT_SPR_LUT   3

/* Generic APU opcodes */
#define APU_W_TRIGGER  0x01
#define APU_W_PITCH    0x03
#define APU_W_VOL_PAN  0x04
#define APU_W_PARAM    0x05
#define APU_SRC_PULSE  1
#define APU_SRC_LFSR   3
#define APU_GATE_ON    1
#define APU_P_DUTY     1
#define APU_P_LFSR_LO  7  /* COPROC_APU_P_LFSR_TAP_LO (4 is P_VOL) */
#define APU_P_LFSR_W   6

/* IO_HOOK_VM op kinds */
#define KIND_READ      0
#define KIND_WRITE     1
#define KIND_TICK      2
#define KIND_INIT      3

/* 32,000 6502 cycles per 60 Hz frame (about 1.92 MHz; a real PC Engine runs 7.16 MHz) */
#define PCE_FRAME_CYC  32000u

/* Timer: one count per 1024 cycles of the 7,159,090 Hz HuC6280 clock (6.99 kHz). A real
 * frame is 7,159,090 / 60 = 119,318 cycles and this core's frame is PCE_FRAME_CYC = 32,000,
 * so one count is 1024 * 32000 / 119318 = 274.6 core cycles: 275 is used (0.15% slow).
 * The period is (reload + 1) counts, about 116 counts per frame. */
#define PCE_TMR_CYC    275u

/* MUST be first global (offset 4 in SLOT_VM_DATA): 8 KiB PCE Work RAM ($0000-$1FFF) */
uint8_t pce_wram[8192];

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

/* Host-written TurboPad inputs (16 bytes, uploaded once per frame by AVR):
 *   [0] pad1_dir: active-LOW b0=Up, b1=Right, b2=Down, b3=Left (high nibble 0xF)
 *   [1] pad1_btn: active-LOW b0=I,  b1=II,    b2=SEL,  b3=RUN  (high nibble 0xF)
 *   [2] pad2_dir: P2 directions (active-LOW)
 *   [3] pad2_btn: P2 buttons (active-LOW)
 *   [4] cfg_flags: b0=force_redraw */
uint8_t host_io[16];
uint8_t vm_status[8];

/* Pre-decoded 16-color chunky VRAM caches (decoded on VRAM write -> ZERO per-frame unpacking!) */
uint8_t  tile_gfx[4096];   /* 64 x (8x8) BG tiles   (VRAM $1000-$13FF) */
uint8_t  spr_gfx[5120];    /* 20 x (16x16) Sprites  (VRAM $2000-$24FF) */
uint16_t bat[1024];        /* 32 x 32 HuC6270 BAT   (VRAM $0000-$03FF) */
uint16_t satb[256];        /* 64 x 4-word SATB OAM  (VRAM $3E00-$3EFF) */

/* Scratch command buffer: holds up to 22 batched FB_OP_SPRITE ops (352 B) in ONE __fb_draw call! */
uint32_t cmd_words[90];
#define cmd_buf ((uint8_t *)cmd_words)

/* One BG row's command lists, with the constant fields filled in once at INIT:
 * 21 FB_OP_SPRITE records (8 words) and 21 FB_OP_PAL_REMAP records (7 words). */
uint16_t bg_cmd[168];
uint16_t rm_cmd[147];

/* HuC6270 VDC state */
uint8_t  vdc_ar;
uint8_t  vdc_lo;
uint8_t  vdc_status;       /* b5=VD vblank, b3=DS SATB DMA end (RR/DV/CR/OR never set) */
uint16_t vdc_mawr;
uint16_t vdc_marr;
uint16_t vdc_cr;
uint16_t vdc_rcr;          /* Raster split line (0 = none; e.g. 64+16 = fixed 16px HUD!) */
uint16_t vdc_bxr;
uint16_t vdc_byr;
uint16_t vdc_mwr;
uint8_t  vdc_polls;
uint8_t  vdc_dcr;          /* R$0F DMA control: b0 = SATB-DMA-end IRQ, b4 = SATB DMA every vblank */
uint8_t  satb_dma_pend;    /* DVSSR written: the SATB transfer ends at the next vblank */

/* HuC6260 VCE state (9-bit GRB333 -> 16-color TG-16 master palette) */
uint16_t vce_cta;
uint8_t  vce_lo;
uint8_t  vce_bg_col;       /* Mapped backdrop color (VCE entry 0) */
uint8_t  bg_lut[256];      /* VCE $000-$0FF -> master colour; [p*16+0] always = backdrop (PAL_REMAP LUTs) */
uint8_t  spr_lut[256];     /* VCE $100-$1FF -> master colour, copied to SLOT_SPR_LUT when dirty */
uint16_t spr_dirty;        /* b<p> = sprite palette p changed since the last copy */

/* HuC6280 6-channel PSG state */
uint8_t  psg_sel;
uint8_t  psg_gbal;
uint16_t psg_freq[6];
uint8_t  psg_ctrl[6];
uint8_t  psg_bal[6];
uint8_t  psg_noise[6];
uint8_t  psg_widx[6];
uint8_t  psg_duty[6];
uint8_t  psg_wave[192];    /* 6 x 32-byte 5-bit wavetable RAM */
uint8_t  apu_init_mask;
uint8_t  apu_is_lfsr;

/* HuC6280 Timer, Joypad & IRQ state */
uint8_t  tmr_reload;
uint8_t  tmr_cnt;
uint8_t  tmr_en;
uint32_t tmr_irq_cyc;      /* core cycle of the next underflow while tmr_en */
uint8_t  joy_latch;        /* b0=SEL (1=dirs, 0=btns), b1=CLR */
uint8_t  tap_idx;          /* TurboTap pad 0..4 (0 = P1 host_io[0..1], 1 = P2 host_io[2..3]) */
uint8_t  tap_armed;        /* set by a CLR write: only then does SEL 0->1 step to the next pad */
uint8_t  irq_mask;         /* b2=TIQ, b1=IRQ1(VDC), b0=IRQ2 (1=disabled!) */
uint8_t  irq_pend;         /* b2=TIQ, b1=IRQ1, b0=IRQ2 (1=pending) */
uint32_t next_tick_cyc;
uint32_t frame_cnt;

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

/* Map 9-bit HuC6260 VCE GRB333 (g=b8..6, r=b5..3, b=b2..0) -> nearest vivid 16-color TG-16 index! */
static uint8_t vce_rgb333_to_idx(uint16_t grb) {
    int g = (int)((grb >> 6) & 7u);
    int r = (int)((grb >> 3) & 7u);
    int b = (int)(grb & 7u);
    if (r == 0 && g == 0 && b == 0) return 0u;
    if (r >= 6 && g >= 6 && b >= 5) return 15u; /* White */
    if (r >= 6 && g >= 6 && b <= 2) return 10u; /* Arcade Yellow */
    if (r >= 6 && g >= 4 && b >= 1 && b <= 4) return 9u; /* Peach */
    if (r >= 5 && g >= 2 && g <= 4 && b <= 2) return 8u; /* Orange */
    if (r >= 5 && g <= 1 && b <= 2) return 11u; /* Crimson Red */
    if (r >= 5 && g <= 3 && b >= 3) return 12u; /* Hot Magenta */
    if (r >= 3 && r <= 5 && g <= 2 && b >= 4) return 13u; /* Royal Purple */
    if (r >= 3 && g <= 2 && b <= 1) return 7u;  /* Terracotta */
    if (g >= 6 && r >= 3 && b <= 2) return 6u;  /* Neon Lime */
    if (g >= 5 && r <= 2 && b >= 5) return 3u;  /* Electric Cyan */
    if (g >= 4 && r <= 3 && b <= 3) return 5u;  /* Bright Emerald */
    if (g >= 2 && r <= 1 && b <= 1) return 4u;  /* Forest Green */
    if (b >= 5 && g >= 2 && r <= 3) return 2u;  /* Sky Blue */
    if (b >= 3 && g <= 2 && r <= 2) return 1u;  /* Deep Midnight */
    return 14u; /* Cool Steel Gray */
}

/* =========================================================================
 * HuC6280 6-Channel Wavetable & Noise PSG -> 4 Generic APU Voices
 *   Channels 0..2 -> APU Voices 0..2 (PULSE with wavetable-derived duty!)
 *   Channels 3..5 -> APU Voice 3 (LFSR noise if noise_en else PULSE!)
 * ========================================================================= */
static void psg_sync_voice(uint8_t v) {
    uint8_t ch = v;
    if (v == 3u) {
        /* Pick highest-priority active channel among 4 (noise), 5 (noise), 3 */
        if ((psg_ctrl[4] & 0x80u) && (psg_ctrl[4] & 0x1Fu)) ch = 4u;
        else if ((psg_ctrl[5] & 0x80u) && (psg_ctrl[5] & 0x1Fu)) ch = 5u;
        else ch = 3u;
    }
    uint8_t ctrl = psg_ctrl[ch];
    uint8_t vol5 = (uint8_t)(ctrl & 0x1Fu);
    /* Mono output: a channel's level is the louder side of its balance (and of the global one) */
    uint8_t cb = (uint8_t)(psg_bal[ch] >> 4), cbr = (uint8_t)(psg_bal[ch] & 15u);
    uint8_t gb = (uint8_t)(psg_gbal >> 4),    gbr = (uint8_t)(psg_gbal & 15u);
    if (cbr > cb) cb = cbr;
    if (gbr > gb) gb = gbr;
    if ((ctrl & 0x80u) == 0u || vol5 == 0u || cb == 0u || gb == 0u) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = v; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        return;
    }

    uint8_t is_noise = (uint8_t)((ch >= 4u) && ((psg_noise[ch] & 0x80u) != 0u));
    uint16_t v16 = (uint16_t)(((uint16_t)vol5 * 7u * (uint16_t)cb * (uint16_t)gb) / 225u);
    uint8_t v8 = (uint8_t)((v16 > 220u) ? 220u : v16);
    if (v8 == 0u) v8 = 1u;
    uint32_t hz;
    if (is_noise) {
        uint8_t nf = (uint8_t)(psg_noise[ch] & 0x1Fu);
        uint32_t div = (uint32_t)(32u - nf);
        hz = 55000u / (div + 4u);
    } else {
        uint16_t per = (uint16_t)(psg_freq[ch] & 0x0FFFu);
        if (per == 0u) per = 4096u; /* a period of 0 counts as 4096 */
        hz = 111860u / (uint32_t)per;
    }
    if (hz < 40u) hz = 40u;
    if (hz > 6500u) hz = 6500u;
    uint32_t pinc = hz * 272974u;
    uint8_t vbit = (uint8_t)(1u << v);
    uint8_t want_lfsr = is_noise ? vbit : 0u;

    if ((apu_init_mask & vbit) == 0u || ((apu_is_lfsr & vbit) != want_lfsr)) {
        apu_init_mask |= vbit;
        if (is_noise) apu_is_lfsr |= vbit;
        else          apu_is_lfsr &= (uint8_t)~vbit;
        cmd_buf[0]  = APU_W_TRIGGER;
        cmd_buf[1]  = v;
        cmd_buf[2]  = is_noise ? APU_SRC_LFSR : APU_SRC_PULSE;
        cmd_buf[3]  = 128u;
        cmd_buf[4]  = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
        if (is_noise) {
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = v; cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x09u;
            cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = v; cmd_buf[6] = APU_P_LFSR_W;  cmd_buf[7] = 17u;
            __apu_write(cmd_buf, 8);
        }
    }
    if (!is_noise) {
        uint8_t d = psg_duty[ch];
        if (d < 24u || d > 232u) d = 128u;
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = v; cmd_buf[2] = APU_P_DUTY; cmd_buf[3] = d;
        __apu_write(cmd_buf, 4);
    }
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = v; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = v; cmd_buf[10] = v8; cmd_buf[11] = 0u;
    __apu_write(cmd_buf, 12);
}

/* =========================================================================
 * HuC6270 VRAM Write + Instant 4-Bitplane -> Chunky Cache Decode
 *   $0000-$03FF: 32x32 BAT Tilemap (1,024 words)
 *   $1000-$13FF: 64 x 8x8 BG Tiles (16 words/tile: 0..7=p0/p1, 8..15=p2/p3)
 *   $2000-$24FF: 20 x 16x16 Sprites (64 words/spr: 0..15=p0, 16..31=p1, 32..47=p2, 48..63=p3)
 *   $3E00-$3EFF: 64 x 4-word SATB Sprite Attribute Table (256 words)
 * ========================================================================= */
static void vdc_vram_write(uint16_t addr, uint16_t w) {
    addr &= 0x3FFFu;
    if (addr < 0x0400u) {
        bat[addr] = w;
        return;
    }
    if (addr >= 0x1000u && addr < 0x1400u) {
        /* 8x8 BG Tile (16 words/tile): low byte = plane 0 or 2, high byte = plane 1 or 3 */
        uint16_t rel = (uint16_t)(addr - 0x1000u);
        uint16_t tid = (uint16_t)(rel >> 4);
        uint8_t  wo  = (uint8_t)(rel & 15u);
        uint8_t  row = (uint8_t)(wo & 7u);
        uint8_t  hi  = (uint8_t)(wo >> 3); /* 0 => planes 0/1, 1 => planes 2/3 */
        uint8_t  b0  = (uint8_t)(w & 0xFFu);
        uint8_t  b1  = (uint8_t)(w >> 8);
        uint8_t *dp  = &tile_gfx[(tid << 6) | ((uint16_t)row << 3)];
        uint8_t  clr = hi ? 0x03u : 0x0Cu;
        uint8_t  sh  = hi ? 2u : 0u;
        uint8_t  x;
        for (x = 0u; x < 8u; x++) {
            uint8_t m = (uint8_t)(0x80u >> x);
            uint8_t bits = (uint8_t)(((b0 & m) ? 1u : 0u) | ((b1 & m) ? 2u : 0u));
            dp[x] = (uint8_t)((dp[x] & clr) | (bits << sh));
        }
        return;
    }
    if (addr >= 0x2000u && addr < 0x2500u) {
        /* 16x16 Sprite (64 words/sprite: 16 words per bitplane 0..3, MSB = left pixel 0!) */
        uint16_t rel = (uint16_t)(addr - 0x2000u);
        uint16_t sid = (uint16_t)(rel >> 6);
        uint8_t  pln = (uint8_t)((rel >> 4) & 3u);
        uint8_t  row = (uint8_t)(rel & 15u);
        uint8_t  bit = (uint8_t)(1u << pln);
        uint8_t  inv = (uint8_t)~bit;
        uint8_t *dp  = &spr_gfx[(sid << 8) | ((uint16_t)row << 4)];
        uint8_t  x;
        for (x = 0u; x < 16u; x++) {
            if (w & (uint16_t)(0x8000u >> x)) dp[x] |= bit;
            else                              dp[x] &= inv;
        }
        return;
    }
    if (addr >= 0x3E00u && addr < 0x3F00u) {
        satb[addr - 0x3E00u] = w;
    }
}

/* =========================================================================
 * HuC6270 Frame Renderer (160x192, 16 master colours, static RCR split)
 *   BG: tiles are drawn as raw 0..15 pixels with batched FB_OP_SPRITE, then each row
 *   is remapped through its BAT palette with one FB_OP_PAL_REMAP per run of equal
 *   palettes (BG pixel 0 maps to the backdrop in every palette).
 *   Sprites: FB_OP_BILLBOARD_Z at 1:1 with a LIGHT table per sprite palette.
 *   Cost: a full BG with 64 sprites is about 125K VM steps (the hook allows 4 x 65,535).
 * ========================================================================= */

/* Draw one BG row: ncols BAT entries of map row row_off from column tx0 (wrapping at 32)
 * at screen x = px0 + 8 * tx, y = py. Tiles go down as raw 0..15 pixels, then each run of
 * columns sharing a BAT palette is remapped through bg_lut (undrawn columns join a run).
 *   Tile numbers: 256..319 are VRAM $1000-$13FF, the only tile area decoded. The built-ins
 *   number those same tiles 1..63 (on hardware that would point into the BAT itself), so
 *   1..63 are aliases and tile 0 is their blank tile. Other tiles aren't drawn. */
static void bg_row(uint16_t row_off, int tx0, int ncols, int px0, int py) {
    uint16_t tbase = (uint16_t)((uint32_t)&tile_gfx[0]);
    uint16_t lbase = (uint16_t)((uint32_t)&bg_lut[0]);
    uint16_t *rp = bg_cmd;
    uint16_t *mp = rm_cmd;
    uint16_t cnt = 0u, nrun = 0u;
    uint8_t cur = 0xFFu;
    int run0 = 0;
    int tx;
    for (tx = 0; tx < ncols; tx++) {
        uint16_t ent = bat[row_off | (uint16_t)((tx0 + tx) & 31)];
        uint16_t n = (uint16_t)(ent & 0x0FFFu);
        if (n >= 256u) { n = (uint16_t)(n - 256u); if (n >= 64u) continue; }
        else if (n == 0u || n >= 64u) continue;
        uint8_t pal = (uint8_t)(ent >> 12);
        if (pal != cur) {
            if (cur != 0xFFu) {
                mp[1] = (uint16_t)(lbase + ((uint16_t)cur << 4));
                mp[3] = (uint16_t)(px0 + (run0 << 3));
                mp[4] = (uint16_t)py;
                mp[5] = (uint16_t)((tx - run0) << 3);
                mp += 7; nrun++;
                run0 = tx;
            }
            cur = pal;
        }
        rp[2] = (uint16_t)(px0 + (tx << 3));
        rp[3] = (uint16_t)py;
        rp[6] = (uint16_t)(tbase + (n << 6));
        rp += 8; cnt++;
    }
    if (cur == 0xFFu) cur = 0u;
    mp[1] = (uint16_t)(lbase + ((uint16_t)cur << 4));
    mp[3] = (uint16_t)(px0 + (run0 << 3));
    mp[4] = (uint16_t)py;
    mp[5] = (uint16_t)((ncols - run0) << 3);
    nrun++;
    if (cnt > 0u) __fb_draw(bg_cmd, (uint16_t)(cnt << 4));
    __fb_draw(rm_cmd, (uint16_t)(nrun * 14u));
}

static void render_vdc_frame(void) {
    /* 1. Clear: raw 0 under the BG (remapped to the backdrop), else the backdrop itself */
    cmd_buf[0] = FB_OP_CLEAR;
    cmd_buf[1] = (vdc_cr & 0x0080u) ? 0u : vce_bg_col;
    __fb_draw(cmd_buf, 2);

    uint16_t spr_base_off  = (uint16_t)((uint32_t)&spr_gfx[0]);

    /* 2. Background 32x32 BAT Tilemap ($0000-$03FF) with RCR split + smooth BXR/BYR! */
    if (vdc_cr & 0x0080u) {
        int split_y = 0;
        if (vdc_rcr > 64u && vdc_rcr < 256u) {
            split_y = (int)(vdc_rcr - 64u);
            if (split_y > 192) split_y = 192;
        }
        int split_rows = (split_y + 7) >> 3;
        int bxr = (int)(vdc_bxr & 255u);
        int byr = (int)(vdc_byr & 255u);
        int sx0 = bxr & 7;
        int sy0 = byr & 7;
        int tx_start = (bxr >> 3) & 31;
        int ncols = (sx0 != 0) ? 21 : 20;
        int nrows = (sy0 != 0) ? 25 : 24;
        int ty;

        /* 2a. Scrolled playfield rows (split_rows .. nrows-1) */
        for (ty = split_rows; ty < nrows; ty++) {
            int map_y = ((ty * 8 + byr) >> 3) & 31;
            if (split_rows > 0 && map_y < split_rows) map_y += 16; /* Never scroll fixed HUD rows into playfield! */
            bg_row((uint16_t)(map_y << 5), tx_start, ncols, -sx0, ty * 8 - sy0);
        }

        /* 2b. Fixed RCR HUD rows (0 .. split_rows-1) drawn on top with opaque backdrop bar! */
        if (split_rows > 0) {
            cmd_buf[0] = FB_OP_RECT;
            cmd_buf[1] = 0u; /* raw 0: remapped to the backdrop by bg_row */
            wr16(&cmd_buf[2], 0u); wr16(&cmd_buf[4], 0u);
            wr16(&cmd_buf[6], 160u); wr16(&cmd_buf[8], (uint16_t)(split_rows * 8));
            __fb_draw(cmd_buf, 10);
            for (ty = 0; ty < split_rows; ty++) bg_row((uint16_t)(ty << 5), 0, 20, 0, ty * 8);
        }
    }

    /* 3. SATB sprites, entry 63 first so entry 0 ends on top. Each entry is 1x1..2x4
     *    16x16 cells (CGX/CGY); SPBG (behind-BG) priority is not emulated. */
    if (vdc_cr & 0x0040u) {
        uint16_t lut_base = (uint16_t)((uint32_t)&spr_lut[0]);
        uint8_t p;
        for (p = 0u; p < 16u; p++) {
            if (spr_dirty & (uint16_t)(1u << p))
                __slot_copy(SLOT_SPR_LUT, (uint16_t)p << 8, 0xFF, lut_base + ((uint16_t)p << 4), 16);
        }
        spr_dirty = 0u;
        cmd_buf[0] = FB_OP_LIGHT_TABLE; cmd_buf[1] = SLOT_SPR_LUT; cmd_buf[2] = 16u; cmd_buf[3] = 0u;
        __fb_draw(cmd_buf, 4);

        uint8_t *cp = cmd_buf;
        uint16_t cnt = 0u;
        int s;
        for (s = 63; s >= 0; s--) {
            uint16_t base = (uint16_t)(s << 2);
            uint16_t flg_w = satb[base + 3u];
            int wc = (flg_w & 0x0100u) ? 2 : 1;
            uint8_t cgy = (uint8_t)((flg_w >> 12) & 3u);
            int hc = (cgy == 0u) ? 1 : ((cgy == 1u) ? 2 : 4);
            int sy = (int)(satb[base] & 0x03FFu) - 64;
            int sx = (int)(satb[base + 1u] & 0x03FFu) - 32;
            if (sy <= -(hc << 4) || sy >= 192 || sx <= -(wc << 4) || sx >= 160) continue;
            /* VRAM $2000 is pattern 128; the built-ins number their patterns from 0 */
            uint16_t pat = (uint16_t)((satb[base + 2u] >> 1) & 0x03FFu);
            if (pat >= 128u) pat = (uint16_t)(pat - 128u);
            pat &= (uint16_t)~((uint16_t)(wc - 1) | ((uint16_t)(hc - 1) << 1));
            uint8_t hf = (flg_w & 0x0800u) ? 1u : 0u;
            uint8_t vf = (flg_w & 0x8000u) ? 1u : 0u;
            uint8_t fl = (uint8_t)(BB_FLAG_KEY | BB_FLAG_LIGHT | (hf ? BB_FLAG_FLIPX : 0u) | (vf ? BB_FLAG_FLIPY : 0u));
            uint8_t pal = (uint8_t)(flg_w & 15u);
            int cy, cx;
            for (cy = 0; cy < hc; cy++) {
                for (cx = 0; cx < wc; cx++) {
                    uint16_t sid = (uint16_t)(pat | (uint16_t)cx | ((uint16_t)cy << 1));
                    if (sid >= 20u) continue;
                    uint16_t *wp = (uint16_t *)cp;
                    wp[0]  = (uint16_t)(FB_OP_BILLBOARD | (SLOT_VM_DATA << 8));
                    wp[1]  = (uint16_t)(spr_base_off + (sid << 8)); /* src_offset */
                    wp[2]  = 16u; wp[3] = 16u; wp[4] = 16u;         /* src_w, src_h, stride */
                    wp[5]  = (uint16_t)(sx + ((hf ? (wc - 1 - cx) : cx) << 4));
                    wp[6]  = (uint16_t)(sy + ((vf ? (hc - 1 - cy) : cy) << 4));
                    wp[7]  = 16u; wp[8] = 16u;                      /* dst_w, dst_h (1:1) */
                    wp[9]  = 0u;                                    /* depth 0, key colour 0 */
                    wp[10] = (uint16_t)(fl | ((uint16_t)pal << 8)); /* flags, light table = palette */
                    cp += 22;
                    cnt++;
                    if (cnt == 16u) {
                        __fb_draw(cmd_buf, (uint16_t)(cnt * 22u));
                        cp = cmd_buf;
                        cnt = 0u;
                    }
                }
            }
        }
        if (cnt > 0u) __fb_draw(cmd_buf, (uint16_t)(cnt * 22u));
        cmd_buf[0] = FB_OP_LIGHT_TABLE; cmd_buf[1] = 0xFFu; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __fb_draw(cmd_buf, 4);
    }
}

/* Timer: raise TIQ for every underflow up to `now` and schedule the next one */
static void tmr_update(uint32_t now) {
    if (!tmr_en || (int32_t)(now - tmr_irq_cyc) < 0) return;
    uint32_t per = ((uint32_t)tmr_reload + 1u) * PCE_TMR_CYC;
    irq_pend |= 0x04u; /* TIQ */
    tmr_irq_cyc += per * ((now - tmr_irq_cyc) / per + 1u);
}

/* Next VM event: the frame tick, or the timer underflow if that comes first */
static uint32_t next_event(void) {
    if (tmr_en && (int32_t)(tmr_irq_cyc - next_tick_cyc) < 0) return tmr_irq_cyc;
    return next_tick_cyc;
}

static uint8_t irq_ctl_flag(void) {
    /* HuC6280 IRQ mask: bit=1 disables IRQ, bit=0 enables IRQ! */
    uint8_t active = (uint8_t)(irq_pend & (uint8_t)~irq_mask & 0x07u);
    return active ? 1u : 0u; /* COPROC 6502 IRQ line = ctl bit 0 */
}

/* =========================================================================
 * COPROC_IO_HOOK_VM Main Entry Point
 * ========================================================================= */
int main(void) {
    uint8_t kind = (uint8_t)(mbox.op & 0xFFu);

    if (kind == KIND_INIT) {
        uint16_t i;
        memset(pce_wram, 0, sizeof(pce_wram)); /* power-on: also keeps pce_wram at data offset 4 */
        memset(bat, 0, sizeof(bat));
        memset(satb, 0, sizeof(satb));
        memset(tile_gfx, 0, sizeof(tile_gfx));
        memset(spr_gfx, 0, sizeof(spr_gfx));
        for (i = 0u; i < 256u; i++) {   /* identity palettes until the program writes the VCE */
            bg_lut[i] = (uint8_t)(i & 15u);
            spr_lut[i] = (uint8_t)(i & 15u);
        }
        spr_dirty = 0xFFFFu;
        memset(bg_cmd, 0, sizeof(bg_cmd));
        memset(rm_cmd, 0, sizeof(rm_cmd));
        for (i = 0u; i < 21u; i++) {
            uint16_t *r = &bg_cmd[i << 3];
            uint16_t *m = &rm_cmd[i * 7u];
            r[0] = (uint16_t)(FB_OP_SPRITE | (SLOT_VM_DATA << 8)); r[1] = 0x0001u; /* transparent */
            r[4] = 8u; r[5] = 8u; r[7] = 8u;                        /* 8x8, stride 8 */
            m[0] = (uint16_t)(FB_OP_PAL_REMAP | (SLOT_VM_DATA << 8));
            m[2] = 16u; m[6] = 8u;                                  /* 16-entry LUT, 8 rows */
        }
        for (i = 0u; i < 6u; i++) {
            psg_freq[i] = 0u; psg_ctrl[i] = 0u; psg_bal[i] = 0xFFu;
            psg_noise[i] = 0u; psg_widx[i] = 0u; psg_duty[i] = 128u;
        }
        vdc_ar = 0u; vdc_lo = 0u; vdc_status = 0u;
        vdc_mawr = 0u; vdc_marr = 0u; vdc_cr = 0u;
        vdc_rcr = 0u; vdc_bxr = 0u; vdc_byr = 0u; vdc_mwr = 0u;
        vdc_polls = 0u; vdc_dcr = 0u; satb_dma_pend = 0u;
        vce_cta = 0u; vce_lo = 0u; vce_bg_col = 0u;
        psg_sel = 0u; psg_gbal = 0xFFu;
        apu_init_mask = 0u; apu_is_lfsr = 0u;
        tmr_reload = 0u; tmr_cnt = 0u; tmr_en = 0u; tmr_irq_cyc = 0u;
        joy_latch = 0x01u; tap_idx = 0u; tap_armed = 0u;
        irq_mask = 0x00u; irq_pend = 0u;
        frame_cnt = 0u;
        next_tick_cyc = PCE_FRAME_CYC;

        /* Silence all 4 generic APU voices */
        for (i = 0u; i < 4u; i++) {
            cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = (uint8_t)i; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            __apu_write(cmd_buf, 4);
        }
        mbox.next_event_cyc = next_tick_cyc;
        mbox.ctl_flags = 0u;
        return 0;
    }

    tmr_update(mbox.total_cycles);

    if (kind == KIND_TICK) {
        if ((int32_t)(mbox.total_cycles - next_tick_cyc) >= 0) {
            /* 60 Hz VBlank Event: render frame, latch VDC VBlank status, fire IRQ1 if enabled! */
            render_vdc_frame();
            vdc_status |= 0x20u; /* VD: vblank */
            vdc_polls = 0u;
            if (vdc_cr & 0x0008u) {
                irq_pend |= 0x02u; /* IRQ1 = HuC6270 VDC */
            }
            /* SATB DMA (requested by a DVSSR write, or every vblank with DCR b4) ends in vblank */
            if (satb_dma_pend || (vdc_dcr & 0x10u)) {
                satb_dma_pend = 0u;
                vdc_status |= 0x08u; /* DS: SATB DMA end */
                if (vdc_dcr & 0x01u) irq_pend |= 0x02u;
            }
            frame_cnt++;
            vm_status[0] = (uint8_t)(frame_cnt & 0xFFu);
            vm_status[1] = (uint8_t)((frame_cnt >> 8) & 0xFFu);
            vm_status[2] = vdc_status;
            vm_status[3] = vce_bg_col;

            next_tick_cyc += PCE_FRAME_CYC; /* fixed cadence; resync only when a whole frame late */
            if ((int32_t)(mbox.total_cycles - next_tick_cyc) >= 0) next_tick_cyc = mbox.total_cycles + PCE_FRAME_CYC;
        }
        mbox.next_event_cyc = next_event();
        mbox.ctl_flags = irq_ctl_flag();
        return 0;
    }

    /* Hardware I/O Trap ($2000-$3FFF) */
    uint16_t addr = (uint16_t)(mbox.addr & 0xFFFFu);
    uint8_t  blk  = (uint8_t)((addr >> 10) & 7u); /* 0=VDC, 1=VCE, 2=PSG, 3=TMR, 4=JOY, 5=IRQ */
    uint8_t  v    = (uint8_t)(mbox.val & 0xFFu);
    uint8_t  ctl  = irq_ctl_flag();

    if (blk == 0u) {
        /* $2000-$23FF: HuC6270 VDC */
        uint8_t r = (uint8_t)(addr & 3u);
        if (kind == KIND_READ) {
            if (r == 0u) {
                mbox.val = vdc_status;
                vdc_status = 0u;
                irq_pend &= (uint8_t)~0x02u;
                ctl = irq_ctl_flag();
                /* Idle-poll fast-forward when game spins on VDC status waiting for VBlank! */
                if (++vdc_polls >= 10u && (int32_t)(next_tick_cyc - mbox.total_cycles) > 300) {
                    ctl |= 8u;
                }
            } else if (r == 2u) {
                uint16_t w = (vdc_marr < 0x0400u) ? bat[vdc_marr] : 0u;
                mbox.val = (uint8_t)(w & 0xFFu);
            } else if (r == 3u) {
                uint16_t w = (vdc_marr < 0x0400u) ? bat[vdc_marr] : 0u;
                mbox.val = (uint8_t)(w >> 8);
                vdc_marr = (uint16_t)((vdc_marr + 1u) & 0x3FFFu);
            } else {
                mbox.val = 0u;
            }
        } else {
            vdc_polls = 0u;
            if (r == 0u) {
                vdc_ar = (uint8_t)(v & 0x1Fu);
            } else if (r == 2u) {
                vdc_lo = v;
            } else if (r == 3u) {
                uint16_t w = (uint16_t)vdc_lo | ((uint16_t)v << 8);
                if (vdc_ar == 0x00u)      vdc_mawr = (uint16_t)(w & 0x3FFFu);
                else if (vdc_ar == 0x01u) vdc_marr = (uint16_t)(w & 0x3FFFu);
                else if (vdc_ar == 0x02u) {
                    vdc_vram_write(vdc_mawr, w);
                    uint8_t inc_sel = (uint8_t)((vdc_cr >> 11) & 3u);
                    uint16_t inc = (inc_sel == 0u) ? 1u : ((inc_sel == 1u) ? 32u : ((inc_sel == 2u) ? 64u : 128u));
                    vdc_mawr = (uint16_t)((vdc_mawr + inc) & 0x3FFFu);
                } else if (vdc_ar == 0x05u) vdc_cr = w;
                else if (vdc_ar == 0x0Fu)   vdc_dcr = (uint8_t)(w & 0xFFu);
                else if (vdc_ar == 0x06u)   vdc_rcr = w;
                else if (vdc_ar == 0x07u)   vdc_bxr = w;
                else if (vdc_ar == 0x08u)   vdc_byr = w;
                else if (vdc_ar == 0x09u)   vdc_mwr = w;
                else if (vdc_ar == 0x13u) {
                    /* DVSSR: SATB DMA from VRAM. Only the $3E00-$3EFF window is kept (satb[],
                     * updated on VRAM writes), so that is the table drawn whatever the source;
                     * the DS status bit and IRQ come at the next vblank. */
                    satb_dma_pend = 1u;
                }
            }
        }
    } else if (blk == 1u) {
        /* $2400-$27FF: HuC6260 VCE (9-bit GRB333 512-color palette!) */
        uint8_t r = (uint8_t)(addr & 7u);
        if (kind == KIND_READ) {
            mbox.val = 0xFFu;
        } else {
            if (r == 2u)      vce_cta = (uint16_t)((vce_cta & 0x0100u) | v);
            else if (r == 3u) vce_cta = (uint16_t)((vce_cta & 0x00FFu) | ((uint16_t)(v & 1u) << 8));
            else if (r == 4u) vce_lo = v;
            else if (r == 5u) {
                uint16_t grb = (uint16_t)vce_lo | ((uint16_t)(v & 1u) << 8);
                uint8_t idx = vce_rgb333_to_idx(grb);
                uint16_t c = vce_cta;
                if (c == 0u) {
                    /* $000 is the backdrop, which BG pixel 0 shows in every BG palette */
                    uint8_t k;
                    vce_bg_col = idx;
                    for (k = 0u; k < 16u; k++) bg_lut[(uint16_t)k << 4] = idx;
                } else if (c < 256u) {
                    if (c & 15u) bg_lut[c] = idx; /* colour 0 of BG palettes 1-15 is never shown */
                } else {
                    /* $100-$1FF: sprite palettes ($100 is sprite colour 0, transparent) */
                    spr_lut[c - 256u] = idx;
                    spr_dirty |= (uint16_t)(1u << ((c - 256u) >> 4));
                }
                vce_cta = (uint16_t)((c + 1u) & 0x01FFu);
            }
        }
    } else if (blk == 2u) {
        /* $2800-$2BFF: HuC6280 6-Channel Wavetable & Noise PSG */
        uint8_t r = (uint8_t)(addr & 0x0Fu);
        if (kind == KIND_READ) {
            mbox.val = 0x00u;
        } else {
            uint8_t ch = psg_sel;
            if (r == 0u)      psg_sel = (uint8_t)(v & 7u);
            else if (r == 1u) {
                psg_gbal = v;
                uint8_t vv;
                for (vv = 0u; vv < 4u; vv++) psg_sync_voice(vv);
            }
            else if (ch < 6u) {
                if (r == 2u)      psg_freq[ch] = (uint16_t)((psg_freq[ch] & 0x0F00u) | v);
                else if (r == 3u) psg_freq[ch] = (uint16_t)((psg_freq[ch] & 0x00FFu) | ((uint16_t)(v & 0x0Fu) << 8));
                else if (r == 4u) {
                    psg_ctrl[ch] = v;
                    if ((v & 0xC0u) == 0x40u) psg_widx[ch] = 0u; /* Reset wavetable write index! */
                } else if (r == 5u) psg_bal[ch] = v;
                else if (r == 6u) {
                    /* Write 5-bit wavetable sample & compute duty cycle from positive half! */
                    uint8_t wi = (uint8_t)(psg_widx[ch] & 31u);
                    psg_wave[(uint16_t)ch * 32u + wi] = (uint8_t)(v & 31u);
                    psg_widx[ch] = (uint8_t)((wi + 1u) & 31u);
                    if (wi == 31u) {
                        uint8_t hi_cnt = 0u, k;
                        uint8_t *wp = &psg_wave[(uint16_t)ch * 32u];
                        for (k = 0u; k < 32u; k++) if (wp[k] >= 16u) hi_cnt++;
                        psg_duty[ch] = (uint8_t)(hi_cnt << 3);
                    }
                } else if (r == 7u) psg_noise[ch] = v;
                psg_sync_voice((ch < 3u) ? ch : 3u);
            }
        }
    } else if (blk == 3u) {
        /* $2C00-$2FFF: HuC6280 Programmable Timer */
        uint8_t r = (uint8_t)(addr & 1u);
        uint32_t now = mbox.total_cycles;
        if (kind == KIND_READ) {
            if (tmr_en) {
                uint32_t c = (tmr_irq_cyc - now - 1u) / PCE_TMR_CYC;
                mbox.val = (uint8_t)((c > (uint32_t)tmr_reload) ? tmr_reload : c);
            } else {
                mbox.val = (uint8_t)(tmr_cnt & 0x7Fu);
            }
        } else {
            if (r == 0u) tmr_reload = (uint8_t)(v & 0x7Fu);
            else if ((v & 1u) && !tmr_en) {
                /* start: the count reloads now and underflows after reload + 1 counts */
                tmr_en = 1u;
                tmr_cnt = tmr_reload;
                tmr_irq_cyc = now + ((uint32_t)tmr_reload + 1u) * PCE_TMR_CYC;
            } else if (!(v & 1u) && tmr_en) {
                /* stop: hold the current count */
                uint32_t c = (tmr_irq_cyc - now - 1u) / PCE_TMR_CYC;
                tmr_cnt = (uint8_t)((c > (uint32_t)tmr_reload) ? tmr_reload : c);
                tmr_en = 0u;
            }
        }
    } else if (blk == 4u) {
        /* $3000-$33FF: Authentic TurboPad 4-bit Muxed I/O Port!
         *   SEL=1 -> low nibble = Up/Right/Down/Left (active-LOW)
         *   SEL=0 -> low nibble = I/II/SELECT/RUN    (active-LOW) */
        /* TurboTap: a CLR write selects pad 1, and each SEL 0->1 after it steps to
         * the next pad (2..5 read as nothing pressed past P2). Code that never writes
         * CLR (the built-ins) always reads pad 1. */
        if (kind == KIND_READ) {
            uint8_t nib = 0x0Fu;
            if (tap_idx < 2u) {
                uint8_t base = (uint8_t)(tap_idx << 1);
                nib = (joy_latch & 1u) ? (host_io[base] & 0x0Fu) : (host_io[base + 1u] & 0x0Fu);
            }
            mbox.val = (uint8_t)(0xB0u | nib); /* b6=0 (USA/JPN), b7=1 */
        } else {
            uint8_t nl = (uint8_t)(v & 3u);
            if (nl & 2u) { tap_idx = 0u; tap_armed = 1u; }
            else if (tap_armed && !(joy_latch & 1u) && (nl & 1u) && tap_idx < 5u) tap_idx++;
            joy_latch = nl;
        }
    } else if (blk == 5u) {
        /* $3400-$37FF: HuC6280 IRQ Control ($3402=Mask, $3403=Status/TIQ Ack) */
        uint8_t r = (uint8_t)(addr & 3u);
        if (kind == KIND_READ) {
            if (r == 2u)      mbox.val = irq_mask;
            else if (r == 3u) mbox.val = irq_pend;
            else              mbox.val = 0xFFu;
        } else {
            if (r == 2u)      irq_mask = (uint8_t)(v & 0x07u);
            else if (r == 3u) irq_pend &= (uint8_t)~0x04u; /* Ack TIQ */
            ctl = irq_ctl_flag();
        }
    } else if (kind == KIND_READ) {
        mbox.val = 0xFFu;
    }

    mbox.next_event_cyc = next_event();
    mbox.ctl_flags = ctl;
    return 0;
}
