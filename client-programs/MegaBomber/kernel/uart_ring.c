#include <avr/io.h>
#include <stdint.h>
#include "defines.h"
#include "uart_ring.h"

#if UART
#ifndef UART_BAUD_RATE
#define UART_BAUD_RATE 9600UL
#endif

/* Power-of-two rings.  Head is written by the scanline mixer for RX and by
 * foreground code for TX; the opposite endpoint owns each tail. */
#ifdef MB_RESIDENT_PROTOTYPE
#define MB_UART_STORAGE extern
#else
#define MB_UART_STORAGE
#endif
MB_UART_STORAGE volatile uint8_t uart_rx_buf[UART_RX_BUFFER_SIZE];
MB_UART_STORAGE volatile uint8_t uart_rx_head;
MB_UART_STORAGE volatile uint8_t uart_rx_tail;
MB_UART_STORAGE volatile uint8_t uart_tx_buf[UART_TX_BUFFER_SIZE];
MB_UART_STORAGE volatile uint8_t uart_tx_head;
MB_UART_STORAGE volatile uint8_t uart_tx_tail;

#if defined(MB_RESIDENT_PROTOTYPE) && MB_NET_TEST
#define MB_UART_SERVICE __attribute__((section(".mbresident.uart"),noinline))
#else
#define MB_UART_SERVICE
#endif
MB_UART_SERVICE void UartInit(void){
    uart_rx_head=0;
    uart_rx_tail=0;
    uart_tx_head=0;
    uart_tx_tail=0;

    /* Double-speed mode is substantially closer to 115200 at 28.63636 MHz
     * and remains accurate for the normal lower UzeNet rates as well. */
    UCSR0B=0;
    UCSR0A=(1<<U2X0);
    {
        const uint16_t ubrr=(uint16_t)(((F_CPU + (UART_BAUD_RATE*4UL)) /
                                        (UART_BAUD_RATE*8UL))-1UL);
        UBRR0H=(uint8_t)(ubrr>>8);
        UBRR0L=(uint8_t)ubrr;
    }
    UCSR0C=(1<<UCSZ01)|(1<<UCSZ00); /* asynchronous 8N1 */
    UCSR0B=(1<<RXEN0)|(1<<TXEN0);   /* scanline polling; no USART IRQs */
}

MB_UART_SERVICE uint8_t UartUnreadCount(void){
#ifdef MEGABOMBER_COPROC
    while(UCSR0A & _BV(RXC0)){
        uint8_t h=uart_rx_head;
        uart_rx_buf[h&(UART_RX_BUFFER_SIZE-1U)]=UDR0;
        uart_rx_head=(uint8_t)(h+1U);
    }
#endif
    uint8_t head=uart_rx_head;
    uint8_t tail=uart_rx_tail;
    uint8_t count=(uint8_t)(head-tail);
    /* RX sampling never blocks HSync. If the foreground failed to drain the
     * ring in time, retain the newest full physical buffer instead of letting
     * an exact wrap masquerade as empty. */
    if(count>UART_RX_BUFFER_SIZE){
        tail=(uint8_t)(head-UART_RX_BUFFER_SIZE);
        uart_rx_tail=tail;
        count=UART_RX_BUFFER_SIZE;
    }
    return count;
}

MB_UART_SERVICE uint8_t UartReadChar(void){
    uint8_t tail;
    uint8_t value;
    if(!UartUnreadCount()) return 0;
    tail=uart_rx_tail;
    value=uart_rx_buf[tail&(UART_RX_BUFFER_SIZE-1U)];
    uart_rx_tail=(uint8_t)(tail+1U);
    return value;
}

uint8_t UartTxFree(void){
    uint8_t used=(uint8_t)(uart_tx_head-uart_tx_tail);
    if(used>=UART_TX_BUFFER_SIZE) return 0;
    return (uint8_t)(UART_TX_BUFFER_SIZE-used);
}

MB_UART_SERVICE uint8_t UartWriteChar(uint8_t value){
#ifdef MEGABOMBER_COPROC
    if(!(UCSR0A & _BV(UDRE0))) return 0;
    UDR0=value;
    return 1;
#else
    uint8_t head=uart_tx_head;
    if((uint8_t)(head-uart_tx_tail)>=UART_TX_BUFFER_SIZE) return 0;
    uart_tx_buf[head&(UART_RX_BUFFER_SIZE?UART_TX_BUFFER_SIZE-1U:0)]=value;
    uart_tx_head=(uint8_t)(head+1U);
    return 1;
#endif
}
#endif
