/*
 * spiram.c - 23LC1024 128 KiB SPI RAM driver with scanline-safe guard.
 */
#include "spiram.h"
#include "doom_audio.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
extern volatile uint16_t g_scanline;
extern volatile uint8_t  g_video_spi_enable;

static inline void cs_low(void)  { SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT); }
static inline void cs_high(void) { SPIRAM_CS_PORT |=  (1 << SPIRAM_CS_BIT); }

void spiram_wait_main_safe(void) {
    if (!g_video_spi_enable) return;
    uint8_t pumped = 0u;
    for (;;) {
        uint16_t a, b;
        do { a = g_scanline; b = g_scanline; } while (a != b);
        if (a < 61u || a >= VBLANK_LINE) {
            /* Safe blanking window: top up SRAM music/SFX cache with >= 11 lines margin before prefetch */
            if (a < 54u || a >= VBLANK_LINE) doom_audio_music_refill_raw();
            return;
        }
        if (!pumped && a >= ACTIVE_START_LINE && a <= 160u) {
            doom_audio_pump();
            pumped = 1u;
        }
    }
}

void spiram_init(void) {
    SD_CS_DDR  |= (1 << SD_CS_BIT);
    SD_CS_PORT |= (1 << SD_CS_BIT);

    SPIRAM_CS_DDR  |= (1 << SPIRAM_CS_BIT);
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);

    DDRB  |= (1 << PB4) | (1 << PB5) | (1 << PB7);
    DDRB  &= ~(1 << PB6);
    PORTB |= (1 << PB4);

    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = (1 << SPI2X);

    cs_low();
    spiram_xfer(SPIRAM_CMD_WRMR);
    spiram_xfer(SPIRAM_MODE_SEQ);
    cs_high();
}

void spiram_seq_write_begin(uint32_t addr) {
    addr &= SPIRAM_RAW_MASK;
    (void)SPSR;
    (void)SPDR;
    cs_low();
    spiram_xfer(SPIRAM_CMD_WRITE);
    spiram_xfer((uint8_t)(addr >> 16));
    spiram_xfer((uint8_t)(addr >> 8));
    spiram_xfer((uint8_t)(addr & 0xFFu));
}

void spiram_seq_read_begin(uint32_t addr) {
    addr &= SPIRAM_RAW_MASK;
    (void)SPSR;
    (void)SPDR;
    cs_low();
    spiram_xfer(SPIRAM_CMD_READ);
    spiram_xfer((uint8_t)(addr >> 16));
    spiram_xfer((uint8_t)(addr >> 8));
    spiram_xfer((uint8_t)(addr & 0xFFu));
}

void spiram_seq_end(void) {
    cs_high();
    (void)SPSR;
    (void)SPDR;
}
#else
void spiram_init(void) { }
void spiram_wait_main_safe(void) { }
void spiram_seq_write_begin(uint32_t addr) { (void)addr; }
void spiram_seq_read_begin(uint32_t addr) { (void)addr; }
void spiram_seq_end(void) { }
uint8_t spiram_xfer(uint8_t b) { (void)b; return 0; }
#endif

void spiram_read_block(uint32_t addr, uint8_t *dst, uint16_t len) {
    while (len > 0u) {
        uint16_t n = (len > 320u) ? 320u : len;
        spiram_wait_main_safe();
        spiram_seq_read_begin(addr);
        for (uint16_t i = 0; i < n; i++) {
            dst[i] = spiram_read_byte_fast();
        }
        spiram_seq_end();
        addr += n;
        dst  += n;
        len  -= n;
    }
}

void spiram_write_block(uint32_t addr, const uint8_t *src, uint16_t len) {
    /* 320 B takes ~3.2 scanlines -> safe inside blanking with >= 4 lines margin before prefetch */
    while (len > 0u) {
        uint16_t n = (len > 320u) ? 320u : len;
        spiram_wait_main_safe();
        spiram_seq_write_begin(addr);
        for (uint16_t i = 0; i < n; i++) {
            spiram_write_byte_fast(src[i]);
        }
        spiram_seq_end();
        addr += n;
        src  += n;
        len  -= n;
    }
}

void spiram_fill_4bpp_lines(uint32_t fb_base, uint8_t y0, uint8_t h, uint8_t col4) {
    uint8_t pair = (uint8_t)(((col4 & 0x0Fu) << 4) | (col4 & 0x0Fu));
    for (uint8_t y = 0u; y < h; y++) {
        uint32_t addr = fb_base + (uint32_t)(y0 + y) * FB_STRIDE;
        spiram_wait_main_safe();
        spiram_seq_write_begin(addr);
        for (uint8_t i = 0u; i < FB_STRIDE; i++) spiram_write_byte_fast(pair);
        spiram_seq_end();
    }
}
