/* Differential collision test: every packed byte, including stale scratch. */
#include <string.h>
#include <avr/io.h>
#include "native_platform_reference.h"
extern u8 CheckPlatformCollisionWithPoint(u8,u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 platform_asm_result;
volatile uint16_t platform_case;
volatile uint16_t platform_difference;
volatile uint32_t platform_asm_cycles,platform_c_cycles;
static uint16_t seed=718;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
int main(void){
 TCCR1B=1;
 for(platform_case=0;platform_case<8192;platform_case++){
  uint16_t pass=platform_case;
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  u8 slot=pass%25,point=(pass/25)%11;
  W8(PlatformPresentBitmask,pass);
  W8(BridgeBurningWidth,(pass>>3)&63);
  if(pass&1){
   u8 platform=(pass>>1)%7;
   W8Array(GameObjectXCoordHi,slot,(u8)(JOUST_READ_BYTE(PlatformXLeftEdge,platform)+(s8)((pass>>4)%64)-16));
   W8Array(GameObjectYCoordHi,slot,(u8)(JOUST_READ_BYTE(PlatformYTop,platform)+(s8)((pass>>3)%32)-16));
  }
  memcpy(expected,ram,sizeof ram);
  uint16_t start=TCNT1;u8 a=CheckPlatformCollisionWithPoint(slot,point);
  platform_asm_cycles+=(uint16_t)(TCNT1-start);
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  start=TCNT1;u8 b=ReferencePlatformCollision(slot,point);
  platform_c_cycles+=(uint16_t)(TCNT1-start);
  if(a!=b){platform_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){platform_difference=n;goto fail;}
 }
 platform_asm_result=0xa5;for(;;){}
fail:platform_asm_result=0x5a;for(;;){}
}
