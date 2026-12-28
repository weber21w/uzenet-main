/*
 * UZX81 — Sinclair ZX81 (1981) Hardware I/O & ULA Display VM
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO ZX81 firmware hardcoding!):
 *   - COPROC_CPU_Z80 @ 3.25 MHz (65,000 T-states/frame @ 50 Hz PAL, 4 bands x 16,250)
 *   - 16 KiB Sinclair RAM Pack ($4000-$7FFF, mirrored at $8000-$FFFF) in SLOT_VM_DATA
 *   - 8 KiB ZX81 ROM ($0000-$1FFF, mirrored at $2000-$3FFF) in SLOT_ROM
 *     (auto-loads optional SD ZX81.ROM, or boots Clean-Room Open ZX81 ROM + BASIC)
 *   - Z80 16-bit I/O port bus trapped by COPROC_IO_HOOK_VM (COPROC_IO_HOOK_FLAG_Z80_IO):
 *       * IN  ($FE) [A8..A15]: Authentic 8x5 Sinclair ZX81 membrane keyboard matrix + 50Hz PAL bit
 *       * OUT ($FD)/($FE):     FAST / SLOW NMI generator control
 *       * OUT ($CF)/($0F):     Zon X-81 AY-3-8910 3-ch + noise sound card -> 4 generic APU voices
 *       * OUT ($FF):           ULA beeper click/tone trigger
 *       * IN  ($DF)/($EF):     2P UzeNet Joypad / Link port (P1 / P2 active-high)
 *       * IN  ($F7):           Frame status / netplay flags (b0=50Hz VSync pulse, b1=net2p, b2=seat)
 *       * IN  ($FB)/($FC):     Fast PS/2 ASCII key queue (for Clean-Room ZX81 BASIC)
 *   - ULA Display Generator:
 *       * Reads standard ZX81 D_FILE pointer at $400C/$400D (supports BOTH collapsed
 *         variable-length lines & full expanded 24x33 D_FILE!)
 *       * Renders all 32x24 authentic ZX81 chars (5x8 px = 160x192 1:1 exact!) including
 *         normal/inverse video, all 16 2x2 block graphics, and true dithered grey stipple
 *       * 4 live CRT display palettes (Sinclair Paper White, Inverted Dark, Green P31, Amber P3)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slot assignments (must match main.c & bench_uzx81.c!) */
#define SLOT_VM_DATA    0
#define SLOT_VM_CODE    1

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
#define APU_P_LFSR_LO   7   /* COPROC_APU_P_LFSR_TAP_LO (4 is VOL) */
#define APU_P_LFSR_W    6

/* IO_HOOK_VM mailbox kinds (with COPROC_IO_HOOK_FLAG_Z80_IO) */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Authentic Sinclair ZX81 PAL timing: 3.25 MHz / 50 Hz = 65,000 T-states/frame */
#define ZX81_BAND_CYC   16250u /* 4 bands x 12 strips = 48 strips x 4 rows = 192px */

/* MUST be first global (offset 4 in SLOT_VM_DATA): 16 KiB Sinclair RAM Pack ($4000-$7FFF) */
uint8_t zx_ram[16384];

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

/* Host-written inputs (20 bytes, uploaded once per frame by AVR):
 *   [0..7]  8 ZX81 keyboard matrix half-rows (active-low bits 0..4, bits 5..7=1, default 0xFF)
 *           [0]=FEFE(SH,Z,X,C,V) [1]=FDFE(A,S,D,F,G) [2]=FBFE(Q,W,E,R,T) [3]=F7FE(1..5)
 *           [4]=EFFE(0..6)       [5]=DFFE(P,O,I,U,Y) [6]=BFFE(NL,L,K,J,H)[7]=7FFE(SP,.,M,N,B)
 *   [8]     P1 gamepad active-high: b0=R b1=L b2=U b3=D b4=A b5=B b6=Sel b7=Start
 *   [9]     P2 gamepad active-high: b0=R b1=L b2=U b3=D b4=A b5=B b6=Sel b7=Start
 *   [10]    cfg_flags: b0=force_redraw, b1=net2p_active, b2=net2p_seat, b3=has_real_rom
 *   [11]    pal_mode: 0=Paper White, 1=Inverted Dark, 2=Green Phosphor, 3=Amber CRT
 *   [12]    kbd_ascii_char (latest PS/2 ASCII key for Clean-Room BASIC; 0=none)
 *   [13]    kbd_ascii_seq  (incremented by AVR on each new ASCII keypress)
 *   [14..19] reserved */
uint8_t host_io[20];

/* Host-readable status (16 bytes, returned in CPU_STEP out_bytes):
 *   [0]     frame_seq
 *   [1]     pal_mode
 *   [2]     nmi_enabled (1=SLOW, 0=FAST)
 *   [3]     apu_active_mask (bits 0..3)
 *   [4]     dirty_strip_count
 *   [5]     vsync_count
 *   [6..11] 48-bit dirty strip mask (strips 0..47 -> 192 rows / 4 rows/strip)
 *   [12]    dfile_lo
 *   [13]    dfile_hi
 *   [14..15] reserved */
uint8_t zx_status[16];

/* 64-glyph 5x8 authentic ZX81 character set bitmap (64 * 8 = 512 B, uploaded by AVR on init!)
 * Bit 4 = leftmost pixel (x=0), Bit 0 = rightmost pixel (x=4). */
uint8_t zx_font[512];

/* 160x4 opaque strip buffer for COPROC_FB_OP_SPRITE (640 B, stays in SLOT_VM_DATA!) */
uint8_t strip_buf[640];

/* Per-strip dirty hash (48 strips x 4 rows = 192 rows) + latched 4-band accumulator */
static uint16_t strip_hash[48];
static uint8_t  acc_dirty[6];
static uint8_t  acc_cnt;
static uint8_t  cmd_buf[20];

/* Parsed D_FILE line offsets (relative to zx_ram[0] = $4000) and lengths for 24 text rows */
static uint16_t row_off[24];
static uint8_t  row_len[24];

/* ULA / NMI / Audio state */
static uint8_t  nmi_on;
static uint8_t  band_idx;
static uint8_t  vsync_latch;
static uint8_t  last_ascii_seq;
static uint8_t  pending_ascii;
static uint8_t  last_pal_mode;
static uint8_t  frame_seq;

/* Zon X-81 AY-3-8910 PSG state (ports $CF = addr, $0F/$DF = data) + beeper click */
static uint8_t  ay_sel;
static uint8_t  ay_reg[16];
static uint8_t  ay_env_vol;
static uint8_t  ay_env_hold;
static uint8_t  apu_init_mask;
static uint8_t  beep_ticks;
static uint8_t  beep_vol;

static void wr32(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)(v & 0xFFu);
    p[1] = (uint8_t)((v >> 8) & 0xFFu);
    p[2] = (uint8_t)((v >> 16) & 0xFFu);
    p[3] = (uint8_t)((v >> 24) & 0xFFu);
}

/* =========================================================================
 * Generic APU Drivers (Zon X-81 AY-3-8910 3x PULSE + 1x LFSR @ 1.625 MHz)
 * ========================================================================= */
static uint8_t ay_vol_lut(uint8_t v4) {
    v4 &= 0x0Fu;
    if (v4 == 0u) return 0u;
    if (v4 == 1u) return 5u;
    if (v4 == 2u) return 8u;
    if (v4 == 3u) return 12u;
    if (v4 == 4u) return 17u;
    if (v4 == 5u) return 24u;
    if (v4 == 6u) return 34u;
    if (v4 == 7u) return 46u;
    if (v4 == 8u) return 60u;
    if (v4 == 9u) return 76u;
    if (v4 == 10u) return 94u;
    if (v4 == 11u) return 114u;
    if (v4 == 12u) return 134u;
    if (v4 == 13u) return 154u;
    if (v4 == 14u) return 174u;
    return 192u;
}

static void apu_set_voice(uint8_t ch, uint8_t src, uint32_t hz, uint8_t amp) {
    if (amp == 0u) {
        if (apu_init_mask & (uint8_t)(1u << ch)) {
            cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch;
            cmd_buf[2] = 0u; cmd_buf[3] = 0u;
            __apu_write(cmd_buf, 4);
        }
        return;
    }
    if (hz < 30u) hz = 30u;
    if (hz > 7600u) hz = 7600u;
    uint32_t pinc = hz * 272974u; /* (hz * 2^32) / 15734 */

    if ((apu_init_mask & (uint8_t)(1u << ch)) == 0u) {
        apu_init_mask |= (uint8_t)(1u << ch);
        cmd_buf[0] = APU_W_TRIGGER; cmd_buf[1] = ch;
        cmd_buf[2] = src; cmd_buf[3] = 128u;
        cmd_buf[4] = 0u; cmd_buf[5] = 0u; cmd_buf[6] = 0u; cmd_buf[7] = 0u;
        wr32(&cmd_buf[8], pinc);
        cmd_buf[12] = APU_GATE_ON; cmd_buf[13] = 15u; cmd_buf[14] = 0u; cmd_buf[15] = 0u;
        __apu_write(cmd_buf, 16);
        if (ch == 3u && src == APU_SRC_LFSR) {
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u;
            cmd_buf[2] = APU_P_LFSR_W; cmd_buf[3] = 15u;
            __apu_write(cmd_buf, 4);
            cmd_buf[0] = APU_W_PARAM; cmd_buf[1] = 3u;
            cmd_buf[2] = APU_P_LFSR_LO; cmd_buf[3] = 0x03u; /* 15-bit bit0^bit1, maximal length */
            __apu_write(cmd_buf, 4);
        }
    } else {
        cmd_buf[0] = APU_W_PITCH; cmd_buf[1] = ch;
        cmd_buf[2] = 0u; cmd_buf[3] = 0u;
        wr32(&cmd_buf[4], pinc);
        __apu_write(cmd_buf, 8);
    }

    cmd_buf[0] = APU_W_VOL_PAN; cmd_buf[1] = ch;
    cmd_buf[2] = amp; cmd_buf[3] = 0u;
    __apu_write(cmd_buf, 4);
}

static void ay_sync_apu(void) {
    uint8_t mixer = ay_reg[7];
    uint8_t active = 0u;

    if (ay_env_vol > 0u && !ay_env_hold) ay_env_vol--;

    /* 3 AY tone channels (Zon X-81 clocked at 3.25 MHz / 2 = 1.625 MHz -> hz = 101562 / tp) */
    uint8_t ch;
    for (ch = 0u; ch < 3u; ch++) {
        uint16_t tp = (uint16_t)ay_reg[ch * 2u] | (((uint16_t)(ay_reg[ch * 2u + 1u] & 0x0Fu)) << 8);
        uint8_t tone_on = ((mixer & (uint8_t)(1u << ch)) == 0u) ? 1u : 0u;
        uint8_t vr = ay_reg[8u + ch];
        uint8_t vol4 = (vr & 0x10u) ? ay_env_vol : (vr & 0x0Fu);
        uint8_t amp = (tone_on && tp >= 2u && vol4 > 0u) ? ay_vol_lut(vol4) : 0u;
        uint32_t hz = (tp >= 2u) ? (101562u / (uint32_t)tp) : 0u;

        /* Optional ULA beeper click mixed onto ch 2 when AY ch 2 is idle */
        if (ch == 2u && amp == 0u && beep_ticks > 0u) {
            amp = beep_vol;
            hz = 880u;
        }
        apu_set_voice(ch, APU_SRC_PULSE, hz, amp);
        if (amp > 0u) active |= (uint8_t)(1u << ch);
    }

    /* Channel 3: AY Noise (LFSR) */
    uint8_t n_amp = 0u;
    for (ch = 0u; ch < 3u; ch++) {
        if ((mixer & (uint8_t)(8u << ch)) == 0u) {
            uint8_t vr = ay_reg[8u + ch];
            uint8_t vol4 = (vr & 0x10u) ? ay_env_vol : (vr & 0x0Fu);
            uint8_t a = ay_vol_lut(vol4);
            if (a > n_amp) n_amp = a;
        }
    }
    if (n_amp > 0u) {
        uint8_t np = (uint8_t)(ay_reg[6] & 0x1Fu);
        if (np == 0u) np = 1u;
        uint32_t hz = 101562u / ((uint32_t)np * 2u);
        apu_set_voice(3u, APU_SRC_LFSR, hz, n_amp);
        active |= 0x08u;
    } else {
        apu_set_voice(3u, APU_SRC_LFSR, 1000u, 0u);
    }

    if (beep_ticks > 0u) beep_ticks--;
    zx_status[3] = active;
}

/* =========================================================================
 * D_FILE Parser (Supports BOTH Collapsed Variable-Length & Expanded 24x33!)
 * ========================================================================= */
static void parse_dfile_rows(void) {
    uint16_t df = (uint16_t)zx_ram[0x000C] | ((uint16_t)zx_ram[0x000D] << 8);
    zx_status[12] = (uint8_t)(df & 0xFFu);
    zx_status[13] = (uint8_t)(df >> 8);

    uint8_t r;
    if (df < 0x4000u || df >= 0x7FF0u) {
        for (r = 0u; r < 24u; r++) {
            row_off[r] = 0xFFFFu;
            row_len[r] = 0u;
        }
        return;
    }

    uint16_t pos = (uint16_t)(df - 0x4000u);
    /* Standard ZX81 D_FILE begins with a leading 0x76 HALT byte */
    if (pos < 16384u && zx_ram[pos] == 0x76u) pos++;

    for (r = 0u; r < 24u; r++) {
        if (pos >= 16384u) {
            row_off[r] = 0xFFFFu;
            row_len[r] = 0u;
            continue;
        }
        row_off[r] = pos;
        uint8_t len = 0u;
        while (pos < 16384u && len < 32u) {
            if (zx_ram[pos] == 0x76u) break;
            pos++;
            len++;
        }
        row_len[r] = len;
        if (pos < 16384u && zx_ram[pos] == 0x76u) pos++;
    }
}

/* =========================================================================
 * Crisp 5x8 Authentic ZX81 Character & 2x2 Block/Grey-Stipple Renderer
 * 32 columns x 5 px = 160 px exact!  24 rows x 8 px = 192 px exact!
 * ========================================================================= */
static void render_strip(uint8_t strip_idx, uint8_t paper, uint8_t ink,
                         uint8_t lt_grey, uint8_t dk_grey, uint8_t pal_mode,
                         uint8_t force_all) {
    uint8_t trow = (uint8_t)(strip_idx >> 1);
    uint8_t half = (uint8_t)(strip_idx & 1u);
    uint8_t gy0  = (uint8_t)(half << 2);
    uint16_t roff = row_off[trow];
    uint8_t  rlen = row_len[trow];

    /* Fast pre-decode hash of the 32 character bytes + palette mode */
    uint16_t h = (uint16_t)(0x5A31u ^ ((uint16_t)pal_mode << 8) ^ (uint16_t)half);
    uint8_t c;
    for (c = 0u; c < 32u; c++) {
        uint8_t ch = (c < rlen && roff != 0xFFFFu) ? zx_ram[roff + c] : 0u;
        h = (uint16_t)(((h << 5) - h) ^ (uint16_t)ch);
    }
    if (!force_all && h == strip_hash[strip_idx]) return;

    /* Render 4 scanlines x 32 chars x 5 px = 160x4 = 640 bytes into strip_buf[] */
    for (c = 0u; c < 32u; c++) {
        uint8_t raw = (c < rlen && roff != 0xFFFFu) ? zx_ram[roff + c] : 0u;
        uint8_t inv = (raw & 0x80u) ? 1u : 0u;
        uint8_t ch  = (uint8_t)(raw & 0x3Fu);
        uint8_t bg  = inv ? ink : paper;
        uint8_t fg  = inv ? paper : ink;
        uint8_t x0  = (uint8_t)(c * 5u);

        if (ch <= 0x0Au) {
            uint8_t dy;
            if (ch == 0x00u) {
                for (dy = 0u; dy < 4u; dy++) {
                    uint16_t p = (uint16_t)dy * 160u + x0;
                    strip_buf[p]      = bg;
                    strip_buf[p + 1u] = bg;
                    strip_buf[p + 2u] = bg;
                    strip_buf[p + 3u] = bg;
                    strip_buf[p + 4u] = bg;
                }
            } else if (ch <= 0x07u) {
                uint8_t left_on  = (half == 0u) ? ((ch & 0x01u) ? 1u : 0u) : ((ch & 0x04u) ? 1u : 0u);
                uint8_t right_on = (half == 0u) ? ((ch & 0x02u) ? 1u : 0u) : 0u;
                uint8_t cl = left_on  ? fg : bg;
                uint8_t cr = right_on ? fg : bg;
                for (dy = 0u; dy < 4u; dy++) {
                    uint16_t p = (uint16_t)dy * 160u + x0;
                    strip_buf[p]      = cl;
                    strip_buf[p + 1u] = cl;
                    strip_buf[p + 2u] = cr;
                    strip_buf[p + 3u] = cr;
                    strip_buf[p + 4u] = cr;
                }
            } else {
                uint8_t is_grey = (ch == 0x08u) ||
                                  (ch == 0x09u && half == 1u) ||
                                  (ch == 0x0Au && half == 0u);
                uint8_t gc = inv ? dk_grey : lt_grey;
                uint8_t col = is_grey ? gc : bg;
                for (dy = 0u; dy < 4u; dy++) {
                    uint16_t p = (uint16_t)dy * 160u + x0;
                    strip_buf[p]      = col;
                    strip_buf[p + 1u] = col;
                    strip_buf[p + 2u] = col;
                    strip_buf[p + 3u] = col;
                    strip_buf[p + 4u] = col;
                }
            }
        } else {
            uint16_t fbase = (uint16_t)ch * 8u + gy0;
            uint8_t dy;
            for (dy = 0u; dy < 4u; dy++) {
                uint8_t bits = zx_font[fbase + dy];
                uint16_t p = (uint16_t)dy * 160u + x0;
                strip_buf[p]      = (bits & 0x10u) ? fg : bg;
                strip_buf[p + 1u] = (bits & 0x08u) ? fg : bg;
                strip_buf[p + 2u] = (bits & 0x04u) ? fg : bg;
                strip_buf[p + 3u] = (bits & 0x02u) ? fg : bg;
                strip_buf[p + 4u] = (bits & 0x01u) ? fg : bg;
            }
        }
    }

    /* Blit 160x4 opaque strip to 4bpp FB via COPROC_FB_OP_SPRITE */
    uint8_t y0 = (uint8_t)(strip_idx << 2);
    uint16_t strip_off = (uint16_t)((uint32_t)(&strip_buf[0]));
    cmd_buf[0]  = FB_OP_SPRITE;
    cmd_buf[1]  = SLOT_VM_DATA;
    cmd_buf[2]  = 0u;
    cmd_buf[3]  = 0u;
    cmd_buf[4]  = 0u;   cmd_buf[5]  = 0u;
    cmd_buf[6]  = y0;   cmd_buf[7]  = 0u;
    cmd_buf[8]  = 160u; cmd_buf[9]  = 0u;
    cmd_buf[10] = 4u;   cmd_buf[11] = 0u;
    cmd_buf[12] = (uint8_t)(strip_off & 0xFFu);
    cmd_buf[13] = (uint8_t)((strip_off >> 8) & 0xFFu);
    cmd_buf[14] = 160u; cmd_buf[15] = 0u;
    __fb_draw(cmd_buf, 16);
    strip_hash[strip_idx] = h; /* only once the strip draw was issued */

    acc_dirty[strip_idx >> 3] |= (uint8_t)(1u << (strip_idx & 7u));
    acc_cnt++;
}

static void render_band(uint8_t band) {
    uint8_t pal_mode = (uint8_t)(host_io[11] & 3u);
    uint8_t force = 0u;

    if (band == 0u) {
        if ((host_io[10] & 0x01u) || (pal_mode != last_pal_mode)) {
            host_io[10] &= 0xFEu;
            uint8_t k;
            for (k = 0u; k < 48u; k++) strip_hash[k] ^= 0xFFFFu;
            force = 1u;
        }
        parse_dfile_rows();
        uint8_t i;
        for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;
        acc_cnt = 0u;
    }

    uint8_t paper, ink, lt_grey, dk_grey;
    if (pal_mode == 0u) {
        paper = 0u; ink = 1u; lt_grey = 2u; dk_grey = 3u;
    } else if (pal_mode == 1u) {
        paper = 1u; ink = 0u; lt_grey = 3u; dk_grey = 2u;
    } else if (pal_mode == 2u) {
        paper = 4u; ink = 5u; lt_grey = 6u; dk_grey = 7u;
    } else {
        paper = 8u; ink = 9u; lt_grey = 10u; dk_grey = 11u;
    }

    uint8_t s0 = (uint8_t)(band * 12u);
    uint8_t i;
    for (i = 0u; i < 12u; i++) {
        render_strip((uint8_t)(s0 + i), paper, ink, lt_grey, dk_grey, pal_mode, force);
    }

    if (band == 3u) {
        last_pal_mode = pal_mode;
        frame_seq++;
        zx_status[0] = frame_seq;
        zx_status[1] = pal_mode;
        zx_status[2] = nmi_on;
        zx_status[4] = acc_cnt;
        zx_status[5]++;
        for (i = 0u; i < 6u; i++) zx_status[6u + i] = acc_dirty[i];

        /* Authentic ZX81 FRAMES counter at $4034/$4035 (decrements at 50 Hz!) */
        uint16_t fr = (uint16_t)zx_ram[0x0034] | ((uint16_t)zx_ram[0x0035] << 8);
        fr--;
        zx_ram[0x0034] = (uint8_t)(fr & 0xFFu);
        zx_ram[0x0035] = (uint8_t)(fr >> 8);
        vsync_latch = 1u;

        /* Latch any new PS/2 ASCII keypress for Clean-Room BASIC */
        if (host_io[13] != last_ascii_seq) {
            last_ascii_seq = host_io[13];
            pending_ascii = host_io[12];
        }

        ay_sync_apu();
    }
}

/* =========================================================================
 * Z80 16-bit I/O Port Handlers (ZX81 ULA Keyboard, NMI, Zon X-81 AY, 2P Pad)
 * ========================================================================= */
static uint8_t port_read(uint16_t addr) {
    uint8_t lo = (uint8_t)(addr & 0xFFu);
    uint8_t hi = (uint8_t)(addr >> 8);

    /* Authentic Sinclair ZX81 ULA Keyboard Matrix: any even port (A0 == 0, e.g. $FE) */
    if ((lo & 0x01u) == 0u) {
        uint8_t res = 0x5Fu; /* bit6=1 (50Hz PAL), bit5=0, bits0..4=1 (released) */
        uint8_t r;
        for (r = 0u; r < 8u; r++) {
            if ((hi & (uint8_t)(1u << r)) == 0u) {
                res &= (uint8_t)(host_io[r] | 0xE0u);
            }
        }
        return res;
    }

    if (lo == 0xDFu) return host_io[8];  /* P1 active-high gamepad */
    if (lo == 0xEFu) return host_io[9];  /* P2 active-high gamepad */
    if (lo == 0xF7u) {
        uint8_t st = (uint8_t)((vsync_latch ? 1u : 0u) | (host_io[10] & 0x06u));
        vsync_latch = 0u;
        return st;
    }
    if (lo == 0xFBu) return pending_ascii;
    if (lo == 0xFCu) {
        uint8_t c = pending_ascii;
        pending_ascii = 0u;
        return c;
    }
    if (lo == 0x0Fu) return ay_reg[ay_sel & 0x0Fu];
    return 0xFFu;
}

static void port_write(uint16_t addr, uint8_t val) {
    uint8_t lo = (uint8_t)(addr & 0xFFu);

    if (lo == 0xFDu) { nmi_on = 0u; return; }
    if (lo == 0xFEu) { nmi_on = 1u; return; }
    if (lo == 0xCFu) { ay_sel = (uint8_t)(val & 0x0Fu); return; }
    if (lo == 0x0Fu || lo == 0xDFu) {
        uint8_t r = (uint8_t)(ay_sel & 0x0Fu);
        ay_reg[r] = val;
        if (r == 13u) { ay_env_vol = 15u; ay_env_hold = 0u; }
        return;
    }
    if (lo == 0xFFu) {
        if (val > 0u) {
            beep_ticks = (uint8_t)((val & 0x0Fu) + 1u);
            beep_vol = 150u;
        }
        return;
    }
}

static void zx81_init(uint32_t now) {
    nmi_on = 1u;
    band_idx = 0u;
    vsync_latch = 0u;
    last_ascii_seq = host_io[13];
    pending_ascii = 0u;
    last_pal_mode = 0xFFu;
    frame_seq = 0u;
    ay_sel = 0u;
    ay_env_vol = 0u;
    ay_env_hold = 1u;
    apu_init_mask = 0u;
    beep_ticks = 0u;
    beep_vol = 0u;
    uint8_t i;
    for (i = 0u; i < 16u; i++) { ay_reg[i] = 0u; zx_status[i] = 0u; }
    ay_reg[7] = 0x3Fu; /* All AY channels muted at reset */
    for (i = 0u; i < 48u; i++) strip_hash[i] = 0xFFFFu;
    for (i = 0u; i < 6u; i++) acc_dirty[i] = 0u;
    acc_cnt = 0u;
    mbox.ctl_flags = 0u;
    mbox.next_event_cyc = now + ZX81_BAND_CYC;
}

int main(void) {
    uint32_t op = mbox.op;
    uint32_t now = mbox.total_cycles;

    if (op == KIND_INIT) {
        zx81_init(now);
        return 0;
    }
    if (op == KIND_READ) {
        mbox.val = (uint32_t)port_read((uint16_t)(mbox.addr & 0xFFFFu));
    } else if (op == KIND_WRITE) {
        port_write((uint16_t)(mbox.addr & 0xFFFFu), (uint8_t)(mbox.val & 0xFFu));
    } else if (op == KIND_TICK) {
        /* NMI + next event are set before the render so a fuel-exhausted render can't drop
         * them; next band from the previous due time (resync if a whole band late). */
        uint8_t band = band_idx;
        band_idx = (uint8_t)((band_idx + 1u) & 3u);
        mbox.ctl_flags = 0u;
        if (band_idx == 0u && nmi_on && (host_io[10] & 0x08u)) {
            mbox.ctl_flags = 2u; /* 50 Hz VSync NMI when real ZX81.ROM is loaded */
        }
        mbox.next_event_cyc += ZX81_BAND_CYC;
        if ((int32_t)(mbox.next_event_cyc - now) <= 0) mbox.next_event_cyc = now + ZX81_BAND_CYC;
        render_band(band);
    }
    return 0;
}
