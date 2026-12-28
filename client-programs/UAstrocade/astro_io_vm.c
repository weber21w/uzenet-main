/*
 * UAstrocade — Bally Astrocade (1978) Custom Data/Address/Sound Chip VM
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO Astrocade firmware hardcoding!):
 *   - COPROC_CPU_Z80 @ 1.789772 MHz (29,829 T-states/frame @ 60 Hz NTSC)
 *   - 16-bit Z80 I/O port hooks (COPROC_IO_HOOK_FLAG_Z80_IO, 0x0000..0xFFFF):
 *       * Video Colors ($00-$07) + Color Block Transfer ($0B, OTDR with B reg)
 *         from authentic 256-color Bally Astrocade NTSC palette (31 hues x 8 lum + 8 gray)
 *       * Horizontal Color Boundary ($09): splits screen at x = val & 0xFC into
 *         Left Palette (colors 0..3) and Right Palette (colors 4..7) = 8 simultaneous colors!
 *       * Vertical Blank Line ($0A), Mode ($08), Magic Register ($0C), Expand ($19),
 *         Screen Interrupt ($0D-$0F) + Live Vertical Beam Counter (read $0E)
 *       * Custom Astrocade Sound Chip ($10-$17) + Sound Block Transfer ($18, OTDR):
 *         Master Oscillator + 3 Tone Generators + Vibrato + Noise -> 4 generic APU voices
 *       * 4 Hand Controllers ($10-$13), 24-Key Keypad ($14-$17), 4 Analog Twist Knobs ($1C-$1F)
 *   - Video: 4 KiB Astrocade VRAM ($4000-$4FFF, 160x102 2bpp) -> 160x200 4bpp
 *     pixel-perfect scanline-doubled via dirty-tracked 160x4 FB_OP_SPRITE strips!
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slot assignments (must match main.c!) */
#define SLOT_VM_DATA    0
#define SLOT_VM_CODE    1
#define SLOT_RAM_EXP    2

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
#define APU_P_LFSR_LO   4
#define APU_P_LFSR_W    6

/* IO_HOOK_VM mailbox kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Authentic Bally Astrocade NTSC timing: 1.789772 MHz / 60 Hz = 29,829 T-states/frame
 * 5 render bands per frame (~5,966 T-states each = 10 strips/band = 20 Astrocade rows). */
#define ASTRO_FRAME_CYC 29829u
#define ASTRO_BAND_STEP 5966u
#define ASTRO_INT_PULSE 16u

/* MUST be first global (offset 4 in SLOT_VM_DATA): 4 KiB Astrocade VRAM ($4000-$4FFF) */
uint8_t astro_vram[4096];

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
 *   [0..3]  P1..P4 Hand Controllers (active-HIGH: b0=Up, b1=Dn, b2=Lt, b3=Rt, b4=Trigger)
 *   [4..7]  24-Key Keypad Columns 0..3 (active-HIGH)
 *   [8..11] P1..P4 Analog Twist Knobs (0..255)
 *   [12]    cfg_flags: bit0 = force_redraw
 *   [13..15] reserved */
uint8_t host_io[16];

/* Host-readable palette & video status block (20 bytes, read by AVR when needed):
 *   [0..3]  Left Colors  0..3 (ports $07, $06, $05, $04) in Uzebox BBGGGRRR
 *   [4..7]  Right Colors 0..3 (ports $03, $02, $01, $00) in Uzebox BBGGGRRR
 *   [8..15] Fixed HUD/overlay palette entries
 *   [16]    x_split (0..160 horizontal color boundary)
 *   [17]    vblank_rows (0..100 active Astrocade rows)
 *   [18]    pal_seq (incremented on any color register change)
 *   [19]    frame_seq (incremented every 60 Hz frame) */
uint8_t astro_status[20];

/* Authentic Bally Astrocade Video / Interrupt / Magic / Sound registers */
uint8_t col_reg[8];      /* $00=R3, $01=R2, $02=R1, $03=R0, $04=L3, $05=L2, $06=L1, $07=L0 */
uint8_t vid_mode;        /* $08: bit0=hi-res */
uint8_t x_split;         /* $09: horizontal color boundary (0..160, 4-px steps) */
uint8_t vblank_line;     /* $0A: vertical blank scanline (default 204 -> 102 rows) */
uint8_t magic_reg;       /* $0C: magic shift/rotate/expand/OR/XOR/flop */
uint8_t magic_expand;    /* $19: expand foreground/background 2-bit colors */
uint8_t intercept_reg;   /* $08 read: collision/intercept feedback */
uint8_t int_line;        /* $0D: screen interrupt line */
uint8_t int_vec;         /* $0E: IM 2 interrupt vector */
uint8_t int_en;          /* $0F: bit3=screen INT enable */

/* Custom Sound Chip ($10-$17):
 *   [0]=$10 Master Osc Period, [1..3]=$11-$13 Tone A/B/C Periods,
 *   [4]=$14 Vibrato (bits7..6=speed, bits5..0=depth),
 *   [5]=$15 Tone C Vol (bits3..0) + Noise AM/Mux (bits5..4),
 *   [6]=$16 Tone B Vol (bits7..4) | Tone A Vol (bits3..0),
 *   [7]=$17 Noise Vol */
uint8_t snd_reg[8];
uint8_t snd_init_mask;
uint8_t vib_phase;
int8_t  vib_delta;

/* Timing & frame scheduler */
uint32_t frame_start_cyc;
uint32_t next_band_cyc;
uint32_t irq_end_cyc;
uint8_t  band_phase;
uint8_t  irq_active;

/* Dirty-strip video cache (50 strips of 160x4 = 200 lines) */
uint32_t strip_hash[50];

/* 160x4 opaque 1-byte-per-pixel strip scratch for FB_OP_SPRITE (640 bytes) */
uint8_t  strip_px[640];

/* 4-byte-aligned GPU / APU command buffer */
uint32_t cmd_words[12];
#define cmd_buf ((uint8_t *)cmd_words)

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

/* Authentic 256-entry Bally Astrocade NTSC Palette (31 hues x 8 lum + 8 gray) -> Uzebox BBGGGRRR */
static const uint8_t astro_pal_lut[256] = {
    0x00u, 0x09u, 0x52u, 0x5Bu, 0xA4u, 0xADu, 0xF6u, 0xFFu, 0x09u, 0x12u, 0x1Bu, 0x24u, 0x2Du, 0x36u, 0x36u, 0x7Fu,
    0x0Au, 0x13u, 0x1Cu, 0x1Du, 0x25u, 0x2Eu, 0x37u, 0x7Fu, 0x02u, 0x0Bu, 0x14u, 0x1Du, 0x26u, 0x2Fu, 0x37u, 0x77u,
    0x02u, 0x0Cu, 0x15u, 0x16u, 0x1Fu, 0x27u, 0x2Fu, 0xB7u, 0x03u, 0x05u, 0x0Du, 0x16u, 0x1Fu, 0x27u, 0x6Fu, 0xB7u,
    0x03u, 0x05u, 0x0Eu, 0x17u, 0x57u, 0x5Fu, 0x67u, 0xB7u, 0x03u, 0x05u, 0x06u, 0x4Fu, 0x57u, 0x9Fu, 0xA7u, 0xEFu,
    0x03u, 0x45u, 0x46u, 0x4Fu, 0x97u, 0x9Fu, 0xE7u, 0xEFu, 0x43u, 0x45u, 0x86u, 0x8Fu, 0x97u, 0xD7u, 0xDFu, 0xEFu,
    0x43u, 0x85u, 0x86u, 0xCEu, 0xD7u, 0xD7u, 0xDFu, 0xEFu, 0x43u, 0x84u, 0xC5u, 0xCEu, 0xD7u, 0xD7u, 0xDFu, 0xEFu,
    0x82u, 0xC4u, 0xC5u, 0xCDu, 0xD6u, 0xD7u, 0xDFu, 0xEFu, 0x82u, 0xC3u, 0xC4u, 0xCDu, 0xD6u, 0xDFu, 0xDFu, 0xEFu,
    0x81u, 0xC2u, 0xC3u, 0xCCu, 0xD5u, 0xDEu, 0xE7u, 0xEFu, 0x81u, 0xC2u, 0xCBu, 0xCBu, 0xD4u, 0xDDu, 0xE6u, 0xF7u,
    0x80u, 0xC1u, 0xCAu, 0xD3u, 0xDBu, 0xE4u, 0xE5u, 0xF6u, 0x80u, 0xC8u, 0xC9u, 0xD2u, 0xDBu, 0xE4u, 0xECu, 0xF6u,
    0x80u, 0xC8u, 0xD0u, 0xD9u, 0xE2u, 0xEBu, 0xECu, 0xF5u, 0x88u, 0xD0u, 0xD0u, 0xD8u, 0xE1u, 0xEAu, 0xF3u, 0xFDu,
    0x48u, 0x90u, 0xD8u, 0xE0u, 0xE9u, 0xEAu, 0xF3u, 0xFDu, 0x48u, 0x90u, 0x98u, 0xE0u, 0xE8u, 0xF1u, 0xFAu, 0xFCu,
    0x50u, 0x58u, 0xA0u, 0xA8u, 0xA8u, 0xF1u, 0xFAu, 0xFCu, 0x10u, 0x58u, 0x60u, 0x68u, 0xB0u, 0xB9u, 0xFAu, 0xFCu,
    0x10u, 0x18u, 0x20u, 0x68u, 0x70u, 0xB9u, 0xBAu, 0xBCu, 0x10u, 0x20u, 0x20u, 0x28u, 0x70u, 0x79u, 0x7Au, 0xBCu,
    0x10u, 0x20u, 0x20u, 0x28u, 0x31u, 0x39u, 0x7Au, 0xBDu, 0x10u, 0x20u, 0x20u, 0x28u, 0x31u, 0x3Au, 0x3Bu, 0xBDu,
    0x10u, 0x18u, 0x20u, 0x29u, 0x32u, 0x3Bu, 0x3Bu, 0x7Du, 0x10u, 0x18u, 0x21u, 0x2Au, 0x32u, 0x3Bu, 0x3Cu, 0x7Eu,
    0x10u, 0x19u, 0x21u, 0x2Au, 0x33u, 0x34u, 0x3Du, 0x7Eu, 0x08u, 0x19u, 0x1Au, 0x23u, 0x2Cu, 0x35u, 0x3Eu, 0x7Eu,
};

/* Default power-on Bally Astrocade colors:
 *   Left:  L0=Deep Blue($80), L1=Bright Yellow($17), L2=Cyan($A5), L3=White($07)
 *   Right: R0=Deep Blue($80), R1=Bright Red($3C),    R2=Green($D5), R3=White($07) */
static const uint8_t def_col_reg[8] = {
    0x07u, 0xD5u, 0x3Cu, 0x80u,
    0x07u, 0xA5u, 0x17u, 0x80u
};

static const uint8_t hud_fixed_pal[8] = {
    0x00u, 0x52u, 0xFFu, 0x3Fu, 0x07u, 0xF8u, 0x38u, 0xC0u
};

static void astro_update_palette_status(void) {
    /* Left palette 0..3 = col_reg[7..4], Right palette 4..7 = col_reg[3..0] */
    astro_status[0] = astro_pal_lut[col_reg[7]];
    astro_status[1] = astro_pal_lut[col_reg[6]];
    astro_status[2] = astro_pal_lut[col_reg[5]];
    astro_status[3] = astro_pal_lut[col_reg[4]];
    astro_status[4] = astro_pal_lut[col_reg[3]];
    astro_status[5] = astro_pal_lut[col_reg[2]];
    astro_status[6] = astro_pal_lut[col_reg[1]];
    astro_status[7] = astro_pal_lut[col_reg[0]];
    astro_status[18]++;
}

/* =========================================================================
 * Custom Bally Astrocade Sound Chip ($10-$17) -> 4 Generic APU Voices
 * ========================================================================= */
static uint32_t astro_master_eff(void) {
    int32_t m = (int32_t)snd_reg[0] + (int32_t)vib_delta;
    if (m < 0) m = 0;
    if (m > 255) m = 255;
    return (uint32_t)(m + 1);
}

static void snd_sync_tone(uint8_t ch) {
    uint8_t vol4;
    if (ch == 0u)      vol4 = (uint8_t)(snd_reg[6] & 0x0Fu);
    else if (ch == 1u) vol4 = (uint8_t)((snd_reg[6] >> 4) & 0x0Fu);
    else               vol4 = (uint8_t)(snd_reg[5] & 0x0Fu);

    if (vol4 == 0u) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch;
        cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        return;
    }

    /* f = 1,789,772 / (4 * (M + 1) * (P + 1)) = 447,443 / ((M + 1) * (P + 1)) Hz */
    uint32_t div = astro_master_eff() * ((uint32_t)snd_reg[1u + ch] + 1u);
    if (div == 0u) div = 1u;
    uint32_t hz = 447443u / div;
    if (hz < 32u) hz = 32u;
    if (hz > 4500u) hz = 4500u;
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(vol4 * 12u);

    if ((snd_init_mask & (1u << ch)) == 0u) {
        snd_init_mask |= (uint8_t)(1u << ch);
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

static void snd_sync_noise(void) {
    uint8_t nv = (uint8_t)((snd_reg[7] >> 4) & 0x0Fu);
    if (nv == 0u && (snd_reg[7] & 0x0Fu) != 0u) nv = (uint8_t)(snd_reg[7] & 0x0Fu);
    if (nv == 0u && (snd_reg[5] & 0x20u) != 0u) {
        /* Noise Mux active with tone volume */
        nv = (uint8_t)(snd_reg[5] & 0x0Fu);
    }
    if (nv == 0u) {
        cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = 3u;
        cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        __apu_write(cmd_buf, 4);
        return;
    }

    uint32_t m = astro_master_eff();
    uint32_t hz = 111860u / m;
    if (hz < 180u) hz = 180u;
    if (hz > 7600u) hz = 7600u;
    uint32_t pinc = hz * 272974u;
    uint8_t v8 = (uint8_t)(nv * 11u);

    if ((snd_init_mask & 8u) == 0u) {
        snd_init_mask |= 8u;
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

static void snd_sync_all(void) {
    snd_sync_tone(0u);
    snd_sync_tone(1u);
    snd_sync_tone(2u);
    snd_sync_noise();
}

static void snd_step_vibrato_60hz(void) {
    uint8_t depth = (uint8_t)(snd_reg[4] & 0x3Fu);
    if (depth == 0u) {
        if (vib_delta != 0) {
            vib_delta = 0;
            snd_sync_all();
        }
        return;
    }
    uint8_t spd = (uint8_t)(((snd_reg[4] >> 6) & 3u) + 1u);
    vib_phase = (uint8_t)(vib_phase + (spd << 2));
    /* Triangle wave LFO (-depth/2 .. +depth/2) */
    uint8_t tri = (vib_phase & 0x80u) ? (uint8_t)(255u - vib_phase) : vib_phase;
    int32_t d = (((int32_t)tri - 64) * (int32_t)depth) >> 7;
    if (d != (int32_t)vib_delta) {
        vib_delta = (int8_t)d;
        snd_sync_all();
    }
}

/* =========================================================================
 * 160x100 2bpp -> 160x200 4bpp Dirty-Strip Video Renderer (8-color split!)
 * ========================================================================= */
static void astro_render_band(uint8_t s0, uint8_t s1) {
    if (host_io[12] & 1u) {
        uint8_t i;
        for (i = 0u; i < 50u; i++) strip_hash[i] = 0x5A5A5A5Au;
        host_io[12] &= (uint8_t)~1u;
    }

    uint8_t split_col = (uint8_t)(x_split >> 2);
    if (split_col > 40u) split_col = 40u;
    uint8_t vrows = (uint8_t)(vblank_line >> 1);
    if (vrows > 100u) vrows = 100u;

    uint16_t strip_off = (uint16_t)((uint32_t)strip_px);
    uint8_t budget = 10u;
    uint8_t s;
    for (s = s0; s < s1; s++) {
        uint8_t r0 = (uint8_t)(s << 1);
        uint16_t voff = (uint16_t)r0 * 40u;

        /* Fast 32-bit FNV hash over the 2 Astrocade rows (80 bytes) + split/vblank */
        uint32_t h = 2166136261u ^ ((uint32_t)split_col << 16) ^ ((uint32_t)vrows << 24);
        uint8_t k;
        for (k = 0u; k < 80u; k += 4u) {
            uint32_t w = *(uint32_t *)&astro_vram[voff + k];
            h = (h ^ w) * 16777619u;
        }
        if (h == strip_hash[s]) continue;
        if (budget == 0u) continue;
        budget--;

        /* Decode 2 Astrocade rows into 4 scanline-doubled display rows (160x4) */
        uint8_t row;
        for (row = 0u; row < 2u; row++) {
            uint8_t ar = (uint8_t)(r0 + row);
            uint16_t d0 = (uint16_t)row * 320u;
            uint16_t d1 = (uint16_t)(d0 + 160u);
            if (ar >= vrows) {
                uint8_t x;
                for (x = 0u; x < 160u; x++) {
                    strip_px[d0 + x] = 0u;
                    strip_px[d1 + x] = 0u;
                }
            } else {
                uint16_t src = (uint16_t)ar * 40u;
                uint8_t bx;
                for (bx = 0u; bx < 40u; bx++) {
                    uint8_t b = astro_vram[src + bx];
                    uint8_t base = (bx < split_col) ? 0u : 4u;
                    uint8_t p0 = (uint8_t)(base | ((b >> 6) & 3u));
                    uint8_t p1 = (uint8_t)(base | ((b >> 4) & 3u));
                    uint8_t p2 = (uint8_t)(base | ((b >> 2) & 3u));
                    uint8_t p3 = (uint8_t)(base | (b & 3u));
                    uint16_t px = (uint16_t)(bx << 2);
                    strip_px[d0 + px]      = p0;
                    strip_px[d0 + px + 1u] = p1;
                    strip_px[d0 + px + 2u] = p2;
                    strip_px[d0 + px + 3u] = p3;
                    strip_px[d1 + px]      = p0;
                    strip_px[d1 + px + 1u] = p1;
                    strip_px[d1 + px + 2u] = p2;
                    strip_px[d1 + px + 3u] = p3;
                }
            }
        }

        /* Blit 160x4 opaque strip to GPU framebuffer via FB_OP_SPRITE */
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

    if (s1 >= 50u) {
        astro_status[16] = x_split;
        astro_status[17] = vrows;
        astro_status[19]++;
    }
}

static void schedule_next_event(uint32_t now) {
    uint32_t nxt = next_band_cyc;
    if (irq_active && (int32_t)(irq_end_cyc - nxt) < 0) nxt = irq_end_cyc;
    if ((int32_t)(nxt - now) <= 0) nxt = now + 8u;
    mbox.next_event_cyc = nxt;
}

static void astro_init(void) {
    uint16_t i;
    uint32_t *vp = (uint32_t *)astro_vram;
    uint32_t *ve = vp + 1024u;
    while (vp < ve) {
        vp[0] = 0u; vp[1] = 0u; vp[2] = 0u; vp[3] = 0u;
        vp[4] = 0u; vp[5] = 0u; vp[6] = 0u; vp[7] = 0u;
        vp += 8;
    }

    for (i = 0u; i < 8u; i++) col_reg[i] = def_col_reg[i];
    for (i = 0u; i < 8u; i++) astro_status[8u + i] = hud_fixed_pal[i];
    vid_mode = 0u;
    x_split = 160u;      /* Default full-width Left palette */
    vblank_line = 204u;  /* 102 visible rows */
    magic_reg = 0u;
    magic_expand = 0u;
    intercept_reg = 0u;
    int_line = 204u;
    int_vec = 0u;
    int_en = 0u;

    for (i = 0u; i < 8u; i++) snd_reg[i] = 0u;
    snd_reg[0] = 15u;
    snd_init_mask = 0u;
    vib_phase = 0u;
    vib_delta = 0;

    astro_status[16] = x_split;
    astro_status[17] = 100u;
    astro_status[18] = 0u;
    astro_status[19] = 0u;
    astro_update_palette_status();

    for (i = 0u; i < 8u; i++) host_io[i] = 0u;
    for (i = 8u; i < 12u; i++) host_io[i] = 128u;
    host_io[12] = 1u;
    for (i = 0u; i < 50u; i++) strip_hash[i] = 0x5A5A5A5Au;

    snd_sync_all();

    uint32_t now = mbox.total_cycles;
    frame_start_cyc = now;
    next_band_cyc   = now + ASTRO_BAND_STEP;
    irq_end_cyc     = now;
    band_phase      = 0u;
    irq_active      = 0u;
    mbox.ctl_flags  = 0u;
    schedule_next_event(now);
}

static void astro_write_color(uint8_t idx, uint8_t val) {
    idx &= 7u;
    if (col_reg[idx] != val) {
        col_reg[idx] = val;
        astro_update_palette_status();
    }
}

static void astro_write_sound(uint8_t reg, uint8_t val) {
    reg &= 7u;
    snd_reg[reg] = val;
    if (reg == 0u || reg == 4u) {
        snd_sync_all();
    } else if (reg >= 1u && reg <= 3u) {
        snd_sync_tone((uint8_t)(reg - 1u));
    } else if (reg == 5u) {
        snd_sync_tone(2u);
        snd_sync_noise();
    } else if (reg == 6u) {
        snd_sync_tone(0u);
        snd_sync_tone(1u);
    } else {
        snd_sync_noise();
    }
}

static void astro_io_write(uint16_t port, uint8_t val) {
    uint8_t p = (uint8_t)(port & 0xFFu);
    if (p <= 0x07u) {
        astro_write_color(p, val);
    } else if (p == 0x08u) {
        vid_mode = val;
    } else if (p == 0x09u) {
        uint8_t ns = (uint8_t)(val & 0xFCu);
        if (ns > 160u) ns = 160u;
        x_split = ns;
        astro_status[16] = ns;
    } else if (p == 0x0Au) {
        vblank_line = val;
    } else if (p == 0x0Bu) {
        /* Color Block Transfer (Z80 OTDR puts pre-decrement B = 8..1 on A8..A15 -> 7..0!) */
        astro_write_color((uint8_t)(((port >> 8) - 1u) & 7u), val);
    } else if (p == 0x0Cu) {
        magic_reg = val;
    } else if (p == 0x0Du) {
        int_line = val;
    } else if (p == 0x0Eu) {
        int_vec = val;
    } else if (p == 0x0Fu) {
        int_en = val;
        if ((int_en & 0x08u) == 0u) {
            irq_active = 0u;
            mbox.ctl_flags &= ~1u;
        }
    } else if (p >= 0x10u && p <= 0x17u) {
        astro_write_sound((uint8_t)(p - 0x10u), val);
    } else if (p == 0x18u) {
        /* Sound Block Transfer (Z80 OTDR puts pre-decrement B = 8..1 on A8..A15 -> 7..0!) */
        astro_write_sound((uint8_t)(((port >> 8) - 1u) & 7u), val);
    } else if (p == 0x19u) {
        magic_expand = val;
    }
}

static uint8_t astro_io_read(uint16_t port) {
    uint8_t p = (uint8_t)(port & 0xFFu);
    if (p == 0x08u) {
        uint8_t r = intercept_reg;
        intercept_reg = 0u;
        return r;
    }
    if (p == 0x0Eu) {
        /* Authentic Vertical Beam Position Counter (0..261, ~114 T-states/line) */
        uint32_t dt = mbox.total_cycles - frame_start_cyc;
        uint32_t line = dt / 114u;
        if (line > 255u) line = 255u;
        return (uint8_t)line;
    }
    if (p >= 0x10u && p <= 0x17u) {
        /* $10-$13: P1..P4 Hand Controllers, $14-$17: 24-Key Keypad Columns 0..3 */
        return host_io[p - 0x10u];
    }
    if (p >= 0x1Cu && p <= 0x1Fu) {
        /* $1C-$1F: P1..P4 Analog Twist Knobs (0..255) */
        return host_io[8u + (p - 0x1Cu)];
    }
    return 0xFFu;
}

static void astro_tick(void) {
    uint32_t now = mbox.total_cycles;

    if (irq_active && (int32_t)(now - irq_end_cyc) >= 0) {
        irq_active = 0u;
        mbox.ctl_flags &= ~1u;
    }

    if ((int32_t)(now - next_band_cyc) >= 0) {
        uint8_t b0 = (uint8_t)(band_phase * 10u);
        uint8_t b1 = (uint8_t)(b0 + 10u);
        astro_render_band(b0, b1);

        band_phase++;
        if (band_phase >= 5u) {
            band_phase = 0u;
            frame_start_cyc = now;
            snd_step_vibrato_60hz();
            if (int_en & 0x08u) {
                irq_active = 1u;
                mbox.ctl_flags |= 1u;
                irq_end_cyc = now + ASTRO_INT_PULSE;
            }
        }

        next_band_cyc += ASTRO_BAND_STEP;
        if ((int32_t)(next_band_cyc - now) <= 0) next_band_cyc = now + ASTRO_BAND_STEP;
    }

    schedule_next_event(now);
}

int main(void) {
    uint32_t kind = mbox.op & 3u;
    if (kind == KIND_INIT) {
        astro_init();
        return 0;
    }
    if (kind == KIND_TICK) {
        astro_tick();
        return 0;
    }
    if (kind == KIND_WRITE) {
        astro_io_write((uint16_t)mbox.addr, (uint8_t)mbox.val);
    } else {
        mbox.val = (uint32_t)astro_io_read((uint16_t)mbox.addr);
    }
    mbox.ctl_flags = irq_active ? 1u : 0u;
    schedule_next_event(mbox.total_cycles);
    return 0;
}
