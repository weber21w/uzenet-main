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
        if (a < 50u || a >= VBLANK_LINE) {
            /* Safe blanking window: top up SRAM music cache with >= 14 lines margin before prefetch */
            if (a < 42u || a >= VBLANK_LINE) doom_audio_music_refill_raw();
            return;
        }
        if (!pumped && a >= ACTIVE_START_LINE && a <= 152u) {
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
        uint16_t n = (len > ROW_BYTES) ? ROW_BYTES : len;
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
    /* Chunk at <= 192 B per call so we never overrun a blanking window */
    while (len > 0u) {
        uint16_t n = (len > ROW_BYTES) ? ROW_BYTES : len;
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

void spiram_fill_ccc_color(uint32_t fb_base, uint8_t start_row, uint8_t row_count, uint8_t rgb332) {
    for (uint8_t r = 0; r < row_count; r++) {
        uint32_t addr = fb_base + (uint32_t)(start_row + r) * ROW_BYTES;
        spiram_wait_main_safe();
        spiram_seq_write_begin(addr);
        for (uint8_t i = 0; i < 96u; i++) spiram_write_byte_fast(rgb332);
        for (uint8_t i = 0; i < 96u; i++) spiram_write_byte_fast(0x00u);
        spiram_seq_end();
    }
}

void spiram_copy_rows(uint32_t dst_fb, uint32_t src_fb, uint8_t start_row, uint8_t row_count) {
    uint8_t tmp[ROW_BYTES];
    for (uint8_t r = 0; r < row_count; r++) {
        uint32_t ofs = (uint32_t)(start_row + r) * ROW_BYTES;
        spiram_wait_main_safe();
        spiram_seq_read_begin(src_fb + ofs);
        for (uint8_t i = 0; i < ROW_BYTES; i++) tmp[i] = spiram_read_byte_fast();
        spiram_seq_end();

        spiram_wait_main_safe();
        spiram_seq_write_begin(dst_fb + ofs);
        for (uint8_t i = 0; i < ROW_BYTES; i++) spiram_write_byte_fast(tmp[i]);
        spiram_seq_end();
    }
}
