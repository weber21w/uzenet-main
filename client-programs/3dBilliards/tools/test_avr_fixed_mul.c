#include <stdint.h>
#include <limits.h>
#include "uze_billiards.h"
extern int32_t Pool_MulQ16U16(int32_t,uint16_t,uint8_t);
extern int16_t Pool_MulQ13(int16_t,int16_t);
volatile uint8_t fixture_done,fixture_error,fixture_zero;
volatile uint32_t fixture_tests;
volatile int32_t fixture_value,fixture_actual,fixture_expected;
volatile uint16_t fixture_coefficient;
volatile uint8_t fixture_negate;
void __attribute__((noinline,noreturn)) fixture_stop(void){for(;;)__asm__ __volatile__("nop");}
static void __attribute__((noinline)) check(int32_t value,uint16_t coefficient,uint8_t negate){
 volatile int64_t a=value,b=negate?-(int32_t)coefficient:coefficient;
 int32_t expected=(int32_t)((a*b)>>16);
 int32_t actual=Pool_MulQ16U16(value,coefficient,negate);
 uint8_t zero;__asm__ __volatile__("mov %0,__zero_reg__":"=r"(zero));
 fixture_tests++;
 if(actual!=expected || zero){fixture_error=1;fixture_zero=zero;fixture_value=value;fixture_coefficient=coefficient;fixture_negate=negate;fixture_actual=actual;fixture_expected=expected;fixture_stop();}
}
static void __attribute__((noinline)) check_pair(int32_t value,int32_t coefficient){
 volatile int64_t a=value,b=coefficient;
 int32_t expected=(int32_t)((a*b)>>16),actual=FX_MUL(value,coefficient);
 uint8_t zero;__asm__ __volatile__("mov %0,__zero_reg__":"=r"(zero));
 fixture_tests++;
 if(actual!=expected || zero){fixture_error=2;fixture_zero=zero;fixture_value=value;fixture_coefficient=coefficient;fixture_actual=actual;fixture_expected=expected;fixture_stop();}
}
static void __attribute__((noinline)) check_q13(int16_t value,int16_t coefficient){
 volatile int32_t a=value,b=coefficient;
 int16_t expected=(int16_t)((a*b)>>13),actual=Pool_MulQ13(value,coefficient);
 uint8_t zero;__asm__ __volatile__("mov %0,__zero_reg__":"=r"(zero));
 fixture_tests++;
 if(actual!=expected || zero){fixture_error=3;fixture_zero=zero;fixture_value=value;fixture_coefficient=coefficient;fixture_actual=actual;fixture_expected=expected;fixture_stop();}
}
int main(void){
 static const int32_t values[]={INT32_MIN,INT32_MIN+1,-65537,-65536,-65535,-32768,-1,0,1,32767,32768,65535,65536,65537,INT32_MAX};
 static const uint16_t coefficients[]={0,1,2,255,256,32767,32768,65534,65535};
 for(uint8_t i=0;i<15;i++)for(uint8_t c=0;c<9;c++)for(uint8_t sign=0;sign<2;sign++)check(values[i],coefficients[c],sign);
 uint32_t state=0x12345678;
 for(uint16_t i=0;i<8192;i++){
  state=state*1664525UL+1013904223UL;int32_t value=state;
  state=state*1664525UL+1013904223UL;uint16_t coefficient=state>>8;
  check(value,coefficient,0);check(value,coefficient,1);
 }
 static const int32_t full_coefficients[]={INT32_MIN,-65537,-65536,-65535,-32768,-1,0,1,32767,32768,65535,65536,65537,INT32_MAX};
 for(uint8_t i=0;i<15;i++)for(uint8_t c=0;c<14;c++)check_pair(values[i],full_coefficients[c]);
 for(uint16_t i=0;i<8192;i++){
  state=state*1664525UL+1013904223UL;int32_t value=state;
  state=state*1664525UL+1013904223UL;check_pair(value,state);
 }
 static const int16_t q13_values[]={INT16_MIN,INT16_MIN+1,-16385,-16384,-8193,-8192,-1,0,1,8191,8192,8193,16383,16384,16385,INT16_MAX-1,INT16_MAX};
 for(uint8_t i=0;i<17;i++)for(uint8_t j=0;j<17;j++)check_q13(q13_values[i],q13_values[j]);
 for(uint16_t i=0;i<8192;i++){
  state=state*1664525UL+1013904223UL;int16_t a=state>>16;
  state=state*1664525UL+1013904223UL;check_q13(a,state>>16);
 }
 fixture_done=1;fixture_stop();
}
