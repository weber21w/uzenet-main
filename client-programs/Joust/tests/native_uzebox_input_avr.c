#include <stdint.h>
#include "joust_uzebox_input.h"
#include <string.h>
extern InputState InputReference(const UzeboxRawInput *);
volatile uint8_t input_result,input_error,input_marker;
volatile uint32_t input_case;
u8 joust_buttons[2],joust_pressed[2];
InputState joust_native_input;
static UzeboxRawInput fixture;
UzeboxRawInput UzeboxInput_ReadRaw(void){return fixture;}
static uint8_t equal(InputState a,InputState b){return memcmp(&a,&b,4)==0;}
int main(void){
 if(!equal(UzeboxInput_MapRawTo7800(0),InputReference(0))){input_error=1;goto fail;}
 for(input_case=0;input_case<196608UL;input_case++){
  uint16_t v=input_case;
  fixture.p0_buttons=input_case<65536UL? v:input_case<131072UL?0:v;
  fixture.p1_buttons=input_case<65536UL?0:input_case<131072UL?v:(uint16_t)((v<<7)|(v>>9));
  input_marker=1;InputState got=UzeboxInput_MapRawTo7800(&fixture);input_marker=2;
  input_marker=3;InputState want=InputReference(&fixture);input_marker=4;
  uint8_t zero;__asm__ volatile("mov %0,r1":"=r"(zero));
  if(zero || !equal(got,want)){input_error=2;goto fail;}
  uint8_t b0=v>>8,b1=(v>>3)^0xa6,p0=v^0x5a,p1=v>>4;
  joust_buttons[0]=b0;joust_buttons[1]=b1;joust_pressed[0]=p0;joust_pressed[1]=p1;
  UzeboxInput_ReadAndApply();
  __asm__ volatile("mov %0,r1":"=r"(zero));
  if(zero || !equal(joust_native_input,want)){input_error=3;goto fail;}
  if(joust_buttons[0]!=(uint8_t)fixture.p0_buttons || joust_buttons[1]!=(uint8_t)fixture.p1_buttons || joust_pressed[0]!=(uint8_t)(p0|((uint8_t)fixture.p0_buttons&~b0)) || joust_pressed[1]!=(uint8_t)(p1|((uint8_t)fixture.p1_buttons&~b1))){input_error=4;goto fail;}
 }
 input_result=0xa5;for(;;){}
fail:input_result=0x5a;for(;;){}
}
