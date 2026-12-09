#include <assert.h>
#include <stdio.h>
#include "platform_uart.h"
#include "esp_mode.h"
static u8 mode;
void EspModeSet(u8 state){mode=state;}
u8 UCSR0A,UBRR0H,UBRR0L,UCSR0C,UCSR0B,PORTD,DDRD;
static unsigned queued;
void InitUartRxBuffer(void){queued=0;}
void InitUartTxBuffer(void){}
bool IsUartRxBufferEmpty(void){return !queued;}
s16 UartReadChar(void){if(!queued)return -1; queued--;return 0xFF;}
void WaitVsync(int n){(void)n;}
int main(void){
    EspUartResetRxCount(); assert(EspUartGet()==-1); assert(EspUartRxCount()==0);
    queued=3; assert(EspUartGet()==255); assert(EspUartRxCount()==1);
    EspUartFlushRx(); assert(EspUartRxCount()==3);
    mode=ESP_MODE_TUNNEL;
    queued=4; EspUartReopen(9600); assert(EspUartRxCount()==7 && mode==ESP_MODE_UNKNOWN);
    queued=2; EspUartReopen(115200); assert(EspUartRxCount()==9);
    EspUartReopen(223460);
    assert(UBRR0H==0 && UBRR0L==15);
    /* U2X, divisor 16: 128 cycles/bit, 1280 cycles/8N1 byte. Two hardware
     * receive slots cover the 1820-cycle scanline plus the longest 18-cycle
     * foreground mask. The divisor error is below 0.2 percent. */
    assert(1820+18<2*1280);
    assert((28636363UL/128-223460UL)*1000UL<223460UL*2);
    EspUartResetRxCount(); assert(EspUartRxCount()==0);
    puts("PASS: UART counts binary and flushed bytes across baud changes; empty reads do not count");
}
