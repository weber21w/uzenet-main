/* Edge support and shallow-bridge adapters: independent portable C oracle. */
#include <string.h>
#include <avr/io.h>
#include "native_platform_reference.h"
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 edge_asm_result;
volatile uint16_t edge_case,edge_difference;
volatile uint32_t edge_asm_cycles,edge_c_cycles;
static uint16_t seed=929;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
static u8 native(u8 kind,u8 slot,u8 point){
 switch(kind){
 case 0:PerformPlatformEdgeCheck(slot,point);return 0;
 case 1:CheckIfEggSlippingOffPlatform(slot);return 0;
 case 2:CheckIfBirdNearPlatformEdge(slot);return 0;
 case 3:return SelectEggCollisionPointAndCheck(slot);
 case 4:return SelectCollisionPointsAndCheckPlatform(slot);
 case 5:return CheckForShallowPlatformCollision(slot);
 default:return CheckPterryPlatformCollision(slot);
 }
}
static u8 reference(u8 kind,u8 slot,u8 point){
 switch(kind){
 case 0:ReferencePlatformEdge(slot,point);return 0;
 case 1:ReferenceEggSlip(slot);return 0;
 case 2:ReferenceBirdEdge(slot);return 0;
 case 3:return ReferenceEggCollision(slot);
 case 4:return ReferenceBirdCollision(slot);
 case 5:return ReferenceShallowCollision(slot);
 default:return ReferencePterryCollision(slot);
 }
}
int main(void){
 TCCR1B=1;
 for(edge_case=0;edge_case<8192;edge_case++){
  uint16_t pass=edge_case;
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  u8 slot=pass%10,kind=(pass/10)%7,point=(pass/70)%11;
  W8(PlatformPresentBitmask,pass);
  W8(BridgeBurningWidth,(pass>>2)&63);
  W8Array(GameObjectSkidDirection,slot,pass&8);
  W8Array(GameObjectXVelocity,slot,(pass&16)?255:0);
  u8 probe=kind==0?point:kind==1 || kind==3?4:kind==2 || kind==4?(pass&8)?10:0:kind==5?slot==1?8:2:6;
  if(pass&1){
   u8 platform=(pass>>1)%7;
   u8 left=JOUST_READ_BYTE(PlatformXLeftEdge,platform),right=JOUST_READ_BYTE(PlatformXRightEdge,platform);
   u8 off=JOUST_READ_BYTE(PlatformCollisionCheckPointXLUT,probe);
   u8 edge=(pass>>4)&3;
   W8Array(GameObjectXCoordHi,slot,edge==0?(u8)(left+3-off-1):edge==1?(u8)(left+3-off):edge==2?(u8)(right-3):(u8)(right-2));
   W8Array(GameObjectYCoordHi,slot,(u8)(JOUST_READ_BYTE(PlatformYTop,platform)-JOUST_READ_BYTE(PlatformCollisionCheckPointYLUT,probe)-1));
  }
  if((pass&7)==0){
   u8 width=R8(BridgeBurningWidth),right=(u8)(224-width);
   W8Array(GameObjectYCoordHi,slot,(u8)(176-JOUST_READ_BYTE(PlatformCollisionCheckPointYLUT,probe)-1));
   W8Array(GameObjectXCoordHi,slot,(pass&32)?right:(u8)(width-JOUST_READ_BYTE(PlatformCollisionCheckPointXLUT,probe)+((pass&64)?1:0)));
  }
  if(kind>=5){
   W8Array(GameObjectXCoordHi,slot,(u8)(169+(pass>>2)%9));
   W8Array(GameObjectYCoordHi,slot,(u8)(97+(pass>>5)%8));
  }
  memcpy(expected,ram,sizeof ram);
  uint16_t start=TCNT1;u8 a=native(kind,slot,point);
  edge_asm_cycles+=(uint16_t)(TCNT1-start);
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  start=TCNT1;u8 b=reference(kind,slot,point);
  edge_c_cycles+=(uint16_t)(TCNT1-start);
  if(a!=b){edge_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){edge_difference=n;goto fail;}
 }
 edge_asm_result=0xa5;for(;;){}
fail:edge_asm_result=0x5a;for(;;){}
}
