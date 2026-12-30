#include <avr/io.h>
#include <stdint.h>
#include <string.h>
#include "../client/un_coproc_avr.h"
#include "../client/un_run4_avr.h"

/* Bare-metal ATmega644 test ROM for cuzebox-ex (--headless): the SPI RAM line decoder against
 * the C one. Random valid, raw and damaged lines, read back from SPI RAM.
 * Mailbox at SRAM 0x0500: "PASS" or "FAIL", cases (u16), then cycles for one 80-byte line
 * packed as 1 run, 8 runs, 160 one-pixel runs and raw (u16 each). */
#define MAILBOX ((volatile uint8_t *)0x0500)
#define GUARD 0xA7u

static uint8_t g_src[262], g_want[127], g_got[3u * 127u + 1u];
static uint32_t g_seed = 0x1234567ul;

static uint8_t rnd(void) {
    g_seed = g_seed * 1664525ul + 1013904223ul;
    return (uint8_t)(g_seed >> 24);
}

static uint8_t spi(uint8_t v) {
    SPDR = v;
    while (!(SPSR & _BV(SPIF))) {}
    return SPDR;
}

static void select(uint8_t cmd) {
    PORTA &= (uint8_t)~_BV(PA4);
    (void)spi(cmd);
    (void)spi(0);
    (void)spi(0x12);
}

static uint16_t pack(uint8_t stride, uint8_t kind) {
    uint16_t n = 0, x = 0, w = (uint16_t)(stride * 2u);
    if (kind == 0u) {                       /* any bytes: must still fill exactly one line */
        for (n = 0; n < sizeof(g_src); n++) g_src[n] = (n & 1u) ? rnd() : (uint8_t)(rnd() | 1u);
        return n;
    }
    if (kind == 1u) {
        g_src[n++] = (uint8_t)(rnd() | 0x0Fu);
        g_src[n++] = 0;
        while (n < stride + 2u) g_src[n++] = rnd();
        return n;
    }
    while (x < w) {
        uint8_t c = (uint8_t)(rnd() & 0xF0u), r = rnd();
        uint16_t len = (kind == 2u) ? (uint16_t)((r & 3u) + 1u) : (uint16_t)((r >> 1) + 1u);
        if (len >= (uint16_t)(w - x)) { g_src[n++] = c; break; }
        if (len < COPROC_RUN4_LONG) g_src[n++] = (uint8_t)(c | len);
        else { g_src[n++] = (uint8_t)(c | COPROC_RUN4_LONG); g_src[n++] = (uint8_t)len; }
        x = (uint16_t)(x + len);
    }
    return n;
}

static uint16_t cycles(void) {
    select(0x02);
    ucp_run4_spi_begin(0);
    TCNT1 = 0;
    (void)ucp_run4_spi_line(g_src, 80);
    uint16_t t = TCNT1;
    ucp_run4_spi_end();
    PORTA |= _BV(PA4);
    return t;
}

int main(void) {
    DDRA |= _BV(PA4); PORTA |= _BV(PA4);
    DDRD |= _BV(PD6); PORTD |= _BV(PD6);
    DDRB |= _BV(PB4) | _BV(PB5) | _BV(PB7);
    SPCR = _BV(SPE) | _BV(MSTR);
    SPSR = _BV(SPI2X);
    TCCR1A = 0; TCCR1B = _BV(CS10);
    PORTA &= (uint8_t)~_BV(PA4); (void)spi(0x01); (void)spi(0x40); PORTA |= _BV(PA4);

    uint8_t ok = 1;
    uint16_t cases = 0;
    for (; ok && cases < 400u; cases++) {
        uint8_t stride = (uint8_t)(rnd() % 127u + 1u);
        uint16_t len = pack(stride, (uint8_t)(cases & 3u));
        memset(g_want, 0, sizeof(g_want));
        uint16_t used = ucp_avr_decode_run4_line(g_src, len, g_want, stride);

        select(0x02); (void)spi(0);
        for (uint16_t i = 0; i < sizeof(g_got); i++) (void)spi(GUARD);
        PORTA |= _BV(PA4);
        /* two lines in one transfer: the hand-over between lines is part of the test */
        select(0x02);
        ucp_run4_spi_begin(0);
        if (ucp_run4_spi_line(g_src, stride) != g_src + used) ok = 0;
        if (ucp_run4_spi_line(g_src, stride) != g_src + used) ok = 0;
        ucp_run4_spi_end();
        PORTA |= _BV(PA4);

        select(0x03); (void)spi(0);
        for (uint16_t i = 0; i < sizeof(g_got); i++) g_got[i] = spi(0xFF);
        PORTA |= _BV(PA4);
        if (memcmp(g_got, g_want, stride) || memcmp(g_got + stride, g_want, stride)) ok = 0;
        for (uint16_t i = (uint16_t)(stride * 2u); i < sizeof(g_got); i++) if (g_got[i] != GUARD) ok = 0;
    }

    uint16_t t[4];
    g_src[0] = 0x30; t[0] = cycles();
    for (uint8_t i = 0; i < 8u; i++) { g_src[i * 2u] = (uint8_t)((i << 4) | 0x0Fu); g_src[i * 2u + 1u] = 20; }
    t[1] = cycles();
    for (uint8_t i = 0; i < 160u; i++) g_src[i] = (uint8_t)((i << 4) | 1u);
    t[2] = cycles();
    g_src[0] = COPROC_RUN4_RAW; g_src[1] = 0; t[3] = cycles();

    MAILBOX[4] = (uint8_t)cases; MAILBOX[5] = (uint8_t)(cases >> 8);
    for (uint8_t i = 0; i < 4u; i++) { MAILBOX[6u + i * 2u] = (uint8_t)t[i]; MAILBOX[7u + i * 2u] = (uint8_t)(t[i] >> 8); }
    MAILBOX[0] = ok ? 'P' : 'F'; MAILBOX[1] = 'A'; MAILBOX[2] = ok ? 'S' : 'I'; MAILBOX[3] = ok ? 'S' : 'L';
    for (;;) {}
}
