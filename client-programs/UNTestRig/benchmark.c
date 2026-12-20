#include "benchmark.h"
#include "rig.h"
#include "platform_uart.h"
#include <uzebox.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <string.h>

static uint8_t saved_sreg,saved_mask,saved_a,saved_b,saved_c,saved_audio;
static uint16_t saved_count,saved_compare_a,saved_compare_b,previous;
static uint32_t ticks;
uint32_t RigClock(void){
 uint16_t now=TCNT1;uint8_t wrap=TIFR1&_BV(TOV1);
 if(wrap){now=TCNT1;TIFR1=_BV(TOV1);if(now>=previous)ticks+=65536UL;}
 ticks+=(uint16_t)(now-previous);previous=now;return ticks;
}
void RigBenchBegin(uint16_t divisor){
 (void)EspUartDrain(120);EspUartFlushRx();WaitVsync(1);
 saved_sreg=SREG;cli();
 saved_mask=TIMSK1;saved_a=TCCR1A;saved_b=TCCR1B;saved_c=TCCR1C;
 saved_count=TCNT1;saved_compare_a=OCR1A;saved_compare_b=OCR1B;saved_audio=OCR2A;
 TIMSK1=0;TCCR1B=0;TCCR1A=0;TCCR1C=0;TCNT1=0;
 TIFR1=_BV(OCF1A)|_BV(OCF1B)|_BV(TOV1);OCR2A=128;
 previous=0;ticks=0;rig_result.divisor=divisor;
 TCCR1B=divisor==1024?(_BV(CS12)|_BV(CS10)):_BV(CS11);
}
void RigBenchEnd(void){
 rig_result.ticks=RigClock();TCCR1B=0;
 TCCR1A=saved_a;TCCR1C=saved_c;OCR1A=saved_compare_a;OCR1B=saved_compare_b;TCNT1=saved_count;
 TIFR1=_BV(OCF1A)|_BV(OCF1B)|_BV(TOV1);TIMSK1=saved_mask;OCR2A=saved_audio;TCCR1B=saved_b;
 SREG=saved_sreg;
 /* Discard asynchronous server notifications received while IRQs were off. */
 while(UCSR0A&_BV(RXC0)){volatile uint8_t ignored=UDR0;(void)ignored;}
 EspUartInit();
}
static int16_t rx(void){
 uint8_t flags=UCSR0A;
 if(!(flags&_BV(RXC0)))return -1;
 uint8_t b=UDR0;
 if(flags&(_BV(DOR0)|_BV(FE0)|_BV(UPE0)))rig_result.uart_errors++;
 rig_result.bytes++;return b;
}
static uint8_t tx(uint8_t c,uint32_t start,uint32_t limit){
 while(!(UCSR0A&_BV(UDRE0)))if(RigClock()-start>=limit)return 0;
 UDR0=c;return 1;
}
uint8_t RigPolledAt(uint32_t limit){
 char line[24];uint8_t used=0;uint32_t start=RigClock();
 while(rx()>=0)if(RigClock()-start>=limit)return 0;
 if(!tx('A',start,limit)||!tx('T',start,limit)||!tx('\r',start,limit)||!tx('\n',start,limit))return 0;
 while(RigClock()-start<limit){
  int16_t c=rx();if(c<0)continue;
  if(c=='\r')continue;
  if(c=='\n'){
   line[used]=0;
   if(used==2&&line[0]=='O'&&line[1]=='K')return 1;
   if(used==5&&!memcmp(line,"ERROR",5))return 0;
   used=0;
  }else if(used<sizeof(line)-1)line[used++]=(char)c;
 }
 return 0;
}
