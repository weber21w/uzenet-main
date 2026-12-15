#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#define JNB_STREAM_REFERENCE 1
#include "network/jnb_stream.h"
volatile uint8_t core_result;
volatile uint32_t core_cases,core_clocks[54];
extern void JnbStreamPack(uint8_t *,uint8_t,const uint8_t *,uint8_t,uint8_t);
extern uint8_t JnbCheckCoreAbi5(void (*)(void),uint16_t,uint16_t,uint16_t,uint16_t,uint16_t);
extern uint16_t JnbMeasureCoreCall5(void (*)(void),uint16_t,uint16_t,uint16_t,uint16_t,uint16_t);
static __attribute__((noinline)) void ReferencePack(uint8_t *v,uint8_t car,const uint8_t *state,uint8_t spring,uint8_t frame){
 jnb_stream_pack(v,car,state,spring,frame);
}
static uint8_t state[8],saved[8],actual[15],expected[15],car,spring,frame;
static uint32_t rng=0x398fea1d;
static uint8_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void randomize(void){
 for(uint8_t i=0;i<8;i++)state[i]=next();
 car=next();spring=next();frame=next();
}
static void check(void){
 for(uint8_t i=0;i<15;i++)actual[i]=expected[i]=next();
 memcpy(saved,state,8);
 jnb_stream_pack(expected+2,car,state,spring,frame);
 uint8_t abi=JnbCheckCoreAbi5((void (*)(void))JnbStreamPack,(uint16_t)(actual+2),car,(uint16_t)state,spring,frame);
 if(!abi || memcmp(actual,expected,15) || memcmp(saved,state,8)){
  core_result=1;for(;;);
 }
 core_cases++;
}
int main(void){
 TCCR1B=_BV(CS10);
 uint16_t value=0;
 /* Every coordinate bit pattern, with varied other fields. */
 do{randomize();memcpy(state,&value,2);check();}while(++value);
 do{randomize();memcpy(state+2,&value,2);check();}while(++value);
 for(uint8_t field=0;field<11;field++)for(uint16_t byte=0;byte<256;byte++){
  randomize();
  if(field<8)state[field]=byte;
  else if(field==8)car=byte;
  else if(field==9)spring=byte;
  else frame=byte;
  check();
 }
 for(uint32_t i=0;i<100000;i++){randomize();check();}
 /* Identical timer/indirect-call wrapper in both columns, no interrupts. */
 for(uint16_t i=0;i<4096;i++){
  randomize();memset(actual,0,15);memset(expected,0,15);
  core_clocks[0]+=JnbMeasureCoreCall5((void (*)(void))JnbStreamPack,(uint16_t)(actual+2),car,(uint16_t)state,spring,frame);
  core_clocks[1]+=JnbMeasureCoreCall5((void (*)(void))ReferencePack,(uint16_t)(expected+2),car,(uint16_t)state,spring,frame);
  if(memcmp(actual,expected,15)){core_result=2;for(;;);}
  core_cases++;
 }
 core_result=165;for(;;);
}
