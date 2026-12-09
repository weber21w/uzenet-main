#ifndef UN_SERIAL_H
#define UN_SERIAL_H
#include "un_wire.h"
/* Optional nonblocking AVR transport. UART rings/ISR stay board-owned.
 * The producer must call un_serial_flow after admitting each RX byte, and
 * foreground flow updates must be serialized with that producer (see example).
 * reserve = advertised wire tail + bytes already in hardware/ISR at PAUSE.
 * A receive ring needs strictly more usable bytes than reserve+1.
 */
enum {US_IDLE,US_HIGH,US_PULSE,US_ACK_LOW,US_ACK_HIGH,US_ENTERED,US_FLOW,US_READY,US_FAULT};
enum {US_TIMEOUT=1,US_BAD_ENTRY,US_BAD_FLOW,US_RX_OVERFLOW,US_RESTARTED};
typedef struct {
    UnRx rx;
    const uint8_t *tx_data;
    uint16_t started,since;
    volatile uint8_t phase,ready;
    uint8_t error,capabilities,wire_tail,reserve,request;
    uint8_t tx_phase,tx_type,tx_length,tx_pos,tx_crc,tx_escape;
} UnSerial;
/* Board hooks. Drive low is open drain; zero releases with no AVR pull-up.
 * write returns 1 only if the byte was queued, otherwise zero immediately.
 * These hooks must never spin waiting for UART space or a pin transition. */
void un_serial_drive(uint8_t low);
uint8_t un_serial_pin_high(void);
uint8_t un_serial_write(uint8_t byte);
void un_serial_start(UnSerial *s,uint16_t now_ms,uint8_t wire_tail,uint8_t hardware_reserve);
void un_serial_abort(UnSerial *s,uint8_t error);
/* Poll at <=20 ms during entry so both ESP ACK edges can be observed.
 * Consumes no UART bytes; feed bytes using un_serial_byte separately.
 * TX work is bounded by budget accepted bytes, including escape prefixes. */
void un_serial_poll(UnSerial *s,uint16_t now_ms,uint8_t tx_budget);
void un_serial_flow(UnSerial *s,uint8_t rx_free);
/* Returns type+payload length; consume s->rx before feeding another byte.
 * Entry and FLOW_INFO are validated internally, not returned to the game. */
uint8_t un_serial_byte(UnSerial *s,uint8_t byte);
/* One request outstanding. Borrowed payload must stay alive and unchanged
 * through response validation and any retries, not merely through TX.
 * This layer never guesses game-frame, OOB-ID or reply-field correspondence. */
uint8_t un_serial_request(UnSerial *s,uint8_t type,const uint8_t *p,uint8_t n);
uint8_t un_serial_retry(UnSerial *s);
/* Call only after validating the reply's type, length, frame/message ID and
 * fields against the outstanding request. Stale duplicate replies are ignored. */
/* Returns zero while an identical retry is still being encoded. Keep the
 * payload unchanged and call again after tx_phase becomes zero. */
uint8_t un_serial_complete(UnSerial *s);
#endif
