/*
 * UNES — Nintendo Entertainment System (NES / Famicom) 2C02 PPU + 2A03 APU + I/O VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO NES firmware hardcoding):
 *   - COPROC_CPU_6502 @ 1.789773 MHz NTSC (29,780 cycles/frame = 262 lines * 114 cyc)
 *   - COPROC_IO_HOOK_VM trapping $2000-$401F:
 *       * $2000-$3FFF (& 7): Ricoh 2C02 PPU (Ctrl, Mask, Status, OAM, Scroll, Addr, Data)
 *       * $4000-$4013, $4015: Ricoh 2A03 4-Ch APU (Pulse 1/2 + 4 duties, Triangle, 15-bit Noise)
 *       * $4014: Instant OAM DMA (256 B from internal 2 KiB nes_ram -> oam[256])
 *       * $4016/$4017: Authentic 8-bit serial NES joypad shift registers (P1 & P2)
 *   - Video: 256x200 active window (NES Y=16..215) scaled 8:5 -> 160x200 in 25 x 8-line strips
 *     with per-strip dirty hashing, real mid-frame Sprite-0 Hit, 8x8 & 8x16 sprites,
 *     H/V/1-Screen mirroring, and dynamic 64->16 2C02 palette synced atomically on FB row 200.
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA      0

#define FB_OP_RECT        0x02
#define FB_OP_SPRITE      0x05
#define SPR_PACKED_4BPP   0x04

#define APU_W_TRIGGER     0x01
#define APU_W_PITCH       0x03
#define APU_W_VOL_PAN     0x04
#define APU_W_PARAM       0x05
#define APU_W_MASTER      0x09

#define APU_SRC_PULSE     1
#define APU_SRC_TRI       2
#define APU_SRC_LFSR      3
#define APU_GATE_ON       1
#define APU_P_DUTY        1   /* COPROC_APU_P_DUTY_SHAPE (0 is SRC_MODE) */
#define APU_P_LFSR_WIDTH  6
#define APU_P_LFSR_TAP_LO 7
#define APU_P_LFSR_TAP_HI 8
#define APU_FLAG_SOFTCLIP 2

#define KIND_READ         0
#define KIND_WRITE        1
#define KIND_TICK         2
#define KIND_INIT         3

/* NTSC 2A03 timing: 1,789,773 Hz / 60 Hz = 29,780 cycles/frame (~113.67 cyc/line) */
#define NES_FRAME_CYC     29780u
#define NES_LINE_CYC      114u
#define NES_STRIP_LINES   8u
#define NES_STRIP_CYC     912u /* 8 * 114 */

/* -------------------------------------------------------------------------
 * Shared data layout inside SLOT_VM_DATA (~13.6 KiB total!):
 *   Offset    4..2051: 2 KiB internal 6502 Work RAM ($0000-$07FF, mapped ARENA_RW)
 *   Offset 2052..4099: 2 KiB PPU Nametable VRAM ($2000-$2FFF, H/V/1-screen mirrored)
 *   Offset 4100..12291: 8 KiB Active CHR Pattern Table ($0000-$1FFF, CHR-ROM or CHR-RAM)
 * ------------------------------------------------------------------------- */
uint8_t  nes_ram[2048];
uint8_t  nt_ram[2048];
uint8_t  chr_mem[8192];
uint8_t  oam[256];

/* 24-byte IO_HOOK_VM mailbox */
uint32_t io_mbox[6];

/* Host -> VM input block:
 *   [0] joy1      (bits 0..7 active-high: A,B,Sel,Start,Up,Down,Left,Right)
 *   [1] joy2      (bits 0..7 active-high: A,B,Sel,Start,Up,Down,Left,Right)
 *   [2] mirror    (0=Horiz, 1=Vert, 2=1-Screen)
 *   [3] chr_rw    (1=CHR-RAM writable, 0=CHR-ROM read-only)
 *   [4] cfg_flags (bit0=force full redraw)
 *   [5..15] reserved */
uint8_t  host_in[16];

/* VM -> Host status block + Dynamic 16-color palette (32 B contiguous, blitted to FB row 200!):
 *   [0] frame_cnt [1] pal_gen [2] ppu_ctrl [3] ppu_mask [4] ppu_status
 *   [5] scroll_x  [6] scroll_y [7] nmi_cnt [8..15] reserved */
uint8_t  host_status[16];
uint8_t  pal16_rgb[16];

/* PPU Palette RAM ($3F00-$3F1F) & mapped 4bpp indices */
uint8_t  pal_ram[32];
uint8_t  pal_map[32];

/* Single-scanline packed 4bpp composition buffer (80 B) & BG flags (160 B) */
uint8_t  line_buf[80];
uint8_t  bg_pri[160];

/* Active sprites on current scanline (up to 8) */
uint8_t  spr_idx[8];
uint8_t  spr_row[8];

/* Per-8-line strip dirty hashes (25 strips = 200 active scanlines, NES Y=16..215) */
uint16_t strip_hash[25];
uint32_t prev_spr_mask;
uint32_t cur_spr_mask;

/* PPU state */
uint8_t  ppu_ctrl, ppu_mask, ppu_status, oam_addr, ppu_w, ppu_rbuf;
uint8_t  ppu_sx, ppu_sy, ppu_nt_xy;
uint16_t ppu_v, ppu_t;

/* Joypad serial shift registers */
uint8_t  joy_strobe, joy_sh0, joy_sh1;

/* 2A03 APU state (Pulse 1, Pulse 2, Triangle, Noise) */
uint8_t  apu_en;
uint8_t  apu_reg[16];
uint8_t  apu_len[4];
uint8_t  apu_env[4];
uint8_t  apu_env_cnt[4];

/* Frame / strip / dirty state */
uint32_t frame_start_cyc;
uint8_t  cur_strip; /* 0..24 = visible strips (NES Y=16..215), 25 = VBlank (Y=241) */
uint8_t  vram_gen, pal_dirty, pal_gen, force_all;

/* Scratch command buffer */
uint8_t  cmd_buf[20];

/* Authentic 64-color NTSC NES 2C02 Palette mapped to Uzebox BBGGGRRR */
static const uint8_t k_nes_pal64[64] = {
    /* $00-$0F (dark) */
    0x52, 0x80, 0x80, 0x81, 0x42, 0x44, 0x04, 0x03,
    0x02, 0x08, 0x08, 0x48, 0x40, 0x00, 0x00, 0x00,
    /* $10-$1F (medium) */
    0xAD, 0xC1, 0xC0, 0xC3, 0x85, 0x46, 0x06, 0x0E,
    0x14, 0x18, 0x18, 0x58, 0x90, 0x00, 0x00, 0x00,
    /* $20-$2F (bright) */
    0xFF, 0xE2, 0xE4, 0xE5, 0xE7, 0x97, 0x1F, 0x27,
    0x2E, 0x3A, 0x72, 0x7A, 0xFA, 0x52, 0x00, 0x00,
    /* $30-$3F (pastel) */
    0xFF, 0xFB, 0xF5, 0xF6, 0xF7, 0xB7, 0x7F, 0x77,
    0x76, 0xBE, 0xBC, 0xFD, 0xFE, 0xAD, 0x00, 0x00,
};

/* Authentic NES APU 32-entry length counter lookup table */
static const uint8_t k_apu_len[32] = {
    10, 254, 20,  2, 40,  4, 80,  6, 160,  8, 60, 10, 14, 12, 26, 14,
    12,  16, 24, 18, 48, 20, 96, 22, 192, 24, 72, 26, 16, 28, 32, 30
};

/* Authentic NTSC NES Noise 16-entry period table (in CPU cycles / 2) */
static const uint16_t k_noise_per[16] = {
    2, 4, 8, 16, 32, 48, 64, 80, 101, 127, 190, 254, 381, 508, 1017, 2034
};

/* -------------------------------------------------------------------------
 * Ricoh 2A03 4-Channel APU -> Native Coprocessor APU (voices 0..3)
 * ------------------------------------------------------------------------- */
static void apu4(int32_t op, int32_t a, int32_t b, int32_t c) {
    cmd_buf[0] = op; cmd_buf[1] = a; cmd_buf[2] = b; cmd_buf[3] = c;
    __apu_write(cmd_buf, 4);
}

static void apu_pitch(int32_t v, uint32_t p) {
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = v; cmd_buf[2] = 0; cmd_buf[3] = 0;
    cmd_buf[4] = p; cmd_buf[5] = p >> 8; cmd_buf[6] = p >> 16; cmd_buf[7] = p >> 24;
    __apu_write(cmd_buf, 8);
}

static void apu_sync_ch(int32_t ch) {
    int32_t en = (apu_en >> ch) & 1;
    int32_t r0 = apu_reg[ch << 2];
    int32_t r2 = apu_reg[(ch << 2) + 2];
    int32_t r3 = apu_reg[(ch << 2) + 3];
    if (!en || apu_len[ch] == 0) {
        apu4(APU_W_VOL_PAN, ch, 0, 0);
        return;
    }
    if (ch < 2) {
        int32_t t = r2 | ((r3 & 7) << 8);
        int32_t duty = (r0 >> 6) & 3;
        int32_t dv = (duty == 0) ? 32 : (duty == 1) ? 64 : (duty == 2) ? 128 : 192;
        int32_t v4 = (r0 & 16) ? (r0 & 15) : apu_env[ch];
        if (t < 8) { apu4(APU_W_VOL_PAN, ch, 0, 0); return; }
        apu4(APU_W_PARAM, ch, APU_P_DUTY, dv);
        apu_pitch(ch, (305419896u / (uint32_t)(t + 1)) * 100u);
        apu4(APU_W_VOL_PAN, ch, v4 * 15, 0);
    } else if (ch == 2) {
        int32_t t = r2 | ((r3 & 7) << 8);
        if (t < 2 || (r0 & 0x7F) == 0) { apu4(APU_W_VOL_PAN, 2, 0, 0); return; }
        apu_pitch(2, (152709948u / (uint32_t)(t + 1)) * 100u);
        apu4(APU_W_VOL_PAN, 2, 200, 0);
    } else {
        int32_t v4 = (r0 & 16) ? (r0 & 15) : apu_env[3];
        uint32_t per = k_noise_per[r2 & 15];
        apu4(APU_W_PARAM, 3, APU_P_LFSR_WIDTH, 15);
        apu4(APU_W_PARAM, 3, APU_P_LFSR_TAP_LO, (r2 & 0x80) ? 0x41 : 0x03);
        apu4(APU_W_PARAM, 3, APU_P_LFSR_TAP_HI, 0);
        apu_pitch(3, (610839792u / per) * 100u);
        apu4(APU_W_VOL_PAN, 3, v4 * 14, 0);
    }
}

static void apu_init(void) {
    int32_t v;
    apu_en = 0;
    memset(apu_reg, 0, 16);
    memset(apu_len, 0, 4);
    memset(apu_env, 15, 4);
    memset(apu_env_cnt, 0, 4);
    apu4(APU_W_MASTER, 224, APU_FLAG_SOFTCLIP, 0);
    for (v = 0; v < 4; v++) {
        memset(cmd_buf, 0, 16);
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = v;
        cmd_buf[2] = (v < 2) ? APU_SRC_PULSE : (v == 2) ? APU_SRC_TRI : APU_SRC_LFSR;
        cmd_buf[3] = 128; cmd_buf[12] = APU_GATE_ON;
        __apu_write(cmd_buf, 16);
    }
}

static void apu_frame_tick(void) {
    int32_t ch;
    for (ch = 0; ch < 4; ch++) {
        int32_t r0 = apu_reg[ch << 2];
        int32_t halt = (ch == 2) ? (r0 & 0x80) : (r0 & 0x20);
        if (!halt && apu_len[ch] > 0) {
            apu_len[ch] = (apu_len[ch] > 2) ? (apu_len[ch] - 2) : 0;
        }
        if (ch != 2 && !(r0 & 16)) {
            if (apu_env_cnt[ch] > 0) apu_env_cnt[ch]--;
            else {
                apu_env_cnt[ch] = r0 & 15;
                if (apu_env[ch] > 0) apu_env[ch]--;
                else if (r0 & 0x20)  apu_env[ch] = 15;
            }
        }
        apu_sync_ch(ch);
    }
}

/* -------------------------------------------------------------------------
 * GPU Helpers + Dynamic 32->16 NES 2C02 Palette Deduplicator
 * ------------------------------------------------------------------------- */
static void fb_rect(int32_t y, int32_t h, int32_t col) {
    memset(cmd_buf, 0, 10);
    cmd_buf[0] = FB_OP_RECT; cmd_buf[1] = col;
    cmd_buf[4] = y; cmd_buf[6] = 160; cmd_buf[8] = h;
    __fb_draw(cmd_buf, 10);
}

static void fb_spr(int32_t y, int32_t w, uint32_t off, int32_t st) {
    memset(cmd_buf, 0, 16);
    cmd_buf[0] = FB_OP_SPRITE; cmd_buf[1] = SLOT_VM_DATA; cmd_buf[2] = SPR_PACKED_4BPP;
    cmd_buf[6] = y; cmd_buf[8] = w; cmd_buf[10] = 1;
    cmd_buf[12] = off; cmd_buf[13] = off >> 8; cmd_buf[14] = st;
    __fb_draw(cmd_buf, 16);
}

static void rebuild_pal16(void) {
    uint8_t np[16];
    int32_t n = 0, i, j, chg = 0;

    /* Slot 0 = universal NES backdrop ($3F00) */
    np[n++] = k_nes_pal64[pal_ram[0] & 63];
    for (i = 0; i < 32; i++) {
        int32_t rgb = ((i & 3) == 0) ? np[0] : k_nes_pal64[pal_ram[i] & 63];
        int32_t hit = -1;
        for (j = 0; j < n; j++) {
            if (np[j] == rgb) { hit = j; break; }
        }
        if (hit >= 0) {
            pal_map[i] = hit;
        } else if (n < 16) {
            pal_map[i] = n;
            np[n++] = rgb;
        } else {
            int32_t r0 = rgb & 7, g0 = (rgb >> 3) & 7, b0 = (rgb >> 5) & 6;
            int32_t bd = 9999, bj = 0;
            for (j = 0; j < 16; j++) {
                int32_t p = np[j];
                int32_t dr = r0 - (p & 7), dg = g0 - ((p >> 3) & 7), db = b0 - ((p >> 5) & 6);
                int32_t d = dr * dr + dg * dg + db * db;
                if (d < bd) { bd = d; bj = j; }
            }
            pal_map[i] = bj;
        }
    }
    while (n < 16) np[n++] = 0;
    for (i = 0; i < 16; i++) {
        if (pal16_rgb[i] != np[i]) { pal16_rgb[i] = np[i]; chg = 1; }
    }
    if (chg) { host_status[1] = ++pal_gen; force_all = 1; fb_spr(200, 64, (uint32_t)host_status, 32); }
    pal_dirty = 0;
}

/* -------------------------------------------------------------------------
 * 2C02 PPU Nametable Mirroring & 25-Strip Renderer (NES Y=16..215 -> 160x200)
 * ------------------------------------------------------------------------- */
static int32_t nt_map(int32_t addr) {
    int32_t m = host_in[2];
    if (m == 1) return addr & 0x07FF;                          /* Vertical */
    if (m == 2) return addr & 0x03FF;                          /* 1-Screen */
    return ((addr & 0x0800) >> 1) | (addr & 0x03FF);           /* Horizontal */
}

static void compute_spr_strip_mask(void) {
    int32_t sh = (ppu_ctrl & 0x20) ? 16 : 8;
    uint32_t m = 0;
    int32_t si;
    for (si = 0; si < 64; si++) {
        int32_t sy = oam[si << 2] + 1 - 16; /* relative to visible Y=16..215 */
        int32_t y1 = sy + sh - 1, s;
        if (y1 < 0 || sy >= 200) continue;
        s = (sy < 0) ? 0 : (sy >> 3);
        y1 = (y1 > 199) ? 24 : (y1 >> 3);
        while (s <= y1) { m |= (1u << s); s++; }
    }
    cur_spr_mask = m;
}

static void render_nes_line(int32_t fy) {
    int32_t ny = fy + 16; /* NES scanline 16..215 */
    int32_t show_bg  = ppu_mask & 0x08;
    int32_t show_spr = ppu_mask & 0x10;
    int32_t bg_pat   = (ppu_ctrl & 0x10) ? 0x1000 : 0x0000;
    int32_t spr_pat  = (ppu_ctrl & 0x08) ? 0x1000 : 0x0000;
    int32_t spr_8x16 = ppu_ctrl & 0x20;
    int32_t spr_h    = spr_8x16 ? 16 : 8;
    int32_t base_x   = ((ppu_nt_xy & 1) << 8) + ppu_sx;
    int32_t base_y   = ((ppu_nt_xy & 2) ? 240 : 0) + ppu_sy;
    int32_t wy = base_y + ny;
    int32_t nty, ty, py, cur_tx = -1, p0 = 0, p1 = 0, pal_b = 0;
    int32_t dx, si, scnt = 0;

    if (wy >= 480) wy -= 480;
    nty = (wy >= 240) ? 2 : 0;
    if (nty) wy -= 240;
    ty = wy >> 3;
    py = wy & 7;

    /* 1. Background pass */
    if (show_bg) {
        for (dx = 0; dx < 160; dx++) {
            int32_t sx = (dx * 410) >> 8;
            int32_t wx = (base_x + sx) & 511;
            int32_t tx = wx >> 3; /* 0..63 across 2 horizontal nametables */
            int32_t sh, c, oc;
            if (tx != cur_tx) {
                int32_t nt = nty | ((tx >= 32) ? 1 : 0);
                int32_t ltx = tx & 31;
                int32_t nt_off = nt_map((nt << 10) + (ty << 5) + ltx);
                int32_t at_off = nt_map((nt << 10) + 0x03C0 + ((ty >> 2) << 3) + (ltx >> 2));
                int32_t tid = nt_ram[nt_off];
                int32_t at = nt_ram[at_off];
                int32_t ash = ((ty & 2) << 1) | (ltx & 2);
                int32_t pa = bg_pat + (tid << 4) + py;
                p0 = chr_mem[pa];
                p1 = chr_mem[pa + 8];
                pal_b = ((at >> ash) & 3) << 2;
                cur_tx = tx;
            }
            sh = 7 - (wx & 7);
            c = ((p0 >> sh) & 1) | (((p1 >> sh) & 1) << 1);
            if (!(ppu_mask & 2) && sx < 8) c = 0;
            oc = c ? pal_map[pal_b + c] : 0;
            bg_pri[dx] = c ? 1 : 0;
            if (dx & 1) line_buf[dx >> 1] |= oc;
            else        line_buf[dx >> 1] = oc << 4;
        }
    } else {
        memset(line_buf, 0, 80);
        memset(bg_pri, 0, 160);
    }

    /* 2. Sprites pass + real mid-frame Sprite-0 Hit detection */
    if (show_spr && (cur_spr_mask & (1u << (fy >> 3)))) {
        for (si = 0; si < 64; si++) {
            int32_t dy = ny - (oam[si << 2] + 1);
            if (dy >= 0 && dy < spr_h) {
                if (scnt < 8) {
                    spr_idx[scnt] = si;
                    spr_row[scnt] = dy;
                    scnt++;
                } else {
                    ppu_status |= 0x20; /* Sprite overflow */
                    break;
                }
            }
        }
        for (si = 0; si < scnt; si++) {
            int32_t oi = spr_idx[si] << 2;
            int32_t tid = oam[oi + 1], attr = oam[oi + 2], sx0 = oam[oi + 3];
            int32_t row = spr_row[si], pa, px;
            int32_t sp_pal = 16 + ((attr & 3) << 2);
            int32_t behind = attr & 0x20, hf = attr & 0x40;
            if (attr & 0x80) row = (spr_h - 1) - row;
            if (spr_8x16) {
                pa = ((tid & 1) << 12) + ((tid & 0xFE) << 4) + ((row >= 8) ? (16 + (row & 7)) : row);
            } else {
                pa = spr_pat + (tid << 4) + row;
            }
            p0 = chr_mem[pa]; p1 = chr_mem[pa + 8];
            if (!(p0 | p1)) continue;
            for (px = 0; px < 8; px++) {
                int32_t sx = sx0 + px, dxi, sh, c;
                if (sx >= 256) break;
                if (!(ppu_mask & 4) && sx < 8) continue;
                sh = hf ? px : (7 - px);
                c = ((p0 >> sh) & 1) | (((p1 >> sh) & 1) << 1);
                if (!c) continue;
                dxi = (sx * 5) >> 3;
                if (dxi >= 160) continue;
                if (spr_idx[si] == 0 && show_bg && (bg_pri[dxi] & 1) && sx < 255) {
                    ppu_status |= 0x40; /* Real Sprite-0 Hit! */
                }
                if (bg_pri[dxi] & 2) continue; /* Earlier sprite already won */
                bg_pri[dxi] |= 2;
                if (!behind || !(bg_pri[dxi] & 1)) {
                    int32_t oc = pal_map[sp_pal + c];
                    if (dxi & 1) line_buf[dxi >> 1] = (line_buf[dxi >> 1] & 0xF0) | oc;
                    else         line_buf[dxi >> 1] = (line_buf[dxi >> 1] & 0x0F) | (oc << 4);
                }
            }
        }
    }
    fb_spr(fy, 160, (uint32_t)line_buf, 80);
}

static void render_nes_strip(int32_t strip) {
    int32_t y0 = strip << 3, y;
    uint16_t h;
    if (pal_dirty) rebuild_pal16();

    if (!(ppu_mask & 0x18)) {
        h = (uint16_t)(0xD001u ^ pal_gen);
    } else {
        h = (uint16_t)(vram_gen ^ (pal_gen << 4) ^ (ppu_sx << 8) ^ (ppu_sy << 1)
            ^ (ppu_ctrl << 6) ^ (ppu_mask << 2) ^ (ppu_nt_xy << 11));
        if ((cur_spr_mask | prev_spr_mask) & (1u << strip)) h ^= (uint16_t)(0x5A5Au ^ host_status[0]);
    }
    if (!force_all && strip_hash[strip] == h) return;

    /* Store the hash only once the strip is drawn: a fuel-aborted strip keeps its old
     * hash and is redrawn next frame instead of staying stale. */
    if (!(ppu_mask & 0x18)) { fb_rect(y0, NES_STRIP_LINES, 0); strip_hash[strip] = h; return; }
    for (y = y0; y < y0 + 8; y++) render_nes_line(y);
    strip_hash[strip] = h;
}

/* -------------------------------------------------------------------------
 * 25-Strip Scheduler + VBlank NMI + APU Length Tick
 * ------------------------------------------------------------------------- */
static void nes_tick(void) {
    uint32_t now = io_mbox[3], nxt;

    if (cur_strip < 25) {
        int32_t s = cur_strip;
        cur_strip++;
        nxt = frame_start_cyc + (uint32_t)(cur_strip + 2) * NES_STRIP_CYC;
        if (nxt <= now) nxt = now + NES_LINE_CYC;
        io_mbox[5] = nxt;

        if (s == 0) {
            /* Start of visible frame (NES line 16): clear VBlank/Sprite0/Overflow */
            ppu_status &= 0x1F;
            if (host_in[4] & 1) force_all = 1;
            compute_spr_strip_mask();
        }
        render_nes_strip(s);
        return;
    }

    /* VBlank (NES scanline 241) */
    force_all = 0;
    prev_spr_mask = cur_spr_mask;
    ppu_status |= 0x80;
    if (ppu_ctrl & 0x80) {
        io_mbox[4] |= 2u; /* 6502 NMI edge! */
        host_status[7]++;
    }
    apu_frame_tick();

    host_status[0]++;
    host_status[2] = ppu_ctrl;
    host_status[3] = ppu_mask;
    host_status[4] = ppu_status;
    host_status[5] = ppu_sx;
    host_status[6] = ppu_sy;

    frame_start_cyc += NES_FRAME_CYC;
    if (frame_start_cyc + NES_STRIP_CYC <= now) frame_start_cyc = now;
    cur_strip = 0;
    /* Wake up at visible strip 0 (line 16 = 2 * 912 cycles into frame) */
    io_mbox[5] = frame_start_cyc + 2u * NES_STRIP_CYC;
}

/* -------------------------------------------------------------------------
 * Memory-Mapped I/O Dispatch ($2000-$401F)
 * ------------------------------------------------------------------------- */
static int32_t nes_io_rd(int32_t addr) {
    if (addr < 0x4000) {
        int32_t r = addr & 7;
        if (r == 2) {
            int32_t st = ppu_status & 0xE0;
            ppu_status &= 0x7F;
            ppu_w = 0;
            return st;
        }
        if (r == 4) return oam[oam_addr];
        if (r == 7) {
            int32_t a = ppu_v & 0x3FFF, val;
            ppu_v = (ppu_v + ((ppu_ctrl & 4) ? 32 : 1)) & 0x3FFF;
            if (a < 0x2000) { val = ppu_rbuf; ppu_rbuf = chr_mem[a]; return val; }
            if (a < 0x3F00) { val = ppu_rbuf; ppu_rbuf = nt_ram[nt_map(a)]; return val; }
            ppu_rbuf = nt_ram[nt_map(a)];
            a &= 31; if ((a & 0x13) == 0x10) a &= 15;
            return pal_ram[a];
        }
        return 0;
    }
    if (addr == 0x4015) {
        return (apu_len[0] ? 1 : 0) | (apu_len[1] ? 2 : 0)
             | (apu_len[2] ? 4 : 0) | (apu_len[3] ? 8 : 0);
    }
    if (addr == 0x4016) {
        int32_t b = joy_sh0 & 1;
        if (!joy_strobe) joy_sh0 = (joy_sh0 >> 1) | 0x80;
        return 0x40 | b;
    }
    if (addr == 0x4017) {
        int32_t b = joy_sh1 & 1;
        if (!joy_strobe) joy_sh1 = (joy_sh1 >> 1) | 0x80;
        return 0x40 | b;
    }
    return 0;
}

static void nes_io_wr(int32_t addr, int32_t val) {
    if (addr < 0x4000) {
        int32_t r = addr & 7;
        if (r == 0) {
            int32_t old_nmi = ppu_ctrl & 0x80;
            ppu_ctrl = val;
            ppu_nt_xy = val & 3;
            ppu_t = (ppu_t & 0xF3FF) | ((val & 3) << 10);
            if (!old_nmi && (val & 0x80) && (ppu_status & 0x80)) {
                io_mbox[4] |= 2u;
                host_status[7]++;
            }
        } else if (r == 1) {
            ppu_mask = val;
        } else if (r == 3) {
            oam_addr = val;
        } else if (r == 4) {
            oam[oam_addr++] = val;
        } else if (r == 5) {
            if (!ppu_w) {
                ppu_sx = val;
                ppu_t = (ppu_t & 0xFFE0) | (val >> 3);
                ppu_w = 1;
            } else {
                ppu_sy = val;
                ppu_t = (ppu_t & 0x8C1F) | ((val & 7) << 12) | ((val & 0xF8) << 2);
                ppu_w = 0;
            }
        } else if (r == 6) {
            if (!ppu_w) {
                ppu_t = (ppu_t & 0x00FF) | ((val & 0x3F) << 8);
                ppu_w = 1;
            } else {
                ppu_t = (ppu_t & 0xFF00) | val;
                ppu_v = ppu_t;
                ppu_nt_xy = (ppu_v >> 10) & 3;
                ppu_w = 0;
            }
        } else if (r == 7) {
            int32_t a = ppu_v & 0x3FFF;
            ppu_v = (ppu_v + ((ppu_ctrl & 4) ? 32 : 1)) & 0x3FFF;
            if (a < 0x2000) {
                if (host_in[3] && chr_mem[a] != val) { chr_mem[a] = val; vram_gen++; }
            } else if (a < 0x3F00) {
                int32_t mo = nt_map(a);
                if (nt_ram[mo] != val) { nt_ram[mo] = val; vram_gen++; }
            } else {
                a &= 31; if ((a & 0x13) == 0x10) a &= 15;
                val &= 63;
                if (pal_ram[a] != val) { pal_ram[a] = val; pal_dirty = 1; }
            }
        }
        return;
    }

    if (addr < 0x4010) {
        int32_t off = addr & 15, ch = off >> 2;
        apu_reg[off] = val;
        if ((off & 3) == 3 && ((apu_en >> ch) & 1)) {
            apu_len[ch] = k_apu_len[(val >> 3) & 31];
            apu_env[ch] = 15;
            apu_env_cnt[ch] = apu_reg[ch << 2] & 15;
        }
        apu_sync_ch(ch);
        return;
    }
    if (addr == 0x4014) {
        memcpy(oam, &nes_ram[(val & 7) << 8], 256);
        return;
    }
    if (addr == 0x4015) {
        int32_t ch;
        apu_en = val & 15;
        for (ch = 0; ch < 4; ch++) {
            if (!((apu_en >> ch) & 1)) apu_len[ch] = 0;
            apu_sync_ch(ch);
        }
        return;
    }
    if (addr == 0x4016) {
        joy_strobe = val & 1;
        if (joy_strobe) { joy_sh0 = host_in[0]; joy_sh1 = host_in[1]; }
    }
}

static void nes_init(void) {
    memset(nt_ram, 0, sizeof(nt_ram));
    memset(oam, 0xFF, sizeof(oam));
    memset(pal_ram, 0x0F, sizeof(pal_ram));
    memset(pal16_rgb, 0, sizeof(pal16_rgb));
    memset(host_status, 0, sizeof(host_status));
    memset(strip_hash, 0, sizeof(strip_hash));

    ppu_ctrl = 0; ppu_mask = 0; ppu_status = 0x80; oam_addr = 0; ppu_w = 0; ppu_rbuf = 0;
    ppu_sx = 0; ppu_sy = 0; ppu_nt_xy = 0; ppu_v = 0; ppu_t = 0;
    joy_strobe = 0; joy_sh0 = 0; joy_sh1 = 0;
    frame_start_cyc = io_mbox[3];
    cur_strip = 0; vram_gen = 1; pal_dirty = 1; pal_gen = 1; force_all = 1;
    prev_spr_mask = 0; cur_spr_mask = 0;
    host_status[1] = pal_gen;

    apu_init();
    rebuild_pal16();
    fb_spr(200, 64, (uint32_t)host_status, 32);
    io_mbox[4] = 0;
    io_mbox[5] = frame_start_cyc + 2u * NES_STRIP_CYC;
}

int main(void) {
    for (;;) {
        uint32_t op = io_mbox[2];
        io_mbox[4] &= 1u;
        if (op == KIND_READ)       io_mbox[1] = nes_io_rd(io_mbox[0] & 0xFFFF);
        else if (op == KIND_WRITE) nes_io_wr(io_mbox[0] & 0xFFFF, io_mbox[1] & 0xFF);
        else if (op == KIND_TICK)  nes_tick();
        else if (op == KIND_INIT)  nes_init();
        __yield();
    }
    return 0;
}
