/*
 * coproc_if.h - Clean ATmega644 <-> ESP8266 Coprocessor Adapter Interface.
 *
 * Swap coproc_uart.c when integrating with an external Uzebox ESP8266 coprocessor
 * firmware repo on GitHub. All UzenetTube UI, search, thumbnail, and streaming logic
 * talks exclusively through these functions.
 */
#ifndef COPROC_IF_H
#define COPROC_IF_H

#include <stdint.h>
#include "uzenettube_config.h"

/* Initialize UART0 in Control Mode (115,200 baud default) */
void coproc_init(void);

/* Send a raw binary UzenetTube control frame ([msg_type, len_lo, len_hi, payload...]) */
void coproc_send_raw(const uint8_t *frame, uint16_t len);

/*
 * Wait for and read a binary response frame header [msg_type, len_lo, len_hi].
 * Returns 1 on success, 0 on timeout.
 */
uint8_t coproc_recv_header(uint8_t *msg_type, uint16_t *payload_len, uint16_t timeout_ms);

/* Read exactly `len` payload bytes into `dst` (up to max_dst; excess bytes are drained) */
uint8_t coproc_recv_payload(uint8_t *dst, uint16_t len, uint16_t max_dst);

/*
 * Stream an incoming MSG_THUMB_DATA payload directly into ccc_fg/bg/pat_hi/pat_lo
 * with ZERO intermediate SRAM buffer!
 */
uint8_t coproc_recv_thumb_direct(uint16_t payload_len);

/* Switch UART0 into clock-matched high-speed Stream Burst Mode (e.g. UBRR_1193K) */
void coproc_enter_stream_mode(uint16_t ubrr_val);

/* Return UART0 to Control Mode baud rate (UBRR_115200) after CMD_STOP */
void coproc_exit_stream_mode(void);

/* Non-zero if 3.58 Mbaud turbo mode negotiated cleanly, 0 for 1.79 Mbaud fallback */
uint8_t coproc_is_turbo(void);

/* Send a 2-byte live bitrate update [UCP_UMX_CTRL_RATE, kbps] over Stream 0 */
void coproc_set_stream_rate(uint8_t kbps);

/* Blank-line HSYNC UART RX catch ring (prevents DOR0 overruns at 3.58 Mbaud) */
extern volatile uint8_t g_uart_isr_catch_en;
extern volatile uint8_t g_uart_isr_q[8];
extern volatile uint8_t g_uart_isr_qh;
extern volatile uint8_t g_uart_isr_qt;

#endif /* COPROC_IF_H */
