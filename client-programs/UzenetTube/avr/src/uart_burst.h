/*
 * uart_burst.h - High-speed AVR-paced VBLANK UART -> SPI RAM burst receiver with CRC-16 retry.
 */
#ifndef UART_BURST_H
#define UART_BURST_H

#include <stdint.h>
#include "spiram_ring.h"

typedef struct {
    uint8_t  expected_seq;
    uint8_t  need_retry;
    uint8_t  holding;
    uint16_t retries_total;
    uint16_t bursts_ok;
} UartBurstState;

void uart_burst_init(uint16_t ubrr_val);
void uart_burst_reset(UartBurstState *st);

/* Update running CRC-16/CCITT-FALSE with one byte (fast nibble-free bit loop or table) */
uint16_t crc16_ccitt_update(uint16_t crc, uint8_t byte);

/*
 * Perform one VBLANK UART burst:
 *   1. Sends 1-byte command (CMD_HOLD, CMD_BURST_512/640/1536, or CMD_RETRY)
 *   2. Streams incoming payload bytes directly from UDR0 -> 23LC1024 SPI RAM
 *   3. Verifies CRC-16; commits ring->write_head only on match (sets need_retry on mismatch)
 *
 * Returns bytes committed (0 if held, empty, timeout, or CRC error).
 */
uint16_t uart_burst_vblank_poll(
    UartBurstState *st,
    SpiRamRing *ring,
    uint8_t requested_cmd
);

/* Flush active-video caught SRAM bytes to SPI RAM at start of bottom VBLANK (line 192) */
uint16_t uart_burst_flush_catch(SpiRamRing *ring);

/* Top-blanking (lines 9..39) second UART burst + active-video SRAM catch trigger */
uint16_t uart_burst_top_blank_poll(
    UartBurstState *st,
    SpiRamRing *ring,
    uint8_t requested_cmd
);

#endif /* UART_BURST_H */
