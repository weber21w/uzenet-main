#include "un_wire.h"
#include <avr/io.h>
/* Link-size probe only: no USART ISR, buffering, clock or scanout integration. */
UnRx parser;
volatile uint8_t source_byte, observed, sink;
void un_put(uint8_t b) { sink=b; }
int main(void) {
    for(;;) {
        uint8_t n=un_receive(&parser,source_byte);
        if(n) {
            observed=parser.data[0];
            un_send(UN_TICK,parser.data+1,n-1);
        }
    }
}
