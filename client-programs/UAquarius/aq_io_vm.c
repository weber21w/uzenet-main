/*
 * UAquarius — Mattel Aquarius (1983) + Mini-Expander (AY-3-8910 + Dual Hand Controllers) VM
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO Aquarius firmware hardcoding!):
 *   - COPROC_CPU_Z80 @ 3.579545 MHz (59,659 T-states/frame @ 60 Hz NTSC)
 *   - 4 KiB Aquarius Internal RAM ($3000-$3FFF) directly in SLOT_VM_DATA (aq_vram[4096]):
 *       * $3000-$33FF: 40x24 Character Matrix (visible rows at $3028-$33E7)
 *       * $3400-$37FF: 40x24 Color Attribute Matrix (hi nibble = FG 0..15, lo nibble = BG 0..15)
 *       * $3800-$3FFF: 2 KiB System Work RAM
 *   - 16-bit Z80 I/O Port Hooks (COPROC_IO_HOOK_FLAG_Z80_IO, 0x0000..0xFFFF):
 *       * $F6 (R/W): Mini-Expander AY-3-8910 Data (3x PULSE + 1x LFSR + Env @ 1.789772 MHz)
 *                    & Dual Hand Controllers on AY Port A (reg 14) / Port B (reg 15)
 *       * $F7 (W):   Mini-Expander AY-3-8910 Register Select (0..15)
 *       * $FC (W):   1-Bit Speaker / Cassette Out
 *       * $FD (R):   Vertical Sync Status (bit 0 = 0 during the 62 blank lines, 1 in the 200 visible)
 *       * $FF (R):   8x6 Aquarius Keyboard Matrix (column mask in high byte B = A8..A15, active-LOW!)
 *       * $FF (W):   Scrambler: cartridge reads are XORed with the value (done by XORing the image)
 *       * $F0-$F1:   Fast PS/2 ASCII Key Queue (for interactive Open Aquarius BASIC)
 *   - Video: 40x24 16-color TEA1002 -> 160x192 4bpp via dirty-hashed 160x4 FB_OP_SPRITE strips!
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

#define SLOT_VM_DATA    0
#define SLOT_VM_CODE    1
#define SLOT_CART_ROM   4   /* must match main.c */

/* Generic GPU opcodes */
#define FB_OP_SPRITE    0x05

/* Generic APU opcodes */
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

/* IO_HOOK_VM mailbox kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Mattel Aquarius NTSC timing: 3.579545 MHz / 60 Hz = 59,659 T-states/frame
 * 4 render bands of 12 strips (48 strips = 192 lines = 24 rows x 8 lines): three of
 * 14,915 T-states and one of 14,914, so the bands add up to exactly one frame.
 * $FD bit 0 is 0 for the 62 non-display lines of the 262-line frame (as MAME's vsync_r:
 * 0 outside lines 16..215): 62 * 59,659 / 262 = 14,117 T-states, starting at band 0. */
#define AQ_FRAME_CYC    59659u
#define AQ_BAND_CYC     14915u
#define AQ_VSYNC_LEN    14117u

/* MUST be first global (offset 4 in SLOT_VM_DATA): 4 KiB Aquarius RAM ($3000-$3FFF) */
uint8_t aq_vram[4096];

/* Standard 24-byte COPROC_IO_HOOK_VM mailbox */
typedef struct {
    uint32_t addr;
    uint32_t val;
    uint32_t op;
    uint32_t total_cycles;
    uint32_t ctl_flags;
    uint32_t next_event_cyc;
} io_mbox_t;

io_mbox_t mbox;

/* Host-written inputs (16 bytes, uploaded once per frame by AVR):
 *   [0..7]  8 Aquarius keyboard columns (bits 5..0 active-LOW, 0xFF = none)
 *   [8]     P1 Mini-Expander Hand Controller (active-LOW: b0=Down, b1=Right, b2=Up, b3=Left, b4=Fire1, b5=Fire2, b6=K3, b7=K4)
 *   [9]     P2 Mini-Expander Hand Controller (active-LOW, same layout)
 *   [10]    cfg_flags: b0=force_redraw
 *   [11]    kbd_ascii_char (PS/2 ASCII for Open Aquarius BASIC)
 *   [12]    kbd_ascii_seq  (incremented on each new key)
 *   [13..15] reserved */
uint8_t host_io[16];

/* Host-readable Aquarius status (16 bytes) */
uint8_t aq_status[16];

/* 256-glyph x 4x8 Aquarius Character ROM (4 bytes/glyph = 1,024 B, uploaded by AVR on init!) */
uint8_t aq_chr[1024];

/* 160x4 opaque strip scratch for FB_OP_SPRITE (640 B) */
uint8_t strip_buf[640];

/* Dirty-strip hash cache (48 strips of 160x4 = 192 lines = 24 Aquarius char rows) */
static uint32_t strip_hash[48];

/* 4-byte-aligned GPU / APU command buffer */
static uint32_t cmd_words[8];
#define cmd_buf ((uint8_t *)cmd_words)

/* Mini-Expander AY-3-8910 ($F6/$F7) @ 1.789772 MHz */
static uint8_t  ay_reg[16];
static uint8_t  ay_sel;
static uint8_t  ay_init_mask;
static uint8_t  ay_env_phase;
static uint8_t  ay_env_dir;
static uint16_t ay_env_cnt;

/* 1-bit Beeper ($FC) state */
static uint8_t  spk_last;
static uint8_t  spk_toggles;
static uint8_t  spk_active;

/* VSync & band scheduler */
static uint32_t next_band_cyc;
static uint32_t vsync_end_cyc;
static uint8_t  band_idx;
static uint8_t  in_vsync;

/* $FF scrambler. Cart ROM is mapped straight into the Z80 bus, so the VM can't XOR the
 * reads; it XORs the SLOT_CART_ROM image instead whenever the key changes.
 *   cart_cfg[0] = key currently applied to the image, [1..2] = image length (LE).
 *   main.c writes {0, len} after uploading a fresh image; INIT un-applies a held key. */
uint8_t cart_cfg[4];
uint8_t xor_lut[256];

/* Fast PS/2 ASCII key ring ($F0/$F1) */
static uint8_t  key_ring[16];
static uint8_t  key_head, key_tail, last_key_seq;

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

/* =========================================================================
 * Mini-Expander AY-3-8910 PSG @ 1.789772 MHz -> 4 Generic APU Voices
 * ========================================================================= */
static uint8_t ay_ch_vol4(uint8_t ch) {
    uint8_t r = ay_reg[8u + ch];
    return (r & 0x10u) ? ay_env_phase : (uint8_t)(r & 0x0Fu);
}

static void ay_sync_tone(uint8_t ch) {
    uint8_t mix = ay_reg[7];
    uint8_t vol4 = ay_ch_vol4(ch);
    if ((mix & (1u << ch)) != 0u || vol4 == 0u) {
        if (ch == 0u && spk_active) return;
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch;
        cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        return;
    }
    uint16_t per = (uint16_t)ay_reg[ch * 2u] |
                   ((uint16_t)(ay_reg[ch * 2u + 1u] & 0x0Fu) << 8);
    if (per < 2u) per = 2u;
    /* Aquarius Mini-Expander AY clock = 1,789,772 Hz -> f = 111,861 / per Hz */
    uint32_t hz = 111861u / (uint32_t)per;
    if (hz < 30u) hz = 30u;
    if (hz > 4500u) hz = 4500u;
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(vol4 * 12u);

    if ((ay_init_mask & (1u << ch)) == 0u) {
        ay_init_mask |= (uint8_t)(1u << ch);
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = ch;
        cmd_buf[2] = APU_SRC_PULSE; cmd_buf[3] = 128u;
        cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = ch;
        cmd_buf[2] = APU_P_DUTY; cmd_buf[3] = 128u;
        __apu_write(cmd_buf, 4);
    }
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = ch; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = ch;
    cmd_buf[10] = v8; cmd_buf[11] = 0u;
    __apu_write(cmd_buf, 12);
}

static void ay_sync_noise(void) {
    uint8_t mix = ay_reg[7];
    uint8_t nv = 0u;
    if ((mix & 0x08u) == 0u) { uint8_t v = ay_ch_vol4(0u); if (v > nv) nv = v; }
    if ((mix & 0x10u) == 0u) { uint8_t v = ay_ch_vol4(1u); if (v > nv) nv = v; }
    if ((mix & 0x20u) == 0u) { uint8_t v = ay_ch_vol4(2u); if (v > nv) nv = v; }
    if (nv == 0u) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 3u;
        cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        return;
    }
    uint32_t np = (uint32_t)(ay_reg[6] & 0x1Fu);
    if (np == 0u) np = 1u;
    uint32_t hz = 111861u / np;
    if (hz < 180u) hz = 180u;
    if (hz > 7600u) hz = 7600u;
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(nv * 10u);

    if ((ay_init_mask & 8u) == 0u) {
        ay_init_mask |= 8u;
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = 3u;
        cmd_buf[2] = APU_SRC_LFSR; cmd_buf[3] = 128u;
        cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
        cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u; cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x09u;
        cmd_buf[4] = APU_W_PARAM; cmd_buf[5] = 3u; cmd_buf[6] = APU_P_LFSR_W;  cmd_buf[7] = 17u;
        __apu_write(cmd_buf, 8);
    }
    cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = 3u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
    wr32(&cmd_buf[4], pinc);
    cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = 3u;
    cmd_buf[10] = v8; cmd_buf[11] = 0u;
    __apu_write(cmd_buf, 12);
}

static void ay_sync_all(void) {
    ay_sync_tone(0u);
    ay_sync_tone(1u);
    ay_sync_tone(2u);
    ay_sync_noise();
}

static void ay_step_envelope_60hz(void) {
    if (((ay_reg[8] | ay_reg[9] | ay_reg[10]) & 0x10u) == 0u) return;
    uint16_t eper = (uint16_t)ay_reg[11] | ((uint16_t)ay_reg[12] << 8);
    if (eper == 0u) eper = 1u;
    uint32_t acc = 116u + (uint32_t)ay_env_cnt;
    uint32_t steps = acc / (uint32_t)eper;
    ay_env_cnt = (uint16_t)(acc % (uint32_t)eper);
    if (steps == 0u) return;
    if (steps > 16u) steps = 16u;
    uint8_t shape = ay_reg[13] & 0x0Fu;
    uint8_t hold = (shape & 1u) || ((shape & 8u) == 0u);
    uint8_t alt  = (shape & 2u) != 0u;
    while (steps--) {
        if (ay_env_dir == 0u) {
            if (ay_env_phase > 0u) ay_env_phase--;
            else if (hold) { ay_env_phase = (shape & 8u) ? ((alt ^ ((shape & 4u) != 0u)) ? 15u : 0u) : 0u; break; }
            else if (alt) { ay_env_dir = 1u; ay_env_phase = 0u; }
            else ay_env_phase = 15u;
        } else {
            if (ay_env_phase < 15u) ay_env_phase++;
            else if (hold) { ay_env_phase = (shape & 8u) ? (alt ? 0u : 15u) : 0u; break; }
            else if (alt) { ay_env_dir = 0u; ay_env_phase = 15u; }
            else ay_env_phase = 0u;
        }
    }
    ay_sync_all();
}

/* =========================================================================
 * 40x24 16-Color Character/Block-Mosaic Renderer -> 160x192 4bpp Strips
 * ========================================================================= */
static void aq_render_band(uint8_t s0, uint8_t s1) {
    if (host_io[10] & 1u) {
        uint8_t i;
        for (i = 0u; i < 48u; i++) strip_hash[i] = 0x5A5A5A5Au;
        host_io[10] &= (uint8_t)~1u;
    }

    uint16_t strip_off = (uint16_t)((uint32_t)strip_buf);
    uint8_t s;
    for (s = s0; s < s1; s++) {
        uint8_t crow = (uint8_t)(s >> 1);      /* Aquarius visible row 0..23 */
        uint8_t half = (uint8_t)(s & 1u);      /* 0 = scanlines 0..3, 1 = scanlines 4..7 */
        uint16_t voff = (uint16_t)(40u + (uint16_t)crow * 40u); /* $3028 + crow*40 */

        /* Fast 32-bit FNV hash over 40 chars + 40 colors (20 uint32_t words) */
        uint32_t h = 2166136261u ^ ((uint32_t)half << 24);
        uint8_t k;
        for (k = 0u; k < 40u; k += 4u) {
            uint32_t wc = *(uint32_t *)&aq_vram[voff + k];
            uint32_t wa = *(uint32_t *)&aq_vram[0x400u + voff + k];
            h = (h ^ wc) * 16777619u;
            h = (h ^ wa) * 16777619u;
        }
        if (h == strip_hash[s]) continue;

        /* Render 40 chars x 4 scanlines into strip_buf[640] (4 px wide per char = 160 px!) */
        uint8_t col;
        for (col = 0u; col < 40u; col++) {
            uint8_t ch   = aq_vram[voff + col];
            uint8_t attr = aq_vram[0x400u + voff + col];
            uint8_t fg   = (uint8_t)((attr >> 4) & 0x0Fu);
            uint8_t bg   = (uint8_t)(attr & 0x0Fu);
            uint16_t goff = (uint16_t)(((uint16_t)ch << 2) + (half << 1));
            uint8_t b0 = aq_chr[goff];
            uint8_t b1 = aq_chr[goff + 1u];
            uint8_t r0 = (uint8_t)(b0 >> 4);
            uint8_t r1 = (uint8_t)(b0 & 0x0Fu);
            uint8_t r2 = (uint8_t)(b1 >> 4);
            uint8_t r3 = (uint8_t)(b1 & 0x0Fu);
            uint16_t dx = (uint16_t)(col << 2);

            strip_buf[dx + 0u] = (r0 & 8u) ? fg : bg;
            strip_buf[dx + 1u] = (r0 & 4u) ? fg : bg;
            strip_buf[dx + 2u] = (r0 & 2u) ? fg : bg;
            strip_buf[dx + 3u] = (r0 & 1u) ? fg : bg;

            strip_buf[160u + dx + 0u] = (r1 & 8u) ? fg : bg;
            strip_buf[160u + dx + 1u] = (r1 & 4u) ? fg : bg;
            strip_buf[160u + dx + 2u] = (r1 & 2u) ? fg : bg;
            strip_buf[160u + dx + 3u] = (r1 & 1u) ? fg : bg;

            strip_buf[320u + dx + 0u] = (r2 & 8u) ? fg : bg;
            strip_buf[320u + dx + 1u] = (r2 & 4u) ? fg : bg;
            strip_buf[320u + dx + 2u] = (r2 & 2u) ? fg : bg;
            strip_buf[320u + dx + 3u] = (r2 & 1u) ? fg : bg;

            strip_buf[480u + dx + 0u] = (r3 & 8u) ? fg : bg;
            strip_buf[480u + dx + 1u] = (r3 & 4u) ? fg : bg;
            strip_buf[480u + dx + 2u] = (r3 & 2u) ? fg : bg;
            strip_buf[480u + dx + 3u] = (r3 & 1u) ? fg : bg;
        }

        uint8_t y0 = (uint8_t)(s << 2);
        cmd_buf[0]  = FB_OP_SPRITE;
        cmd_buf[1]  = SLOT_VM_DATA;
        cmd_buf[2]  = 0u;
        cmd_buf[3]  = 0u;
        cmd_buf[4]  = 0u; cmd_buf[5]  = 0u;
        cmd_buf[6]  = y0; cmd_buf[7]  = 0u;
        cmd_buf[8]  = 160u; cmd_buf[9]  = 0u;
        cmd_buf[10] = 4u;   cmd_buf[11] = 0u;
        cmd_buf[12] = (uint8_t)(strip_off & 0xFFu);
        cmd_buf[13] = (uint8_t)((strip_off >> 8) & 0xFFu);
        cmd_buf[14] = 160u; cmd_buf[15] = 0u;
        __fb_draw(cmd_buf, 16);
        strip_hash[s] = h;
    }
}

/* XOR the whole cart image with k, 512 B at a time through strip_buf (native LUT remap) */
static void cart_xor_image(uint8_t k) {
    uint16_t len = (uint16_t)cart_cfg[1] | ((uint16_t)cart_cfg[2] << 8);
    uint16_t i, off;
    if (k == 0u || len == 0u) return;
    for (i = 0u; i < 256u; i++) xor_lut[i] = (uint8_t)(i ^ k);
    uint16_t sb = (uint16_t)((uint32_t)strip_buf);
    for (off = 0u; off < len; off += 512u) {
        uint16_t n = (uint16_t)((len - off > 512u) ? 512u : (len - off));
        __slot_copy(0xFF, sb, SLOT_CART_ROM, off, n);
        __memop(5, strip_buf, xor_lut, n);
        __slot_copy(SLOT_CART_ROM, off, 0xFF, sb, n);
    }
}

static void aq_init(void) {
    uint16_t i;
    /* A reset clears the scrambler: put back the unscrambled cart image */
    cart_xor_image(cart_cfg[0]);
    cart_cfg[0] = 0u;
    /* Clear character matrix to spaces ($20), color matrix to White-on-Black ($70), work RAM to 0 */
    memset(&aq_vram[0], 0x20, 1024u);
    memset(&aq_vram[1024], 0x70, 1024u);
    memset(&aq_vram[2048], 0x00, 2048u);

    for (i = 0u; i < 16u; i++) ay_reg[i] = 0u;
    ay_reg[7] = 0x3Fu;
    ay_sel = 0u;
    ay_init_mask = 0u;
    ay_env_phase = 15u;
    ay_env_dir = 0u;
    ay_env_cnt = 0u;
    spk_last = 0u; spk_toggles = 0u; spk_active = 0u;
    ay_sync_all();

    for (i = 0u; i < 10u; i++) host_io[i] = 0xFFu;
    host_io[10] = 1u;
    for (i = 0u; i < 48u; i++) strip_hash[i] = 0x5A5A5A5Au;
    for (i = 0u; i < 16u; i++) aq_status[i] = 0u;

    key_head = 0u; key_tail = 0u; last_key_seq = host_io[12];
    band_idx = 0u;
    in_vsync = 1u;
    next_band_cyc = mbox.total_cycles + AQ_BAND_CYC;
    vsync_end_cyc = mbox.total_cycles + AQ_VSYNC_LEN;
    mbox.ctl_flags = 0u;
    mbox.next_event_cyc = vsync_end_cyc;
}

static void aq_io_write(uint16_t port, uint8_t val) {
    uint8_t p = (uint8_t)(port & 0xFFu);
    if (p == 0xF7u) {
        ay_sel = val & 0x0Fu;
    } else if (p == 0xF6u) {
        if (ay_sel < 14u) {
            ay_reg[ay_sel] = val;
            if (ay_sel == 13u) {
                uint8_t atk = (val & 4u) != 0u;
                ay_env_phase = atk ? 0u : 15u;
                ay_env_dir   = atk ? 1u : 0u;
                ay_env_cnt   = 0u;
                ay_sync_all();
            } else if (ay_sel <= 5u) {
                ay_sync_tone(ay_sel >> 1);
            } else if (ay_sel == 6u) {
                ay_sync_noise();
            } else if (ay_sel == 7u) {
                ay_sync_all();
            } else if (ay_sel >= 8u && ay_sel <= 10u) {
                ay_sync_tone(ay_sel - 8u);
                ay_sync_noise();
            }
        }
    } else if (p == 0xFFu) {
        /* Scrambler key: re-XOR the cart image from the old key to the new one */
        if (val != cart_cfg[0]) {
            cart_xor_image((uint8_t)(val ^ cart_cfg[0]));
            cart_cfg[0] = val;
        }
    } else if (p == 0xFCu) {
        /* 1-bit internal Aquarius speaker ($FC bit 0) */
        uint8_t b = val & 1u;
        if (b != spk_last) {
            spk_last = b;
            if (spk_toggles < 250u) spk_toggles++;
        }
    }
}

static uint8_t aq_io_read(uint16_t port) {
    uint8_t p = (uint8_t)(port & 0xFFu);
    if (p == 0xFDu) {
        /* Vertical Sync status: bit 0 = 0 during vertical blank, 1 during the display */
        return (in_vsync && (int32_t)(mbox.total_cycles - vsync_end_cyc) < 0) ? 0x00u : 0x01u;
    }
    if (p == 0xFFu) {
        /* Authentic 8x6 Aquarius Keyboard Matrix: high byte B selects columns active-LOW */
        uint8_t col_mask = (uint8_t)(port >> 8);
        uint8_t res = 0x3Fu;
        uint8_t c;
        for (c = 0u; c < 8u; c++) {
            if ((col_mask & (1u << c)) == 0u) {
                res &= host_io[c];
            }
        }
        return (uint8_t)(res | 0xC0u);
    }
    if (p == 0xF6u) {
        /* Mini-Expander AY-3-8910 Read: reg 14 = P1 Controller, reg 15 = P2 Controller */
        if (ay_sel == 14u) return host_io[8];
        if (ay_sel == 15u) return host_io[9];
        return ay_reg[ay_sel];
    }
    if (p == 0xF0u) {
        return (key_head != key_tail) ? 1u : 0u;
    }
    if (p == 0xF1u) {
        if (key_head == key_tail) return 0u;
        uint8_t ch = key_ring[key_tail];
        key_tail = (uint8_t)((key_tail + 1u) & 15u);
        return ch;
    }
    return 0xFFu;
}

static void aq_tick(void) {
    uint32_t now = mbox.total_cycles;

    if (host_io[12] != last_key_seq) {
        last_key_seq = host_io[12];
        uint8_t ch = host_io[11];
        if (ch) {
            uint8_t nxt = (uint8_t)((key_head + 1u) & 15u);
            if (nxt != key_tail) {
                key_ring[key_head] = ch;
                key_head = nxt;
            }
        }
    }

    if (in_vsync && (int32_t)(now - vsync_end_cyc) >= 0) {
        in_vsync = 0u;
    }

    if ((int32_t)(now - next_band_cyc) >= 0) {
        uint8_t s0 = (uint8_t)(band_idx * 12u);
        uint8_t s1 = (uint8_t)(s0 + 12u);
        aq_render_band(s0, s1);

        band_idx = (uint8_t)((band_idx + 1u) & 3u);
        if (band_idx == 0u) {
            in_vsync = 1u;
            vsync_end_cyc = now + AQ_VSYNC_LEN;
            aq_status[0]++;
            ay_step_envelope_60hz();

            /* Synthesize 1-bit $FC speaker pitch if toggled */
            if (spk_toggles > 1u) {
                uint32_t hz = (uint32_t)spk_toggles * 30u;
                if (hz < 120u) hz = 120u;
                if (hz > 3600u) hz = 3600u;
                uint32_t pinc = hz * 272974u;
                spk_active = 1u;
                if ((ay_init_mask & 1u) == 0u) {
                    ay_init_mask |= 1u;
                    cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = 0u;
                    cmd_buf[2] = APU_SRC_PULSE; cmd_buf[3] = 128u;
                    cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
                    wr32(&cmd_buf[8], pinc);
                    cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
                    __apu_write(cmd_buf, 16);
                }
                cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = 0u; cmd_buf[2] = 0u; cmd_buf[3] = 0u;
                wr32(&cmd_buf[4], pinc);
                cmd_buf[8] = APU_W_VOL_PAN; cmd_buf[9] = 0u;
                cmd_buf[10] = 140u; cmd_buf[11] = 0u;
                __apu_write(cmd_buf, 12);
                spk_toggles = 0u;
            } else if (spk_active) {
                spk_active = 0u;
                ay_sync_tone(0u);
            }
        }

        next_band_cyc += (band_idx == 0u) ? (AQ_BAND_CYC - 1u) : AQ_BAND_CYC; /* 3 x 14,915 + 14,914 */
        if ((int32_t)(next_band_cyc - now) <= 0) next_band_cyc = now + AQ_BAND_CYC;
    }

    uint32_t nxt = next_band_cyc;
    if (in_vsync && (int32_t)(vsync_end_cyc - nxt) < 0) nxt = vsync_end_cyc;
    if ((int32_t)(nxt - now) <= 0) nxt = now + 8u;
    mbox.next_event_cyc = nxt;
}

int main(void) {
    uint32_t kind = mbox.op & 3u;
    if (kind == KIND_INIT) {
        aq_init();
        return 0;
    }
    if (kind == KIND_TICK) {
        aq_tick();
        return 0;
    }
    if (kind == KIND_WRITE) {
        aq_io_write((uint16_t)mbox.addr, (uint8_t)mbox.val);
    } else {
        mbox.val = (uint32_t)aq_io_read((uint16_t)mbox.addr);
    }
    uint32_t nxt = next_band_cyc;
    if (in_vsync && (int32_t)(vsync_end_cyc - nxt) < 0) nxt = vsync_end_cyc;
    if ((int32_t)(nxt - mbox.total_cycles) <= 0) nxt = mbox.total_cycles + 8u;
    mbox.next_event_cyc = nxt;
    return 0;
}
