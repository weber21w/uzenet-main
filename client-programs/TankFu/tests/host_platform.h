/* Host test platform shim for tankfu_net.c (compiled with -DTF_NET_HOST_TEST). */
#ifndef TF_HOST_PLATFORM_H
#define TF_HOST_PLATFORM_H

#include <stdint.h>

extern volatile uint8_t uart_rx_faults;
uint16_t tf_now(void);
void tf_uart_cfg(uint8_t ubrr, uint8_t enable_rxtx);
void tf_esp_reset(void);
uint8_t tf_rx_empty(void);
int16_t tf_rx_read(void);
void tf_flow(void);
uint8_t tf_host_free_bytes(void);
void tf_host_wait_frame(void);

#endif
