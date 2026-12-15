#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#define JNB_STREAM_REFERENCE 1
#include "network/jnb_stream.h"
volatile uint8_t core_result,stream_return;
volatile uint32_t core_cases,core_clocks[54];
extern uint8_t CheckStreamAbi(uint8_t *,const uint8_t *);
extern uint8_t JnbStreamUnpack(uint8_t *,const uint8_t *);
extern uint16_t JnbMeasureCoreCall(void (*)(void),uint16_t,uint16_t,uint16_t);
static __attribute__((noinline)) uint8_t ReferenceStream(uint8_t *state,const uint8_t *v){
 return jnb_stream_unpack(state,v);
}
static uint8_t record[11],saved[11],actual[12],expected[12];
static uint32_t rng=0x388fea1d;
static uint8_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void check(void){
 for(uint8_t i=0;i<12;i++)actual[i]=expected[i]=next();
 memcpy(saved,record,11);
 uint8_t ok=jnb_stream_unpack(expected+2,record);
 uint8_t abi=CheckStreamAbi(actual+2,record);
 if(!abi || stream_return!=ok || memcmp(actual,expected,12) || memcmp(saved,record,11)){
  core_result=1;for(;;);
 }
 core_cases++;
}
static void valid(void){
 uint8_t state[8];
 for(uint8_t i=0;i<8;i++)state[i]=next();
 uint16_t x=((uint16_t)next()<<8|next())%21568u;
 int16_t y=(int16_t)(((uint32_t)next()<<8|next())%50177u-32768L);
 memcpy(state,&x,2);memcpy(state+2,&y,2);
 state[6]=(next()%4u)*16u+(next()&8u)+(next()%7u);
 jnb_stream_pack(record,next()&3u,state,next()%6u,next());
}
int main(void){
 TCCR1B=_BV(CS10);
 uint8_t state[8]={0};uint16_t value=0;
 /* Every representable X, including all fractional boundary rejections. */
 do{memcpy(state,&value,2);jnb_stream_pack(record,0,state,0,0);check();}while(++value);
 /* Every signed Y, including negative jumps and the bottom boundary. */
 memset(state,0,8);
 do{memcpy(state+2,&value,2);jnb_stream_pack(record,3,state,5,255);check();}while(++value);
 /* Exhaust every byte value in every wire field, with varied valid peers. */
 for(uint8_t field=0;field<11;field++)for(uint16_t byte=0;byte<256;byte++){
  valid();record[field]=byte;check();
 }
 /* Fully random malformed records and valid records with a random bit flip. */
 for(uint32_t i=0;i<100000;i++){
  if(i&1){valid();if(i&2)record[next()%11u]^=1u<<(next()&7u);}
  else for(uint8_t k=0;k<11;k++)record[k]=next();
  check();
 }
 /* Identical valid records through the same timer/indirect-call wrapper.
  * Both columns include the wrapper overhead; neither includes interrupts. */
 for(uint16_t i=0;i<4096;i++){
  valid();memset(actual,0,12);memset(expected,0,12);
  core_clocks[0]+=JnbMeasureCoreCall((void (*)(void))JnbStreamUnpack,(uint16_t)(actual+2),(uint16_t)record,0);
  core_clocks[1]+=JnbMeasureCoreCall((void (*)(void))ReferenceStream,(uint16_t)(expected+2),(uint16_t)record,0);
  if(memcmp(actual,expected,12)){core_result=2;for(;;);}
  core_cases++;
 }
 core_result=165;for(;;);
}
