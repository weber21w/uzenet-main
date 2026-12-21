#include "uart.h"
#include <avr/io.h>
extern volatile uint8_t link_rx_head,link_tx_left,link_tx[];
extern void test_receive(uint8_t value);
volatile uint8_t passed;
volatile uint16_t failure;
volatile uint32_t comparisons;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{++comparisons;if(!(x)){failure=__LINE__;goto done;}}while(0)
int main(void){
    UnMinimal serial={0};serial.phase=UM_READY;serial.reserve=15;
    GnUartInit(30);
    CHECK(UBRR0L==30 && UBRR0H==0);
    for(uint16_t turn=0;turn<512;++turn){
        GnUartFlow(&serial);CHECK((DDRA&128)!=0 && !(PORTA&128));
        for(uint8_t i=0;i<16;++i){
            test_receive((uint8_t)(turn+i));
            CHECK(!(DDRA&128));CHECK(link_rx_head<32);
        }
        /* A full firmware tail leaves too few slots to resume. */
        GnUartFlow(&serial);CHECK(!(DDRA&128));
        for(uint8_t i=0;i<16;++i)CHECK(GnUartRead()==(uint8_t)(turn+i));
    }
    CHECK(um_write(0x7e));CHECK(link_tx_left==1 && link_tx[0]==0x7e);
    CHECK(!um_write(0x7d));CHECK(link_tx[0]==0x7e);
    GnUartStop();CHECK(!UCSR0B && !link_tx_left && !(DDRA&128));
    passed=1;
done:test_done();for(;;);
}
