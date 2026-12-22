#include <stdint.h>
#include <avr/pgmspace.h>
typedef uint8_t u8;typedef uint16_t u16;
#define JOUST_UZEBOX_ASSET_PROGMEM PROGMEM
#include "joust_native_asset_banks.h"
extern u8 JoustSpriteCoverage(u8,u8,u8,u8,u8);
volatile u8 coverage_result,coverage_error,coverage_marker;
volatile uint32_t coverage_case;
static const u8 limits[]={sizeof(JoustUzeboxTileBankActorsWork),sizeof(JoustUzeboxTileBankRidersEggsWork),sizeof(JoustUzeboxTileBankLargeEffectsWork),sizeof(JoustUzeboxTileBankHudWork)};
static __attribute__((noinline)) u8 reference_coverage(u8 bank,u8 tile,u8 x,u8 y,u8 flip){
 const u8 *rows=(const u8 *)pgm_read_word(JoustNativeRowMaps+bank)+(u16)tile*8;
 const u8 *opacity=(const u8 *)pgm_read_word(JoustNativeCoverage+bank);
 u8 bits=0,left=flip?(u8)(255u<<(x&7)):(u8)(255u>>(x&7));
 for(u8 row=0;row<8;row++){
  u8 mask=pgm_read_byte(opacity+pgm_read_byte(rows+row)),q=row+(y&7)>=8?2:0;
  if(mask&left)bits|=4u<<q;
  if(mask&(u8)~left)bits|=8u<<q;
 }
 if((x>>3)==19)bits&=(u8)~0x28;
 if(x>=248)bits&=(u8)~0x14;
 if((y>>3)==22)bits&=(u8)~0x30;
 u8 col=x>>3,mask=0,row=y>>3;
 if(col>=4&&col<=15)mask|=4;
 if(col>=3&&col<=14)mask|=8;
 if(row==21)bits&=(u8)~mask;
 if(row==20)bits&=(u8)~(mask<<2);
 return bits;
}

int main(void){
 static const u8 flips[]={0,1,2,128,255};
 for(coverage_case=0;coverage_case<107456UL;coverage_case++){
  uint32_t n=coverage_case;u8 bank,tile,x,y,flip;
  if(n<41920UL){
   flip=flips[n%5];n/=5;x=40+(n&7);y=32+((n>>3)&7);tile=n>>6;bank=0;
   while(tile>=limits[bank]){tile-=limits[bank];bank++;}
  }else{
   n-=41920UL;x=n;y=n>>8;bank=(n>>2)&3;tile=(n*73+(n>>8))%limits[bank];flip=flips[y%5];
  }
  coverage_marker=1;u8 got=JoustSpriteCoverage(bank,tile,x,y,flip);coverage_marker=2;
  u8 zero;__asm__ volatile("mov %0,r1":"=r"(zero));if(zero){coverage_error=1;goto fail;}
  coverage_marker=3;u8 want=reference_coverage(bank,tile,x,y,flip);coverage_marker=4;
  if(got!=want){coverage_error=2;goto fail;}
 }
 coverage_result=0xa5;for(;;){}
fail:coverage_result=0x5a;for(;;){}
}
