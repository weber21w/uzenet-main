#include <avr/io.h>
#include <stdint.h>
#include <string.h>
#include "un_minimal.h"
#include "un_session.h"

extern uint8_t link_rx_head,tail;
extern void GnUartFlow(UnMinimal *),GnUartFlowBefore(UnMinimal *);
extern uint8_t TestFlowFlags(UnMinimal *,uint8_t);
volatile uint8_t passed;
volatile uint16_t failure,old_missed;
volatile uint32_t cases;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)

/* Exercise the real module trigger with the raster RX hook's release action.
 * The entry client holds PA7 low for 35 ms; a stock beacon arrives inside it.
 * UART reception being disabled must keep that ISR from shortening the pulse. */
static uint8_t enter(uint8_t before,uint8_t beacon){
    UnMinimal serial;UnTrigger trigger;uint8_t entered=0;
    memset(&serial,0,sizeof serial);memset(&trigger,0,sizeof trigger);
    serial.reserve=15;UCSR0B=_BV(TXEN0)|_BV(RXEN0);
    PORTA&=(uint8_t)~_BV(PA7);DDRA&=(uint8_t)~_BV(PA7);
    for(uint16_t now=0;now<181;now++){
        serial.phase=now<110?UM_HIGH:now<145?UM_PULSE:UM_LOW_ACK;
        if(before)GnUartFlowBefore(&serial);else GnUartFlow(&serial);
        if(now==110)DDRA|=_BV(PA7);
        if(now==145)DDRA&=(uint8_t)~_BV(PA7);
        if(now==110+beacon && (UCSR0B&_BV(RXEN0)))
            DDRA&=(uint8_t)~_BV(PA7); /* GAUNTLET_UART_ADVANCE */
        if(now%5==0)entered|=un_trigger_sample(&trigger,!(DDRA&_BV(PA7)),now);
    }
    return entered;
}

int main(void){
    UnMinimal serial;
    for(uint16_t flags=0;flags<256;flags++)for(uint8_t phase=0;phase<8;phase++){
        for(uint8_t free=0;free<32;free++){
            memset(&serial,0,sizeof serial);serial.phase=phase;serial.reserve=15;
            serial.ready=1;link_rx_head=7;tail=(8+free)&31;
            CHECK(TestFlowFlags(&serial,flags)==flags);
            CHECK(UCSR0B==(_BV(TXEN0)|(phase>=UM_LOW_ACK?_BV(RXEN0):0)));
            CHECK(serial.ready==((phase==UM_ENTRY||phase==UM_READY)&&free>16));
            CHECK(serial.phase==phase);++cases;
        }
    }
    for(uint8_t beacon=0;beacon<35;beacon++){
        old_missed+=!enter(1,beacon);CHECK(enter(0,beacon));cases+=2;
    }
    CHECK(old_missed>0);passed=1;test_done();for(;;);
}
