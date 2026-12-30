/*
 * uart_burst.c - Direct UDR0 -> SPDR VBLANK burst receiver with CRC-16/CCITT verification.
 *
 * At 1,193,182 baud (UBRR0=2, U2X0=1), 1 UART byte arrives every 240 AVR cycles.
 * A sequential SPI RAM write takes 18 cycles and a table-based CRC-16 update takes ~14 cycles,
 * leaving >200 cycles of margin per byte while requiring ZERO internal SRAM staging buffer.
 */
#include "uart_burst.h"
#include "uzenettube_config.h"

#ifdef __AVR__
#include <avr/io.h>
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_word(addr) (*(const uint16_t *)(addr))
#endif

/* 16-entry nibble CRC-16/CCITT-FALSE LUT (32 bytes Flash, ~18 cycles/byte) */
static const uint16_t CRC16_NIBBLE_LUT[16] PROGMEM = {
    0x0000, 0x1021, 0x2042, 0x3063, 0x4084, 0x50A5, 0x60C6, 0x70E7,
    0x8108, 0x9129, 0xA14A, 0xB16B, 0xC18C, 0xD1AD, 0xE1CE, 0xF1EF
};

uint16_t crc16_ccitt_update(uint16_t crc, uint8_t byte) {
    uint8_t idx = (uint8_t)((crc >> 12) ^ (byte >> 4));
    crc = (uint16_t)((crc << 4) ^ pgm_read_word(&CRC16_NIBBLE_LUT[idx]));
    idx = (uint8_t)((crc >> 12) ^ (byte & 0x0F));
    crc = (uint16_t)((crc << 4) ^ pgm_read_word(&CRC16_NIBBLE_LUT[idx]));
    return crc;
}

void uart_burst_reset(UartBurstState *st) {
    st->expected_seq = 0;
    st->need_retry = 0;
    st->holding = 0;
    st->retries_total = 0;
    st->bursts_ok = 0;
}

#ifdef __AVR__

void uart_burst_init(uint16_t ubrr_val) {
    UBRR0H = (uint8_t)(ubrr_val >> 8);
    UBRR0L = (uint8_t)(ubrr_val & 0xFF);
    UCSR0A = (1 << U2X0);
    UCSR0B = (1 << RXEN0) | (1 << TXEN0);
    UCSR0C = (1 << UCSZ01) | (1 << UCSZ00); /* 8N1 */
}

static inline void uart_tx_byte(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
}

/* Blocking RX with cycle timeout (~2 ms max wait for ESP response start) */
static inline uint8_t uart_rx_byte_timeout(uint8_t *out, uint16_t timeout_iters) {
    while (!(UCSR0A & (1 << RXC0))) {
        if (--timeout_iters == 0) return 0;
    }
    *out = UDR0;
    return 1;
}

static inline void uart_flush_rx(void) {
    uint8_t dummy;
    while (UCSR0A & (1 << RXC0)) {
        dummy = UDR0;
        (void)dummy;
    }
}

#ifndef COPROC_BACKEND_UZENET
uint16_t uart_burst_vblank_poll(
    UartBurstState *st,
    SpiRamRing *ring,
    uint8_t requested_cmd
) {
    /* Hysteresis watermark check */
    if (ring->count >= SPIRAM_HIGH_WATERMARK) {
        st->holding = 1;
    } else if (ring->count <= SPIRAM_PREBUFFER_READY) {
        st->holding = 0;
    }

    uint8_t cmd = requested_cmd;
    if (st->need_retry) {
        cmd = CMD_RETRY;
    } else if (st->holding && (cmd == CMD_BURST_512 || cmd == CMD_BURST_640 || cmd == CMD_BURST_1536)) {
        cmd = CMD_HOLD;
    }

    uart_flush_rx();
    uart_tx_byte(cmd);

    if (cmd != CMD_BURST_512 && cmd != CMD_BURST_640 && cmd != CMD_BURST_1536 && cmd != CMD_RETRY) {
        return 0;
    }

    /* Receive 4-byte burst header: [0xA5, seq, len_lo, len_hi] */
    uint8_t hdr[4];
    if (!uart_rx_byte_timeout(&hdr[0], 6000)) {
        return 0; /* ESP has nothing ready or timed out */
    }
    if (hdr[0] != BURST_MAGIC) {
        st->need_retry = 1;
        st->retries_total++;
        return 0;
    }
    for (uint8_t i = 1; i < 4; i++) {
        if (!uart_rx_byte_timeout(&hdr[i], 2000)) {
            st->need_retry = 1;
            st->retries_total++;
            return 0;
        }
    }

    uint8_t  seq = hdr[1];
    uint16_t len = (uint16_t)hdr[2] | ((uint16_t)hdr[3] << 8);

    /* Guard against corrupt length exceeding remaining SPI RAM space or max burst */
    uint32_t free_space = SPIRAM_SIZE - ring->count;
    if (len > 1536 || (uint32_t)len > free_space) {
        st->need_retry = 1;
        st->retries_total++;
        return 0;
    }

    uint16_t crc = 0xFFFF;
    crc = crc16_ccitt_update(crc, hdr[0]);
    crc = crc16_ccitt_update(crc, hdr[1]);
    crc = crc16_ccitt_update(crc, hdr[2]);
    crc = crc16_ccitt_update(crc, hdr[3]);

    /* Stream payload directly from UDR0 -> 23LC1024 SPI RAM (zero SRAM staging buffer!) */
    if (len > 0) {
        spiram_seq_write_begin(ring->write_head);
        for (uint16_t i = 0; i < len; i++) {
            uint8_t b;
            if (!uart_rx_byte_timeout(&b, 1500)) {
                spiram_seq_end();
                st->need_retry = 1;
                st->retries_total++;
                return 0;
            }
            spiram_write_byte_fast(b);
            crc = crc16_ccitt_update(crc, b);
        }
        spiram_seq_end();
    }

    /* Receive 2-byte little-endian CRC-16 */
    uint8_t crc_lo, crc_hi;
    if (!uart_rx_byte_timeout(&crc_lo, 1500) || !uart_rx_byte_timeout(&crc_hi, 1500)) {
        st->need_retry = 1;
        st->retries_total++;
        return 0;
    }
    uint16_t rx_crc = (uint16_t)crc_lo | ((uint16_t)crc_hi << 8);

    if (rx_crc != crc || (!st->need_retry && seq != st->expected_seq)) {
        /* Discard uncommitted bytes simply by NOT advancing ring->write_head */
        st->need_retry = 1;
        st->retries_total++;
        return 0;
    }

    /* Commit burst into SPI RAM ring buffer */
    ring->write_head = (ring->write_head + len) & SPIRAM_ADDR_MASK;
    ring->count += len;
    st->expected_seq = (uint8_t)(seq + 1);
    st->need_retry = 0;
    st->bursts_ok++;
    return len;
}
#endif /* !COPROC_BACKEND_UZENET */

#else
void uart_burst_init(uint16_t ubrr_val) { (void)ubrr_val; }
uint16_t uart_burst_vblank_poll(UartBurstState *st, SpiRamRing *ring, uint8_t requested_cmd) {
    (void)st; (void)ring; (void)requested_cmd;
    return 0;
}
#endif
