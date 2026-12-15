/* Real AVR/SPI execution versus scalar C, including signed rounding/clipping. */
#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#include <avr/interrupt.h>
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
volatile uint16_t timer_high;
ISR(TIMER1_OVF_vect){timer_high++;}
static uint8_t output[272],expected[272];
extern uint8_t SpiRamInit(void);
extern void SpiRamSeqWriteStart(uint8_t,uint16_t),SpiRamSeqWriteU8(uint8_t),SpiRamSeqWriteEnd(void);
extern void SpiRamSeqReadStart(uint8_t,uint16_t),SpiRamSeqReadEnd(void);
extern void JnbMixSfxSamples(void *,uint8_t),ReferenceMixSfxSamples(void *,uint8_t);
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
static void fail(uint8_t n){core_result=n;for(;;);}
static void one(uint8_t base,uint8_t offset,uint8_t pad,uint8_t count){
 memset(expected,0xa7,sizeof expected);
 for(uint16_t k=0;k<count;k++){
  int16_t v=(int16_t)base+((int16_t)(uint8_t)(offset+k)-128)*3/4;
  if(v<0)v=0;if(v>255)v=255;expected[pad+k]=(uint8_t)v;
 }
 uint32_t at=0xff80UL+offset;
 for(uint8_t side=0;side<2;side++){
  memset(output,0xa7,sizeof output);
  for(uint16_t k=0;k<count;k++)output[pad+k]=base;
  SpiRamSeqReadStart(at>>16,(uint16_t)at);
  /* A <=255-sample call is shorter than one 16-bit timer period, even with
   * the test ISR. Modulo subtraction works with interrupts off as well. */
  uint16_t start=TCNT1;
  if(!JnbCheckCoreAbi((void (*)(void))(side?ReferenceMixSfxSamples:JnbMixSfxSamples),(uint16_t)(output+pad),count))fail(1);
  core_clocks[side]+=(uint16_t)(TCNT1-start);
  SpiRamSeqReadEnd();
  if(memcmp(output,expected,sizeof output))fail(2);
#ifdef JNB_MIX_TEST_IRQ
  if(!(SREG&_BV(SREG_I)))fail(3);
#endif
 }
 core_clocks[3]+=count;core_cases++;
}
int main(void){
 PORTD|=_BV(PD6);DDRD|=_BV(PD6);
 if(!SpiRamInit())fail(4);
 SpiRamSeqWriteStart(0,0xff80);
 for(uint16_t k=0;k<512;k++)SpiRamSeqWriteU8(k);
 SpiRamSeqWriteEnd();
 TCCR1B=_BV(CS10);
#ifdef JNB_MIX_TEST_IRQ
 TIMSK1=_BV(TOIE1);sei();
#endif
 for(uint16_t base=0;base<256;base++)for(uint16_t offset=0;offset<256;offset+=64)
  one(base,offset,1,64);
 for(uint16_t count=0;count<256;count++)for(uint8_t pad=0;pad<16;pad++)
  one((uint8_t)(count*19+pad),(uint8_t)(count*7+pad*11),pad,count);
 core_clocks[2]=timer_high;
#ifdef JNB_MIX_TEST_IRQ
 if(!timer_high)fail(5);
#endif
 core_result=165;for(;;);
}
