/*
 * UApple2 — Apple II / II+ (1977-1979) Soft Switches, Video, Keyboard, Paddles & Speaker VM (vmcc)
 *
 * 100% client-side on generic UzeNet Coprocessor primitives (ZERO Apple II firmware hardcoding!):
 *   - COPROC_CPU_6502 @ 1.022727 MHz (17,050 cyc/frame) + COPROC_CMD_CPU_MEM_MAP
 *   - COPROC_CMD_CPU_IO_HOOK (io_lo=0xC000, io_hi=0xCFFF)
 *   - 40x24 Text (160x192 exact, Inverse/Flashing/Normal, Green/White/Amber CRT)
 *   - 40x48 Lo-Res (16 authentic Apple II NTSC colors) + Mixed 40x40 + 4 Text lines
 *   - 280x192 -> 140x192 Hi-Res 6-Color NTSC Artifact (or Mono) + Mixed 140x160 + 4 Text lines
 *   - Cycle-accurate 1-bit Speaker ($C030) via COPROC_APU_W_PIN_EDGE @ 1,022,727 Hz
 *   - Keyboard ($C000/$C010), Game I/O Paddles ($C061-$C067, $C070 558 timer), VBL ($C019)
 */
#include "vmcc.h"

typedef unsigned char  uint8_t;
typedef signed char    int8_t;
typedef unsigned short uint16_t;
typedef short          int16_t;
typedef unsigned int   uint32_t;
typedef int            int32_t;

/* Arena slot assignments (must match main.c) */
#define SLOT_VM_DATA   0
#define SLOT_VM_CODE   1
#define SLOT_FONT      2
#define SLOT_LUT_1B    3

/* Generic GPU opcodes */
#define FB_OP_CLEAR     0x01
#define FB_OP_RECT      0x02
#define FB_OP_GLYPH_RUN 0x0F
#define GLYPH_OPAQUE    0x01

/* Generic APU write opcodes */
#define APU_W_PIN_EDGE  0x0D

/* IO_HOOK_VM mailbox op kinds */
#define KIND_READ       0
#define KIND_WRITE      1
#define KIND_TICK       2
#define KIND_INIT       3

/* Apple II NTSC: 1.022727 MHz / 60 Hz = 17,050 cycles/frame */
#define A2_FRAME_CYC    17050u

/* Authentic 16-color Apple II NTSC palette indices (matches videoMode2600.c) */
#define C_BLACK    0
#define C_MAGENTA  1
#define C_DBLUE    2
#define C_VIOLET   3
#define C_DGREEN   4
#define C_DGRAY    5
#define C_MBLUE    6
#define C_LBLUE    7
#define C_BROWN    8
#define C_ORANGE   9
#define C_LGRAY   10
#define C_PINK    11
#define C_GREEN   12
#define C_YELLOW  13
#define C_AQUA    14
#define C_WHITE   15

/* MUST be first global (offset 4 in SLOT_VM_DATA): 16 KiB base Apple II RAM ($0000-$3FFF)
 * Holds Zero Page, Stack, Text/Lo-Res Page 1 ($0400) & Page 2 ($0800), and Hi-Res Page 1 ($2000-$3FFF)! */
uint8_t apple_ram[16384];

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

/* Host-written inputs (16 bytes, uploaded by AVR once per frame):
 *   [0] key_ascii (0x00..0x7F)
 *   [1] key_seq   (incremented on each new keypress)
 *   [2] pdl0      (0..255, P1 X)
 *   [3] pdl1      (0..255, P1 Y)
 *   [4] pdl2      (0..255, P2 X)
 *   [5] pdl3      (0..255, P2 Y)
 *   [6] buttons   (bit0=PB0, bit1=PB1, bit2=PB2)
 *   [7] cfg       (bit0=force_redraw, bits2..1=crt_tint 0:Green 1:White 2:Amber, bit3=hires_mono)
 *   [8..15] reserved */
uint8_t host_io[16];

/* VM-written status (8 bytes) */
uint8_t vm_status[8];

/* Per-row 16-bit dirty hash (24 text/lores rows or 192 hires rows) */
uint16_t row_hash[192];

/* Scratch command buffer for __fb_draw() and __apu_write() */
uint8_t cmd_buf[80];

/* Hi-Res 1bpp bitplane scratch (18 bytes = 144 px per color plane) */
uint8_t h_w[18];
uint8_t h_v[18];
uint8_t h_g[18];
uint8_t h_b[18];
uint8_t h_o[18];

/* Apple II Soft Switches & I/O State */
uint8_t  sw_text;       /* 1=Text ($C051), 0=Graphics ($C050) */
uint8_t  sw_mixed;      /* 1=Mixed bottom 4 text lines ($C053), 0=Full ($C052) */
uint8_t  sw_page2;      /* 1=Page 2 ($C055), 0=Page 1 ($C054) */
uint8_t  sw_hires;      /* 1=Hi-Res ($C057), 0=Lo-Res ($C056) */

uint8_t  kbd_latch;     /* Bit 7=key ready, bits 6..0=ASCII */
uint8_t  last_key_seq;
uint8_t  spk_state;
uint8_t  spk_quiet_frames;
uint8_t  prev_mode_key;
uint8_t  prev_cfg_bits;
uint8_t  force_redraw;
uint8_t  frame_seq;
uint8_t  flash_phase;
uint8_t  poll_cnt;
uint32_t pdl_start_cyc;
uint32_t last_tick_cyc;
uint32_t next_tick_cyc;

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

static void emit_pin_edge(int level, uint32_t cyc) {
    cmd_buf[0] = APU_W_PIN_EDGE;
    cmd_buf[1] = (uint8_t)(level & 0xFF);
    cmd_buf[2] = 0;
    cmd_buf[3] = 0;
    wr32(&cmd_buf[4], cyc);
    __apu_write(cmd_buf, 8);
}

static void draw_rect(int x, int y, int w, int h, int col) {
    cmd_buf[0] = FB_OP_RECT;
    cmd_buf[1] = (uint8_t)col;
    wr16(&cmd_buf[2], (uint16_t)x);
    wr16(&cmd_buf[4], (uint16_t)y);
    wr16(&cmd_buf[6], (uint16_t)w);
    wr16(&cmd_buf[8], (uint16_t)h);
    __fb_draw(cmd_buf, 10);
}

static int text_row_off(int r, int page2) {
    int base = page2 ? 0x0800 : 0x0400;
    return base + ((r & 7) << 7) + ((r >> 3) * 40);
}

static int hires_row_off(int y) {
    return 0x2000 + ((y & 7) << 10) + (((y >> 3) & 7) << 7) + ((y >> 6) * 40);
}

static uint16_t hash_40(int off) {
    uint32_t h = 0x5A3C91E7u;
    uint32_t *wp = (uint32_t *)&apple_ram[off & 0x3FFCu];
    h = (h * 33u) ^ wp[0];
    h = (h * 33u) ^ wp[1];
    h = (h * 33u) ^ wp[2];
    h = (h * 33u) ^ wp[3];
    h = (h * 33u) ^ wp[4];
    h = (h * 33u) ^ wp[5];
    h = (h * 33u) ^ wp[6];
    h = (h * 33u) ^ wp[7];
    h = (h * 33u) ^ wp[8];
    h = (h * 33u) ^ wp[9];
    h ^= (h >> 16);
    return (uint16_t)(h & 0xFFFFu);
}

static uint8_t crt_text_color(uint8_t cfg) {
    uint8_t tint = (uint8_t)((cfg >> 1) & 3u);
    if (tint == 1u) return C_WHITE;
    if (tint == 2u) return C_ORANGE;
    return C_GREEN;
}

/* Render one 40-column Apple II Text row (4x8 glyphs = 160x8 exact!) */
static void render_text_row(int r, int page2, uint8_t fg_col) {
    int base = text_row_off(r, page2);
    int y = r * 8;
    int c = 0;
    while (c < 40) {
        uint8_t b = apple_ram[base + c];
        uint8_t inv = 0;
        if (b < 0x40u) inv = 1;
        else if (b < 0x80u) inv = flash_phase;

        int start = c;
        int cnt = 0;
        while (c < 40) {
            uint8_t ch = apple_ram[base + c];
            uint8_t cinv = 0;
            if (ch < 0x40u) cinv = 1;
            else if (ch < 0x80u) cinv = flash_phase;
            if (cinv != inv) break;
            /* Map Apple II screen code -> 64-glyph SLOT_FONT (0x00='@' .. 0x3F='?') */
            uint8_t gl = (ch >= 0xE0u) ? (uint8_t)(ch & 0x1Fu) : (uint8_t)(ch & 0x3Fu);
            cmd_buf[15 + cnt] = gl;
            cnt++;
            c++;
        }
        cmd_buf[0] = FB_OP_GLYPH_RUN;
        cmd_buf[1] = SLOT_FONT;
        cmd_buf[2] = inv ? C_BLACK : fg_col;
        cmd_buf[3] = inv ? fg_col  : C_BLACK;
        cmd_buf[4] = 4;  /* glyph_w = 4 px */
        cmd_buf[5] = 8;  /* glyph_h = 8 px */
        cmd_buf[6] = 4;  /* stride_x = 4 px */
        cmd_buf[7] = 0;  /* first_char = 0 */
        cmd_buf[8] = 8;  /* glyph_bytes = 8 */
        cmd_buf[9] = GLYPH_OPAQUE;
        wr16(&cmd_buf[10], (uint16_t)(start * 4));
        wr16(&cmd_buf[12], (uint16_t)y);
        cmd_buf[14] = (uint8_t)cnt;
        __fb_draw(cmd_buf, (unsigned)(15 + cnt));
    }
}

/* Render one Apple II Lo-Res row (40 cols x 2 vertically stacked 4x4 blocks = 160x8 exact!) */
static void render_lores_row(int r, int page2) {
    int base = text_row_off(r, page2);
    int y_top = r * 8;
    int y_bot = y_top + 4;
    int c;

    /* Top 4px half (low nibble) */
    c = 0;
    while (c < 40) {
        uint8_t col = (uint8_t)(apple_ram[base + c] & 0x0Fu);
        int start = c;
        c++;
        while (c < 40 && (uint8_t)(apple_ram[base + c] & 0x0Fu) == col) c++;
        draw_rect(start * 4, y_top, (c - start) * 4, 4, col);
    }

    /* Bottom 4px half (high nibble) */
    c = 0;
    while (c < 40) {
        uint8_t col = (uint8_t)((apple_ram[base + c] >> 4) & 0x0Fu);
        int start = c;
        c++;
        while (c < 40 && (uint8_t)((apple_ram[base + c] >> 4) & 0x0Fu) == col) c++;
        draw_rect(start * 4, y_bot, (c - start) * 4, 4, col);
    }
}

static void emit_hires_plane(int y, const uint8_t *plane, uint8_t fg, uint8_t bg, uint8_t opaque) {
    int i;
    cmd_buf[0] = FB_OP_GLYPH_RUN;
    cmd_buf[1] = SLOT_LUT_1B;
    cmd_buf[2] = fg;
    cmd_buf[3] = bg;
    cmd_buf[4] = 8;
    cmd_buf[5] = 1;
    cmd_buf[6] = 8;
    cmd_buf[7] = 0;
    cmd_buf[8] = 1;
    cmd_buf[9] = opaque ? GLYPH_OPAQUE : 0;
    wr16(&cmd_buf[10], 10); /* Centered 140px viewport inside 160px */
    wr16(&cmd_buf[12], (uint16_t)y);
    cmd_buf[14] = 18;
    for (i = 0; i < 18; i++) cmd_buf[15 + i] = plane[i];
    __fb_draw(cmd_buf, 33);
}

/* Render one Apple II Hi-Res scanline (40 bytes = 280 half-dots -> 140 NTSC 6-color px at x=10) */
static void render_hires_row(int y, int mono, uint8_t mono_col) {
    int base = hires_row_off(y);
    int i, k;
    uint8_t used = 0;

    for (i = 0; i < 18; i++) {
        h_w[i] = 0; h_v[i] = 0; h_g[i] = 0; h_b[i] = 0; h_o[i] = 0;
    }

    int px = 0;
    for (k = 0; k < 20; k++) {
        uint8_t b0 = apple_ram[base + (k << 1)];
        uint8_t b1 = apple_ram[base + (k << 1) + 1];
        if ((b0 & 0x7Fu) == 0u && (b1 & 0x7Fu) == 0u) {
            px += 7;
            continue;
        }
        uint8_t hi0 = (uint8_t)(b0 >> 7);
        uint8_t hi1 = (uint8_t)(b1 >> 7);
        int p;
        for (p = 0; p < 7; p++) {
            uint8_t ev, od, hi;
            if (p == 0)      { ev = b0 & 1u;        od = (b0 >> 1) & 1u; hi = hi0; }
            else if (p == 1) { ev = (b0 >> 2) & 1u; od = (b0 >> 3) & 1u; hi = hi0; }
            else if (p == 2) { ev = (b0 >> 4) & 1u; od = (b0 >> 5) & 1u; hi = hi0; }
            else if (p == 3) { ev = (b0 >> 6) & 1u; od = b1 & 1u;        hi = ev ? hi0 : hi1; }
            else if (p == 4) { ev = (b1 >> 1) & 1u; od = (b1 >> 2) & 1u; hi = hi1; }
            else if (p == 5) { ev = (b1 >> 3) & 1u; od = (b1 >> 4) & 1u; hi = hi1; }
            else             { ev = (b1 >> 5) & 1u; od = (b1 >> 6) & 1u; hi = hi1; }

            if (ev || od) {
                int bi = px >> 3;
                uint8_t bit = (uint8_t)(0x80u >> (px & 7));
                if (mono || (ev && od)) {
                    h_w[bi] |= bit;
                } else if (ev) {
                    if (hi) { h_b[bi] |= bit; used |= 4u; }
                    else    { h_v[bi] |= bit; used |= 1u; }
                } else {
                    if (hi) { h_o[bi] |= bit; used |= 8u; }
                    else    { h_g[bi] |= bit; used |= 2u; }
                }
            }
            px++;
        }
    }

    emit_hires_plane(y, h_w, mono ? mono_col : C_WHITE, C_BLACK, 1);
    if (!mono) {
        if (used & 1u) emit_hires_plane(y, h_v, C_VIOLET, C_BLACK, 0);
        if (used & 2u) emit_hires_plane(y, h_g, C_GREEN,  C_BLACK, 0);
        if (used & 4u) emit_hires_plane(y, h_b, C_MBLUE,  C_BLACK, 0);
        if (used & 8u) emit_hires_plane(y, h_o, C_ORANGE, C_BLACK, 0);
    }
}

static void render_apple2_frame(void) {
    uint8_t cfg = (uint8_t)(host_io[7] & 0x0Eu);
    uint8_t fg_col = crt_text_color(cfg);
    uint8_t mode_key = (uint8_t)((sw_text ? 1u : 0u) |
                                 (sw_mixed ? 2u : 0u) |
                                 (sw_page2 ? 4u : 0u) |
                                 (sw_hires ? 8u : 0u));
    int i;
    uint8_t new_flash = (uint8_t)((frame_seq >> 4) & 1u);
    uint8_t flash_toggled = (new_flash != flash_phase) ? 1u : 0u;
    flash_phase = new_flash;

    if ((host_io[7] & 1u) != 0u || mode_key != prev_mode_key || cfg != prev_cfg_bits) {
        force_redraw = 1;
        prev_mode_key = mode_key;
        prev_cfg_bits = cfg;
        host_io[7] = (uint8_t)(host_io[7] & 0xFEu);
    }

    if (force_redraw) {
        for (i = 0; i < 192; i++) row_hash[i] = (uint16_t)(row_hash[i] ^ 0xFFFFu);
        force_redraw = 0;
        if (!sw_text && sw_hires) {
            /* Crisp black pillarboxes around 140px Hi-Res viewport */
            int bh = sw_mixed ? 160 : 192;
            draw_rect(0,   0, 10, bh, C_BLACK);
            draw_rect(150, 0, 10, bh, C_BLACK);
        }
    }

    if (sw_text) {
        /* 40x24 Text Mode */
        for (i = 0; i < 24; i++) {
            uint16_t h = hash_40(text_row_off(i, sw_page2));
            if (flash_toggled) h ^= 0x5555u;
            if (h != row_hash[i]) {
                render_text_row(i, sw_page2, fg_col);
                row_hash[i] = h; /* after drawing: a fuel abort mid-row redraws it */
            }
        }
    } else if (!sw_hires) {
        /* 40x48 Lo-Res (or 40x40 Mixed + 4 bottom text rows) */
        int gr_rows = sw_mixed ? 20 : 24;
        for (i = 0; i < gr_rows; i++) {
            uint16_t h = hash_40(text_row_off(i, sw_page2));
            if (h != row_hash[i]) {
                render_lores_row(i, sw_page2);
                row_hash[i] = h; /* after drawing: a fuel abort mid-row redraws it */
            }
        }
        if (sw_mixed) {
            for (i = 20; i < 24; i++) {
                uint16_t h = hash_40(text_row_off(i, sw_page2));
                if (flash_toggled) h ^= 0x5555u;
                if (h != row_hash[i]) {
                    render_text_row(i, sw_page2, fg_col);
                    row_hash[i] = h; /* after drawing: a fuel abort mid-row redraws it */
                }
            }
        }
    } else {
        /* 280x192 -> 140x192 Hi-Res (or 140x160 Mixed + 4 bottom text rows) */
        int gr_lines = sw_mixed ? 160 : 192;
        int mono = (cfg & 8u) ? 1 : 0;
        for (i = 0; i < gr_lines; i++) {
            uint16_t h = hash_40(hires_row_off(i));
            if (h != row_hash[i]) {
                render_hires_row(i, mono, fg_col);
                row_hash[i] = h; /* after drawing: a fuel abort mid-row redraws it */
            }
        }
        if (sw_mixed) {
            for (i = 20; i < 24; i++) {
                int slot = 160 + (i - 20);
                uint16_t h = hash_40(text_row_off(i, sw_page2));
                if (flash_toggled) h ^= 0x5555u;
                if (h != row_hash[slot]) {
                    render_text_row(i, sw_page2, fg_col);
                    row_hash[slot] = h; /* after drawing: a fuel abort mid-row redraws it */
                }
            }
        }
    }

    frame_seq++;
    vm_status[0] = frame_seq;
    vm_status[1] = mode_key;
    vm_status[2] = kbd_latch;
    vm_status[3] = spk_state;
}

static void apple2_init(uint32_t cyc) {
    int i;
    if ((host_io[7] & 0x10u) == 0u) {
        uint32_t *wp = (uint32_t *)apple_ram;
        for (i = 0; i < 4096; i++) wp[i] = 0;
    }
    sw_text = 1;
    sw_mixed = 0;
    sw_page2 = 0;
    sw_hires = 0;
    kbd_latch = 0;
    last_key_seq = host_io[1];
    spk_state = 0;
    spk_quiet_frames = 4;
    prev_mode_key = 0xFF;
    prev_cfg_bits = 0xFF;
    force_redraw = 1;
    frame_seq = 0;
    flash_phase = 0;
    poll_cnt = 0;
    pdl_start_cyc = cyc;
    last_tick_cyc = cyc;
    for (i = 0; i < 192; i++) row_hash[i] = 0xBEEFu;
    for (i = 0; i < 8; i++) vm_status[i] = 0;

    next_tick_cyc = cyc + A2_FRAME_CYC;
    mbox.next_event_cyc = next_tick_cyc;
    mbox.ctl_flags = 0;
}

static void sync_host_key(void) {
    if (host_io[1] != last_key_seq) {
        last_key_seq = host_io[1];
        if (host_io[0] != 0u) {
            kbd_latch = (uint8_t)(0x80u | (host_io[0] & 0x7Fu));
        }
    }
}

int main(void) {
    uint32_t kind = mbox.op;
    uint32_t cyc  = mbox.total_cycles;

    if (kind == KIND_INIT) {
        apple2_init(cyc);
        return 0;
    }

    sync_host_key();

    if (kind == KIND_TICK) {
        last_tick_cyc = cyc;
        poll_cnt = 0;
        if (spk_quiet_frames < 4) {
            spk_quiet_frames++;
            if (spk_quiet_frames == 4) {
                emit_pin_edge(0, cyc);
            }
        }
        /* Schedule the next frame before rendering: if the render runs out of fuel the VM is
         * abandoned, and an unadvanced deadline would re-fire this tick on every instruction. */
        next_tick_cyc += A2_FRAME_CYC;
        if ((int32_t)(next_tick_cyc - cyc) < 1000) {
            next_tick_cyc = cyc + A2_FRAME_CYC;
        }
        mbox.next_event_cyc = next_tick_cyc;
        mbox.ctl_flags = 0;
        render_apple2_frame();
        return 0;
    }

    {
        uint16_t addr = (uint16_t)(mbox.addr & 0xFFFFu);
        uint32_t ctl = 0;
        uint8_t rv = 0x00u;

        if (addr < 0xC100u) {
            uint8_t lo = (uint8_t)(addr & 0xFFu);

            if (lo < 0x10u) {
                /* $C000-$C00F: Keyboard Data (bit 7 = strobe) */
                rv = kbd_latch;
                if ((kbd_latch & 0x80u) == 0u) {
                    poll_cnt++;
                    if (poll_cnt >= 10u && (int32_t)(next_tick_cyc - cyc) > 64) {
                        ctl = 8u; /* Idle keyboard poll fast-forward! */
                    }
                } else {
                    poll_cnt = 0;
                }
            } else if (lo < 0x20u) {
                /* $C010-$C01F: KBDSTRB ($C010) & Soft-switch / VBL status ($C019-$C01F) */
                if (lo == 0x10u || kind == KIND_WRITE) {
                    kbd_latch &= 0x7Fu;
                    poll_cnt = 0;
                    rv = kbd_latch;
                } else if (lo == 0x19u) {
                    /* VBL: bit 7 high for the first 2,000 cycles after each 60 Hz tick */
                    uint32_t since = cyc - last_tick_cyc;
                    if (since < 2000u) {
                        rv = 0x80u;
                        poll_cnt = 0;
                    } else {
                        rv = 0x00u;
                        poll_cnt++;
                        if (poll_cnt >= 8u && (int32_t)(next_tick_cyc - cyc) > 64) {
                            ctl = 8u; /* Fast-forward straight to next 60 Hz VBL tick! */
                        }
                    }
                } else if (lo == 0x1Au) { rv = sw_text  ? 0x80u : 0x00u; }
                else if (lo == 0x1Bu)   { rv = sw_mixed ? 0x80u : 0x00u; }
                else if (lo == 0x1Cu)   { rv = sw_page2 ? 0x80u : 0x00u; }
                else if (lo == 0x1Du)   { rv = sw_hires ? 0x80u : 0x00u; }
                else                    { rv = kbd_latch; }
            } else if (lo >= 0x30u && lo < 0x40u) {
                /* $C030-$C03F: 1-Bit Speaker Toggle (read OR write!) */
                spk_state ^= 1u;
                spk_quiet_frames = 0;
                poll_cnt = 0;
                emit_pin_edge(spk_state ? 96 : -96, cyc);
                rv = 0x00u;
            } else if (lo >= 0x50u && lo <= 0x57u) {
                /* $C050-$C057: Video Mode Soft Switches */
                poll_cnt = 0;
                if (lo == 0x50u)      sw_text  = 0;
                else if (lo == 0x51u) sw_text  = 1;
                else if (lo == 0x52u) sw_mixed = 0;
                else if (lo == 0x53u) sw_mixed = 1;
                else if (lo == 0x54u) sw_page2 = 0;
                else if (lo == 0x55u) sw_page2 = 1;
                else if (lo == 0x56u) sw_hires = 0;
                else                  sw_hires = 1;
                rv = 0x00u;
            } else if (lo == 0x61u || lo == 0x69u) {
                rv = (host_io[6] & 1u) ? 0x80u : 0x00u; /* PB0 */
            } else if (lo == 0x62u || lo == 0x6Au) {
                rv = (host_io[6] & 2u) ? 0x80u : 0x00u; /* PB1 */
            } else if (lo == 0x63u || lo == 0x6Bu) {
                rv = (host_io[6] & 4u) ? 0x80u : 0x00u; /* PB2 */
            } else if (lo >= 0x64u && lo <= 0x67u) {
                /* $C064-$C067: Analog Paddles 0..3 (cycle-accurate 558 timer: 0..2805 cycles) */
                uint32_t elapsed = cyc - pdl_start_cyc;
                uint32_t limit = (uint32_t)host_io[2 + (lo - 0x64u)] * 11u;
                rv = (elapsed < limit) ? 0x80u : 0x00u;
            } else if (lo >= 0x70u && lo <= 0x7Fu) {
                /* $C070: PTRIG (trigger all 4 analog paddle timers) */
                pdl_start_cyc = cyc;
                rv = 0x00u;
            } else {
                rv = 0x00u;
            }
        } else {
            /* $C100-$CFFF: Empty expansion slots return floating 0xFF */
            rv = 0xFFu;
        }

        if (kind == KIND_READ) mbox.val = rv;
        mbox.next_event_cyc = next_tick_cyc;
        mbox.ctl_flags = ctl;
        return 0;
    }
}
