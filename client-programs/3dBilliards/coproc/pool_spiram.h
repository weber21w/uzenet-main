/*
 * pool_spiram.h - 23LC1024 128 KiB SPI RAM driver with scanline-safe guard
 *                 for zero-tear double-buffered 192x112 4x4 CCC display.
 */
#ifndef POOL_SPIRAM_H
#define POOL_SPIRAM_H

#include <stdint.h>
#include "pool_ccc_config.h"

#define SPIRAM_CMD_READ   0x03u
#define SPIRAM_CMD_WRITE  0x02u
#define SPIRAM_CMD_WRMR   0x01u
#define SPIRAM_MODE_SEQ   0x40u

void spiram_init(void);
void spiram_wait_main_safe(void);
void spiram_seq_write_begin(uint32_t addr);
void spiram_seq_read_begin(uint32_t addr);
void spiram_seq_end(void);

#ifdef __AVR__
#include <avr/io.h>

static inline uint8_t spiram_xfer(uint8_t b) {
    SPDR = b;
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}

static inline uint8_t spiram_read_byte_fast(void) {
    SPDR = 0xFFu;
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}

static inline void spiram_write_byte_fast(uint8_t b) {
    SPDR = b;
    while (!(SPSR & (1 << SPIF))) { }
}
#else
uint8_t spiram_xfer(uint8_t b);
static inline uint8_t spiram_read_byte_fast(void) { return spiram_xfer(0xFFu); }
static inline void spiram_write_byte_fast(uint8_t b) { (void)spiram_xfer(b); }
#endif

void spiram_read_block(uint32_t addr, uint8_t *dst, uint16_t len);
void spiram_write_block(uint32_t addr, const uint8_t *src, uint16_t len);
void spiram_fill_ccc_color(uint32_t fb_base, uint8_t start_row, uint8_t row_count, uint8_t rgb332);
void spiram_copy_rows(uint32_t dst_fb, uint32_t src_fb, uint8_t start_row, uint8_t row_count);

#endif /* POOL_SPIRAM_H */
