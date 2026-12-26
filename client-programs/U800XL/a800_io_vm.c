/*
 * U800XL — Atari 800XL / 130XE (64K) / XEGS / Atari 5200 VM (vmcc)
 *
 * Compact, fast 100% client-side VM on generic UzeNet Coprocessor primitives:
 *   - 800XL / 130XE / XEGS: traps $D000-$D4FF ($D500-$D5FF hits native CPU_BANK_MAP!)
 *   - Atari 5200:           traps $C000-$EFFF ($C000 GTIA, $D400 ANTIC, $E800 POKEY+POT+KBD)
 *   - ANTIC Display List DMA (Modes 2/4/5/6/7/D/E/F) from $0000-$3FFF (direct) or $4000-$FFFF (SYS_DISPATCH)
 *   - GTIA 128->16 NTSC colors + Player/Missile Graphics + Collisions
 *   - POKEY 4-ch audio (PULSE + LFSR) + RANDOM + KBD + 5200 POT0..7
 *   - PIA ($D300-$D303): P1/P2 joysticks + 130XE/800XL PORTB ($D301) BASIC MMU
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA   0
#define SLOT_VM_CODE   1
#define SLOT_FONT4     2
#define SLOT_FONT8     3
#define SLOT_LUT_C1    4
#define SLOT_LUT_C2    5
#define SLOT_LUT_C3    6
#define SLOT_RAM_HI    7

#define CMD_CPU_MEM_MAP  0x48
#define CMD_CPU_MEM_IO   0x49
#define MAP_UNMAPPED     0
#define MAP_ARENA_RW     1
#define MAP_FLASH_RO     3
#define FLASH_PAGE_BASIC 4

#define FB_OP_RECT      0x02
#define FB_OP_BLIT_COPY 0x0E
#define FB_OP_GLYPH_RUN 0x0F
#define GLYPH_OPAQUE    0x01

#define APU_W_TRIGGER   0x01
#define APU_W_PITCH     0x03
#define APU_W_VOL_PAN   0x04
#define APU_W_PARAM     0x05
#define APU_SRC_PULSE   1
#define APU_SRC_LFSR    3
#define APU_GATE_ON     0x01
#define APU_P_DUTY      1
#define APU_P_LFSR_LO   7
#define APU_P_LFSR_W    6

#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

#define A800_FRAME_CYC  29868u

#define CFG_FORCE_REDRAW 0x01u
#define CFG_HAS_CART     0x02u
#define CFG_KEEP_RAM     0x04u
#define CFG_IS_5200      0x08u
#define CFG_HAS_64K      0x10u
#define CFG_HAS_BASIC    0x20u
#define CFG_HAS_SD_OS    0x40u

/* MUST be first global (offset 4 in SLOT_VM_DATA): 16 KiB Atari base RAM ($0000-$3FFF) */
uint8_t atari_ram[16384];

typedef struct {
    uint32_t addr;
    uint32_t val;
    uint32_t op;
    uint32_t total_cycles;
    uint32_t ctl_flags;
    uint32_t next_event_cyc;
} io_mbox_t;

io_mbox_t mbox;

/* Host-written inputs (16 B):
 *  [0] pia_porta  [1] trig_bits (b0=P1,b1=P2,b2=5200 P1 top,b3=5200 P2 top)
 *  [2] consol     [3] kb_code   [4] kb_seq  [5] kb_held  [6] cfg_flags
 *  [7..10] pot0..3 (5200 analog sticks, center=114) */
uint8_t host_io[16];
uint8_t vm_status[8];
uint8_t row_hash[192];

uint32_t cmd_words[18];
#define cmd_buf ((uint8_t *)cmd_words)

uint32_t bus_req_words[6];
uint32_t bus_rsp_words[15]; /* 12B hdr + 48B data = 60B */
#define bus_req  ((uint8_t *)bus_req_words)
#define bus_rsp  ((uint8_t *)bus_rsp_words)
#define bus_data (&bus_rsp[12])

uint16_t dl_cache_base;
uint8_t  dl_cache_valid;
uint8_t  dl_cache[32];

/* Flat register files for ultra-compact VM bytecode:
 * gtia_w[0..3]=HPOSP, [4..7]=HPOSM, [8..11]=SIZEP, [12]=SIZEM, [13..16]=GRAFP, [17]=GRAFM,
 * [18..21]=COLPM, [22..25]=COLPF, [26]=COLBK, [27]=PRIOR, [28]=VDELAY, [29]=GRACTL, [31]=CONSOL
 * gtia_col_lat[0..15]: M2PF[0..3], P2PF[4..7], M2PL[8..11], P2PL[12..15] */
uint8_t gtia_w[32];
uint8_t gtia_lat[16];

/* antic_w[0]=DMACTL, [1]=CHACTL, [2]=DLISTL, [3]=DLISTH, [4]=HSCROL, [5]=VSCROL,
 * [7]=PMBASE, [9]=CHBASE, [14]=NMIEN */
uint8_t antic_w[16];
uint8_t nmist;

/* POKEY */
uint8_t  audf[4], audc[4], pokey_src[4];
uint8_t  audctl, irqen, irqst, kbcode, last_kb_seq, skctl;
uint32_t prng_state;

/* PIA */
uint8_t pia_portb, pia_pactl, pia_pbctl, prev_portb_basic;

/* Machine config & render tracking */
uint8_t  is_5200, has_64k, has_basic, has_sd_os;
uint32_t frame_start_cyc, next_tick_cyc;
uint8_t  frame_seq, vcount_polls, prev_col_sig, force_redraw;

uint8_t pm_box[16]; /* [p*4 + 0..3] = x0, x1, y0, y1 */
uint8_t ms_box[16];

static void wr16(uint8_t *p, uint16_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)(v >> 8);
}

static void wr32(uint8_t *p, uint32_t v) {
    wr16(p, (uint16_t)(v & 0xFFFFu));
    wr16(p + 2, (uint16_t)(v >> 16));
}

static uint8_t *bus_fetch(uint16_t addr, int len) {
    if (!has_64k && !is_5200) return &atari_ram[addr & 0x3FFFu];
    if ((uint32_t)addr + (uint32_t)len <= 0x4000u) return &atari_ram[addr];
    bus_req[0] = 0; bus_req[1] = 0;
    wr16(&bus_req[2], addr);
    wr16(&bus_req[4], (uint16_t)len);
    bus_req[6] = 0; bus_req[7] = 0;
    __dispatch(CMD_CPU_MEM_IO, bus_req, 8, bus_rsp, (unsigned)(12 + len));
    return bus_data;
}

static uint8_t dl_read_byte(uint16_t addr) {
    if (addr < 0x4000u) return atari_ram[addr];
    if (!has_64k && !is_5200) return atari_ram[addr & 0x3FFFu];
    if (!dl_cache_valid || addr < dl_cache_base || addr >= (uint16_t)(dl_cache_base + 32u)) {
        memcpy(dl_cache, bus_fetch(addr, 32), 32);
        dl_cache_base = addr;
        dl_cache_valid = 1;
    }
    return dl_cache[addr - dl_cache_base];
}

static void apply_portb_mmu(uint8_t val) {
    if (is_5200 || !has_basic || (host_io[6] & CFG_HAS_CART) != 0u) return;
    uint8_t want_basic = ((val & 0x02u) == 0u) ? 1u : 0u;
    if (want_basic == prev_portb_basic) return;
    prev_portb_basic = want_basic;

    bus_req[0] = 1; bus_req[1] = 10; bus_req[2] = 2; bus_req[3] = 0;
    int p;
    for (p = 0; p < 2; p++) {
        uint8_t *r = &bus_req[4 + p * 8];
        memset(r, 0, 8);
        r[6] = 0xFF;
        if (want_basic) {
            uint16_t fbase_pg = (uint16_t)host_io[12] | ((uint16_t)host_io[13] << 8);
            r[0] = MAP_FLASH_RO; wr16(&r[2], (uint16_t)(fbase_pg + FLASH_PAGE_BASIC + p));
        } else if (has_64k) {
            r[0] = MAP_ARENA_RW; r[1] = SLOT_RAM_HI; wr16(&r[2], (uint16_t)((6 + p) * 4096));
        }
    }
    __dispatch(CMD_CPU_MEM_MAP, bus_req, 20, bus_rsp, 8);
}

static uint8_t gtia_col(uint8_t v) {
    uint8_t lum = (uint8_t)((v >> 1) & 7u);
    uint8_t hue = (uint8_t)(v >> 4);
    if (lum == 0u) return 0u;
    if (hue == 0u) return (lum >= 6u) ? 3u : ((lum >= 3u) ? 5u : 4u);
    uint32_t w = (lum >= 4u) ? ((hue < 8u) ? 0xA9987663u : 0x7FFDDB22u)
                             : ((hue < 8u) ? 0xAAA8E7E4u : 0xECCCC111u);
    return (uint8_t)((w >> ((hue & 7u) * 4u)) & 0x0Fu);
}

static void pokey_update_voice(int ch) {
    uint8_t c = audc[ch];
    uint8_t vol = (uint8_t)(c & 0x0Fu);
    uint8_t dist = (uint8_t)((c >> 5) & 7u);
    if (vol == 0u || (c & 0x10u) != 0u) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = (uint8_t)ch; cmd_buf[2] = 0; cmd_buf[3] = 0;
        __apu_write(cmd_buf, 4);
        return;
    }

    uint32_t hz = ((audctl & 1u) ? 15700u : 63921u) / (((uint32_t)audf[ch] + 1u) * 2u);
    uint8_t want_src = (dist == 5u || dist == 7u) ? APU_SRC_PULSE : APU_SRC_LFSR;
    if (want_src == APU_SRC_LFSR) {
        hz <<= 2;
        if (hz < 60u) hz = 60u; else if (hz > 7500u) hz = 7500u;
    } else {
        if (hz < 30u) hz = 30u; else if (hz > 4200u) hz = 4200u;
    }
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(vol * 14u);

    if (pokey_src[ch] != want_src) {
        pokey_src[ch] = want_src;
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = (uint8_t)ch;
        cmd_buf[2] = want_src; cmd_buf[3] = 128;
        wr32(&cmd_buf[4], 0); wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15; cmd_buf[14] = 0; cmd_buf[15] = 0;
        __apu_write(cmd_buf, 16);

        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = (uint8_t)ch;
        if (want_src == APU_SRC_PULSE) {
            cmd_buf[2] = APU_P_DUTY; cmd_buf[3] = 128;
            __apu_write(cmd_buf, 4);
        } else {
            cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x09;
            cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = (uint8_t)ch;
            cmd_buf[6] = APU_P_LFSR_W; cmd_buf[7] = (dist == 4u) ? 7u : 17u;
            __apu_write(cmd_buf, 8);
        }
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = (uint8_t)ch; cmd_buf[2] = v8; cmd_buf[3] = 0;
        __apu_write(cmd_buf, 4);
    } else {
        cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = (uint8_t)ch; cmd_buf[2] = 0; cmd_buf[3] = 0;
        wr32(&cmd_buf[4], pinc);
        cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = (uint8_t)ch; cmd_buf[10] = v8; cmd_buf[11] = 0;
        __apu_write(cmd_buf, 12);
    }
}

static void draw_rect(int x, int y, int w, int h, int col) {
    if (x < 0) { w += x; x = 0; }
    if (x + w > 160) w = 160 - x;
    if (w <= 0 || h <= 0) return;
    cmd_buf[0] = FB_OP_RECT; cmd_buf[1] = (uint8_t)col;
    wr16(&cmd_buf[2], (uint16_t)x); wr16(&cmd_buf[4], (uint16_t)y);
    wr16(&cmd_buf[6], (uint16_t)w); wr16(&cmd_buf[8], (uint16_t)h);
    __fb_draw(cmd_buf, 10);
}

static void draw_blit_row(int sy, int dy) {
    cmd_buf[0] = FB_OP_BLIT_COPY; cmd_buf[1] = 0;
    wr16(&cmd_buf[2], 0); wr16(&cmd_buf[4], (uint16_t)sy);
    wr16(&cmd_buf[6], 0); wr16(&cmd_buf[8], (uint16_t)dy);
    wr16(&cmd_buf[10], 160); wr16(&cmd_buf[12], 1);
    __fb_draw(cmd_buf, 14);
}

static void double_8_rows(int y) {
    int k;
    for (k = 7; k >= 0; k--) {
        draw_blit_row(y + k, y + k * 2 + 1);
        draw_blit_row(y + k, y + k * 2);
    }
}

static uint8_t hash_buf(const uint8_t *src, int n, uint32_t salt) {
    uint32_t h = 0x5A3C91E7u ^ salt;
    int i;
    for (i = 0; i < n; i++) h = (h * 33u) ^ src[i];
    uint8_t r = (uint8_t)((h ^ (h >> 8) ^ (h >> 16)) & 0xFFu);
    return (r == 0xAAu) ? 0xABu : r;
}

static void draw_c4_row_160(int y, const uint8_t *src, int c0, int c1, int c2, int c3) {
    uint8_t *cb = &cmd_buf[1];
    uint8_t any = 0;
    int i;
    for (i = 0; i < 40; i++) { cb[15 + i] = src[i]; any |= src[i]; }
    if (!any) { draw_rect(0, y, 160, 1, c0); return; }
    cb[0] = FB_OP_GLYPH_RUN; cb[1] = SLOT_LUT_C1;
    cb[2] = (uint8_t)c1; cb[3] = (uint8_t)c0;
    cb[4] = 4; cb[5] = 1; cb[6] = 4; cb[7] = 0; cb[8] = 1; cb[9] = GLYPH_OPAQUE;
    wr16(&cb[10], 0); wr16(&cb[12], (uint16_t)y); cb[14] = 40;
    __fb_draw(cb, 55);
    cb[1] = SLOT_LUT_C2; cb[2] = (uint8_t)c2; cb[9] = 0; __fb_draw(cb, 55);
    cb[1] = SLOT_LUT_C3; cb[2] = (uint8_t)c3;            __fb_draw(cb, 55);
}

static void emit_glyph_run(int slot, int gw, int x, int y, int fg, int bg, int cnt) {
    cmd_buf[0] = FB_OP_GLYPH_RUN; cmd_buf[1] = (uint8_t)slot;
    cmd_buf[2] = (uint8_t)fg; cmd_buf[3] = (uint8_t)bg;
    cmd_buf[4] = (uint8_t)gw; cmd_buf[5] = 8; cmd_buf[6] = (uint8_t)gw;
    cmd_buf[7] = 0; cmd_buf[8] = 8; cmd_buf[9] = GLYPH_OPAQUE;
    wr16(&cmd_buf[10], (uint16_t)x); wr16(&cmd_buf[12], (uint16_t)y);
    cmd_buf[14] = (uint8_t)cnt;
    __fb_draw(cmd_buf, (unsigned)(15 + cnt));
}

static void draw_text4_row(int y, const uint8_t *src, int fg0, int bg0, int fg1, int bg1) {
    int c = 0;
    while (c < 40) {
        uint8_t hi = (uint8_t)(src[c] & 0x80u);
        int start = c, cnt = 0;
        while (c < 40 && (src[c] & 0x80u) == hi) cmd_buf[15 + cnt++] = (uint8_t)(src[c++] & 0x7Fu);
        emit_glyph_run(SLOT_FONT4, 4, start * 4, y, hi ? fg1 : fg0, hi ? bg1 : bg0, cnt);
    }
}

static void draw_mode6_row(int y, const uint8_t *src, int bg, int *pf) {
    int c = 0;
    while (c < 20) {
        uint8_t ci = (uint8_t)((src[c] >> 6) & 3u);
        int start = c, cnt = 0;
        while (c < 20 && ((src[c] >> 6) & 3u) == ci) cmd_buf[15 + cnt++] = (uint8_t)(src[c++] & 0x3Fu);
        emit_glyph_run(SLOT_FONT8, 8, start * 8, y, pf[ci], bg, cnt);
    }
}

static void box_grow(uint8_t *b, int sx, int ex, int y, int step) {
    if (sx < 0) sx = 0;
    if (ex > 159) ex = 159;
    if (sx < b[0]) b[0] = (uint8_t)sx;
    if (ex > b[1]) b[1] = (uint8_t)ex;
    if (y < b[2])  b[2] = (uint8_t)y;
    if (y + step - 1 > b[3]) b[3] = (uint8_t)(y + step - 1);
}

static void render_gtia_pmg(void) {
    int p, y;
    uint8_t dmactl = antic_w[0], gractl = gtia_w[29];
    int single_line = (dmactl & 0x10u) ? 1 : 0;
    uint16_t base = (uint16_t)((uint16_t)(antic_w[7] & (single_line ? 0xF8u : 0xFCu)) << 8);
    uint16_t max_base = has_64k ? 0xB800u : 0x3800u;

    for (p = 0; p < 16; p += 4) {
        pm_box[p] = 255; pm_box[p+1] = 0; pm_box[p+2] = 255; pm_box[p+3] = 0;
        ms_box[p] = 255; ms_box[p+1] = 0; ms_box[p+2] = 255; ms_box[p+3] = 0;
    }
    if ((dmactl & 0x0Cu) == 0u || (gractl & 0x03u) == 0u || base > max_base) return;

    int step = single_line ? 1 : 2;
    int idx0 = single_line ? 32 : 16;
    int total_rows = single_line ? 192 : 96;

    if ((dmactl & 0x08u) && (gractl & 0x02u)) {
        uint16_t p0_off = single_line ? (uint16_t)(base + 0x0400u) : (uint16_t)(base + 0x0200u);
        uint16_t p_str  = single_line ? 0x0100u : 0x0080u;
        for (p = 0; p < 4; p++) {
            int hp = (int)gtia_w[p];
            if (hp < 40 || hp > 216) continue;
            int sx = hp - 48;
            int scale = (gtia_w[8 + p] == 1u) ? 2 : ((gtia_w[8 + p] == 3u) ? 4 : 1);
            int col = gtia_col(gtia_w[18 + p]);
            uint16_t paddr = (uint16_t)(p0_off + p_str * (uint16_t)p + (uint16_t)idx0);
            int r;
            for (r = 0; r < total_rows; r += 48) {
                int chunk = (total_rows - r > 48) ? 48 : (total_rows - r);
                uint8_t *buf = bus_fetch((uint16_t)(paddr + (uint16_t)r), chunk);
                int k;
                for (k = 0; k < chunk; k++) {
                    uint8_t bits = buf[k];
                    if (!bits) continue;
                    y = (r + k) * step;
                    row_hash[y] = 0xAAu;
                    if (step == 2 && y + 1 < 192) row_hash[y + 1] = 0xAAu;
                    box_grow(&pm_box[p * 4], sx, sx + 8 * scale - 1, y, step);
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

    if ((dmactl & 0x04u) && (gractl & 0x01u)) {
        uint16_t m_off = single_line ? (uint16_t)(base + 0x0300u) : (uint16_t)(base + 0x0180u);
        int r;
        for (r = 0; r < total_rows; r += 48) {
            int chunk = (total_rows - r > 48) ? 48 : (total_rows - r);
            uint8_t *buf = bus_fetch((uint16_t)(m_off + (uint16_t)idx0 + (uint16_t)r), chunk);
            int k;
            for (k = 0; k < chunk; k++) {
                uint8_t mb = buf[k];
                if (!mb) continue;
                y = (r + k) * step;
                row_hash[y] = 0xAAu;
                if (step == 2 && y + 1 < 192) row_hash[y + 1] = 0xAAu;
                for (p = 0; p < 4; p++) {
                    uint8_t bits = (uint8_t)((mb >> (p * 2)) & 3u);
                    if (!bits) continue;
                    int hp = (int)gtia_w[4 + p];
                    if (hp < 44 || hp > 212) continue;
                    int sx = hp - 48;
                    int msz = (gtia_w[12] >> (p * 2)) & 3;
                    int scale = (msz == 1) ? 2 : ((msz == 3) ? 4 : 1);
                    int col = gtia_col(gtia_w[18 + p]);
                    box_grow(&ms_box[p * 4], sx, sx + 2 * scale - 1, y, step);
                    if (bits == 3u) draw_rect(sx, y, 2 * scale, step, col);
                    else draw_rect(sx + ((bits == 1u) ? scale : 0), y, scale, step, col);
                }
            }
        }
    }

    for (p = 0; p < 4; p++) {
        uint8_t *pb = &pm_box[p * 4], *mb = &ms_box[p * 4];
        int q;
        for (q = 0; q < 4; q++) {
            uint8_t *qb = &pm_box[q * 4];
            if (qb[0] > qb[1]) continue;
            if (p != q && pb[0] <= pb[1] && pb[0] <= qb[1] && pb[1] >= qb[0] && pb[2] <= qb[3] && pb[3] >= qb[2])
                gtia_lat[12 + p] |= (uint8_t)(1u << q);
            if (mb[0] <= mb[1] && mb[0] <= qb[1] && mb[1] >= qb[0] && mb[2] <= qb[3] && mb[3] >= qb[2])
                gtia_lat[8 + p] |= (uint8_t)(1u << q);
        }
    }
}

static void render_antic_frame(void) {
    uint8_t col_sig = (uint8_t)(gtia_w[26] ^ (gtia_w[22] << 1) ^ (gtia_w[23] << 2) ^ (gtia_w[24] << 3) ^ gtia_w[25]);
    int c_bk = gtia_col(gtia_w[26]);
    int pf[4];
    pf[0] = gtia_col(gtia_w[22]); pf[1] = gtia_col(gtia_w[23]);
    pf[2] = gtia_col(gtia_w[24]); pf[3] = gtia_col(gtia_w[25]);

    dl_cache_valid = 0;

    if ((host_io[6] & CFG_FORCE_REDRAW) != 0u || col_sig != prev_col_sig) {
        force_redraw = 1; prev_col_sig = col_sig;
        host_io[6] = (uint8_t)(host_io[6] & (uint8_t)~CFG_FORCE_REDRAW);
    }
    if (force_redraw) {
        memset(row_hash, 0xAA, 192);
        force_redraw = 0;
    }

    uint16_t dlist = (uint16_t)antic_w[2] | ((uint16_t)antic_w[3] << 8);
    if ((antic_w[0] & 0x20u) == 0u || (!has_64k && !is_5200 && dlist >= 0x4000u)) {
        draw_rect(0, 0, 160, 192, c_bk);
        return;
    }

    uint16_t dl = dlist, lms = 0;
    uint16_t amask = (has_64k || is_5200) ? 0xFFFFu : 0x3FFFu;
    int vy = 0, steps = 0, dirty = 0;

    while (vy < 216 && steps < 220) {
        uint8_t op = dl_read_byte(dl);
        uint8_t mode = (uint8_t)(op & 0x0Fu);
        dl = (uint16_t)((dl + 1u) & amask);
        steps++;

        if (mode == 0u) {
            int cnt = ((op >> 4) & 7) + 1;
            int k;
            for (k = 0; k < cnt && vy < 216; k++, vy++) {
                int y = vy - 24;
                if (y >= 0 && y < 192) {
                    uint8_t h = (uint8_t)(0xB0u | (uint8_t)c_bk);
                    if (h != row_hash[y]) { draw_rect(0, y, 160, 1, c_bk); row_hash[y] = h; }
                }
            }
            continue;
        }
        if (mode == 1u) {
            uint16_t lo = dl_read_byte(dl);
            dl = (uint16_t)(lo | ((uint16_t)dl_read_byte((uint16_t)((dl + 1u) & amask)) << 8));
            if (op & 0x40u) break;
            continue;
        }
        if (op & 0x40u) {
            uint16_t lo = dl_read_byte(dl);
            lms = (uint16_t)(lo | ((uint16_t)dl_read_byte((uint16_t)((dl + 1u) & amask)) << 8));
            dl = (uint16_t)((dl + 2u) & amask);
        }

        int y = vy - 24;
        if (mode == 2u || mode == 4u || mode == 5u) {
            int lh = (mode == 5u) ? 16 : 8;
            if (y >= 0 && y + 8 <= 192) {
                const uint8_t *rowp = bus_fetch(lms, 40);
                uint8_t h = hash_buf(rowp, 40, (uint32_t)((mode << 8) | (c_bk << 4) | pf[1]));
                if (h != row_hash[y]) {
                    if (mode == 2u) draw_text4_row(y, rowp, pf[1], pf[2], pf[2], pf[1]);
                    else            draw_text4_row(y, rowp, pf[1], c_bk, pf[3], c_bk);
                    if (lh == 16 && y + 16 <= 192) double_8_rows(y);
                    row_hash[y] = h; dirty++;
                }
            }
            lms = (uint16_t)((lms + 40u) & amask);
            vy += lh;
        } else if (mode == 6u || mode == 7u) {
            int lh = (mode == 7u) ? 16 : 8;
            if (y >= 0 && y + 8 <= 192) {
                const uint8_t *rowp = bus_fetch(lms, 20);
                uint8_t h = hash_buf(rowp, 20, (uint32_t)(0x6000u | (c_bk << 4) | pf[0]));
                if (h != row_hash[y]) {
                    draw_mode6_row(y, rowp, c_bk, pf);
                    if (lh == 16 && y + 16 <= 192) double_8_rows(y);
                    row_hash[y] = h; dirty++;
                }
            }
            lms = (uint16_t)((lms + 20u) & amask);
            vy += lh;
        } else if (mode >= 0x0Du && mode <= 0x0Fu) {
            int lh = (mode == 0x0Du) ? 2 : 1;
            int lim = (mode == 0x0Du) ? 28 : 40;
            if (y >= 0 && y + lh <= 192 && dirty < lim) {
                const uint8_t *rowp = bus_fetch(lms, 40);
                uint8_t h = hash_buf(rowp, 40, (uint32_t)((mode << 8) | c_bk));
                if (h != row_hash[y]) {
                    if (mode == 0x0Fu) draw_c4_row_160(y, rowp, pf[2], pf[1], pf[1], pf[1]);
                    else               draw_c4_row_160(y, rowp, c_bk, pf[0], pf[1], pf[2]);
                    if (lh == 2) draw_blit_row(y, y + 1);
                    row_hash[y] = h; dirty++;
                }
            }
            lms = (uint16_t)((lms + 40u) & amask);
            vy += lh;
        } else {
            vy += 8;
        }
    }

    render_gtia_pmg();

    frame_seq++;
    vm_status[0] = frame_seq;
    vm_status[1] = antic_w[0];
    vm_status[2] = (uint8_t)dirty;
    vm_status[3] = gtia_w[26];
    vm_status[4] = pia_portb;
    vm_status[5] = (uint8_t)((is_5200 ? 1u : 0u) | (has_64k ? 2u : 0u));
}

static void a800_init(uint32_t cyc) {
    int i;
    uint8_t cfg = host_io[6];
    is_5200   = (cfg & CFG_IS_5200) ? 1u : 0u;
    has_64k   = (cfg & CFG_HAS_64K) ? 1u : 0u;
    has_basic = (cfg & CFG_HAS_BASIC) ? 1u : 0u;
    has_sd_os = (cfg & CFG_HAS_SD_OS) ? 1u : 0u;

    if ((cfg & CFG_KEEP_RAM) == 0u) memset(atari_ram, 0, 16384);
    memset(gtia_w, 0, 32);
    memset(gtia_lat, 0, 16);
    memset(antic_w, 0, 16);
    memset(audf, 0, 4); memset(audc, 0, 4); memset(pokey_src, 0, 4);
    for (i = 0; i < 4; i++) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = (uint8_t)i; cmd_buf[2] = 0; cmd_buf[3] = 0;
        __apu_write(cmd_buf, 4);
    }
    audctl = 0; irqen = 0; irqst = 0xFF; kbcode = 0xFF; last_kb_seq = 0; skctl = 0;
    prng_state = 0xACE1u;
    pia_portb = (uint8_t)(has_basic && !(cfg & CFG_HAS_CART) ? 0xFDu : 0xFFu);
    prev_portb_basic = (uint8_t)((pia_portb & 0x02u) == 0u ? 1u : 0u);
    pia_pactl = 0x3C; pia_pbctl = 0x3C;
    antic_w[9] = is_5200 ? 0xF8 : 0xE0;
    nmist = 0;

    host_io[0] = 0xFF; host_io[1] = 0xFF; host_io[2] = 0x07;
    host_io[3] = 0xFF; host_io[4] = 0; host_io[5] = 0;
    host_io[7] = 114; host_io[8] = 114; host_io[9] = 114; host_io[10] = 114;
    memset(vm_status, 0, 8);
    memset(row_hash, 0xAA, 192);

    frame_seq = 0; vcount_polls = 0; prev_col_sig = 0xFF; force_redraw = 1; dl_cache_valid = 0;
    frame_start_cyc = cyc;
    next_tick_cyc = cyc + A800_FRAME_CYC;
    mbox.next_event_cyc = next_tick_cyc;
    mbox.ctl_flags = 0;
}

static void handle_gtia(uint32_t kind, uint8_t reg) {
    if (kind == KIND_READ) {
        if (reg < 16u)         mbox.val = gtia_lat[reg];
        else if (reg == 0x10u) mbox.val = (uint8_t)(host_io[1] & 1u);
        else if (reg == 0x11u) mbox.val = (uint8_t)((host_io[1] >> 1) & 1u);
        else if (reg == 0x12u) mbox.val = 1u;
        else if (reg == 0x13u) mbox.val = is_5200 ? 1u : ((host_io[6] & CFG_HAS_CART) ? 1u : 0u);
        else if (reg == 0x1Fu) mbox.val = is_5200 ? 0x0Fu : (uint8_t)(host_io[2] & 0x07u);
        else                   mbox.val = 0x0Fu;
    } else {
        uint8_t v = (uint8_t)(mbox.val & 0xFFu);
        if (reg == 0x1Eu) memset(gtia_lat, 0, 16);
        else {
            if (reg >= 8u && reg < 12u) v &= 3u;
            gtia_w[reg] = v;
        }
    }
}

static uint32_t handle_pokey(uint32_t kind, uint8_t r, uint32_t cyc, uint32_t ctl) {
    if (kind == KIND_READ) {
        if (r < 4u)       mbox.val = is_5200 ? host_io[7u + r] : 228u;
        else if (r < 8u)  mbox.val = is_5200 ? 114u : 228u;
        else if (r == 8u) mbox.val = 0x00u;
        else if (r == 9u) mbox.val = kbcode;
        else if (r == 10u) {
            uint32_t s = prng_state ^ (cyc & 0xFFu);
            s ^= s << 7; s ^= s >> 9; s ^= s << 8;
            prng_state = s ? s : 0xACE1u;
            mbox.val = (uint8_t)(prng_state & 0xFFu);
        } else if (r == 14u) mbox.val = irqst;
        else if (r == 15u) {
            uint8_t sk = 0xFFu;
            if (host_io[5] & 1u) sk &= (uint8_t)~0x04u;
            if ((host_io[5] & 2u) || (is_5200 && (host_io[1] & 4u) == 0u)) sk &= (uint8_t)~0x08u;
            mbox.val = sk;
        } else mbox.val = 0xFFu;
    } else {
        uint8_t v = (uint8_t)(mbox.val & 0xFFu);
        if (r < 8u) {
            int ch = (int)(r >> 1);
            if ((r & 1u) == 0u) audf[ch] = v; else audc[ch] = v;
            pokey_update_voice(ch);
        } else if (r == 8u) {
            audctl = v;
            int ch;
            for (ch = 0; ch < 4; ch++) pokey_update_voice(ch);
        } else if (r == 14u) {
            irqen = v;
            irqst = (uint8_t)(irqst | (uint8_t)(~v));
            ctl = (((uint8_t)(~irqst) & irqen) != 0u) ? 1u : 0u;
        } else if (r == 15u) skctl = v;
    }
    return ctl;
}

static uint32_t handle_antic(uint32_t kind, uint8_t r, uint32_t cyc, uint32_t ctl) {
    if (kind == KIND_READ) {
        if (r == 0x0Bu) {
            uint32_t vc = (cyc - frame_start_cyc) / 228u;
            if (vc > 130u) vc = 130u;
            mbox.val = (uint8_t)vc;
            if (++vcount_polls >= 8u && (int32_t)(next_tick_cyc - cyc) > 300) ctl |= 8u;
        } else if (r == 0x0Fu) mbox.val = nmist;
        else mbox.val = 0xFFu;
    } else {
        vcount_polls = 0;
        if (r == 15u) nmist = (uint8_t)(nmist & 0x3Fu);
        else antic_w[r] = (uint8_t)(mbox.val & 0xFFu);
    }
    return ctl;
}

int main(void) {
    uint32_t kind = mbox.op;
    uint32_t cyc  = mbox.total_cycles;

    if (kind == KIND_INIT) { a800_init(cyc); return 0; }

    if (kind == KIND_TICK) {
        frame_start_cyc = cyc;
        vcount_polls = 0;
        next_tick_cyc += A800_FRAME_CYC;
        if ((int32_t)(next_tick_cyc - cyc) < 1000) next_tick_cyc = cyc + A800_FRAME_CYC;
        mbox.next_event_cyc = next_tick_cyc;

        if (host_io[4] != last_kb_seq) {
            last_kb_seq = host_io[4];
            kbcode = host_io[3];
            irqst = (uint8_t)(irqst & (uint8_t)~0x40u);
        }
        nmist = (uint8_t)((nmist & 0x3Fu) | 0x40u);
        {
            uint32_t ctl = 0;
            if ((antic_w[14] & 0x40u) != 0u) ctl |= 2u;
            if (((uint8_t)(~irqst) & irqen) != 0u) ctl |= 1u;
            mbox.ctl_flags = ctl;
        }
        render_antic_frame();
        return 0;
    }

    {
        uint16_t addr = (uint16_t)(mbox.addr & 0xFFFFu);
        uint8_t  page = (uint8_t)(addr >> 8);
        uint32_t ctl  = (((uint8_t)(~irqst) & irqen) != 0u) ? 1u : 0u;

        if (is_5200) {
            if (page == 0xC0u)      handle_gtia(kind, (uint8_t)(addr & 0x1Fu));
            else if (page == 0xD4u) ctl = handle_antic(kind, (uint8_t)(addr & 0x0Fu), cyc, ctl);
            else if (page == 0xE8u) ctl = handle_pokey(kind, (uint8_t)(addr & 0x0Fu), cyc, ctl);
            else if (kind == KIND_READ) mbox.val = 0xFFu;
        } else {
            if (page == 0xD0u)      handle_gtia(kind, (uint8_t)(addr & 0x1Fu));
            else if (page == 0xD2u) ctl = handle_pokey(kind, (uint8_t)(addr & 0x0Fu), cyc, ctl);
            else if (page == 0xD3u) {
                uint8_t r = (uint8_t)(addr & 3u);
                if (kind == KIND_READ) {
                    mbox.val = (r == 0u) ? host_io[0] : ((r == 1u) ? pia_portb : ((r == 2u) ? pia_pactl : pia_pbctl));
                } else {
                    uint8_t v = (uint8_t)(mbox.val & 0xFFu);
                    if (r == 1u) { pia_portb = v; apply_portb_mmu(v); }
                    else if (r == 2u) pia_pactl = v;
                    else if (r == 3u) pia_pbctl = v;
                }
            } else if (page == 0xD4u) ctl = handle_antic(kind, (uint8_t)(addr & 0x0Fu), cyc, ctl);
            else if (kind == KIND_READ) mbox.val = 0xFFu;
        }

        mbox.next_event_cyc = next_tick_cyc;
        mbox.ctl_flags = ctl;
        return 0;
    }
}
