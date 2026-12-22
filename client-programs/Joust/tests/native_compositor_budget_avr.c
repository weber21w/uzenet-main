#include <stdint.h>
#include <avr/pgmspace.h>
extern uint8_t JoustCompositorLines(uint16_t,uint8_t,uint8_t),BudgetReference(uint16_t,uint8_t,uint8_t);
volatile uint8_t budget_result,budget_error,budget_marker;
volatile uint32_t budget_case;
static const uint16_t edges[] PROGMEM={0,7,65535,65024,65500,2040};
int main(void){
 for(budget_case=0;budget_case<655360UL;budget_case++){
  uint16_t v=budget_case,work;uint8_t group=budget_case>>16,tiles,blits;
  if(group<4){work=v;tiles=group==0?0:group==1?49:group==2?255:v;blits=group==0?0:group==1?152:group==2?255:v>>8;}
  else{tiles=v;blits=v>>8;work=pgm_read_word(edges+group-4);}
  budget_marker=1;uint8_t got=JoustCompositorLines(work,tiles,blits);budget_marker=2;
  uint8_t zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  if(zero){budget_error=1;goto fail;}
  budget_marker=3;uint8_t want=BudgetReference(work,tiles,blits);budget_marker=4;
  if(got!=want){budget_error=2;goto fail;}
 }
 budget_result=0xa5;for(;;){}
fail:budget_result=0x5a;for(;;){}
}
