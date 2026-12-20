#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "car_physics.h"
void RcpUpdateSpeed(RcpCar*,const RcpCarSetup*,uint8_t,uint8_t,uint8_t);
void RcpUpdateSlip(RcpCar*,const RcpCarSetup*,int8_t,uint8_t);
void RcpReferenceSpeed(RcpCar*,const RcpCarSetup*,uint8_t,uint8_t,uint8_t);
void RcpReferenceSlip(RcpCar*,const RcpCarSetup*,int8_t,uint8_t);
uint8_t RcpCheckBuilderAbi(void (*fn)(void));
uint8_t RcpReferenceAtan2(int16_t,int16_t);
volatile uint8_t test_passed,test_failure;
volatile uint32_t test_case,speed_c_cycles,speed_asm_cycles,slip_c_cycles,slip_asm_cycles;
volatile uint16_t speed_c_max,speed_asm_max,slip_c_max,slip_asm_max;
volatile uint16_t atan_boundary_cases;
volatile uint32_t atan_cases;
static RcpCar a,b;static RcpCarSetup setup;
static uint8_t throttle,cut,drag,grip;static int8_t impulse;
static uint16_t seed=0xace1;
static int16_t vec_x,vec_y;
static volatile uint8_t atan_output;
static uint8_t random8(void){seed^=seed<<7;seed^=seed>>9;seed^=seed<<8;return seed;}
__attribute__((noinline)) void test_done(void){for(;;)__asm__ __volatile__("nop");}
static __attribute__((noinline)) void speed_c(void){RcpReferenceSpeed(&a,&setup,throttle,cut,drag);}
static __attribute__((noinline)) void speed_asm(void){RcpUpdateSpeed(&b,&setup,throttle,cut,drag);}
static __attribute__((noinline)) void slip_c(void){RcpReferenceSlip(&a,&setup,impulse,grip);}
static __attribute__((noinline)) void slip_asm(void){RcpUpdateSlip(&b,&setup,impulse,grip);}
static void atan_abi(void){atan_output=RcpAtan2(vec_x,vec_y);}
static __attribute__((noinline)) uint16_t measure(void(*fn)(void)){TCNT1=0;fn();return TCNT1;}
int main(void){
 cli();TCCR1A=0;TCCR1B=_BV(CS10);
 static const int16_t edges[] PROGMEM={0,1,-1,511,512,1023,1024,1025,-1023,-1024,-1025,32767,-32768,2,-2,255,-255};
 for(uint8_t x=0;x<17;x++)for(uint8_t y=0;y<17;y++){
  vec_x=pgm_read_word(edges+x);vec_y=pgm_read_word(edges+y);
  if(RcpAtan2(vec_x,vec_y)!=RcpReferenceAtan2(vec_x,vec_y)){test_failure=4;goto done;}
  atan_boundary_cases++;
 }
 for(uint32_t i=0;i<200000ul;i++){
  int16_t dx=(uint16_t)random8()*256u+random8(),dy=(uint16_t)random8()*256u+random8();
  if(i<65536ul){dx=(int16_t)i;dy=(int16_t)(i^0x8000u);}
  if(RcpAtan2(dx,dy)!=RcpReferenceAtan2(dx,dy)){test_failure=4;goto done;}
  atan_cases++;
  for(uint8_t j=0;j<sizeof a;j++)((uint8_t*)&a)[j]=random8();b=a;
  setup=(RcpCarSetup){i%3,(i/3)%5,(i/15)%5,(i/75)%5};
  throttle=random8()&4;cut=random8();drag=random8();grip=i%17;impulse=random8();
  uint16_t c=measure(speed_c),s=measure(speed_asm);
  speed_c_cycles+=c;speed_asm_cycles+=s;if(c>speed_c_max)speed_c_max=c;if(s>speed_asm_max)speed_asm_max=s;
  if(memcmp(&a,&b,sizeof a)){test_failure=1;goto done;}
  c=measure(slip_c);s=measure(slip_asm);
  slip_c_cycles+=c;slip_asm_cycles+=s;if(c>slip_c_max)slip_c_max=c;if(s>slip_asm_max)slip_asm_max=s;
  if(memcmp(&a,&b,sizeof a)){test_failure=2;goto done;}
  if(!(i&255) && (!RcpCheckBuilderAbi(speed_asm)||!RcpCheckBuilderAbi(slip_asm)||!RcpCheckBuilderAbi(atan_abi))){test_failure=3;goto done;}
  test_case++;
 }
 test_passed=1;
done:test_done();
}
