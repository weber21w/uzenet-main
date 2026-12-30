/*
 * USMS — Sega Master System / Game Gear / SG-1000 VDP + SN76489 PSG + I/O VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO SMS firmware hardcoding):
 *   - COPROC_CPU_Z80 @ 3.579545 MHz NTSC (59,659 T-states/frame, 262 lines * 228 cyc)
 *   - COPROC_IO_HOOK_FLAG_Z80_IO trapping Z80 ports $00..$FF:
 *       * $00-$06: Game Gear Start / Link / Stereo registers (when sys_mode == 1)
 *       * $3E:     Memory control (BIOS/Cart enable; bit 3 toggle traps host)
 *       * $3F:     Nationalisation / I/O port control (Export TH loopback)
 *       * $40-$7F: Read = V-Counter (even) / H-Counter (odd); Write = SN76489 PSG
 *       * $80-$BF: Even ($BE) = VDP Data; Odd ($BF) = VDP Control / Status
 *       * $C0-$FF: Even ($DC) = Joypad Port A/B; Odd ($DD) = Joypad Port B/Misc + TH
 *   - Mode 4 SMS (256x192 -> 160x192 8:5) & Game Gear (160x144 native 1:1) rendered
 *     in 24 x 8-line strips with per-strip dirty hashing + dynamic 32->16 CRAM palette;
 *     SG-1000 / legacy modes fall back automatically to native COPROC_FB_OP_TMS9918.
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef unsigned short uint16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA      0

#define FB_OP_RECT        0x02
#define FB_OP_SPRITE      0x05
#define FB_OP_TMS9918     0x10
#define SPR_PACKED_4BPP   0x04

#define APU_W_TRIGGER     0x01
#define APU_W_PITCH       0x03
#define APU_W_VOL_PAN     0x04
#define APU_W_PARAM       0x05
#define APU_W_MASTER      0x09

#define APU_SRC_PULSE     1
#define APU_SRC_LFSR      3
#define APU_GATE_ON       1
#define APU_P_LFSR_WIDTH  6
#define APU_P_LFSR_TAP_LO 7
#define APU_P_LFSR_TAP_HI 8
#define APU_FLAG_SOFTCLIP 2

#define KIND_READ         0
#define KIND_WRITE        1
#define KIND_TICK         2
#define KIND_INIT         3

#define SMS_FRAME_CYC     59659u
#define SMS_LINE_CYC      228u
#define SMS_STRIP_LINES   8u
#define SMS_STRIP_CYC     1824u /* 8 * 228 */

/* Offset 4 in SLOT_VM_DATA: 16 KiB VDP VRAM (directly read by COPROC_FB_OP_TMS9918).
 * Z80 8 KiB Work RAM lives in dedicated SLOT_RAM (slot 2) mapped at $C000-$FFFF. */
uint8_t  vdp_vram[16384];

/* 24-byte IO_HOOK_VM mailbox */
uint32_t io_mbox[6];

/* Host -> VM input block:
 *   [0] port_dc   [1] port_dd   [2] gg_start  [3] pause_seq
 *   [4] sys_mode (0=SMS, 1=GG 1:1, 2=SG TMS)  [5] cfg_flags (bit0=force redraw) */
uint8_t  host_in[16];

/* VM -> Host status block:
 *   [0] frame_cnt [1] pal_gen [2] vdp_r0 [3] vdp_r1 [4] vdp_status [5] mem_ctrl
 *   [6] mode_act  [7] irq_cnt [8..11] gpu_tms_stat/dmin/dmax/dcnt */
uint8_t  host_status[16];

/* Dynamic 16-color Uzebox BBGGGRRR palette (blitted with host_status to FB row 192) */
uint8_t  pal16_rgb[16];

/* VDP CRAM (32 B SMS RGB222, or 64 B GG RGB444) & mapped 4bpp indices */
uint8_t  cram[64];
uint8_t  cram_map[32];

/* Single-scanline packed 4bpp composition buffer (80 B) & BG priority flags (160 B) */
uint8_t  line_buf[80];
uint8_t  bg_pri[160];

/* Active sprites on current scanline (up to 8) */
uint8_t  spr_x[8];
uint16_t spr_pat[8];

/* Per-8-line strip dirty hashes & sprite overlap masks */
uint16_t strip_hash[24];
uint32_t prev_spr_mask;
uint32_t cur_spr_mask;

/* VDP registers & internal state */
uint8_t  vdp_regs[16];
uint16_t vdp_addr;
uint8_t  vdp_code, vdp_latch, vdp_first, vdp_read_buf, vdp_status, vdp_cram_latch;
uint8_t  vdp_line_cnt, vdp_line_irq, vdp_vblk_irq, vdp_vscroll;
uint8_t  mem_ctrl, io_ctrl;

/* SN76489 PSG state */
uint16_t psg_div[3];
uint8_t  psg_atten[4];
uint8_t  psg_noise, psg_lch, psg_lvol;

/* Frame / strip / dirty state */
uint32_t frame_start_cyc;
uint8_t  cur_strip, vram_gen, cram_dirty, pal_gen, prev_pause, prev_mode, force_all;

/* Scratch command buffer */
uint8_t  cmd_buf[20];

static const uint8_t k_atten_vol[16] = {
    240, 196, 160, 132, 110, 92, 76, 64, 54, 46, 38, 30, 24, 18, 12, 0
};

/* -------------------------------------------------------------------------
 * SN76489 4-Channel PSG -> Coprocessor APU
 * ------------------------------------------------------------------------- */
static uint32_t psg_pinc(uint32_t div) {
    if (!div) div = 1;
    return (305419896u / div) * 100u;
}

static void apu4(int32_t op, int32_t a, int32_t b, int32_t c) {
    cmd_buf[0] = op; cmd_buf[1] = a; cmd_buf[2] = b; cmd_buf[3] = c;
    __apu_write(cmd_buf, 4);
}

static void apu_pitch(int32_t v, uint32_t p) {
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = v; cmd_buf[2] = 0; cmd_buf[3] = 0;
    cmd_buf[4] = p; cmd_buf[5] = p >> 8; cmd_buf[6] = p >> 16; cmd_buf[7] = p >> 24;
    __apu_write(cmd_buf, 8);
}

static void psg_noise_sync(void) {
    int32_t rate = psg_noise & 3;
    uint32_t div = (rate == 3) ? (psg_div[2] ? psg_div[2] : 16) : (16u << rate);
    apu4(APU_W_PARAM, 3, APU_P_LFSR_WIDTH, 16);
    apu4(APU_W_PARAM, 3, APU_P_LFSR_TAP_LO, (psg_noise & 4) ? 9 : 1);
    apu4(APU_W_PARAM, 3, APU_P_LFSR_TAP_HI, 0);
    apu_pitch(3, psg_pinc(div) << 1);
}

static void psg_init(void) {
    int32_t v;
    apu4(APU_W_MASTER, 224, APU_FLAG_SOFTCLIP, 0);
    for (v = 0; v < 4; v++) {
        psg_atten[v] = 15;
        if (v < 3) psg_div[v] = 256;
        memset(cmd_buf, 0, 16);
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = v;
        cmd_buf[2] = (v < 3) ? APU_SRC_PULSE : APU_SRC_LFSR;
        cmd_buf[3] = 128; cmd_buf[12] = APU_GATE_ON;
        __apu_write(cmd_buf, 16);
    }
    psg_noise = 0; psg_lch = 0; psg_lvol = 0;
    psg_noise_sync();
}

static void psg_write(int32_t val) {
    int32_t is_latch = val & 0x80;
    int32_t ch;
    if (is_latch) {
        psg_lch  = (val >> 5) & 3;
        psg_lvol = (val >> 4) & 1;
    }
    ch = psg_lch;
    if (psg_lvol) {
        psg_atten[ch] = val & 15;
        apu4(APU_W_VOL_PAN, ch, k_atten_vol[val & 15], 0);
    } else if (ch < 3) {
        uint32_t d = psg_div[ch];
        d = is_latch ? ((d & 0x3F0) | (val & 15)) : ((d & 15) | ((val & 63) << 4));
        psg_div[ch] = d;
        apu_pitch(ch, psg_pinc(d));
        if (ch == 2 && (psg_noise & 3) == 3) psg_noise_sync();
    } else {
        psg_noise = val & 7;
        psg_noise_sync();
    }
}

/* -------------------------------------------------------------------------
 * GPU Draw Helpers + Dynamic 32->16 CRAM Palette Deduplicator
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

static void rebuild_pal16(int32_t is_gg) {
    uint8_t np[16];
    int32_t n = 0, i, j, chg = 0;

    for (i = 0; i < 32; i++) {
        if (is_gg) {
            int32_t lo = cram[i << 1], hi = cram[(i << 1) + 1];
            line_buf[i] = ((hi & 12) << 4) | ((lo & 0xE0) >> 2) | ((lo & 14) >> 1);
        } else {
            int32_t v = cram[i];
            int32_t r = v & 3, g = (v >> 2) & 3, b = (v >> 4) & 3;
            line_buf[i] = (b << 6) | (((g << 1) | (g >> 1)) << 3) | ((r << 1) | (r >> 1));
        }
    }

    np[n++] = line_buf[16 + (vdp_regs[7] & 15)];
    for (i = 0; i < 32; i++) {
        int32_t rgb = line_buf[i], hit = -1;
        for (j = 0; j < n; j++) {
            if (np[j] == rgb) { hit = j; break; }
        }
        if (hit >= 0) {
            cram_map[i] = hit;
        } else if (n < 16) {
            cram_map[i] = n;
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
            cram_map[i] = bj;
        }
    }
    while (n < 16) np[n++] = 0;
    for (i = 0; i < 16; i++) {
        if (pal16_rgb[i] != np[i]) { pal16_rgb[i] = np[i]; chg = 1; }
    }
    if (chg) { host_status[1] = ++pal_gen; force_all = 1; fb_spr(192, 64, (uint32_t)host_status, 32); }
    cram_dirty = 0;
}

/* -------------------------------------------------------------------------
 * Fast Tile-Outer-Loop Mode 4 Scanline Renderer (8 lines per strip)
 * ------------------------------------------------------------------------- */
static void compute_spr_strip_mask(void) {
    int32_t sat = (vdp_regs[5] & 0x7E) << 7;
    int32_t dh = ((vdp_regs[1] & 2) ? 16 : 8) << (vdp_regs[1] & 1);
    uint32_t m = 0;
    int32_t si;
    for (si = 0; si < 64; si++) {
        int32_t ry = vdp_vram[(sat + si) & 0x3FFF], y0, y1, s;
        if (ry == 0xD0) break;
        y0 = (ry >= 0xF0) ? (ry - 255) : (ry + 1);
        y1 = y0 + dh - 1;
        if (y1 < 0 || y0 >= 192) continue;
        s = (y0 < 0) ? 0 : (y0 >> 3);
        y1 = (y1 > 191) ? 23 : (y1 >> 3);
        while (s <= y1) { m |= (1u << s); s++; }
    }
    cur_spr_mask = m;
}

static void render_mode4_line(int32_t y, int32_t is_gg) {
    int32_t nt_base  = (vdp_regs[2] & 14) << 10;
    int32_t sat_base = (vdp_regs[5] & 0x7E) << 7;
    int32_t r0 = vdp_regs[0], r1 = vdp_regs[1];
    int32_t hscroll = ((r0 & 0x40) && y < 16) ? 0 : vdp_regs[8];
    int32_t sy_n = y + vdp_vscroll;
    int32_t cur_tx = -1, b0 = 0, b1 = 0, b2 = 0, b3 = 0, hf = 0, pal = 0, pri = 0;
    int32_t si, dx;
    if (sy_n >= 224) sy_n -= 224;

    for (dx = 0; dx < 160; dx++) {
        int32_t sx = is_gg ? (dx + 48) : ((dx * 410) >> 8);
        int32_t wx = (sx - hscroll) & 255;
        int32_t rv = ((r0 & 0x80) && sx >= 192) ? 1 : 0;
        int32_t key = (wx >> 3) | (rv << 7);
        int32_t sh, c, oc;
        if (key != cur_tx) {
            int32_t sy = rv ? y : sy_n;
            int32_t a = (nt_base + ((sy >> 3) << 6) + ((wx >> 3) << 1)) & 0x3FFE;
            int32_t lo = vdp_vram[a], hi = vdp_vram[a + 1];
            int32_t py = (hi & 4) ? (7 - (sy & 7)) : (sy & 7);
            a = (((lo | ((hi & 1) << 8)) << 5) + (py << 2)) & 0x3FFC;
            b0 = vdp_vram[a]; b1 = vdp_vram[a + 1]; b2 = vdp_vram[a + 2]; b3 = vdp_vram[a + 3];
            hf = hi & 2; pal = (hi & 8) ? 16 : 0; pri = (hi & 16) ? 2 : 0;
            cur_tx = key;
        }
        sh = hf ? (wx & 7) : (7 - (wx & 7));
        c = ((b0 >> sh) & 1) | (((b1 >> sh) & 1) << 1) | (((b2 >> sh) & 1) << 2) | (((b3 >> sh) & 1) << 3);
        oc = cram_map[pal + c];
        bg_pri[dx] = (c ? 1 : 0) | pri;
        if (dx & 1) line_buf[dx >> 1] |= oc;
        else        line_buf[dx >> 1] = oc << 4;
    }

    if (cur_spr_mask & (1u << (y >> 3))) {
        int32_t spr_base = (vdp_regs[6] & 4) ? 0x2000 : 0;
        int32_t spr_h = (r1 & 2) ? 16 : 8, zoom = r1 & 1, dh = spr_h << zoom, scnt = 0;
        for (si = 0; si < 64; si++) {
            int32_t ry = vdp_vram[(sat_base + si) & 0x3FFF], dy;
            if (ry == 0xD0) break;
            dy = y - ((ry >= 0xF0) ? (ry - 255) : (ry + 1));
            if (dy >= 0 && dy < dh) {
                if (scnt < 8) {
                    int32_t xa = (sat_base + 128 + (si << 1)) & 0x3FFE;
                    int32_t t = vdp_vram[xa + 1];
                    if (spr_h == 16) t &= 0xFE;
                    spr_x[scnt] = vdp_vram[xa];
                    spr_pat[scnt] = (spr_base + (t << 5) + ((dy >> zoom) << 2)) & 0x3FFC;
                    scnt++;
                } else { vdp_status |= 0x40; break; }
            }
        }
        for (si = 0; si < scnt; si++) {
            int32_t sx0 = spr_x[si] - ((r0 & 8) ? 8 : 0), pa = spr_pat[si], sw = 8 << zoom, p;
            b0 = vdp_vram[pa]; b1 = vdp_vram[pa + 1]; b2 = vdp_vram[pa + 2]; b3 = vdp_vram[pa + 3];
            if (!(b0 | b1 | b2 | b3)) continue;
            for (p = 0; p < sw; p++) {
                int32_t sx = sx0 + p, dxi, sh, c;
                if (is_gg) { dxi = sx - 48; if (dxi < 0 || dxi >= 160) continue; }
                else       { if (sx < 0 || sx >= 256) continue; dxi = (sx * 5) >> 3; if (dxi >= 160) continue; }
                sh = 7 - (p >> zoom);
                c = ((b0 >> sh) & 1) | (((b1 >> sh) & 1) << 1) | (((b2 >> sh) & 1) << 2) | (((b3 >> sh) & 1) << 3);
                if (!c) continue;
                if (bg_pri[dxi] & 4) { vdp_status |= 0x20; continue; }
                bg_pri[dxi] |= 4;
                if ((bg_pri[dxi] & 3) != 3) {
                    int32_t oc = cram_map[16 + c];
                    if (dxi & 1) line_buf[dxi >> 1] = (line_buf[dxi >> 1] & 0xF0) | oc;
                    else         line_buf[dxi >> 1] = (line_buf[dxi >> 1] & 0x0F) | (oc << 4);
                }
            }
        }
    }

    if (!is_gg && (r0 & 0x20)) {
        line_buf[0] = 0; line_buf[1] = 0; line_buf[2] &= 15;
    }
    fb_spr(y, 160, (uint32_t)line_buf, 80);
}

static void render_mode4_strip(int32_t strip, int32_t is_gg) {
    int32_t y0 = strip << 3, y;
    uint16_t h;
    if (cram_dirty) rebuild_pal16(is_gg);

    if ((vdp_regs[1] & 0x40) == 0) {
        h = (uint16_t)(0xD001u ^ pal_gen);
    } else if (is_gg && (strip < 3 || strip >= 21)) {
        h = (uint16_t)(0xD002u ^ pal_gen);
    } else {
        int32_t hs = ((vdp_regs[0] & 0x40) && y0 < 16) ? 0 : vdp_regs[8];
        h = (uint16_t)(vram_gen ^ (pal_gen << 4) ^ (hs << 8) ^ (vdp_vscroll << 1)
            ^ (vdp_regs[0] << 6) ^ (vdp_regs[1] << 2) ^ (vdp_regs[2] << 9));
        if ((cur_spr_mask | prev_spr_mask) & (1u << strip)) h ^= (uint16_t)(0x5A5Au ^ host_status[0]);
    }
    if (!force_all && strip_hash[strip] == h) return;

    /* Store the hash only once the strip is drawn: a fuel-aborted strip keeps its old
     * hash and is redrawn next frame instead of staying stale. */
    if (!(vdp_regs[1] & 0x40) || (is_gg && (strip < 3 || strip >= 21))) {
        fb_rect(y0, SMS_STRIP_LINES, 0);
        strip_hash[strip] = h;
        return;
    }
    for (y = y0; y < y0 + 8; y++) render_mode4_line(y, is_gg);
    strip_hash[strip] = h;
}

/* -------------------------------------------------------------------------
 * VDP IRQ / 24-Strip Scheduler / TMS9918A Fallback
 * ------------------------------------------------------------------------- */
static void vdp_irq_sync(void) {
    if ((vdp_vblk_irq && (vdp_regs[1] & 0x20)) || (vdp_line_irq && (vdp_regs[0] & 0x10))) {
        io_mbox[4] |= 1u;
    } else {
        io_mbox[4] &= ~1u;
    }
}

static void sms_tick(void) {
    uint32_t now = io_mbox[3], nxt;
    int32_t  sm = host_in[4];
    int32_t  mode = (sm == 2 || !(vdp_regs[0] & 4)) ? 2 : (sm == 1 ? 1 : 0);

    if (cur_strip < 24) {
        int32_t s = cur_strip;
        cur_strip++;
        nxt = frame_start_cyc + (uint32_t)cur_strip * SMS_STRIP_CYC;
        if (nxt <= now) nxt = now + SMS_LINE_CYC;
        io_mbox[5] = nxt;

        if (s == 0) {
            vdp_vscroll = vdp_regs[9];
            vdp_line_cnt = vdp_regs[10];
            if ((host_in[5] & 1) || mode != prev_mode) { force_all = 1; prev_mode = mode; }
            if (mode < 2) compute_spr_strip_mask();
        }
        /* Line IRQ before the (fuel-heavy) strip render so an aborted render can't drop it */
        if (vdp_regs[0] & 0x10) {
            if (vdp_line_cnt < SMS_STRIP_LINES) {
                vdp_line_irq = 1;
                vdp_line_cnt = vdp_regs[10];
                vdp_irq_sync();
            } else {
                vdp_line_cnt -= SMS_STRIP_LINES;
            }
        }
        if (mode < 2) render_mode4_strip(s, mode == 1);
        return;
    }

    /* VBlank (scanline 192) */
    force_all = 0;
    prev_spr_mask = cur_spr_mask;

    if (mode == 2) {
        uint32_t vo = (uint32_t)vdp_vram;
        uint32_t so = (uint32_t)(&host_status[8]);
        int32_t was_diff = (prev_mode != 2);
        cmd_buf[0] = FB_OP_TMS9918; cmd_buf[1] = SLOT_VM_DATA;
        cmd_buf[2] = vo; cmd_buf[3] = vo >> 8;
        memcpy(cmd_buf + 4, vdp_regs, 8);
        cmd_buf[12] = ((host_in[5] & 1) || was_diff) ? 1 : 0;
        cmd_buf[13] = 0;
        cmd_buf[14] = so; cmd_buf[15] = so >> 8;
        __fb_draw(cmd_buf, 16);
        vdp_status = (vdp_status & 0x80) | (host_status[8] & 0x7F);
        prev_mode = 2;
        if (was_diff) { host_status[6] = 2; fb_spr(192, 64, (uint32_t)host_status, 32); }
    }

    vdp_status |= 0x80;
    vdp_vblk_irq = 1;
    vdp_irq_sync();
    if (io_mbox[4] & 1) host_status[7]++;
    if (sm != 1 && host_in[3] != prev_pause) {
        prev_pause = host_in[3];
        io_mbox[4] |= 2u;
    }

    host_status[0]++;
    host_status[2] = vdp_regs[0];
    host_status[3] = vdp_regs[1];
    host_status[4] = vdp_status;
    host_status[5] = mem_ctrl;
    host_status[6] = mode;

    frame_start_cyc += SMS_FRAME_CYC;
    if (frame_start_cyc + SMS_STRIP_CYC <= now) frame_start_cyc = now;
    cur_strip = 0;
    io_mbox[5] = frame_start_cyc + SMS_STRIP_CYC;
}

/* -------------------------------------------------------------------------
 * Z80 I/O Port Dispatch ($00..$FF)
 * ------------------------------------------------------------------------- */
static int32_t sms_in(int32_t port) {
    if (host_in[4] == 1 && port <= 6) {
        return (port == 0) ? ((host_in[2] & 0x80) | 0x7F) : 0xFF;
    }
    if (port < 0x40) return 0xFF;
    if (port < 0x80) {
        uint32_t dt = io_mbox[3] - frame_start_cyc;
        if (port & 1) return ((dt % SMS_LINE_CYC) * 256u) / SMS_LINE_CYC;
        {
            uint32_t ln = (dt / SMS_LINE_CYC) % 262u;
            return (ln <= 0xDAu) ? ln : (ln - 6u);
        }
    }
    if (port < 0xC0) {
        vdp_first = 0;
        if (port & 1) {
            int32_t st = vdp_status;
            vdp_status = 0; vdp_vblk_irq = 0; vdp_line_irq = 0;
            vdp_irq_sync();
            return st;
        }
        {
            int32_t r = vdp_read_buf;
            vdp_read_buf = vdp_vram[vdp_addr & 0x3FFF];
            vdp_addr = (vdp_addr + 1) & 0x3FFF;
            return r;
        }
    }
    if (!(port & 1)) return host_in[0];
    return (host_in[1] & 0x3F)
        | ((io_ctrl & 2) ? 0x40 : ((io_ctrl & 0x20) ? 0x40 : 0))
        | ((io_ctrl & 8) ? 0x80 : ((io_ctrl & 0x80) ? 0x80 : 0));
}

static void sms_out(int32_t port, int32_t val) {
    if (host_in[4] == 1 && port <= 6) return;
    if (port < 0x40) {
        if (!(port & 1)) {
            int32_t pb = mem_ctrl & 8;
            mem_ctrl = val; host_status[5] = val;
            if ((val & 8) != pb) io_mbox[4] |= (4u | ((uint32_t)val << 8));
        } else {
            io_ctrl = val;
        }
        return;
    }
    if (port < 0x80) { psg_write(val); return; }
    if (port < 0xC0) {
        if (port & 1) {
            if (!vdp_first) {
                vdp_latch = val;
                vdp_addr = (vdp_addr & 0x3F00) | val;
                vdp_first = 1;
            } else {
                vdp_first = 0;
                vdp_code = (val >> 6) & 3;
                vdp_addr = ((val & 63) << 8) | vdp_latch;
                if (vdp_code == 0) {
                    vdp_read_buf = vdp_vram[vdp_addr & 0x3FFF];
                    vdp_addr = (vdp_addr + 1) & 0x3FFF;
                } else if (vdp_code == 2) {
                    int32_t r = val & 15;
                    if (r < 11) {
                        vdp_regs[r] = vdp_latch;
                        if (r == 7) cram_dirty = 1;
                        vdp_irq_sync();
                    }
                }
            }
        } else {
            vdp_first = 0;
            vdp_read_buf = val;
            if (vdp_code == 3) {
                if (host_in[4] == 1) {
                    if (!(vdp_addr & 1)) vdp_cram_latch = val;
                    else {
                        int32_t idx = vdp_addr & 0x3E;
                        if (cram[idx] != vdp_cram_latch || cram[idx + 1] != val) {
                            cram[idx] = vdp_cram_latch; cram[idx + 1] = val; cram_dirty = 1;
                        }
                    }
                } else {
                    int32_t idx = vdp_addr & 31, v6 = val & 63;
                    if (cram[idx] != v6) { cram[idx] = v6; cram_dirty = 1; }
                }
            } else {
                int32_t a = vdp_addr & 0x3FFF;
                if (vdp_vram[a] != val) {
                    vdp_vram[a] = val;
                    /* Only bump vram_gen for non-SAT writes so sprite updates don't dirty BG! */
                    int32_t sat_base = (vdp_regs[5] & 0x7E) << 7;
                    if (a < sat_base || a >= sat_base + 256) vram_gen++;
                }
            }
            vdp_addr = (vdp_addr + 1) & 0x3FFF;
        }
    }
}

static void sms_init(void) {
    memset(vdp_regs, 0, 16);
    memset(cram, 0, 64);
    memset(pal16_rgb, 0, 16);
    memset(host_status, 0, 16);
    memset(strip_hash, 0, sizeof(strip_hash));

    vdp_regs[0] = (host_in[4] == 2) ? 0 : 4;
    vdp_regs[2] = 0xFF; vdp_regs[5] = 0xFF; vdp_regs[6] = 0xFF; vdp_regs[10] = 0xFF;
    vdp_addr = 0; vdp_code = 0; vdp_latch = 0; vdp_first = 0;
    vdp_read_buf = 0; vdp_status = 0; vdp_cram_latch = 0;
    vdp_line_cnt = 0xFF; vdp_line_irq = 0; vdp_vblk_irq = 0; vdp_vscroll = 0;
    mem_ctrl = 0xA8; io_ctrl = 0xFF;
    frame_start_cyc = io_mbox[3];
    cur_strip = 0; vram_gen = 1; cram_dirty = 1; pal_gen = 1; force_all = 1;
    prev_spr_mask = 0; cur_spr_mask = 0;
    prev_pause = host_in[3]; prev_mode = 255;
    host_status[1] = pal_gen; host_status[5] = mem_ctrl; host_status[6] = host_in[4];

    psg_init();
    if (host_in[4] != 2) rebuild_pal16(host_in[4] == 1);
    fb_spr(192, 64, (uint32_t)host_status, 32);
    io_mbox[4] = 0;
    io_mbox[5] = frame_start_cyc + SMS_STRIP_CYC;
}

int main(void) {
    for (;;) {
        uint32_t op = io_mbox[2];
        io_mbox[4] &= 1u;
        if (op == KIND_READ)       io_mbox[1] = sms_in(io_mbox[0] & 0xFF);
        else if (op == KIND_WRITE) sms_out(io_mbox[0] & 0xFF, io_mbox[1] & 0xFF);
        else if (op == KIND_TICK)  sms_tick();
        else if (op == KIND_INIT)  sms_init();
        __yield();
    }
    return 0;
}
