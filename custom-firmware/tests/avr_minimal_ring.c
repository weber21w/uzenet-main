/* Exercise the actual size probe's UART adapter on AVR, including every
 * head/tail position. This is a serial ISR/HSYNC producer model, not an
 * emulation of ESP electrical timing or the SFA2 video kernel. */
#ifdef UM_TEST_COMPACT
#include <avr/io.h>
#include "un_uart_avr.h"
#define serial un_uart.serial
#define rx_head un_uart.rx_head
#define rx_tail un_uart.rx_tail
#define tx_head un_uart.tx_head
#define tx_tail un_uart.tx_tail
#define rx_ring un_uart.rx
#define tx_ring un_uart.tx
#define probe_rx um_uart_rx
#define probe_flow um_uart_flow
#else
#define main unused_probe_main
#include "avr_minimal_probe.c"
#undef main
#endif
#include <string.h>
volatile uint16_t failure;
volatile uint32_t comparisons;
volatile uint8_t passed;
__attribute__((noinline,used)) void test_done(void){asm volatile("nop");for(;;);}
#define CHECK(v) do{if(!(v)){failure=__LINE__;test_done();}}while(0)
int main(void){
    for(uint8_t phase=0;phase<8;phase++)for(uint8_t r=0;r<2;r++)
    for(uint8_t h=0;h<32;h++)for(uint8_t t=0;t<32;t++){
        um_start(&serial,0,13,2);serial.phase=phase;serial.ready=r;
        DDRA=0x55|(r?128:0);PORTA=0x37;rx_head=h;rx_tail=t;
        memset((void *)rx_ring,0xaa,sizeof rx_ring);
        uint8_t next=(h+1)&31,free=(t-next-1)&31;
        probe_rx(0x5b);
        CHECK(rx_tail==t && PORTA==0x37 && (DDRA&127)==0x55);
        if(next==t){
            CHECK(serial.phase==UM_FAULT && !serial.ready && !(DDRA&128) && rx_head==h);
            CHECK(rx_ring[h]==0xaa);
        }else{
            CHECK(serial.phase==phase && rx_head==next && rx_ring[h]==0x5b);
            uint8_t ready=(phase==UM_ENTRY || phase==UM_READY)?free>15+(r?0:1):r;
            CHECK(serial.ready==ready && !!(DDRA&128)==ready);
        }
        for(uint8_t i=0;i<32;i++)if(i!=h)CHECK(rx_ring[i]==0xaa);
        comparisons++;
    }
    for(uint8_t h=0;h<sizeof tx_ring;h++)for(uint8_t t=0;t<sizeof tx_ring;t++){
        tx_head=h;tx_tail=t;memset((void *)tx_ring,0xaa,sizeof tx_ring);
        uint8_t next=(h+1)&(sizeof tx_ring-1),accepted=um_write(0x5b);
        CHECK(accepted==(next!=t) && tx_tail==t);
        CHECK(tx_head==(accepted?next:h) && tx_ring[h]==(accepted?0x5b:0xaa));
        for(uint8_t i=0;i<sizeof tx_ring;i++)if(i!=h)CHECK(tx_ring[i]==0xaa);
        comparisons++;
    }
    for(uint8_t h=0;h<32;h++)for(uint8_t t=0;t<32;t++)for(uint8_t r=0;r<2;r++){
        um_start(&serial,0,13,2);serial.phase=UM_READY;serial.ready=r;
        rx_head=h;rx_tail=t;SREG=128;
        probe_flow();CHECK(SREG&128);
        CHECK(serial.ready==(((t-h-1)&31)>15+(r?0:1)));
        SREG=0;probe_flow();CHECK(!(SREG&128));comparisons++;
    }
    /* At 115200 the UART contract reserves 13 trailing ESP bytes + two
     * hardware/ISR bytes. Exactly that entire tail must fit after pause. */
    um_start(&serial,0,13,2);serial.phase=UM_READY;rx_head=rx_tail=0;
    probe_flow();CHECK(serial.ready);
    for(uint8_t i=0;i<16;i++)probe_rx(i);
    CHECK(!serial.ready && serial.phase==UM_READY);
    for(uint8_t i=0;i<15;i++)probe_rx(i);
    CHECK(serial.phase==UM_READY && ((rx_tail-rx_head-1)&31)==0);
    probe_rx(0);CHECK(serial.phase==UM_FAULT && !serial.ready && !(DDRA&128));
    passed=1;test_done();
}
