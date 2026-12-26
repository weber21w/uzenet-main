/*
 * un_coproc_boot.h — Shared minimal AVR bootstrap header for UzeNet Coprocessor.
 *
 * Implements the unified, Wi-Fi-preserving binary open protocol:
 *   1. Open-drain pin release (PA7 / PD3 Hi-Z, never driving 5V onto 3.3V pins).
 *   2. 3 ms UART BREAK on PD1 (TXD0) to soft-reset ESP8266 UART protocol state
 *      back to 9600 baud idle without dropping Wi-Fi or rebooting the module.
 *   3. One-shot binary COPROC_CMD_PING open (v2) with COPROC_OPEN_FLAG_SHORT_ACK
 *      (3-byte 0xA6 0x81 0x00 reply at 9600 baud to avoid 2-byte ATmega644 RX
 *      FIFO overruns), best-fit arena negotiation (ARENA_RANGE + AUTO_BORROW),
 *      and atomic baud switch.
 *   4. High-speed 3-byte short PING verification to read the full 20-byte
 *      coproc_rsp_pong_t (arena_cap, capabilities, ext_caps) in ~0.13 ms.
 *   5. Safe SREG/cli() bracketing so active video scanlines never corrupt UART
 *      handshake timing, and outer interrupt state is always preserved.
 *   6. Optional pipelined-init helpers (COPROC_FLAG_NO_ACK + single barrier).
 */
#ifndef UN_COPROC_BOOT_H
#define UN_COPROC_BOOT_H

#include <stdint.h>
#include <stddef.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/delay.h>

/* Standard 1-byte Coprocessor boot error codes */
#define UCP_BOOT_OK        0u /* Coprocessor open, baud switched, PONG verified */
#define UCP_BOOT_NO_COPROC 1u /* No response to binary PING open (no ESP / old FW) */
#define UCP_BOOT_ARENA_OOM 2u /* ESP8266 returned COPROC_ERR_ARENA_OOM */
#define UCP_BOOT_BAUD_FAIL 3u /* Short ACK succeeded at 9600, high-speed PONG failed */
#define UCP_BOOT_OLD_FW    4u /* PONG capabilities missing required bits */

/* Standard Uzebox (28.63636 MHz) UART baud presets: (baud, ubrr, u2x) */
#define UCP_BAUD_9600      9600UL,    185u, 0u
#define UCP_BAUD_149K      149148UL,  23u,  1u
#define UCP_BAUD_447K      447443UL,  7u,   1u
#define UCP_BAUD_895K      894886UL,  3u,   1u
#define UCP_BAUD_1790K     1789772UL, 1u,   1u
#define UCP_BAUD_3580K     3579545UL, 0u,   1u

/* Protocol constants (guarded so header works standalone or with uzenet_coproc.h) */
#ifndef COPROC_SYNC_MAGIC
#define COPROC_SYNC_MAGIC            0xA5u
#define COPROC_SYNC_SHORT            0xA6u
#define COPROC_FLAG_NO_ACK           (1u << 0)
#define COPROC_FLAG_NO_CRC           (1u << 2)
#define COPROC_CMD_PING              0x01u
#define COPROC_CMD_SET_BAUD          0x14u
#define COPROC_RSP_PONG              0x81u
#define COPROC_RSP_ERROR             0xFEu
#define COPROC_ERR_ARENA_OOM         0x04u
#define COPROC_OPEN_FLAG_BORROW_NET  (1u << 0)
#define COPROC_OPEN_FLAG_ARENA_RANGE (1u << 1)
#define COPROC_OPEN_FLAG_AUTO_BORROW (1u << 2)
#define COPROC_OPEN_FLAG_SHORT_ACK   (1u << 3)
#define COPROC_OPEN_ARENA_RANGE(min_kb, max_kb) \
    ((uint16_t)(((uint16_t)(min_kb) & 0xFFu) | (((uint16_t)(max_kb) & 0xFFu) << 8)))
#endif

typedef struct {
    uint8_t  proto_version;
    uint8_t  xport_mode;
    uint8_t  active_flags;
    uint8_t  ext_caps;
    uint32_t capabilities;
    uint32_t arena_cap;
    uint32_t arena_used;
    uint16_t max_payload;
    uint16_t max_fb_pixels;
} ucp_boot_pong_t;

/* Strict open-drain release for ESP8266 GPIO0 (PA7) and RST (PD3).
 * Never drive 5V push-pull into 3.3V ESP pins! */
static inline void ucp_boot_release_pins(void) {
    DDRA &= (uint8_t)~_BV(PA7);
    PORTA &= (uint8_t)~_BV(PA7);
    DDRD &= (uint8_t)~_BV(PD3);
    PORTD &= (uint8_t)~_BV(PD3);
}

/* Configure ATmega644 USART0 in polling 8N1 mode and flush RX FIFO. */
static inline void ucp_boot_set_uart(uint16_t ubrr, uint8_t u2x) {
    UCSR0B = 0u;
    UCSR0A = u2x ? (uint8_t)_BV(U2X0) : 0u;
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)(ubrr & 0xFFu);
    UCSR0C = (uint8_t)(_BV(UCSZ01) | _BV(UCSZ00));
    UCSR0B = (uint8_t)(_BV(RXEN0) | _BV(TXEN0));
    while (UCSR0A & _BV(RXC0)) { (void)UDR0; }
}

/* 3 ms UART BREAK on PD1 (TXD0): exits any active ESP8266 UART protocol mode
 * (Coprocessor, Bootloader 6, PA7 session, AT passthrough) and snaps UART0 to
 * 9600 baud idle while preserving Wi-Fi association. */
static inline void ucp_boot_uart_break(void) {
    UCSR0B = 0u;                      /* disconnect USART TX/RX from PD1/PD0 */
    PORTD &= (uint8_t)~_BV(PD1);      /* drive PD1 LOW (UART BREAK) */
    DDRD  |= (uint8_t)_BV(PD1);
    _delay_ms(3);
    PORTD |= (uint8_t)_BV(PD1);       /* return PD1 to idle HIGH */
    _delay_ms(6);                     /* allow ESP8266 worker to snap to 9600 idle */
}

static inline void ucp_boot_tx_u8(uint8_t b) {
    while (!(UCSR0A & _BV(UDRE0))) {}
    UDR0 = b;
}

static inline void ucp_boot_tx_flush(void) {
    while (!(UCSR0A & _BV(TXC0))) {}
    UCSR0A |= _BV(TXC0);
}

/* Wait up to ~timeout_ms milliseconds (polling) for one UART RX byte.
 * Assumes interrupts are disabled (cli()) for deterministic timing. */
static uint8_t ucp_boot_rx_u8(uint8_t *out, uint16_t timeout_ms) {
    while (timeout_ms--) {
        uint16_t inner = 1790u; /* ~1 ms @ 28.63636 MHz (~16 cycles/iter) */
        while (inner--) {
            if (UCSR0A & _BV(RXC0)) {
                *out = UDR0;
                return 1u;
            }
        }
    }
    return 0u;
}

/* CRC-8/MAXIM (poly 0x8C reflected, init 0x00) — exact match to coproc_crc8(). */
static uint8_t ucp_boot_crc8(const uint8_t *data, uint8_t len) {
    uint8_t crc = 0u;
    while (len--) {
        crc ^= *data++;
        for (uint8_t b = 0u; b < 8u; b++) {
            crc = (crc & 1u) ? (uint8_t)((crc >> 1) ^ 0x8Cu) : (uint8_t)(crc >> 1);
        }
    }
    return crc;
}

/* Send a 3-byte short PING (0xA6 0x01 0x00) at the current high baud rate and
 * read the 20-byte coproc_rsp_pong_t reply (0xA6 0x81 20 <payload>). */
static uint8_t ucp_boot_verify_pong_locked(ucp_boot_pong_t *pong_out) {
    for (uint8_t attempt = 0u; attempt < 4u; attempt++) {
        while (UCSR0A & _BV(RXC0)) { (void)UDR0; }
        ucp_boot_tx_u8(COPROC_SYNC_SHORT);
        ucp_boot_tx_u8(COPROC_CMD_PING);
        ucp_boot_tx_u8(0u);

        uint8_t b = 0u;
        uint8_t got = 0u;
        for (uint8_t scan = 0u; scan < 32u; scan++) {
            if (!ucp_boot_rx_u8(&b, 15u)) break;
            if (b == COPROC_SYNC_SHORT) { got = 1u; break; }
        }
        if (!got) continue;
        uint8_t op = 0u, len = 0u;
        if (!ucp_boot_rx_u8(&op, 10u) || !ucp_boot_rx_u8(&len, 10u)) continue;
        if (op != COPROC_RSP_PONG || len != 20u) continue;
        uint8_t raw[20];
        uint8_t ok = 1u;
        for (uint8_t i = 0u; i < 20u; i++) {
            if (!ucp_boot_rx_u8(&raw[i], 10u)) { ok = 0u; break; }
        }
        if (!ok) continue;
        if (pong_out) {
            uint8_t *dst = (uint8_t *)pong_out;
            for (uint8_t i = 0u; i < 20u; i++) dst[i] = raw[i];
        }
        return 1u;
    }
    return 0u;
}

/* Core one-shot binary open helper.
 *  - arena_field: exact byte count (or 0=default, 0xFFFF=64K), OR
 *                 COPROC_OPEN_ARENA_RANGE(min_kb, max_kb) when
 *                 (open_flags & COPROC_OPEN_FLAG_ARENA_RANGE) is set.
 *  - open_flags:  combination of COPROC_OPEN_FLAG_* (SHORT_ACK is always added).
 *  - baud, ubrr, u2x: target baud after open (0, 185, 0 to stay at 9600).
 *  - pong_out:    optional pointer receiving full 20-byte PONG after switch.
 * Returns UCP_BOOT_OK (0) or UCP_BOOT_* error code. */
static uint8_t ucp_boot_open_raw(uint32_t baud, uint16_t ubrr, uint8_t u2x,
                                 uint16_t arena_field, uint8_t open_flags,
                                 ucp_boot_pong_t *pong_out) {
    uint8_t sreg = SREG;
    cli();

    ucp_boot_release_pins();
    ucp_boot_uart_break();
    ucp_boot_set_uart(185u, 0u); /* 9600 baud */

    uint8_t frame[15];
    frame[0]  = COPROC_SYNC_MAGIC;
    frame[1]  = COPROC_CMD_PING;
    frame[2]  = 1u;
    frame[3]  = 0u; /* CRC-8 required by idle binary open sniffer */
    frame[4]  = 8u;
    frame[5]  = 0u;
    frame[6]  = (uint8_t)(baud & 0xFFu);
    frame[7]  = (uint8_t)((baud >> 8) & 0xFFu);
    frame[8]  = (uint8_t)((baud >> 16) & 0xFFu);
    frame[9]  = (uint8_t)((baud >> 24) & 0xFFu);
    frame[10] = (uint8_t)(arena_field & 0xFFu);
    frame[11] = (uint8_t)(arena_field >> 8);
    frame[12] = (uint8_t)(open_flags | COPROC_OPEN_FLAG_SHORT_ACK);
    frame[13] = 0u;
    frame[14] = ucp_boot_crc8(frame, 14u);

    uint8_t rc = UCP_BOOT_NO_COPROC;
    uint8_t used_long_pong = 0u;
    for (uint8_t attempt = 0u; attempt < 3u; attempt++) {
        while (UCSR0A & _BV(RXC0)) { (void)UDR0; }
        for (uint8_t i = 0u; i < 15u; i++) ucp_boot_tx_u8(frame[i]);

        uint8_t b = 0u;
        uint8_t sync = 0u;
        for (uint8_t scan = 0u; scan < 24u; scan++) {
            if (!ucp_boot_rx_u8(&b, 80u)) break;
            if (b == COPROC_SYNC_SHORT || b == COPROC_SYNC_MAGIC) { sync = b; break; }
        }
        if (!sync) continue;

        if (sync == COPROC_SYNC_SHORT) {
            uint8_t op = 0u, len = 0u;
            if (!ucp_boot_rx_u8(&op, 15u) || !ucp_boot_rx_u8(&len, 15u)) continue;
            if (op == COPROC_RSP_PONG && len == 0u) {
                rc = UCP_BOOT_OK;
                break;
            }
            if (op == COPROC_RSP_ERROR && len == 1u) {
                uint8_t err = 0u;
                (void)ucp_boot_rx_u8(&err, 15u);
                rc = (err == COPROC_ERR_ARENA_OOM) ? UCP_BOOT_ARENA_OOM : UCP_BOOT_NO_COPROC;
                break;
            }
        } else {
            /* Compatibility with v1 binary-open hosts (e.g. web emulator WASM)
             * that reply with a full 0xA5 long PONG instead of 3B SHORT_ACK. */
            uint8_t op = 0u, seq = 0u, fl = 0u, lo = 0u, hi = 0u;
            if (!ucp_boot_rx_u8(&op, 15u) || !ucp_boot_rx_u8(&seq, 15u) ||
                !ucp_boot_rx_u8(&fl, 15u) || !ucp_boot_rx_u8(&lo, 15u) ||
                !ucp_boot_rx_u8(&hi, 15u)) continue;
            uint16_t plen = (uint16_t)lo | ((uint16_t)hi << 8);
            uint8_t first_b = 0u;
            uint8_t raw[20];
            uint8_t ok = 1u;
            for (uint16_t i = 0u; i < plen; i++) {
                uint8_t d = 0u;
                if (!ucp_boot_rx_u8(&d, 15u)) { ok = 0u; break; }
                if (i == 0u) first_b = d;
                if (i < 20u) raw[i] = d;
            }
            if (!ok) continue;
            if (!(fl & COPROC_FLAG_NO_CRC)) {
                uint8_t crc = 0u;
                (void)ucp_boot_rx_u8(&crc, 15u);
            }
            if (op == COPROC_RSP_PONG) {
                if (pong_out && plen >= 20u) {
                    uint8_t *dst = (uint8_t *)pong_out;
                    for (uint8_t i = 0u; i < 20u; i++) dst[i] = raw[i];
                }
                used_long_pong = 1u;
                rc = UCP_BOOT_OK;
                break;
            }
            if (op == COPROC_RSP_ERROR) {
                rc = (plen >= 1u && first_b == COPROC_ERR_ARENA_OOM)
                         ? UCP_BOOT_ARENA_OOM : UCP_BOOT_NO_COPROC;
                break;
            }
        }
    }

    if (rc != UCP_BOOT_OK) {
        SREG = sreg;
        return rc;
    }

    if (baud > 0UL) {
        if (used_long_pong) {
            /* v1 binary-open hosts do not switch baud inside PING; send SET_BAUD. */
            uint8_t sb[8] = {
                (uint8_t)(baud & 0xFFu), (uint8_t)((baud >> 8) & 0xFFu),
                (uint8_t)((baud >> 16) & 0xFFu), (uint8_t)((baud >> 24) & 0xFFu),
                0u, 0u, 0u, 0u
            };
            ucp_boot_tx_u8(COPROC_SYNC_MAGIC);
            ucp_boot_tx_u8(COPROC_CMD_SET_BAUD);
            ucp_boot_tx_u8(2u);
            ucp_boot_tx_u8((uint8_t)(COPROC_FLAG_NO_ACK | COPROC_FLAG_NO_CRC));
            ucp_boot_tx_u8(8u);
            ucp_boot_tx_u8(0u);
            for (uint8_t i = 0u; i < 8u; i++) ucp_boot_tx_u8(sb[i]);
            while (!(UCSR0A & _BV(UDRE0))) {}
            _delay_ms(6);
        }
        ucp_boot_set_uart(ubrr, u2x);
        _delay_ms(3); /* clear ESP8266 2 ms shift-register drain + baud switch */
    }

    if (!ucp_boot_verify_pong_locked(pong_out)) {
        SREG = sreg;
        return UCP_BOOT_BAUD_FAIL;
    }

    SREG = sreg;
    return UCP_BOOT_OK;
}

/* Convenience wrapper: best-fit arena range [min_kb..max_kb] in KiB. */
static inline uint8_t ucp_boot_open(uint32_t baud, uint16_t ubrr, uint8_t u2x,
                                    uint8_t min_kb, uint8_t max_kb, uint8_t flags,
                                    ucp_boot_pong_t *pong_out) {
    return ucp_boot_open_raw(baud, ubrr, u2x,
                             COPROC_OPEN_ARENA_RANGE(min_kb, max_kb),
                             (uint8_t)(flags | COPROC_OPEN_FLAG_ARENA_RANGE),
                             pong_out);
}

/* Convenience wrapper: exact arena byte count (0 = default, 0xFFFF = 64 KiB). */
static inline uint8_t ucp_boot_open_exact(uint32_t baud, uint16_t ubrr, uint8_t u2x,
                                          uint16_t arena_bytes, uint8_t flags,
                                          ucp_boot_pong_t *pong_out) {
    return ucp_boot_open_raw(baud, ubrr, u2x, arena_bytes,
                             (uint8_t)(flags & (uint8_t)~COPROC_OPEN_FLAG_ARENA_RANGE),
                             pong_out);
}

/* Pipelined init helper: fire-and-forget 0xA5 NO_ACK | NO_CRC setup packet.
 * Follow a batch of setup commands with ucp_boot_barrier() to confirm all ran. */
static inline void ucp_boot_send_noack(uint8_t opcode, const void *payload, uint16_t len) {
    const uint8_t *p = (const uint8_t *)payload;
    ucp_boot_tx_u8(COPROC_SYNC_MAGIC);
    ucp_boot_tx_u8(opcode);
    ucp_boot_tx_u8(0u);
    ucp_boot_tx_u8((uint8_t)(COPROC_FLAG_NO_ACK | COPROC_FLAG_NO_CRC));
    ucp_boot_tx_u8((uint8_t)(len & 0xFFu));
    ucp_boot_tx_u8((uint8_t)(len >> 8));
    while (len--) ucp_boot_tx_u8(*p++);
}

/* Single barrier after pipelined NO_ACK setup packets (uses short PING/PONG). */
static inline uint8_t ucp_boot_barrier(void) {
    uint8_t sreg = SREG;
    cli();
    uint8_t ok = ucp_boot_verify_pong_locked(NULL);
    SREG = sreg;
    return ok;
}

#endif /* UN_COPROC_BOOT_H */
