/*
 * spiram.c - 23LC1024 128 KiB SPI RAM driver (scanline-safe for video_ccc.S 4bpp).
 */
#include "spiram.h"
#include "ag_config.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>

extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

#define SPIRAM_CMD_READ  0x03u
#define SPIRAM_CMD_WRITE 0x02u
#define SPIRAM_CMD_WRMR  0x01u

static inline void spi_wait(void) {
    while (!(SPSR & (1 << SPIF))) { }
}

static inline uint8_t spi_xfer(uint8_t v) {
    SPDR = v;
    spi_wait();
    return SPDR;
}

static inline void spiram_cs_low(void) {
    PORTD |= (1 << SD_CS_BIT);          /* Guarantee SD CS high */
    SPIRAM_CS_PORT &= (uint8_t)~(1 << SPIRAM_CS_BIT);
}

static inline void spiram_cs_high(void) {
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
}

void spiram_init(void) {
    SPIRAM_CS_DDR  |= (1 << SPIRAM_CS_BIT);
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);
    SD_CS_DDR      |= (1 << SD_CS_BIT);
    SD_CS_PORT     |= (1 << SD_CS_BIT);

    DDRB  |= (1 << PB5) | (1 << PB7) | (1 << PB4);
    DDRB  &= (uint8_t)~(1 << PB6);
    PORTB |= (1 << PB4);

    /* Master, Mode 0, F_CPU/2 (14.3 MHz) */
    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = (1 << SPI2X);

    spiram_cs_low();
    spi_xfer(SPIRAM_CMD_WRMR);
    spi_xfer(0x40u); /* Sequential mode */
    spiram_cs_high();
}

void spiram_wait_main_safe(void) {
    if (!g_video_spi_enable) return;
    for (;;) {
        uint16_t a, b;
        do { a = g_scanline; b = g_scanline; } while (a != b);
        /* Safe blanking bands: SPI RAM is ONLY touched by video ISR on lines
         * 61..173, so 0..58 (incl. VSYNC) and 174..261 form one unbroken window! */
        if (a <= 58u || a >= VBLANK_LINE) return;
    }
}

void spiram_seq_read_begin(uint32_t addr) {
    addr &= SPIRAM_RAW_MASK;
    spiram_cs_low();
    spi_xfer(SPIRAM_CMD_READ);
    spi_xfer((uint8_t)(addr >> 16));
    spi_xfer((uint8_t)(addr >> 8));
    spi_xfer((uint8_t)addr);
}

void spiram_seq_write_begin(uint32_t addr) {
    addr &= SPIRAM_RAW_MASK;
    spiram_cs_low();
    spi_xfer(SPIRAM_CMD_WRITE);
    spi_xfer((uint8_t)(addr >> 16));
    spi_xfer((uint8_t)(addr >> 8));
    spi_xfer((uint8_t)addr);
}

void spiram_seq_end(void) {
    spiram_cs_high();
}

uint8_t spiram_read_byte_fast(void) {
    SPDR = 0xFFu;
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}

void spiram_write_byte_fast(uint8_t v) {
    SPDR = v;
    while (!(SPSR & (1 << SPIF))) { }
}

void spiram_read_block(uint32_t addr, uint8_t *dst, uint16_t len) {
    while (len > 0u) {
        spiram_wait_main_safe();
        uint16_t chunk = (len > 128u) ? 128u : len;
        spiram_seq_read_begin(addr);
        for (uint16_t i = 0; i < chunk; i++) dst[i] = spiram_read_byte_fast();
        spiram_seq_end();
        addr += chunk;
        dst  += chunk;
        len  -= chunk;
    }
}

void spiram_write_block(uint32_t addr, const uint8_t *src, uint16_t len) {
    while (len > 0u) {
        spiram_wait_main_safe();
        uint16_t chunk = (len > 128u) ? 128u : len;
        spiram_seq_write_begin(addr);
        for (uint16_t i = 0; i < chunk; i++) spiram_write_byte_fast(src[i]);
        spiram_seq_end();
        addr += chunk;
        src  += chunk;
        len  -= chunk;
    }
}

void spiram_fill_4bpp(uint32_t fb_base, uint8_t y0, uint8_t line_count, uint8_t color_idx) {
    uint8_t packed = (uint8_t)(((color_idx & 0x0Fu) << 4) | (color_idx & 0x0Fu));
    for (uint8_t i = 0u; i < line_count; i++) {
        spiram_wait_main_safe();
        spiram_seq_write_begin(fb_base + (uint32_t)(y0 + i) * ROW_BYTES);
        for (uint8_t x = 0u; x < ROW_BYTES; x++) spiram_write_byte_fast(packed);
        spiram_seq_end();
    }
}
#else
void spiram_init(void) {}
void spiram_wait_main_safe(void) {}
void spiram_seq_read_begin(uint32_t a) { (void)a; }
void spiram_seq_write_begin(uint32_t a) { (void)a; }
void spiram_seq_end(void) {}
uint8_t spiram_read_byte_fast(void) { return 0; }
void spiram_write_byte_fast(uint8_t v) { (void)v; }
void spiram_read_block(uint32_t a, uint8_t *d, uint16_t l) { (void)a; (void)d; (void)l; }
void spiram_write_block(uint32_t a, const uint8_t *s, uint16_t l) { (void)a; (void)s; (void)l; }
void spiram_fill_4bpp(uint32_t fb, uint8_t y0, uint8_t n, uint8_t c) { (void)fb; (void)y0; (void)n; (void)c; }
#endif
