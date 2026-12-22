/* Production falling physics + collision versus retained portable C paths. */
#include <string.h>
#include <avr/io.h>
#include "native_platform_reference.h"
#define UpdateEggPhysicsAndPlatformInteraction ReferenceEggPhysics
#define SelectEggCollisionPointAndCheck ReferenceEggCollision
#include "../src/physics.c"
#undef SelectEggCollisionPointAndCheck
#undef UpdateEggPhysicsAndPlatformInteraction
extern void UpdateEggPhysicsAndPlatformInteraction(u8);
#define UpdateEggPhysicsAndPlatformInteraction ReferenceEggPhysics
#define RunEggObjectProcessing ReferenceFullEgg
#define RunGroundedEggObjectProcessing ReferenceGroundedEgg
#define CheckIfEggSlippingOffPlatform ReferenceEggSlip
#include "../src/egg.c"
#undef CheckIfEggSlippingOffPlatform
#undef RunGroundedEggObjectProcessing
#undef RunEggObjectProcessing
#undef UpdateEggPhysicsAndPlatformInteraction
extern void RunEggObjectProcessing(u8);
u8 ram[JOUST7800_RAM_SIZE];
static u8 expected[JOUST7800_RAM_SIZE];
volatile u8 physics_asm_result;
volatile uint16_t physics_case,physics_difference;
volatile uint32_t physics_asm_cycles,physics_c_cycles;
static u8 sound,calls;
void ScheduleSFX(u8 value){sound=value;calls++;}
static uint16_t seed=183;
static u8 next(void){seed=seed*109u+89u;return seed>>8;}
int main(void){
 TCCR1B=1;
 for(physics_case=0;physics_case<8192;physics_case++){
  uint16_t pass=physics_case;
  for(uint16_t n=0;n<sizeof ram;n++)ram[n]=next();
  u8 slot=13+pass%12;
  W8(Temp60,8);W8(Temp61,2);W8(Temp62,1);W8(Temp63,255);W8(Temp64,4);
  W8(Difficulty,pass&3);
  W8Array(GameObjectXVelocity,slot,pass);
  W8(PlatformPresentBitmask,pass>>1);W8(BridgeBurningWidth,(pass>>3)&63);
  if(pass&1){
   u8 platform=(pass>>1)%7;
   W8Array(GameObjectXCoordHi,slot,(u8)(JOUST_READ_BYTE(PlatformXLeftEdge,platform)+(s8)((pass>>4)%64)-16));
   W8Array(GameObjectYCoordHi,slot,(u8)(JOUST_READ_BYTE(PlatformYTop,platform)+(s8)((pass>>3)%32)-16));
  }
  if((pass&7)==0){
   u8 platform=(pass>>3)%7;
   W8(PlatformPresentBitmask,127);
   W8Array(GameObjectXVelocity,slot,0);
   W8Array(GameObjectYVelocityHi,slot,0);
   W8Array(GameObjectYVelocityLo,slot,(pass>>5)&63);
   W8Array(GameObjectXCoordHi,slot,JOUST_READ_BYTE(PlatformXLeftEdge,platform)+8);
   W8Array(GameObjectYCoordHi,slot,JOUST_READ_BYTE(PlatformYTop,platform)-5);
  }
#ifdef FULL_EGG_TEST
  W8Array(GameObjectState,slot,(pass>>3)%5);
  W8Array(GameObjectInAir,slot,(pass>>2)&1);
  W8(LevelBCD,(pass>>5)%5);
  W8(EnemyBirdCount,3);W8(MaxEnemyBirdCount,4);
  W8Array(GameObjectCountdownLo,slot,(pass&1)?1:next());
  W8Array(GameObjectCountdownHi,slot,(pass&2)?1:next());
  for(u8 n=2;n<10;n++)W8Array(GameObjectState,n,State_Normal);
  W8Array(GameObjectState,2,State_Dead);
#endif
  memcpy(expected,ram,sizeof ram);Cpu_SetCarry(pass&1);
  calls=sound=0;
  uint16_t start=TCNT1;
#ifdef FULL_EGG_TEST
  RunEggObjectProcessing(slot);
#else
  UpdateEggPhysicsAndPlatformInteraction(slot);
#endif
  physics_asm_cycles+=(uint16_t)(TCNT1-start);u8 carry=Cpu_GetCarry();
  u8 ac=calls,as=sound;
  for(uint16_t n=0;n<sizeof ram;n++){u8 t=ram[n];ram[n]=expected[n];expected[n]=t;}
  Cpu_SetCarry(pass&1);calls=sound=0;start=TCNT1;
#ifdef FULL_EGG_TEST
  ReferenceFullEgg(slot);
#else
  ReferenceEggPhysics(slot);
#endif
  physics_c_cycles+=(uint16_t)(TCNT1-start);
  if(carry!=Cpu_GetCarry() || ac!=calls || as!=sound){physics_difference=65535;goto fail;}
  for(uint16_t n=0;n<sizeof ram;n++)if(ram[n]!=expected[n]){physics_difference=n;goto fail;}
 }
 physics_asm_result=0xa5;for(;;){}
fail:physics_asm_result=0x5a;for(;;){}
}
