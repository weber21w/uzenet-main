#include "rig.h"
#include "benchmark.h"
#include <avr/io.h>
#include <assert.h>
#include <stdio.h>
uint8_t SREG=0xa5,TIMSK1=2,TCCR1A=0,TCCR1B=9,TCCR1C=0,TIFR1,OCR2A=130,UCSR0A,UDR0;
uint16_t TCNT1=1234,OCR1A=1819,OCR1B=255;
RigResult rig_result;
static unsigned restored;
uint8_t EspUartDrain(uint16_t n){assert(n==120);return 1;}
void EspUartFlushRx(void){}
void WaitVsync(int n){assert(n==1&&(SREG&128));}
void EspUartInit(void){restored++;}
int main(void){
 RigBenchBegin(8);assert(!(SREG&128)&&!TIMSK1&&TCCR1B==2&&OCR2A==128&&rig_result.divisor==8);
 TIFR1=0;TCNT1=100;assert(RigClock()==100);
 TCNT1=65000;assert(RigClock()==65000);
 TCNT1=120;TIFR1=1;assert(RigClock()==65656);
 TIFR1=0;TCNT1=121;assert(RigClock()==65657);
 TCNT1=200;TIFR1=1;assert(RigClock()==131272);
 TIFR1=0;RigBenchEnd();assert(SREG==0xa5&&TIMSK1==2&&TCCR1B==9&&TCNT1==1234&&OCR1A==1819&&OCR1B==255&&OCR2A==130&&restored==1);
 RigBenchBegin(1024);assert(TCCR1B==5&&rig_result.divisor==1024);TIFR1=0;RigBenchEnd();
 assert(SREG==0xa5&&TIMSK1==2&&TCCR1B==9&&restored==2);
 puts("PASS: interrupt/timer/audio restoration, benchmark prescalers and polled timer overflow accounting");
}
