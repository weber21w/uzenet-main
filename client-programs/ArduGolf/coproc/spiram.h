/*
 * spiram.h - 23LC1024 128 KiB SPI RAM driver (14.3 MHz SPI, scanline-safe)
 *            for ArduGolf 16-Color 4bpp Coprocessor Edition.
 */
#ifndef AG_SPIRAM_H
#define AG_SPIRAM_H

#include <stdint.h>

#define SPIRAM_CMD_READ   0x03u
#define SPIRAM_CMD_WRITE  0x02u
#define SPIRAM_CMD_WRMR   0x01u
#define SPIRAM_MODE_SEQ   0x40u

void spiram_init(void);
void spiram_wait_main_safe(void);

void spiram_seq_read_begin(uint32_t addr);
void spiram_seq_write_begin(uint32_t addr);
void spiram_seq_end(void);

uint8_t spiram_read_byte_fast(void);
void    spiram_write_byte_fast(uint8_t v);

void spiram_read_block(uint32_t addr, uint8_t *dst, uint16_t len);
void spiram_write_block(uint32_t addr, const uint8_t *src, uint16_t len);
void spiram_fill_4bpp(uint32_t fb_base, uint8_t y0, uint8_t line_count, uint8_t color_idx);

#endif /* AG_SPIRAM_H */
