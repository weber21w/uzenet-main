#include "platform_spi.h"
#include <assert.h>
#include <stdio.h>
uint8_t PORTA,DDRA,PORTD,DDRD;
int main(void){
 for(unsigned seed=0;seed<256;seed++){
  PORTA=DDRA=PORTD=DDRD=(uint8_t)seed;EspSpiDeselect();
  assert(PORTA==(seed|_BV(PA4))&&DDRA==(seed|_BV(PA4)));
  assert(PORTD==(seed|_BV(PD6))&&DDRD==(seed|_BV(PD6)));
 }
 puts("PASS: SD and RAM selects are inactive outputs; other GPIO bits preserved");
}
