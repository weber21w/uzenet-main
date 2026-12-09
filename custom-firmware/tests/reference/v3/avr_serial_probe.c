/* Link-size probe with real PA7 instructions and a bounded RX/TX ring adapter.
 * Not a complete Uzebox ROM: the video kernel owns its interrupt scheduling.
 * The RX hook models where a board's existing UART ISR/HSYNC reader calls in.
 * No UART register initialization, timer ISR or game networking is supplied. */
#include <avr/io.h>
#include <avr/interrupt.h>
#include "un_serial.h"
#include "un_pa7.h"
#ifndef PROBE_RX_SIZE
#define PROBE_RX_SIZE 32
#endif
#ifndef PROBE_BAUD_UPPER
#define PROBE_BAUD_UPPER 116000UL
#endif
#if (PROBE_RX_SIZE & (PROBE_RX_SIZE-1)) || PROBE_RX_SIZE <= UN_PA7_RX_TAIL_RESERVE(PROBE_BAUD_UPPER)+4
#error RX ring must be a power of two with room for wire tail, two hardware bytes and resume hysteresis
#endif
#define TX_SIZE 16
UnSerial serial;
volatile uint8_t rx_head,rx_tail,tx_head,tx_tail;
volatile uint8_t rx_ring[PROBE_RX_SIZE],tx_ring[TX_SIZE];
volatile uint16_t now_ms;
volatile uint8_t received_byte,operation,sink;
#ifdef US_PROBE_GENERIC
uint8_t request_payload[24];
#else
uint8_t request_payload[5];
#endif
void un_put(uint8_t b){sink=b;} /* blocking codec unused; section GC removes it */
void un_serial_drive(uint8_t low){if(low)UnPa7Assert();else UnPa7Release();}
uint8_t un_serial_pin_high(void){return UnPa7IsHigh();}
uint8_t un_serial_write(uint8_t b){
    uint8_t next=(tx_head+1)&(TX_SIZE-1);if(next==tx_tail)return 0;
    tx_ring[tx_head]=b;tx_head=next;return 1;
}
static uint8_t free_rx(void){return (rx_tail-rx_head-1)&(PROBE_RX_SIZE-1);}
/* Called in the RX producer's serialized context, once per actual byte.
 * Do not silently overwrite: a producer overrun ends the custom session. */
__attribute__((noinline)) void probe_rx(uint8_t b){
    uint8_t next=(rx_head+1)&(PROBE_RX_SIZE-1);
    if(next==rx_tail){un_serial_abort(&serial,US_RX_OVERFLOW);return;}
    rx_ring[rx_head]=b;rx_head=next;un_serial_flow(&serial,free_rx());
}
/* Serialize just the readiness/free-space decision with the RX producer.
 * Otherwise an RX interrupt could pause between the free-space check and
 * foreground resuming PA7, defeating the reserved tail. No waiting inside. */
__attribute__((noinline)) void probe_flow(void){
    uint8_t saved=SREG;cli();un_serial_flow(&serial,free_rx());SREG=saved;
}
int main(void){
    un_serial_start(&serial,now_ms,UN_PA7_RX_TAIL_RESERVE(PROBE_BAUD_UPPER),2);
    for(;;){
        un_serial_poll(&serial,now_ms,4);probe_flow();
        if(rx_head!=rx_tail){
            uint8_t b=rx_ring[rx_tail];rx_tail=(rx_tail+1)&(PROBE_RX_SIZE-1);
            sink=un_serial_byte(&serial,b); /* real caller validates reply fields */
        }
        /* Synthetic hooks retain all client paths in the size measurement. */
        switch(operation){
        case 1:probe_rx(received_byte);break;
        case 2:if(tx_tail!=tx_head){sink=tx_ring[tx_tail];tx_tail=(tx_tail+1)&(TX_SIZE-1);}break;
        case 3:
#ifdef US_PROBE_GENERIC
            sink=un_serial_request(&serial,received_byte,request_payload,sink&31);
#else
            sink=un_serial_request(&serial,UN_TICK,request_payload,5);
#endif
            break;
        case 4:sink=un_serial_retry(&serial);break;
        case 5:sink=un_serial_complete(&serial);break;
        default:break;
        }
    }
}
