#include "platform_uart.h"
#include "esp_mode.h"
#include "serial_dump.h"
#include <avr/io.h>

#ifndef F_CPU
#define F_CPU 28636363UL
#endif

/* Bytes consumed, including discarded/invalid data; not a framing guarantee. */
static u32 rx_count;
void EspUartResetRxCount(void){ rx_count=0; }
u32 EspUartRxCount(void){ return rx_count; }

void EspUartInit(void){
#if defined(__AVR__) || defined(UNTOOL_SERIAL_DUMP_TEST)
    SerialDumpFault(uart_rx_faults);
#endif
	InitUartRxBuffer();
	InitUartTxBuffer();
}

void EspUartReopen(u32 baud){
	u32 ubrr;
    ESP_MODE(ESP_MODE_UNKNOWN);

	/* Mode 80's UART service is synchronized by the Uzebox kernel. Match
	 * UzeSpy: do not enable the AVR RX interrupt here. */
	EspUartFlushRx(); /* Count buffered bytes before changing baud. */
	UCSR0B=0;
	/* Writing one to TXC clears the old completion flag, making the bounded
	 * EspUartDrain() check reliable for the next transmission. */
	UCSR0A=_BV(U2X0)|_BV(TXC0);
	ubrr=(F_CPU+(4UL*baud))/(8UL*baud)-1UL;
	UBRR0H=(u8)(ubrr>>8);
	UBRR0L=(u8)ubrr;
	UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);
	UCSR0B=_BV(RXEN0)|_BV(TXEN0);

	EspUartInit();
	SerialDumpBaud(baud);
	EspUartFlushRx();
}

void EspUartPut(u8 c){
	/* Foreground only, with interrupts enabled: the kernel drains TX during
	 * HSYNC. Refill as soon as a slot opens instead of idling for a frame. */
	while(IsUartTxBufferFull()){}
	UartSendChar(c);
	SerialDumpByte(DUMP_TX,c);
}

void EspUartWrite(const char* s){
	while(*s)
		EspUartPut((u8)*s++);
}

void EspUartWrite_P(PGM_P s){
	while(1){
		u8 c=pgm_read_byte(s++);
		if(!c) break;
		EspUartPut(c);
	}
}

u8 EspUartDrain(u16 frames){
	while(frames--){
		if(IsUartTxBufferEmpty() && (UCSR0A&_BV(TXC0)))
			return 1;
		WaitVsync(1);
	}
	return 0;
}

s16 EspUartGet(void){
#if defined(__AVR__) || defined(UNTOOL_SERIAL_DUMP_TEST)
    SerialDumpFault(uart_rx_faults);
#endif
	if(IsUartRxBufferEmpty()){
        /* SPI-RAM capture only on byte paths; service complete SD sectors
         * when neither UART queue is busy, with interrupts enabled. */
        SerialDumpPoll();
		return -1;
	}
	s16 c=UartReadChar();
	if(c>=0 && rx_count!=0xFFFFFFFFUL) rx_count++;
	if(c>=0)SerialDumpByte(DUMP_RX,(u8)c);
	return c;
}

u8 SerialDumpUartIdle(void){
    return IsUartRxBufferEmpty()&&IsUartTxBufferEmpty()&&(UCSR0A&_BV(TXC0));
}

void EspUartFlushRx(void){
	u16 guard=4096;
	while(guard--){
		s16 c=EspUartGet();
		if(c<0)
			break;
	}
}

u8 EspUartReadLine(char* line,u8 max,u16 frames){
	u8 len=0;
	while(frames--){
		while(1){
			s16 r=EspUartGet();
			if(r<0)
				break;
			u8 c=(u8)r;
			if(c=='\r')
				continue;
			if(c=='\n'){
				line[len]=0;
				return 1;
			}
			if(c>=32 && c<127 && len<max-1)
				line[len++]=(char)c;
		}
		WaitVsync(1);
	}
	line[len]=0;
	return len?1:0;
}
