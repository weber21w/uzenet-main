/* Flash and SRAM occupy different address spaces on the real AVR. Exercise
 * dynamic table reads here; host-only regressions cannot detect an LD/LPM bug. */
#include "joust7800_platform.h"
#include <avr/pgmspace.h>
volatile u8 sfx_result,sfx_index;
static const u8 expected[4][4] PROGMEM={
 {2,4,14,1}, /* durations: effects 0,7,14,18 */
 {0,8,6,2},  /* interruption groups */
 {26,21,10,10}, /* frequency-step counts */
 {11,15,4,24} /* first frequencies */
};
int main(void){
 for(u8 n=0;n<4;n++){
  sfx_index=n==0?0:n==1?7:n==2?14:18;
  u8 values[4]={Platform_GetSfxSampleDuration(sfx_index),Platform_GetSfxInterruptGroup(sfx_index),
   Platform_GetSfxStepCount(sfx_index),Platform_GetSfxFirstFrequency(sfx_index)};
  for(u8 k=0;k<4;k++)if(values[k]!=pgm_read_byte(&expected[k][n])){sfx_result=0x5a;for(;;){}}
 }
 sfx_index=255;
 if(Platform_GetSfxSampleDuration(sfx_index) || Platform_GetSfxStepCount(sfx_index)){sfx_result=0x5a;for(;;){}}
 sfx_result=0xa5;for(;;){}
}
