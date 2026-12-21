/* Reused from ../fujinet-5cardstud/stud.c: UART platform, font, numbers and card renderer. */
#include "radio_uart.h"
/* The current shared mixer uses Radio's interrupt-safe 704-byte RX ring. */
int16_t UzenetPlatformUartGet(void){return RadioUartRead();}
void UzenetPlatformUartPut(uint8_t b){while(!(UCSR0A&_BV(UDRE0))){} UDR0=b;}
void UzenetPlatformWaitFrame(void){WaitVsync(1);}
void UzenetPlatformUartFlushRx(void){uint16_t guard=4096;while(guard-- && RadioUartRead()>=0){}}
void UzenetPlatformUartReopen(uint32_t baud){
    uint16_t divisor=(F_CPU+4UL*baud)/(8UL*baud)-1;
    UCSR0B=0;UCSR0A=_BV(U2X0)|_BV(TXC0);UBRR0H=divisor>>8;UBRR0L=divisor;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(RXEN0)|_BV(TXEN0);
    RadioUartReset();InitUartTxBuffer();
}
