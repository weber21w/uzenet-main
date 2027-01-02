/* Execute the actual AVR merger against its portable C reference. */
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "../mode74/game/merge.h"
static const uint8_t mask[32] PROGMEM={0,15,240,255,0x12,0,0x30,4,0,0x55,0x66,0,0x80,0,9,0,15,240,0,0xff,0,0x10,0x01,0,0x12,0x34,0,0x56,0,0,0x78,0x90};
volatile uint16_t merge_passed,merge_failure;
static uint8_t source[48],actual[32],expected[32];
void MergeDone(void) __attribute__((noinline));
void MergeDone(void){__asm__ __volatile__("" ::: "memory");}
int main(void){
 uint8_t random=37;
 for(uint8_t flags=0;flags<4;flags++)for(uint8_t rows=1;rows<=8;rows++)for(uint8_t cols=1;cols<=4;cols++)for(uint8_t dy=0;dy+rows<=8;dy++)for(uint8_t dx=0;dx+cols<=4;dx++)for(int8_t q=-1;q<=3;q++){
  if(q+cols+(flags&1)>5)continue;
  for(uint8_t i=0;i<48;i++){random=random*17+31;source[i]=i%6==0||i%6==5?0:random;}
  for(uint8_t i=0;i<32;i++){random=random*17+31;actual[i]=expected[i]=random;}
  uint8_t off=dy*4+dx;
  StockMergeRoiReference(expected+off,source+1+q,mask+off,rows,cols,flags);
  StockMergeRoi(actual+off,source+1+q,mask+off,rows,cols,flags);
  if(memcmp(actual,expected,32)){merge_failure=merge_passed+1;goto done;}
  merge_passed++;
 }
 done:MergeDone();for(;;){}
}
