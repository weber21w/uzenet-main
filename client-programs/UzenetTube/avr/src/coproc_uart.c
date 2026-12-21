/*
 * coproc_uart.c - Default UART0 passthrough implementation of coproc_if.h.
 *
 * Assumes the ESP8266 coprocessor forwards binary control frames verbatim over UART0
 * in Control Mode (115,200 baud) and switches to high-speed Stream Burst Mode when
 * requested. Replace this single file to adapt to any custom coprocessor framing!
 */
#include "coproc_if.h"
#include "uart_burst.h"
#include "stream_decoder.h"

#ifdef __AVR__
#include <avr/io.h>

static inline void tx_u8(uint8_t b) {
    while (!(UCSR0A & (1 << UDRE0))) { }
    UDR0 = b;
}

static uint8_t rx_u8_timeout(uint8_t *out, uint16_t timeout_ms) {
    /* ~3500 inner loop iterations per ms at 28.636 MHz */
    while (timeout_ms--) {
        uint16_t inner = 3500;
        while (inner--) {
            if (UCSR0A & (1 << RXC0)) {
                *out = UDR0;
                return 1;
            }
        }
    }
    return 0;
}

void coproc_init(void) {
    uart_burst_init(UBRR_115200);
}

void coproc_send_raw(const uint8_t *frame, uint16_t len) {
    for (uint16_t i = 0; i < len; i++) {
        tx_u8(frame[i]);
    }
}

uint8_t coproc_recv_header(uint8_t *msg_type, uint16_t *payload_len, uint16_t timeout_ms) {
    uint8_t b0, b1, b2;
    if (!rx_u8_timeout(&b0, timeout_ms)) return 0;
    if (!rx_u8_timeout(&b1, 200)) return 0;
    if (!rx_u8_timeout(&b2, 200)) return 0;
    *msg_type = b0;
    *payload_len = (uint16_t)b1 | ((uint16_t)b2 << 8);
    return 1;
}

uint8_t coproc_recv_payload(uint8_t *dst, uint16_t len, uint16_t max_dst) {
    for (uint16_t i = 0; i < len; i++) {
        uint8_t b;
        if (!rx_u8_timeout(&b, 200)) return 0;
        if (dst && i < max_dst) dst[i] = b;
    }
    return 1;
}

uint8_t coproc_recv_thumb_direct(uint16_t payload_len) {
    if (payload_len < 2) {
        return coproc_recv_payload(0, payload_len, 0);
    }
    uint8_t o_lo, o_hi;
    if (!rx_u8_timeout(&o_lo, 200) || !rx_u8_timeout(&o_hi, 200)) return 0;
    uint16_t off = (uint16_t)o_lo | ((uint16_t)o_hi << 8);
    uint16_t rem = (uint16_t)(payload_len - 2);

    for (uint16_t i = 0; i < rem; i++) {
        uint8_t b;
        if (!rx_u8_timeout(&b, 200)) return 0;
        uint16_t pos = (uint16_t)(off + i);
        if (pos < NUM_BLOCKS) {
            ccc_fg[pos] = b;
        } else if (pos < 2 * NUM_BLOCKS) {
            ccc_bg[pos - NUM_BLOCKS] = b;
        } else if (pos < 3 * NUM_BLOCKS) {
            ccc_pat_hi[pos - 2 * NUM_BLOCKS] = b;
        } else if (pos < KEYFRAME_BYTES) {
            ccc_pat_lo[pos - 3 * NUM_BLOCKS] = b;
        }
    }
    return 1;
}

void coproc_enter_stream_mode(uint16_t ubrr_val) {
    /* Wait for TX complete before switching baud divisor */
    while (!(UCSR0A & (1 << TXC0))) { }
    uart_burst_init(ubrr_val);
}

void coproc_exit_stream_mode(void) {
    while (!(UCSR0A & (1 << TXC0))) { }
    uart_burst_init(UBRR_115200);
}

#else
void coproc_init(void) { }
void coproc_send_raw(const uint8_t *frame, uint16_t len) { (void)frame; (void)len; }
uint8_t coproc_recv_header(uint8_t *msg_type, uint16_t *payload_len, uint16_t timeout_ms) {
    (void)msg_type; (void)payload_len; (void)timeout_ms; return 0;
}
uint8_t coproc_recv_payload(uint8_t *dst, uint16_t len, uint16_t max_dst) {
    (void)dst; (void)len; (void)max_dst; return 0;
}
uint8_t coproc_recv_thumb_direct(uint16_t payload_len) { (void)payload_len; return 0; }
void coproc_enter_stream_mode(uint16_t ubrr_val) { (void)ubrr_val; }
void coproc_exit_stream_mode(void) { }
#endif
uint8_t coproc_is_turbo(void) { return 0; }
void coproc_set_stream_rate(uint8_t kbps) { (void)kbps; }
volatile uint8_t g_uart_isr_catch_en = 0;
volatile uint8_t g_uart_isr_q[8];
volatile uint8_t g_uart_isr_qh = 0;
volatile uint8_t g_uart_isr_qt = 0;
