#include <stdint.h>
volatile uint8_t crc_input,crc_byte,crc_value,core_result;
volatile uint32_t core_cases,core_clocks[54];
extern uint8_t CheckCrcAbi(void);
int main(void){
 uint16_t v=0;
 do{
  crc_input=v>>8;crc_byte=v;
  uint8_t ref=crc_input^crc_byte;
  for(uint8_t bit=0;bit<8;bit++)ref=(uint8_t)((ref<<1)^((ref&128)?7:0));
  if(!CheckCrcAbi() || ref!=crc_value){core_result=1;for(;;);}
  core_cases++;
 }while(++v);
 core_result=165;for(;;);
}
