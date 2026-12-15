#include <stdint.h>
#include <string.h>
#include <avr/io.h>
#define BTN_LEFT 64
#define BTN_RIGHT 128
#define BTN_UP 16
#define BTN_B 1
#define JNB_SAMPLE_REFERENCE 1
#include "network/jnb_sample.h"
volatile uint8_t core_result;
volatile uint16_t sample_return;
volatile uint32_t core_cases,core_clocks[54];
extern uint8_t CheckSampleAbi(uint8_t *,uint8_t *,uint8_t,uint8_t);
extern uint16_t JnbNetSample(uint8_t *,uint8_t *,uint8_t,uint8_t);
extern uint16_t JnbMeasureCoreCall4(void (*)(void),uint16_t,uint16_t,uint16_t,uint16_t);
static __attribute__((noinline)) uint16_t ReferenceSample(uint8_t *pads,uint8_t *ages,uint8_t advance,uint8_t pad){
 return jnb_net_sample(pads,ages,advance,pad);
}
static uint8_t pads[6],ages[6],expected_pads[6],expected_ages[6];
static uint8_t pad,advance;
static uint32_t rng=0x408fea1d;
static uint8_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
static void randomize(void){
 for(uint8_t i=0;i<6;i++){pads[i]=next();ages[i]=next();}
 pad=next();advance=next();
}
static void check(void){
 memcpy(expected_pads,pads,6);memcpy(expected_ages,ages,6);
 uint16_t result=ReferenceSample(expected_pads+1,expected_ages+1,advance,pad);
 if(!CheckSampleAbi(pads+1,ages+1,advance,pad) || sample_return!=result ||
    memcmp(pads,expected_pads,6) || memcmp(ages,expected_ages,6)){
  core_result=1;for(;;);
 }
 core_cases++;
}
int main(void){
 TCCR1B=_BV(CS10);
 const uint8_t flags[]={0,1,2,255},edges[]={0,1,119,120,121,255};
 for(uint16_t p=0;p<256;p++)for(uint16_t age=0;age<256;age++)for(uint8_t flag=0;flag<4;flag++){
  randomize();pad=p;advance=flags[flag];
  ages[2]=age;ages[3]=age+85;ages[4]=age+170;check();
 }
 for(uint8_t a=0;a<6;a++)for(uint8_t b=0;b<6;b++)for(uint8_t c=0;c<6;c++)for(uint8_t p=0;p<16;p++){
  randomize();ages[2]=edges[a];ages[3]=edges[b];ages[4]=edges[c];
  pad=((p&3u)<<6)|((p&4u)>>2)|((p&8u)<<1);advance=2;check();
 }
 for(uint32_t i=0;i<100000;i++){randomize();check();}
 for(uint16_t i=0;i<4096;i++){
  randomize();memcpy(expected_pads,pads,6);memcpy(expected_ages,ages,6);
  core_clocks[0]+=JnbMeasureCoreCall4((void (*)(void))JnbNetSample,(uint16_t)(pads+1),(uint16_t)(ages+1),advance,pad);
  core_clocks[1]+=JnbMeasureCoreCall4((void (*)(void))ReferenceSample,(uint16_t)(expected_pads+1),(uint16_t)(expected_ages+1),advance,pad);
  if(memcmp(pads,expected_pads,6) || memcmp(ages,expected_ages,6)){core_result=2;for(;;);}
  core_cases++;
 }
 core_result=165;for(;;);
}
