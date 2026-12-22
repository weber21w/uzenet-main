#include <stdint.h>
#include "joust_uzebox_input.h"
volatile uint8_t joypad1_status_lo,joypad2_status_lo;
volatile uint8_t raw_result,raw_error;
volatile uint32_t raw_case;
static uint8_t expected(uint8_t v){return (v>>4)|((v&3)<<4)|((v&4)<<5)|((v&8)<<3);}
int main(void){
 for(raw_case=0;raw_case<65536UL;raw_case++){
  joypad1_status_lo=raw_case;joypad2_status_lo=raw_case>>8;
  UzeboxRawInput got=UzeboxInput_ReadRaw();
  uint8_t zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  if(zero){raw_error=1;goto fail;}
  if(got.p0_buttons!=expected(raw_case)||got.p1_buttons!=expected(raw_case>>8)){raw_error=2;goto fail;}
 }
 raw_result=0xa5;for(;;){}
fail:raw_result=0x5a;for(;;){}
}
