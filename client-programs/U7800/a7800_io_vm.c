/*
 * U7800 — Atari 7800 ProSystem MARIA GPU + TIA/POKEY Audio + 6532 RIOT VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO 7800 firmware hardcoding):
 *   - COPROC_CPU_6502 @ 1.789773 MHz NTSC (29,780 cyc/frame, 262 lines * 114 cyc)
 *   - COPROC_CPU_CTL_SET_ADDR_MAP canonicalizes:
 *       * $0000-$003F (TIA + MARIA)      -> $0400-$043F (trapped here)
 *       * $0040-$00FF / $0140-$01FF      -> $2040-$21FF (native zero-overhead 4K RAM!)
 *       * $0280-$029F (6532 RIOT)        -> $0480-$049F (trapped here)
 *       * $4000-$400F (POKEY @ $4000)    -> $0450-$045F (trapped here alongside $0450 POKEY)
 *   - Native 1:1 pixel-perfect 160x192 MARIA Display List renderer:
 *       * 4-byte Direct headers (160A 4-color, 320A 1bpp)
 *       * 5-byte Extended headers (160B 12-color 4bpp & Indirect Character/Tilemap via CHBASE)
 *       * Holey DMA (H8/H16), Kangaroo mode, real mid-frame DLI (6502 NMI) per zone!
 *       * Dynamic 25->16 Atari 128-color NTSC -> Uzebox BBGGGRRR palette on FB meta row 192
 *   - Dual-channel TIA ($0015-$001A) + 4-channel POKEY ($4000/$0450) -> 4 native APU voices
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
#define APU_SRC_LFSR      3
#define APU_GATE_ON       9 /* COPROC_APU_GATE_ON | COPROC_APU_GATE_RST_ENV */
#define APU_P_LFSR_WIDTH  6
#define APU_P_LFSR_TAP_LO 7
#define APU_P_LFSR_TAP_HI 8
#define APU_FLAG_SOFTCLIP 2

#define KIND_READ         0
#define KIND_WRITE        1
#define KIND_TICK         2
#define KIND_INIT         3

#define A78_FRAME_CYC     29780u
#define A78_LINE_CYC      96u

/* -------------------------------------------------------------------------
 * Shared data layout inside SLOT_VM_DATA:
 *   Offset 4..4099:       4 KiB Atari 7800 System RAM ($1800-$27FF + ZP/Stack)
 *   Offset ~4100..~4880:  VM state, mailbox, palettes, line_buf + 384 B stack
 *   Offset gfx_off..end:  Dynamic MARIA ROM/GFX mirror (16 KiB on 30K arena,
 *                         or FULL 48 KiB $4000-$FFFF on 64K arena!)
 * ------------------------------------------------------------------------- */
uint8_t  ram_4k[4096];

/* 24-byte IO_HOOK_VM mailbox */
uint32_t io_mbox[6];

/* Host -> VM input block:
 *   [0] swcha       (active-low $0280: P1 U/D/L/R bits 4..7, P2 U/D/L/R bits 0..3; 0xFF=idle)
 *   [1] swchb       (active-low $0282: bit0=Reset, bit1=Select, bit3=Pause, 6/7=Diff; 0xFF=idle)
 *   [2] p1_btns     (active-high: bit0=Btn1/Right, bit1=Btn2/Left)
 *   [3] p2_btns     (active-high: bit0=Btn1/Right, bit1=Btn2/Left)
 *   [4] cfg_flags   (bit0=force redraw, bit1=pokey_present)
 *   [5] gfx_base_hi (high byte of ROM/GFX window start: 0x40/0x80/0xC0)
 *   [6] gfx_size_hi (high byte of ROM/GFX window size:  0xC0=48K, 0x80=32K, 0x40=16K)
 *   [7] gfx_off_lo  (low byte of ROM/GFX buffer offset inside SLOT_VM_DATA)
 *   [8] gfx_off_hi  (high byte of ROM/GFX buffer offset inside SLOT_VM_DATA)
 *   [9..15] reserved */
uint8_t  host_in[16];

/* VM -> Host status + live 16-color palette (32 B contiguous, blitted to FB row 192):
 *   [0] frame_cnt [1] pal_gen [2] maria_ctrl [3] dli_cnt [4] mstat
 *   [5] dpph      [6] dppl    [7] zones_drawn [8..15] reserved */
uint8_t  host_status[16];
uint8_t  pal16_rgb[16];

/* MARIA registers ($20..$3F) & dynamic palette map */
uint8_t  maria[32];
uint8_t  pal_map[32];

/* 4-line zone composition buffer (4 x 80 B = 320 B) & dirty zone hashes */
uint8_t  zone_buf[320];
uint32_t zone_hash[32];

/* Pre-parsed Display List for current zone (parsed once per zone, not per scanline!) */
uint8_t  zdl_lo[32], zdl_hi[32], zdl_w[32], zdl_pal[32], zdl_fl[32], zdl_x[32];

/* TIA & POKEY audio state */
uint8_t  tia_audc[2], tia_audf[2], tia_audv[2];
uint8_t  pokey_audf[4], pokey_audc[4], pokey_audctl;
uint8_t  pokey_active;

/* 6532 RIOT timer state */
uint32_t riot_start_cyc;
uint16_t riot_prescale;
uint8_t  riot_load;

/* MARIA frame / zone state */
uint32_t frame_start_cyc;
uint16_t dll_ptr;
uint16_t cur_y;
uint8_t  in_vblank, pal_dirty, pal_gen, zones_drawn, zone_idx;
uint8_t  y_origin, first_act_y;

/* Scratch command buffer */
uint8_t  cmd_buf[20];

/* Authentic 128-color Atari 7800 NTSC Palette (16 hues x 8 lumas) -> Uzebox BBGGGRRR */
static const uint8_t k_atari_ntsc[128] = {
    /* 0: Gray */       0x00, 0x00, 0x49, 0x52, 0x92, 0xAD, 0xDB, 0xFF,
    /* 1: Gold */       0x02, 0x0A, 0x13, 0x1B, 0x25, 0x36, 0x3F, 0x7F,
    /* 2: Orange */     0x03, 0x0B, 0x14, 0x1D, 0x26, 0x2F, 0x37, 0x77,
    /* 3: Red-Orange */ 0x04, 0x05, 0x0E, 0x16, 0x1F, 0x27, 0x6F, 0x77,
    /* 4: Red */        0x04, 0x05, 0x06, 0x07, 0x4F, 0x57, 0x9F, 0xBF,
    /* 5: Magenta */    0x44, 0x45, 0x86, 0x87, 0x8F, 0x97, 0xDF, 0xFF,
    /* 6: Purple */     0x42, 0x82, 0x83, 0x85, 0xCC, 0xCD, 0xD6, 0xF7,
    /* 7: Indigo */     0x40, 0x81, 0x82, 0xC3, 0xC4, 0xCD, 0xD5, 0xF6,
    /* 8: Blue */       0x40, 0x80, 0xC0, 0xC1, 0xC9, 0xD2, 0xEB, 0xF5,
    /* 9: Sky Blue */   0x40, 0x88, 0xC8, 0xD0, 0xD9, 0xE2, 0xEC, 0xFD,
    /* A: Cyan */       0x48, 0x50, 0x98, 0xD8, 0xE0, 0xEA, 0xFA, 0xFE,
    /* B: Teal */       0x08, 0x50, 0x58, 0x60, 0xA8, 0xB2, 0xBC, 0xFD,
    /* C: Green */      0x08, 0x10, 0x18, 0x20, 0x29, 0x72, 0x7B, 0xBE,
    /* D: Yel-Green */  0x08, 0x11, 0x19, 0x22, 0x32, 0x3B, 0x7C, 0xBF,
    /* E: Olive-Gold */ 0x09, 0x12, 0x1B, 0x24, 0x2D, 0x36, 0x76, 0xBF,
    /* F: Tan */        0x0A, 0x13, 0x1C, 0x25, 0x2E, 0x37, 0x77, 0xBF,
};

/* -------------------------------------------------------------------------
 * TIA ($0015-$001A) + POKEY ($4000/$0450) Audio -> 4 Native APU Voices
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

static void apu_trig(int32_t v, int32_t src, int32_t vol, uint32_t pinc) {
    memset(cmd_buf, 0, 16);
    cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = v; cmd_buf[2] = src; cmd_buf[3] = 128;
    cmd_buf[6] = vol;
    cmd_buf[8] = pinc; cmd_buf[9] = pinc >> 8; cmd_buf[10] = pinc >> 16; cmd_buf[11] = pinc >> 24;
    cmd_buf[12] = APU_GATE_ON;
    __apu_write(cmd_buf, 16);
}

static void tia_sync_ch(int32_t ch) {
    int32_t c = tia_audc[ch] & 15;
    int32_t f = tia_audf[ch] & 31;
    int32_t v = tia_audv[ch] & 15;
    uint32_t base, pinc;
    int32_t is_noise = 0, width = 9, tap = 0x11;

    if (pokey_active || v == 0 || c == 0) {
        apu4(APU_W_VOL_PAN, ch, 0, 0);
        return;
    }
    /* TIA clock = 31,400 Hz -> base pinc at div=1: 31400/15734.265 * 2^32 / 2 = 4,285,350,000 */
    if (c == 4 || c == 5) {
        base = 428535000u; /* Pure square / 2 */
    } else if (c == 12 || c == 13) {
        base = 142845000u; /* Pure square / 6 */
    } else if (c == 6 || c == 10) {
        base = 27647400u;  /* Deep bass / 31 */
    } else if (c == 14) {
        base = 9215800u;   /* Ultra low / 93 */
    } else {
        is_noise = 1;
        base = 857070000u;
        if (c == 8) { width = 9; tap = 0x11; }
        else if (c == 1 || c == 2 || c == 3) { width = 4; tap = 0x03; }
        else { width = 5; tap = 0x05; }
    }
    pinc = (base / (uint32_t)(f + 1)) * 10u;
    if (is_noise) {
        apu_trig(ch, APU_SRC_LFSR, v * 15, pinc);
        apu4(APU_W_PARAM, ch, APU_P_LFSR_WIDTH, width);
        apu4(APU_W_PARAM, ch, APU_P_LFSR_TAP_LO, tap);
        apu4(APU_W_PARAM, ch, APU_P_LFSR_TAP_HI, 0);
    } else {
        apu_trig(ch, APU_SRC_PULSE, v * 15, pinc);
    }
}

static void pokey_sync_ch(int32_t ch) {
    int32_t c = pokey_audc[ch];
    int32_t f = pokey_audf[ch];
    int32_t v = c & 15;
    int32_t dist = (c >> 5) & 7;
    uint32_t pinc;
    if (v == 0) { apu4(APU_W_VOL_PAN, ch, 0, 0); return; }
    /* POKEY 64 kHz / 2 / (f + 1) -> 32000/15734.265 * 2^32 = 8,733,940,000 */
    pinc = (87339400u / (uint32_t)(f + 1)) * 100u;
    if ((dist & 5) == 5) {
        apu_trig(ch, APU_SRC_PULSE, v * 14, pinc);
    } else {
        apu_trig(ch, APU_SRC_LFSR, v * 14, pinc << 1);
        apu4(APU_W_PARAM, ch, APU_P_LFSR_WIDTH, (dist & 4) ? 15 : 5);
        apu4(APU_W_PARAM, ch, APU_P_LFSR_TAP_LO, (dist & 4) ? 0x03 : 0x05);
        apu4(APU_W_PARAM, ch, APU_P_LFSR_TAP_HI, 0);
    }
}

static void audio_init(void) {
    int32_t v;
    pokey_active = 0; pokey_audctl = 0;
    memset(tia_audc, 0, 2); memset(tia_audf, 0, 2); memset(tia_audv, 0, 2);
    memset(pokey_audf, 0, 4); memset(pokey_audc, 0, 4);
    apu4(APU_W_MASTER, 224, APU_FLAG_SOFTCLIP, 0);
    for (v = 0; v < 4; v++) apu_trig(v, APU_SRC_PULSE, 0, 0);
}

/* -------------------------------------------------------------------------
 * GPU Helpers + Dynamic 25->16 MARIA Palette Deduplicator (FB Meta Row 192)
 * ------------------------------------------------------------------------- */
static void fb_rect(int32_t y, int32_t h, int32_t col) {
    memset(cmd_buf, 0, 10);
    cmd_buf[0] = FB_OP_RECT; cmd_buf[1] = col;
    cmd_buf[4] = y; cmd_buf[6] = 160; cmd_buf[8] = h;
    __fb_draw(cmd_buf, 10);
}

static void fb_spr_h(int32_t y, int32_t w, int32_t h, uint32_t off, int32_t st) {
    memset(cmd_buf, 0, 16);
    cmd_buf[0] = FB_OP_SPRITE; cmd_buf[1] = SLOT_VM_DATA; cmd_buf[2] = SPR_PACKED_4BPP;
    cmd_buf[6] = y; cmd_buf[8] = w; cmd_buf[10] = h;
    cmd_buf[12] = off; cmd_buf[13] = off >> 8; cmd_buf[14] = st;
    __fb_draw(cmd_buf, 16);
}

static void rebuild_pal16(void) {
    uint8_t np[16];
    int32_t n = 0, i, j, chg = 0;

    /* Slot 0 = MARIA BACKGRND ($20) */
    np[n++] = k_atari_ntsc[(maria[0] >> 1) & 127];
    pal_map[0] = 0;

    /* Deduplicate all 8 MARIA palettes x 3 colors (maria[p*4 + 1..3]) */
    for (i = 0; i < 32; i++) {
        int32_t rgb, hit = -1;
        if ((i & 3) == 0) { pal_map[i] = 0; continue; }
        rgb = k_atari_ntsc[(maria[i] >> 1) & 127];
        for (j = 0; j < n; j++) { if (np[j] == rgb) { hit = j; break; } }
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
    if (chg) {
        host_status[1] = ++pal_gen;
        fb_spr_h(192, 64, 1, (uint32_t)host_status, 32);
    }
    pal_dirty = 0;
}

/* -------------------------------------------------------------------------
 * Fast MARIA Memory Reader + Pre-Parsed Zone Renderer + Dirty Zone Hash
 * ------------------------------------------------------------------------- */
static uint32_t g_gfx_off;
static int32_t  g_gfx_base, g_gfx_end;

static void refresh_gfx_win(void) {
    g_gfx_off  = (uint32_t)host_in[7] | ((uint32_t)host_in[8] << 8);
    g_gfx_base = ((int32_t)(host_in[5] ? host_in[5] : 0xC0)) << 8;
    g_gfx_end  = g_gfx_base + (((int32_t)(host_in[6] ? host_in[6] : 0x40)) << 8);
}

static int32_t mrd(int32_t addr) {
    int32_t a = addr & 0xFFFF;
    if (a >= g_gfx_base && a < g_gfx_end && g_gfx_off) {
        uint8_t *gp = (uint8_t *)g_gfx_off;
        return gp[a - g_gfx_base];
    }
    if (a >= 0x2000 && a < 0x2800) return ram_4k[a - 0x2000];
    if (a >= 0x1800 && a < 0x2000) return ram_4k[0x0800 + (a - 0x1800)];
    if (a < 0x0200) return ram_4k[a];
    return 0;
}

static void put_lpx(int32_t roff, int32_t x, int32_t col) {
    if (x < 0 || x >= 160) return;
    {
        int32_t idx = roff + (x >> 1);
        if (x & 1) zone_buf[idx] = (zone_buf[idx] & 0xF0) | col;
        else       zone_buf[idx] = (zone_buf[idx] & 0x0F) | (col << 4);
    }
}

static void draw_160a_fast(int32_t roff, int32_t cx, int32_t gb, int32_t po, int32_t kang) {
    if ((cx & 1) == 0 && cx >= 0 && cx <= 156) {
        int32_t bx = roff + (cx >> 1);
        int32_t c0 = (gb >> 6) & 3, c1 = (gb >> 4) & 3;
        int32_t c2 = (gb >> 2) & 3, c3 = gb & 3;
        if (c0 || c1 || kang) {
            int32_t cur = zone_buf[bx];
            if (c0 || kang) cur = (cur & 0x0F) | ((c0 ? pal_map[po + c0] : 0) << 4);
            if (c1 || kang) cur = (cur & 0xF0) |  (c1 ? pal_map[po + c1] : 0);
            zone_buf[bx] = cur;
        }
        if (c2 || c3 || kang) {
            int32_t cur = zone_buf[bx + 1];
            if (c2 || kang) cur = (cur & 0x0F) | ((c2 ? pal_map[po + c2] : 0) << 4);
            if (c3 || kang) cur = (cur & 0xF0) |  (c3 ? pal_map[po + c3] : 0);
            zone_buf[bx + 1] = cur;
        }
        return;
    }
    {
        int32_t k;
        for (k = 0; k < 4; k++) {
            int32_t c = (gb >> (6 - (k << 1))) & 3;
            if (c || kang) put_lpx(roff, cx + k, c ? pal_map[po + c] : 0);
        }
    }
}

static void draw_160b_fast(int32_t roff, int32_t cx, int32_t gb, int32_t pal_hi, int32_t kang) {
    int32_t c0 = (gb >> 6) & 3, p0 = ((gb >> 2) & 3) | pal_hi;
    int32_t c1 = (gb >> 4) & 3, p1 = (gb & 3) | pal_hi;
    if (c0 || kang) put_lpx(roff, cx,     c0 ? pal_map[(p0 << 2) + c0] : 0);
    if (c1 || kang) put_lpx(roff, cx + 1, c1 ? pal_map[(p1 << 2) + c1] : 0);
}

static void render_maria_zone(int32_t sy0, int32_t zh, int32_t row_top, int32_t nobj, int32_t h16, int32_t h8) {
    int32_t ctrl = maria[0x1C];
    int32_t kang = ctrl & 4, cw2 = ctrl & 0x10, rmode = ctrl & 3;
    int32_t chbase = maria[0x14] << 8;
    int32_t vis_y0 = sy0, vis_h = zh, r_start = 0, done = 0;
    int32_t chunk, li, oi, row, roff, fl, wm, pal, w, cx, po, i, j, ga, a, gb, step;
    uint8_t *gp = (uint8_t *)g_gfx_off;

    if (vis_y0 < 0) { r_start = -vis_y0; vis_h += vis_y0; vis_y0 = 0; }
    if (vis_y0 + vis_h > 192) vis_h = 192 - vis_y0;
    if (vis_h <= 0) return;

    while (done < vis_h) {
        chunk = vis_h - done;
        if (chunk > 4) chunk = 4;
        memset(zone_buf, 0, (uint32_t)(chunk * 80));

        for (li = 0; li < chunk; li++) {
            row  = row_top - (r_start + done + li);
            roff = li * 80;

            for (oi = 0; oi < nobj; oi++) {
                fl  = zdl_fl[oi];
                wm  = fl & 1;
                pal = zdl_pal[oi];
                w   = zdl_w[oi];
                cx  = zdl_x[oi];
                if (cx >= 224) cx -= 256;
                po  = pal << 2;

                if (fl & 2) {
                    ga   = ((int32_t)zdl_hi[oi] << 8) | zdl_lo[oi];
                    step = cw2 ? 2 : 1;
                    for (i = 0; i < w; i++) {
                        int32_t ch = chbase + (row << 8) + mrd(ga + i);
                        for (j = 0; j < step; j++) {
                            a = (ch + j) & 0xFFFF;
                            if ((h16 && (a & 0x9000) == 0x9000) || (h8 && (a & 0x8800) == 0x8800)) gb = 0;
                            else gb = (g_gfx_off && a >= g_gfx_base && a < g_gfx_end) ? gp[a - g_gfx_base] : mrd(a);
                            if (!gb && !kang) { cx += wm ? 2 : 4; continue; }
                            if (wm) { draw_160b_fast(roff, cx, gb, pal & 4, kang); cx += 2; }
                            else    { draw_160a_fast(roff, cx, gb, po, kang);      cx += 4; }
                        }
                    }
                } else {
                    ga = (((int32_t)zdl_hi[oi] + row) << 8) | zdl_lo[oi];
                    for (i = 0; i < w; i++) {
                        a = (ga + i) & 0xFFFF;
                        if ((h16 && (a & 0x9000) == 0x9000) || (h8 && (a & 0x8800) == 0x8800)) gb = 0;
                        else gb = (g_gfx_off && a >= g_gfx_base && a < g_gfx_end) ? gp[a - g_gfx_base] : mrd(a);
                        if (!gb && !kang) { cx += (rmode != 3 && wm) ? 2 : 4; continue; }
                        if (rmode == 3) {
                            int32_t pcol = pal_map[po + 2];
                            for (j = 0; j < 4; j++) {
                                int32_t bits = (gb >> (6 - (j << 1))) & 3;
                                if (bits || kang) put_lpx(roff, cx + j, bits ? pcol : 0);
                            }
                            cx += 4;
                        } else if (wm) {
                            draw_160b_fast(roff, cx, gb, pal & 4, kang);
                            cx += 2;
                        } else {
                            draw_160a_fast(roff, cx, gb, po, kang);
                            cx += 4;
                        }
                    }
                }
            }
        }
        fb_spr_h(vis_y0 + done, 160, chunk, (uint32_t)zone_buf, 80);
        done += chunk;
    }
}

/* -------------------------------------------------------------------------
 * MARIA Zone-By-Zone Frame & Mid-Frame DLI (NMI) Scheduler
 * ------------------------------------------------------------------------- */
static void a78_tick(void) {
    uint32_t now = io_mbox[3], nxt, h;
    int32_t dma_on, hdr0, dl_hi, dl_lo, zh, dli, h16, h8, sy0, sy1, visible;
    int32_t dl, nobj, b0, b1, hi, pal, w, xpos, wm, ind, ram_gfx;

    if (in_vblank) {
        /* Start of new active frame (NTSC active scanlines 0..242) */
        in_vblank = 0;
        cur_y = 0;
        zones_drawn = 0;
        zone_idx = 0;
        first_act_y = 255;
        dll_ptr = ((uint16_t)maria[0x0C] << 8) | maria[0x10];
        refresh_gfx_win();
        if (host_in[4] & 1) {
            memset(zone_hash, 0, sizeof(zone_hash));
            host_in[4] &= ~1;
        }
        if (pal_dirty) rebuild_pal16();
    }

    if (cur_y < 243) {
        dma_on = ((maria[0x1C] & 0x60) == 0x40);
        hdr0 = 0x0F; dl_hi = 0; dl_lo = 0; zh = 16; dli = 0; h16 = 0; h8 = 0;

        if (pal_dirty) rebuild_pal16();

        if (dma_on && dll_ptr != 0) {
            hdr0  = mrd(dll_ptr);
            dl_hi = mrd(dll_ptr + 1);
            dl_lo = mrd(dll_ptr + 2);
            /* Stop immediately on zeroed trailing RAM past 192-line DLL */
            if (cur_y >= 192 && hdr0 == 0 && dl_hi == 0 && dl_lo == 0) {
                sy0 = (int32_t)cur_y - (int32_t)y_origin;
                if (sy0 < 0) sy0 = 0;
                if (sy0 < 192 && zone_idx < 32) {
                    h = 0x11110000u ^ (uint32_t)sy0;
                    if (zone_hash[zone_idx] != h) {
                        fb_rect(sy0, 192 - sy0, 0);
                        zone_hash[zone_idx] = h; /* after the draw: a fuel stop can't leave it stale */
                    }
                }
                cur_y = 243;
                nxt = frame_start_cyc + 243u * A78_LINE_CYC;
                if (nxt <= now) nxt = now + A78_LINE_CYC;
                io_mbox[5] = nxt;
                return;
            }
            dll_ptr = (dll_ptr + 3) & 0xFFFF;
            dli = hdr0 & 0x80;
            h16 = hdr0 & 0x40;
            h8  = hdr0 & 0x20;
            zh  = (hdr0 & 15) + 1;
        }
        if (cur_y + zh > 243) zh = 243 - cur_y;

        /* Advance next_event_cyc BEFORE rendering so VM can never stall */
        nxt = frame_start_cyc + (uint32_t)(cur_y + zh) * A78_LINE_CYC;
        if (nxt <= now) nxt = now + A78_LINE_CYC;
        io_mbox[5] = nxt;

        sy0 = (int32_t)cur_y - (int32_t)y_origin;
        sy1 = sy0 + zh;
        visible = (sy1 > 0 && sy0 < 192);

        if (dma_on && dll_ptr != 0) {
            dl = (dl_hi << 8) | dl_lo;
            b1 = ((mrd(dl + 1) & 0x5F) != 0);
            if (b1 && cur_y < (int32_t)first_act_y) first_act_y = (uint8_t)cur_y;
            if (visible) {
                if (b1) {
                    /* Parse DL ONCE for this zone + compute dirty hash */
                    h = 2166136261u;
                    nobj = 0;
                    ram_gfx = 0;
                    h = (h ^ (uint32_t)((hdr0 & 0x7F) | (sy0 << 8) | (maria[0x1C] << 16) | (maria[0x14] << 24))) * 16777619u;
                    h = (h ^ (uint32_t)pal_gen) * 16777619u;
                    while (nobj < 32) {
                        b0 = mrd(dl); b1 = mrd(dl + 1);
                        wm = 0; ind = 0;
                        if ((b1 & 0x5F) == 0) break;
                        if ((b1 & 0x1F) != 0) {
                            hi   = mrd(dl + 2);
                            xpos = mrd(dl + 3);
                            pal  = (b1 >> 5) & 7;
                            w    = (32 - (b1 & 0x1F)) & 0x1F;
                            dl  += 4;
                        } else {
                            int32_t b3 = mrd(dl + 3);
                            wm   = (b1 >> 7) & 1;
                            ind  = (b1 >> 5) & 1;
                            hi   = mrd(dl + 2);
                            xpos = mrd(dl + 4);
                            pal  = (b3 >> 5) & 7;
                            w    = (32 - (b3 & 0x1F)) & 0x1F;
                            dl  += 5;
                        }
                        if (w == 0) w = 32;
                        zdl_lo[nobj]  = b0;
                        zdl_hi[nobj]  = hi;
                        zdl_w[nobj]   = w;
                        zdl_pal[nobj] = pal;
                        zdl_fl[nobj]  = wm | (ind << 1);
                        zdl_x[nobj]   = xpos;
                        h = (h ^ (uint32_t)(b0 | (hi << 8) | (w << 16) | (pal << 24))) * 16777619u;
                        h = (h ^ (uint32_t)((xpos & 0xFF) | ((wm | (ind << 1)) << 8))) * 16777619u;
                        if (ind) {
                            int32_t ma = (hi << 8) | b0, mi;
                            for (mi = 0; mi < w; mi++) h = (h ^ (uint32_t)mrd(ma + mi)) * 16777619u;
                        } else if (hi < 0x40) {
                            ram_gfx = 1;
                        }
                        nobj++;
                    }
                    if (h == 0) h = 1;
                    if (ram_gfx || zone_idx >= 32 || zone_hash[zone_idx] != h) {
                        render_maria_zone(sy0, zh, hdr0 & 15, nobj, h16, h8);
                        if (zone_idx < 32) zone_hash[zone_idx] = ram_gfx ? 0u : h; /* after the draw */
                    }
                } else {
                    b0 = sy0 < 0 ? 0 : sy0;
                    b1 = sy1 > 192 ? 192 : sy1;
                    h = 0x22220000u ^ (uint32_t)(b0 | (b1 << 8) | (pal_gen << 16));
                    if (zone_idx >= 32 || zone_hash[zone_idx] != h) {
                        fb_rect(b0, b1 - b0, 0);
                        if (zone_idx < 32) zone_hash[zone_idx] = h; /* after the draw */
                    }
                }
                if (zone_idx < 32) zone_idx++;
            }
            zones_drawn++;
        } else if (visible) {
            b0 = sy0 < 0 ? 0 : sy0;
            b1 = sy1 > 192 ? 192 : sy1;
            if (b0 == 0 && zone_hash[0] != 0x33330000u) {
                memset(zone_hash, 0, sizeof(zone_hash));
                zone_hash[0] = 0x33330000u;
                fb_rect(0, 192, 0);
            } else if (b0 > 0) {
                if (zone_idx < 32) zone_hash[zone_idx] = 0u;
                fb_rect(b0, b1 - b0, 0);
            }
            if (zone_idx < 32) zone_idx++;
        }

        cur_y += zh;
        if (dli) {
            io_mbox[4] |= 2u; /* Real MARIA DLI -> 6502 NMI edge! */
            host_status[3]++;
        }
        return;
    }

    /* Auto-center NTSC overscan DLLs (e.g. 48 blank top lines -> y_origin = 32) */
    if (first_act_y < 255) {
        uint8_t ny = (first_act_y >= 48) ? 32 : (first_act_y >= 24) ? (uint8_t)(first_act_y - 16) : 0;
        if (ny != y_origin) {
            y_origin = ny;
            memset(zone_hash, 0, sizeof(zone_hash));
        }
    }

    /* Enter VBlank (lines 243..261, ~2,321 cyc) */
    in_vblank = 1;
    host_status[0]++;
    host_status[2] = maria[0x1C];
    host_status[4] = 0x80;
    host_status[5] = maria[0x0C];
    host_status[6] = maria[0x10];
    host_status[7] = zones_drawn;

    frame_start_cyc += A78_FRAME_CYC;
    if (frame_start_cyc + A78_LINE_CYC <= now) frame_start_cyc = now;
    io_mbox[5] = frame_start_cyc;
}

/* -------------------------------------------------------------------------
 * Memory-Mapped I/O Dispatch ($0400-$049F canonicalized from TIA/MARIA/POKEY/RIOT)
 * ------------------------------------------------------------------------- */
static int32_t a78_io_rd(int32_t addr) {
    int32_t r = addr & 0xFF;
    /* $0400-$041F: TIA input ports */
    if (r < 0x20) {
        if (r == 0x08) return (host_in[2] & 1) ? 0x80 : 0x00; /* INPT0 P1 Right Fire */
        if (r == 0x09) return (host_in[2] & 2) ? 0x80 : 0x00; /* INPT1 P1 Left Fire */
        if (r == 0x0A) return (host_in[3] & 1) ? 0x80 : 0x00; /* INPT2 P2 Right Fire */
        if (r == 0x0B) return (host_in[3] & 2) ? 0x80 : 0x00; /* INPT3 P2 Left Fire */
        if (r == 0x0C) return (host_in[2] & 3) ? 0x00 : 0x80; /* INPT4 P1 1-Btn active-low */
        if (r == 0x0D) return (host_in[3] & 3) ? 0x00 : 0x80; /* INPT5 P2 1-Btn active-low */
        return 0;
    }
    /* $0420-$043F: MARIA registers */
    if (r < 0x40) {
        if (r == 0x28) return in_vblank ? 0x80 : 0x00; /* MSTAT bit 7 = VBlank */
        return maria[r - 0x20];
    }
    /* $0450-$045F: POKEY (RANDOM @ $0A) */
    if (r >= 0x50 && r < 0x60) {
        if ((r & 15) == 0x0A) return (io_mbox[3] * 1103515245u + 12345u) >> 16;
        return 0xFF;
    }
    /* $0480-$049F: 6532 RIOT */
    if (r >= 0x80 && r < 0xA0) {
        int32_t rr = r & 7;
        if (rr == 0) return host_in[0]; /* SWCHA */
        if (rr == 2) return host_in[1]; /* SWCHB */
        if (rr == 4) {
            uint32_t dt = (io_mbox[3] - riot_start_cyc) / (uint32_t)riot_prescale;
            return (dt <= (uint32_t)riot_load) ? (riot_load - (int32_t)dt) : ((0xFF - (int32_t)(dt - riot_load)) & 0xFF);
        }
        return 0xFF;
    }
    return 0;
}

static void a78_io_wr(int32_t addr, int32_t val) {
    int32_t r = addr & 0xFF;
    /* $0400-$041F: TIA Audio & INPTCTRL */
    if (r < 0x20) {
        if (r == 0x15) { tia_audc[0] = val; tia_sync_ch(0); }
        else if (r == 0x16) { tia_audc[1] = val; tia_sync_ch(1); }
        else if (r == 0x17) { tia_audf[0] = val; tia_sync_ch(0); }
        else if (r == 0x18) { tia_audf[1] = val; tia_sync_ch(1); }
        else if (r == 0x19) { tia_audv[0] = val; tia_sync_ch(0); }
        else if (r == 0x1A) { tia_audv[1] = val; tia_sync_ch(1); }
        return;
    }
    /* $0420-$043F: MARIA registers */
    if (r < 0x40) {
        int32_t mr = r - 0x20;
        if (maria[mr] != val) {
            maria[mr] = val;
            if (mr == 0 || (mr & 3) != 0) pal_dirty = 1;
        }
        return;
    }
    /* $0450-$045F: POKEY audio */
    if (r >= 0x50 && r < 0x60) {
        int32_t pr = r & 15;
        pokey_active = 1;
        if (pr < 8) {
            int32_t ch = pr >> 1;
            if (pr & 1) pokey_audc[ch] = val;
            else        pokey_audf[ch] = val;
            pokey_sync_ch(ch);
        } else if (pr == 8) {
            pokey_audctl = val;
        }
        return;
    }
    /* $0494-$0497: 6532 RIOT Timer Load */
    if (r >= 0x94 && r <= 0x97) {
        riot_load = val;
        riot_start_cyc = io_mbox[3];
        riot_prescale = (r == 0x94) ? 1 : (r == 0x95) ? 8 : (r == 0x96) ? 64 : 1024;
    }
}

static void a78_init(void) {
    memset(maria, 0, sizeof(maria));
    memset(pal16_rgb, 0, sizeof(pal16_rgb));
    memset(host_status, 0, sizeof(host_status));
    memset(zone_hash, 0, sizeof(zone_hash));
    riot_start_cyc = io_mbox[3]; riot_prescale = 64; riot_load = 0;
    frame_start_cyc = io_mbox[3];
    dll_ptr = 0; cur_y = 0; in_vblank = 1; pal_dirty = 1; pal_gen = 1; zones_drawn = 0; zone_idx = 0;
    y_origin = 0; first_act_y = 255;
    host_status[1] = pal_gen;

    audio_init();
    rebuild_pal16();
    fb_spr_h(192, 64, 1, (uint32_t)host_status, 32);
    io_mbox[4] = 0;
    io_mbox[5] = frame_start_cyc + 2000u;
}

int main(void) {
    for (;;) {
        uint32_t op = io_mbox[2];
        io_mbox[4] &= 1u;
        if (op == KIND_READ)       io_mbox[1] = a78_io_rd(io_mbox[0] & 0xFFFF);
        else if (op == KIND_WRITE) a78_io_wr(io_mbox[0] & 0xFFFF, io_mbox[1] & 0xFF);
        else if (op == KIND_TICK)  a78_tick();
        else if (op == KIND_INIT)  a78_init();
        __yield();
    }
    return 0;
}
