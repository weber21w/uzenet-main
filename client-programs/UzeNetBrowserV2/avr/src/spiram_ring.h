/*
 * spiram_ring.h - 23LC1024 128 KiB SPI RAM driver:
 *   0x00000 .. 0x1EFFF (124 KiB): AvTick stream ring buffer
 *   0x1F000 .. 0x1FDBF (3,520 B): 160x88 row-interleaved CCC framebuffer
 */
#ifndef SPIRAM_RING_H
#define SPIRAM_RING_H

#include <stdint.h>
#include "uzenettube_config.h"

/* 23LC1024 opcodes */
#define SPIRAM_CMD_READ   0x03
#define SPIRAM_CMD_WRITE  0x02
#define SPIRAM_CMD_RDMR   0x05
#define SPIRAM_CMD_WRMR   0x01
#define SPIRAM_MODE_SEQ   0x40
#define SPIRAM_RAW_MASK   0x0001FFFFUL

typedef struct {
    uint32_t write_head;  /* 0 .. SPIRAM_SIZE-1 (124 KiB) */
    uint32_t read_tail;   /* 0 .. SPIRAM_SIZE-1 (124 KiB) */
    uint32_t count;       /* 0 .. SPIRAM_SIZE buffered bytes */
} SpiRamRing;

static inline uint32_t spiram_ring_advance(uint32_t pos, uint32_t delta) {
    pos += delta;
    if (pos >= SPIRAM_SIZE) pos -= SPIRAM_SIZE;
    return pos;
}

void spiram_init(void);
void spiram_ring_reset(SpiRamRing *ring);

/* Low-level sequential session helpers (raw 0..131071 SPI RAM address space) */
void spiram_seq_write_begin(uint32_t addr);
void spiram_seq_read_begin(uint32_t addr);
void spiram_seq_end(void);

static inline uint8_t spiram_xfer(uint8_t b);
static inline void spiram_write_byte_fast(uint8_t b);
static inline uint8_t spiram_read_byte_fast(void);

/* Wrap-safe 124 KiB ring buffer helpers */
void spiram_ring_read(SpiRamRing *ring, uint8_t *dst, uint16_t len);
void spiram_ring_peek(const SpiRamRing *ring, uint8_t *dst, uint16_t len);
void spiram_ring_skip(SpiRamRing *ring, uint16_t len);
uint8_t spiram_ring_read_u8(SpiRamRing *ring);
uint16_t spiram_ring_read_u16le(SpiRamRing *ring);

/* Direct SPI RAM framebuffer helpers (0x1F000 .. 0x1FFFF) */
void spiram_raw_read(uint32_t addr, uint8_t *dst, uint16_t len);
void spiram_raw_write(uint32_t addr, const uint8_t *src, uint16_t len);

#ifdef __AVR__
#include <avr/io.h>

static inline uint8_t spiram_xfer(uint8_t b) {
    SPDR = b;
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}

static inline __attribute__((always_inline)) void spiram_write_byte_fast(uint8_t b) {
    SPDR = b;
    while (!(SPSR & (1 << SPIF))) { }
}

static inline __attribute__((always_inline)) uint8_t spiram_read_byte_fast(void) {
    SPDR = 0xFF;
    while (!(SPSR & (1 << SPIF))) { }
    return SPDR;
}
#else
/* Host simulation hooks for x86 bit-exact testing */
uint8_t spiram_host_xfer(uint8_t b);
static inline uint8_t spiram_xfer(uint8_t b) { return spiram_host_xfer(b); }
static inline void spiram_write_byte_fast(uint8_t b) { (void)spiram_host_xfer(b); }
static inline uint8_t spiram_read_byte_fast(void) { return spiram_host_xfer(0xFF); }
#endif

#endif /* SPIRAM_RING_H */
