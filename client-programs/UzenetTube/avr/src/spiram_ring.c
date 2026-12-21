/*
 * spiram_ring.c - 23LC1024 128 KiB SPI RAM driver (124 KiB ring + 4 KiB CCC framebuffer).
 */
#include "spiram_ring.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/interrupt.h>
extern volatile uint16_t g_scanline;

/* Main-loop SPI bus guard: never touch SPI RAM during ISR video window (lines 14..199) */
static inline void spiram_wait_main_safe(void) {
    for (;;) {
        uint8_t sreg = SREG;
        cli();
        uint16_t sl = g_scanline;
        SREG = sreg;
        if (sl < 14u || sl >= 200u) return;
    }
}
#else
static inline void spiram_wait_main_safe(void) { }
#endif

#ifdef __AVR__

static inline void cs_low(void)  { SPIRAM_CS_PORT &= ~(1 << SPIRAM_CS_BIT); }
static inline void cs_high(void) { SPIRAM_CS_PORT |=  (1 << SPIRAM_CS_BIT); }

void spiram_init(void) {
    /* Ensure SD card stays deselected */
    SD_CS_DDR  |= (1 << SD_CS_BIT);
    SD_CS_PORT |= (1 << SD_CS_BIT);

    /* Configure SPI RAM CS (PA4) high */
    SPIRAM_CS_DDR  |= (1 << SPIRAM_CS_BIT);
    SPIRAM_CS_PORT |= (1 << SPIRAM_CS_BIT);

    /* Configure SPI pins: MOSI (PB5), SCK (PB7), SS (PB4) output; MISO (PB6) input */
    DDRB  |= (1 << PB4) | (1 << PB5) | (1 << PB7);
    DDRB  &= ~(1 << PB6);
    PORTB |= (1 << PB4);

    /* SPI Master, Mode 0, F_CPU / 2 (14.318 MHz) */
    SPCR = (1 << SPE) | (1 << MSTR);
    SPSR = (1 << SPI2X);

    /* Put 23LC1024 into Sequential Mode */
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
    spiram_xfer((uint8_t)(addr & 0xFF));
}

void spiram_seq_read_begin(uint32_t addr) {
    addr &= SPIRAM_RAW_MASK;
    (void)SPSR;
    (void)SPDR;
    cs_low();
    spiram_xfer(SPIRAM_CMD_READ);
    spiram_xfer((uint8_t)(addr >> 16));
    spiram_xfer((uint8_t)(addr >> 8));
    spiram_xfer((uint8_t)(addr & 0xFF));
}

void spiram_seq_end(void) {
    cs_high();
    (void)SPSR;
    (void)SPDR;
}

#else
/* Host-side mock 128 KiB SPI RAM for x86 verification */
#include <string.h>

static uint8_t g_host_spiram[SPIRAM_TOTAL_SIZE];
static uint32_t g_host_addr = 0;
static int g_host_mode = 0; /* 1=read, 2=write */

void spiram_init(void) {
    memset(g_host_spiram, 0, sizeof(g_host_spiram));
    g_host_addr = 0;
    g_host_mode = 0;
}

void spiram_seq_write_begin(uint32_t addr) {
    g_host_addr = addr & SPIRAM_RAW_MASK;
    g_host_mode = 2;
}

void spiram_seq_read_begin(uint32_t addr) {
    g_host_addr = addr & SPIRAM_RAW_MASK;
    g_host_mode = 1;
}

void spiram_seq_end(void) {
    g_host_mode = 0;
}

uint8_t spiram_host_xfer(uint8_t b) {
    uint8_t ret = 0xFF;
    if (g_host_mode == 2) {
        g_host_spiram[g_host_addr] = b;
        g_host_addr = (g_host_addr + 1UL) & SPIRAM_RAW_MASK;
    } else if (g_host_mode == 1) {
        ret = g_host_spiram[g_host_addr];
        g_host_addr = (g_host_addr + 1UL) & SPIRAM_RAW_MASK;
    }
    return ret;
}
#endif

void spiram_ring_reset(SpiRamRing *ring) {
    ring->write_head = 0;
    ring->read_tail = 0;
    ring->count = 0;
}

void spiram_raw_read(uint32_t addr, uint8_t *dst, uint16_t len) {
    if (len == 0) return;
    spiram_wait_main_safe();
    spiram_seq_read_begin(addr);
    for (uint16_t i = 0; i < len; i++) {
        dst[i] = spiram_read_byte_fast();
    }
    spiram_seq_end();
}

void spiram_raw_write(uint32_t addr, const uint8_t *src, uint16_t len) {
    if (len == 0) return;
    spiram_wait_main_safe();
    spiram_seq_write_begin(addr);
    for (uint16_t i = 0; i < len; i++) {
        spiram_write_byte_fast(src[i]);
    }
    spiram_seq_end();
}

void spiram_ring_peek(const SpiRamRing *ring, uint8_t *dst, uint16_t len) {
    if (len == 0) return;
    uint32_t rt = ring->read_tail;
    uint32_t first = SPIRAM_SIZE - rt;
    if ((uint32_t)len <= first) {
        spiram_raw_read(rt, dst, len);
    } else {
        uint16_t n1 = (uint16_t)first;
        spiram_raw_read(rt, dst, n1);
        spiram_raw_read(0, dst + n1, (uint16_t)(len - n1));
    }
}

void spiram_ring_read(SpiRamRing *ring, uint8_t *dst, uint16_t len) {
    if (len == 0) return;
    spiram_ring_peek(ring, dst, len);
    ring->read_tail = spiram_ring_advance(ring->read_tail, len);
    ring->count -= len;
}

void spiram_ring_skip(SpiRamRing *ring, uint16_t len) {
    ring->read_tail = spiram_ring_advance(ring->read_tail, len);
    ring->count -= len;
}

uint8_t spiram_ring_read_u8(SpiRamRing *ring) {
    uint8_t v = 0;
    spiram_ring_read(ring, &v, 1);
    return v;
}

uint16_t spiram_ring_read_u16le(SpiRamRing *ring) {
    uint8_t b[2];
    spiram_ring_read(ring, b, 2);
    return (uint16_t)b[0] | ((uint16_t)b[1] << 8);
}
