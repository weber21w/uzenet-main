#include <stdint.h>
extern uint16_t JoustMapController8(uint16_t);
volatile uint8_t controller_result,controller_error;
volatile uint32_t controller_case;
int main(void){
 for(controller_case=0;controller_case<65536UL;controller_case++){
  uint8_t in=controller_case,want=(in>>4)|((in&3)<<4)|((in&4)<<5)|((in&8)<<3);
  uint16_t got=JoustMapController8(controller_case);
  uint8_t zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  if(zero){controller_error=1;goto fail;}
  if(got!=want){controller_error=2;goto fail;}
 }
 controller_result=0xa5;for(;;){}
fail:controller_result=0x5a;for(;;){}
}
