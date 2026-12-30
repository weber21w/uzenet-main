/*
 * Mesh3D - the ESP8266 draws lit 3D models (COPROC_FB_OP_MESH) at 160x112 in 16 colours and
 * sends each frame as COPROC_FB_PACK_RUN4 pixel runs at 3.58 Mbaud. The ATmega644 unpacks the
 * runs into SPI RAM and shows them. It keeps no picture in SRAM and computes no geometry.
 *
 * Models are uploaded once per scene. After that a frame costs 44 bytes per object to ask for.
 */
#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "uzenet_coproc.h"
#include "un_coproc_boot.h"
#include "un_run4_avr.h"
#include "models.h"

#define W 160u
#define H 112u
#define ROW_BYTES 80u
#define FB_BYTES (H * ROW_BYTES)
#define FIRST_LINE 62u              /* video.S shows lines 62..173 */
#define LAST_LINE  (FIRST_LINE + H)
#define LINES      262u
#ifndef SCENE_FIELDS
#define SCENE_FIELDS 300u
#endif
#define FONT_SLOT 15u

/* ---- shared with video.S ---- */
volatile uint16_t g_scanline;
volatile uint8_t g_video_spi_enable, g_rx_en;
uint8_t *volatile g_rxp;

static volatile uint16_t g_front, g_next;   /* SPI RAM addresses, both below 64 KiB */
static volatile uint16_t g_fields;
static uint8_t g_rx[6u + sizeof(coproc_rsp_fb_lines_t) + 5u * 256u];
static uint8_t g_errors;

/* ---- SPI RAM (23LC1024) ---- */
static uint8_t spi(uint8_t v) {
    SPDR = v;
    while (!(SPSR & _BV(SPIF))) {}
    return SPDR;
}
static inline void ram_off(void) { PORTA |= _BV(PA4); }
static inline void ram_cmd(uint8_t cmd, uint16_t addr) {    /* leaves the last address byte */
    PORTA &= (uint8_t)~_BV(PA4);
    spi(cmd); spi(0); spi((uint8_t)(addr >> 8));
}

/* ---- video ---- */
static void wait_loops(uint16_t n) { __asm__ __volatile__("1: sbiw %0,1\n\tbrne 1b" : "+w"(n)); }

void isr_blank_line_c(void) {               /* called with sync already low */
    uint16_t line = g_scanline;
    if (line < 9u) {
        if (line < 3u || line >= 6u) {      /* equalizing */
            PORTB |= _BV(PB0); wait_loops(209);
            PORTB &= (uint8_t)~_BV(PB0); wait_loops(16); PORTB |= _BV(PB0);
        } else {                            /* vertical sync */
            wait_loops(174); PORTB |= _BV(PB0); wait_loops(33);
            PORTB &= (uint8_t)~_BV(PB0); wait_loops(193); PORTB |= _BV(PB0);
        }
    } else if (line == FIRST_LINE - 1u && g_video_spi_enable) {
        g_front = g_next;
        ram_cmd(0x03, g_front);
        spi((uint8_t)g_front);
    } else if (line == LAST_LINE) {
        g_fields++;
    }
    if (++line == LINES) line = 0;
    g_scanline = line;
}

static uint16_t now_line(void) {
    uint8_t s = SREG; cli();
    uint16_t v = g_scanline;
    SREG = s;
    return v;
}
static uint16_t now_field(void) {
    uint8_t s = SREG; cli();
    uint16_t v = g_fields;
    SREG = s;
    return v;
}

static void hardware_init(void) {
    DDRC = 0xFF; PORTC = 0;
    DDRB |= _BV(PB0) | _BV(PB4) | _BV(PB5) | _BV(PB7); PORTB |= _BV(PB0) | _BV(PB4);
    DDRD |= _BV(PD6); PORTD |= _BV(PD6);    /* SD card off */
    DDRA |= _BV(PA4) | _BV(PA2) | _BV(PA3); PORTA |= _BV(PA4) | _BV(PA0) | _BV(PA3);
    SPCR = _BV(SPE) | _BV(MSTR); SPSR = _BV(SPI2X);
    PORTA &= (uint8_t)~_BV(PA4); spi(0x01); spi(0x40); ram_off();   /* sequential mode */
}

static void video_start(uint8_t fill) {
    ram_cmd(0x02, 0); spi(0);
    for (uint16_t i = 0; i < 2u * FB_BYTES; i++) spi(fill);
    ram_off();
    g_video_spi_enable = 1;
    TCCR1A = 0; TCCR1B = _BV(WGM12) | _BV(CS10);
    OCR1A = 1819; TCNT1 = 0; TIMSK1 = _BV(OCIE1A);
    sei();
}

/* ---- link ---- */
static void tx(uint8_t b) { while (!(UCSR0A & _BV(UDRE0))) {} UDR0 = b; }
static void tx_bytes(const void *p, uint8_t n) { for (const uint8_t *q = p; n--;) tx(*q++); }
static void tx_head(uint8_t op, uint8_t flags, uint16_t len) {
    tx(COPROC_SYNC_MAGIC); tx(op); tx(0); tx((uint8_t)(flags | COPROC_FLAG_NO_CRC));
    tx((uint8_t)len); tx((uint8_t)(len >> 8));
}

static uint8_t rx_until(uint16_t need) {    /* 80 cycles per byte at 3.58 Mbaud */
    uint16_t idle = 0;
    uint8_t *end = g_rx + need;
    for (;;) {
        cli();
        uint8_t *p = g_rxp;
        if (UCSR0A & _BV(RXC0)) { *p++ = UDR0; g_rxp = p; idle = 0; }
        sei();
        if (p >= end) return 1;
        if (!++idle) return 0;
    }
}

/* Blank lines left that the ESP may talk in; vertical sync lines are too busy to listen. */
static uint8_t quiet_lines(void) {
    uint16_t l = now_line();
    if (l >= LAST_LINE && l < 259u) return (uint8_t)(259u - l);
    if (l >= 9u && l < FIRST_LINE - 1u) return (uint8_t)(FIRST_LINE - 1u - l);
    return 0;
}

static void upload(uint8_t slot, uint8_t type, const void *data, uint16_t size) {
    const uint8_t *p = data;
    for (uint16_t off = 0; off < size;) {
        uint16_t n = (size - off > 256u) ? 256u : (uint16_t)(size - off);
        coproc_cmd_arena_load_t h = { slot, type, off, size };
        tx_head(COPROC_CMD_ARENA_LOAD, COPROC_FLAG_NO_ACK, (uint16_t)(sizeof(h) + n));
        tx_bytes(&h, sizeof(h));
        for (off = (uint16_t)(off + n); n--;) tx(pgm_read_byte(p++));
    }
}
#define UPLOAD(slot, m) do { \
    upload(slot, COPROC_BUF_VERTS_3D, m##_v, sizeof(m##_v)); \
    upload((slot) + 1, COPROC_BUF_PRIMS_3D, m##_p, sizeof(m##_p)); \
    upload((slot) + 2, COPROC_BUF_RAW, m##_n, sizeof(m##_n)); } while (0)
#define FACES(m) (sizeof(m##_p) / sizeof(m##_p[0]))

/* ---- one frame ---- */
static uint8_t g_list[230], g_len;

static void add(const void *p, uint8_t n) { memcpy(g_list + g_len, p, n); g_len = (uint8_t)(g_len + n); }

static void add_text(uint8_t x, uint8_t y, const char *s) {
    uint8_t n = (uint8_t)strlen(s);
    coproc_fb_op_glyph_run_t g = { COPROC_FB_OP_GLYPH_RUN, FONT_SLOT, 15, 0, 3, 10, 4, 32, 10, 0, x, y, n };
    add(&g, sizeof(g)); add(s, n);
}

static char *put_num(char *p, uint16_t v) {
    char t[5]; uint8_t n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = t[--n];
    return p;
}
static char *put_str(char *p, PGM_P s) { strcpy_P(p, s); return p + strlen(p); }

static coproc_fb_op_mesh_t mesh(uint8_t slot, int16_t x, int16_t z) {
    coproc_fb_op_mesh_t m;
    memset(&m, 0, sizeof(m));
    m.op = COPROC_FB_OP_MESH;
    m.vert_slot = slot; m.prim_slot = (uint8_t)(slot + 1u); m.norm_slot = (uint8_t)(slot + 2u);
    m.flags = COPROC_MESH_FLAG_CULL;
    m.shades = 7; m.lx = -60; m.ly = 80; m.lz = -70;
    m.x = x; m.z = z;
    m.aspect = 30; m.focal = 190; m.half_w = W / 2; m.half_h = (H - 12) / 2; m.near_z = 60;
    return m;
}

static uint8_t g_scene;
static uint16_t g_faces;
volatile uint16_t g_bytes;                 /* size of the last frame, for tests */

static void load_scene(void) {
    tx_head(COPROC_CMD_ARENA_RESET, COPROC_FLAG_NO_ACK, 0);
    upload(FONT_SLOT, COPROC_BUF_RAW, font3x10, sizeof(font3x10));
    switch (g_scene) {
    case 0: UPLOAD(0, ball); g_faces = FACES(ball); break;
    case 1: UPLOAD(0, ring); g_faces = FACES(ring); break;
    case 2: UPLOAD(0, land); g_faces = FACES(land); break;
    default:
        UPLOAD(0, ball2); UPLOAD(3, ring2); UPLOAD(6, gem);
        g_faces = FACES(ball2) + FACES(ring2) + FACES(gem);
    }
}

static void request_draw(uint16_t t, uint8_t fps) {
    static const char names[4][12] PROGMEM = { "BALL", "RING", "LANDSCAPE", "3 OBJECTS" };
    char s[42], *p;
    coproc_fb_op_mesh_t m = mesh(0, 0, 2400);
    uint8_t clear[2] = { COPROC_FB_OP_CLEAR, 0 };
    g_len = 0;
    add(clear, sizeof(clear));
    switch (g_scene) {
    case 0:
        m.yaw = t * 220u; m.pitch = t * 90u; add(&m, sizeof(m));
        break;
    case 1:
        m.z = 3000; m.yaw = t * 260u; m.pitch = (uint16_t)(t * 170u); add(&m, sizeof(m));
        break;
    case 2:
        m.z = 0; m.cam_y = 560; m.cam_z = (int16_t)(t * 5u); m.cam_pitch = (uint16_t)-4200;
        add(&m, sizeof(m));
        break;
    default:
        m.x = -950; m.yaw = t * 200u; add(&m, sizeof(m));
        m = mesh(3, 950, 2250); m.pitch = (uint16_t)(t * 210u); m.yaw = t * 130u; add(&m, sizeof(m));
        m = mesh(6, 0, 2000); m.yaw = t * 300u; add(&m, sizeof(m));
    }
    p = put_str(s, names[g_scene]);
    p = put_str(p, PSTR("  ")); p = put_num(p, g_faces); p = put_str(p, PSTR(" FACES  "));
    p = put_num(p, fps); p = put_str(p, PSTR(" FPS"));
    if (g_errors) { p = put_str(p, PSTR(" E")); p = put_num(p, g_errors); }
    *p = 0;
    add_text(4, H - 11u, s);
    tx_head(COPROC_CMD_FB_DRAW, COPROC_FLAG_NO_ACK, g_len);
    tx_bytes(g_list, g_len);
}

/* Ask for lines y.. now: the ESP packs them while we show the picture and keeps the reply. */
static uint8_t g_cap;
static uint16_t g_due;                      /* first field in which to collect a new picture */
static void request_lines(uint8_t y) {
    coproc_cmd_fb_read_lines_t q = { y, (uint16_t)(H - y), COPROC_FB_PACK_RUN4, 0 };
    g_cap = y ? 4u : 5u;                    /* 4: also fits the short window above the picture */
    q.reserved = COPROC_FB_READ_CAP256(g_cap);
    tx_head(COPROC_CMD_FB_READ_LINES, COPROC_FLAG_DEFER_RSP, sizeof(q));
    tx_bytes(&q, sizeof(q));
}

/* Collect that reply in g_rx, inside one window. Returns the line count, 0 on error. */
static uint8_t fetch(uint8_t y, uint16_t *body) {
    /* 256 bytes take 11.3 lines; the rest is for the headers and the ESP's answering time. */
    while ((int16_t)(now_field() - g_due) < 0 || quiet_lines() < (uint8_t)(11u * g_cap + 6u)) {}
    if (UCSR0A & _BV(RXC0)) {               /* a draw command failed (out of memory?) */
        if (g_errors < 255u) g_errors++;
        while (UCSR0A & _BV(RXC0)) (void)UDR0;
    }
    g_rxp = g_rx; g_rx_en = 1;
    tx_head(COPROC_CMD_ASYNC_POLL, 0, 0);
    coproc_rsp_fb_lines_t r;
    uint8_t ok = rx_until(6);
    uint16_t len = (uint16_t)(g_rx[4] | g_rx[5] << 8);
    ok = ok && g_rx[0] == COPROC_SYNC_MAGIC && g_rx[1] == COPROC_RSP_FB_LINES &&
         len >= sizeof(r) && len <= sizeof(g_rx) - 6u && rx_until((uint16_t)(6u + len));
    if (!ok) { g_rxp = g_rx; (void)rx_until(sizeof(g_rx)); }    /* let the rest pass by */
    g_rx_en = 0;
    if (!ok) return 0;
    memcpy(&r, g_rx + 6, sizeof(r));
    *body = (uint16_t)(len - sizeof(r));
    return (r.raw_stride == ROW_BYTES && r.start_line == y && r.line_count <= H - y) ? (uint8_t)r.line_count : 0;
}

/* Unpack to SPI RAM. The video interrupt owns SPI RAM from line 61 to 173. */
static uint8_t unpack(uint16_t fb, uint8_t y, uint8_t lines, uint16_t body) {
    const uint8_t *p = g_rx + 6 + sizeof(coproc_rsp_fb_lines_t), *end = p + body;
    uint16_t addr = (uint16_t)(fb + y * ROW_BYTES);
    uint8_t open = 0;
    for (; lines; lines--, addr = (uint16_t)(addr + ROW_BYTES)) {
        for (;;) {
            uint16_t l = now_line();
            if (l < FIRST_LINE - 6u || l >= LAST_LINE) break;
            if (open) { ucp_run4_spi_end(); ram_off(); open = 0; }
        }
        if (!open) { ram_cmd(0x02, addr); ucp_run4_spi_begin((uint8_t)addr); open = 1; }
        p = ucp_run4_spi_line(p, ROW_BYTES);
    }
    if (open) { ucp_run4_spi_end(); ram_off(); }
    return p == end;
}

static uint8_t any_button(void) {
    uint8_t hit = 0;
    PORTA |= _BV(PA2); wait_loops(100); PORTA &= (uint8_t)~_BV(PA2);
    for (uint8_t i = 0; i < 12u; i++) {
        wait_loops(50);
        if (!(PINA & _BV(PA0))) hit = 1;
        PORTA &= (uint8_t)~_BV(PA3); wait_loops(50); PORTA |= _BV(PA3);
    }
    return hit;
}

int main(void) {
    hardware_init();
    coproc_cmd_fb_config_t c;
    memset(&c, 0, sizeof(c));
    c.width = W; c.height = H; c.out_fmt = COPROC_FMT_4BPP; c.flags = COPROC_FB_FLAG_PACKED_4BPP;
    /* Models take up to 6.5 KB. The ESP also needs room for the picture (9 KB), a reply and,
     * while drawing, 8 bytes per vertex + 2 per face. */
    if (ucp_boot_open(UCP_BAUD_3580K, 7, 7, 0, NULL) != UCP_BOOT_OK) {
        video_start(0x33);                  /* orange screen: no coprocessor */
        for (;;) {}
    }
    tx_head(COPROC_CMD_FB_CONFIG, COPROC_FLAG_NO_ACK, sizeof(c));
    tx_bytes(&c, sizeof(c));
    video_start(0);

    uint16_t back = FB_BYTES, start = now_field(), mark = start, sum = 0;
    uint8_t frames = 0, fps = 0, held = 0;
    load_scene();
    request_draw(0, 0);
    request_lines(0);
    g_due = (uint16_t)(now_field() + 2u);
    for (;;) {
        uint8_t y = 0;
        while (y < H) {
            uint16_t body;
            uint8_t n = fetch(y, &body);
            if (!n) { if (g_errors < 255u) g_errors++; request_lines(y); continue; }
            sum = (uint16_t)(sum + body);
            if (y + n == H) {               /* the ESP draws the next frame while we unpack */
                uint16_t t = (uint16_t)(now_field() - start);
                uint8_t b = any_button(), fresh = 0;
                g_bytes = sum; sum = 0;
                if (t >= SCENE_FIELDS || (b && !held)) {
                    g_scene = (uint8_t)((g_scene + 1u) & 3u);
                    load_scene();
                    start = now_field(); t = 0; fresh = 1;
                }
                held = b;
                request_draw(t, fps);
                request_lines(0);
                /* Drawing takes up to half a field, so collect it from the next one on. After an
                 * upload we may be anywhere in the field: skip one more. */
                g_due = (uint16_t)(now_field() + 1u + fresh);
            } else {
                request_lines((uint8_t)(y + n));
            }
            if (!unpack(back, y, n, body) && g_errors < 255u) g_errors++;
            y = (uint8_t)(y + n);
        }
        cli(); g_next = back; sei();        /* shown from the next field */
        back = back ? 0 : FB_BYTES;
        frames++;
        uint16_t f = now_field();
        if ((uint16_t)(f - mark) >= 60u) { fps = frames; frames = 0; mark = f; }
    }
}
