#include <stdint.h>
#include <avr/io.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;
#define JOUST_UZEBOX_ASSET_PROGMEM PROGMEM
#include "joust_native_asset_banks.h"
#include "partition_patterns.h"
extern u8 JoustCoverageMask(const u8 *,u8,u8,u8,const u8 *);
extern u8 JoustPartitionCoverage(const u8 *,u8,u8,u8);
volatile u8 critical_result;
volatile uint32_t critical_cases;
volatile uint16_t partition_case,partition_max;
volatile uint32_t partition_cycles,original_cycles;
volatile u8 partition_debug[6];
static const u8 counts[4]={sizeof(JoustUzeboxTileBankActorsWork),sizeof(JoustUzeboxTileBankRidersEggsWork),sizeof(JoustUzeboxTileBankLargeEffectsWork),sizeof(JoustUzeboxTileBankHudWork)};
static const u8 identity[256] PROGMEM={
#define M(n) n,n+1,n+2,n+3,n+4,n+5,n+6,n+7,n+8,n+9,n+10,n+11,n+12,n+13,n+14,n+15
 M(0),M(16),M(32),M(48),M(64),M(80),M(96),M(112),M(128),M(144),M(160),M(176),M(192),M(208),M(224),M(240)
#undef M
};
int main(void){
 TCCR1B=1;
 for(partition_case=0;partition_case<380;partition_case++){
  const u8 *rows,*opacity,*partitions;
  if(partition_case<249){rows=identity+partition_case;opacity=identity;partitions=patterns+partition_case*16;}
  else{
   u8 bank=0,tile=partition_case-249;
   while(tile>=counts[bank]){tile-=counts[bank];bank++;}
   rows=(const u8 *)pgm_read_word(JoustNativeRowMaps+bank)+(uint16_t)tile*8;
   opacity=(const u8 *)pgm_read_word(JoustNativeCoverage+bank);
   /* This fixture exercises the raw mask-pair leaf separately. The complete
    * dictionary lookup is covered by the independent sprite-coverage test. */
   partitions=(const u8 *)pgm_read_word(JoustNativePartitions+bank);
  }
  for(u8 dx=0;dx<8;dx++)for(u8 dy=0;dy<8;dy++)for(u8 flip_index=0;flip_index<5;flip_index++){
   const u8 flips[5]={0,1,2,128,255};u8 flip=flips[flip_index];
   u8 expected=0,left=flip?(u8)(255u<<dx):(u8)(255u>>dx);
   for(u8 row=0;row<8;row++){
    u8 mask=pgm_read_byte(opacity+pgm_read_byte(rows+row)),q=row+dy>=8?2:0;
    if(mask&left)expected|=4u<<q;
    if(mask&(u8)~left)expected|=8u<<q;
   }
   TCNT1=0;u8 old=JoustCoverageMask(rows,dx,dy,flip,opacity);original_cycles+=TCNT1;
   const u8 *pair=partitions;u8 pair_dy=dy;
   if(partition_case>=249){
    u8 tile=partition_case-249,bank=0;while(tile>=counts[bank]){tile-=counts[bank];bank++;}
    pair=(const u8 *)pgm_read_word(partitions)+2u*pgm_read_byte(partitions+2+(uint16_t)tile*8+dy);pair_dy=0;
   }
   TCNT1=0;u8 actual=JoustPartitionCoverage(pair,dx,pair_dy,flip);uint16_t elapsed=TCNT1;partition_cycles+=elapsed;if(elapsed>partition_max)partition_max=elapsed;
   u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero)goto fail;
   if(actual!=expected || old!=expected){
    partition_debug[0]=dx;partition_debug[1]=dy;partition_debug[2]=flip;
    partition_debug[3]=actual;partition_debug[4]=old;partition_debug[5]=expected;goto fail;
   }
   critical_cases++;
  }
 }
 critical_result=0xa5;for(;;){}
fail:critical_result=0x5a;for(;;){}
}
