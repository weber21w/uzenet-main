#ifndef UN_PA7_H
#define UN_PA7_H
#include <avr/io.h>
#include "../include/un_flow.h"
/* PA7 directly connected to GPIO0. Requires ESP-side 3.3 V pull-up.
 * Only bit 7 changes; interrupts and the rest of PORTA remain untouched. */
static inline void UnPa7Release(void) {
    __asm__ __volatile__("cbi %0,7\n\tcbi %1,7" ::
        "I" (_SFR_IO_ADDR(DDRA)), "I" (_SFR_IO_ADDR(PORTA)) : "memory");
}
static inline void UnPa7Assert(void) {
    __asm__ __volatile__("cbi %0,7\n\tsbi %1,7" ::
        "I" (_SFR_IO_ADDR(PORTA)), "I" (_SFR_IO_ADDR(DDRA)) : "memory");
}
static inline unsigned char UnPa7IsHigh(void) {return (PINA & _BV(PA7))!=0;}
/* Only after observing BOTH edges of the ESP ACK pulse: */
static inline void UnPa7Ready(void) {UnPa7Assert();}
static inline void UnPa7Pause(void) {UnPa7Release();}
/* After normal ESP boot: release, allow 100 ms high, assert for ~33 ms using
 * existing video ticks, release. Observe ESP ACK low (at least 40 ms), then
 * high. Only then assert Ready and await framed UN_ENTERED with capability
 * 0x20. Keep receiving after Pause: reserve UN_PA7_RX_TAIL_RESERVE(baud)
 * more encoded bytes, using the actual ESP baud or its upper bound. This
 * constant expression needs no runtime AVR calculation. FLOW_INFO v2
 * reports the same session bound; it applies even to the initial ENTERED.
 * Also budget bytes ALREADY in the AVR UART/FIFO or pending receive ISR.
 * No deadline is promised for the tail: keep that reserve until resuming.
 * A timeout must leave PA7 released; never reset while low. After ACK,
 * pulses mean readiness only: recovery uses PD3 reset with PA7 released.
 * Call Release early after kernel initialization to disable the AVR pull-up.
 * EXIT commits to ordinary unpaced AT/TCP reception after its reply. */
#endif
