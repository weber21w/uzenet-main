/* Compile/run the real (non-JNB_HOST_TEST) JnbLink UART path against a tiny
 * fake of the stock Uzebox buffered UART API. This catches accidental returns
 * to direct UDR access even without avr-gcc in the recovery environment. */
#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>

#define JNB_LINK_CABLE 1
#define JNB_LINK_ROLE 0
#ifndef F_CPU
#define F_CPU 28636360UL
#endif

#include "stubs/uzebox.h"

#define _BV(x) ((u8)(1u << (x)))
#define PD3 3
#define RXEN0 4
#define TXEN0 3
#define UCSZ01 2
#define UCSZ00 1

u8 PORTD, DDRD, UBRR0H, UBRR0L, UCSR0A, UCSR0B, UCSR0C;
static u8 rx_init_count, tx_init_count;
static s16 fake_rx = -1;
static s8 fake_tx_result = 0;
static u8 fake_tx_value;
static u16 fake_tx_count;

void InitUartRxBuffer(void){ ++rx_init_count; }
void InitUartTxBuffer(void){ ++tx_init_count; }
s8 UartSendChar(u8 data){
    if(fake_tx_result < 0) return -1;
    fake_tx_value = data;
    ++fake_tx_count;
    return 0;
}
s16 UartReadChar(void){ s16 v=fake_rx; fake_rx=-1; return v; }

#include "../JnbLink.c"

static int fail(int n,const char *s){ fprintf(stderr,"FAIL %d: %s\n",n,s); return n; }
static u8 wire(u8 tick,u8 input){ return (u8)(0x80u | ((tick&7u)<<3) | (input&7u)); }

int main(void){
    u8 p0=0,p1=0;
    JnbLink_Init();
    if(rx_init_count!=1u || tx_init_count!=1u) return fail(1,"kernel UART rings not initialized");
    if(fake_tx_count!=0u) return fail(2,"init transmitted data");

    if(JnbLink_Field(BTN_LEFT,&p0,&p1)) return fail(3,"advanced without peer");
    if(fake_tx_count!=1u || (fake_tx_value&7u)!=JNB_LINK_IN_LEFT) return fail(4,"input not queued through UartSendChar");

    fake_rx=wire(0u,JNB_LINK_IN_RIGHT);
    if(!JnbLink_Field(BTN_UP,&p0,&p1)) return fail(5,"buffered UartReadChar peer input not consumed");
    if(p0!=BTN_LEFT || p1!=BTN_RIGHT) return fail(6,"role mapping through buffered UART");

    JnbLink_Init();
    fake_rx=wire(0u,JNB_LINK_IN_RIGHT);
    fake_tx_result=-1;
    if(JnbLink_Field(BTN_LEFT,&p0,&p1)) return fail(7,"TX-full condition consumed unsent local input");
    fake_tx_result=0;
    if(!JnbLink_Field(BTN_LEFT,&p0,&p1)) return fail(8,"TX-full recovery failed");

    puts("JumpnBump kernel buffered-UART path: PASS");
    return 0;
}
