#ifndef RADIO_UART_H
#define RADIO_UART_H
#include <stdint.h>
#include "radio_uart_config.h"
#define RADIO_LIVE_BAUD 447443UL
#define RADIO_LIVE_BAUD_TEXT "447443"
#define RADIO_LINK_PROFILE_TEXT RADIO_LIVE_BAUD_TEXT "/PCM128"
int16_t RadioUartRead(void);
int16_t RadioUartPeek(void);
uint8_t RadioUartReadBlock(uint8_t *dst,uint8_t capacity);
void RadioUartReset(void);
/* Borrow the RX ring for one SD sector after stopping UART reception. Audio
 * and video interrupts continue; release discards scratch bytes before RX. */
uint8_t *RadioUartBorrowForSd(uint8_t *saved_control);
void RadioUartReleaseFromSd(uint8_t saved_control);
/* Sticky diagnostics: bit 0 software overflow; FE0/DOR0/UPE0 hardware errors. */
extern volatile uint8_t radio_rx_faults;
extern uint16_t radio_rx_peak;
#if defined(RADIO_THROUGHPUT_BENCH) && RADIO_THROUGHPUT_BENCH
uint16_t RadioUartPending(void);
#endif
#endif
