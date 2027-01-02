#ifndef QBERT_UZEBOX_PLATFORM_H
#define QBERT_UZEBOX_PLATFORM_H
#include <stdint.h>
#include <avr/pgmspace.h>
typedef uint8_t u8; typedef int8_t s8; typedef uint16_t u16;
typedef int16_t s16; typedef uint32_t u32; typedef int32_t s32;
#define BTN_B 1
#define BTN_Y 2
#define BTN_SELECT 4
#define BTN_START 8
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_LEFT 64
#define BTN_RIGHT 128
#define BTN_A 256
#define UART_RX_BUFFER_SIZE 256
#define UART_TX_BUFFER_SIZE 64
#define uart_rx_head g_uart_rx_head
#define uart_rx_tail g_uart_rx_tail
extern volatile u8 g_uart_rx_head;
extern volatile u8 g_uart_rx_tail;
extern u8 g_uart_rx_buf[256];
void WaitVsync(u8 n);
u16 GetVsyncCounter(void);
u16 ReadJoypad(u8 player);
void QbertHardwareInit(void);
void QbertUartPoll(void);
void QbertUartSettle(void);
void QbertUartQueue(u8 byte);
extern volatile u8 g_uart_tx_head,g_uart_tx_tail;
void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
u8 UartSendChar(u8 b);
s16 UartReadChar(void);
#endif
