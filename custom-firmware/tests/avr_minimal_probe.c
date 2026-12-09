/* Link-size probe with real PA7 instructions and a bounded RX/TX ring adapter.
 * Not a complete Uzebox ROM: the video kernel owns its interrupt scheduling.
 * The RX hook models where a board's existing UART ISR/HSYNC reader calls in.
 * No UART register initialization, timer ISR or game networking is supplied. */
#include <avr/io.h>
#include <avr/interrupt.h>
#include "un_minimal.h"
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
UnMinimal serial;
volatile uint8_t rx_head,rx_tail,tx_head,tx_tail;
volatile uint8_t rx_ring[PROBE_RX_SIZE],tx_ring[TX_SIZE];
volatile uint16_t now_ms;
volatile uint8_t received_byte,operation,sink;
uint8_t request_payload[26];
void un_put(uint8_t b){sink=b;} /* blocking codec unused; section GC removes it */
void um_drive(uint8_t low){if(low)UnPa7Assert();else UnPa7Release();}
uint8_t um_pin(void){return UnPa7IsHigh();}
uint8_t um_write(uint8_t b){
    uint8_t head=tx_head,next=(head+1)&(TX_SIZE-1);if(next==tx_tail)return 0;
    tx_ring[head]=b;tx_head=next;return 1;
}
static uint8_t free_rx(void){return (rx_tail-rx_head-1)&(PROBE_RX_SIZE-1);}
/* Called in the RX producer's serialized context, once per actual byte.
 * Do not silently overwrite: a producer overrun ends the custom session. */
__attribute__((noinline)) void probe_rx(uint8_t b){
    /* The producer is serialized with the consumer's readiness decision;
     * neither index can change inside this ISR/HSYNC invocation. */
    uint8_t head=rx_head,tail=rx_tail,next=(head+1)&(PROBE_RX_SIZE-1);
    if(next==tail){um_abort(&serial);return;}
    rx_ring[head]=b;rx_head=next;
    um_flow(&serial,(tail-next-1)&(PROBE_RX_SIZE-1));
}
/* Serialize just the readiness/free-space decision with the RX producer.
 * Otherwise an RX interrupt could pause between the free-space check and
 * foreground resuming PA7, defeating the reserved tail. No waiting inside. */
__attribute__((noinline)) void probe_flow(void){
    uint8_t saved=SREG;cli();um_flow(&serial,free_rx());SREG=saved;
}
int main(void){
    um_start(&serial,now_ms,UN_PA7_RX_TAIL_RESERVE(PROBE_BAUD_UPPER),2);
    for(;;){
        um_poll(&serial,now_ms,4);probe_flow();
        uint8_t tail=rx_tail;
        if(rx_head!=tail){
            uint8_t b=rx_ring[tail];rx_tail=(tail+1)&(PROBE_RX_SIZE-1);
            sink=um_byte(&serial,b); /* real caller validates reply fields */
        }
        /* Synthetic hooks retain all client paths in the size measurement. */
        switch(operation){
        case 1:probe_rx(received_byte);break;
        case 2:tail=tx_tail;if(tail!=tx_head){sink=tx_ring[tail];tx_tail=(tail+1)&(TX_SIZE-1);}break;
        case 3:
            request_payload[2]=received_byte;
            sink=um_request(&serial,request_payload,sink&31);
            break;
        case 4:sink=um_retry(&serial);break;

        default:break;
        }
    }
}
