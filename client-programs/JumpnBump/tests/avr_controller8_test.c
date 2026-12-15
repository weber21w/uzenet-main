#include <stdint.h>
#include <avr/io.h>
#include <avr/interrupt.h>
volatile uint8_t phase,go,result,soft_resets;
volatile uint16_t parameters[2],read_value,timer_overflows;
ISR(TIMER1_OVF_vect){timer_overflows++;}
extern void ReadControllers(void),ReadButtons(void),StockReadControllers(void);
extern uint16_t ReadJoypad(uint8_t);
extern uint8_t JnbCheckCoreAbi(void (*)(void),uint16_t,uint16_t);
void SoftReset(void){soft_resets++;}
static void capture(uint16_t selector){read_value=ReadJoypad(selector);}
int main(void){
 TCCR1B=_BV(CS10);TIMSK1=_BV(TOIE1);sei();
 for(uint32_t n=0;n<327680UL;n++){
  phase=1;while(!go);go=0;
  void (*fn)(void)=parameters[0]==0?ReadControllers:parameters[0]==1?ReadButtons:parameters[0]==2?StockReadControllers:(void (*)(void))capture;
  if(!JnbCheckCoreAbi(fn,parameters[1],0) || !(SREG&_BV(SREG_I))){result=1;for(;;);}
  phase=2;while(!go);go=0;
 }
 result=165;for(;;);
}
